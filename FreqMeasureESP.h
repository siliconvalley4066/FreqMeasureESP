#ifndef FreqMeasureESP_h
#define FreqMeasureESP_h

#include <Arduino.h>
#include "driver/pcnt.h"
#include "driver/mcpwm_cap.h"
#include "soc/pcnt_struct.h"
#include "soc/mcpwm_struct.h"
// #include "soc/mcpwm_reg.h"
#include "driver/ledc.h"

#define FREQ_GPIO 4
#define PCNT_UNIT_USE PCNT_UNIT_0
#define PCNT_CHUNK 32767UL
#define TIMEOUT 2000  // millisecond
#define PWM_CHANNEL LEDC_CHANNEL_7
#define PWM_TIMER LEDC_TIMER_3
#define PWM_MODE LEDC_HIGH_SPEED_MODE

class FreqMeasureESPClass {
public:
  void begin(uint16_t msec, uint8_t fpin = FREQ_GPIO);
  uint8_t available(void);
  double read(void);
  void end(void);
  void pulse_test(uint8_t gpio_pin, uint32_t freq);
  uint32_t freqcount(uint32_t usec = 1000);
  void setTargetCycles(uint32_t roughFreq);
  void timeout(uint16_t msec);
  uint32_t measure_time(void);

private:
  static void IRAM_ATTR pcntISR(void *arg);
  static bool IRAM_ATTR captureISR(
    mcpwm_cap_channel_handle_t chan,
    const mcpwm_capture_event_data_t *edata, void *user);
  void setupPCNT(uint8_t fpin, uint16_t h_lim);
  void setupCapture(uint8_t fpin);
  void startMeasurement();
  double countToFrequency(uint32_t count);
  static uint16_t _gatetime;
  static uint32_t _timeout;
  static uint16_t prev_h_lim;
  static uint32_t limit_low;
  static uint32_t measure_period;
  // uint32_t capture_time;
  // bool adjusted;
  // bool underflow;
  // bool over_freq;
  static volatile uint32_t _measure_time;
  static volatile uint32_t accumulatedCycles;
  static volatile uint32_t targetCycles;
  static volatile uint32_t capPrev;
  static volatile uint32_t deltaTicks;
  static volatile bool firstCapture;
  static volatile bool firstMeasure;
  static volatile bool measurementDone;
  static volatile bool emergency;
  static volatile uint32_t last_ccount;
  static volatile uint32_t ovfCount;
  static mcpwm_cap_timer_handle_t cap_timer;
  static mcpwm_cap_channel_handle_t cap_channel;
  static pcnt_isr_handle_t pcnt_isr_handle;
};

extern FreqMeasureESPClass PeriodCount;

#endif
