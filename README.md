# Dual-Sensor High-G Impact Meter and Threshold-Based Early Warning System for Combat Sports

Dövüş sporlarında kafa darbelerini anlık ölçen, giyilebilir darbe ölçer ve eşik tabanlı erken uyarı (triyaj) sistemi. Bitirme projesi, KKÜ Elektrik-Elektronik Mühendisliği.

> Bu sistem tıbbi tanı koymaz. Ölçülen darbeyi sınıflandırıp uyarı üretir; sarsıntı (concussion) tanısı hekim değerlendirmesi gerektirir.

**Bitirme raporu (Aralık 2026):** [docs/Bitirme_Raporu_Huseyin_Alperen_Ceylan.pdf](docs/Bitirme_Raporu_Huseyin_Alperen_Ceylan.pdf)

**Bitirme posteri (Aralık 2026, 70×110 cm):** [docs/Bitirme_Posteri_Huseyin_Alperen_Ceylan.pdf](docs/Bitirme_Posteri_Huseyin_Alperen_Ceylan.pdf)

**TÜBİTAK 2242 proje raporu taslağı (Aralık 2026):** [docs/2242_Proje_Raporu_Taslak.pdf](docs/2242_Proje_Raporu_Taslak.pdf)

---

## 1. Proje ve benim alt sistemim

**Proje:** Sporcunun başına (kafa bandı veya kask) takılan bir sensör düğümü darbe anındaki ivmeyi ve açısal hızı ölçer. Darbe bir eşiği aşınca olayı özetleyen bir paketi kablosuz olarak bilgisayardaki alıcıya gönderir. Bilgisayar darbeyi Yeşil / Sarı / Kırmızı olarak gösterir ve kaydeder.

**Benim alt sistemim: donanım ve gömülü sistem**

- Sensör düğümünün donanımı: ADXL375 (±200 g, SPI), MPU6050 (6 eksen, I2C), ESP32-C3 SuperMini, Li-Po pil, TP4056 şarj ve koruma modülü, açma/kapama anahtarı.
- Gömülü yazılım:
  - ADXL375'i SPI ile hedef 3200 Hz'de okumak (gerçekleşen hız: 3187–3194 örnek/s, FIFO taşması 0; bkz. Hafta 5)
  - Halka tamponda darbe öncesi ve sonrası veriyi tutmak
  - Eşik aşımında olayı tetiklemek (hedef eşik 8 g [7]; yazılımda şu an 10 g, doğrulanacak)
  - Tepe ivme, darbe süresi, Δv ve HIC15'i hesaplamak
  - Doyan (saturated) olayları işaretlemek
  - Olay paketini kablosuz göndermek
- Alıcı ESP32-C3: paketleri alıp değiştirmeden USB çerçevesine koyarak (`AA 55 | uzunluk | yük | CRC-16`) bilgisayara aktarmak.

Bilgisayar tarafındaki arayüz (Python) bu alt sistemin dışındadır; yazılım ekibinin deposu: [yagizes06-byte/bitirme-sinyal-isleme](https://github.com/yagizes06-byte/bitirme-sinyal-isleme)

---

## 2. Blok şema

![Malzeme blok şeması](Malzeme_Blok_Semasi.png)

PDF hâli: [Malzeme_Blok_Semasi.pdf](Malzeme_Blok_Semasi.pdf)

**İvmeölçerler**
- **ADXL375:** Asıl darbe sensörü. ±200 g ölçüm aralığı, SPI mod 3. Yüksek g'lik tepe değerini doymadan ölçmek için seçildi.
- **MPU6050 (GY-521):** Dönme (jiroskop, ±2000 °/s) verisi ve ikincil ivme (±16 g). Sert darbede ivme kanalı doyar, bu yüzden tepe ivme için kullanılmaz.

**ESP32-C3 SuperMini (×2)**
- **#1 sensör düğümü:** Sensörleri okur, olayı tetikler, özetleri hesaplar, paketi gönderir.
- **#2 alıcı:** USB-C ile bilgisayara bağlıdır, başka bağlantısı yoktur.

**Pin planı (sensör düğümü)**

| Sensör pini | ESP32-C3 pini | Not |
|---|---|---|
| ADXL375 SCL (SCK) | GPIO4 | SPI saat |
| ADXL375 SDO (MISO) | GPIO5 | |
| ADXL375 SDA (MOSI) | GPIO6 | |
| ADXL375 CS | GPIO7 | |
| ADXL375 INT | GPIO3 | Tetik / veri hazır |
| MPU6050 SDA | GPIO8 | I2C |
| MPU6050 SCL | GPIO9 | I2C |
| MPU6050 AD0 | GND | Adres 0x68 |
| ADXL375 VIN, MPU6050 VCC | 3V3 | |

**Kablosuz bağlantı:** Sensör düğümünden alıcıya ESP-NOW (2.4 GHz). Gerekçesi 5. bölümde.

**Pil ve şarj hattı**
- Li-Po 3.7 V 450 mAh (korumalı) → TP4056 B+/B−
- TP4056 OUT+ → kaydırmalı anahtar → ESP32-C3 5V; OUT− → GND
- Şarj: USB-C kablo TP4056'nın kendi soketine takılır.
- TP4056'nın PROG direnci 1.2 kΩ'dan 4.7 kΩ'a değiştirilecek. Hedef şarj akımı yaklaşık 255 mA (ölçülen: ___ mA).
- Pil bağlıyken ve anahtar açıkken ESP32-C3'e USB takılmaz.

---

## 3. Malzeme durum tablosu

| Parça | Blok şemadaki görevi | Durum | Eksikse yapılacak iş | Yedek seçenek (ölçüm aralığı, arayüz) |
|---|---|---|---|---|
| Adafruit ADXL375 (5374) | Asıl darbe sensörü, yüksek g ivme ölçümü | ✅ Elimde | Header lehimle, 02_adxl375_olcum ile SPI testi yap (DEVID 0xE5, durağanken Z ≈ 20 LSB), sonra 09_adxl375_int_test ile INT (GPIO3) testi | H3LIS331DL: ±100/200/400 g, SPI/I2C. Yazılım geliştirme için ADXL345: ±16 g, SPI/I2C |
| ESP32-C3 SuperMini (×2) | #1 sensör düğümü; #2 alıcı (USB ile bilgisayara) | ✅ Elimde | — | ESP32-S3 geliştirme kartı: ESP-NOW, SPI/I2C |
| GY-521 MPU6050 | Dönme (jiroskop) verisi + ikincil ivme | ✅ Elimde | — | LSM6DSO32: ivme ±32 g, jiroskop ±2000 °/s, SPI/I2C |
| USB-C veri kablosu | Programlama, seri port, alıcı-bilgisayar bağlantısı | ✅ Elimde | — | Veri hatlı başka bir USB-C kablo |
| Breadboard, 830 delik | Lehimsiz ilk kurulum | ✅ Elimde | — | 400 delikli breadboard |
| Jumper kablo seti | Breadboard bağlantıları | ✅ Elimde | — | ___ |
| 2.54 mm erkek header pin | Kartları breadboard'a takmak için | ✅ Elimde | — | 2.54 mm dişi header (soket) |
| Perfboard, 5×7 cm | Kalıcı prototip | ✅ Elimde | — | Farklı boyutta 2.54 mm delikli plaket |
| Silikon kaplı kablo, 26 AWG | Kalıcı, esnek bağlantılar | ✅ Elimde | — | 24-28 AWG çok damarlı kablo |
| Sertec Li-Po 3.7 V 450 mAh, korumalı | Sensör düğümünün güç kaynağı | ✅ Elimde | — | 3.7 V 1S Li-Po, korumalı, 500 mAh civarı |
| TP4056 Type-C korumalı modül | Pil şarjı + aşırı deşarj/kısa devre koruması | ✅ Elimde | — | 1S Li-Po şarj modülü, şarj akımı ayarlanabilir (___) |
| IC-205 kaydırmalı anahtar | Açma/kapama (OUT+ → ESP32 5V) | ✅ Elimde | — | SPDT kaydırmalı anahtar, akım değeri ___ |
| 4.7 kΩ SMD direnç (0805/0603) | TP4056 şarj akımını ~255 mA'e indirmek | ✅ Elimde | — | 4.7 kΩ 1/4 W bacaklı direnç |

Excel hâli: [Malzeme_Durum_Tablosu.xlsx](Malzeme_Durum_Tablosu.xlsx)

---

## 4. Ortam kurulumu ve ilk seri çıktı

| Ayar | Değer |
|---|---|
| Ortam | Arduino IDE 2.3.10 |
| Kart paketi | esp32 by Espressif Systems 3.3.12 |
| Sürücü | Ek sürücü kurulmadı |
| Kart seçimi | ESP32C3 Dev Module |
| USB CDC On Boot | Enabled |
| Port | Kart 1 → COM7, Kart 2 → COM8 |
| Seri port hızı | 115200 baud |

Test kodu: [01_sayac.ino](firmware/01_sayac/01_sayac.ino)

```cpp
uint32_t n = 0;

void setup() {
  Serial.begin(115200);
}

void loop() {
  Serial.println(n++);
  delay(1000);
}
```

**İlk seri çıktı**

Kart 1 (COM7):
```
17:55:21.145 -> 60
17:55:22.145 -> 61
17:55:23.150 -> 62
17:55:24.183 -> 63
17:55:25.177 -> 64
```

Kart 2 (COM8):
```
17:59:25.506 -> 6
17:59:26.481 -> 7
17:59:27.530 -> 8
17:59:28.529 -> 9
17:59:29.538 -> 10
```

Ayrıntılı not: [Hafta 1: Çalışma ortamı kurulumu](docs/hafta1_ortam_kurulumu.md)

---

## 5. Kablosuz paket sözleşmesi (protokol sürümü 2, yazılım ekibiyle ortak)

### Kablosuz yöntem seçimi

Sensör düğümü ile alıcı arasında **ESP-NOW** kullanılıyor. ESP-NOW, iki ESP32 arasında erişim noktası (modem) ve bağlantı kurma aşaması olmadan doğrudan çerçeve gönderir. Darbe olayında ilk paketin, bağlantı kurulumunu beklemeden çıkmasını sağlar. Bir paket 250 bayta kadar veri taşıyabildiği için olay özetinin tamamı (aşağıdaki 38 bayt; Hafta 5'teki sürüm 1'de 29 bayt) tek pakete sığar. Alıcı da bir ESP32-C3 olduğu için telefon uygulaması gerekmez, veri USB üzerinden doğrudan bilgisayara aktarılır. BLE alternatifinde bağlantı aralığı (en az 7.5 ms, iOS'ta en az 15 ms) ve varsayılan 20 baytlık bildirim yükü, paketin bölünmesini ve uygulama tarafında ek iş gerektirirdi. Wi-Fi ise bir erişim noktasına bağlı olmayı gerektirir. ESP-NOW'un dezavantajı ayrı bir alıcı kart gerektirmesi ve teslimatı garanti etmemesidir. Kayıp paketler sıra numarasıyla tespit edilir. Hedef uçtan uca gecikme: ___ (kaynağı olan bir değer bulunamadı; bkz. Hedef Değerler) (Hafta 4'te ölçülen: Tek yön tahmini ortalama 1.53 ms, en çok 4.48 ms (RTT/2, kartlar yakın) ms). Yakın mesafede kayıp %0 (1000/1000). Menzil testi: ___

### Ön sonuç: gerçek sensör verisiyle gecikme ve kayıp (Hafta 5)

Breadboard'daki sensör düğümü ADXL375'i 3200 Hz, MPU6050'yi 1 kHz okurken 29 baytlık 0x01 paketini gerçek sensör verisiyle 100 ms aralıkla 1000 kez gönderdi. Ortam etkisini ayırmak için aynı yerde, aynı mesafede sensörsüz Hafta 4 kodu da yeniden çalıştırıldı (kontrol). Gecikme, vericinin kendi saatiyle gidiş-dönüş süresidir (RTT); tek yön RTT/2 ile tahmin edilir.

| Ölçüm | Hafta 4: sensörsüz, ilk ortam | Kontrol: sensörsüz, aynı ortam | Gerçek sensör verisiyle |
|---|---|---|---|
| Kod | 06 / 07 | 06 / 07 | 04 / 05 |
| Kartlar arası mesafe | yan yana | ~20 cm | ~20 cm |
| Ortam | ___ | kalabalık kafe: 3–4 Wi-Fi ağı, çok sayıda elektronik cihaz, kahve makineleri | aynı kafe, aynı oturum |
| Gönderilen / yankı alınan | 1000 / 1000 | 1000 / 996 | 1000 / 976 |
| Gidiş-dönüş kaybı | %0 | %0.4 | %2.4 |
| RTT min / ort / maks | 2.79 / 3.06 / 8.96 ms | 2.33 / 3.49 / 21.00 ms | 2.62 / 4.62 / 40.17 ms |
| RTT p50 / p95 / p99 (250 µs kutu) | ≤3.00 / ≤4.25 / ≤5.75 ms | ≤2.75 / ≤6.75 / ≤12.25 ms | ≤3.00 / ≤12.50 / ≤28.50 ms |
| RTT'si 10 ms'yi aşan paket | 0 | 14 | 61 |
| Tek yön tahmini (RTT/2) min / ort / maks | 1.40 / 1.53 / 4.48 ms | 1.17 / 1.74 / 10.50 ms | 1.31 / 2.31 / 20.09 ms |
| Test sırasında ADXL375 örnek/s, FIFO taşması | — | — | 3187.8–3191.2, 0 |
| Test sırasında MPU6050 örnek/s | — | — | 991.8–994.8 |
| Durağanken 100 ms'lik penceredeki tepe bileşke ivme | — | — | 2.06–4.36 g |

Darbe denemesi (ADXL375 kartına kalemle vurma): 9 vuruşta 10 olay paketi gönderildi, 10'unun yankısı alındı. Bir vuruş iki olay üretmiş; hangisi olduğu logdan ayrılamıyor. Tepe bileşke ivme 10.19–23.77 g. Tetikten yankıya süre 102.7–104.4 ms; bunun yaklaşık 100 ms'si tetikten sonraki 320 örneklik özet penceresidir.

Gözlemler:
- Sensörsüz kontrol de Hafta 4'ten kötü çıktı; ölçüm ortamı sonucu etkiliyor. Bu testler kalabalık bir kafede, birden fazla Wi-Fi ağının olduğu 2.4 GHz ortamında yapıldı. Dövüş sporu salonunda da seyirci telefonları ve Wi-Fi ağları olacağı için bu, sessiz bir odadan daha zorlu bir koşul.
- Aynı ortamda sensör okuması açıkken ortanca RTT değişmedi (≤3.00 ve ≤2.75 ms), uzun gecikmeler arttı (10 ms'yi aşan paket 61 ve 14).
- Sensörlü testteki 24 kaybın 20'si sıra 122–169 arasında, yaklaşık 5 s'lik bir patlamada. Kalan pakette 4 kayıp var, kontrolle aynı düzeyde. Patlamanın nedeni tek koşuyla ayrılamadı.
- Alıcının logunun olduğu aralıkta kaybolan paketlerin hiçbiri alıcıya ulaşmamış; kayıp vericiden alıcıya giden yolda.
- Her koşu bir kez yapıldı. Ham loglar: [docs/veri/hafta5](docs/veri/hafta5). Ayrıntı: [Hafta 5 notu](docs/hafta5_sensor_dogrulama.md).

### Genel kurallar
Bu sözleşme yazılım ekibinin README'sindeki "Arayüz sözleşmesi" ile ortaktır (HAM paketi ve USB çerçevesi onların önerisi). Kart tarafındaki çalışan hali [`firmware/09_darbe_verici/protokol.h`](firmware/09_darbe_verici/protokol.h) (aynı kopyası alıcıda); verici `09_darbe_verici`, alıcı `10_cerceveli_alici`. 04/05 kodları Hafta 5 testlerinin kodlarıdır, bu sözleşmeye uymaz (TEST paketi, metin çıktısı).

- Bayt sırası: little-endian. Yapı `__attribute__((packed))`, dolgu baytı yok.
- Her paketin 1. baytı `protokol_surumu`, 2. baytı `paket_tipi`. Yeni alan gerekirse paketin sonuna eklenir ve sürüm artar.
- Kart yalnız tetiklenince olay gönderir: 1 ÖZET + 26 HAM parça. Arada 1 s'de bir DURUM gönderir.
- Gönderim alıcının MAC adresine (unicast). Onay (ACK) gelmeyen paket en çok 3 kez yeniden gönderilir; alıcı art arda gelen birebir aynı paketi bir kez iletir.
- Tüm ölçekler tasarım tercihidir, ölçüm sonucu değildir.
- `zaman_damgasi_us` vericinin açılıştan beri saydığı mikrosaniyedir. 2³² µs ≈ 71.6 dakikada sıfıra döner.

### Paket tipi 0x01: Darbe olayı

| Alan adı | Bayt | Veri tipi | Birim | Açıklama |
|---|---|---|---|---|
| `protokol_surumu` | 1 | uint8 | — | Sözleşme sürümü. İlk sürüm: 1 |
| `paket_tipi` | 1 | uint8 | — | 0x01 = darbe olayı, 0x02 = durum, 0x03 = HAM parça |
| `cihaz_id` | 1 | uint8 | — | Sensör düğümü numarası |
| `sira_no` | 2 | uint16 | — | ÖZET ve DURUM'un ortak sayacı, her birinde 1 artar (HAM artırmaz). Kayıp paket tespiti için |
| `zaman_damgasi_us` | 4 | uint32 | µs | Tetik anı (eşiğin ilk aşıldığı örnek). Örneğin FIFO'dan okunduğu an değil: okuma anından, arkasında FIFO'da bekleyen örnek sayısı × 1/3190 s geri gidilir |
| `tepe_ivme_bilesik` | 2 | uint16 | 0.01 g | √(x²+y²+z²) tepe değeri, ADXL375'ten |
| `tepe_ivme_x` | 2 | int16 | 0.01 g | Tepe anındaki X ekseni |
| `tepe_ivme_y` | 2 | int16 | 0.01 g | Tepe anındaki Y ekseni |
| `tepe_ivme_z` | 2 | int16 | 0.01 g | Tepe anındaki Z ekseni |
| `tepe_acisal_hiz` | 2 | uint16 | 0.1 °/s | Bileşke açısal hız tepe değeri, MPU6050'den |
| `darbe_suresi_us` | 2 | uint16 | µs | Tetik örneğini içeren, bileşkenin tetik eşiğinin üstünde kaldığı kesintisiz süre |
| `delta_v` | 2 | uint16 | mm/s | \|∫(a − a_ref) dt\|, ivme vektörünün integrali; a_ref = tetik öncesi 160 örneğin ortalaması. Aralık: \|a − a_ref\| > 2 g (geçici) olan, tetiği içeren bölge. Dikdörtgen yöntem |
| `hic15` | 2 | uint16 | 0.1 | HIC15 × 10 (ör. 425 → 42.5). Bileşkeden, en çok 15 ms, kümülatif toplam (dikdörtgen) |
| `seviye` | 1 | uint8 | — | 0 = Yeşil, 1 = Sarı, 2 = Kırmızı. Kartta tepe ivmeye göre: Sarı ≥ 66 g, Kırmızı > 106 g ([7], [8]; bkz. 6. bölüm 2. soru). ADXL doyduysa en az Sarı |
| `bayraklar` | 1 | uint8 | bit alanı | bit0 ADXL375 doydu, bit1 MPU6050 doydu, bit2 düşük pil, bit3 tampon taştı, bit4–7 ayrılmış. (Hafta 5 kodlarında bit4 "test paketi" idi; sözleşmede kaldırıldı) |
| `pil_mv` | 2 | uint16 | mV | Pil gerilimi |
| **Sürüm 1 toplamı** | **29** | | | |
| `adxl_tepe_ornek` | 2 | uint16 | örnek | Sürüm 2 eki. Tepe bileşkenin pencere içindeki sırası (0–479, tetik = 160) |
| `mpu_tepe_ivme` | 2 | uint16 | 0.01 g | Sürüm 2 eki. Aynı penceredeki MPU6050 ivme bileşkesi tepesi (±16 g, 2048 LSB/g, ofset yok) |
| `mpu_tepe_dt_us` | 4 | int32 | µs | Sürüm 2 eki. MPU6050 tepesinin okunduğu an − `zaman_damgasi_us` |
| `mpu_bayrak` | 1 | uint8 | bit alanı | Sürüm 2 eki. bit0 MPU6050 ivmesi doydu, bit1 pencerede MPU örneği yok |
| **Sürüm 2 toplamı** | **38** | | | |

Sürüm 2 (Hafta 6) düşürme denemesinde iki sensörü karşılaştırmak için eklendi. Sözleşme kuralına uygun olarak yalnız sona eklendi: sürüm 1 okuyucusu (yazılım ekibinin `protokol.py`'si) ilk 29 baytı aynen okur, fazlasını `ek_baytlar` olarak saklar (bilgisayarda denendi: çözüm hatası 0).

ADXL375 doyduysa (`bayraklar` bit0) tepe değer ve HIC15 gerçek değerin altında kalır. Bu olaylar en az Sarı olarak gösterilir.

### Paket tipi 0x02: Durum (periyodik)

| Alan adı | Bayt | Veri tipi | Birim | Açıklama |
|---|---|---|---|---|
| `protokol_surumu` | 1 | uint8 | — | 1 |
| `paket_tipi` | 1 | uint8 | — | 0x02 |
| `cihaz_id` | 1 | uint8 | — | |
| `sira_no` | 2 | uint16 | — | Olay paketleriyle aynı sayaç |
| `zaman_damgasi_us` | 4 | uint32 | µs | Gönderim anı |
| `pil_mv` | 2 | uint16 | mV | |
| `bayraklar` | 1 | uint8 | bit alanı | Olay paketiyle aynı tanım |
| **Toplam** | **12** | | | |

Gönderim aralığı: 1 s.

### Paket tipi 0x03: HAM parça (13 bayt başlık + n × 12 bayt)

| Alan adı | Bayt | Veri tipi | Birim | Açıklama |
|---|---|---|---|---|
| `protokol_surumu`, `paket_tipi` | 1 + 1 | uint8 | — | 1, 0x03 |
| `olay_no` | 2 | uint16 | — | Ait olduğu ÖZET'in `sira_no`'su |
| `parca_no`, `parca_toplam` | 1 + 1 | uint8 | — | 0'dan başlar; toplam 26 |
| `ilk_ornek_no` | 2 | uint16 | — | Parçadaki ilk örneğin olay içindeki sırası (0–479) |
| `n` | 1 | uint8 | adet | Parçadaki örnek sayısı (1–19; 25 × 19 + 5 = 480) |
| `tetik_zamani_us` | 4 | uint32 | µs | ÖZET'teki `zaman_damgasi_us` ile aynı |
| her örnek: `ax, ay, az`, `gx, gy, gz` | 6 × 2 | int16 | LSB | ADXL375 ham (kalibre edilmemiş) ve MPU6050 jiroskobu (son okunan değer tutulur) |

Olay penceresi: tetikten önce 160 + sonra 320 = 480 örnek (50 + 100 ms). Tetik örneği 160. sıradadır.

### USB çerçevesi (alıcı kart → bilgisayar)
`[AA 55][uzunluk uint16][yük][CRC16]`. Yük, ESP-NOW'dan gelen paketin kendisidir (değiştirilmez). CRC-16/CCITT-FALSE (poly 0x1021, başlangıç 0xFFFF), uzunluk + yük üzerinden; kontrol değeri "123456789" → 0x29B1. Alıcı metin basmaz.

### Sürüm 1 sabitleri (pakette yok)
| Parametre | Değer |
|---|---|
| Tetik | bileşke ≥ 10 g (sözleşme). Hedef 8 g, yanlış alarm testi bekliyor (6. bölüm 1. soru) |
| Kalibrasyon | sabit, 6 yönlü statik kontrolden (4 Aralık 2026): ofset X 6.96, Y 9.40, Z −7.55 LSB; duyarlılık X 19.946, Y 19.451, Z 19.908 LSB/g. Açılışta ofset ölçülmez. Yazılım ekibi de aynı sayıları kullanmalı |
| ADXL375 doyma tavanı | 4000 LSB (geçici, ölçülecek) |
| Jiroskop | ±2000 °/s, 16.4 LSB/(°/s); sıfır kayması çıkarılmaz |

### Bilgisayarda doğrulama (kart yokken)
`hesap.h` bilgisayarda g++ ile derlenip yazılım ekibinin simülatöründen (`_kart_hesabi`) üretilen 300 + 300 olayla karşılaştırıldı: ÖZET'in 8 sayısal alanında uyuşmazlık 0. Verici ve alıcı kodları sensör ve ESP-NOW taklidiyle bilgisayarda çalıştırıldı (%15 paket kaybı, %30 kayıp onay); çıkan bayt akışını yazılım ekibinin ayrıştırıcısı 3/3 olayı 26/26 parçayla tamamladı. Bu bir mantık testidir. Kartta ölçülenler (Hafta 6): hesap süresi 133.7–192.3 ms, pencere dolduktan sonra tetiğin kapalı kaldığı süre 242.5–302.6 ms, masa denemesinde 10/10 ve düşürmede 15/15 olay 26/26 HAM parçayla, CRC hatası 0. Gerçek düşürme verisinde kart ile yazılım ekibinin bağımsız hesabı arasındaki fark yalnızca paket çözünürlüğü kadar (tepe ≤ 0.005 g, HIC15 ≤ 0.05). Bkz. "Doğrulama (Hafta 6)" ve [docs/hafta6_statik_ve_dusurme.md](docs/hafta6_statik_ve_dusurme.md).

---

## 6. Açık sorular

1. **Tetik eşiği:** Hedef 8 g: Muay Thai'de kullanılan ağız koruyucu sensörün kayıt tetiği [7]. Kart dururken 100 ms'lik penceredeki tepe 2.06–4.36 g (Hafta 5), yani 8 g'nin altında. Sensör kafa bandında/kaskta olacağı için (iMG dişe bağlı) uygunluğu denenecek. Günlük hareketlerde (koşma, zıplama) yanlış alarm sayısı: ___
2. **Seviye eşikleri:** İlk sürüm tepe doğrusal ivmeye göre: Yeşil < 66 g, Sarı 66–106 g, Kırmızı > 106 g [7], [8]. Bunlar tanı sınırı değil, risk çerçevesi çapaları. Açısal ivme bantları (4600 / 7900 rad/s²) için MPU6050'nin açısal hızından açısal ivme türetilmesi gerekiyor: ___. HIC15 ve Δv'nin seviyeye katkısı: ___
3. **Örnekleme hızı:** ADXL375 3200 Hz'de FIFO ile kayıpsız okunabiliyor mu? Ölçülen örnek/s: 3187–3194, FIFO taşması 0 (breadboard, Hafta 5, iki oturum). Gürültü MPU6050'nin durumuna bağlı çıktı (Hafta 6, 60 s kayıt): MPU6050 açıkken (09'daki çalışma durumu) std 4.69/4.97/6.77 LSB, 5.9–8.5 mg/√Hz, veri sayfasının tipik değerine (5 mg/√Hz) yakın; kapalıyken yaklaşık 3 kat büyük. Hafta 5'teki 15/15/20 LSB kapalı koşuldaydı. Mekanizma ayrılmadı
4. **HIC15 nerede hesaplanacak:** Karar: kartta (ÖZET'te), bilgisayar ham veriden yeniden hesaplayıp karşılaştırıyor. Kartta işlem süresi: 133.7–192.3 ms (masa denemesi, 10 olay). Sürenin çoğu matematikten değil, FIFO taşmasın diye hesabın her `loop()` turunda tek adım ilerlemesinden geliyor
5. **Ham veri:** Karar: 480 örneklik pencere 26 HAM parçayla gönderiliyor. Olay sonrası hesap + gönderim süresince yeni tetik kapalı; bu süre: 242.5–302.6 ms (pencere dolduktan sonra, hesap + 27 paket). Tetikten sonraki ilk 100 ms içindeki aşım aynı olaya katılır; yaklaşık 100 ms – 0.4 s arasında gelen ikinci darbe kaçar. Kısaltma yolları rapor 5.4'te
6. **Zaman senkronizasyonu:** Vericinin µs saati ile alıcının/bilgisayarın saati nasıl eşleştirilecek? Gecikme ölçümü bu eşleştirmeye bağlı.
7. **ESP-NOW adresleme:** Karar: unicast (yeniden gönderim için onay gerekiyor). Unicast'te: masa denemesinde 10 olay × 27 paketin hepsi ilk denemede onaylandı, düşürmede 15/15 olay eksiksiz geldi; olay yokken DURUM paketlerinde ~3 dakikalık bir dönemde 104 yeniden gönderim ve 27 vazgeçilen paket oldu (nedeni bilinmiyor). Şifreleme: sağlık verisi olduğu için sonraki sürümde ESP-NOW şifrelemesi (CCMP) açılmalı; şu an şifresiz
8. **Paket bütünlüğü:** Kablosuzda ESP-NOW'un MAC katmanı kontrolü; USB'de çerçeve CRC'si. Ek alan eklenmedi
9. **Menzil ve kayıp:** Kafa ve vücut, sinyali ne kadar zayıflatıyor? Ölçülen menzil: ___ m, kayıp oranı: ___
10. **Pil süresi:** ≥2 saat hedefi karşılanıyor mu? Ölçülen süre: ___
11. **Montaj:** Kafa bandı ile kask montajı arasındaki tepe ivme farkı: ___
12. **Δv referansı:** Düşürme testinde çarpma hızı düşme yüksekliğinden hesaplanacak. Sonuç (Hafta 6, halı + ince nevresim): düz inen üç 30 cm denemesinde Δv 2.455 ± 0.153 m/s, v_ref 2.426 m/s (oran 1.01), yani sekme küçük. Δv/v_ref oranı 10 cm'de ortalama 0.88, 20 cm'de 0.96. Yamuk inişlerde (30 cm, 1. ve 4.) Δv 0.757 ve 0.869 m/s'de kaldı: Δv bölgesi tetiği içeren kısa ilk temas, asıl çarpma ~20 ms sonra. Öneri: bölgeyi tepe örneğine göre seçmek
13. **ADXL375 kartının doğrulanması:** DEVID ADXL345 ile aynı (0xE5). Durağanken Z ekseninin yaklaşık 20 LSB olması bekleniyor. Ölçülen (Hafta 5, beş açılış): DEVID 0xE5; durgun ortalama Z = 12.66–15.22 LSB, X = 7.08–9.77 LSB, Y = 6.94–9.16 LSB. Cevap (Hafta 6, altı yüzlü statik kontrol): fark eksen ofsetlerinden; ofset X 6.96, Y 9.40, Z −7.55 LSB (349, 483, −379 mg), duyarlılık 19.45–19.95 LSB/g (veri sayfası 18.4–22.6); kalibrasyonla altı konumda bileşke 1.001–1.011 g. Bkz. "Doğrulama (Hafta 6)".

---

## 7. Literatür özeti

İncelenen çalışmalarda giyilebilir ataletsel algılayıcılarla düşme ve darbe tespiti yaygın olmakla birlikte, doğrulama çoğunlukla sınıflandırma başarımı ve gecikme ölçütleriyle yapılmış, algılayıcının ölçtüğü ivmenin bir referansa göre doğruluğu nadiren raporlanmıştır [4], [5]. Kask tabanlı bir IoT sistemi darbe ve düşmeyi algılayıp gerçek zamanlı uyarı göndermekte, ancak ivme ölçümünün doğruluğuna ilişkin bir değerlendirme sunmamaktadır [1]. Tepe kafa ivmesi ve HIC15 gibi kafa yaralanması ölçütleri araç-yaya çarpışması bağlamında çok gövdeli model ve manken deneyleriyle incelenmiş, giyilebilir bir algılayıcıyla ölçülmemiştir [2]. Referans ivmeölçerle algılayıcı düzeyinde metrolojik karakterizasyon yapan çalışma düşük genlik (1–4 m/s²) ve düşük frekans (1–8 Hz) aralığıyla sınırlı kalmış [3], yüksek g darbeler altında doyma ve ölçüm aralığı davranışı ise algılayıcı tasarımı çalışmalarında ele alınmamıştır [6]. Bu proje, ±200 g'lik bir ivmeölçeri kontrollü düşürme deneylerinde düşme yüksekliğinden hesaplanan çarpma hızına göre doğrulayarak ve doyan olayları işaretleyerek, incelenen çalışmalardaki bu boşluğun algılayıcı düzeyindeki kısmına yanıt vermeyi amaçlamaktadır.

**Dövüş sporlarında kafa darbesi ölçümü.** Dövüş sporlarında kafa darbesi maruziyeti son çalışmalarda ağız koruyucuya yerleştirilmiş ivmeölçer ve jiroskoplarla (iMG) ölçülmekte; Muay Thai'de 1000 Hz örnekleyen ve bileşke doğrusal ivme 8 g'yi aşınca kayda başlayan bir iMG ile yedi idmanda 590 darbe kaydedilmiştir [7]. Bu kayıtlarda idman ortalaması tepe doğrusal ivme 7.6–19.5 g, en büyük tepe doğrusal ivme 162.2 g ve en büyük tepe açısal ivme 26 850 rad/s² olmuştur [7]. Şiddet sınıflandırmasında 66 g / 4600 rad/s², 82 g / 5900 rad/s² ve 106 g / 7900 rad/s² çiftleri hafif travmatik beyin hasarı olasılığının %25, %50 ve %80'ine karşılık gelen çapa değerler olarak kullanılmış, yazarlar bunların tanı sınırı değil risk çerçevesi olduğunu vurgulamıştır [7], [8]. Aynı çalışma, sonuçların cihaza ve üreticinin kapalı sinyal işleme zincirine bağlı olduğunu, ham zaman serisine erişilemediğini ve video doğrulaması yapılmadığını sınırlılık olarak belirtmektedir [7]. Bu proje, ham veriye erişilebilen açık bir donanım ve yazılım zinciriyle (±200 g ADXL375, 3200 Hz) aynı ölçütleri (tepe doğrusal ivme, tetik eşiği, şiddet bantları) kafa bandı veya kask üzerinde ölçmeyi ve doğrulamayı hedeflemektedir.

### Kaynaklar

1. Ashok Kumar B, V D P Murthy N, Leela Prasad D, Sandeep V P G, Ramya Krishna G, Sudheer Choudari, "Intelligent Life Guard: An IoT-Enabled Smart Helmet for Vital Monitoring & Fall Detection," *International Journal of Drug Delivery Technology*, vol. 16, no. 35s, 2026. doi: [10.25258/ijddt.16.35s.5](https://doi.org/10.25258/ijddt.16.35s.5)
2. A. I. Radu, B. A. Tolea, H. Beles, F. B. Scurt, C.-D. Iclodean, "Contact-Triggered Active Bonnet System for Pedestrian Head Injury Mitigation: Multibody Modelling and Experimental Validation," *Sensors*, vol. 26, no. 15, art. 4743, 2026. doi: [10.3390/s26154743](https://doi.org/10.3390/s26154743)
3. C. Polvorinos-Fernández, M. Centeno-Cerrato, L. Sigcha, C. Asensio, G. de Arcas, I. Pavón, "Simultaneous Bench-Based Metrological Characterization of Smartwatches' Accelerometers for Accurate Measurement," *Technologies*, vol. 14, no. 6, art. 356, 2026. doi: [10.3390/technologies14060356](https://doi.org/10.3390/technologies14060356)
4. C.-K. Tseng, S.-J. Huang, L.-J. Kau, "Wearable Fall Detection System with Real-Time Localization and Notification Capabilities," *Sensors*, vol. 25, no. 12, art. 3632, 2025. doi: [10.3390/s25123632](https://doi.org/10.3390/s25123632)
5. O. Yuhai, Y. Cho, J. H. Mun, "Machine Learning-Based Framework for Pre-Impact Same-Level Fall and Fall-from-Height Detection in Construction Sites Using a Single Wearable Inertial Measurement Unit," *Biosensors*, vol. 15, no. 9, art. 618, 2025. doi: [10.3390/bios15090618](https://doi.org/10.3390/bios15090618)
6. J. Wan et al., "Square-ring mass triaxial piezoresistive accelerometer with decoupled sensing elements for matched three-axis performance," *Microsystem Technologies*, vol. 32, art. 177, 2026. doi: [10.1007/s00542-026-06162-6](https://doi.org/10.1007/s00542-026-06162-6)
7. L. Del Vecchio, M. Climstein, D. A. Brown, "Quantifying Head Impacts in Elite Muay Thai: A Case Study Using Instrumented Mouthguards," *Sports*, vol. 14, art. 111, 2026. doi: [10.3390/sports14030111](https://doi.org/10.3390/sports14030111)
8. A. E. Jansen, M. McGrath, S. Samorezov, J. Johnston, A. Bartsch, J. Alberts, "Characterizing Head Impact Exposure in Men and Women During Boxing and Mixed Martial Arts," *Orthopaedic Journal of Sports Medicine*, vol. 9, 2021. (66 / 82 / 106 g çapaları [7] üzerinden aktarıldı; özgün makale henüz okunmadı.)
9. C. Bolger, J. Mara, B. Field, D. B. Pyne, A. J. McKune, "Methods for Capturing and Quantifying Contact Events in Collision Sports," *Sports*, vol. 13, no. 4, art. 102, 2025. doi: [10.3390/sports13040102](https://doi.org/10.3390/sports13040102) (Derleme makalesi. 1–8 g aralığını Paul vd. 2022'ye atıfla veriyor (Bölüm 2.3, [17]); %45/%69 değerinin yanında doğrudan kaynak yok. Bölüm 2.3'ten 27 Kasım 2026'da doğrulandı.)

> Not: İlk paragraf 12 makalelik bir [karşılaştırma tablosundaki](literature-comparison.pdf) çalışmalara dayanır; "ele alınmamıştır" ifadeleri yalnızca bu küme için geçerlidir. Dövüş sporu paragrafı [7]'ye dayanır; [7] ve [9] ikinci karşılaştırma tablosunda da yer alıyor. "wearable impact sensor combat sports head acceleration threshold" konusu için yapılan taramada (scienceaijournal.com, 27 Kasım 2026) eşleşen 101 makaleden yalnız 3'ü karşılaştırma tablosu için yeterli ayrıntı içerdiğinden tablo oluşturulamadı; bu, konunun literatürde az çalışıldığını gösteriyor.

## Literatür Karşılaştırması

Ayrıntılı tablolar (scienceaijournal.com, her biri 12 tam metin makale):
- [literature-comparison.pdf](literature-comparison.pdf): "wearable head impact sensor high-g accelerometer drop test validation" (11 Kasım 2026). Çoğunlukla düşme tespiti ve algılayıcı karakterizasyonu.
- [literature-comparison2.pdf](literature-comparison2.pdf): "head impact kinematics wearable sensors contact sports" (27 Kasım 2026). Temas sporları, ağız koruyucu sensörler, dövüş sporu.

### 1. En yakın çalışmalar
- **Genel olarak en yakın:** *Wearable Fall Detection System with Real-Time Localization and Notification Capabilities* (Sensors, 2025). Giyilebilir bir mikrodenetleyici ve ataletsel sensör kullanıyor, olayı cihazın üzerinde düşük karmaşıklıklı bir algoritmayla (sonlu durum makinesi) tespit ediyor ve kablosuz uyarı gönderiyor. Bizim mimarimiz de aynı.
- **Ölçtüğü büyüklük en yakın olan:** *Contact-Triggered Active Bonnet System for Pedestrian Head Injury Mitigation* (Sensors, 2026). Tablodaki çalışmalardan tepe kafa ivmesi ve HIC15 kullanan tek çalışma bu. Bizim ÖZET paketimizde de `tepe_ivme_bilesik` ve `hic15` alanları var.
- **Konu olarak en yakın (2. tablo):** *Quantifying Head Impacts in Elite Muay Thai: A Case Study Using Instrumented Mouthguards* (Sports, 2026) [7]. Dövüş sporunda kafa darbesini giyilebilir sensörle ölçüyor; tetik eşiği, örnekleme hızı ve şiddet bantları README'deki hedef değerlerin kaynağı.
- **Eşik seçimi için (2. tablo):** *Methods for Capturing and Quantifying Contact Events in Collision Sports* (Sports, 2025) [9]. Çarpışma sporlarında (ragbi) giyilebilir MEMS ile temas algılamada kullanılan eşiklerin 1–8 g arasında değiştiğini ve en doğru temas sayısını veren eşiğin cinsiyete, oyuncu mevkiine ve ragbi türüne (union/league) göre farklılaştığını bildiriyor; kadınlarda duyarlılık (recall) erkeklerden düşük (%45'e karşı %69). Not: buradaki MEMS, gövdeye takılan GPS takip ünitesinin içinde (kafada değil); eşik değerleri doğrudan kafa darbesine aktarılamaz.
- **Kafaya takılan tek çalışma:** *Intelligent Life Guard: An IoT-Enabled Smart Helmet* (2026). Ancak darbe ölçmüyor, düşme ve vital bulguları izliyor.

### 2. Projemizin cevap verdiği boşluk
Tablonun kendi özeti ortak boşluğu şöyle tarif ediyor: hiçbir çalışma yüksek g aralığını hedeflemiyor ve kafa darbesi sensörü için kalibre edilmiş düşürme testi yapmıyor. Kaput çalışması da giyilebilir sensör yerine simülasyon ve manken kullanıyor. İkinci tablonun özeti de benzer bir boşluğu tarif ediyor: altın standart bir referansa göre doğrulama sütunu büyük ölçüde boş, birkaç çalışma saha koşullarında doğrulama eksikliğini ana araştırma boşluğu olarak belirtiyor ve çalışma örneklemleri çok küçük (tek bir Muay Thai sporcusu gibi). Bizim proje bu boşluğa doğrudan yöneliyor: kafaya takılan, ±200 g aralığındaki ADXL375 ile darbeyi ölçmek ve eşiğe göre triyaj yapmak. Düşürme testi sonuçları (Hafta 6): ortalama tepe 10/20/30 cm'de 15.59 / 32.41 / 64.60 g, değişkenlik katsayısı %17.1 / %40.7 / %51.3 (saçılmanın çoğu elle bırakmada yamuk inişten); ADXL375 hiç doymadı, MPU6050 20 cm'de 3/5, 30 cm'de 5/5 doydu. Ayrıntı aşağıda "Doğrulama (Hafta 6)" bölümünde.

### 3. Ortak ölçütler
| Ölçüt | Kullanan çalışma | Bizde |
|---|---|---|
| Tepe kafa ivmesi, HIC15 | Active Bonnet (Sensors, 2026) | ÖZET paketinde var; düşürmede tepe 10.95–113.09 g, HIC15 2.3–157.9 (Hafta 6) |
| Örnekleme hızı | Smartwatch metrolojisi (50 Hz), Konumlu düşme sistemi (100 Hz), Muay Thai iMG (1000 Hz) [7] | Hedef 3200 Hz, ölçülen 3187–3194 örnek/s |
| Kayıt tetik eşiği | Muay Thai iMG: bileşke doğrusal ivme > 8 g [7]; ragbi MEMS temas algılama: 1–8 g, cinsiyet ve mevkiye göre değişiyor [9] | Hedef 8 g, yazılımda şu an 10 g |
| Şiddet bantları (tepe doğrusal ivme) | Muay Thai iMG: < 66 g, 66–106 g, > 106 g [7], [8] | Yeşil / Sarı / Kırmızı için kullanılacak |
| Ortalama akım | Konumlu düşme sistemi (5 mA) | ___ |
| Gecikme / önceden uyarı süresi | Ön-çarpma düşme (Biosensors, 2025): pencere başına 1.51×10⁻³ ms, 402/640 ms öncü süre |

## Hedef Değerler

Kural: kaynağı olmayan değer ___ bırakıldı. "Ölçülen" değerler Hafta 5 breadboard testlerinden geliyor ve hedef değil, hedefi sınamak için kullanılacak.

| Alan | Hedef | Gerekçe | Kaynak |
|---|---|---|---|
| Darbe eşiği (kayıt tetiği) | 8 g | Dövüş sporunda (Muay Thai) ağız koruyucu sensör, bileşke doğrusal ivme 8 g'yi aşınca kayda başlıyor. Bizde kart dururken 100 ms'lik tepe 2.06–4.36 g, eşiğin altında. Sensör yeri farklı (iMG dişe bağlı, bizimki kafa bandı/kask). Çarpışma sporlarında kullanılan eşikler 1–8 g arasında değişiyor ve en doğru eşik cinsiyete, mevkiye ve ragbi türüne göre farklı; bu yüzden 8 g bizim düzenekte yanlış alarm testiyle doğrulanacak: ___. Yazılımda henüz 10 g. | [7] s. 4–5; [9]; Hafta 5 ölçümü |
| Seviye sınırları (Yeşil / Sarı / Kırmızı) | Yeşil < 66 g, Sarı 66–106 g, Kırmızı > 106 g (tepe doğrusal ivme) | Muay Thai çalışmasındaki PLA bantları. 66 / 82 / 106 g, hafif travmatik beyin hasarı olasılığının %25 / %50 / %80'ine karşılık gelen çapalar; yazarlara göre tanı sınırı değil, risk çerçevesi. Açısal bantlar (4600 / 7900 rad/s²) için açısal ivme gerekiyor, MPU6050 açısal hız ölçüyor: ___. | [7] s. 2, 7; [8] |
| Örnekleme hızı | 3200 Hz | Dövüş sporu iMG'si ivme ve jiroskopta 1000 Hz kullanıyor; düşme ve akıllı saat çalışmalarındaki 50–100 Hz yavaş vücut hareketi için. ADXL375'in en yüksek hızı seçildi. Ölçülen 3187–3194 örnek/s, FIFO taşması 0; gürültü 800 Hz'te yarıya iniyor. Ölçüm aralığı: Muay Thai'de kaydedilen en büyük tepe 162.2 g, ADXL375'in ±200 g aralığında. | [7] s. 4, 6; ADXL375 veri sayfası; Hafta 5 ölçümü |
| Gecikme (darbe → uyarı) | ___ | Literatürdeki tek eşik 130 ms hava yastığı şişme süresi; iş güvenliği bağlamında, dövüş sporuna uymuyor. Ölçülen: tetikten yankıya 102.7–104.4 ms (≈100 ms özet penceresi dahil); kablosuz tek yön tahmini ortanca ≈1.4 ms (kalabalık kafe, RTT/2). Son yazılımda (09) ÖZET hesap bitince çıkıyor: 100 ms pencere + kartta hesap 133.7–192.3 ms (Hafta 6 masa denemesi); uçtan uca gecikme 09 ile ölçülmedi: ___ | Ön-çarpma düşme (Biosensors, 2025); Hafta 5 ölçümü |
| Ortalama akım | ___ | Literatürdeki tek değer 5 mA (100 Hz, GPS/NB-IoT'li düşme cihazı); ESP32-C3 + ESP-NOW donanımımızdan farklı. Akım henüz ölçülmedi. | Konumlu düşme sistemi |

Kaynaklar: [7] Del Vecchio vd. 2026, [8] Jansen vd. 2021 ve [9] Bolger vd. 2025 (bkz. 7. bölüm Kaynaklar), literature-comparison.pdf içindeki makaleler, ADXL375 veri sayfası (Analog Devices) ve Hafta 5 ölçümleri ([docs/hafta5_sensor_dogrulama.md](docs/hafta5_sensor_dogrulama.md)).

## Doğrulama (Hafta 6): statik kontrol ve tekrarlı düşürme

Ayrıntı ve düzenek: [docs/hafta6_statik_ve_dusurme.md](docs/hafta6_statik_ve_dusurme.md). Kod: `firmware/12_statik_kontrol`, `firmware/09_darbe_verici` + `10_cerceveli_alici`, `araclar/dusurme_kaydet.py`, `araclar/dusurme_ozet.py`. Veriler: `data/hafta6_dusurme/`.

**Statik kontrol** (her eksen yerçekimi yönündeyken ~1 g okunmalı):

| Eksen | +1 g konumunda ort (LSB) | −1 g konumunda ort (LSB) | Ofset (LSB) | Duyarlılık (LSB/g) | Kalibrasyonlu bileşke (+ / −, g) |
|---|---|---|---|---|---|
| X | 26.91 | −12.99 | 6.96 | 19.95 | 1.005 / 1.001 |
| Y | 28.85 | −10.06 | 9.40 | 19.45 | 1.001 / 1.011 |
| Z | 12.36 | −27.46 | −7.55 | 19.91 | 1.003 / 1.008 |

4 Aralık 2026, her konumda 10 s (~31 850 örnek), FIFO taşması 0. Ham çıktı: [`data/hafta6_statik/`](data/hafta6_statik/statik_kontrol_seri_monitor.txt). Kalibrasyonla altı konumun bileşkesi 1.001–1.011 g; kalibrasyonsuz (ofset 0, 20.5 LSB/g) 0.616–1.484 g. Duyarlılıklar veri sayfası aralığında (18.4–22.6 LSB/g); ofsetler X 349, Y 483, Z −379 mg (veri sayfası tipik ±400 mg). Hafta 5'teki durağan Z ortalamasının (12.66–15.22 LSB) beklenenden düşük çıkmasının nedeni Z ofseti. MPU6050 bileşkesi (kalibrasyonsuz, 2048 LSB/g) 0.960–1.083 g. Durağan std bu oturumda X 5.5–5.8, Y 5.7–5.9, Z 7.8–8.2 LSB: Hafta 5'tekinin (14.0–20.5 LSB) yaklaşık %40'ı. Farkın nedeni aşağıdaki gürültü kaydında ayrıldı.

**Hareketsiz gürültü kaydı** (7 Aralık 2026, `firmware/11_ham_gurultu_kaydi`, 60 s, 3200 Hz, FIFO taşması 0; veriler [`data/hafta6_gurultu/`](data/hafta6_gurultu/BENIOKU.md)):

| MPU6050 | std X / Y / Z (LSB) | Gürültü yoğunluğu X / Y / Z (mg/√Hz) |
|---|---|---|
| Açık (09 ile aynı ayar, 1 kHz okunuyor) | 4.69 / 4.97 / 6.77 | 5.9 / 6.4 / 8.5 |
| Kapalı (dokunulmadı) | 13.61 / 14.30 / 20.35 | 17.1 / 18.4 / 25.6 |

Aynı kablolar ve aynı oturumda, MPU6050 açıkken ADXL375 gürültüsü ~3 kat düşük ve veri sayfasının tipik değerine (5 mg/√Hz) yakın. Hafta 5'teki "veri sayfasının 3.6–5 katı" gürültü (02 kodu, MPU'ya dokunmuyordu) MPU kapalı koşuldaydı. Mekanizma ayrılmadı (I2C pinlerinin etkinleştirilmesi ve MPU'nun uyandırılması birlikte değişti). Kartın çalışma kodu 09 MPU'yu hep açık tuttuğu için gerçek çalışma gürültüsü düşük olan; yazılım ekibinin simülatörü `gurultu_3200hz_mpu_acik.csv`'ye göre ayarlanmalı.

**Tekrarlı düşürme** (4 Aralık 2026; halı üstüne serilmiş ince nevresim, her yükseklikte 5 deneme, elle düz bırakma; düzenek: breadboard + powerbank sert altlıkta, ADXL375 Z ekseni dikey):

| Yükseklik (cm) | n | ADXL375 ort (g) | ADXL375 std (g) | ADXL375 değişkenlik katsayısı | MPU6050 doymayan n | MPU6050 ort (g) | ADXL − MPU fark (g, doymayan) |
|---|---|---|---|---|---|---|---|
| 10 | 5 | 15.59 | 2.67 | %17.1 | 5 | 14.27 | 1.32 ± 3.84 |
| 20 | 5 | 32.41 | 13.20 | %40.7 | 2 | 15.46 | 5.93 ± 0.46 |
| 30 | 5 | 64.60 | 33.14 | %51.3 | 0 | — | — |

Deneme başına ADXL375 tepeleri (g): 10 cm 16.50, 10.95, 17.32, 15.86, 17.34; 20 cm 21.66, 30.66, 21.13, 53.49, 35.10; 30 cm 84.74, 46.24, 43.65, 113.09, 35.28. ADXL375 hiçbir denemede doymadı; 15 denemenin hepsi 26/26 HAM parçayla geldi, CRC hatası 0. Veriler: [`data/hafta6_dusurme/`](data/hafta6_dusurme/), istatistik `araclar/dusurme_ozet.py` ile (örneklem std, n − 1).

Bulgular: Ortalama ADXL375 tepesi yükseklikle her adımda arttı (10 cm 15.59 g, 20 cm 32.41 g, 30 cm 64.60 g). Değişkenlik katsayısı yükseklikle büyüdü (%17.1, %40.7, %51.3); saçılmanın büyük kısmı elle bırakmada inişin düz olmamasından geliyor: 30 cm'de yamuk düştüğü gözlenen 1. ve 4. denemelerde (84.74 ve 113.09 g) tepe anında yatay bileşen 25.7 ve 51.0 g idi ve tepe tetikten ~20 ms sonra geldi; bu ikisi çıkarılınca 30 cm 41.72 ± 5.73 g (%13.7). MPU6050 10 cm'de doymadı ve ADXL375'ten ortalama 1.32 ± 3.84 g düşük okudu (deneme başına −4.62 ile +5.22 g arası), 20 cm'de 5 denemenin 3'ünde, 30 cm'de 5'in 5'inde ±16 g sınırına dayandı; yani 20 cm ve üstü bu düzenekteki darbeleri yalnız ADXL375 ölçebildi.

Sınırlamalar: elle bırakma (açı kontrolsüz, yükseklik şerit metreyle ölçüldü; bir sonraki adım kılavuzlu bırakma), MPU6050 kalibre edilmedi (2048 LSB/g, ofset yok), iki sensör breadboard'da farklı noktalarda. Breadboard + powerbank kafa değildir; bu değerler kafa darbesine aktarılmaz, algılayıcı ve iletim zincirinin doğrulamasıdır. Aynı gün ilk 10 cm denemeleri karışık yüzeyde yapıldığı için tekrarlandı (ayrı klasörde: `data/ilk_10cm_karisik_yuzey/`).

## Haftalık Notlar

- [Hafta 4: Sensörsüz ESP-NOW testi](docs/hafta4_espnow_testi.md)
- [Hafta 5: Sensörlerin breadboard'da doğrulanması](docs/hafta5_sensor_dogrulama.md)
- [Hafta 6: Statik kontrol ve tekrarlı düşürme denemesi](docs/hafta6_statik_ve_dusurme.md)

## Lisans

Bu proje [MIT Lisansı](LICENSE) ile paylaşılmıştır.
