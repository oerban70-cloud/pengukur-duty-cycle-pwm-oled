# Pengukur Duty Cycle PWM — ESP32 + OLED SSD1306

Servo-mu miring terus, padahal duty cycle PWM-nya tidak pernah kamu ukur?
Alat ini membaca duty cycle sinyal PWM apa pun, lalu angkanya tampil di
layar OLED: duty dalam persen, frekuensi dalam Hz atau kHz, plus bilah
duty 0–100%. Cocok buat mengecek sinyal servo, dimmer LED, keluaran
NE555, atau PWM dari mikrokontroler lain — tanpa osiloskop.

Video penjelasan (60 detik):
https://www.youtube.com/shorts/MGqiAgXwh6o

## Komponen

| Bagian | Keterangan |
|---|---|
| ESP32 DevKit | Otak alat, mengukur HIGH/LOW dengan pulseIn() |
| OLED SSD1306 128x64 (0x3C) | Tampil duty %, frekuensi, dan bilah duty |
| Generator sinyal / NE555 | Sumber gelombang kotak 0–3,3 V |
| Resistor 10k | Pull-down pin sinyal ke GND |
| LED hijau + resistor 220 ohm | Menyala selama ada sinyal di pin masuk |
| Buzzer aktif HIGH | Berbunyi bila duty mencapai 90% atau lebih |
| Adaptor USB 5V 2A | Catu daya |

## Wiring

| Dari | Ke |
|---|---|
| Generator OUT | ESP32 GPIO34 (pulseIn) |
| Resistor 10k | GPIO34 ke GND (pull-down) |
| OLED SDA | ESP32 GPIO21 |
| OLED SCL | ESP32 GPIO22 |
| OLED VCC | ESP32 3V3 |
| OLED GND | GND |
| LED hijau (anoda) | ESP32 GPIO2 lewat resistor 220 ohm ke GND |
| Buzzer (+) | ESP32 GPIO25 |
| Buzzer (-) | GND |
| Adaptor USB 5V | ESP32 VIN |
| Semua GND | Digabung |

Skema lengkap: [schematic.png](schematic.png)

## Cara kerja

ESP32 mengukur lama sinyal HIGH dan LOW dalam satu periode dengan
`pulseIn()`, lalu duty cycle dihitung dari perbandingan keduanya.
Pengukuran dirata-rata dari 5 periode supaya angka di layar stabil,
dan hasilnya dikirim juga ke Serial Monitor (115200 baud).

```
duty (%)       = lama HIGH / (lama HIGH + lama LOW) x 100
frekuensi (Hz) = 1.000.000 / periode (mikrodetik)
```

Contoh angka: sinyal servo SG90 pada 50 Hz (periode 20 ms) — pulsa
1 ms tampil "5.0%" (sudut 0 derajat), 1,5 ms tampil "7.5%"
(90 derajat), 2 ms tampil "10.0%" (180 derajat). Dimmer LED 25%
tampil redup di bilah duty, 100% tampil penuh. Bila duty mencapai
90% atau lebih, buzzer berbunyi sekali sebagai peringatan bahwa
LED atau servo sudah di ujung geraknya. Bila tidak ada sinyal,
OLED menampilkan "TIDAK ADA SINYAL" dan LED penanda mati.

## Batas ukur

| Hal | Nilai |
|---|---|
| Resolusi | 0,1% pada 1 kHz (resolusi pulseIn 1 us) |
| Tampil Hz | 1–999 Hz |
| Tampil kHz | 1000 Hz ke atas (2 desimal) |
| Bentuk sinyal | Gelombang kotak, 0–3,3 V |
| Pin masuk | GPIO34 (hanya input) |
| Sinyal macet HIGH terus | Tampil duty 100% (DC) |
| Sinyal macet LOW terus | Tampil duty 0% |

Perhatian: JANGAN beri sinyal 5 V langsung ke GPIO34 — pin ESP32 tidak
tahan 5 V. Turunkan dulu dengan pembagi tegangan (mis. resistor 10k seri
+ 10k ke GND) atau pakai sumber sinyal 3,3 V. Sinyal sinus atau sinyal
yang naiknya landai bisa terukur tidak stabil — bentuk dulu jadi kotak
dengan komparator atau gerbang Schmitt bila perlu.

## Konfigurasi di sketch

| Konstanta | Nilai bawaan | Arti |
|---|---|---|
| `PIN_SINYAL` | 34 | Masukkan sinyal PWM (pulseIn) |
| `PIN_SDA_OLED` | 21 | SDA bus I2C |
| `PIN_SCL_OLED` | 22 | SCL bus I2C |
| `PIN_LED` | 2 | LED penanda ada sinyal |
| `PIN_BUZZER` | 25 | Buzzer aktif HIGH |
| `ALAMAT_OLED` | 0x3C | Alamat I2C OLED SSD1306 |
| `JUMLAH_PERIODE` | 5 | Periode yang dirata-rata |
| `TIMEOUT_PULSE_US` | 1000000 | Timeout pulseIn (1 detik) |
| `AMBANG_BUZZER_PERSEN` | 90.0 | Duty >= ini buzzer berbunyi |

## Verifikasi compile

Terverifikasi compile dengan arduino-cli 1.6.0, ESP32 core 4.0.0,
board ESP32 DevKit (`esp32:esp32:esp32`), 12 Desember 2026:

- Sketch memakai 329.093 byte (25%) dari program storage
  (maksimum 1.310.720 byte).
- Variabel global memakai 24.792 byte (7%) dari dynamic memory
  (maksimum 327.680 byte).
- Library: Adafruit SSD1306 2.5.18, Adafruit GFX 2.0.0,
  Adafruit BusIO 1.17.4 (lihat folder `libraries/`).
