#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <esp_sleep.h>
#include <driver/gpio.h>
#include <mbedtls/md.h>
#include <Preferences.h>

#define MSG_DISCONNECT 2
#define PAIRING_WINDOW_MS 60000
#define WIFI_CHANNEL 1

#define BUTTON_PIN 20
#define LONG_PRESS_MS 5000

#define DRV_SLEEP_PIN 5
#define DRV_IN1_PIN 6
#define DRV_IN2_PIN 7
#define BAT_EN_PIN 21

uint8_t broadcastAddress[] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
const uint8_t TAG[4] = { 0x00, 0x00, 0x00, 0x00 };
const uint8_t SECRET_KEY[] = "ISK-Doorlock-V0.0";

typedef struct {
  uint32_t nonce;
  uint8_t proof[3];
} AuthMessage;

Preferences prefs;

volatile bool broadcasting = false;
volatile bool paired = false;
uint8_t gatewayMac[6];

void computeProof(uint32_t nonce, uint8_t *proofOut) {
  uint8_t fullHash[32];
  const mbedtls_md_info_t *info = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
  mbedtls_md_hmac(info, SECRET_KEY, sizeof(SECRET_KEY) - 1, (uint8_t*)&nonce, sizeof(nonce), fullHash);
  memcpy(proofOut, fullHash, 3);
}

void savePairing() {
  prefs.putBool("paired", paired);
  prefs.putBytes("gateway", gatewayMac, 6);
}

void onReceive(const uint8_t *mac, const uint8_t *data, int len) {
  if (!broadcasting || len != sizeof(AuthMessage)) return;

  const AuthMessage *challenge = (const AuthMessage*)data;

  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, mac, 6);
  esp_now_add_peer(&peer);

  AuthMessage response;
  response.nonce = challenge->nonce;
  computeProof(challenge->nonce, response.proof);
  esp_now_send(mac, (uint8_t*)&response, sizeof(response));

  memcpy(gatewayMac, mac, 6);
  broadcasting = false;
  paired = true;
}

void disconnectFromGateway() {
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, gatewayMac, 6);
  esp_now_add_peer(&peer);

  uint8_t signal = MSG_DISCONNECT;
  esp_now_send(gatewayMac, &signal, sizeof(signal));
  delay(50);
  esp_now_del_peer(gatewayMac);

  paired = false;
  memset(gatewayMac, 0, 6);
  savePairing();
  prefs.putBool("rfid", true);

  Serial.println("Terputus dari Gateway lama.");
}

// ESP-NOW cuma dinyalakan selama pairing, lalu dimatikan lagi sebelum light sleep
void pairing() {
  WiFi.mode(WIFI_STA);
  esp_wifi_set_channel(WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE);
  esp_now_init();
  esp_now_register_recv_cb(onReceive);

  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, broadcastAddress, 6);
  esp_now_add_peer(&peer);

  if (paired) disconnectFromGateway();

  broadcasting = true;
  unsigned long startedAt = millis();
  Serial.println("Broadcast tag dimulai...");

  while (broadcasting && millis() - startedAt < PAIRING_WINDOW_MS) {
    esp_now_send(broadcastAddress, (uint8_t*)TAG, sizeof(TAG));
    Serial.println("Pairing...");
    delay(500);
  }
  broadcasting = false;

  if (paired) {
    savePairing();
    Serial.printf("Terhubung ke Gateway %02X:%02X:%02X:%02X:%02X:%02X.\n",
                  gatewayMac[0], gatewayMac[1], gatewayMac[2], gatewayMac[3], gatewayMac[4], gatewayMac[5]);
  } else {
    Serial.println("Timeout, kembali ke light sleep.");
  }

  delay(100);  // tunggu balasan HMAC terkirim sebelum radio dimatikan
  esp_now_deinit();
  WiFi.mode(WIFI_OFF);
}

void setup() {
  Serial.begin(115200);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(DRV_SLEEP_PIN, OUTPUT);
  pinMode(DRV_IN1_PIN, OUTPUT);
  pinMode(DRV_IN2_PIN, OUTPUT);
  pinMode(BAT_EN_PIN, OUTPUT);
  digitalWrite(DRV_SLEEP_PIN, LOW);
  digitalWrite(DRV_IN1_PIN, LOW);
  digitalWrite(DRV_IN2_PIN, LOW);
  digitalWrite(BAT_EN_PIN, LOW);

  prefs.begin("doorlock", false);
  paired = prefs.getBool("paired", false);
  if (paired) prefs.getBytes("gateway", gatewayMac, 6);

  // Tombol ditekan (LOW) membangunkan ESP32-C3 dari light sleep
  gpio_wakeup_enable((gpio_num_t)BUTTON_PIN, GPIO_INTR_LOW_LEVEL);
  esp_sleep_enable_gpio_wakeup();
}

void loop() {
  Serial.println("Light sleep");
  Serial.flush();
  esp_light_sleep_start();

  unsigned long pressedAt = millis();
  while (digitalRead(BUTTON_PIN) == LOW && millis() - pressedAt < LONG_PRESS_MS) delay(10);

  if (millis() - pressedAt >= LONG_PRESS_MS) pairing();

  while (digitalRead(BUTTON_PIN) == LOW);
}
