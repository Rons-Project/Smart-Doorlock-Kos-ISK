#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <mbedtls/md.h>
#include <Preferences.h>
#include <Wire.h>
#include <Adafruit_SSD1306.h>

#define WIFI_CHANNEL 1

#define MAX_ROOMS 20
#define MAX_QUEUE 20
#define MAX_EVENTS 16
#define MSG_DISCONNECT 2
#define CHALLENGE_TIMEOUT 2000

#define DOOR_MSG_HEADER 0xD0
#define DOOR_STATUS_HEADER 0xD1
#define EVT_LOCKED 0x11
#define EVT_UNLOCKED 0x12
#define EVT_BATTERY_SHUTDOWN 0x13
#define EVT_RFID_REJECTED 0x14

#define BUTTON_YES_PIN 20
#define BUTTON_PAIRING_PIN 21
#define LONG_PRESS_MS 5000
#define PAIRING_WINDOW_MS 60000
#define DETECT_WINDOW_MS 3000
#define RESULT_SHOW_MS 1500

#define OLED_SDA 4
#define OLED_SCL 5

const uint8_t TAG[4] = { 0x00, 0x00, 0x00, 0x00 };
const uint8_t SECRET_KEY[] = "ISK-Doorlock-V0.0";

typedef struct {
  uint32_t nonce;
  uint8_t proof[3];
} AuthMessage;

typedef struct {
  uint8_t header;
  uint8_t code;
} DoorMessage;

typedef struct {
  uint8_t header;
  uint8_t battery;
  uint8_t unlocked;
} DoorStatusMessage;

typedef struct {
  uint8_t mac[6];
  uint8_t data[8];
  int len;
} RxEvent;

enum State { IDLE, DETECTING, CONFIRMING, ENCRYPTING };

Preferences prefs;
Adafruit_SSD1306 display(128, 64, &Wire, -1);
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

RxEvent events[MAX_EVENTS];
int eventHead = 0;
int eventTail = 0;

int peerCount = 0;
uint8_t doorlockMac[MAX_ROOMS][6];

State state = IDLE;
unsigned long pairingStartedAt = 0;
unsigned long lastDetectedAt = 0;
int candidateNumber = 0;

uint8_t queueMac[MAX_QUEUE][6];
int queueCount = 0;
uint8_t skippedMac[MAX_QUEUE][6];
int skippedCount = 0;

uint8_t currentMac[6];
uint32_t currentNonce = 0;
unsigned long challengeSentAt = 0;

unsigned long buttonPressedAt = 0;
bool buttonHandled = false;
bool lastYesState = HIGH;
bool lastNoState = HIGH;

void computeProof(uint32_t nonce, uint8_t *proofOut) {
  uint8_t fullHash[32];
  const mbedtls_md_info_t *info = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
  mbedtls_md_hmac(info, SECRET_KEY, sizeof(SECRET_KEY) - 1, (uint8_t*)&nonce, sizeof(nonce), fullHash);
  memcpy(proofOut, fullHash, 3);
}

void printCenter(const char *text, int y) {
  int size = strlen(text) * 12 <= 128 ? 2 : 1;
  display.setTextSize(size);
  display.setCursor((128 - strlen(text) * 6 * size) / 2, y);
  display.print(text);
}

void show(const char *line1, const char *line2) {
  display.clearDisplay();
  printCenter(line1, 14);
  printCenter(line2, 34);
  display.display();
}

// Gambar ulang layar sesuai state sekarang
void redraw() {
  char text[16];
  switch (state) {
    case IDLE:
      snprintf(text, sizeof(text), "%d/%d", peerCount, MAX_ROOMS);
      show("Doorlock", text);
      break;

    case DETECTING:
      if (queueCount == 0) {
        show("Pairing", "Doorlock");
      } else {
        snprintf(text, sizeof(text), "%d Doorlock", queueCount);
        show("Terdeteksi", text);
      }
      break;

    case CONFIRMING:
      snprintf(text, sizeof(text), "Doorlock %d?", candidateNumber);
      show("Connect", text);
      break;

    case ENCRYPTING:
      snprintf(text, sizeof(text), "Doorlock %d", candidateNumber);
      show("Enkripsi", text);
      break;
  }
}

void showDoorlock(int number, const char *text) {
  char title[16];
  snprintf(title, sizeof(title), "Doorlock %d", number);
  show(title, text);
  Serial.printf("%s: %s\n", title, text);
  delay(RESULT_SHOW_MS);
}

bool slotEmpty(int i) {
  static const uint8_t empty[6] = { 0 };
  return memcmp(doorlockMac[i], empty, 6) == 0;
}

int freeSlot() {
  for (int i = 0; i < MAX_ROOMS; i++) {
    if (slotEmpty(i)) return i;
  }
  return -1;
}

int slotOf(const uint8_t *mac) {
  for (int i = 0; i < MAX_ROOMS; i++) {
    if (!slotEmpty(i) && memcmp(doorlockMac[i], mac, 6) == 0) return i;
  }
  return -1;
}

bool inList(uint8_t list[][6], int count, const uint8_t *mac) {
  for (int i = 0; i < count; i++) {
    if (memcmp(list[i], mac, 6) == 0) return true;
  }
  return false;
}

const char *activityName(uint8_t code) {
  switch (code) {
    case EVT_LOCKED: return "Locked";
    case EVT_UNLOCKED: return "Unlocked";
    case EVT_BATTERY_SHUTDOWN: return "Baterai habis";
    case EVT_RFID_REJECTED: return "RFID ditolak";
    default: return "Tidak dikenal";
  }
}

void savePeers() {
  prefs.putBytes("slots", doorlockMac, sizeof(doorlockMac));
}

void loadPeers() {
  memset(doorlockMac, 0, sizeof(doorlockMac));
  prefs.getBytes("slots", doorlockMac, sizeof(doorlockMac));

  for (int i = 0; i < MAX_ROOMS; i++) {
    if (slotEmpty(i)) continue;

    esp_now_peer_info_t peer = {};
    memcpy(peer.peer_addr, doorlockMac[i], 6);
    esp_now_add_peer(&peer);
    peerCount++;
  }
}

void addDoorlock(int slot) {
  memcpy(doorlockMac[slot], currentMac, 6);
  peerCount++;
  savePeers();
}

void removeDoorlock(int slot) {
  esp_now_del_peer(doorlockMac[slot]);
  memset(doorlockMac[slot], 0, 6);
  peerCount--;
  savePeers();
}

// Callback jalan di task WiFi, jadi pesan cuma diantrekan; LCD diproses di loop()
void onReceive(const uint8_t *mac, const uint8_t *data, int len) {
  if (len > (int)sizeof(RxEvent::data)) return;

  portENTER_CRITICAL(&mux);
  int next = (eventHead + 1) % MAX_EVENTS;
  if (next != eventTail) {
    memcpy(events[eventHead].mac, mac, 6);
    memcpy(events[eventHead].data, data, len);
    events[eventHead].len = len;
    eventHead = next;
  }
  portEXIT_CRITICAL(&mux);
}

bool popEvent(RxEvent &event) {
  bool available = false;
  portENTER_CRITICAL(&mux);
  if (eventTail != eventHead) {
    event = events[eventTail];
    eventTail = (eventTail + 1) % MAX_EVENTS;
    available = true;
  }
  portEXIT_CRITICAL(&mux);
  return available;
}

void startPairing() {
  queueCount = 0;
  skippedCount = 0;
  pairingStartedAt = millis();
  state = DETECTING;
  redraw();
}

void stopPairing() {
  queueCount = 0;
  state = IDLE;
  redraw();
}

void askCandidate() {
  candidateNumber = freeSlot() + 1;
  state = CONFIRMING;
  redraw();
}

void nextCandidate() {
  for (int i = 1; i < queueCount; i++) {
    memcpy(queueMac[i - 1], queueMac[i], 6);
  }
  queueCount--;

  if (queueCount > 0) askCandidate();
  else stopPairing();
}

void skipCandidate() {
  if (skippedCount < MAX_QUEUE) {
    memcpy(skippedMac[skippedCount], queueMac[0], 6);
    skippedCount++;
  }
}

void sendChallenge() {
  state = ENCRYPTING;
  redraw();

  memcpy(currentMac, queueMac[0], 6);
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, currentMac, 6);
  esp_now_add_peer(&peer);

  currentNonce = esp_random();
  AuthMessage challenge = { currentNonce, {0, 0, 0} };
  challengeSentAt = millis();
  esp_now_send(currentMac, (uint8_t*)&challenge, sizeof(challenge));
}

void encryptionFailed() {
  esp_now_del_peer(currentMac);
  skipCandidate();
  show("Gagal", "Enkripsi");
  delay(RESULT_SHOW_MS);
  nextCandidate();
}

void handleEvent(const RxEvent &event) {
  const uint8_t *mac = event.mac;
  const uint8_t *data = event.data;
  int len = event.len;
  int slot = slotOf(mac);

  // Aktivitas dari Doorlock yang sudah terhubung ditampilkan sebentar di LCD
  if (slot >= 0 && len == 1 && data[0] == MSG_DISCONNECT) {
    removeDoorlock(slot);
    showDoorlock(slot + 1, "Disconnect");
    redraw();
    return;
  }

  if (slot >= 0 && len == sizeof(DoorMessage) && data[0] == DOOR_MSG_HEADER) {
    showDoorlock(slot + 1, activityName(data[1]));
    redraw();
    return;
  }

  if (slot >= 0 && len == sizeof(DoorStatusMessage) && data[0] == DOOR_STATUS_HEADER) {
    const DoorStatusMessage *msg = (const DoorStatusMessage*)data;
    char text[16] = "Baterai -";
    if (msg->battery <= 100) snprintf(text, sizeof(text), "Baterai %d%%", msg->battery);
    showDoorlock(slot + 1, text);
    redraw();
    return;
  }

  if (state == IDLE) return;

  if (len == sizeof(TAG) && memcmp(data, TAG, sizeof(TAG)) == 0) {
    if (slot >= 0 || inList(queueMac, queueCount, mac) || inList(skippedMac, skippedCount, mac)) return;
    if (peerCount + queueCount >= MAX_ROOMS || queueCount >= MAX_QUEUE) return;

    memcpy(queueMac[queueCount], mac, 6);
    queueCount++;
    lastDetectedAt = millis();
    if (state == DETECTING) redraw();
    return;
  }

  if (len == sizeof(AuthMessage) && state == ENCRYPTING && memcmp(mac, currentMac, 6) == 0) {
    const AuthMessage *reply = (const AuthMessage*)data;
    if (reply->nonce != currentNonce) return;

    uint8_t expectedProof[3];
    computeProof(currentNonce, expectedProof);
    int freeIndex = freeSlot();

    if (memcmp(reply->proof, expectedProof, 3) == 0 && freeIndex >= 0) {
      addDoorlock(freeIndex);
      showDoorlock(candidateNumber, "Connect!");
      nextCandidate();
    } else {
      encryptionFailed();
    }
  }
}

bool longPress(int pin) {
  if (digitalRead(pin) == HIGH) {
    buttonPressedAt = millis();
    buttonHandled = false;
    return false;
  }

  if (buttonHandled || millis() - buttonPressedAt < LONG_PRESS_MS) return false;
  buttonHandled = true;
  return true;
}

bool shortPress(int pin, bool &lastState) {
  bool level = digitalRead(pin);
  bool pressed = lastState == HIGH && level == LOW;
  lastState = level;
  return pressed;
}

void handleButtons() {
  bool pairingHeld = longPress(BUTTON_PAIRING_PIN);
  bool yesPressed = shortPress(BUTTON_YES_PIN, lastYesState);
  bool noPressed = shortPress(BUTTON_PAIRING_PIN, lastNoState);

  if (state == IDLE && pairingHeld) {
    startPairing();
  } else if (state == CONFIRMING && yesPressed) {
    sendChallenge();
  } else if (state == CONFIRMING && noPressed) {
    buttonHandled = true;
    skipCandidate();
    showDoorlock(candidateNumber, "Dilewati");
    nextCandidate();
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(BUTTON_YES_PIN, INPUT_PULLUP);
  pinMode(BUTTON_PAIRING_PIN, INPUT_PULLUP);

  Wire.begin(OLED_SDA, OLED_SCL);
  display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  display.setTextColor(SSD1306_WHITE);

  WiFi.mode(WIFI_STA);
  esp_wifi_set_channel(WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE);
  esp_now_init();
  esp_now_register_recv_cb(onReceive);

  prefs.begin("gateway", false);
  loadPeers();

  redraw();
}

void loop() {
  RxEvent event;
  while (popEvent(event)) handleEvent(event);

  handleButtons();

  if (state == DETECTING) {
    if (queueCount == 0 && millis() - pairingStartedAt > PAIRING_WINDOW_MS) {
      show("Pairing", "Timeout");
      delay(RESULT_SHOW_MS);
      stopPairing();
    } else if (queueCount > 0 && millis() - lastDetectedAt > DETECT_WINDOW_MS) {
      askCandidate();
    }
  } else if (state == ENCRYPTING && millis() - challengeSentAt > CHALLENGE_TIMEOUT) {
    encryptionFailed();
  }
}
