#include "Arduino.h"
#include <cstdarg>
static uint64_t sim_us=0; unsigned long micros(){ return (uint32_t)(sim_us+=1); } unsigned long millis(){ return (uint32_t)(sim_us/1000); }
void delay(unsigned long ms){ sim_us+=ms*1000ULL; } void delayMicroseconds(unsigned u){ sim_us+=u; } void pinMode(int,int){} void digitalWrite(int,int){} uint32_t analogReadMilliVolts(int){return 0;}
HWSerial Serial; static FILE *cikis; void HWSerial::begin(long){}
int HWSerial::printf(const char*f,...){ va_list a; va_start(a,f); int r=vfprintf(stderr,f,a); va_end(a); return r; }
size_t HWSerial::println(const char*s){ return fprintf(stderr,"%s\n",s); }
size_t HWSerial::write(const uint8_t*d,size_t n){ return fwrite(d,1,n,cikis); }
#include "WiFi.h"
WiFiC WiFi; void WiFiC::mode(int){} void WiFiC::setTxPower(int){} String WiFiC::macAddress(){ return String{"SIM"}; }
#include "esp_now.h"
static esp_now_recv_cb_t rcb; esp_err_t esp_now_init(){return 0;} esp_err_t esp_now_register_send_cb(esp_now_send_cb_t){return 0;}
esp_err_t esp_now_register_recv_cb(esp_now_recv_cb_t c){rcb=c;return 0;} esp_err_t esp_now_add_peer(const esp_now_peer_info_t*){return 0;}
esp_err_t esp_now_send(const uint8_t*, const uint8_t*, size_t){return 0;}
#include "../10_cerceveli_alici/10_cerceveli_alici.ino"
int main(){ cikis=fopen("usb_akisi.bin","wb"); setup(); FILE*f=fopen("havadaki_paketler.bin","rb"); uint8_t L, b[256]; int n=0;
  esp_now_recv_info_t ri{}; while(fread(&L,1,1,f)==1){ fread(b,1,L,f); rcb(&ri,b,L); n++; if(n%5==0) loop(); } loop(); loop();
  fclose(cikis); fprintf(stderr,"alinan %d, iletilen %lu, tekrar_atlanan %lu\n",n,(unsigned long)iletilen,(unsigned long)tekrarAtlanan); }
