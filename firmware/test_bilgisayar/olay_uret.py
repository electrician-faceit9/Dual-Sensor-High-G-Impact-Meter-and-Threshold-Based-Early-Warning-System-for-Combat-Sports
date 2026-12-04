"""Yazılım ekibinin simülatöründen olay üretir (hesap_karsilastir.cpp'nin girdisi).
Kullanım: python olay_uret.py <bitirme-sinyal-isleme klasörü> [gurultu_g]
Çıktı: olaylar.txt (her olay için 2 satır: 480x6 ham LSB, ardından _kart_hesabi sonucu)"""
import sys, os
sys.path.insert(0, os.path.join(sys.argv[1], 'src'))
from darbe.simulator import KartSimulatoru, _kart_hesabi
from darbe.hesap import Kalibrasyon
gurultu = float(sys.argv[2]) if len(sys.argv) > 2 else 0.2
kal = Kalibrasyon(ofset_lsb=(7.0, 9.0, 13.0), lsb_per_g=(20.5, 20.5, 20.5))
sim = KartSimulatoru(tohum=7, kal=kal, gurultu_g=gurultu)
alan = ['tepe_ivme_bilesik_cg', 'tepe_ivme_x_cg', 'tepe_ivme_y_cg', 'tepe_ivme_z_cg',
        'tepe_acisal_hiz_ddps', 'darbe_suresi_us', 'delta_v_mm_s', 'hic15_x10']
with open('olaylar.txt', 'w') as out:
    for _ in range(300):
        d = sim.rastgele_olay(0.3)
        ham, da, dw = sim.ham_uret(d)
        r = _kart_hesabi(ham.tolist(), kal, 3200, da, dw)
        out.write(' '.join(map(str, ham.flatten().tolist())) + '\n')
        out.write(' '.join(str(r[x]) for x in alan) + f' {d.sekil}\n')
print('300 olay -> olaylar.txt')
