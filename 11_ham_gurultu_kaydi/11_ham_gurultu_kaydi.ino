// HAM GÜRÜLTÜ KAYDI (ADXL375, masada hareketsiz)
// ADXL375'i 3200 Hz'de FIFO ile okur ve SURE_S saniye boyunca HER örneği ham LSB olarak
// (kalibrasyon ve ofset uygulanmadan) CSV satırı yazar: ax,ay,az
// Amaç: yazılım ekibinin simülatörünü gerçek gürültüye göre ayarlaması (Hafta 5'te durağan
// gürültü veri sayfasının 3,6–5 katı çıkmıştı).
//
// Kullanım:
//   1. Kartı masaya Z ekseni yukarı bakacak şekilde koy, kablolara dokunma, masayı sarsma.
//   2. Kodu yükle, Arduino IDE seri monitörünü KAPAT.
//   3. python araclar\seri_kaydet.py COM7 gurultu_3200hz.csv --sessiz
//   4. Kartın RST düğmesine bas. 3 s sonra kayıt başlar, SURE_S saniye sürer, sonunda
//      "# BITTI" satırı gelir; sonra Ctrl+C.
// Kayıt geçerli mi? Son satırdaki fifo_tasmasi 0 olmalı. 0 değilse örnek kaçmıştır (bilgisayar
// yetişemedi): dosyayı kullanma, haber ver.
//
// Bağlantı: ADXL375 SCL→GPIO4, SDO→GPIO5, SDA→GPIO6, CS→GPIO7, VIN→3V3, GND→GND
// Arduino-ESP32 çekirdeği 3.x. Kart: ESP32C3 Dev Module, USB CDC On Boot: Enabled.

#include <SPI.h>
#include <Wire.h>

// MPU_ACIK = true: MPU6050 09'daki gibi uyandırılır ve 1 kHz'de okunur (değerler kaydedilmez).
// Neden: 7 Aralık 2026'da MPU kapalıyken (bu kod) ADXL375 gürültüsü 13.6/14.3/20.4 LSB çıktı;
// MPU'nun çalıştığı 09 ve 12 kayıtlarında 5–8 LSB idi. Bu ayar, farkın MPU'nun durumundan
// gelip gelmediğini ayırmak için.
const bool MPU_ACIK = true;
const int PIN_SDA = 8, PIN_SCL = 9;
const uint8_t M_ADR = 0x68;
void mYaz(uint8_t reg, uint8_t v) {
  Wire.beginTransmission(M_ADR); Wire.write(reg); Wire.write(v); Wire.endTransmission();
}
uint8_t mOku(uint8_t reg) {
  Wire.beginTransmission(M_ADR); Wire.write(reg); Wire.endTransmission(false);
  Wire.requestFrom(M_ADR, (uint8_t)1);
  return Wire.available() ? Wire.read() : 0xFF;
}

const uint32_t SURE_S = 60;
const uint32_t BEKLE_MS = 3000;

const int PIN_SCK = 4, PIN_MISO = 5, PIN_MOSI = 6, PIN_CS = 7;
SPISettings spiAyar(2000000, MSBFIRST, SPI_MODE3);
const uint8_t A_DEVID = 0x00, A_BW_RATE = 0x2C, A_POWER_CTL = 0x2D, A_INT_SOURCE = 0x30,
              A_DATA_FORMAT = 0x31, A_DATAX0 = 0x32, A_FIFO_CTL = 0x38, A_FIFO_STATUS = 0x39;

void aYaz(uint8_t reg, uint8_t v) {
  SPI.beginTransaction(spiAyar); digitalWrite(PIN_CS, LOW);
  SPI.transfer(reg & 0x3F); SPI.transfer(v);
  digitalWrite(PIN_CS, HIGH); SPI.endTransaction();
}
uint8_t aOku(uint8_t reg) {
  SPI.beginTransaction(spiAyar); digitalWrite(PIN_CS, LOW);
  SPI.transfer(0x80 | (reg & 0x3F)); uint8_t v = SPI.transfer(0x00);
  digitalWrite(PIN_CS, HIGH); SPI.endTransaction();
  return v;
}
void aOkuXYZ(int16_t &x, int16_t &y, int16_t &z) {
  uint8_t b[6];
  SPI.beginTransaction(spiAyar); digitalWrite(PIN_CS, LOW);
  SPI.transfer(0xC0 | A_DATAX0);
  for (int i = 0; i < 6; i++) b[i] = SPI.transfer(0x00);
  digitalWrite(PIN_CS, HIGH); SPI.endTransaction();
  delayMicroseconds(5);
  x = (int16_t)((b[1] << 8) | b[0]);
  y = (int16_t)((b[3] << 8) | b[2]);
  z = (int16_t)((b[5] << 8) | b[4]);
}

void dur(const char *m) { Serial.println(m); while (true) delay(1000); }

void setup() {
  Serial.begin(115200);
  delay(1500);
  pinMode(PIN_CS, OUTPUT); digitalWrite(PIN_CS, HIGH);
  SPI.begin(PIN_SCK, PIN_MISO, PIN_MOSI, PIN_CS);
  delay(10);
  uint8_t devid = aOku(A_DEVID);
  Serial.printf("# ADXL375 DEVID = 0x%02X (beklenen 0xE5)\n", devid);
  if (devid != 0xE5) dur("# HATA: ADXL375 DEVID yanlis");
  aYaz(A_POWER_CTL, 0x00);
  aYaz(A_DATA_FORMAT, 0x0B);
  aYaz(A_BW_RATE, 0x0F);     // 3200 Hz
  aYaz(A_FIFO_CTL, 0x90);    // stream, watermark 16
  aYaz(A_POWER_CTL, 0x08);
  if (MPU_ACIK) {
    Wire.begin(PIN_SDA, PIN_SCL, 400000);
    uint8_t who = mOku(0x75);
    Serial.printf("# MPU6050 acik (09 ile ayni ayar), WHO_AM_I = 0x%02X (beklenen 0x68)\n", who);
    if (who != 0x68) dur("# HATA: MPU6050 WHO_AM_I yanlis");
    mYaz(0x6B, 0x01); delay(100);
    mYaz(0x1A, 0x01); mYaz(0x19, 0x00); mYaz(0x1B, 0x18); mYaz(0x1C, 0x18); mYaz(0x38, 0x01);
  } else {
    Serial.println("# MPU6050 kapali (dokunulmadi)");
  }
  Serial.printf("# Ayar: BW_RATE=0x%02X DATA_FORMAT=0x%02X FIFO_CTL=0x%02X POWER_CTL=0x%02X\n",
                aOku(A_BW_RATE), aOku(A_DATA_FORMAT), aOku(A_FIFO_CTL), aOku(A_POWER_CTL));
  Serial.printf("# Ham LSB, kalibrasyon ve ofset yok. Tipik 20,5 LSB/g (veri sayfasi 18,4-22,6).\n");
  Serial.printf("# Kart masada, Z yukari, hareketsiz. %lu s sonra %lu s kayit.\n",
                (unsigned long)(BEKLE_MS / 1000), (unsigned long)SURE_S);
  delay(BEKLE_MS);
  while (aOku(A_FIFO_STATUS) & 0x3F) { int16_t a, b, c; aOkuXYZ(a, b, c); }
  aOku(A_INT_SOURCE);                        // eski taşma bayrağını temizle
  Serial.println("ax,ay,az");
}

void loop() {
  static uint32_t bas = millis(), ornek = 0, tasma = 0;
  static bool bitti = false;
  static char tampon[33 * 24];       // en uzun satır 21 karakter
  if (bitti) { delay(1000); return; }

  if (aOku(A_INT_SOURCE) & 0x01) tasma++;
  int n = aOku(A_FIFO_STATUS) & 0x3F;
  int L = 0;
  for (int k = 0; k < n; k++) {
    int16_t x, y, z;
    aOkuXYZ(x, y, z);
    L += snprintf(tampon + L, sizeof(tampon) - L, "%d,%d,%d\n", x, y, z);
  }
  if (L) Serial.write((const uint8_t *)tampon, L);
  ornek += n;
  if (MPU_ACIK && (mOku(0x3A) & 0x01)) {          // 09'daki gibi veri hazırsa 14 bayt oku
    Wire.beginTransmission(M_ADR); Wire.write(0x3B);
    if (Wire.endTransmission(false) == 0) { Wire.requestFrom(M_ADR, (uint8_t)14); while (Wire.available()) Wire.read(); }
  }

  uint32_t gecen = millis() - bas;
  if (gecen >= SURE_S * 1000) {
    bitti = true;
    Serial.printf("# BITTI ornek: %lu, sure_ms: %lu, ornek/s: %.1f, fifo_tasmasi: %lu\n",
                  (unsigned long)ornek, (unsigned long)gecen, ornek * 1000.0 / gecen, (unsigned long)tasma);
  }
}
