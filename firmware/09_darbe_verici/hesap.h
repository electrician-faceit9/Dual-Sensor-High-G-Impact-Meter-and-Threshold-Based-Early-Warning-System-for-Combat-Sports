// hesap.h - Olay penceresinden (480 ham örnek) ÖZET alanlarını hesaplar.
//
// Tanımlar ortak README'deki "Hesap yöntemi" tablosundan; referans uygulama
// bitirme-sinyal-isleme/src/darbe/simulator.py -> _kart_hesabi (aynı döngüler, aynı sırada).
// Arduino'ya bağlı değil: aynı dosya bilgisayarda g++ ile derlenip Python'la karşılaştırılıyor
// (test/hesap_karsilastir.cpp).
//
//   bileşke      b = |(ham - ofset) / lsb_per_g|, g, yerçekimi çıkarılmaz
//   tepe         penceredeki en büyük b (eşitlikte ilk örnek) ve o andaki eksen değerleri
//   HIC15        C[k] = C[k-1] + b[k-1]*dt (dikdörtgen, kümülatif toplam);
//                tüm 0 <= i < j <= n-1, j - i <= 48 için (t2-t1) * ort^2,5'in en büyüğü
//   darbe süresi tetik örneğini (160) içeren, b >= tetik eşiği olan kesintisiz bölge
//   delta_v      a_ref = ilk 160 örneğin ortalama vektörü; f = a - a_ref; |f| > dv eşiği olan ve
//                160'ı içeren kesintisiz bölgede f'nin toplamı * dt, büyüklüğü * 9,80665
//                (160 eşik altındaysa 0; _kart_hesabi ile aynı)
//   açısal hız   örneklerdeki en büyük |gyro| (ham * jiro_dps_per_lsb, sıfır kayması çıkarılmaz)
//   seviye       tepe ivmeye göre: > kirmizi -> 2, >= sari -> 1, aksi 0; ADXL doyduysa en az 1
//
// Hesap double ile yapılır (Python ile aynı sonuç için). HIC en yavaş kısım; FIFO taşmasın diye
// adim() ile parça parça yürütülür. Sonuç değişmeden hızlandırmak için, her başlangıç
// örneği i için üst sınır (48*dt) * max(b[i..i+47])^2,5 hesaplanır; i'ler bu sınıra göre
// büyükten küçüğe taranır ve sınır bulunan en büyük HIC'in altına inince tarama biter.

#pragma once
#include <math.h>
#include <stdint.h>
#include <algorithm>
#include "protokol.h"

struct HesapAyar {
  double ofsetLsb[3];       // eksen başına ofset (LSB)
  double lsbPerG[3];        // eksen başına duyarlılık (LSB/g)
  double jiroDpsPerLsb;     // MPU6050 ±2000 °/s: 1/16,4
  double tetikEsikG;        // darbe süresi bölgesi için (tetik eşiğiyle aynı)
  double dvEsikG;           // delta_v bölgesi için
  int16_t adxlTavanLsb;     // |ham| >= bu ise ADXL doydu
  double sariG, kirmiziG;   // seviye sınırları (tepe ivme, g)
};

struct HesapSonuc {
  uint16_t tepe_cg; int16_t x_cg, y_cg, z_cg;
  uint16_t w_ddps, sure_us, dv_mms, hic_x10;
  uint8_t seviye, bayrak;   // bayrak: yalnız ADXL/MPU doyma bitleri
  double hic, tepe_g, dv_m_s;
  uint16_t tepe_idx;        // tepe örneğinin pencere içindeki sırası
};

static inline uint16_t hs_u16(double x) {
  double r = rint(x);                       // en yakına, eşitlikte çifte (Python round ile aynı)
  return r < 0 ? 0 : r > 65535 ? 65535 : (uint16_t)r;
}
static inline int16_t hs_i16(double x) {
  double r = rint(x);
  return r < -32768 ? -32768 : r > 32767 ? 32767 : (int16_t)r;
}

class OlayHesap {
 public:
  static const int N = TOPLAM_ORNEK;
  static const int KMAX = (int)(0.015 * ORNEKLEME_HZ + 1e-9);   // 48

  // Hesabı başlatır; sonra adim() true dönene kadar çağrılır. Her adım kısa sürer (kartta
  // ADXL FIFO'su 32 örnek = 10 ms'de dolduğu için hesap arada FIFO okumasına izin vermeli).
  // pencere, hesap bitene kadar değişmemeli.
  void baslat(const HamOrnek *pencere, const HesapAyar &ayar) {
    o = pencere; ay = ayar; asama = 0; i0 = 0;
    s = HesapSonuc(); doyA = doyM = false; it = 0; wmax = 0;
  }

  bool adim() {
    const double dt = 1.0 / ORNEKLEME_HZ;
    switch (asama) {
      case 0: {                                   // 40'ar örnek: kalibrasyon, bileşke, jiro
        int son = std::min(N, i0 + 40);
        for (int i = i0; i < son; i++) {
          const int16_t ham[3] = {o[i].ax, o[i].ay, o[i].az};
          const int16_t g[3] = {o[i].gx, o[i].gy, o[i].gz};
          double w = 0;
          for (int k = 0; k < 3; k++) {
            a[i][k] = (ham[k] - ay.ofsetLsb[k]) / ay.lsbPerG[k];
            if (ham[k] >= ay.adxlTavanLsb || ham[k] <= -ay.adxlTavanLsb) doyA = true;
            if (g[k] >= 32767 || g[k] <= -32768) doyM = true;
            double v = g[k] * ay.jiroDpsPerLsb; w += v * v;
          }
          b[i] = sqrt(a[i][0] * a[i][0] + a[i][1] * a[i][1] + a[i][2] * a[i][2]);
          if (b[i] > b[it]) it = i;
          w = sqrt(w);
          if (w > wmax) wmax = w;
        }
        i0 = son;
        if (i0 >= N) asama = 1;
        return false;
      }
      case 1: {                                   // HIC hazırlığı: kümülatif toplam, pencere tepeleri
        C[0] = 0.0;
        for (int k = 1; k < N; k++) C[k] = C[k - 1] + b[k - 1] * dt;
        // M[i] = max b[i .. min(N-2, i+KMAX-1)]  (ort, b[i..j-1] kullanır). Kayan pencere
        // en büyüğü, azalan sıralı kuyrukla O(N): FIFO beklemesin diye kaba tarama yapılmıyor.
        {
          int bas = 0, son = 0;                   // kuyruk: q[bas..son-1], b değerleri azalan
          for (int i = N - 2; i >= 0; i--) {
            while (son > bas && b[q[son - 1]] <= b[i]) son--;
            q[son++] = (int16_t)i;
            while (q[bas] > i + KMAX - 1) bas++;
            M[i] = b[q[bas]];
            sira[i] = (int16_t)i;
          }
        }
        asama = 2;
        return false;
      }
      case 2: {                                   // i'leri üst sınıra göre büyükten küçüğe diz
        std::sort(sira, sira + (N - 1), [this](int16_t p, int16_t q) { return M[p] > M[q]; });
        hicSira = 0; hicDeger = 0.0;
        asama = 3;
        return false;
      }
      case 3: {                                   // darbe süresi ve delta_v
        double sure = 0;
        if (b[ON_TETIK_ORNEK] >= ay.tetikEsikG) {
          int i = ON_TETIK_ORNEK, j = ON_TETIK_ORNEK;
          while (i > 0 && b[i - 1] >= ay.tetikEsikG) i--;
          while (j < N - 1 && b[j + 1] >= ay.tetikEsikG) j++;
          sure = (j - i + 1) * dt * 1e6;
        }
        double ref[3];
        for (int k = 0; k < 3; k++) {
          double t = 0;
          for (int i = 0; i < ON_TETIK_ORNEK; i++) t += a[i][k];
          ref[k] = t / ON_TETIK_ORNEK;
        }
        auto fb = [&](int i) {
          double x = a[i][0] - ref[0], y = a[i][1] - ref[1], z = a[i][2] - ref[2];
          return sqrt(x * x + y * y + z * z);
        };
        double dv = 0;
        if (fb(ON_TETIK_ORNEK) > ay.dvEsikG) {
          int i = ON_TETIK_ORNEK, j = ON_TETIK_ORNEK;
          while (i > 0 && fb(i - 1) > ay.dvEsikG) i--;
          while (j < N - 1 && fb(j + 1) > ay.dvEsikG) j++;
          double t[3];
          for (int k = 0; k < 3; k++) {
            double top = 0;
            for (int q = i; q <= j; q++) top += a[q][k] - ref[k];
            t[k] = top * dt;
          }
          dv = sqrt(t[0] * t[0] + t[1] * t[1] + t[2] * t[2]) * 9.80665;
        }
        s.tepe_g = b[it];
        s.tepe_idx = (uint16_t)it;
        s.tepe_cg = hs_u16(b[it] * 100);
        s.x_cg = hs_i16(a[it][0] * 100); s.y_cg = hs_i16(a[it][1] * 100); s.z_cg = hs_i16(a[it][2] * 100);
        s.w_ddps = hs_u16(wmax * 10);
        s.sure_us = hs_u16(sure);
        s.dv_m_s = dv;
        s.dv_mms = hs_u16(dv * 1000);
        int sev = b[it] > ay.kirmiziG ? 2 : b[it] >= ay.sariG ? 1 : 0;
        if (doyA && sev < 1) sev = 1;
        s.seviye = (uint8_t)sev;
        s.bayrak = (doyA ? BAYRAK_ADXL_DOYDU : 0) | (doyM ? BAYRAK_MPU_DOYDU : 0);
        asama = 4;
        return false;
      }
      case 4: {                                   // HIC15: her adımda en çok 4 başlangıç örneği
        for (int sayac = 0; sayac < 4; sayac++) {
          bool bitti = hicSira >= N - 1;
          if (!bitti) {
            int i = sira[hicSira];
            double m = M[i];
            double sinir = (KMAX * dt) * m * m * sqrt(m);   // bu i için ulaşılabilecek en büyük değer
            if (sinir * (1.0 + 1e-12) <= hicDeger) bitti = true;   // kalan i'lerin sınırı daha küçük
          }
          if (bitti) {
            s.hic = hicDeger; s.hic_x10 = hs_u16(hicDeger * 10);
            taranan = hicSira;
            asama = 5;
            return true;
          }
          int i = sira[hicSira++];
          int jmax = std::min(N - 1, i + KMAX);
          for (int j = i + 1; j <= jmax; j++) {
            double d = (j - i) * dt;
            double ort = (C[j] - C[i]) / d;
            if (ort > 0) {
              double h = d * ort * ort * sqrt(ort);
              if (h > hicDeger) hicDeger = h;
            }
          }
        }
        return false;
      }
      default:
        return true;
    }
  }

  const HesapSonuc &sonuc() const { return s; }
  int taranan = 0;                                // HIC'te taranan başlangıç örneği (bilgi için)

 private:
  const HamOrnek *o = nullptr;
  HesapAyar ay;
  int asama = 5, i0 = 0, it = 0, hicSira = 0;
  bool doyA = false, doyM = false;
  double wmax = 0, hicDeger = 0;
  double a[N][3], b[N], C[N], M[N];
  int16_t sira[N], q[N];
  HesapSonuc s;
};

static inline void ozetDoldur(OzetPaket &p, uint8_t cihaz_id, uint16_t sira_no, uint32_t tetik_us,
                              const HesapSonuc &s, uint8_t ekBayrak, uint16_t pil_mv) {
  p.protokol_surumu = PROTOKOL_SURUMU;
  p.paket_tipi = TIP_OZET;
  p.cihaz_id = cihaz_id;
  p.sira_no = sira_no;
  p.zaman_damgasi_us = tetik_us;
  p.tepe_ivme_bilesik = s.tepe_cg;
  p.tepe_ivme_x = s.x_cg; p.tepe_ivme_y = s.y_cg; p.tepe_ivme_z = s.z_cg;
  p.tepe_acisal_hiz = s.w_ddps;
  p.darbe_suresi_us = s.sure_us;
  p.delta_v = s.dv_mms;
  p.hic15 = s.hic_x10;
  p.seviye = s.seviye;
  p.bayraklar = s.bayrak | ekBayrak;
  p.pil_mv = pil_mv;
  p.adxl_tepe_ornek = s.tepe_idx;
  p.mpu_tepe_ivme = 0; p.mpu_tepe_dt_us = 0; p.mpu_bayrak = MPU_ORNEK_YOK;   // kart ayrıca doldurur
}
