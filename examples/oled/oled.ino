/*
   ESP32 Reciprocal Frequency Counter using a 128x64 OLED Version 1.00
      GPIO4  counter input rising edge
      GPIO16 123456.790Hz test signal output
   The practical max frequency is 200kHz.
   The upper limit is 40MHz (Nyquist frequency) at 80MHz APB clock.
   The resolution is 0.0125ppm with a measurement period of 1 second.
   Copyright (c) 2026, Siliconvalley4066
   Licenced under the GNU GPL Version 3.0
*/

#include <FreqMeasureESP.h>
#include <Tiny4kOLED.h>
#include "customfont.h"
#include <EEPROM.h>

#define GPIO_PIN 16  // should not assign GPIO #36 throough #39
#define GATETIME 1000
#define CALKEY 13

double compensation = 1.0;
volatile int selfont = 0;  // select font

void setup() {
  Serial.begin(115200);
  pinMode(LED_BUILTIN, OUTPUT);
  pinMode(CALKEY, INPUT_PULLUP);
  EEPROM.begin(64);  // set EEPROM size. Necessary for ESP32
  get_calib();
  oled.begin(128, 64, sizeof(tiny4koled_init_128x64br), tiny4koled_init_128x64br);
  oled.setContrast(128);
  oled.setFont(FONT6X8);
  oled.clear();
  oled.print("Reciprocal Counter");
  oled.on();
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
    if (GATETIME <= 100) dfreq = avefilter(dfreq);
    if (digitalRead(CALKEY) == LOW) calibrate(dfreq);
    dfreq = dfreq * compensation;
    displayfreq(dfreq);
    Serial.println(dfreq, 7);
    led_color();
  } else if (stat > 1) {  // timeout
    displayfreq(0.0);
    if (stat == 2)
      Serial.println("Timeout!");
    if (stat == 3)
      Serial.println("Short!");
    if (stat == 4)
      Serial.println("Error!");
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
  static boolean blink = true;
  String ss;
  int i, f, l, y;
  y = 3;
  if (selfont == 0) {
    oled.setFont(FONT14X24DIGITS);
  } else if (selfont == 1) {
    oled.setFont(FONT14X24SEG);
  } else if (selfont == 2) {
    oled.setFont(FONT14X24NUMB);
  } else {
    oled.setFont(FONT14X32DIGITS);
    y = 4;
  }
  for (f = 7; f >= 0; --f) {
    ss = String(freq, f);
    if (ss.length() < 10) break;
  }
  if ((i = ss.indexOf('.')) > 7)  // i = integer part
    ss.remove(i, 2);              // remove fractional part for >= 10,000,000Hz
  l = ss.length();
  if (i < 0) i = l;
  if (i > 3) {  // greater than or equal to 1,000Hz
    int x = 0;
    for (int j = 0; j < i; ++j) {
      oled.setCursor(x, 0);
      oled.print(ss.substring(j, j + 1));
      if (i > 8) x += 13;
      else x += 14;
      if ((i - j) == 4 || (i - j) == 7) {  // small thousand separator
        oled.print(',');
        x += 5;
      }
    }
    if (i < l) {
      oled.print('.');
      x += 6;
      oled.setCursor(x, 0);
      oled.print(ss.substring(i + 1, l));
    }
  } else {  // below 1000Hz
    oled.setCursor(0, 0);
    oled.print(ss);
  }
  oled.clearToEOL();
  oled.setFont(FONT6X8);
  oled.setCursor(0, 3);
  if (selfont == 0) {
    oled.print("Int. Clk");
    oled.setCursor(66, 3);
    oled.print(PeriodCount.measure_time());
    oled.print("ms ");
  }
  if (selfont < 2) {
    if (blink = !blink) oled.invertOutput(true);
    oled.setCursor(116, 3);
    oled.print("Hz");
    oled.invertOutput(false);
  }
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

void save_calib(double cal) {
  uint8_t *p = (uint8_t *)&cal;
  for (int i = 0; i < 8; ++i) {
    EEPROM.write(i, *p++);
  }
  EEPROM.commit();  // actually write EEPROM. Necessary for ESP32
}

void calibrate(double freq) {
  float references[] = {30e6, 25e6, 24e6, 20e6, 16e6, 12e6, 10e6, 8e6,
          6e6, 5e6, 4e6, 3e6, 2e6, 1e6, 1e5, 1e4, 1e3, 100.0, 10.0, 1.0 };
  int num = sizeof(references) / sizeof(float);
  for (int i = 0; i < num; ++i) {
    double ref = (double)references[i];
    if ((ref * 0.99995) < freq && freq < (ref * 1.00005)) {  // 50ppm
      compensation = ref / (double)freq;
      save_calib(compensation);
      Serial.print("compensation = ");
      Serial.println(compensation, 6);
      delay(500);
      break;
    }
  }
}

void get_calib(void) {
  uint8_t *p = (uint8_t *)&compensation;
  for (int i = 0; i < 8; ++i) {
    *p++ = EEPROM.read(i);
  }
  if (compensation < 1.002 && compensation > 0.998) {
    Serial.print("compensation = ");
    Serial.println(compensation, 6);
  } else {
    compensation = 1.0;
  }
}

#define AVESIZE 10
double avefilter(double frq) {
  static bool first = true;
  static double sum = 0;
  static int pos = 0;
  static double ff[AVESIZE];
  double average;
  if (first) {
    sum = 0.0;
    for (int i = 0; i < AVESIZE; ++i) {
      ff[i] = frq;
      sum += frq;
    }
    average = frq;
    first = false;
  } else {
    sum = sum - ff[pos] + frq;
    ff[pos] = frq;
    if (++pos >= AVESIZE) pos = 0;
    average = sum / (double)AVESIZE;
  }
  return (average);
}
