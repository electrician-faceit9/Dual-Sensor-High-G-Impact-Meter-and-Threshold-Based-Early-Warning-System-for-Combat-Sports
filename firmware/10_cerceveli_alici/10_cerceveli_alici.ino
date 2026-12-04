// ÇERÇEVELİ ALICI (ortak sözleşme, protokol sürümü 1)
// ESP-NOW ile gelen her paketi DEĞİŞTİRMEDEN USB çerçevesine koyup bilgisayara yazar:
//   [AA 55][uzunluk uint16 LE][yük][CRC-16/CCITT-FALSE LE]   (CRC = uzunluk + yük üzerinden)
// Bilgisayar tarafı: bitirme-sinyal-isleme/src/darbe/protokol.py -> CerceveAyristirici
//
// 05_sensor_paket_alici'den farkları:
//   - CSV metni yok, yalnız ikili çerçeve. Yankı (0xA1) yok.
//   - Paket tipi süzülmez; 1..250 baytlık her ESP-NOW paketi iletilir (tanımayı bilgisayar yapar).
//   - Art arda gelen BİREBİR AYNI paket bir kez iletilir. Neden: verici, gönderim geri bildirimi
//     "başarısız" deyince paketi tekrar yollar; paket aslında ulaşmış ama onay (ACK) kaybolmuşsa
//     alıcıya aynı paket iki kez gelir.
//
// METIN_YAZ = true yapılırsa '#' ile başlayan bilgi satırları da basılır (açılışta MAC adresi,
// 5 s'de bir sayaçlar). Bilgisayar programı bu satırları atlıyor ama normal kullanımda kapalı kalsın.
// Vericideki ALICI_MAC'i öğrenmek için bir kez açıp MAC satırını oku.
//
// Arduino-ESP32 çekirdeği 3.x için yazıldı. Kart: ESP32C3 Dev Module, USB CDC On Boot: Enabled.

#include <WiFi.h>
#include <esp_now.h>
#include "protokol.h"

const bool METIN_YAZ = false;

// ---------------- Alım kuyruğu (geri çağırmadan loop'a) ----------------
struct Kayit { uint8_t n; uint8_t veri[ESPNOW_MAKS_BAYT]; };
const int KUYRUK = 64;                 // bir olay 27 paket; iki olay sığar
Kayit kuyruk[KUYRUK];
volatile int yaz = 0;
int oku = 0;
volatile uint32_t kuyrukTasmasi = 0, alinan = 0;

void alindi(const esp_now_recv_info_t *bilgi, const uint8_t *veri, int uzunluk) {
  if (uzunluk < 1 || uzunluk > ESPNOW_MAKS_BAYT) return;
  int i = yaz, sonraki = (i + 1) % KUYRUK;
  if (sonraki == oku) { kuyrukTasmasi++; return; }
  kuyruk[i].n = (uint8_t)uzunluk;
  memcpy(kuyruk[i].veri, veri, uzunluk);
  yaz = sonraki;
  alinan++;
}

uint8_t sonPaket[ESPNOW_MAKS_BAYT];
int sonN = 0;
uint32_t iletilen = 0, tekrarAtlanan = 0;

void setup() {
  Serial.begin(115200);                // yerleşik USB'de baud önemsiz
  WiFi.mode(WIFI_STA);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);  // SuperMini için düşük verici gücü (önceki testlerle aynı)
  if (esp_now_init() != ESP_OK) {
    while (true) { if (METIN_YAZ) Serial.println("# HATA: ESP-NOW baslatilamadi"); delay(1000); }
  }
  esp_now_register_recv_cb(alindi);
  if (METIN_YAZ) {
    delay(1500);
    Serial.printf("# Alici MAC: %s\n", WiFi.macAddress().c_str());
  }
}

void loop() {
  static uint32_t sonRapor = millis();
  static uint8_t cerceve[ESPNOW_MAKS_BAYT + 6];

  while (oku != yaz) {
    const Kayit &k = kuyruk[oku];
    bool ayni = (k.n == sonN) && memcmp(k.veri, sonPaket, k.n) == 0;
    if (ayni) {
      tekrarAtlanan++;
    } else {
      size_t n = cercevele(k.veri, k.n, cerceve);
      Serial.write(cerceve, n);
      memcpy(sonPaket, k.veri, k.n);
      sonN = k.n;
      iletilen++;
    }
    oku = (oku + 1) % KUYRUK;
  }

  if (METIN_YAZ && millis() - sonRapor >= 5000) {
    sonRapor = millis();
    Serial.printf("\n# alinan: %lu, iletilen: %lu, tekrar_atlanan: %lu, kuyruk_tasmasi: %lu\n",
                  (unsigned long)alinan, (unsigned long)iletilen, (unsigned long)tekrarAtlanan,
                  (unsigned long)kuyrukTasmasi);
  }
}
