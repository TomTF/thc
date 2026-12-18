// Minimal Arduino stand-in, only so that Adafruit_GFX compiles on the PC (UI preview).
#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include "Print.h"
#define PROGMEM
typedef bool boolean;
// Read pointers from "PROGMEM": 64 bits wide on the PC (the original uses unsigned long = 32 bits on Windows)
#define pgm_read_dword(addr) (*(const uintptr_t *)(addr))
#define radians(deg) ((deg) * 0.017453292519943295)
