# Pengujian Konsumsi Arus

Pengujian ini mengukur konsumsi arus modul Doorlock dari sisi masukan (baterai AA) menggunakan multimeter. Tahap 1 hanya mencakup rangkaian catu daya, sedangkan Tahap 2–5 mencakup rangkaian lengkap pada setiap mode operasi ESP32-C3.

## Tahap 1: Catu Daya

| No | Komponen | Jumlah | Arus Real | Arus Datasheet |
|----|----------|--------|-----------|----------------|
| 1 | Mini560 | 1 | ≈ 0,55–0,64 mA | ±2,5 mA |
| 2 | Kapasitor Elektrolit 16 V | 2 | ≈ 91–176 µA | ≤ 91–176 µA |
| 3 | Kapasitor Keramik 100 nF | 1 | ≈ 3,2 nA | ≤ 3,2 nA |
| | **Total** | | **0,73 mA** | |

## Tahap 2: Idle

| No | Komponen | Jumlah | Arus Real | Arus Datasheet |
|----|----------|--------|-----------|----------------|
| 1 | Mini560 | 1 | ≈ 0,55–0,64 mA | ±2,5 mA |
| 2 | Kapasitor Elektrolit 16 V | 3 | ≈ 107–192 µA | ≤ 107–192 µA |
| 3 | Kapasitor Keramik 100 nF | 3 | ≈ 9,6 nA | ≤ 9,6 nA |
| 4 | ESP32-C3 | 1 | ≈ 66,6 mA | 84 mA pada 3,3 V (≈ 40 mA pada 6,9 V) |
| 5 | Tombol | 1 | 0 | – |
| 6 | Indikator Baterai | 1 | 0 | – |
| | **Total** | | **67,3 mA** | |

## Tahap 3: Light Sleep

| No | Komponen | Jumlah | Arus Real | Arus Datasheet |
|----|----------|--------|-----------|----------------|
| 1 | Mini560 | 1 | ≈ 0,55–0,64 mA | ±2,5 mA |
| 2 | Kapasitor Elektrolit 16 V | 3 | ≈ 107–192 µA | ≤ 107–192 µA |
| 3 | Kapasitor Keramik 100 nF | 3 | ≈ 9,6 nA | ≤ 9,6 nA |
| 4 | ESP32-C3 | 1 | ≈ 1,65 mA | 130 µA pada 3,3 V (≈ 62 µA pada 6,9 V) |
| 5 | Tombol | 1 | 0 | – |
| 6 | Indikator Baterai | 1 | 0 | – |
| | **Total** | | **2,4 mA** | |

## Tahap 4: Tombol Ditekan

| No | Komponen | Jumlah | Arus Real | Arus Datasheet |
|----|----------|--------|-----------|----------------|
| 1 | Mini560 | 1 | ≈ 0,55–0,64 mA | ±2,5 mA |
| 2 | Kapasitor Elektrolit 16 V | 3 | ≈ 107–192 µA | ≤ 107–192 µA |
| 3 | Kapasitor Keramik 100 nF | 3 | ≈ 9,6 nA | ≤ 9,6 nA |
| 4 | ESP32-C3 | 1 | ≈ 13,5 mA | 16–21 mA pada 3,3 V (≈ 7,7–10 mA pada 6,9 V) |
| 5 | Tombol | 1 | ≈ 35 µA | Pull-up 45 kΩ: 73 µA pada 3,3 V (≈ 35 µA pada 6,9 V) |
| 6 | Indikator Baterai | 1 | 0 | – |
| | **Total** | | **14,3 mA** | |

## Tahap 5: Pairing

| No | Komponen | Jumlah | Arus Real | Arus Datasheet |
|----|----------|--------|-----------|----------------|
| 1 | Mini560 | 1 | ≈ 0,55–0,64 mA | ±2,5 mA |
| 2 | Kapasitor Elektrolit 16 V | 3 | ≈ 107–192 µA | ≤ 107–192 µA |
| 3 | Kapasitor Keramik 100 nF | 3 | ≈ 9,6 nA | ≤ 9,6 nA |
| 4 | ESP32-C3 | 1 | ≈ 60,8 mA | RX 84 mA pada 3,3 V (≈ 40 mA pada 6,9 V), TX puncak 335 mA |
| 5 | Tombol | 1 | 0 | – |
| 6 | Indikator Baterai | 1 | 0 | – |
| | **Total** | | **61,5 mA** | |

## Keterangan

1. Hanya arus total tiap tahap yang diukur, sehingga Arus Real per komponen merupakan estimasi dari arus total dikurangi nilai datasheet komponen lainnya.
2. Kondisi radio pada setiap mode: Idle dengan ESP-NOW aktif, Tombol Ditekan dengan radio nonaktif, dan Pairing dengan broadcast ESP-NOW.
3. VCC pada Tahap 2–5 terukur 6,9 V, sedangkan VCC pada Tahap 1 tidak diukur.
4. Catu VCC Indikator Baterai diputus selama pengujian.
5. Arus Real ESP32-C3 sudah termasuk rugi konversi buck converter Mini560 saat menyuplai beban.
6. Arus tanpa beban Mini560 tidak tercantum pada datasheet resmi, sehingga nilai ±2,5 mA diambil dari pengujian pihak ketiga pada varian 5 V dan 9 V.
7. Nilai C1 pada skematik tertulis 470–1000 µF, sehingga arus bocor kapasitor elektrolit dan Mini560 dinyatakan dalam rentang.
8. Arus datasheet ESP32-C3 diukur pada catu 3,3 V, sedangkan nilai pada 6,9 V merupakan hasil konversi dengan asumsi efisiensi 100%.
