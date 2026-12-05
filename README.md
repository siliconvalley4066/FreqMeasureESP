# FreqMeasureESP
Reciprocal Frequency Counter Library for ESP32

This counts the input pulse by PCNT up to estimated frequency count and measures the time period by MCPWM capture.
The capture timing is managed by the software interrupt.  So, the Frequency accuracy can only be guaranteed up to maximum of 200 kHz.

This achieves higher accuracy than https://github.com/siliconvalley4066/FreqCountESPgate in the low frequency range.

## Specifications:
- Available gate time is 1 milli-second to 53.687 seconds.
- Frequency range is 1Hz to 40MHz.  Practical upper limit is 32MHz.  Accurate upper limit is 200kHz.
- Input voltage range 0 to 3.3V


## Develop environment is:<br>
- Arduino IDE 2.3.11<br>
- esp32 by Espressif Systems version 3.3.12<br>

Select the board: "DOIT ESP32 DEVKIT V1" or "NodeMCU-32S"<br>

## Sample program "serial" outputs to Arduino IDE Serial Monitor.
Schematics for Serial output:<br>
<img src="fmeasureespserial.png">

## Sample program "max7219" displays on MAX7219 8 digits LED Display.
Schematics for MAX7219:<br>
<img src="fmeasureespMAX7219.png">

## Sample program "lcd_st7032" displays on ST7032 16x2 LCD Display.
Schematics for ST7032:<br>
<img src="fmeasureesplcd7032.png">

## Sample program "oled" displays on 128x64 OLED.
Libraries: Tiny4kOLED<br>
Schematics for OLED display:<br>
<img src="fmeasureespoled.png">

Description is here, although it is written in Japanese language:<br>
https://ss1.xrea.com/harahore.g2.xrea.com/ESP32/ESP32Counter.html

# References:
siliconvalley4066 https://github.com/siliconvalley4066/FreqCountESPgate<br>
