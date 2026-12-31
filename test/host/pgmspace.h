#pragma once
#include <string.h>
#define PROGMEM
#define PGM_P const char*
#define PGM_VOID_P const void*
#define PSTR(s) (s)
#define FPSTR(p) (reinterpret_cast<const __FlashStringHelper*>(p))
#define F(s) (reinterpret_cast<const __FlashStringHelper*>(s))
#define pgm_read_byte(p) (*reinterpret_cast<const unsigned char*>(p))
#define strlen_P strlen
#define strcpy_P strcpy
#define memcpy_P memcpy
#define memccpy_P memccpy
