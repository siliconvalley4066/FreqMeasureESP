/*
   ESP32 Reciprocal Frequency Counter using a ST7032 16x2 LCD Version 1.00
      GPIO4  counter input rising edge
      GPIO16 123456.790Hz test signal output
   The practical max frequency is 200kHz.
   The upper limit is 40MHz (Nyquist frequency) at 80MHz APB clock.
   The resolution is 0.0125ppm with a measurement period of 1 second.
   Copyright (c) 2026, Siliconvalley4066
   Licenced under the GNU GPL Version 3.0
*/

#include <FreqMeasureESP.h>
#include <LCD_ST7032.h>

LCD_ST7032 display;

#define GPIO_PIN 16  // should not assign GPIO #36 throough #39
#define GATETIME 1000

void setup() {
  Serial.begin(115200);
  pinMode(LED_BUILTIN, OUTPUT);
  display.begin();
  display.setcontrast(40);  // contrast value range is 0-63, try 25@5V or 50@3.3V as a starting value
  display.print("Reciprocal Count");
  PeriodCount.pulse_test(GPIO_PIN, 123456);  // self test signal 123456Hz
  delay(2000);
  while (!Serial)
    ;
  PeriodCount.begin(GATETIME);
}

void loop() {
  uint8_t stat = PeriodCount.available();
  if (stat == 1) {
    double dfreq = PeriodCount.read();
    displayfreq(dfreq);
    Serial.println(dfreq, 7);
    led_color();
  } else if (stat > 1) {  // timeout
    displayfreq(0.0);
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

void displayfreq(double freq) {
  static boolean blink = true;  // blink display at right top
  String ss;
  int i, f, l;
  for (f = 7; f >= 0; --f) {
    ss = String(freq, f);
    if (ss.length() < 10) break;
  }
  if ((i = ss.indexOf('.')) > 7)  // i = integer part
    ss.remove(i, 2);              // remove fractional part for >= 10,000,000Hz
  l = ss.length();
  if (i < 0) i = l;
  display.clear();
  display.setCursor(0, 0);
  if (i > 3) {  // greater than or equal to 1,000Hz
    for (int j = 0; j < i; ++j) {
      display.print(ss.substring(j, j + 1));
      if ((i - j) == 4 || (i - j) == 7) {  // small thousand separator
        display.print(',');
      }
    }
    if (i < l) {
      display.print('.');
      display.print(ss.substring(i + 1, l));
    }
  } else {  // below 1000Hz
    display.print(ss);
  }
  display.print(" Hz");
  if (blink = !blink) {
    display.setCursor(0, 15);
    display.print('*');
  }
  display.setCursor(1, 0);
  display.print("reciprocal count");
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
