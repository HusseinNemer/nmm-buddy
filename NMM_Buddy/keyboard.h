#pragma once
#include <BleKeyboard.h>
#include "config.h"

class Keyboard {
public:
  void begin() {
    if (started) return;
    ble.begin();
    started = true;
  }

  bool connected() { return started && ble.isConnected(); }

  void typeLine(const String &text) {
    for (size_t i = 0; i < text.length() && connected(); i++) {
      ble.write((uint8_t)text[i]);
      delay(20);
    }
    if (connected()) ble.write(KEY_RETURN);
  }

private:
  BleKeyboard ble{DEVICE_NAME, "NMM", 100};
  bool started = false;
};
