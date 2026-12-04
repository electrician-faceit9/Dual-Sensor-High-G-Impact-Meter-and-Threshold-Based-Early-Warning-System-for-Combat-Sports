import sys; import os; sys.path.insert(0, os.path.join(sys.argv[1], 'src'))
from darbe.protokol import CerceveAyristirici, OlayBirlestirici, Ozet, Durum
from darbe.simulator import _kart_hesabi
from darbe.hesap import Kalibrasyon
a=CerceveAyristirici(); veri=open('usb_akisi.bin','rb').read(); pk=[]
for i in range(0,len(veri),64): pk+=a.besle(veri[i:i+64])
b=OlayBirlestirici(); tam=[]
for p in pk: tam+=b.ekle(p,0.0)
tam+=b.zaman_asimi_kontrol(10.0)
print('cerceve:',a.sayac); print('birlestirici:',b.sayac)
print('DURUM sira:',[p.sira_no for p in pk if isinstance(p,Durum)], ' OZET sira:',[p.sira_no for p in pk if isinstance(p,Ozet)])
kal=Kalibrasyon(lsb_per_g=(20.5,)*3)
alan=['tepe_ivme_bilesik_cg','tepe_ivme_x_cg','tepe_ivme_y_cg','tepe_ivme_z_cg','tepe_acisal_hiz_ddps','darbe_suresi_us','delta_v_mm_s','hic15_x10']
for o in tam:
    eks=o.eksik_parcalar if o.parca_toplam else 'parca yok'
    if o.ozet is None or eks: print('olay',o.olay_no,'EKSIK: ozet' if o.ozet is None else '', eks); continue
    ham=o.ham_ornekler(); r=_kart_hesabi(ham,kal,3200,False,False)
    fark={k:(getattr(o.ozet,k),r[k]) for k in alan if getattr(o.ozet,k)!=r[k]}
    import math
    b160=math.sqrt(sum((ham[160][k]/20.5)**2 for k in range(3))); b159=math.sqrt(sum((ham[159][k]/20.5)**2 for k in range(3)))
    print(f'olay {o.olay_no}: 26/26 parca, kart vs Python fark: {fark or "yok"} | b[159]={b159:.2f} g, b[160]={b160:.2f} g, hic={o.ozet.hic15_x10/10}, seviye={o.ozet.seviye}')
