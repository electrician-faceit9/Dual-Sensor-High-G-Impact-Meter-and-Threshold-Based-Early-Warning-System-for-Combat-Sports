// protokol.h - Ortak paket sözleşmesi, protokol sürümü 2 (kart tarafı)
// Sürüm 2 (Hafta 6): ÖZET'in SONUNA 9 bayt eklendi (ADXL375 tepe anı, MPU6050 ivme tepesi).
// Sürüm 1 okuyucusu ilk 29 baytı aynen okur, fazlasını ek_baytlar olarak saklar.
//
// Kaynak: yazılım ekibinin README'si "Arayüz sözleşmesi" ve donanım README'si "5. Kablosuz paket
// sözleşmesi". Python karşılığı: bitirme-sinyal-isleme/src/darbe/protokol.py
// Bu dosyanın AYNI kopyası 09_darbe_verici ve 10_cerceveli_alici klasörlerinde var
// (Arduino IDE bir taslağa başka klasördeki .h dosyasını almıyor). Değişirse ikisini de değiştir.
//
// Kurallar: little-endian, packed (dolgu yok); 1. bayt protokol_surumu, 2. bayt paket_tipi.
// Yeni alan gerekirse paketin SONUNA eklenir ve PROTOKOL_SURUMU artar.

#pragma once
#include <stdint.h>
#include <stddef.h>

#define PROTOKOL_SURUMU 2

#define TIP_OZET  0x01
#define TIP_DURUM 0x02
#define TIP_HAM   0x03

// bayraklar (ÖZET ve DURUM'da aynı). bit4-7 ayrılmış.
#define BAYRAK_ADXL_DOYDU   0x01
#define BAYRAK_MPU_DOYDU    0x02
#define BAYRAK_DUSUK_PIL    0x04
#define BAYRAK_TAMPON_TASTI 0x08

#define ESPNOW_MAKS_BAYT 250
#define HAM_BASLIK_BAYT  13
#define ORNEK_BAYT       12
#define PARCA_MAKS_ORNEK ((ESPNOW_MAKS_BAYT - HAM_BASLIK_BAYT) / ORNEK_BAYT)   // 19

// Sürüm 1 sabitleri (pakette gönderilmez)
#define ORNEKLEME_HZ   3200
#define ON_TETIK_ORNEK 160
#define SON_TETIK_ORNEK 320
#define TOPLAM_ORNEK   (ON_TETIK_ORNEK + SON_TETIK_ORNEK)                       // 480
#define PARCA_TOPLAM   ((TOPLAM_ORNEK + PARCA_MAKS_ORNEK - 1) / PARCA_MAKS_ORNEK) // 26

// 0x01 Darbe olayı (ÖZET) - 29 bayt
typedef struct __attribute__((packed)) {
  uint8_t  protokol_surumu;     // 1
  uint8_t  paket_tipi;          // 0x01
  uint8_t  cihaz_id;
  uint16_t sira_no;             // ÖZET ve DURUM ortak sayaç; HAM'deki olay_no ile aynı
  uint32_t zaman_damgasi_us;    // tetik örneğinin (eşiği ilk aşan örnek) tahmini anı
  uint16_t tepe_ivme_bilesik;   // 0,01 g
  int16_t  tepe_ivme_x;         // 0,01 g, tepe anındaki eksen değerleri
  int16_t  tepe_ivme_y;
  int16_t  tepe_ivme_z;
  uint16_t tepe_acisal_hiz;     // 0,1 °/s
  uint16_t darbe_suresi_us;     // µs
  uint16_t delta_v;             // mm/s
  uint16_t hic15;               // HIC15 x 10 (0,1 çözünürlük)
  uint8_t  seviye;              // 0 Yeşil, 1 Sarı, 2 Kırmızı
  uint8_t  bayraklar;
  uint16_t pil_mv;              // mV
  // ---- sürüm 2 ekleri (Hafta 6 düşürme denemesi: iki sensörün karşılaştırması) ----
  uint16_t adxl_tepe_ornek;     // tepe bileşkenin pencere içindeki sırası (0..479; tetik = 160)
  uint16_t mpu_tepe_ivme;       // 0,01 g, MPU6050 ivme bileşkesi (±16 g, 2048 LSB/g, ofset yok)
  int32_t  mpu_tepe_dt_us;      // MPU6050 tepesinin okunduğu an - zaman_damgasi_us
  uint8_t  mpu_bayrak;          // bit0 MPU6050 ivmesi doydu (±16 g), bit1 pencerede MPU örneği yok
} OzetPaket;

#define OZET_V1_BAYT 29
#define MPU_IVME_DOYDU 0x01
#define MPU_ORNEK_YOK  0x02

// 0x02 Durum (periyodik) - 12 bayt
typedef struct __attribute__((packed)) {
  uint8_t  protokol_surumu;
  uint8_t  paket_tipi;          // 0x02
  uint8_t  cihaz_id;
  uint16_t sira_no;
  uint32_t zaman_damgasi_us;    // gönderim anı
  uint16_t pil_mv;
  uint8_t  bayraklar;
} DurumPaket;

// 0x03 HAM parça - 13 bayt başlık + n x 12 bayt örnek
typedef struct __attribute__((packed)) {
  int16_t ax, ay, az;           // ADXL375 ham LSB (kalibre edilmemiş)
  int16_t gx, gy, gz;           // MPU6050 jiro ham LSB, son okunan değer tutulur
} HamOrnek;

typedef struct __attribute__((packed)) {
  uint8_t  protokol_surumu;
  uint8_t  paket_tipi;          // 0x03
  uint16_t olay_no;             // ÖZET.sira_no
  uint8_t  parca_no;            // 0'dan başlar
  uint8_t  parca_toplam;        // 26
  uint16_t ilk_ornek_no;        // 0..479
  uint8_t  n;                   // 1..19
  uint32_t tetik_zamani_us;     // ÖZET.zaman_damgasi_us ile birebir aynı
  HamOrnek ornek[PARCA_MAKS_ORNEK];
} HamPaket;                     // gönderilen boy: HAM_BASLIK_BAYT + n * ORNEK_BAYT

static_assert(sizeof(OzetPaket) == 38, "OZET (surum 2) 38 bayt olmali");
static_assert(offsetof(OzetPaket, adxl_tepe_ornek) == OZET_V1_BAYT, "surum 1 alanlari degismemeli");
static_assert(sizeof(DurumPaket) == 12, "DURUM 12 bayt olmali");
static_assert(sizeof(HamOrnek) == ORNEK_BAYT, "ornek 12 bayt olmali");
static_assert(offsetof(HamPaket, ornek) == HAM_BASLIK_BAYT, "HAM basligi 13 bayt olmali");
static_assert(sizeof(HamPaket) <= ESPNOW_MAKS_BAYT, "HAM paketi ESP-NOW sinirini asiyor");

// CRC-16/CCITT-FALSE: poly 0x1021, başlangıç 0xFFFF, yansıtma yok, son XOR yok.
// Kontrol: "123456789" -> 0x29B1
static inline uint16_t crc16_ekle(uint16_t crc, const uint8_t *veri, size_t n) {
  for (size_t i = 0; i < n; i++) {
    crc ^= (uint16_t)veri[i] << 8;
    for (int b = 0; b < 8; b++) crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
  }
  return crc;
}

// USB çerçevesi: [AA 55][uzunluk uint16 LE][yük][CRC16 LE]; CRC = uzunluk + yük üzerinden.
// cikti en az yuk_n + 6 bayt olmalı. Döndürdüğü: çerçeve uzunluğu.
static inline size_t cercevele(const uint8_t *yuk, uint16_t yuk_n, uint8_t *cikti) {
  cikti[0] = 0xAA; cikti[1] = 0x55;
  cikti[2] = (uint8_t)(yuk_n & 0xFF); cikti[3] = (uint8_t)(yuk_n >> 8);
  for (uint16_t i = 0; i < yuk_n; i++) cikti[4 + i] = yuk[i];
  uint16_t crc = crc16_ekle(0xFFFF, cikti + 2, (size_t)yuk_n + 2);
  cikti[4 + yuk_n] = (uint8_t)(crc & 0xFF); cikti[5 + yuk_n] = (uint8_t)(crc >> 8);
  return (size_t)yuk_n + 6;
}

// Olay penceresinin parca_no'lu HAM parçasını doldurur. Döndürdüğü: gönderilecek bayt sayısı.
// Parçalama: 19'ar örnek, son parça kalan (480 = 25 x 19 + 5).
static inline uint16_t hamParcaDoldur(HamPaket &p, uint16_t olay_no, uint8_t parca_no,
                                      uint32_t tetik_zamani_us, const HamOrnek *pencere) {
  uint16_t ilk = (uint16_t)parca_no * PARCA_MAKS_ORNEK;
  uint16_t n = TOPLAM_ORNEK - ilk;
  if (n > PARCA_MAKS_ORNEK) n = PARCA_MAKS_ORNEK;
  p.protokol_surumu = PROTOKOL_SURUMU;
  p.paket_tipi = TIP_HAM;
  p.olay_no = olay_no;
  p.parca_no = parca_no;
  p.parca_toplam = PARCA_TOPLAM;
  p.ilk_ornek_no = ilk;
  p.n = (uint8_t)n;
  p.tetik_zamani_us = tetik_zamani_us;
  for (uint16_t i = 0; i < n; i++) p.ornek[i] = pencere[ilk + i];
  return HAM_BASLIK_BAYT + n * ORNEK_BAYT;
}
