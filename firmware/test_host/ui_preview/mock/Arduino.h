// Minimaler Arduino-Ersatz, nur damit Adafruit_GFX am PC kompiliert (UI-Vorschau).
#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include "Print.h"
#define PROGMEM
typedef bool boolean;
// Zeiger aus "PROGMEM" lesen: am PC 64 Bit breit (Original nimmt unsigned long = 32 Bit unter Windows)
#define pgm_read_dword(addr) (*(const uintptr_t *)(addr))
#define radians(deg) ((deg) * 0.017453292519943295)
