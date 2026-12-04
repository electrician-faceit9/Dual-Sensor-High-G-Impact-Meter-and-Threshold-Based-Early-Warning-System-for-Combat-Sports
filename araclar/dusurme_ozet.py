"""
Düşürme denemelerini yükseklik başına özetler (Hafta 6).

Kullanım:  python araclar\\dusurme_ozet.py                       (data\\hafta6_dusurme\\tum_denemeler.csv)
           python araclar\\dusurme_ozet.py baska\\tum_denemeler.csv

Basar (README'ye yapıştırılabilir markdown):
  1. Deneme listesi: yükseklik, deneme, ADXL375 ve MPU6050 tepe g (danışmanın 2. mesajına yapıştırılacak)
  2. Yükseklik başına tablo: ADXL375 ortalama, standart sapma, değişkenlik katsayısı (std/ortalama);
     MPU6050 aynı istatistikler (yalnız doymayan denemeler); doymayan denemelerde ADXL − MPU farkı
  3. Kontrol: ortalama tepe yükseklikle artıyor mu
"ek" olaylar ve ADXL'in doyduğu / FIFO'nun taştığı / HAM'i eksik denemeler istatistiğe katılmaz
(listede işaretli görünür). Standart sapma örneklem standart sapmasıdır (n − 1).
"""
import csv
import math
import os
import sys
from collections import defaultdict


def ist(v):
    n = len(v)
    if n == 0:
        return None
    m = sum(v) / n
    s = math.sqrt(sum((x - m) ** 2 for x in v) / (n - 1)) if n > 1 else float("nan")
    return n, m, s


def yaz_ist(r, ondalik=2):
    if r is None:
        return "—", "—", "—", "0"
    n, m, s = r
    dk = f"%{100 * s / m:.1f}" if n > 1 and m else "—"
    sd = f"{s:.{ondalik}f}" if n > 1 else "—"
    return f"{m:.{ondalik}f}", sd, dk, str(n)


def main():
    yol = sys.argv[1] if len(sys.argv) > 1 else os.path.join("data", "hafta6_dusurme", "tum_denemeler.csv")
    with open(yol, encoding="utf-8") as f:
        satirlar = list(csv.DictReader(f))

    print("### Deneme listesi\n")
    print("| Yükseklik (cm) | Deneme | ADXL375 tepe (g) | MPU6050 tepe (g) | MPU6050 doydu | Not |")
    print("|---|---|---|---|---|---|")
    gruplar = defaultdict(list)
    for r in satirlar:
        notlar = []
        if r["ek"] == "1": notlar.append("ek olay")
        if r["adxl_doydu"] == "1": notlar.append("ADXL doydu")
        if r["fifo_tasti"] == "1": notlar.append("FIFO taştı")
        if r["ham_parca"] != "26": notlar.append(f"HAM {r['ham_parca']}/26")
        print(f"| {float(r['yukseklik_cm']):g} | {r['deneme_no']} | {r['adxl_tepe_g']} | {r['mpu_tepe_g'] or '—'} | "
              f"{'evet' if r['mpu_doydu'] == '1' else 'hayır' if r['mpu_doydu'] == '0' else '—'} | "
              f"{', '.join(notlar) or ''} |")
        if not notlar:
            gruplar[float(r["yukseklik_cm"])].append(r)

    print("\n### Yükseklik başına\n")
    print("| Yükseklik (cm) | n | ADXL375 ort (g) | ADXL375 std (g) | ADXL375 değişkenlik katsayısı | "
          "MPU6050 doymayan n | MPU6050 ort (g) | MPU6050 std (g) | MPU6050 değişkenlik katsayısı | "
          "ADXL − MPU fark ort ± std (g, doymayan) |")
    print("|---|---|---|---|---|---|---|---|---|---|")
    ortalar = []
    for h in sorted(gruplar):
        rs = gruplar[h]
        adxl = ist([float(r["adxl_tepe_g"]) for r in rs])
        temiz_mpu = [r for r in rs if r["mpu_doydu"] == "0" and r["mpu_tepe_g"]]
        mpu = ist([float(r["mpu_tepe_g"]) for r in temiz_mpu])
        fark = ist([float(r["adxl_tepe_g"]) - float(r["mpu_tepe_g"]) for r in temiz_mpu])
        a_m, a_s, a_dk, a_n = yaz_ist(adxl)
        m_m, m_s, m_dk, m_n = yaz_ist(mpu)
        f_txt = "—" if fark is None else (f"{fark[1]:.2f} ± {fark[2]:.2f}" if fark[0] > 1 else f"{fark[1]:.2f}")
        print(f"| {h:g} | {a_n} | {a_m} | {a_s} | {a_dk} | {m_n} | {m_m} | {m_s} | {m_dk} | {f_txt} |")
        ortalar.append((h, adxl[1]))

    if len(ortalar) > 1:
        artiyor = all(ortalar[i + 1][1] > ortalar[i][1] for i in range(len(ortalar) - 1))
        print(f"\nOrtalama ADXL375 tepesi yükseklikle {'her adımda artıyor' if artiyor else 'her adımda ARTMIYOR'}: "
              + " → ".join(f"{h:g} cm {m:.2f} g" for h, m in ortalar))
    print("\nİstatistiğe katılmayanlar: ek olay, ADXL doydu, FIFO taştı, eksik HAM. "
          "MPU6050 sütunları yalnız MPU'nun doymadığı denemelerden.")


if __name__ == "__main__":
    main()
