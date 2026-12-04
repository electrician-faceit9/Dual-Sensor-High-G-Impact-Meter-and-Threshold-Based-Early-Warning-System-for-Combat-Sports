# Bilgisayarda doğrulama (kart gerekmez)

Kart kodlarının mantığını bilgisayarda, yazılım ekibinin Python koduyla karşılaştırır.
Gerekenler: g++ (C++17), Python 3 + numpy, `bitirme-sinyal-isleme` deposunun bir kopyası.
`SINYAL` = o deponun klasörü.

1. Hesap (hesap.h ↔ `_kart_hesabi`):
   ```
   python olay_uret.py SINYAL          # gürültü 0.2 g; ikinci deneme: python olay_uret.py SINYAL 0.8
   g++ -O2 -std=c++17 -o hesap_karsilastir hesap_karsilastir.cpp
   ./hesap_karsilastir                 # "alan uyusmazligi: 0" beklenir
   ```
2. Uçtan uca (09 verici → hava → 10 alıcı → USB baytları → yazılım ekibinin ayrıştırıcısı):
   ```
   g++ -std=gnu++17 -O1 -Itaklit -I../09_darbe_verici -o sim_verici sim_verici.cpp
   g++ -std=gnu++17 -O1 -Itaklit -I../10_cerceveli_alici -o sim_alici sim_alici.cpp
   ./sim_verici      # havadaki_paketler.bin (%15 paket kaybı, %30 kayıp onay taklidi)
   ./sim_alici       # usb_akisi.bin
   python akis_dogrula.py SINYAL       # her olay 26/26 parça, "kart vs Python fark: yok" beklenir
   ```
`taklit/` klasörü Arduino, SPI, Wire, WiFi ve ESP-NOW'un en basit taklitleri; ADXL375 FIFO'su
3190 örnek/s, 15 LSB gürültü ve beş yarım sinüs darbeyle (2.00, 2.05, 3.00, 3.15, 4.50 s) taklit
edilir. Zamanlama gerçek kartı temsil etmez: hesap süresi ve gerçek kayıp kartta ölçülmeli.
