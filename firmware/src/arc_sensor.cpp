// ============================================================
// arc_sensor.cpp
// The ADS1115 measures the prescaled output of the Hypertherm voltage
// divider differentially (AIN0-AIN1). Continuous mode, 860 SPS,
// FSR ±4.096 V. Filtering: median-of-3 against outliers + EMA.
//
// Separate I2C bus (Wire1, GPIO18/19) — apart from the OLED. Every read
// is checked; after 3 errors in a row the sensor counts as faulty
// (controller goes to HOLD), and the bus is re-initialized periodically.
// ============================================================
#include "arc_sensor.h"
#include "thc_config.h"
#include "thc_settings.h"
#include <Wire.h>
#include <Adafruit_ADS1X15.h>

namespace ArcSensor {

static constexpr uint8_t ADS_ADDR = 0x48;
static constexpr float   LSB_V    = 4.096f / 32768.0f;  // GAIN_ONE

static TwoWire& sBus = Wire1;
static Adafruit_ADS1115 sAds;
static bool  sOk = false;
static uint16_t sErrRun = 0;
static float sRaw[3] = {0, 0, 0};
static int   sRawIdx = 0;
static float sEma = 0.0f;
static float sDvdt = 0.0f;
static float sPrevV = 0.0f;
static uint32_t sPrevUs = 0;

static bool initAds() {
  if (!sAds.begin(ADS_ADDR, &sBus)) return false;
  sAds.setGain(GAIN_ONE);                       // FSR ±4.096 V
  sAds.setDataRate(RATE_ADS1115_860SPS);
  sAds.startADCReading(ADS1X15_REG_CONFIG_MUX_DIFF_0_1, /*continuous=*/true);
  return true;
}

bool begin() {
  sBus.begin(PIN_ADC_SDA, PIN_ADC_SCL, 400000);
  sBus.setTimeOut(5);                           // ms — never block the control loop for long
  sOk = initAds();
  if (!sOk) sErrRun = 3;                        // not found: go straight to the restart attempts
  sPrevUs = micros();
  return sOk;
}

static bool readReg(uint8_t reg, uint16_t& val) {
  sBus.beginTransmission(ADS_ADDR);
  sBus.write(reg);
  if (sBus.endTransmission(false) != 0) return false;
  if (sBus.requestFrom((uint8_t)ADS_ADDR, (uint8_t)2) != 2) return false;
  uint8_t hi = sBus.read();
  uint8_t lo = sBus.read();
  val = (uint16_t)((hi << 8) | lo);
  return true;
}

// Expected configuration: MUX AIN0-AIN1, +-4.096 V, continuous mode, 860 SPS.
// After a voltage dip on the measurement side the ADS1115 starts in
// single-shot mode and then silently keeps returning the same value.
static constexpr uint16_t CFG_MASK     = 0x7FE0;   // MUX, PGA, MODE, DR
static constexpr uint16_t CFG_EXPECTED = 0x0000 | 0x0200 | 0x0000 | 0x00E0;
static uint16_t sPollCount = 0;
static uint16_t sBadHold = 0;      // after an ADS restart: report as faulty for 200 ms

static bool readConversion(int16_t& counts) {
  sBus.beginTransmission(ADS_ADDR);
  sBus.write((uint8_t)0x00);                    // conversion register
  if (sBus.endTransmission(false) != 0) return false;
  if (sBus.requestFrom((uint8_t)ADS_ADDR, (uint8_t)2) != 2) return false;
  uint8_t hi = sBus.read();
  uint8_t lo = sBus.read();
  counts = (int16_t)((hi << 8) | lo);
  return true;
}

static float median3(float a, float b, float c) {
  if (a > b) { float t = a; a = b; b = t; }
  if (b > c) { float t = b; b = c; c = t; }
  if (a > b) { float t = a; a = b; b = t; }
  return b;
}

void poll() {
  // Faulty (or not fitted): do not read in every cycle, only re-initialize
  // bus and ADS every ~250 ms (50 cycles). Otherwise every failed attempt
  // including its error output (~7 ms) blocks the 5 ms control loop, its core
  // never gets idle and the task watchdog restarts the ESP32.
  if (sErrRun >= 3) {
    if (++sErrRun >= 53) {                      // 3..52 = 50 cycles
      sErrRun = 3;
      sBus.end();
      sBus.begin(PIN_ADC_SDA, PIN_ADC_SCL, 400000);
      sBus.setTimeOut(5);
      if (initAds()) { sErrRun = 0; sBadHold = 40; }
    }
    return;
  }

  // Read back the configuration about once per second
  if (++sPollCount >= 200) {
    sPollCount = 0;
    uint16_t cfg = 0;
    if (readReg(0x01, cfg) && (cfg & CFG_MASK) != CFG_EXPECTED) {
      sOk = false;                                 // controller goes to HOLD
      sBadHold = 40;
      if (initAds()) sErrRun = 0;
      return;
    }
  }
  int16_t counts = 0;
  if (!readConversion(counts)) {
    sErrRun++;
    if (sErrRun >= 3) sOk = false;               // from now on only restart attempts (above)
    return;
  }
  sErrRun = 0;
  if (sBadHold) sBadHold--;
  sOk = (sBadHold == 0);

  float adcV = counts * LSB_V;
  float arcV = adcV * gSettings.voltScale + gSettings.voltOffset;
  if (arcV < 0) arcV = 0;

  sRaw[sRawIdx] = arcV;
  sRawIdx = (sRawIdx + 1) % 3;
  float med = median3(sRaw[0], sRaw[1], sRaw[2]);

  float a = gSettings.filterAlpha;
  sEma += a * (med - sEma);

  uint32_t now = micros();
  float dt = (now - sPrevUs) * 1e-6f;
  if (dt > 0.0005f) {
    float inst = (sEma - sPrevV) / dt;
    sDvdt += 0.2f * (inst - sDvdt);   // smooth dV/dt additionally
    sPrevV = sEma;
    sPrevUs = now;
  }
}

float volts()   { return sEma; }
float dvdt()    { return sDvdt; }
bool  healthy() { return sOk; }

}  // namespace ArcSensor
