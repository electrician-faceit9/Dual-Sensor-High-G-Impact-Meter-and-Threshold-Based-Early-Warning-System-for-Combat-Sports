"""
Düşürme denemesi kaydı (Hafta 6). 10_cerceveli_alici'nin USB çerçevelerini okur, her olayı
(1 ÖZET + 26 HAM) birleştirir; her denemeyi ayrı bir csv dosyasına yazar.

Kurulum (bir kez):   pip install pyserial
Kullanım:            python araclar\\dusurme_kaydet.py COM8 --yukseklik 10 --deneme 5 --yuzey yoga_mati
  --yukseklik : bırakma yüksekliği (cm). Dosya adına girer.
  --deneme    : bu yükseklikte kaç deneme yapılacak; o kadar deneme gelince program kendisi biter.
                Verilmezse Ctrl+C ile bitirilir.
  --ofset / --duyarlilik : 12_statik_kontrol çıktısı (serbest düşme kontrolü için; verilmezse
                0 LSB ve 20.5 LSB/g)
Bilgisayarda deneme: python dusurme_kaydet.py --dosya usb_akisi.bin --yukseklik 10

Dosyalar (--klasor, varsayılan data\\hafta6_dusurme):
  h10cm_d01.csv      : 1. denemenin özeti (başlık + bir satır)
  h10cm_d01_ham.csv  : aynı denemenin 480 ham örneği (ax..gz, LSB)
  tum_denemeler.csv  : bütün denemelerin satırları alt alta (dusurme_ozet.py bunu okur)
Aynı yükseklikle programı yeniden başlatırsan numara kaldığı yerden devam eder.
Bir denemeden sonraki 2 s içinde ikinci bir olay gelirse (sekme, kartı tutarken çarpma) yeni deneme
sayılmaz; "_ek1" ekiyle ayrı kaydedilir ve özete katılmaz.

Sütunlar:
  adxl_tepe_g, adxl_tepe_us : ADXL375 bileşke tepesi (kartın hesabı) ve anı (vericinin µs saati)
  mpu_tepe_g, mpu_tepe_us   : aynı pencerede MPU6050 ivme bileşkesi tepesi (±16 g, 2048 LSB/g) ve anı
  mpu_doydu                 : 1 ise MPU6050 ±16 g sınırına dayandı; tepe değeri gerçek değil
  adxl_doydu, fifo_tasti    : kart bayrakları
  delta_v_m_s, v_ref_m_s    : kartın Δv'si; v_ref = √(2·g·h) (bırakma yüksekliğinden çarpma hızı)
  serbest_dusme_g           : pencerenin ilk 64 örneğinin (~20 ms) ortalama ivme VEKTÖRÜNÜN büyüklüğü (düşerken ~0 g)
Zamanlar: adxl_tepe_us = tetik + (tepe örneği − 160) × 1/3190 s (ölçülen örnekleme hızı).
"""
import argparse
import csv
import glob
import math
import os
import re
import struct
import time

G0 = 9.80665
TOPLAM, PARCA_TOPLAM, ON_TETIK = 480, 26, 160
ORNEK_US = 1e6 / 3190.0
OZET1 = struct.Struct("<BBBHIHhhhHHHHBBH")          # sürüm 1, 29 bayt
OZET2 = struct.Struct("<BBBHIHhhhHHHHBBHHHiB")      # sürüm 2, 38 bayt
DURUM = struct.Struct("<BBBHIHB")
HAM_BAS = struct.Struct("<BBHBBHBI")
ORNEK = struct.Struct("<6h")
SUTUNLAR = ["yukseklik_cm", "deneme_no", "ek", "yuzey", "pc_zamani", "sira_no", "tetik_us",
            "adxl_tepe_g", "adxl_tepe_us", "mpu_tepe_g", "mpu_tepe_us", "mpu_doydu", "adxl_doydu",
            "fifo_tasti", "delta_v_m_s", "v_ref_m_s", "hic15", "darbe_suresi_us", "serbest_dusme_g",
            "ham_parca"]


def crc16(veri, crc=0xFFFF):
    for b in veri:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF if crc & 0x8000 else (crc << 1) & 0xFFFF
    return crc


class Cerceve:
    """[AA 55][uzunluk][yük][CRC] akışından yükleri çıkarır."""
    def __init__(self):
        self.t = bytearray()
        self.crc_hatasi = 0

    def besle(self, veri):
        self.t += veri
        cikti = []
        while True:
            i = self.t.find(b"\xAA\x55")
            if i < 0:
                del self.t[:max(0, len(self.t) - 1)]
                return cikti
            del self.t[:i]
            if len(self.t) < 4:
                return cikti
            n = self.t[2] | (self.t[3] << 8)
            if n == 0 or n > 250:
                del self.t[:1]
                continue
            if len(self.t) < n + 6:
                return cikti
            govde = bytes(self.t[2:4 + n])
            if crc16(govde) != (self.t[4 + n] | (self.t[5 + n] << 8)):
                self.crc_hatasi += 1
                del self.t[:1]
                continue
            del self.t[:n + 6]
            cikti.append(govde[2:])


def csv_yaz(yol, basliklar, satirlar):
    with open(yol, "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(basliklar)
        w.writerows(satirlar)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("port", nargs="?")
    ap.add_argument("--dosya", help="seri port yerine ikili akış dosyası (deneme için)")
    ap.add_argument("--yukseklik", type=float, required=True, help="bırakma yüksekliği, cm")
    ap.add_argument("--deneme", type=int, default=0, help="bu yükseklikte yapılacak deneme sayısı")
    ap.add_argument("--yuzey", default="", help="çarpma yüzeyi (ör. yoga_mati)")
    ap.add_argument("--klasor", default=os.path.join("data", "hafta6_dusurme"))
    ap.add_argument("--ofset", type=float, nargs=3, default=[0.0, 0.0, 0.0])
    ap.add_argument("--duyarlilik", type=float, nargs=3, default=[20.5, 20.5, 20.5])
    a = ap.parse_args()
    if not a.port and not a.dosya:
        ap.error("port ya da --dosya gerekli")

    os.makedirs(a.klasor, exist_ok=True)
    h_ad = f"h{a.yukseklik:g}cm"
    mevcut = [int(m.group(1)) for p in glob.glob(os.path.join(a.klasor, h_ad + "_d*.csv"))
              if (m := re.search(r"_d(\d+)\.csv$", p))]
    durum = {"deneme": max(mevcut, default=0), "yeni": 0, "ek": 0, "son_tetik": None, "dstr": 0,
             "eksik": 0}
    v_ref = math.sqrt(2 * G0 * a.yukseklik / 100)
    tum_yol = os.path.join(a.klasor, "tum_denemeler.csv")
    if not os.path.exists(tum_yol):
        csv_yaz(tum_yol, SUTUNLAR, [])

    cer = Cerceve()
    acik = {}

    def yaz(no, o):
        ozet, parca = o["ozet"], o["parca"]
        if ozet is None:
            durum["eksik"] += 1
            print(f"  !! olay {no}: OZET gelmedi ({len(parca)}/26 HAM parca), kaydedilmedi")
            return
        ornek = [None] * TOPLAM
        for ilk, ornekler in parca.values():
            for k, s in enumerate(ornekler):
                ornek[ilk + k] = s
        serbest = ""
        if all(ornek[i] is not None for i in range(64)):
            # önce eksen ortalaması, sonra büyüklük: tek tek örneklerin büyüklüğünü ortalamak
            # gürültüden dolayı serbest düşmede bile ~0.5 g verir
            m = [sum((ornek[i][e] - a.ofset[e]) / a.duyarlilik[e] for i in range(64)) / 64 for e in range(3)]
            serbest = f"{math.sqrt(sum(v * v for v in m)):.3f}"
        sira, t_us, tepe, dv, hic, sure, bay = ozet[3], ozet[4], ozet[5], ozet[11], ozet[12], ozet[10], ozet[14]
        if len(ozet) > 16:
            idx, mpu_cg, mpu_dt, mpu_bay = ozet[16], ozet[17], ozet[18], ozet[19]
            adxl_t = t_us + round((idx - ON_TETIK) * ORNEK_US)
            mpu_g = "" if mpu_bay & 0x02 else f"{mpu_cg / 100:.2f}"
            mpu_t = "" if mpu_bay & 0x02 else t_us + mpu_dt
            mpu_doydu = int(bool(mpu_bay & 0x01))
        else:  # sürüm 1 verici: MPU alanı yok
            adxl_t, mpu_g, mpu_t, mpu_doydu = "", "", "", ""

        ek = durum["son_tetik"] is not None and ((t_us - durum["son_tetik"]) & 0xFFFFFFFF) < 2_000_000
        if ek:
            durum["ek"] += 1
            ad = f"{h_ad}_d{durum['deneme']:02d}_ek{durum['ek']}"
        else:
            durum["deneme"] += 1
            durum["yeni"] += 1
            durum["ek"] = 0
            durum["son_tetik"] = t_us
            ad = f"{h_ad}_d{durum['deneme']:02d}"
        satir = [a.yukseklik, durum["deneme"], int(ek), a.yuzey, time.strftime("%Y-%m-%d %H:%M:%S"), sira,
                 t_us, f"{tepe / 100:.2f}", adxl_t, mpu_g, mpu_t, mpu_doydu, int(bool(bay & 0x01)),
                 int(bool(bay & 0x08)), f"{dv / 1000:.3f}", f"{v_ref:.3f}", f"{hic / 10:.1f}", sure, serbest,
                 len(parca)]
        csv_yaz(os.path.join(a.klasor, ad + ".csv"), SUTUNLAR, [satir])
        csv_yaz(os.path.join(a.klasor, ad + "_ham.csv"), ["ornek_no", "ax", "ay", "az", "gx", "gy", "gz"],
                [[i, *s] for i, s in enumerate(ornek) if s is not None])
        with open(tum_yol, "a", newline="", encoding="utf-8") as f:
            csv.writer(f).writerow(satir)

        uyari = []
        if bay & 0x01: uyari.append("ADXL DOYDU")
        if mpu_doydu == 1: uyari.append("MPU doydu")
        if bay & 0x08: uyari.append("FIFO TASTI")
        if len(parca) < PARCA_TOPLAM: uyari.append(f"HAM {len(parca)}/26")
        bas = f"  EK OLAY (deneme {durum['deneme']}'den <2 s sonra, ozete katilmaz)" if ek else \
              f"  Deneme {durum['deneme']}"
        print(f"{bas}: ADXL {tepe / 100:.2f} g, MPU {mpu_g or '-'} g, dv {dv / 1000:.3f} m/s "
              f"(v_ref {v_ref:.3f}), serbest dusme {serbest or '-'} g -> {ad}.csv"
              + ("  !! " + ", ".join(uyari) if uyari else ""))

    def isle(yuk, simdi):
        if len(yuk) >= 2:
            tip = yuk[1]
            if tip == 0x02 and len(yuk) >= DURUM.size:
                durum["dstr"] += 1
            elif tip == 0x01 and len(yuk) in (OZET1.size, OZET2.size):
                v = (OZET2 if len(yuk) == OZET2.size else OZET1).unpack(yuk)
                acik.setdefault(v[3], {"ozet": None, "parca": {}, "t": simdi})["ozet"] = v
            elif tip == 0x03 and len(yuk) >= HAM_BAS.size:
                (_, _, no, pno, _, ilk, n, _) = HAM_BAS.unpack_from(yuk)
                if len(yuk) == HAM_BAS.size + n * ORNEK.size:
                    orn = [ORNEK.unpack_from(yuk, HAM_BAS.size + k * ORNEK.size) for k in range(n)]
                    acik.setdefault(no, {"ozet": None, "parca": {}, "t": simdi})["parca"][pno] = (ilk, orn)
        for no in sorted(acik):
            o = acik[no]
            if (o["ozet"] is not None and len(o["parca"]) == PARCA_TOPLAM) or simdi - o["t"] > 1.0:
                yaz(no, acik.pop(no))

    def bitti():
        return a.deneme and durum["yeni"] >= a.deneme

    print(f"{h_ad}: v_ref = {v_ref:.3f} m/s. Kayit klasoru: {a.klasor}. Ilk deneme no: {durum['deneme'] + 1}."
          + (f" {a.deneme} deneme sonra biter." if a.deneme else " Bitirmek icin Ctrl+C."))
    try:
        if a.dosya:
            veri = open(a.dosya, "rb").read()
            for i in range(0, len(veri), 64):
                for y in cer.besle(veri[i:i + 64]):
                    isle(y, i / 1e5)
                if bitti():
                    break
        else:
            import serial
            with serial.Serial(a.port, 115200, timeout=0.2) as s:
                son = time.time()
                while not bitti():
                    for y in cer.besle(s.read(4096)):
                        isle(y, time.time())
                    isle(b"", time.time())
                    if time.time() - son > 5:
                        son = time.time()
                        print(f"  [baglanti] DURUM paketi: {durum['dstr']}, CRC hatasi: {cer.crc_hatasi}")
    except KeyboardInterrupt:
        pass
    if not bitti():                       # Ctrl+C: yarım kalan olayları da yaz
        for no in sorted(acik):
            yaz(no, acik.pop(no))
    print(f"Bitti: bu oturumda {durum['yeni']} deneme kaydedildi, eksik olay: {durum['eksik']}, "
          f"DURUM: {durum['dstr']}, CRC hatasi: {cer.crc_hatasi}")


if __name__ == "__main__":
    main()
