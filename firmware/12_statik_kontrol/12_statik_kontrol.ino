// STATİK KONTROL (6 yönlü)
// Kart altı konumda (+Z, -Z, +X, -X, +Y, -Y yukarı) hareketsiz dururken ADXL375 (3200 Hz, ham LSB)
// ve MPU6050 (ivme ±16 g, jiro ±2000 °/s) ortalamalarını ölçer. Yerçekimi her konumda bir eksene
// tam +1 g ya da -1 g verir; bu yüzden her eksen için:
//   ofset (LSB)       = (yukarı bakarkenki ortalama + aşağı bakarkenki ortalama) / 2
//   duyarlılık (LSB/g) = (yukarı bakarkenki ortalama - aşağı bakarkenki ortalama) / 2
// Sonunda 09_darbe_verici'ye yapıştırılacak OFSET_LSB ve LSB_PER_G satırlarını basar.
// İkinci kontrol: MPU6050 ivmesinin her konumdaki büyüklüğü (eksenleri ADXL'ye göre dönük
// olabileceği için eksen eksen değil, bileşke olarak; 2048 LSB/g ile 1 g civarı beklenir).
//
// Kullanım:
//   1. Kodu yükle, seri monitörü aç (115200, satır sonu: "Newline" ya da "Both NL & CR").
//   2. Kart her istendiğinde o konuma getir: ADXL375 modülünün üstündeki ok YUKARI baksın.
//      Breadboard'u bir kutunun ya da kitabın düz yüzüne daya; kabloları tut, sarkmasın.
//   3. Enter'a bas, ellerini çek. 2 s bekleme + OLCUM_S s ölçüm. Ölçüm bitene kadar dokunma.
//   4. Bir konumu tekrar ölçmek için "r" yazıp Enter; sıradakine geçmek için yalnız Enter.
// Bütün çıktıyı (seri monitörden kopyala ya da seri_kaydet.py ile) kaydet.
//
// Bağlantı: Hafta 5 ile aynı (ADXL375 SPI: 4/5/6/7, MPU6050 I2C: 8/9, AD0→GND).
// Arduino-ESP32 çekirdeği 3.x. Kart: ESP32C3 Dev Module, USB CDC On Boot: Enabled.

#include <SPI.h>
#include <Wire.h>

const uint32_t OLCUM_S = 10;
const uint32_t OTURMA_MS = 2000;

// ---------- ADXL375 ----------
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

// ---------- MPU6050 ----------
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
bool mOku14(int16_t v[7]) {          // ivme x,y,z, sıcaklık, jiro x,y,z
  Wire.beginTransmission(M_ADR); Wire.write(0x3B);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(M_ADR, (uint8_t)14) != 14) return false;
  for (int i = 0; i < 7; i++) { uint8_t h = Wire.read(), l = Wire.read(); v[i] = (int16_t)((h << 8) | l); }
  return true;
}

// ---------- Konumlar ----------
const char *KONUM_AD[6] = {"+Z yukari (kart duz, bilesenler ustte)", "-Z yukari (kart ters)",
                           "+X yukari (X oku yukari)", "-X yukari (X oku asagi)",
                           "+Y yukari (Y oku yukari)", "-Y yukari (Y oku asagi)"};
double aOrt[6][3], aStd[6][3], mOrt[6][3], gOrt[6][3], gStd[6][3];
uint32_t aSayi[6], tasma[6];

void dur(const char *m) { Serial.println(m); while (true) delay(1000); }

String satirBekle() {
  while (Serial.available()) Serial.read();
  String s;
  while (true) {
    if (Serial.available()) {
      char c = Serial.read();
      if (c == '\n' || c == '\r') { delay(20); while (Serial.available()) Serial.read(); return s; }
      s += c;
    }
    delay(5);
  }
}

void konumOlc(int k) {
  delay(OTURMA_MS);
  while (aOku(A_FIFO_STATUS) & 0x3F) { int16_t a, b, c; aOkuXYZ(a, b, c); }
  aOku(A_INT_SOURCE);
  double s[3] = {0, 0, 0}, s2[3] = {0, 0, 0}, ms[3] = {0, 0, 0}, gs[3] = {0, 0, 0}, gs2[3] = {0, 0, 0};
  uint32_t n = 0, mn = 0, ts = 0;
  uint32_t bas = millis();
  while (millis() - bas < OLCUM_S * 1000) {
    if (aOku(A_INT_SOURCE) & 0x01) ts++;
    int f = aOku(A_FIFO_STATUS) & 0x3F;
    for (int i = 0; i < f; i++) {
      int16_t v[3]; aOkuXYZ(v[0], v[1], v[2]);
      for (int e = 0; e < 3; e++) { s[e] += v[e]; s2[e] += (double)v[e] * v[e]; }
      n++;
    }
    if (mOku(0x3A) & 0x01) {
      int16_t m[7];
      if (mOku14(m)) {
        for (int e = 0; e < 3; e++) { ms[e] += m[e]; gs[e] += m[4 + e]; gs2[e] += (double)m[4 + e] * m[4 + e]; }
        mn++;
      }
    }
  }
  aSayi[k] = n; tasma[k] = ts;
  for (int e = 0; e < 3; e++) {
    aOrt[k][e] = s[e] / n;
    aStd[k][e] = sqrt(s2[e] / n - aOrt[k][e] * aOrt[k][e]);
    mOrt[k][e] = ms[e] / mn;
    gOrt[k][e] = gs[e] / mn;
    gStd[k][e] = sqrt(gs2[e] / mn - gOrt[k][e] * gOrt[k][e]);
  }
  Serial.printf("KONUM,%d,%s\n", k + 1, KONUM_AD[k]);
  Serial.printf("  ADXL375 ort (LSB):  X %.2f  Y %.2f  Z %.2f | std X %.1f Y %.1f Z %.1f | n %lu, fifo_tasmasi %lu\n",
                aOrt[k][0], aOrt[k][1], aOrt[k][2], aStd[k][0], aStd[k][1], aStd[k][2],
                (unsigned long)n, (unsigned long)ts);
  Serial.printf("  MPU6050 ivme (g):   X %.4f  Y %.4f  Z %.4f  (2048 LSB/g ile)\n",
                mOrt[k][0] / 2048.0, mOrt[k][1] / 2048.0, mOrt[k][2] / 2048.0);
  Serial.printf("  MPU6050 jiro (deg/s): X %.2f Y %.2f Z %.2f | std X %.2f Y %.2f Z %.2f (hareket varsa std buyur)\n",
                gOrt[k][0] / 16.4, gOrt[k][1] / 16.4, gOrt[k][2] / 16.4,
                gStd[k][0] / 16.4, gStd[k][1] / 16.4, gStd[k][2] / 16.4);
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  pinMode(PIN_CS, OUTPUT); digitalWrite(PIN_CS, HIGH);
  SPI.begin(PIN_SCK, PIN_MISO, PIN_MOSI, PIN_CS);
  delay(10);
  uint8_t devid = aOku(A_DEVID);
  Serial.printf("# ADXL375 DEVID = 0x%02X (beklenen 0xE5)\n", devid);
  if (devid != 0xE5) dur("# HATA: ADXL375 DEVID yanlis");
  aYaz(A_POWER_CTL, 0x00); aYaz(A_DATA_FORMAT, 0x0B); aYaz(A_BW_RATE, 0x0F);
  aYaz(A_FIFO_CTL, 0x90); aYaz(A_POWER_CTL, 0x08);

  Wire.begin(PIN_SDA, PIN_SCL, 400000);
  uint8_t who = mOku(0x75);
  Serial.printf("# MPU6050 WHO_AM_I = 0x%02X (beklenen 0x68)\n", who);
  if (who != 0x68) dur("# HATA: MPU6050 WHO_AM_I yanlis");
  mYaz(0x6B, 0x01); delay(100);
  mYaz(0x1A, 0x01); mYaz(0x19, 0x00); mYaz(0x1B, 0x18); mYaz(0x1C, 0x18); mYaz(0x38, 0x01);

  Serial.printf("# Statik kontrol: 6 konum, her biri %lu s (ADXL375 3200 Hz)\n", (unsigned long)OLCUM_S);
  for (int k = 0; k < 6; k++) {
    while (true) {
      Serial.printf("\n>> %d/6: Karti '%s' konumuna getir, Enter'a bas, birakip dokunma.\n", k + 1, KONUM_AD[k]);
      satirBekle();
      Serial.println("   olculuyor...");
      konumOlc(k);
      Serial.println(">> Tekrar olcmek icin r + Enter, devam icin Enter.");
      String c = satirBekle();
      if (!(c.length() && (c[0] == 'r' || c[0] == 'R'))) break;
    }
  }

  // Sonuç: + konum indeksi 0/2/4 (Z/X/Y), - konum 1/3/5
  const int arti[3] = {2, 4, 0}, eksi[3] = {3, 5, 1};   // eksen X, Y, Z için konum numaraları
  double ofs[3], duy[3];
  for (int e = 0; e < 3; e++) {
    ofs[e] = (aOrt[arti[e]][e] + aOrt[eksi[e]][e]) / 2;
    duy[e] = (aOrt[arti[e]][e] - aOrt[eksi[e]][e]) / 2;
  }
  Serial.println("\n# ===== SONUC =====");
  Serial.printf("# ADXL375 ofset (LSB):        X %.2f  Y %.2f  Z %.2f\n", ofs[0], ofs[1], ofs[2]);
  Serial.printf("# ADXL375 duyarlilik (LSB/g): X %.2f  Y %.2f  Z %.2f  (veri sayfasi 18.4-22.6, tipik 20.5)\n",
                duy[0], duy[1], duy[2]);
  Serial.printf("# ADXL375 ofset (mg):         X %.0f  Y %.0f  Z %.0f  (veri sayfasi tipik +-400 mg)\n",
                1000 * ofs[0] / duy[0], 1000 * ofs[1] / duy[1], 1000 * ofs[2] / duy[2]);
  Serial.println("# Her konumda bilesik ivme (g): ADXL375 kalibrasyonlu, ADXL375 20.5 LSB/g ve ofset 0 ile, MPU6050:");
  for (int k = 0; k < 6; k++) {
    double t = 0, t0 = 0, tm = 0;
    for (int e = 0; e < 3; e++) {
      double g = (aOrt[k][e] - ofs[e]) / duy[e]; t += g * g;
      double g0 = aOrt[k][e] / 20.5; t0 += g0 * g0;
      double gm = mOrt[k][e] / 2048.0; tm += gm * gm;
    }
    Serial.printf("#   %d %-40s %.3f  %.3f  %.3f\n", k + 1, KONUM_AD[k], sqrt(t), sqrt(t0), sqrt(tm));
  }
  Serial.println("# 09_darbe_verici'ye yapistir:");
  Serial.printf("const double   OFSET_LSB[3] = {%.2f, %.2f, %.2f};\n", ofs[0], ofs[1], ofs[2]);
  Serial.printf("const double   LSB_PER_G[3] = {%.3f, %.3f, %.3f};\n", duy[0], duy[1], duy[2]);
  Serial.println("# BITTI");
}

void loop() { delay(1000); }
