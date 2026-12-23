#pragma once
#include <ArduinoJson.h>
#include <Preferences.h>
#include <RtcDS1302.h>
#include <WebServer.h>
#include <WiFi.h>
#include "config.h"
#include "vault.h"
#include "web_page.h"

class Web {
public:
  Web(Vault &vault, RtcDS1302<ThreeWire> &rtc) : vault(vault), rtc(rtc) {}

  void begin() {
    static const char *headers[] = {"Cookie"};
    server.collectHeaders(headers, 1);
    server.on("/", HTTP_GET, [this]() {
      server.sendHeader("Cache-Control", "no-store");
      server.send_P(200, "text/html", WEB_PAGE);
    });
    server.on("/api/state", HTTP_GET, [this]() { sendState(); });
    server.on("/api/setup", HTTP_POST, [this]() { setup(); });
    server.on("/api/login", HTTP_POST, [this]() { login(); });
    server.on("/api/logout", HTTP_POST, [this]() { whenLoggedIn(&Web::logout); });
    server.on("/api/lock", HTTP_POST, [this]() { whenLoggedIn(&Web::lock); });
    server.on("/api/accounts", HTTP_GET, [this]() { whenLoggedIn(&Web::sendAccounts); });
    server.on("/api/accounts", HTTP_POST, [this]() { whenLoggedIn(&Web::saveAccount); });
    server.on("/api/accounts/delete", HTTP_POST, [this]() { whenLoggedIn(&Web::deleteAccount); });
    server.on("/api/password", HTTP_POST, [this]() { whenLoggedIn(&Web::changePassword); });
    server.on("/api/time", HTTP_POST, [this]() { whenLoggedIn(&Web::setTime); });
    server.onNotFound([this]() { sendError(404, "Not found."); });
  }

  void start() {
    if (running) return;
    WiFi.mode(WIFI_AP);
    loadWifiPassword();
    WiFi.softAP(DEVICE_NAME, wifiPassword.c_str());
    server.begin();
    running = true;
  }

  void stop() {
    if (!running) return;
    endSession();
    server.stop();
    WiFi.softAPdisconnect(true);
    running = false;
  }

  void update() {
    if (running) server.handleClient();
  }

  bool isRunning() const { return running; }
  const String &password() const { return wifiPassword; }
  uint32_t lastActivity() const { return lastUse; }

private:
  Vault &vault;
  RtcDS1302<ThreeWire> &rtc;
  WebServer server{80};
  String wifiPassword;
  String token;
  bool running = false;
  uint32_t lastUse = 0;
  JsonDocument body;

  static String randomText(size_t length) {
    static const char letters[] = "abcdefghijkmnpqrstuvwxyz23456789";
    String text;
    for (size_t i = 0; i < length; i++) text += letters[esp_random() % (sizeof(letters) - 1)];
    return text;
  }

  void loadWifiPassword() {
    if (wifiPassword.length()) return;
    Preferences store;
    store.begin("wifi");
    wifiPassword = store.getString("password", "");
    if (wifiPassword.length() < 8) {
      wifiPassword = randomText(10);
      store.putString("password", wifiPassword);
    }
    store.end();
  }

  bool loggedIn() {
    if (!token.length() || !vault.unlocked()) return false;
    if (millis() - lastUse > WEB_SESSION_MS) {
      endSession();
      return false;
    }
    String cookies = "; " + server.header("Cookie") + ";";
    return cookies.indexOf("; session=" + token + ";") >= 0;
  }

  void whenLoggedIn(void (Web::*action)()) {
    if (!loggedIn()) {
      sendError(401, "Log in first.");
      return;
    }
    lastUse = millis();
    (this->*action)();
  }

  void startSession() {
    token = randomText(32);
    lastUse = millis();
    server.sendHeader("Set-Cookie", "session=" + token + "; HttpOnly; SameSite=Strict; Path=/");
    sendOk();
  }

  void endSession() { token = ""; }

  bool readBody() {
    String text = server.arg("plain");
    if (text.length() == 0 || text.length() > 1024 || deserializeJson(body, text)) {
      sendError(400, "The request is not valid.");
      return false;
    }
    return true;
  }

  String field(const char *name) { return String(body[name] | ""); }

  void send(int code, const String &json) {
    server.sendHeader("Cache-Control", "no-store");
    server.send(code, "application/json", json);
  }

  void sendOk() { send(200, "{\"ok\":true}"); }
  void sendError(int code, const String &message) { send(code, "{\"error\":\"" + message + "\"}"); }

  void sendState() {
    String json = "{\"ready\":";
    json += vault.exists() ? "true" : "false";
    json += ",\"loggedIn\":";
    json += loggedIn() ? "true" : "false";
    send(200, json + "}");
  }

  void setup() {
    if (vault.exists()) return sendError(409, "The device is already set up.");
    if (!readBody()) return;
    String password = field("password");
    if (!validText(password, MIN_MASTER_LENGTH)) return sendError(400, "Use 8 to 64 English letters, numbers or symbols.");
    if (!vault.create(password)) return sendError(500, "Could not save.");
    startSession();
  }

  void login() {
    if (!vault.exists()) return sendError(409, "Set up the device first.");
    if (!readBody()) return;
    sendResult(vault.unlock(field("password")), true);
  }

  void changePassword() {
    if (!readBody()) return;
    String newPassword = field("newPassword");
    if (!validText(newPassword, MIN_MASTER_LENGTH)) return sendError(400, "Use 8 to 64 English letters, numbers or symbols.");
    sendResult(vault.changePassword(field("oldPassword"), newPassword), false);
  }

  void sendResult(UnlockResult result, bool newSession) {
    if (result == UnlockResult::OK) return newSession ? startSession() : sendOk();
    if (result == UnlockResult::WRONG_PASSWORD) return sendError(403, "Wrong password.");
    if (result == UnlockResult::WAIT) {
      return sendError(429, "Too many wrong tries. Wait " + String(vault.waitSeconds()) + " seconds.");
    }
    sendError(500, "Could not open the vault.");
  }

  void logout() {
    endSession();
    sendOk();
  }

  void lock() {
    endSession();
    vault.lock();
    sendOk();
  }

  void sendAccounts() {
    JsonDocument doc;
    JsonArray list = doc.to<JsonArray>();
    for (const Account &account : vault.accounts) {
      JsonObject item = list.add<JsonObject>();
      item["username"] = account.username;
      item["email"] = account.email;
    }
    String json;
    serializeJson(doc, json);
    send(200, json);
  }

  void saveAccount() {
    if (!readBody()) return;
    int id = body["id"] | -1;
    bool isNew = id < 0;
    if (!isNew && id >= (int)vault.accounts.size()) return sendError(404, "Account not found.");
    if (isNew && vault.accounts.size() >= MAX_ACCOUNTS) return sendError(400, "The vault is full.");

    Account account;
    account.username = field("username");
    account.email = field("email");
    account.password = field("password");
    if (!isNew && !account.password.length()) account.password = vault.accounts[id].password;
    if (!validText(account.username, 1) || !validText(account.email, 0) || !validText(account.password, 1)) {
      return sendError(400, "Use 1 to 64 English letters, numbers or symbols.");
    }

    std::vector<Account> before = vault.accounts;
    if (isNew) vault.accounts.push_back(account);
    else vault.accounts[id] = account;
    saveOrUndo(before);
  }

  void deleteAccount() {
    if (!readBody()) return;
    int id = body["id"] | -1;
    if (id < 0 || id >= (int)vault.accounts.size()) return sendError(404, "Account not found.");
    std::vector<Account> before = vault.accounts;
    vault.accounts.erase(vault.accounts.begin() + id);
    saveOrUndo(before);
  }

  void saveOrUndo(const std::vector<Account> &before) {
    if (vault.save()) return sendOk();
    vault.accounts = before;
    sendError(500, "Could not save.");
  }

  void setTime() {
    if (!readBody()) return;
    int year = body["year"] | 0, month = body["month"] | 0, day = body["day"] | 0;
    int hour = body["hour"] | -1, minute = body["minute"] | -1, second = body["second"] | -1;
    if (year < 2024 || year > 2099 || month < 1 || month > 12 || day < 1 || day > 31 || hour < 0 || hour > 23 ||
        minute < 0 || minute > 59 || second < 0 || second > 59) {
      return sendError(400, "The time is not valid.");
    }
    rtc.SetDateTime(RtcDateTime(year, month, day, hour, minute, second));
    sendOk();
  }

  static bool validText(const String &text, size_t minimum) {
    if (text.length() < minimum || text.length() > MAX_FIELD_LENGTH) return false;
    for (size_t i = 0; i < text.length(); i++) {
      if (text[i] < 32 || text[i] > 126) return false;
    }
    return true;
  }
};
