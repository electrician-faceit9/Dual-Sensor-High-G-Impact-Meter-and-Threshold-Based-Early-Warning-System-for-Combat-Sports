// DARBE VERİCİ (ortak sözleşme, protokol sürümü 1)
// ADXL375'i (SPI, 3200 Hz, FIFO) ve MPU6050 jiroskobunu (I2C, 1 kHz) okur. Bileşke ivme tetik
// eşiğini aşınca tetikten önceki 160 + sonraki 320 = 480 örneklik pencereyi alır, ÖZET'i
// hesaplar (hesap.h) ve ESP-NOW ile 1 ÖZET + 26 HAM parça gönderir. 1 s'de bir DURUM gönderir.
// Sözleşme: bitirme-sinyal-isleme README "Arayüz sözleşmesi"; paket yapıları protokol.h'de.
//
// 04_sensor_paket_verici'den farkları:
//   - TEST paketi (bit4) ve yankı/RTT ölçümü yok; yerine DURUM (0x02) paketi.
//   - Açılışta ofset ölçülmüyor: sabit kalibrasyon (OFSET_LSB, LSB_PER_G). 6 yönlü kalibrasyon
//     yapılınca bu iki satır ve iki README güncellenecek.
//   - Tetik öncesi 160 örnek halka tamponda tutuluyor; HAM parçalar ham LSB taşıyor.
//   - hic15 (x10), seviye, delta_v ortak tanımla; pil gerilimi (pil bölücüsü takılınca).
//   - Yayın (broadcast) yerine alıcının MAC adresine (unicast) gönderim. Nedeni: yayında gönderim
//     geri bildirimi paketin ulaştığını göstermez; unicast'te alıcı onay (ACK) verir, verici de
//     onay gelmeyen paketi TEKRAR_MAKS kez yeniden yollar.
//   - Protokol sürümü 2: ÖZET'in sonunda ADXL375 tepe anı ve MPU6050 ivme tepesi (Hafta 6 düşürme
//     denemesinde iki sensörü karşılaştırmak için). MPU6050 ivmesi ±16 g'de doyar; 1 kHz ve
//     184 Hz filtreyle okunduğu için kısa darbelerde ADXL375'ten düşük tepe vermesi beklenir.
//   - zaman_damgasi_us: tetik örneğinin FIFO'dan okunduğu an değil, örneğin alındığı tahmini an
//     (okuma anı - arkasında FIFO'da bekleyen örnek sayısı x 1/3190 s).
//
// Bir olayın penceresi dolduktan sonra hesap ve 27 paketin gönderimi bitene kadar yeni tetik
// başlatılmaz; bu sürede eşiği aşan durumlar "bastirilan" olarak sayılır (seri port satırı).
//
// Seri port (vericinin kendi USB'si, bilgisayar programı bunu okumaz): '#' ile başlayan bilgi
// satırları, 5 s'de bir sayaçlar ve her olay için bir satır.
// Arduino-ESP32 çekirdeği 3.x için yazıldı. Kart: ESP32C3 Dev Module, USB CDC On Boot: Enabled.
//
// Bağlantı (ESP32-C3 SuperMini):
//   ADXL375: SCL→GPIO4 (SCK), SDO→GPIO5 (MISO), SDA→GPIO6 (MOSI), CS→GPIO7, VIN→3V3, GND→GND
//   MPU6050: SDA→GPIO8, SCL→GPIO9, AD0→GND (0x68), VCC→3V3, GND→GND

#include <WiFi.h>
#include <esp_now.h>
#include <esp_idf_version.h>
#include <SPI.h>
#include <Wire.h>
#include "protokol.h"
#include "hesap.h"

// ESP-NOW gönderim geri bildiriminin ilk parametresi çekirdek 3.3 (ESP-IDF 5.5) ile değişti.
// Tür adı burada, ilk fonksiyondan ÖNCE tanımlı olmalı (Arduino IDE prototipleri oraya ekliyor).
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 5, 0)
typedef wifi_tx_info_t GonderimBilgisi;
#else
typedef uint8_t GonderimBilgisi;
#endif

// ======================= Ayarlar =======================
const uint8_t CIHAZ_ID = 1;
// Alıcı kartın MAC adresi (Hafta 5 alıcı logundaki değer). Başka bir alıcı kart kullanılırsa
// 10_cerceveli_alici'de METIN_YAZ = true yapıp açılışta basılan MAC'i buraya yaz.
uint8_t ALICI_MAC[6] = {0x48, 0xF6, 0xEE, 0x12, 0x9D, 0xA8};

const float    TETIK_ESIK_G = 10.0;  // sözleşme: 10 g (doğrulanmalı). Hedef 8 g, yanlış alarm testi bekliyor
const double   DV_ESIK_G    = 2.0;   // GEÇİCİ algoritma parametresi (yazılım ekibiyle aynı), ölçüm değil
const double   SARI_G = 66.0, KIRMIZI_G = 106.0;   // seviye, tepe ivme [7], [8] (donanım README)
const double   OFSET_LSB[3] = {6.96, 9.40, -7.55};
const double   LSB_PER_G[3] = {19.946, 19.451, 19.908};
const int16_t  A_DOYMA_LSB  = 4000;  // GEÇİCİ: gerçek tavan ölçülecek
const uint32_t DURUM_MS     = 1000;
const int      TEKRAR_MAKS  = 3;     // onaysız paket için en çok yeniden gönderim (tasarım tercihi)
const float    ORNEK_US_OLCULEN = 1e6f / 3190.0f;  // zaman düzeltmesi için ölçülen hız (3187–3194 örnek/s)

// Pil: SuperMini'de pil ölçüm devresi yok. Pilden bir gerilim bölücüyle ADC'li bir pine
// (GPIO0 ya da GPIO1; GPIO2 açılış pini) bağlanınca PIL_PIN ve BOLUCU_ORAN yazılır.
const int      PIL_PIN      = -1;    // -1: pil ölçülmüyor, pil_mv = 0
const float    BOLUCU_ORAN  = 2.0;   // (R1 + R2) / R2: ___
const uint16_t DUSUK_PIL_MV = 0;     // 0: düşük pil bayrağı kapalı. Eşik: ___

// ======================= ADXL375 (SPI) =======================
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

// ======================= MPU6050 (I2C) =======================
const int PIN_SDA = 8, PIN_SCL = 9;
const uint8_t M_ADR = 0x68;
const uint8_t M_SMPLRT_DIV = 0x19, M_CONFIG = 0x1A, M_GYRO_CONFIG = 0x1B, M_ACCEL_CONFIG = 0x1C,
              M_INT_ENABLE = 0x38, M_INT_STATUS = 0x3A, M_ACCEL_XOUT_H = 0x3B, M_PWR_MGMT_1 = 0x6B,
              M_WHO_AM_I = 0x75;

void mYaz(uint8_t reg, uint8_t v) {
  Wire.beginTransmission(M_ADR); Wire.write(reg); Wire.write(v); Wire.endTransmission();
}
uint8_t mOku(uint8_t reg) {
  Wire.beginTransmission(M_ADR); Wire.write(reg); Wire.endTransmission(false);
  Wire.requestFrom(M_ADR, (uint8_t)1);
  return Wire.available() ? Wire.read() : 0xFF;
}
// İvme (3), sıcaklık (1), jiro (3): 0x3B'den 14 bayt
bool mOku14(int16_t v[7]) {
  Wire.beginTransmission(M_ADR); Wire.write(M_ACCEL_XOUT_H);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(M_ADR, (uint8_t)14) != 14) return false;
  for (int i = 0; i < 7; i++) { uint8_t h = Wire.read(), l = Wire.read(); v[i] = (int16_t)((h << 8) | l); }
  return true;
}

// ======================= Tampon ve olay =======================
// MPU6050 ivmesi: düşürme denemesinde ADXL375 ile karşılaştırmak için (±16 g, 1 kHz, ~256 ms)
struct MpuOrnek { uint32_t t; int16_t ax, ay, az; };
const uint32_t MPU_HALKA = 256;
MpuOrnek mpuHalka[MPU_HALKA];
uint32_t mpuToplam = 0;
const float MPU_LSB_PER_G = 2048.0f;     // ±16 g, veri sayfası değeri; kalibre edilmedi
uint16_t olayMpuTepe = 0; int32_t olayMpuDt = 0; uint8_t olayMpuBayrak = MPU_ORNEK_YOK;

// Olay penceresine (tetikten 160 örnek önce .. 320 örnek sonra) denk gelen MPU örneklerinin tepesi
void mpuPencereTepesi(uint32_t tetik) {
  const int32_t once = (int32_t)(ON_TETIK_ORNEK * ORNEK_US_OLCULEN);
  const int32_t sonra = (int32_t)(SON_TETIK_ORNEK * ORNEK_US_OLCULEN);
  float tepe2 = -1; int32_t dt = 0; bool doydu = false; uint32_t say = 0;
  uint32_t kac = mpuToplam < MPU_HALKA ? mpuToplam : MPU_HALKA;
  for (uint32_t k = 0; k < kac; k++) {
    const MpuOrnek &m = mpuHalka[(mpuToplam - 1 - k) & (MPU_HALKA - 1)];
    int32_t d = (int32_t)(m.t - tetik);
    if (d < -once || d > sonra) continue;
    say++;
    const int16_t v[3] = {m.ax, m.ay, m.az};
    float t2 = 0;
    for (int e = 0; e < 3; e++) {
      if (v[e] >= 32767 || v[e] <= -32768) doydu = true;
      float g = v[e] / MPU_LSB_PER_G; t2 += g * g;
    }
    if (t2 > tepe2) { tepe2 = t2; dt = d; }
  }
  olayMpuBayrak = (doydu ? MPU_IVME_DOYDU : 0) | (say == 0 ? MPU_ORNEK_YOK : 0);
  olayMpuTepe = say ? (uint16_t)lrintf(sqrtf(tepe2) * 100) : 0;
  olayMpuDt = say ? dt : 0;
}
const uint32_t HALKA = 512;                // >= 480, 2'nin kuvveti
HamOrnek halka[HALKA];
uint32_t toplamOrnek = 0;                  // açılıştan beri alınan ADXL örneği
int16_t sonGyro[3] = {0, 0, 0};            // her ADXL örneğine son okunan jiro değeri konur

enum Durum { BEKLE, TOPLA, HESAP, GONDER };
Durum durum = BEKLE;
uint32_t tetikOrnek = 0, tetikUs = 0;      // tetik örneğinin numarası ve tahmini anı
HamOrnek pencere[TOPLAM_ORNEK];
OlayHesap hesap;
HesapAyar ayar;
uint32_t hesapBasUs = 0, hesapSureUs = 0;
uint32_t sonTasmaOrnek = 0xFFFFFFFF;       // son FIFO taşmasının olduğu örnek numarası
bool durumTasma = false;                   // son DURUM'dan beri taşma oldu mu

// ======================= ESP-NOW gönderim =======================
uint16_t sira = 0;                         // ÖZET ve DURUM ortak sayacı
volatile bool gonderimBekliyor = false;
volatile bool sonGonderimBasarili = false;

void gonderildi(const GonderimBilgisi *bilgi, esp_now_send_status_t st) {
  sonGonderimBasarili = (st == ESP_NOW_SEND_SUCCESS);
  gonderimBekliyor = false;
}

uint32_t gonderimUs = 0;                   // son esp_now_send anı (geri bildirim gelmezse zaman aşımı)
const uint32_t GERI_BILDIRIM_ZAMAN_ASIMI_US = 50000;
uint8_t gidenPaket[ESPNOW_MAKS_BAYT];
uint16_t gidenN = 0;
int tekrar = 0;
int olayPaketNo = 0;                       // 0 = ÖZET, 1..26 = HAM parça 0..25
uint16_t olaySira = 0;
bool durumGidiyor = false;

uint32_t olaySayisi = 0, bastirilan = 0, paketTamam = 0, paketTekrar = 0, paketVazgecilen = 0,
         sendHatasi = 0, zamanAsimi = 0, durumSayisi = 0;

void yolla(const void *p, uint16_t n) {
  memcpy(gidenPaket, p, n); gidenN = n; tekrar = 0;
  gonderimBekliyor = true; gonderimUs = micros();
  if (esp_now_send(ALICI_MAC, gidenPaket, gidenN) != ESP_OK) {
    gonderimBekliyor = false; sonGonderimBasarili = false; sendHatasi++;
  }
}
// Gönderim sonucu geldiyse: başarısızsa yeniden dener. Paket işi bittiyse true döner.
bool gonderimBitti() {
  if (gonderimBekliyor) {
    if (micros() - gonderimUs < GERI_BILDIRIM_ZAMAN_ASIMI_US) return false;
    gonderimBekliyor = false; sonGonderimBasarili = false; zamanAsimi++;   // geri bildirim hiç gelmedi
  }
  if (sonGonderimBasarili) { paketTamam++; return true; }
  if (tekrar < TEKRAR_MAKS) {
    tekrar++; paketTekrar++;
    gonderimBekliyor = true; gonderimUs = micros();
    if (esp_now_send(ALICI_MAC, gidenPaket, gidenN) != ESP_OK) {
      gonderimBekliyor = false; sonGonderimBasarili = false; sendHatasi++;
    }
    return false;
  }
  paketVazgecilen++;
  return true;
}

uint16_t pilOku() {
  if (PIL_PIN < 0) return 0;
  return (uint16_t)(analogReadMilliVolts(PIL_PIN) * BOLUCU_ORAN);
}
uint8_t pilBayrak(uint16_t mv) { return (DUSUK_PIL_MV > 0 && mv > 0 && mv < DUSUK_PIL_MV) ? BAYRAK_DUSUK_PIL : 0; }

// ======================= Kurulum =======================
void dur(const char *m) { Serial.println(m); while (true) delay(1000); }

void setup() {
  Serial.begin(115200);
  delay(1500);

  for (int k = 0; k < 3; k++) { ayar.ofsetLsb[k] = OFSET_LSB[k]; ayar.lsbPerG[k] = LSB_PER_G[k]; }
  ayar.jiroDpsPerLsb = 1.0 / 16.4;
  ayar.tetikEsikG = TETIK_ESIK_G;
  ayar.dvEsikG = DV_ESIK_G;
  ayar.adxlTavanLsb = A_DOYMA_LSB;
  ayar.sariG = SARI_G; ayar.kirmiziG = KIRMIZI_G;

  WiFi.mode(WIFI_STA);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
  Serial.printf("# Verici MAC: %s\n", WiFi.macAddress().c_str());
  if (esp_now_init() != ESP_OK) dur("# HATA: ESP-NOW baslatilamadi");
  esp_now_register_send_cb(gonderildi);
  esp_now_peer_info_t es = {};
  memcpy(es.peer_addr, ALICI_MAC, 6); es.channel = 0; es.ifidx = WIFI_IF_STA; es.encrypt = false;
  if (esp_now_add_peer(&es) != ESP_OK) dur("# HATA: alici eklenemedi");
  Serial.printf("# Alici MAC: %02X:%02X:%02X:%02X:%02X:%02X (unicast)\n",
                ALICI_MAC[0], ALICI_MAC[1], ALICI_MAC[2], ALICI_MAC[3], ALICI_MAC[4], ALICI_MAC[5]);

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
  aYaz(A_POWER_CTL, 0x08);   // ölçüm

  Wire.begin(PIN_SDA, PIN_SCL, 400000);
  uint8_t who = mOku(M_WHO_AM_I);
  Serial.printf("# MPU6050 WHO_AM_I = 0x%02X (beklenen 0x68)\n", who);
  if (who != 0x68) dur("# HATA: MPU6050 WHO_AM_I yanlis");
  mYaz(M_PWR_MGMT_1, 0x01); delay(100);
  mYaz(M_CONFIG, 0x01); mYaz(M_SMPLRT_DIV, 0x00);   // 1 kHz
  mYaz(M_GYRO_CONFIG, 0x18); mYaz(M_ACCEL_CONFIG, 0x18);
  mYaz(M_INT_ENABLE, 0x01);
  delay(50);

  while (aOku(A_FIFO_STATUS) & 0x3F) { int16_t a, b, c; aOkuXYZ(a, b, c); }
  aOku(A_INT_SOURCE);
  Serial.printf("# tetik: %.1f g | pencere: %d + %d ornek | DURUM: %lu ms | tekrar: %d | "
                "kalibrasyon: ofset %.1f/%.1f/%.1f LSB, %.1f LSB/g\n",
                TETIK_ESIK_G, ON_TETIK_ORNEK, SON_TETIK_ORNEK, (unsigned long)DURUM_MS, TEKRAR_MAKS,
                OFSET_LSB[0], OFSET_LSB[1], OFSET_LSB[2], LSB_PER_G[0]);
}

// ======================= Ana döngü =======================
void loop() {
  static uint32_t sonDurum = millis(), sonRapor = millis(), sonAdxl = 0, mpuSayac = 0, sonMpu = 0, mpuHata = 0;

  // 1) ADXL375 FIFO: örnekleri halkaya yaz, tetiği ara
  if (aOku(A_INT_SOURCE) & 0x01) { sonTasmaOrnek = toplamOrnek; durumTasma = true; }
  uint32_t t0 = micros();
  int n = aOku(A_FIFO_STATUS) & 0x3F;
  for (int k = 0; k < n; k++) {
    int16_t x, y, z;
    aOkuXYZ(x, y, z);
    HamOrnek &h = halka[toplamOrnek & (HALKA - 1)];
    h.ax = x; h.ay = y; h.az = z;
    h.gx = sonGyro[0]; h.gy = sonGyro[1]; h.gz = sonGyro[2];
    uint32_t bu = toplamOrnek++;

    if (durum == BEKLE || durum == HESAP || durum == GONDER) {
      float gx = (x - (float)OFSET_LSB[0]) / (float)LSB_PER_G[0];
      float gy = (y - (float)OFSET_LSB[1]) / (float)LSB_PER_G[1];
      float gz = (z - (float)OFSET_LSB[2]) / (float)LSB_PER_G[2];
      if (gx * gx + gy * gy + gz * gz >= TETIK_ESIK_G * TETIK_ESIK_G) {
        if (durum == BEKLE && bu >= ON_TETIK_ORNEK) {
          durum = TOPLA; tetikOrnek = bu;
          tetikUs = t0 - (uint32_t)((n - 1 - k) * ORNEK_US_OLCULEN);
        } else if (durum != BEKLE) {
          static uint32_t sonBastirilan = 0;     // aynı aşımı tekrar tekrar sayma
          if (bu - sonBastirilan > SON_TETIK_ORNEK) bastirilan++;
          sonBastirilan = bu;
        }
      }
    }
    if (durum == TOPLA && toplamOrnek >= tetikOrnek + SON_TETIK_ORNEK) {
      uint32_t bas = tetikOrnek - ON_TETIK_ORNEK;
      for (int i = 0; i < TOPLAM_ORNEK; i++) pencere[i] = halka[(bas + i) & (HALKA - 1)];
      hesap.baslat(pencere, ayar);
      mpuPencereTepesi(tetikUs);           // MPU halkası ~256 ms tutar; pencere biter bitmez al
      hesapBasUs = micros();
      durum = HESAP;
    }
  }
  sonAdxl += n;

  // 2) MPU6050 (veri hazırsa): jiro son değer olarak HAM'e, ivme ayrı halkaya
  if (mOku(M_INT_STATUS) & 0x01) {
    int16_t v[7];
    uint32_t tm = micros();
    if (mOku14(v)) {
      sonGyro[0] = v[4]; sonGyro[1] = v[5]; sonGyro[2] = v[6];
      MpuOrnek &m = mpuHalka[mpuToplam & (MPU_HALKA - 1)];
      m.t = tm; m.ax = v[0]; m.ay = v[1]; m.az = v[2];
      mpuToplam++; mpuSayac++;
    } else mpuHata++;
  }

  // 3) Hesap: her döngüde bir küçük adım (FIFO taşmasın). Bitince, giden DURUM varsa onu bekle.
  static bool hesapBitti = false;
  if (durum == HESAP && !hesapBitti && hesap.adim()) { hesapBitti = true; hesapSureUs = micros() - hesapBasUs; }
  if (durum == HESAP && hesapBitti && !durumGidiyor && !gonderimBekliyor) {
    hesapBitti = false;
    bool tasma = sonTasmaOrnek != 0xFFFFFFFF && sonTasmaOrnek + ON_TETIK_ORNEK >= tetikOrnek &&
                 sonTasmaOrnek <= tetikOrnek + SON_TETIK_ORNEK;
    uint16_t pil = pilOku();
    OzetPaket p;
    olaySira = sira++;
    ozetDoldur(p, CIHAZ_ID, olaySira, tetikUs, hesap.sonuc(),
               (tasma ? BAYRAK_TAMPON_TASTI : 0) | pilBayrak(pil), pil);
    p.mpu_tepe_ivme = olayMpuTepe; p.mpu_tepe_dt_us = olayMpuDt; p.mpu_bayrak = olayMpuBayrak;
    olaySayisi++;
    const HesapSonuc &s = hesap.sonuc();
    Serial.printf("# OLAY sira=%u t=%lu us tepe=%.2f g hic15=%.1f dv=%.3f m/s sure=%u us seviye=%u "
                  "bayrak=0x%02X | MPU tepe=%.2f g%s | hesap %lu us, HIC taranan %d/479\n",
                  olaySira, (unsigned long)tetikUs, s.tepe_g, s.hic, s.dv_m_s, s.sure_us, s.seviye,
                  p.bayraklar, olayMpuTepe / 100.0, (olayMpuBayrak & MPU_IVME_DOYDU) ? " (DOYDU)" : "",
                  (unsigned long)hesapSureUs, hesap.taranan);
    durum = GONDER; olayPaketNo = 0;
    yolla(&p, sizeof(p));
  }

  // 4) Olay paketleri: ÖZET, sonra 26 HAM parça; her biri onaylanınca sıradaki
  if (durum == GONDER && gonderimBitti()) {
    olayPaketNo++;
    if (olayPaketNo <= PARCA_TOPLAM) {
      HamPaket hp;
      uint16_t L = hamParcaDoldur(hp, olaySira, (uint8_t)(olayPaketNo - 1), tetikUs, pencere);
      yolla(&hp, L);
    } else {
      durum = BEKLE;
      // pencere dolduktan sonra yeni tetiğin kapalı kaldığı süre (hesap + 27 paket)
      Serial.printf("# OLAY sira=%u gonderildi: tetik kapali %lu us\n", olaySira,
                    (unsigned long)(micros() - hesapBasUs));
    }
  }

  // 5) DURUM: olay gönderilmiyorken 1 s'de bir
  if (durumGidiyor && gonderimBitti()) durumGidiyor = false;
  if (durum != GONDER && !durumGidiyor && !gonderimBekliyor && millis() - sonDurum >= DURUM_MS) {
    sonDurum = millis();
    uint16_t pil = pilOku();
    DurumPaket d = {PROTOKOL_SURUMU, TIP_DURUM, CIHAZ_ID, sira++, (uint32_t)micros(), pil,
                    (uint8_t)((durumTasma ? BAYRAK_TAMPON_TASTI : 0) | pilBayrak(pil))};
    durumTasma = false;
    durumSayisi++;
    yolla(&d, sizeof(d));
    durumGidiyor = true;
  }

  // 6) 5 s'lik durum satırı (vericinin kendi seri portu)
  if (millis() - sonRapor >= 5000) {
    float sure = (millis() - sonRapor) / 1000.0;
    sonRapor = millis();
    Serial.printf("# adxl ornek/s: %.1f, mpu ornek/s: %.1f, mpu_hata: %lu | olay: %lu, bastirilan: %lu, "
                  "durum: %lu | paket tamam: %lu, tekrar: %lu, vazgecilen: %lu, send_hatasi: %lu, zaman_asimi: %lu\n",
                  sonAdxl / sure, (mpuSayac - sonMpu) / sure, (unsigned long)mpuHata,
                  (unsigned long)olaySayisi, (unsigned long)bastirilan, (unsigned long)durumSayisi,
                  (unsigned long)paketTamam, (unsigned long)paketTekrar, (unsigned long)paketVazgecilen,
                  (unsigned long)sendHatasi, (unsigned long)zamanAsimi);
    sonAdxl = 0; sonMpu = mpuSayac;
  }
}
