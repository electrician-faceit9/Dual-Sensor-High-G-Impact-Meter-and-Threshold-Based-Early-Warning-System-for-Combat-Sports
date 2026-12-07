"""
Seri porttaki satırları hem ekrana yazar hem de bir dosyaya kaydeder.

Kurulum (bir kez):   pip install pyserial
Kullanım:            python seri_kaydet.py COM8 alici.csv
                     python seri_kaydet.py COM7 gurultu_3200hz.csv --sessiz
Durdurmak için:      Ctrl+C

--sessiz: Saniyede binlerce satır gelen kayıtlar için (11_ham_gurultu_kaydi). Ekrana yalnız '#'
          ile başlayan satırları ve 2 s'de bir satır sayısını yazar.

Kartın RST düğmesine basılınca ESP32-C3'ün yerleşik USB'si bir anlığına kopar ve port kaybolur.
Program bu durumda kapanmaz: "port koptu, bekleniyor" yazar, port geri gelince aynı dosyaya
yazmaya devam eder. Yani önce programı başlat, sonra RST'ye bas.

Not: Aynı portu Arduino IDE'nin seri monitörü açıkken kullanamazsın; önce onu kapat.
Not 2: 10_cerceveli_alici ikili çerçeve basar; onu bu araçla değil, dusurme_kaydet.py ya da
yazılım ekibinin programıyla oku.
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


def ac():
    """Port açılana kadar dener (RST sonrası port birkaç yüz ms kaybolur)."""
    bekledi = False
    while True:
        try:
            return serial.Serial(port, 115200, timeout=1)
        except serial.SerialException:
            if not bekledi:
                print(f"  {port} bekleniyor (kart takili mi, seri monitor kapali mi?)")
                bekledi = True
            time.sleep(0.2)


with open(dosya, "w", encoding="utf-8", newline="") as f:
    print(f"{port} dinleniyor, {dosya} dosyasina yaziliyor. Durdurmak icin Ctrl+C.")
    s = ac()
    try:
        while True:
            try:
                ham = s.readline()
            except serial.SerialException:
                print("  port koptu (RST?), yeniden baglaniliyor...")
                try:
                    s.close()
                except Exception:
                    pass
                time.sleep(0.3)
                s = ac()
                print("  yeniden baglandi")
                continue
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
    finally:
        try:
            s.close()
        except Exception:
            pass

print(f"\nBitti: {satir_sayisi} satir {dosya} dosyasina kaydedildi.")
