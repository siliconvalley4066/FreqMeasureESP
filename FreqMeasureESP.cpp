/*
   ESP32 Reciprocal Frequency Counter Library Version 1.00
      GPIO4  counter input rising edge
   The practical max frequency is 32MHz at 80MHz APB clock.
   The upper limit is 40MHz (Nyquist frequency) at 80MHz APB clock.
   The resolution is 0.0125ppm with a measurement period of 1 second.
   Copyright (c) 2026, Siliconvalley4066
   Licenced under the GNU GPL Version 3.0
*/
#include "FreqMeasureESP.h"

// #define DEBUG

volatile uint32_t FreqMeasureESPClass::accumulatedCycles = 0;
volatile uint32_t FreqMeasureESPClass::targetCycles;
volatile uint32_t FreqMeasureESPClass::capPrev = 0;
volatile uint32_t FreqMeasureESPClass::deltaTicks = 0;
volatile bool FreqMeasureESPClass::firstCapture = true;
volatile bool FreqMeasureESPClass::firstMeasure = true;
volatile bool FreqMeasureESPClass::measurementDone = false;
volatile bool FreqMeasureESPClass::emergency = false;
volatile uint32_t FreqMeasureESPClass::_measure_time;
volatile uint32_t FreqMeasureESPClass::last_ccount;
mcpwm_cap_timer_handle_t FreqMeasureESPClass::cap_timer;
mcpwm_cap_channel_handle_t FreqMeasureESPClass::cap_channel;
uint32_t FreqMeasureESPClass::measure_period;
uint32_t FreqMeasureESPClass::_timeout = 3200;
pcnt_isr_handle_t FreqMeasureESPClass::pcnt_isr_handle = nullptr;
volatile uint32_t FreqMeasureESPClass::ovfCount;
uint16_t FreqMeasureESPClass::_gatetime;
uint16_t FreqMeasureESPClass::prev_h_lim = 0;
uint32_t FreqMeasureESPClass::limit_low = 40000000;

// Capture IRQ control
static inline void IRAM_ATTR capture_irq_enable() {
  MCPWM0.int_clr.cap0_int_clr = 1;
  MCPWM0.int_ena.cap0_int_ena = 1;
}

static inline void IRAM_ATTR capture_irq_disable() {
  MCPWM0.int_ena.cap0_int_ena = 0;
}

void FreqMeasureESPClass::begin(uint16_t msec, uint8_t fpin) {
  _gatetime = msec;
  setupPCNT(fpin, PCNT_CHUNK);
  pcnt_counter_resume(PCNT_UNIT_USE);
  uint32_t roughFreq = 1 * freqcount(1000000);
  roughFreq = constrain(roughFreq, 1, 40000000);
#ifdef DEBUG
  Serial.printf("roughFreq = %lu\n", roughFreq);
#endif
  setTargetCycles(roughFreq);
  setupCapture(fpin);
  startMeasurement();
}

void FreqMeasureESPClass::setTargetCycles(uint32_t roughFreq) {
  uint16_t h_lim;

  limit_low = (80000000ULL * _gatetime) / 2000;
  roughFreq = ((uint64_t)roughFreq * _gatetime) / 1000 + 1;
  roughFreq = max(roughFreq, 2lu);
  if (roughFreq <= PCNT_CHUNK) {  // measure period 1second
    h_lim = roughFreq;
    targetCycles = roughFreq;
  } else {  // measure period is from 1second upto 2seconds
    h_lim = PCNT_CHUNK;
    targetCycles = (roughFreq + PCNT_CHUNK - 1) / PCNT_CHUNK;
    targetCycles *= PCNT_CHUNK;
  }
  if (h_lim != prev_h_lim) {
    // set h_lim
    pcnt_counter_pause(PCNT_UNIT_USE);
    pcnt_set_event_value(PCNT_UNIT_USE, PCNT_EVT_H_LIM, h_lim);
    measurementDone = false;
    accumulatedCycles = 0;
    firstCapture = true;
    firstMeasure = true;
    prev_h_lim = h_lim;
    pcnt_counter_clear(PCNT_UNIT_USE);
    pcnt_counter_resume(PCNT_UNIT_USE);
    _measure_time = millis();
  }

#ifdef DEBUG
  Serial.printf("rough=%lu h_lim=%lu target=%lu\n", roughFreq, h_lim, targetCycles);
#endif
}

uint8_t FreqMeasureESPClass::available(void) {
  uint8_t count_ready;
  if (!measurementDone) {
    count_ready = 0;
  } else {
    // measurementDone = false;
    if (deltaTicks < limit_low) {
      count_ready = 4;  // high frequency
    } else {
      count_ready = 1;
    }
    firstMeasure = false;
    uint32_t now = millis();
    measure_period = now - _measure_time;
    _measure_time = now;
  }
  if (firstMeasure) {
    if ((millis() - _measure_time) > (_timeout + _timeout)) {
      count_ready = 2;
      _measure_time = millis();
#ifdef DEBUG
      Serial.printf("F targetCycles=%lu deltaTicks=%lu\n", targetCycles, deltaTicks);
#endif
    }
  } else {
    if ((millis() - _measure_time) > _timeout) {
      count_ready = 2;
      _measure_time = millis();
#ifdef DEBUG
      Serial.printf("targetCycles=%lu deltaTicks=%lu\n", targetCycles, deltaTicks);
#endif
    }
  }
  if (emergency) {
    count_ready = 3;  // capture period too short
    emergency = false;
  }
  return count_ready;
}

double FreqMeasureESPClass::read(void) {
  measurementDone = false;
  double freq = countToFrequency(deltaTicks);
  setTargetCycles((uint32_t)freq);
  return (freq);
}

void FreqMeasureESPClass::end() {
  capture_irq_disable();  // stop capture interrupt
  pcnt_intr_disable(PCNT_UNIT_USE);
  pcnt_counter_pause(PCNT_UNIT_USE);  // stop PCNT
  if (cap_channel) {
    mcpwm_capture_channel_disable(cap_channel);  // stop MCPWM Capture
  }
  if (cap_timer) {
    mcpwm_capture_timer_stop(cap_timer);
    mcpwm_capture_timer_disable(cap_timer);
  }
  if (cap_channel) {
    mcpwm_del_capture_channel(cap_channel);  // release MCPWM
    cap_channel = nullptr;
  }
  if (cap_timer) {
    mcpwm_del_capture_timer(cap_timer);
    cap_timer = nullptr;
  }
  if (pcnt_isr_handle) {
    pcnt_isr_unregister(pcnt_isr_handle);  // PCNT ISR解放
    pcnt_isr_handle = nullptr;
  }
}

uint32_t FreqMeasureESPClass::measure_time(void) {
  return measure_period;
}

double FreqMeasureESPClass::countToFrequency(uint32_t count) {
  if (count == 0) return 0.0;
  constexpr double captureClock = 80000000.0;
  double freq = (double)targetCycles * captureClock / (double)count;
  if (freq > 40.0e6) freq = 40.0e6;
  return freq;
}

void FreqMeasureESPClass::timeout(uint16_t msec) {
  _timeout = (msec > 0) ? msec : 1;
}

uint32_t FreqMeasureESPClass::freqcount(uint32_t usec) {
  noInterrupts();
  ovfCount = 0;
  pcnt_counter_clear(PCNT_UNIT_USE);
  interrupts();
  delayMicroseconds(usec);
  pcnt_counter_pause(PCNT_UNIT_USE);  // stop PCNT
  noInterrupts();
  int16_t count;
  pcnt_get_counter_value(PCNT_UNIT_USE, &count);  // count = PCNT.cnt_unit[PCNT_UNIT_USE].cnt_val;
  uint32_t ovf = ovfCount;
  interrupts();
  uint32_t totalCount = ovf * PCNT_CHUNK + (uint16_t)count;
  return totalCount;
}

//----------------------------------------------------------
// PCNT ISR
//----------------------------------------------------------

void IRAM_ATTR FreqMeasureESPClass::pcntISR(void *arg) {
  accumulatedCycles += PCNT_CHUNK;
  if (accumulatedCycles >= targetCycles) {
    // enable capture only for next edge
    capture_irq_enable();
    accumulatedCycles = 0;
  }

  uint32_t now;
  asm volatile("rsr.ccount %0"
               : "=a"(now));
  if ((now - last_ccount) < 250) {  // close interrupt
    prev_h_lim = 32767;
    PCNT.conf_unit[PCNT_UNIT_USE].conf2.cnt_h_lim = prev_h_lim;
    emergency = true;
  }
  last_ccount = now;

  PCNT.int_clr.val = BIT(PCNT_UNIT_USE);
  PCNT.int_clr.val = BIT(PCNT_UNIT_USE);
  ovfCount++;
}

//----------------------------------------------------------
// Capture ISR
//----------------------------------------------------------

bool IRAM_ATTR FreqMeasureESPClass::captureISR(
  mcpwm_cap_channel_handle_t chan,
  const mcpwm_capture_event_data_t *edata,
  void *user) {

  capture_irq_disable();
  uint32_t cap = edata->cap_value;
  // uint32_t cap = REG_READ(MCPWM_CAP_CH0_REG(0));

  deltaTicks = cap - capPrev;
  capPrev = cap;

  if (!firstCapture) {
    measurementDone = true;
  }
  firstCapture = false;
  if (deltaTicks < 80000)
    targetCycles = 80000000;
  return false;
}

//----------------------------------------------------------
// PCNT
//----------------------------------------------------------

void FreqMeasureESPClass::setupPCNT(uint8_t fpin, uint16_t h_lim) {
  pcnt_config_t cfg = {};

  cfg.pulse_gpio_num = fpin;
  cfg.ctrl_gpio_num = PCNT_PIN_NOT_USED;
  cfg.unit = PCNT_UNIT_USE;
  cfg.channel = PCNT_CHANNEL_0;

  cfg.pos_mode = PCNT_COUNT_INC;
  cfg.neg_mode = PCNT_COUNT_DIS;

  cfg.lctrl_mode = PCNT_MODE_KEEP;
  cfg.hctrl_mode = PCNT_MODE_KEEP;

  cfg.counter_h_lim = constrain(h_lim, 1, 32767);
  cfg.counter_l_lim = 0;

  pcnt_unit_config(&cfg);
  pcnt_event_enable(PCNT_UNIT_USE, PCNT_EVT_H_LIM);
  pcnt_counter_pause(PCNT_UNIT_USE);
  pcnt_counter_clear(PCNT_UNIT_USE);
  pcnt_isr_register(pcntISR, NULL, ESP_INTR_FLAG_IRAM | ESP_INTR_FLAG_LEVEL1, &pcnt_isr_handle);
  pcnt_intr_enable(PCNT_UNIT_USE);
}

//----------------------------------------------------------
// MCPWM Capture
//----------------------------------------------------------

void FreqMeasureESPClass::setupCapture(uint8_t fpin) {
  mcpwm_capture_timer_config_t tcfg = {
    .group_id = 0,
    .clk_src = MCPWM_CAPTURE_CLK_SRC_DEFAULT
  };
  ESP_ERROR_CHECK(mcpwm_new_capture_timer(&tcfg, &cap_timer));

  mcpwm_capture_channel_config_t ccfg = {
    .gpio_num = fpin,
    .prescale = 1,
    .flags = {
      .pos_edge = true,
      .neg_edge = false }
  };
  ESP_ERROR_CHECK(mcpwm_new_capture_channel(cap_timer, &ccfg, &cap_channel));

  mcpwm_capture_event_callbacks_t cbs = {
    .on_cap = captureISR
  };
  ESP_ERROR_CHECK(mcpwm_capture_channel_register_event_callbacks(cap_channel, &cbs, NULL));
  ESP_ERROR_CHECK(mcpwm_capture_timer_enable(cap_timer));
  ESP_ERROR_CHECK(mcpwm_capture_timer_start(cap_timer));
  ESP_ERROR_CHECK(mcpwm_capture_channel_enable(cap_channel));

  capture_irq_disable();
}

void FreqMeasureESPClass::startMeasurement() {
  measurementDone = false;
  accumulatedCycles = 0;
  capPrev = 0;
  firstCapture = true;
  firstMeasure = true;
  pcnt_counter_pause(PCNT_UNIT_USE);
  pcnt_counter_clear(PCNT_UNIT_USE);
  pcnt_counter_resume(PCNT_UNIT_USE);
  pcnt_intr_enable(PCNT_UNIT_USE);
}

void FreqMeasureESPClass::pulse_test(uint8_t gpio_pin, uint32_t freq) {
  freq = constrain(freq, 1, 40000000);
  byte resolution = 0;
  for (long lfreq = 40000000; lfreq >= freq; ++resolution) {
    lfreq >>= 1;
  }
  resolution = constrain(resolution, 1, SOC_LEDC_TIMER_BIT_WIDTH);
#ifdef DEBUG
  Serial.printf("resolution %d\n", resolution);
#endif
  pinMode(gpio_pin, OUTPUT);

  ledc_timer_config_t timer_conf = {
    .speed_mode = PWM_MODE,
    .duty_resolution = (ledc_timer_bit_t)resolution,
    .timer_num = PWM_TIMER,
    .freq_hz = freq,  // temporal value
    .clk_cfg = LEDC_USE_APB_CLK
  };
  ledc_timer_config(&timer_conf);

  ledc_channel_config_t ch_conf = {
    .gpio_num = gpio_pin,
    .speed_mode = PWM_MODE,
    .channel = PWM_CHANNEL,
    .intr_type = LEDC_INTR_DISABLE,
    .timer_sel = PWM_TIMER,
    .duty = 1 << (resolution - 1),
    .hpoint = 0
  };
  ledc_channel_config(&ch_conf);
}

FreqMeasureESPClass PeriodCount;
