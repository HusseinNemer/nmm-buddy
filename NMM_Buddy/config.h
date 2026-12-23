#pragma once
#include <Arduino.h>

const uint8_t PIN_UP = 33;
const uint8_t PIN_SELECT = 32;
const uint8_t PIN_EXIT = 34;
const uint8_t PIN_DOWN = 5;

const uint8_t PIN_OLED_MOSI = 23;
const uint8_t PIN_OLED_CLK = 18;
const uint8_t PIN_OLED_DC = 2;
const uint8_t PIN_OLED_RESET = 4;

const uint8_t PIN_RTC_DAT = 12;
const uint8_t PIN_RTC_CLK = 13;
const uint8_t PIN_RTC_RST = 14;

const uint8_t PIN_MP3_RX = 27;
const uint8_t PIN_MP3_TX = 26;

const char DEVICE_NAME[] = "NMM Buddy";

const size_t MIN_MASTER_LENGTH = 8;
const size_t MAX_FIELD_LENGTH = 64;
const size_t MAX_ACCOUNTS = 50;
const uint32_t KEY_ITERATIONS = 20000;

const uint8_t MAX_WRONG_TRIES = 5;
const uint32_t WRONG_TRIES_WAIT_MS = 60000;
const uint32_t WEB_SESSION_MS = 10UL * 60 * 1000;
const uint32_t SCREEN_SLEEP_MS = 60000;

const uint8_t TIMER_TRACK = 1;
const uint8_t ALARM_TRACK = 2;
