#pragma once
#include "Arduino.h"
struct SPISettings { SPISettings(uint32_t,int,int){} };
struct SPIC { void begin(int,int,int,int); void beginTransaction(SPISettings); uint8_t transfer(uint8_t); void endTransaction(); };
extern SPIC SPI;
