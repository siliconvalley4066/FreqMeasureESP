/*
   ESP32 Reciprocal Frequency Counter using Serial output Version 1.00
      GPIO4  counter input rising edge
      GPIO16 123456.790Hz test signal output
   The practical max frequency is 200kHz.
   The upper limit is 40MHz (Nyquist frequency) at 80MHz APB clock.
   The resolution is 0.0125ppm with a measurement period of 1 second.
   Copyright (c) 2026, Siliconvalley4066
   Licenced under the GNU GPL Version 3.0
*/

#include <FreqMeasureESP.h>

#define GPIO_PIN 16  // should not assign GPIO #36 throough #39
#define GATETIME 1000

void setup() {
  Serial.begin(115200);
  pinMode(LED_BUILTIN, OUTPUT);
  PeriodCount.pulse_test(GPIO_PIN, 123456);  // self test signal 123456Hz
  delay(2000);
  while (!Serial)
    ;
  Serial.println("Reciprocal Counter Initialized");
  PeriodCount.begin(GATETIME);
}

void loop() {
  uint8_t stat = PeriodCount.available();
  if (stat == 1) {
    double dfreq = PeriodCount.read();
    Serial.println(dfreq, 7);
    led_color();
  } else if (stat > 1) {  // timeout
    PeriodCount.end();
    PeriodCount.begin(GATETIME);
  }
  serial_command();
}

void led_color(void) {
  static int color = 0;
  if (++color > 1) color = 0;
  digitalWrite(LED_BUILTIN, color);
}

void serial_command(void) {
  if (Serial.available() > 0) {
    String input = Serial.readStringUntil('\n');
    input.trim();
    if (input.length() > 0) {
      uint32_t new_freq = (uint32_t)input.toInt();
      PeriodCount.pulse_test(GPIO_PIN, new_freq);
      // PeriodCount.end();
      // PeriodCount.begin((uint16_t)GATETIME);
      PeriodCount.setTargetCycles(new_freq);
    }
  }
}
