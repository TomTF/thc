// Minimaler Arduino/ESP32-Ersatz für den PC-Test (test_host). Nicht für das Gerät!
#pragma once
#include <cstdint>
#include <cmath>
#include <cstdio>
#include <cstdarg>
#include <cstring>

#define HIGH 1
#define LOW 0
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define IRAM_ATTR
#define F(x) (x)
#define constrain(v, lo, hi) ((v) < (lo) ? (lo) : ((v) > (hi) ? (hi) : (v)))

// ---- von der Simulation bereitgestellt (test_main.cpp)
uint32_t millis();
uint32_t micros();
void delayMicroseconds(uint32_t us);
void pinMode(int pin, int mode);
void digitalWrite(int pin, int val);
int digitalRead(int pin);
void sim_gpio_set(uint32_t mask);
void sim_gpio_clr(uint32_t mask);

struct SerialMock {
  bool quiet = true;
  int printf(const char* fmt, ...) {
    if (quiet) return 0;
    va_list a; va_start(a, fmt); int r = vprintf(fmt, a); va_end(a); return r;
  }
  void println(const char* s) { if (!quiet) puts(s); }
  void print(const char* s) { if (!quiet) fputs(s, stdout); }
  void begin(int) {}
};
extern SerialMock Serial;

// ---- FreeRTOS-Spinlocks (Single-Thread-Simulation: keine Wirkung)
struct portMUX_TYPE { int dummy; };
#define portMUX_INITIALIZER_UNLOCKED {0}
#define portENTER_CRITICAL(m) ((void)(m))
#define portEXIT_CRITICAL(m) ((void)(m))
#define portENTER_CRITICAL_ISR(m) ((void)(m))
#define portEXIT_CRITICAL_ISR(m) ((void)(m))

// ---- Hardware-Timer
struct hw_timer_t { void (*fn)(); };
hw_timer_t* timerBegin(int num, int div, bool up);
void timerAttachInterrupt(hw_timer_t* t, void (*fn)(), bool edge);
void timerAlarmWrite(hw_timer_t* t, uint64_t v, bool reload);
void timerAlarmEnable(hw_timer_t* t);

// ---- GPIO-Register (out_w1ts / out_w1tc)
struct GpioSetReg { GpioSetReg& operator=(unsigned long v) { sim_gpio_set((uint32_t)v); return *this; } };
struct GpioClrReg { GpioClrReg& operator=(unsigned long v) { sim_gpio_clr((uint32_t)v); return *this; } };
struct GpioDev { GpioSetReg out_w1ts; GpioClrReg out_w1tc; };
extern GpioDev GPIO;
