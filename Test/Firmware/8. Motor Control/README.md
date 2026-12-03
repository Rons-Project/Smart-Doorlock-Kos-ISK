# Motor Control

Percobaan buat mastiin DRV8833 bisa ngegerakin motor mortise ke dua arah. Program cuma gantian nyalain `OUT1` dan `OUT2`, tanpa ESP-NOW, tanpa baca `M+`/`M-`, jadi kalau motor tetap diam, masalahnya pasti di hardware (power, solderan, modul DRV8833), bukan di alur firmware Doorlock.

## Perangkat

| Perangkat | Board | Port |
|-----------|-------|------|
| Doorlock  | DFRobot Beetle ESP32-C3 | COM29 |

Sumber daya: 4× AAA seri ke `VCC`. **Wajib pasang baterai**, soalnya `VCC` DRV8833 (tegangan motor) diambil dari baterai, bukan dari USB. Kalau cuma dicolok USB, ESP32-C3 nyala tapi `OUT1`/`OUT2` nggak bakal ngeluarin tegangan.

## Rangkaian

Diambil dari [Doorlock.kicad_sch](../../../Hardware/Doorlock/Doorlock.kicad_sch).

| Net | Pin ESP32-C3 | Pin DRV8833 | Keterangan |
|-----|--------------|-------------|------------|
| `EEP` | GPIO5 | EEP | HIGH = driver aktif, LOW = driver tidur |
| `IN1` | GPIO6 | IN1 | Ngatur `OUT1` |
| `IN2` | GPIO7 | IN2 | Ngatur `OUT2` |
| `M_OUT1` | – | OUT1 | Ke motor mortise (J2) |
| `M_OUT2` | – | OUT2 | Ke motor mortise (J2) |
| `VCC` | – | VCC | Langsung dari baterai |

## Teori

| EEP | IN1 | IN2 | OUT1 | OUT2 | Motor |
|-----|-----|-----|------|------|-------|
| 0 | x | x | Z | Z | Driver tidur, motor diam |
| 1 | 1 | 0 | VCC | GND | Muter ke satu arah |
| 1 | 0 | 1 | GND | VCC | Muter ke arah sebaliknya |
| 1 | 0 | 0 | Z | Z | Berhenti bebas (coast) |
| 1 | 1 | 1 | GND | GND | Rem (brake) |

Z = high-impedance (mengambang), jadi multimeter bisa kebaca 0 V atau nilai acak kecil waktu stop.

## Program

```cpp
drive(HIGH, LOW, "OUT1 HIGH, OUT2 LOW", 1000);
drive(LOW, LOW, "Stop", 2000);
drive(LOW, HIGH, "OUT1 LOW, OUT2 HIGH", 1000);
drive(LOW, LOW, "Stop", 2000);
```

1. `EEP` di-HIGH-kan sekali di `setup()`, jadi driver aktif terus selama test.
2. `OUT1` HIGH selama 1 detik (satu arah), stop 2 detik.
3. `OUT2` HIGH selama 1 detik (arah sebaliknya), stop 2 detik, lalu ulang.

Durasi 1 detik sengaja lebih lama dari pulsa modul original (±350 ms) supaya tegangannya sempat kebaca multimeter.

### Output Serial

```
OUT1 HIGH, OUT2 LOW
Stop
OUT1 LOW, OUT2 HIGH
Stop
```

## Test Procedure

1. Salin isi `Doorlock.cpp` ke `Firmware/Doorlock/src/main.cpp`, lalu upload lewat PlatformIO (COM29).
2. Pasang 4× AAA ke `VCC`, buka Serial Monitor (115200 baud).
3. **Tanpa motor**: lepas konektor mortise, ukur `OUT1` dan `OUT2` ke GND pakai multimeter. Waktu serial nulis `OUT1 HIGH`, `OUT1` harusnya ±`VCC` dan `OUT2` ±0 V, dan sebaliknya.
4. Ukur juga `EEP` (GPIO5) ke GND, harusnya ±3.3 V terus.
5. **Dengan motor**: pasang lagi mortise. Motor harusnya muter ke satu arah, diam, muter ke arah sebaliknya, diam, berulang.
6. Catat arah mana yang bikin kunci kebuka (`OUT1` atau `OUT2`), buat nentuin `IN1`/`IN2` di firmware Doorlock.

Kalau motor udah mentok di ujung tapi `OUT` masih nyala, motor narik arus stall. Jangan dibiarin jalan kelamaan kalau motornya kerasa panas.

## Hasil Pengujian

| Kondisi | EEP | OUT1 (multimeter) | OUT2 (multimeter) | Motor |
|---------|-----|-------------------|-------------------|-------|
| OUT1 HIGH, OUT2 LOW | | | | |
| Stop | | | | |
| OUT1 LOW, OUT2 HIGH | | | | |
| Stop | | | | |

| Parameter | Hasil |
|-----------|-------|
| VCC baterai (multimeter) | |
| Arah unlock | OUT1 / OUT2 |
