#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cstdio>
class __FlashStringHelper;
class String {
 public:
  String(const char* s = "") : s_(s) {}
  unsigned int length() const { return (unsigned)strlen(s_); }
  const char* c_str() const { return s_; }
 private:
  const char* s_;
};
class Print {
 public:
  virtual ~Print() {}
  virtual size_t write(uint8_t) = 0;
  virtual size_t write(const uint8_t* b, size_t n) { size_t r = 0; while (n--) r += write(*b++); return r; }
  size_t write(const char* s) { return write((const uint8_t*)s, strlen(s)); }
  size_t print(const char* s) { return write(s); }
  size_t print(char c) { return write((uint8_t)c); }
  size_t print(int v) { char b[16]; snprintf(b, sizeof b, "%d", v); return write(b); }
  size_t print(double v, int d = 2) { char b[32]; snprintf(b, sizeof b, "%.*f", d, v); return write(b); }
};
