#include <Adafruit_SSD1306.h>
#include <DFRobotDFPlayerMini.h>
#include <LittleFS.h>
#include <RtcDS1302.h>
#include <SPI.h>
#include <SoftwareSerial.h>
#include <ThreeWire.h>
#include "config.h"
#include "keyboard.h"
#include "ui.h"
#include "vault.h"
#include "web.h"

Adafruit_SSD1306 display(128, 64, &SPI, PIN_OLED_DC, PIN_OLED_RESET, -1);
ThreeWire rtcWire(PIN_RTC_DAT, PIN_RTC_CLK, PIN_RTC_RST);
RtcDS1302<ThreeWire> rtc(rtcWire);
SoftwareSerial playerSerial(PIN_MP3_RX, PIN_MP3_TX);
DFRobotDFPlayerMini player;
Vault vault;
Keyboard keyboard;
Web web(vault, rtc);
UI ui(display, rtc, player, vault, web, keyboard);

void drawEyes(int x) {
  display.clearDisplay();
  display.fillRoundRect(x, 18, 40, 28, 3, WHITE);
  display.fillRoundRect(x + 60, 18, 40, 28, 3, WHITE);
  display.display();
}

void startClock() {
  rtc.Begin();
  if (rtc.GetIsWriteProtected()) rtc.SetIsWriteProtected(false);
  if (!rtc.GetIsRunning()) rtc.SetIsRunning(true);
  if (!rtc.IsDateTimeValid()) rtc.SetDateTime(RtcDateTime(__DATE__, __TIME__));
}

void setup() {
  Serial.begin(115200);
  startClock();

  SPI.begin(PIN_OLED_CLK, -1, PIN_OLED_MOSI);
  if (!display.begin(SSD1306_SWITCHCAPVCC)) {
    Serial.println("Screen not found");
    while (true) delay(1000);
  }
  for (int x : {14, 5, 14, 23, 14}) {
    drawEyes(x);
    delay(350);
  }

  if (!LittleFS.begin(true)) Serial.println("Storage not found");
  playerSerial.begin(9600);
  bool hasPlayer = player.begin(playerSerial);
  web.begin();
  ui.begin(hasPlayer);
}

void loop() {
  ui.update();
  web.update();
  delay(5);
}
