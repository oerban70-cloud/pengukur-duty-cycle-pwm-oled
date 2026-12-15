/*
 * Video YouTube (Short): https://www.youtube.com/shorts/MGqiAgXwh6o
 * Channel: Sagalana — https://www.youtube.com/@sagalana8347
 */

// Pengukur Duty Cycle PWM — ESP32 + OLED SSD1306 128x64
//
// Mengukur duty cycle sinyal PWM gelombang kotak (0-3,3 V) yang masuk
// ke GPIO34. ESP32 mengukur lama sinyal HIGH dan LOW dalam satu periode
// dengan pulseIn(), lalu duty cycle dihitung dari perbandingan keduanya:
//   duty (%) = lama HIGH / (lama HIGH + lama LOW) x 100
// Frekuensi dihitung dari periodenya:
//   frekuensi (Hz) = 1.000.000 / periode (mikrodetik)
// Pengukuran dirata-rata dari 5 periode supaya angka di layar stabil.
// Hasil tampil di OLED (duty % besar + frekuensi + bilah duty) dan
// dikirim juga ke Serial Monitor (115200 baud) untuk kalibrasi.
//
// Contoh yang bisa dicek: servo SG90 pada 50 Hz (periode 20 ms) —
// pulsa 1 ms = duty 5% (sudut 0 derajat), 1,5 ms = 7,5% (90 derajat),
// 2 ms = 10% (180 derajat). Dimmer LED: 25% redup, 100% nyala penuh.
//
// Bila duty mencapai 90% atau lebih, buzzer berbunyi sekali sebagai
// peringatan bahwa LED/servo sudah di ujung geraknya. LED hijau menyala
// selama ada sinyal di pin masuk.
//
// Sumber sinyal yang cocok: keluaran PWM mikrokontroler lain, osilator
// NE555, generator fungsi, atau driver servo/LED. JANGAN beri sinyal
// 5 V langsung ke GPIO34 — turunkan dulu dengan pembagi tegangan
// (mis. 10k seri + 10k ke GND) atau pakai sumber 3,3 V.
//
// Wiring:
//   Sinyal PWM masuk -> GPIO34 (pull-down 10k ke GND)
//   OLED SDA         -> GPIO21
//   OLED SCL         -> GPIO22
//   OLED VCC         -> 3V3, OLED GND -> GND
//   LED hijau (anoda) -> GPIO2 lewat resistor 220 ohm ke GND
//   Buzzer (+)       -> GPIO25, buzzer (-) -> GND
//   Catu             -> USB 5V ke VIN ESP32
//
// Board: ESP32 DevKit (esp32:esp32:esp32), ESP32 core 4.0.0.
// Library: Adafruit SSD1306 2.5.18 + Adafruit GFX 2.0.0
// (lihat folder libraries/).

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ---------- konfigurasi pin & konstanta ----------
const uint8_t PIN_SINYAL   = 34;    // masukkan sinyal PWM (gelombang kotak)
const uint8_t PIN_SDA_OLED = 21;    // SDA bus I2C
const uint8_t PIN_SCL_OLED = 22;    // SCL bus I2C
const uint8_t PIN_LED      = 2;     // LED penanda ada sinyal
const uint8_t PIN_BUZZER   = 25;    // buzzer aktif HIGH
const uint8_t ALAMAT_OLED  = 0x3C;  // alamat I2C OLED SSD1306
const uint8_t LEBAR_OLED   = 128;   // lebar layar OLED (piksel)
const uint8_t TINGGI_OLED  = 64;    // tinggi layar OLED (piksel)
const int8_t  RESET_OLED   = -1;    // reset OLED berbagi pin reset ESP32
const uint8_t JUMLAH_PERIODE   = 5;         // periode yang dirata-rata
const uint32_t TIMEOUT_PULSE_US = 1000000UL; // timeout pulseIn (1 detik)
const uint32_t BATAS_KILOHERTZ  = 1000;      // >= nilai ini tampil kHz
const float    AMBANG_BUZZER_PERSEN = 90.0f; // duty >= ini buzzer berbunyi
const uint32_t DURASI_BUNYI_MS = 120;        // lama bunyi buzzer (ms)
const uint32_t BAUD_SERIAL = 115200;         // kecepatan Serial Monitor

// ---------- state ----------
float dutyPersen = 0.0f;       // duty cycle hasil ukur terakhir (%)
uint32_t frekuensiHz = 0;      // frekuensi hasil ukur terakhir (Hz)
bool adaSinyal = false;        // true bila pin masuk berdenyut

Adafruit_SSD1306 oled(LEBAR_OLED, TINGGI_OLED, &Wire, RESET_OLED);

// ---------- ukur satu periode: lama HIGH dan LOW (mikrodetik) ----------
// Mengembalikan true bila ada pulsa yang terukur. pulseIn() menunggu
// sampai pulsa dimulai (maksimal TIMEOUT_PULSE_US), lalu mengukur
// lamanya. Bila sinyal macet di satu level, salah satu nilainya 0.
bool ukurSatuPeriode(uint32_t &lamaHighUs, uint32_t &lamaLowUs) {
  lamaHighUs = pulseIn(PIN_SINYAL, HIGH, TIMEOUT_PULSE_US);
  lamaLowUs = pulseIn(PIN_SINYAL, LOW, TIMEOUT_PULSE_US);
  return (lamaHighUs > 0) || (lamaLowUs > 0);
}

// ---------- ukur duty + frekuensi, rata-rata dari JUMLAH_PERIODE ----------
// Sinyal macet HIGH terus = duty 100% (DC), macet LOW terus = duty 0%.
void ukurDutyCycle() {
  uint32_t totalHighUs = 0;
  uint32_t totalLowUs = 0;
  uint8_t periodeTerukur = 0;

  for (uint8_t i = 0; i < JUMLAH_PERIODE; i++) {
    uint32_t highUs = 0;
    uint32_t lowUs = 0;
    if (ukurSatuPeriode(highUs, lowUs)) {
      totalHighUs += highUs;
      totalLowUs += lowUs;
      periodeTerukur++;
    }
  }

  if (periodeTerukur == 0) {
    adaSinyal = false;
    dutyPersen = 0.0f;
    frekuensiHz = 0;
    return;
  }

  adaSinyal = true;
  uint32_t periodeUs = totalHighUs + totalLowUs;
  if (periodeUs == 0) {
    // Sinyal macet di satu level sepanjang pengukuran.
    dutyPersen = (totalHighUs > 0) ? 100.0f : 0.0f;
    frekuensiHz = 0;
    return;
  }
  dutyPersen = (float)totalHighUs * 100.0f / (float)periodeUs;
  frekuensiHz = 1000000UL / periodeUs;
}

// ---------- format frekuensi: "440 Hz" atau "1.23 kHz" ----------
void formatFrekuensi(uint32_t frekuensi, char *buf, size_t ukuranBuf) {
  if (frekuensi >= BATAS_KILOHERTZ) {
    float kiloHertz = frekuensi / 1000.0f;
    snprintf(buf, ukuranBuf, "%.2f kHz", kiloHertz);
  } else {
    snprintf(buf, ukuranBuf, "%u Hz", frekuensi);
  }
}

// ---------- tampilkan hasil di OLED ----------
void tampilkanOled() {
  char teksFrekuensi[12];
  formatFrekuensi(frekuensiHz, teksFrekuensi, sizeof(teksFrekuensi));

  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);

  oled.setTextSize(1);
  oled.setCursor(0, 0);
  oled.print("DUTY CYCLE");

  if (!adaSinyal) {
    oled.setTextSize(2);
    oled.setCursor(0, 22);
    oled.print("TIDAK ADA");
    oled.setCursor(0, 42);
    oled.print("SINYAL");
    oled.display();
    return;
  }

  // Angka duty besar di tengah layar.
  oled.setTextSize(3);
  oled.setCursor(0, 16);
  oled.print(dutyPersen, 1);
  oled.print("%");

  // Frekuensi di bawah angka duty.
  oled.setTextSize(1);
  oled.setCursor(0, 44);
  oled.print("FREQ: ");
  oled.print(teksFrekuensi);

  // Bilah duty 0-100% di baris bawah.
  uint8_t lebarBilah = (uint8_t)(dutyPersen * 122.0f / 100.0f);
  oled.drawRect(0, 54, 122, 9, SSD1306_WHITE);
  if (lebarBilah > 0) {
    oled.fillRect(1, 55, lebarBilah, 7, SSD1306_WHITE);
  }
  oled.display();
}

// ---------- kirim hasil ke Serial Monitor ----------
void kirimSerial() {
  char teksFrekuensi[12];
  formatFrekuensi(frekuensiHz, teksFrekuensi, sizeof(teksFrekuensi));
  if (!adaSinyal) {
    Serial.println("Tidak ada sinyal di GPIO34");
    return;
  }
  Serial.print("Duty: ");
  Serial.print(dutyPersen, 1);
  Serial.print("% | Frekuensi: ");
  Serial.println(teksFrekuensi);
}

// ---------- bunyi buzzer sekali bila duty melewati ambang ----------
void cekBuzzer() {
  if (adaSinyal && dutyPersen >= AMBANG_BUZZER_PERSEN) {
    digitalWrite(PIN_BUZZER, HIGH);
    delay(DURASI_BUNYI_MS);
    digitalWrite(PIN_BUZZER, LOW);
  }
}

void setup() {
  Serial.begin(BAUD_SERIAL);
  pinMode(PIN_SINYAL, INPUT);  // pull-down 10k eksternal ke GND
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_LED, LOW);
  digitalWrite(PIN_BUZZER, LOW);

  Wire.begin(PIN_SDA_OLED, PIN_SCL_OLED);
  if (!oled.begin(SSD1306_SWITCHCAPVCC, ALAMAT_OLED)) {
    Serial.println("OLED tidak ditemukan di 0x3C - cek wiring I2C");
    while (true) {
      delay(1000);
    }
  }
  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextSize(2);
  oled.setCursor(0, 10);
  oled.print("Pengukur");
  oled.setCursor(0, 32);
  oled.print("Duty PWM");
  oled.display();
  delay(1500);

  Serial.println("Pengukur duty cycle siap - beri sinyal 0-3,3 V ke GPIO34");
}

void loop() {
  ukurDutyCycle();
  digitalWrite(PIN_LED, adaSinyal ? HIGH : LOW);
  tampilkanOled();
  kirimSerial();
  cekBuzzer();
}
