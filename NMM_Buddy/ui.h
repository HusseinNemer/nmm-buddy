#pragma once
#include <Adafruit_SSD1306.h>
#include <DFRobotDFPlayerMini.h>
#include <Preferences.h>
#include <RtcDS1302.h>
#include "config.h"
#include "keyboard.h"
#include "vault.h"
#include "web.h"

class Button {
public:
  explicit Button(uint8_t pin) : pin(pin) {}

  void begin() { pinMode(pin, INPUT); }

  void update() {
    bool now = digitalRead(pin) == HIGH;
    clicked = false;
    if (now != down && millis() - changed > 30) {
      down = now;
      changed = millis();
      clicked = now;
      nextRepeat = changed + 500;
    } else if (down && now && (int32_t)(millis() - nextRepeat) >= 0) {
      repeated = true;
      nextRepeat = millis() + 90;
      return;
    }
    repeated = false;
  }

  bool pressed() const { return clicked; }
  bool pressedOrHeld() const { return clicked || repeated; }
  void ignore() { clicked = repeated = false; }

private:
  uint8_t pin;
  bool down = false;
  bool clicked = false;
  bool repeated = false;
  uint32_t changed = 0;
  uint32_t nextRepeat = 0;
};

class UI {
public:
  UI(Adafruit_SSD1306 &display, RtcDS1302<ThreeWire> &rtc, DFRobotDFPlayerMini &player, Vault &vault, Web &web,
     Keyboard &keyboard)
      : display(display), rtc(rtc), player(player), vault(vault), web(web), keyboard(keyboard) {}

  void begin(bool hasPlayer) {
    playerReady = hasPlayer;
    up.begin();
    down.begin();
    select.begin();
    exit.begin();

    settings.begin("settings");
    volume = settings.getUChar("volume", 20);
    lockMinutes = settings.getUChar("lock", 5);
    alarmHour = settings.getUChar("alarmHour", 7);
    alarmMinute = settings.getUChar("alarmMinute", 0);
    alarmOn = settings.getBool("alarmOn", false);

    if (playerReady) {
      player.volume(volume);
      int count = player.readFileCounts();
      if (count > 0) trackCount = count;
    }
    display.setTextWrap(false);
    display.setTextColor(WHITE);
    lastTouch = millis();
  }

  void update() {
    if (millis() - lastClock >= 500 || lastClock == 0) {
      lastClock = millis();
      now = rtc.GetDateTime();
    }
    readButtons();
    checkTimer();
    checkAlarm();
    checkAutoLock();
    if (asleep) return;

    if (ringing) drawRinging();
    else drawPage();
    display.display();
  }

private:
  enum Page { HOME, PASSWORDS, MUSIC, CLOCK, SETTINGS, INFO };
  enum SubPage { LIST, SHOW_TIME, TIMER, ALARM, VOLUME, AUTO_LOCK, WIFI };

  Adafruit_SSD1306 &display;
  RtcDS1302<ThreeWire> &rtc;
  DFRobotDFPlayerMini &player;
  Vault &vault;
  Web &web;
  Keyboard &keyboard;
  Preferences settings;

  Button up{PIN_UP}, down{PIN_DOWN}, select{PIN_SELECT}, exit{PIN_EXIT};
  RtcDateTime now;
  Page page = HOME;
  SubPage sub = LIST;
  bool playerReady = false;
  bool asleep = false;
  bool editing = false;
  uint32_t lastClock = 0;
  uint32_t lastTouch = 0;
  int homeRow = 0, clockRow = 0, settingsRow = 0, field = 0;

  int account = 0;
  String typed;
  int wheel = 0;
  String notice;
  uint32_t noticeUntil = 0;

  int track = 0, trackCount = 6, playing = -1;

  int timerHours = 0, timerMinutes = 5, timerSeconds = 0;
  bool timerOn = false;
  uint32_t timerStart = 0, timerLength = 0;

  uint8_t alarmHour = 7, alarmMinute = 0, volume = 20, lockMinutes = 5;
  bool alarmOn = false, alarmDone = false;
  const char *ringing = nullptr;

  void readButtons() {
    Button *buttons[] = {&up, &down, &select, &exit};
    bool any = false;
    for (Button *button : buttons) {
      button->update();
      any |= button->pressedOrHeld();
    }
    if (any) {
      lastTouch = millis();
      if (asleep) wake();
      else if (ringing) stopRinging();
      else if (exit.pressed()) goBack();
      else return;
      for (Button *button : buttons) button->ignore();
    } else if (!asleep && !ringing && millis() - lastTouch > SCREEN_SLEEP_MS) {
      asleep = true;
      display.ssd1306_command(SSD1306_DISPLAYOFF);
    }
  }

  void wake() {
    asleep = false;
    display.ssd1306_command(SSD1306_DISPLAYON);
  }

  void goBack() {
    editing = false;
    field = 0;
    typed = "";
    notice = "";
    wheel = 0;
    if (sub != LIST) {
      saveSettings();
      sub = LIST;
    } else {
      page = HOME;
    }
  }

  void saveSettings() {
    settings.putUChar("volume", volume);
    settings.putUChar("lock", lockMinutes);
    settings.putUChar("alarmHour", alarmHour);
    settings.putUChar("alarmMinute", alarmMinute);
    settings.putBool("alarmOn", alarmOn);
  }

  void checkAutoLock() {
    if (!vault.unlocked() || lockMinutes == 0) return;
    uint32_t limit = lockMinutes * 60000UL;
    if (millis() - lastTouch > limit && millis() - web.lastActivity() > limit) vault.lock();
  }

  void checkTimer() {
    if (timerOn && millis() - timerStart >= timerLength) {
      timerOn = false;
      ring("Time is up", TIMER_TRACK);
    }
  }

  void checkAlarm() {
    bool sameMinute = now.Hour() == alarmHour && now.Minute() == alarmMinute;
    if (!sameMinute) alarmDone = false;
    if (alarmOn && sameMinute && !alarmDone) {
      alarmDone = true;
      ring("Alarm", ALARM_TRACK);
    }
  }

  void ring(const char *text, uint8_t sound) {
    if (asleep) wake();
    ringing = text;
    playing = -1;
    if (playerReady) player.play(sound);
  }

  void stopRinging() {
    ringing = nullptr;
    if (playerReady) player.stop();
  }

  static void move(int &value, int step, int count) { value = (value + step + count) % count; }

  void moveWithButtons(int &value, int count) {
    if (up.pressedOrHeld()) move(value, -1, count);
    if (down.pressedOrHeld()) move(value, 1, count);
  }

  void changeWithButtons(int &value, int count) {
    if (up.pressedOrHeld()) move(value, 1, count);
    if (down.pressedOrHeld()) move(value, -1, count);
  }

  void drawPage() {
    switch (page) {
      case HOME: homePage(); break;
      case PASSWORDS: passwordsPage(); break;
      case MUSIC: musicPage(); break;
      case CLOCK: clockPage(); break;
      case SETTINGS: settingsPage(); break;
      case INFO: infoPage(); break;
    }
  }

  void text(int x, int y, const String &value, uint8_t size = 1) {
    display.setTextSize(size);
    display.setCursor(x, y);
    display.print(value);
  }

  void centered(int y, const String &value, uint8_t size = 1) {
    text((128 - (int)value.length() * 6 * size + size) / 2, y, value, size);
  }

  static String twoDigits(int value) { return (value < 10 ? "0" : "") + String(value); }

  void header(const char *title) {
    display.clearDisplay();
    text(0, 1, title);
    String state;
    if (web.isRunning()) state += "W ";
    if (keyboard.connected()) state += "B ";
    state += twoDigits(now.Hour()) + ":" + twoDigits(now.Minute());
    text(128 - state.length() * 6, 1, state);
    display.drawFastHLine(0, 11, 128, WHITE);
  }

  void row(int line, const String &value, bool active, int width = 128) {
    int y = 15 + line * 10;
    if (active) {
      display.fillRect(0, y - 1, width, 10, WHITE);
      display.setTextColor(BLACK);
    }
    text(3, y, value);
    display.setTextColor(WHITE);
  }

  template <typename Label>
  void list(int count, int selected, Label label, int width = 128) {
    int first = selected > 4 ? selected - 4 : 0;
    for (int i = first; i < count && i < first + 5; i++) row(i - first, label(i), i == selected, width);
  }

  void homePage() {
    static const char *names[] = {"Passwords", "Music", "Clock", "Settings", "Device info"};
    moveWithButtons(homeRow, 5);
    header("NMM Buddy");
    list(5, homeRow, [](int i) -> String { return String(names[i]); }, 78);
    face(88, 18);
    if (select.pressed()) {
      page = Page(homeRow + 1);
      sub = LIST;
    }
  }

  void face(int x, int y) {
    display.drawRoundRect(x, y, 34, 34, 6, WHITE);
    eye(x + 11, y + 16);
    eye(x + 23, y + 16);
  }

  void eye(int x, int y) {
    display.drawFastHLine(x - 1, y - 3, 3, WHITE);
    display.drawFastHLine(x - 3, y - 2, 7, WHITE);
    display.drawFastHLine(x - 4, y - 1, 3, WHITE);
    display.drawFastHLine(x + 2, y - 1, 3, WHITE);
  }

  void passwordsPage() {
    header("Passwords");
    if (!vault.exists()) {
      text(0, 18, "No vault yet.");
      text(0, 30, "Turn on Wi-Fi in");
      text(0, 40, "Settings to make one.");
      return;
    }
    if (!vault.unlocked()) return unlockPage();

    keyboard.begin();
    int count = vault.accounts.size();
    if (count == 0) {
      text(0, 18, "No accounts yet.");
      text(0, 30, "Add them on the");
      text(0, 40, "web page.");
      return;
    }
    if (account >= count) account = 0;
    moveWithButtons(account, count);
    const Account &current = vault.accounts[account];
    text(0, 20, current.username.substring(0, 10), 2);
    text(0, 40, current.email.substring(0, 21));
    String place = String(account + 1) + "/" + String(count);
    text(128 - place.length() * 6, 55, place);

    if (showNotice()) return;
    text(0, 55, keyboard.connected() ? "SELECT to type" : "Pair Bluetooth");
    if (select.pressed() && keyboard.connected()) {
      keyboard.typeLine(current.password);
      setNotice("Sent");
    }
  }

  void unlockPage() {
    static const char letters[] =
        "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ !\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~";
    const int letterCount = sizeof(letters) - 1;
    moveWithButtons(wheel, letterCount + 2);

    String stars;
    for (size_t i = 0; i < typed.length() && i < 20; i++) stars += '*';
    text(0, 16, stars.length() ? stars : String("Master password"));

    String choice = wheel == 0 ? "OK" : wheel == 1 ? "DELETE" : wheel == 2 + 62 ? "SPACE" : String(letters[wheel - 2]);
    centered(31, choice, 2);
    if (!showNotice()) text(0, 55, "UP/DOWN, then SELECT");
    if (!select.pressed()) return;

    if (wheel == 1) {
      if (typed.length()) typed.remove(typed.length() - 1);
    } else if (wheel > 1) {
      if (typed.length() < MAX_FIELD_LENGTH) typed += letters[wheel - 2];
    } else {
      display.fillRect(0, 54, 128, 10, BLACK);
      text(0, 55, "Opening...");
      display.display();
      UnlockResult result = vault.unlock(typed);
      typed = "";
      if (result == UnlockResult::WRONG_PASSWORD) setNotice("Wrong password");
      else if (result == UnlockResult::WAIT) setNotice("Wait " + String(vault.waitSeconds()) + " seconds");
      else if (result == UnlockResult::FAILED) setNotice("Could not open");
      lastTouch = millis();
    }
  }

  void setNotice(const String &value) {
    notice = value;
    noticeUntil = millis() + 1500;
  }

  bool showNotice() {
    if (!notice.length()) return false;
    if ((int32_t)(millis() - noticeUntil) >= 0) {
      notice = "";
      return false;
    }
    text(0, 55, notice);
    return true;
  }

  void musicPage() {
    header("Music");
    if (!playerReady) {
      text(0, 18, "No MP3 player found.");
      text(0, 30, "Check the card and");
      text(0, 40, "the wires.");
      return;
    }
    moveWithButtons(track, trackCount);
    if (select.pressed()) {
      if (playing == track) {
        player.stop();
        playing = -1;
      } else {
        player.play(track + 1);
        playing = track;
      }
    }
    list(trackCount, track, [this](int i) -> String { return "Track " + String(i + 1) + (i == playing ? "  playing" : ""); });
  }

  void clockPage() {
    static const char *names[] = {"Show time", "Timer", "Alarm"};
    if (sub == SHOW_TIME) return timePage();
    if (sub == TIMER) return timerPage();
    if (sub == ALARM) return alarmPage();
    moveWithButtons(clockRow, 3);
    header("Clock");
    list(3, clockRow, [](int i) -> String { return String(names[i]); });
    if (select.pressed()) sub = SubPage(SHOW_TIME + clockRow);
  }

  void timePage() {
    static const char *days[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    header("Clock");
    centered(22, twoDigits(now.Hour()) + ":" + twoDigits(now.Minute()) + ":" + twoDigits(now.Second()), 2);
    centered(46, String(days[now.DayOfWeek() % 7]) + " " + twoDigits(now.Day()) + "/" + twoDigits(now.Month()) + "/" +
                     String(now.Year()));
  }

  void timerPage() {
    header("Timer");
    if (timerOn) {
      uint32_t left = (timerLength - (millis() - timerStart) + 999) / 1000;
      centered(24, twoDigits(left / 3600) + ":" + twoDigits(left / 60 % 60) + ":" + twoDigits(left % 60), 2);
      centered(50, "SELECT to stop");
      if (select.pressed()) timerOn = false;
      return;
    }
    int *values[] = {&timerHours, &timerMinutes, &timerSeconds};
    const int limits[] = {24, 60, 60};
    const char *names[] = {"Hours", "Minutes", "Seconds"};
    editFields(values, limits, names, 3, "Start");
    if (select.pressed() && field == 3) {
      uint32_t seconds = timerHours * 3600UL + timerMinutes * 60UL + timerSeconds;
      if (seconds == 0) return;
      timerLength = seconds * 1000;
      timerStart = millis();
      timerOn = true;
    }
  }

  void alarmPage() {
    header("Alarm");
    int hour = alarmHour, minute = alarmMinute;
    int *values[] = {&hour, &minute};
    const int limits[] = {24, 60};
    const char *names[] = {"Hour", "Minute"};
    editFields(values, limits, names, 2, alarmOn ? "Alarm is on" : "Alarm is off");
    alarmHour = hour;
    alarmMinute = minute;
    if (select.pressed() && field == 2) {
      alarmOn = !alarmOn;
      saveSettings();
    }
  }

  void editFields(int **values, const int *limits, const char **names, int count, const char *action) {
    if (select.pressed() && field < count) editing = !editing;
    if (editing) changeWithButtons(*values[field], limits[field]);
    else moveWithButtons(field, count + 1);
    for (int i = 0; i < count; i++) {
      row(i, String(names[i]) + ": " + twoDigits(*values[i]) + (editing && i == field ? "  < change" : ""), i == field);
    }
    row(count, action, field == count);
  }

  void settingsPage() {
    if (sub == VOLUME) return volumePage();
    if (sub == AUTO_LOCK) return autoLockPage();
    if (sub == WIFI) return wifiPage();
    moveWithButtons(settingsRow, 4);
    header("Settings");
    list(4, settingsRow, [this](int i) -> String {
      if (i == 0) return "Volume: " + String(volume);
      if (i == 1) return "Auto lock: " + lockText();
      if (i == 2) return String(web.isRunning() ? "Wi-Fi: on" : "Wi-Fi: off");
      return String("Lock now");
    });
    if (!select.pressed()) return;
    if (settingsRow == 3) vault.lock();
    else sub = SubPage(VOLUME + settingsRow);
  }

  String lockText() const { return lockMinutes ? String(lockMinutes) + " min" : String("never"); }

  void volumePage() {
    header("Volume");
    int value = volume;
    if (up.pressedOrHeld() && value < 30) value++;
    if (down.pressedOrHeld() && value > 0) value--;
    if (value != volume) {
      volume = value;
      if (playerReady) player.volume(volume);
    }
    centered(22, String(volume), 2);
    display.drawRect(14, 44, 100, 8, WHITE);
    display.fillRect(16, 46, volume * 96 / 30, 4, WHITE);
    if (select.pressed()) goBack();
  }

  void autoLockPage() {
    static const uint8_t choices[] = {1, 5, 15, 0};
    header("Auto lock");
    int index = 0;
    while (index < 3 && choices[index] != lockMinutes) index++;
    changeWithButtons(index, 4);
    lockMinutes = choices[index];
    centered(24, lockText(), 2);
    centered(50, "UP/DOWN to change");
    if (select.pressed()) goBack();
  }

  void wifiPage() {
    header("Wi-Fi");
    if (web.isRunning()) {
      text(0, 15, "Name: " + String(DEVICE_NAME));
      text(0, 25, "Pass: " + web.password());
      text(0, 35, "Open: 192.168.4.1");
      text(0, 55, "SELECT to turn off");
    } else {
      text(0, 18, "Wi-Fi is off.");
      text(0, 55, "SELECT to turn on");
    }
    if (!select.pressed()) return;
    if (web.isRunning()) web.stop();
    else web.start();
  }

  void infoPage() {
    header("Device info");
    row(0, "CPU: " + String(ESP.getCpuFreqMHz()) + " MHz", false);
    row(1, "Free memory: " + String(ESP.getFreeHeap() / 1024) + " KB", false);
    row(2, "Flash: " + String(ESP.getFlashChipSize() / 1048576) + " MB", false);
    row(3, "On for: " + String(millis() / 60000) + " min", false);
    row(4, "Vault: " + String(vault.unlocked() ? "open" : "locked"), false);
  }

  void drawRinging() {
    display.clearDisplay();
    if (millis() / 500 % 2) display.drawRect(0, 0, 128, 64, WHITE);
    centered(20, ringing, 2);
    centered(46, "Press any button");
  }
};
