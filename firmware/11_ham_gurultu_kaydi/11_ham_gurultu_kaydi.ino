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

  uint32_t gecen = millis() - bas;
  if (gecen >= SURE_S * 1000) {
    bitti = true;
    Serial.printf("# BITTI ornek: %lu, sure_ms: %lu, ornek/s: %.1f, fifo_tasmasi: %lu\n",
                  (unsigned long)ornek, (unsigned long)gecen, ornek * 1000.0 / gecen, (unsigned long)tasma);
  }
}
