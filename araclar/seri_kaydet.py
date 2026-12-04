"""
Seri porttaki satırları hem ekrana yazar hem de bir dosyaya kaydeder.

Kurulum (bir kez):   pip install pyserial
Kullanım:            python seri_kaydet.py COM8 alici.csv
                     python seri_kaydet.py COM7 verici.csv
                     python seri_kaydet.py COM7 gurultu_3200hz.csv --sessiz
Durdurmak için:      Ctrl+C

--sessiz: Saniyede binlerce satır gelen kayıtlar için (11_ham_gurultu_kaydi). Ekrana yalnız '#'
          ile başlayan satırları ve 2 s'de bir satır sayısını yazar; ekran yavaşlığı kaydı
          geciktirmesin diye.

Not: Aynı portu Arduino IDE'nin seri monitörü açıkken kullanamazsın; önce onu kapat.
Her satırın başına bilgisayarın saati (ms) eklenmez; satırlar kartın yazdığı gibi kaydedilir.
Not 2: 10_cerceveli_alici ikili çerçeve basar; onu bu araçla değil, yazılım ekibinin
programıyla oku.
"""
import sys
import time
import serial

argumanlar = [a for a in sys.argv[1:] if a != "--sessiz"]
sessiz = "--sessiz" in sys.argv[1:]
if len(argumanlar) != 2:
    print("Kullanim: python seri_kaydet.py <PORT> <DOSYA> [--sessiz]   ornek: python seri_kaydet.py COM8 alici.csv")
    sys.exit(1)

port, dosya = argumanlar
satir_sayisi = 0
son_bilgi = time.time()

with serial.Serial(port, 115200, timeout=1) as s, open(dosya, "w", encoding="utf-8", newline="") as f:
    print(f"{port} dinleniyor, {dosya} dosyasina yaziliyor. Durdurmak icin Ctrl+C.")
    try:
        while True:
            ham = s.readline()
            if not ham:
                continue
            satir = ham.decode("utf-8", errors="replace").rstrip("\r\n")
            f.write(satir + "\n")
            satir_sayisi += 1
            if not sessiz:
                print(satir)
                f.flush()
            else:
                if satir.startswith("#"):
                    print(satir)
                if time.time() - son_bilgi >= 2:
                    son_bilgi = time.time()
                    f.flush()
                    print(f"  {satir_sayisi} satir")
    except KeyboardInterrupt:
        pass

print(f"\nBitti: {satir_sayisi} satir {dosya} dosyasina kaydedildi.")
