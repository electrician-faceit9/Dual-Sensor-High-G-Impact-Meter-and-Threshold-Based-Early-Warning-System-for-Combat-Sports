#pragma once
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <string>
unsigned long micros(); unsigned long millis(); void delay(unsigned long); void delayMicroseconds(unsigned);
void pinMode(int,int); void digitalWrite(int,int); uint32_t analogReadMilliVolts(int);
#define OUTPUT 1
#define LOW 0
#define HIGH 1
#define MSBFIRST 1
#define SPI_MODE3 3
struct String { std::string s; const char* c_str() const { return s.c_str(); } };
struct HWSerial { void begin(long); int printf(const char*, ...) __attribute__((format(printf,2,3))); size_t println(const char*); size_t write(const uint8_t*, size_t); };
extern HWSerial Serial;
