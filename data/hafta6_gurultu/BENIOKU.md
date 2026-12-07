# Hareketsiz gürültü kaydı (7 Aralık 2026)

Kod: `firmware/11_ham_gurultu_kaydi` (3200 Hz, FIFO, ham LSB, kalibrasyon yok). Kart masada, Z yukarı,
hareketsiz; 60 s. Kayıt: `araclar/seri_kaydet.py --sessiz`.

| Dosya | MPU6050 | Örnek | FIFO taşması | std X / Y / Z (LSB) | Gürültü yoğunluğu X / Y / Z (mg/√Hz) |
|---|---|---|---|---|---|
| `gurultu_3200hz_mpu_acik.csv` | açık: 09 ile aynı ayar, 1 kHz okunuyor (`MPU_ACIK = true`) | 191 530 | 0 | 4.69 / 4.97 / 6.77 | 5.9 / 6.4 / 8.5 |
| `gurultu_3200hz_mpu_kapali.csv` | kapalı: koda dokunulmadı (`MPU_ACIK = false` ile aynı) | 191 568 (kayıttaki 191 574'ün son 6'sı dosyaya yazılmadı) | 0 | 13.61 / 14.30 / 20.35 | 17.1 / 18.4 / 25.6 |

Gürültü yoğunluğu = std / (duyarlılık × √1600 Hz); duyarlılık 19.946 / 19.451 / 19.908 LSB/g (Hafta 6 statik kontrol).
Veri sayfası tipik değeri 5 mg/√Hz.

Kartın gerçek çalışma koşulu (09) MPU açık olandır; simülatör için `gurultu_3200hz_mpu_acik.csv` kullanılmalı.
MPU kapalıyken gürültü ~3 kat yüksek ve bütün frekanslarda düz (1–1596 Hz arası 17–27 mg/√Hz); 60 s boyunca sabit.
Neden bilinmiyor: iki kayıt arasında hem I2C pinlerinin etkinleştirilmesi hem MPU'nun uyandırılması değişti.

Diğer dosyalar: `ham_kayit_*` kartın yazdığı her şey (MPU açık kaydında RST öncesi otomatik başlayan ~21 000 satır dahil),
`gurultu_ilk_deneme_yarim.csv` RST'de port koptuğu için yarım kalan ilk deneme (kullanılmaz).
