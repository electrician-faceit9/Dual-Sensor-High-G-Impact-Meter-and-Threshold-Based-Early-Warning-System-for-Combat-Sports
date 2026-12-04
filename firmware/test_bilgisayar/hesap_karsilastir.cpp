#include <cstdio>
#include <cstring>
#include <chrono>
#include "../09_darbe_verici/hesap.h"
static HamOrnek o[TOPLAM_ORNEK];
static OlayHesap h;
// kaba kuvvet HIC (budamasız), budamanın sonucu değiştirmediğini görmek için
double kaba_hic() {
  const double dt = 1.0/ORNEKLEME_HZ; double a[480][3], b[480], C[480];
  for (int i=0;i<480;i++){ int16_t r[3]={o[i].ax,o[i].ay,o[i].az}; const double of[3]={7,9,13};
    for(int k=0;k<3;k++) a[i][k]=(r[k]-of[k])/20.5; b[i]=sqrt(a[i][0]*a[i][0]+a[i][1]*a[i][1]+a[i][2]*a[i][2]); }
  C[0]=0; for(int k=1;k<480;k++) C[k]=C[k-1]+b[k-1]*dt;
  double best=0; for(int i=0;i<479;i++) for(int j=i+1;j<=std::min(479,i+48);j++){ double d=(j-i)*dt, ort=(C[j]-C[i])/d; if(ort>0){double v=d*pow(ort,2.5); if(v>best)best=v;}}
  return best;
}
int main(){
  HesapAyar ay = {{7,9,13},{20.5,20.5,20.5},1/16.4,10.0,2.0,4000,66,106};
  FILE *f=fopen("olaylar.txt","r"); int olay=0, hata=0, hicFark=0; long adimToplam=0; double kabaFarkMaks=0;
  const char *ad[8]={"tepe","x","y","z","w","sure","dv","hic"};
  while(true){
    int v[2880]; bool ok=true;
    for(int i=0;i<2880;i++) if(fscanf(f,"%d",&v[i])!=1){ok=false;break;}
    if(!ok) break;
    long bek[8]; char sekil[32]; for(int i=0;i<8;i++) fscanf(f,"%ld",&bek[i]); fscanf(f,"%31s",sekil);
    for(int i=0;i<480;i++){o[i].ax=v[i*6];o[i].ay=v[i*6+1];o[i].az=v[i*6+2];o[i].gx=v[i*6+3];o[i].gy=v[i*6+4];o[i].gz=v[i*6+5];}
    h.baslat(o, ay); int adim=0; while(!h.adim()) adim++; adimToplam+=h.taranan;
    const HesapSonuc &s=h.sonuc();
    long biz[8]={s.tepe_cg,s.x_cg,s.y_cg,s.z_cg,s.w_ddps,s.sure_us,s.dv_mms,s.hic_x10};
    for(int i=0;i<8;i++) if(biz[i]!=bek[i]){ hata++; if(hata<15) printf("olay %d (%s) %s: C %ld, Python %ld\n",olay,sekil,ad[i],biz[i],bek[i]); }
    double kh=kaba_hic(); double fr=fabs(kh-s.hic)/(kh>0?kh:1); if(fr>kabaFarkMaks) kabaFarkMaks=fr;
    olay++;
  }
  printf("%d olay, alan uyusmazligi: %d, budamali/kaba HIC en buyuk bagil fark: %.2e, ortalama taranan i: %.1f / 479\n",olay,hata,kabaFarkMaks,(double)adimToplam/olay);
  // CRC kontrolü
  printf("CRC(123456789) = 0x%04X\n", crc16_ekle(0xFFFF,(const uint8_t*)"123456789",9));
}
