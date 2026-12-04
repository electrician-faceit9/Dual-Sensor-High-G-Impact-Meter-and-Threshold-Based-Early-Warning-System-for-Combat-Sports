// Vericiyi bilgisayarda koşturur: ADXL375 FIFO'su, MPU6050 ve ESP-NOW taklit edilir.
#include "Arduino.h"
#include <random>
#include <vector>
#include <cstdarg>
#include <algorithm>
static uint64_t sim_us = 0;
unsigned long micros(){ sim_us += 1; return (uint32_t)sim_us; }
unsigned long millis(){ return (uint32_t)(sim_us/1000); }
void delay(unsigned long ms){ sim_us += ms*1000ULL; }
void delayMicroseconds(unsigned u){ sim_us += u; }
void pinMode(int,int){} 
uint32_t analogReadMilliVolts(int){ return 0; }
HWSerial Serial; void HWSerial::begin(long){}
int HWSerial::printf(const char*f,...){ va_list a; va_start(a,f); int r=vfprintf(stderr,f,a); va_end(a); return r; }
size_t HWSerial::println(const char*s){ return fprintf(stderr,"%s\n",s); }
size_t HWSerial::write(const uint8_t*,size_t n){ return n; }
#include "WiFi.h"
WiFiC WiFi; void WiFiC::mode(int){} void WiFiC::setTxPower(int){} String WiFiC::macAddress(){ return String{"SIM"}; }
// ---- ADXL375 taklidi ----
#include "SPI.h"
SPIC SPI; static bool cs=false; static int spiByte=0; static uint8_t spiAdr=0; static int veriIdx=0;
struct S { int16_t x,y,z; }; static std::vector<S> fifo; static bool tasma=false; static uint64_t sonUretim=0; static uint64_t uretilen=0;
static std::mt19937 rng(5); static std::normal_distribution<double> gur(0, 15.0);   // ~15 LSB std (Hafta 5)
static double darbe(double t){ // birkaç yarım sinüs darbe (g), Z yönünde + X
  double a=0; struct D{double t0,dur,g;} ds[]={{2.0,0.005,60},{2.05,0.004,25},{3.0,0.006,120},{3.15,0.005,40},{4.5,0.008,30}};
  for(auto&d:ds) if(t>=d.t0&&t<d.t0+d.dur) a+=d.g*sin(M_PI*(t-d.t0)/d.dur); return a; }
static void fifoGuncelle(){ const double T=1e6/3190.0; while((double)(uretilen+1)*T <= (double)sim_us){ uretilen++; double t=uretilen*T*1e-6; double g=darbe(t);
  S s{(int16_t)lrint(7+gur(rng)+g*0.6*20.5),(int16_t)lrint(9+gur(rng)),(int16_t)lrint(13+20.5+gur(rng)+g*0.8*20.5)};
  if(fifo.size()>=33){ tasma=true; fifo.erase(fifo.begin()); } fifo.push_back(s);} }
static S cur;
void digitalWrite(int pin,int v){ if(pin==7){ cs=(v==0); spiByte=0; } }
void SPIC::begin(int,int,int,int){} void SPIC::beginTransaction(SPISettings){} void SPIC::endTransaction(){}
uint8_t SPIC::transfer(uint8_t b){ sim_us+=4; fifoGuncelle(); uint8_t r=0;
  if(spiByte==0){ spiAdr=b&0x3F; veriIdx=0; if((b&0x80)&&spiAdr==0x32){ if(!fifo.empty()){cur=fifo.front(); fifo.erase(fifo.begin());} } }
  else if(b==0 || true){ if(spiAdr==0x00) r=0xE5; else if(spiAdr==0x39) r=(uint8_t)std::min<size_t>(fifo.size(),32);
    else if(spiAdr==0x30){ r=tasma?0x01:0; tasma=false; }
    else if(spiAdr==0x32){ int16_t v[3]={cur.x,cur.y,cur.z}; r = (veriIdx%2==0)? (v[veriIdx/2]&0xFF) : ((v[veriIdx/2]>>8)&0xFF); veriIdx++; } }
  spiByte++; return r; }
// ---- MPU6050 taklidi ----
#include "Wire.h"
TwoWire Wire; static uint8_t wReg=0; static int wRead=0; static uint64_t sonMpu=0;
void TwoWire::begin(int,int,uint32_t){} void TwoWire::beginTransmission(uint8_t){ } size_t TwoWire::write(uint8_t b){ wReg=b; return 1; }
uint8_t TwoWire::endTransmission(bool){ sim_us+=30; return 0; } uint8_t TwoWire::requestFrom(uint8_t,uint8_t n){ sim_us+=25*n; wRead=0; return n; }
int TwoWire::available(){ return 1; }
int TwoWire::read(){ int r=0; if(wReg==0x75) r=0x68; else if(wReg==0x3A){ r = (sim_us-sonMpu>=1000)?1:0; if(r) sonMpu=sim_us; }
  else if(wReg==0x3B){ double g=darbe(sim_us*1e-6); auto k=[](double x){ return (int16_t)std::max(-32768.0,std::min(32767.0,x)); };
    int16_t v[7]={k(g*0.6*2048),k(0),k((1+g*0.8)*2048),0,100,-50,k(g*50)}; r = (wRead%2==0)? (v[wRead/2]>>8)&0xFF : v[wRead/2]&0xFF; wRead++; } return r; }
// ---- ESP-NOW taklidi ----
#include "esp_now.h"
static esp_now_send_cb_t gcb=nullptr; static std::bernoulli_distribution kayip(0.15), ackKayip(0.3);
static FILE *paketDosya; static int gonderim=0, ulasan=0;
esp_err_t esp_now_init(){return 0;} esp_err_t esp_now_register_send_cb(esp_now_send_cb_t c){gcb=c;return 0;}
esp_err_t esp_now_register_recv_cb(esp_now_recv_cb_t){return 0;} esp_err_t esp_now_add_peer(const esp_now_peer_info_t*){return 0;}
esp_err_t esp_now_send(const uint8_t*, const uint8_t*d, size_t n){ sim_us+=800; gonderim++;
  bool ulasti=!kayip(rng); bool ack = ulasti && !ackKayip(rng);
  if(ulasti){ ulasan++; uint8_t L=(uint8_t)n; fwrite(&L,1,1,paketDosya); fwrite(d,1,n,paketDosya); }
  wifi_tx_info_t i{}; gcb(&i, ack?ESP_NOW_SEND_SUCCESS:ESP_NOW_SEND_FAIL); return 0; }
#include "../09_darbe_verici/09_darbe_verici.ino"
int main(){ paketDosya=fopen("havadaki_paketler.bin","wb"); setup(); while(sim_us < 8000000ULL) loop();
  fclose(paketDosya); fprintf(stderr,"SIM: esp_now_send %d, ulasan %d\n",gonderim,ulasan); }
