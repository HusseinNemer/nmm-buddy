# NMM Buddy

A small ESP32 device that keeps your logins and types them for you. It connects to a computer or phone as a Bluetooth keyboard. It started as a university embedded systems project by a team of three.

![Four screens of the device: menu, account, clock and timer](assets/screens.png)

## What it does

- **Passwords:** pick an account on the small screen, and the device types the password
- **Web page:** the device opens its own Wi-Fi network, where you add, edit or delete accounts
- **Clock:** time, countdown timer and alarm, with a clock chip that keeps the time when the power is off
- **Music:** plays MP3 files from a memory card
- **Settings:** volume, auto lock and Wi-Fi

<img src="assets/web-page.png" width="420" alt="The web page with a list of accounts and a form to add one">

## Flowchart

```mermaid
flowchart TD
    A([Power on]) --> B[Main menu]
    B --> P[Passwords]
    B --> M[Music]
    B --> C[Clock, timer, alarm]
    B --> S[Settings]
    S --> W[Turn on Wi-Fi]
    W --> X[Open 192.168.4.1 on a phone]
    X --> Y[Create the master password]
    Y --> Z[Add accounts]
    Z --> V[(Encrypted vault)]
    P --> Q{Vault open?}
    Q -->|no| R[Enter the master password]
    R --> T{Correct?}
    T -->|no, 5 times| U[Wait 1 minute]
    U --> R
    T -->|yes| D[Choose an account]
    Q -->|yes| D
    V --> D
    D --> E[Type the password by Bluetooth]
    E --> L[Locks itself after 5 minutes without use]
```

## Hardware

```mermaid
flowchart LR
    B[4 touch buttons] --> E[ESP32]
    C[DS1302 clock] --> E
    E --> O[OLED screen]
    E --> M[MP3 player]
    E -->|Bluetooth| K[Computer or phone]
    E <-->|Wi-Fi| P[Web page]
```

| Part | Pins |
|:--|:--|
| ESP32 DevKit V1 | |
| 0.96 inch OLED, SSD1306, SPI | MOSI 23, CLK 18, DC 2, RESET 4 |
| 4 touch buttons, TTP223 | Up 33, Down 5, Select 32, Exit 34 |
| DS1302 clock | DAT 12, CLK 13, RST 14 |
| DFPlayer Mini | RX 27, TX 26 |

## How the passwords are protected

- The accounts are encrypted with AES-256-GCM. The key is made from the master password with PBKDF2, and is never saved.
- The device checks the login itself, and the web page never receives a saved password.
- Each device makes its own random Wi-Fi password and shows it on the screen.
- After 5 wrong tries, it waits one minute.

This is a student project, and no security expert has reviewed it. The web page uses HTTP inside the device's own Wi-Fi network.

## What changed from the class version

| Before | Now |
|:--|:--|
| Passwords saved as plain text | Encrypted vault |
| Login checked in the browser only | Login checked on the device |
| Same Wi-Fi password on every device | Random password for each device |
| Arabic menu that the screen could not draw, and an empty AI page | Removed |
| Clock set only when the code was uploaded | Can be set from the phone |

The new version compiles for the ESP32 and passes tests in a PC simulator. It still needs a test on the real device.

## How to run

1. Install the ESP32 boards (version 2.0.17) in the Arduino IDE.
2. Install these libraries: Adafruit SSD1306, Adafruit GFX, ArduinoJson 7, ESP32 BLE Keyboard, DFRobotDFPlayerMini, EspSoftwareSerial, Rtc by Makuna.
3. Open `NMM_Buddy/NMM_Buddy.ino`. Choose the board "ESP32 Dev Module" and the partition scheme "Huge APP".
4. Upload it. On the device, open Settings, then Wi-Fi, and follow the screen.

On the memory card, track 1 is the timer sound and track 2 is the alarm sound.

## Tech

C++ · Arduino · ESP32 · Bluetooth LE · mbedTLS · LittleFS · HTML and JavaScript

---

Built by [Hussein Al Nemer](https://github.com/HusseinNemer) and two teammates · [heliocastle.com](https://heliocastle.com)
