# NMM Buddy

A small ESP32 device that keeps your logins and types them for you. It connects to a computer or phone as a Bluetooth keyboard.

> A university embedded systems project, built by a team of three. This page shows the work. The code is not published here.

## What it does

- **Passwords:** pick an account on the small screen, and the device types the password
- **Web page:** the device opens its own Wi-Fi network, where you add, edit or delete accounts
- **Clock:** time, countdown timer and alarm, with a clock chip that keeps the time when the power is off
- **Music:** plays MP3 files from a memory card
- **Settings:** volume and language (English or Arabic)

## How it works

```mermaid
flowchart LR
    P[Phone or laptop] -->|Wi-Fi web page| E[ESP32]
    B[Touch buttons] --> E
    E --> O[OLED screen]
    E --> M[MP3 player]
    C[Clock chip] --> E
    E --> F[(Flash memory)]
    E -->|Bluetooth keyboard| T[Computer]
```

## Hardware

| Part | Job |
|:--|:--|
| ESP32 DevKit V1 | Runs everything, with Wi-Fi and Bluetooth |
| 0.96 inch OLED (SSD1306) | Menu and messages |
| TTP223 touch sensors | Buttons |
| DS1302 clock | Keeps the time |
| DFPlayer Mini | Plays MP3 files |

## What is not finished

- **Encryption:** passwords are saved in the device as plain text. It is a class prototype, not a safe place for real passwords.
- **AI page:** it is in the menu, but only as a placeholder.

## Tech

C++ · Arduino · ESP32 · Bluetooth LE · LittleFS · ArduinoJson · HTML and JavaScript

---

Built by [Hussein Al Nemer](https://github.com/HusseinNemer) and two teammates · [heliocastle.com](https://heliocastle.com)
