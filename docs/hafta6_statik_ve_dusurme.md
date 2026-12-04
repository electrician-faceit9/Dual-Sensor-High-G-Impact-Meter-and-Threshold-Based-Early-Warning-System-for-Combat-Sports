# Hafta 6: Statik kontrol ve tekrarlı düşürme denemesi (breadboard)

Danışman notu: Doğrulanmış bir hedef değer yoksa sistem kendi deney düzeneğiyle doğrulanır. Bu hafta statik kontrol ve tekrarlı düşürme denemesi yapılacak; PCB gerekmiyor, kanıt breadboard ölçümü.

Haftalık form (6/7): her eksen yerçekimi yönündeyken ~1 g okunmalı; üç yükseklikten aynı yumuşak yüzeye beşer düşürme; her denemede tepe ivme (ADXL375 ve MPU6050 ayrı), tepenin zaman damgası, MPU6050 doydu mu; yükseklik başına ortalama, standart sapma, değişkenlik katsayısı; csv'ler `data` klasöründe.

Bu dosyadaki yükseklik, tekrar sayısı ve süreler deney tasarımı tercihidir, ölçüm sonucu değildir. Sonuç tablolarındaki `___` alanları ölçümle doldurulacak.

## 0. Ön koşul: yeni kodlar kartta çalışıyor mu?
Düşürmede verici bilgisayara kabloyla bağlı olamaz; veri kablosuz gelmeli. Bu yüzden önce masada:

1. Alıcıya `10_cerceveli_alici`, vericiye `09_darbe_verici` yüklenir (ikisi de bilgisayarda mantık testinden geçti, kartta henüz denenmedi).
2. Verici USB'deyken seri monitörde `# OLAY ... hesap ... us` ve `tetik kapali ... us` satırları okunur (karta parmakla vurarak).
3. Alıcı bilgisayarda: `python araclar/dusurme_kaydet.py COM8 --yukseklik 0` → her vuruşta "26/26" ve DURUM sayacı artıyor mu?

Masa denemesi 4 Aralık 2026 (kalemle ADXL375 modülüne 10 vuruş, kalibrasyon henüz yok). Vericinin seri çıktısı: [`data/hafta6_masa/verici_seri_monitor.txt`](../data/hafta6_masa/verici_seri_monitor.txt).

| Kontrol | Sonuç |
|---|---|
| 09 ve 10 derlendi, yüklendi | Evet (ilk açılışta MPU6050 `WHO_AM_I = 0xFF`: gevşek kablo; kablolar bastırılınca 0x68) |
| ADXL375 / MPU6050 okuma hızı (olay yokken) | 3187.8–3190.4 örnek/s / 996.0–998.8 okuma/s, MPU okuma hatası 0 |
| Kartta hesap süresi | 133.7–192.3 ms (10 olay) |
| Olay penceresi dolduktan sonra tetiğin kapalı kaldığı süre (hesap + 27 paket) | 242.5–302.6 ms |
| Tam gelen olay (26/26 HAM, bilgisayar tarafı) | 10 / 10, CRC hatası 0 |
| Olay paketlerinde yeniden gönderim | 0 (10 × 27 paketin hepsi ilk denemede onaylandı) |
| Olay yokken DURUM paketleri | Bir dönemde (durum 35–205 arası, ~3 dakika) toplam 104 yeniden gönderim ve 27 vazgeçilen paket; sonrasında 0. Nedeni bilinmiyor |
| ADXL375 tepe / MPU6050 tepe (kalem vuruşu) | 14.98–26.49 g / 1.16–1.24 g |

Yorum: Hesap süresinin çoğu matematikten değil, hesabın her `loop()` turunda tek küçük adım ilerlemesinden geliyor (FIFO taşmasın diye). Tetiğin kapalı kalma süresi ~0.24–0.30 s; bu sürede gelen ikinci darbe kaçar. Düşürme denemesini etkilemez (denemeler saniyelerle ayrık); sonraki sürümde hesap ve gönderim aynı tur içinde süre sınırıyla birkaç adım ilerletilerek kısaltılabilir. Kalem vuruşu yalnız ADXL375 modülünü titrettiği ve çok kısa olduğu için MPU6050 (ayrı modül, 1 kHz, 184 Hz filtre) vuruşu neredeyse görmedi; iki sensörün karşılaştırması düşürmede yapılacak.

## 1. Statik kontrol (6 yönlü)
Amaç: (a) ADXL375 durağanken her yönde 1 g okuyor mu, (b) eksen başına ofset ve duyarlılık (ortak sözleşmede `___` olan sabit kalibrasyon). Hafta 5'te durağan Z ortalaması 12.66–15.22 LSB çıkmıştı (tipik duyarlılıkla ~20 LSB beklenirdi); bu ölçüm farkın ofsetten mi duyarlılıktan mı geldiğini ayırır.

Kod: `firmware/12_statik_kontrol`. Kart sırayla +Z, −Z, +X, −X, +Y, −Y yukarı bakacak şekilde bir kutunun düz yüzüne dayanır; her konumda 2 s bekleme + 10 s ölçüm (≈32 000 örnek). Kod eksen başına `ofset = (yukarı + aşağı) / 2`, `duyarlılık = (yukarı − aşağı) / 2` hesaplar ve 09'a yapıştırılacak iki satırı basar.

| Eksen | Ofset (LSB) | Ofset (mg) | Duyarlılık (LSB/g) | Veri sayfası |
|---|---|---|---|---|
| X | ___ | ___ | ___ | ofset tipik ±400 mg; duyarlılık 18.4–22.6, tipik 20.5 |
| Y | ___ | ___ | ___ | |
| Z | ___ | ___ | ___ | |

| Konum | Bileşke, kalibrasyonlu (g) | Bileşke, 20.5 LSB/g + ofset 0 (g) | MPU6050 bileşke (g) | ADXL std X/Y/Z (LSB) |
|---|---|---|---|---|
| +Z … −Y | ___ | ___ | ___ | ___ |

Kalibrasyon sabitleri 09'a (`OFSET_LSB`, `LSB_PER_G`) ve yazılım ekibine verilir; iki taraf aynı sayıyı kullanır.

## 2. Tekrarlı düşürme denemesi
Amaç: Aynı darbe aynı sonucu veriyor mu (değişkenlik katsayısı), yükseklik arttıkça tepe değer artıyor mu, MPU6050'nin doymadığı denemelerde iki sensör arasındaki fark ne kadar. Ek olarak kartın Δv'si yükseklikten hesaplanan çarpma hızıyla karşılaştırılır.

Kart tarafı: `09_darbe_verici` protokol sürümü 2 ile ÖZET'in sonunda ADXL375 tepe anını ve aynı penceredeki MPU6050 ivme tepesini (±16 g, 1 kHz, 184 Hz filtre) gönderir. MPU6050 ±16 g'de doyar; ayrıca daha düşük örnekleme hızı ve filtre nedeniyle kısa darbelerde ADXL375'ten düşük tepe vermesi beklenir. Bu fark ölçüm hatasının yanında bant genişliği farkını da içerir.

Referans: serbest düşmede çarpma hızı `v_ref = √(2·g·h)` (hava direnci ihmal).

| h (cm) | v_ref (m/s) | Düşme süresi (ms) |
|---|---|---|
| 5 | 0.990 | 101 |
| 10 | 1.400 | 143 |
| 20 | 1.981 | 202 |
| 30 | 2.426 | 247 |

Düşme süresi 50 ms'lik tetik öncesi pencereden uzun olduğu için HAM'in ilk örnekleri kart düşerken alınır; ivmeölçer orada ~0 g okumalı (`serbest_dusme_g` sütunu). Bu, statik kalibrasyonun ikinci bir kontrolüdür.

### Düzenek
- Breadboard ve powerbank sert bir altlığa (kontrplak, kutu kapağı) bantla sabitlenir; atlama kabloları bantlanır. Verici powerbank'ten beslenir, alıcı bilgisayarda.
- Yükseklik: duvara/kutuya cetvel bantlanır; h = altlığın alt yüzü ile çarpma yüzeyi arası.
- Bırakma: kart düz (Z ekseni dikey), elle, itmeden. Her yükseklikte aynı yüzey.
- Yüzey: önce yumuşak bir yüzey (yoga matı / katlanmış havlu). Sert masada tepe ivme ADXL375'in ±200 g aralığını aşabilir ve breadboard kabloları yerinden çıkabilir; bu yüzden en düşük yükseklikten başlanır, `ADXL DOYDU` uyarısı görülürse yükseklik artırılmaz.
- Telefonla yandan ağır çekim video (isteğe bağlı): bırakma yüksekliği ve sekme kontrolü.

### Yürütme
Seçilen yükseklikler: 10, 20, 30 cm (her biri 5 deneme, aynı yumuşak yüzey). İlk bırakma öncesi 10 cm'den bir deneme bırakması yapılıp ADXL doyması kontrol edilir (kayda alınmaz; `--klasor` ile ayrı klasöre yazılabilir).

1. `python araclar\dusurme_kaydet.py COM8 --yukseklik 10 --deneme 5 --yuzey yoga_mati --ofset … --duyarlilik …` (ofset/duyarlılık 1. adımdan). 5 deneme gelince program kendisi biter.
2. Her bırakmadan sonra ekranda `Deneme n` satırı görülür, kart alınır, sıradaki bırakılır (denemeler arası en az birkaç saniye; 2 s içinde gelen ikinci olay "ek" sayılır ve özete girmez).
3. Aynısı `--yukseklik 20` ve `--yukseklik 30` ile.
4. Her deneme `data\hafta6_dusurme\h<yükseklik>cm_d<no>.csv` (özet satırı) ve `..._ham.csv` (480 ham örnek) olarak kaydedilir; hepsi ayrıca `tum_denemeler.csv`'de.
5. `python araclar\dusurme_ozet.py` → deneme listesi ve yükseklik başına tablo (aşağıya yapıştırılır).

### Sonuç tablosu (dusurme_ozet.py çıktısı, 4 Aralık 2026)
Yüzey: halı üstüne ince nevresim (yatakta 10 cm'den tepe 10 g tetik eşiğinin altında kaldı, olay oluşmadı). İlk 10 cm denemeleri karışık yüzeyde (çıplak zemin + örtü) yapıldığı için tekrarlandı; o 5 deneme `data/ilk_10cm_karisik_yuzey/` klasöründe, istatistiğe katılmadı. Bir deneme bırakması `data/deneme_birakmasi/`.

| Yükseklik (cm) | n | ADXL375 ort (g) | ADXL375 std (g) | ADXL375 değişkenlik katsayısı | MPU6050 doymayan n | MPU6050 ort (g) | MPU6050 std (g) | MPU6050 değişkenlik katsayısı | ADXL − MPU fark (g, doymayan) |
|---|---|---|---|---|---|---|---|---|---|
| 10 | 5 | 15.59 | 2.67 | %17.1 | 5 | 14.27 | 2.32 | %16.3 | 1.32 ± 3.84 |
| 20 | 5 | 32.41 | 13.20 | %40.7 | 2 | 15.46 | 0.83 | %5.4 | 5.93 ± 0.46 |
| 30 | 5 | 64.60 | 33.14 | %51.3 | 0 | — | — | — | — |

| Yükseklik | Deneme | ADXL375 (g) | MPU6050 (g) | MPU doydu | Tepe anında X / Y / Z (g) |
|---|---|---|---|---|---|
| 10 | 1–5 | 16.50, 10.95, 17.32, 15.86, 17.34 | 15.98, 15.57, 15.93, 10.64, 13.24 | hiçbiri | Z baskın (yatay ≤ 5.2 g) |
| 20 | 1–5 | 21.66, 30.66, 21.13, 53.49, 35.10 | 16.05, 18.44, 14.87, 21.90, 17.19 | 2, 4, 5 | 4. deneme: 9.38 / 18.23 / 49.40 |
| 30 | 1–5 | 84.74, 46.24, 43.65, 113.09, 35.28 | 21.92, 17.95, 23.54, 26.84, 16.72 | hepsi | 1.: 9.98 / 23.68 / 80.75; 4.: 22.21 / 45.89 / 100.94 (ikisi de "yamuk düştü" gözlemi) |

Doyan denemelerdeki MPU6050 değerleri gerçek tepe değildir (bir eksen ±16 g'ye dayanmış). Yamuk düştüğü gözlenen 30 cm 1. ve 4. denemeler çıkarılınca 30 cm: 41.72 ± 5.73 g (%13.7); 20 cm 4. deneme çıkarılınca 20 cm: 27.14 ± 6.88 g (%25.3). Ana tablo bütün denemelerle verilir; bu ikinci hesap saçılmanın kaynağını göstermek içindir.

Bulgular: README "Doğrulama (Hafta 6)" bölümünde.

Ek (Δv): kartın Δv'si bu yüzeyde v_ref ile karşılaştırılamadı: yumuşak yüzeyde ivme 5 g'nin üstünde 8.8–16.0 ms kaldı, ama yükselmenin başından bitişine çarpışma daha uzun sürdü (deneme bırakmasında ~70 ms); bu sürede yerçekiminin katkısı g·T kadardır (70 ms için ~0.7 m/s) ve kart sektiği için Δv ≈ v_ref·(1 + e) olur. Değerler csv'lerde (`delta_v_m_s`).

### Δv / v_ref nasıl okunur
- Kart sekmeyi de ölçer: sekme yoksa Δv ≈ v_ref, sekme varsa Δv ≈ v_ref·(1 + e) (e: sekme katsayısı). Videodaki sekme yüksekliği h_s ise e ≈ √(h_s / h).
- Kartın Δv tanımı yalnız |a − a_ref| > 2 g olan bölgeyi integre ediyor (geçici eşik). Yumuşak yüzeyde darbe uzun ve düşük genlikli olursa Δv eksik çıkabilir; HAM verisinden daha düşük eşikle yeniden hesaplanıp karşılaştırılabilir (yazılım ekibi).
- Çarpışma süresince yerçekimi de etki eder; birkaç ms'lik darbede bu katkı g·T ≈ 0.05 m/s mertebesindedir.

### Sınırlamalar
- Elle bırakma: yükseklik ve kartın açısı tekrar tekrar biraz değişir; tekrarlanabilirlikteki saçılmanın bir kısmı düzenekten gelir.
- Breadboard ve powerbank, kask ya da kafa bandı değildir; bulunan tepe ivme değerleri kafa darbesine aktarılamaz. Bu deney algılayıcı ve iletim zincirinin doğrulamasıdır.
