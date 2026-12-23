#pragma once
#include <ArduinoJson.h>
#include <LittleFS.h>
#include <vector>
#include "config.h"
#include "vault_crypto.h"

struct Account {
  String username;
  String email;
  String password;
};

enum class UnlockResult { OK, WRONG_PASSWORD, WAIT, FAILED };

class Vault {
public:
  std::vector<Account> accounts;

  bool exists() const { return LittleFS.exists(FILE_PATH); }
  bool unlocked() const { return open; }

  bool create(const String &password) {
    if (exists() || password.length() < MIN_MASTER_LENGTH) return false;
    importOldFile();
    if (!setPassword(password)) {
      lock();
      return false;
    }
    LittleFS.remove(OLD_PASS_FILE);
    LittleFS.remove(OLD_USER_FILE);
    return true;
  }

  UnlockResult unlock(const String &password) {
    if (waitSeconds() > 0) return UnlockResult::WAIT;

    std::vector<uint8_t> data;
    if (!readFile(data) || data.size() < HEADER_SIZE + VAULT_TAG_SIZE || memcmp(data.data(), MAGIC, 4) != 0) {
      return UnlockResult::FAILED;
    }
    uint32_t iterations;
    memcpy(&iterations, &data[4], 4);
    if (iterations == 0 || iterations > MAX_ITERATIONS) return UnlockResult::FAILED;

    uint8_t newKey[VAULT_KEY_SIZE];
    if (!vaultDeriveKey(password.c_str(), password.length(), &data[8], iterations, newKey)) {
      return UnlockResult::FAILED;
    }
    size_t size = data.size() - HEADER_SIZE - VAULT_TAG_SIZE;
    std::vector<uint8_t> plain(size + 1, 0);
    const uint8_t *iv = &data[8 + VAULT_SALT_SIZE];
    const uint8_t *tag = &data[HEADER_SIZE];
    if (!vaultDecrypt(newKey, iv, data.data(), HEADER_SIZE, tag + VAULT_TAG_SIZE, size, tag, plain.data())) {
      wipe(newKey, sizeof(newKey));
      if (++wrongTries >= MAX_WRONG_TRIES) {
        wrongTries = 0;
        waiting = true;
        waitStart = millis();
      }
      return UnlockResult::WRONG_PASSWORD;
    }

    bool read = readAccounts((const char *)plain.data());
    wipe(plain.data(), plain.size());
    if (!read) {
      wipe(newKey, sizeof(newKey));
      return UnlockResult::FAILED;
    }
    memcpy(key, newKey, sizeof(key));
    memcpy(salt, &data[8], sizeof(salt));
    wipe(newKey, sizeof(newKey));
    wrongTries = 0;
    open = true;
    return UnlockResult::OK;
  }

  void lock() {
    for (Account &account : accounts) wipeText(account.password);
    accounts.clear();
    wipe(key, sizeof(key));
    open = false;
  }

  UnlockResult changePassword(const String &oldPassword, const String &newPassword) {
    if (!open || newPassword.length() < MIN_MASTER_LENGTH) return UnlockResult::FAILED;
    UnlockResult result = unlock(oldPassword);
    if (result != UnlockResult::OK) return result;
    return setPassword(newPassword) ? UnlockResult::OK : UnlockResult::FAILED;
  }

  bool save() {
    if (!open) return false;
    String json;
    {
      JsonDocument doc;
      JsonArray list = doc["accounts"].to<JsonArray>();
      for (const Account &account : accounts) {
        JsonObject item = list.add<JsonObject>();
        item["username"] = account.username;
        item["email"] = account.email;
        item["password"] = account.password;
      }
      if (doc.overflowed()) return false;
      serializeJson(doc, json);
    }

    std::vector<uint8_t> data(HEADER_SIZE + VAULT_TAG_SIZE + json.length());
    memcpy(&data[0], MAGIC, 4);
    memcpy(&data[4], &KEY_ITERATIONS, 4);
    memcpy(&data[8], salt, VAULT_SALT_SIZE);
    uint8_t *iv = &data[8 + VAULT_SALT_SIZE];
    esp_fill_random(iv, VAULT_IV_SIZE);
    uint8_t *tag = &data[HEADER_SIZE];
    bool ok = vaultEncrypt(key, iv, data.data(), HEADER_SIZE, (const uint8_t *)json.c_str(), json.length(),
                           tag + VAULT_TAG_SIZE, tag);
    wipeText(json);
    return ok && writeFile(data);
  }

  uint32_t waitSeconds() {
    if (!waiting) return 0;
    uint32_t passed = millis() - waitStart;
    if (passed >= WRONG_TRIES_WAIT_MS) {
      waiting = false;
      return 0;
    }
    return (WRONG_TRIES_WAIT_MS - passed + 999) / 1000;
  }

private:
  static constexpr const char *FILE_PATH = "/vault.bin";
  static constexpr const char *TEMP_PATH = "/vault.tmp";
  static constexpr const char *OLD_PASS_FILE = "/passJson";
  static constexpr const char *OLD_USER_FILE = "/userJson";
  static constexpr const char *MAGIC = "NMM1";
  static constexpr size_t HEADER_SIZE = 8 + VAULT_SALT_SIZE + VAULT_IV_SIZE;
  static constexpr uint32_t MAX_ITERATIONS = 200000;

  uint8_t key[VAULT_KEY_SIZE] = {0};
  uint8_t salt[VAULT_SALT_SIZE] = {0};
  bool open = false;
  bool waiting = false;
  uint8_t wrongTries = 0;
  uint32_t waitStart = 0;

  static void wipe(void *data, size_t size) {
    volatile uint8_t *bytes = (volatile uint8_t *)data;
    while (size--) *bytes++ = 0;
  }

  static void wipeText(String &text) {
    for (size_t i = 0; i < text.length(); i++) text.setCharAt(i, ' ');
    text = "";
  }

  bool setPassword(const String &password) {
    uint8_t oldKey[VAULT_KEY_SIZE], oldSalt[VAULT_SALT_SIZE];
    memcpy(oldKey, key, sizeof(key));
    memcpy(oldSalt, salt, sizeof(salt));
    bool wasOpen = open;

    esp_fill_random(salt, sizeof(salt));
    open = vaultDeriveKey(password.c_str(), password.length(), salt, KEY_ITERATIONS, key);
    bool ok = open && save();
    if (!ok) {
      memcpy(key, oldKey, sizeof(key));
      memcpy(salt, oldSalt, sizeof(salt));
      open = wasOpen;
    }
    wipe(oldKey, sizeof(oldKey));
    return ok;
  }

  bool readAccounts(const char *json) {
    JsonDocument doc;
    if (deserializeJson(doc, json)) return false;
    accounts.clear();
    for (JsonObject item : doc["accounts"].as<JsonArray>()) addFrom(item);
    return true;
  }

  void importOldFile() {
    if (!LittleFS.exists(OLD_PASS_FILE)) return;
    File file = LittleFS.open(OLD_PASS_FILE, "r");
    if (!file) return;
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, file);
    file.close();
    if (error) return;
    for (JsonObject item : doc["credentials"].as<JsonArray>()) addFrom(item);
  }

  void addFrom(JsonObject item) {
    Account account;
    account.username = item["username"] | "";
    account.email = item["email"] | "";
    account.password = item["password"] | "";
    accounts.push_back(account);
  }

  bool readFile(std::vector<uint8_t> &data) {
    File file = LittleFS.open(FILE_PATH, "r");
    if (!file) return false;
    data.resize(file.size());
    size_t count = file.read(data.data(), data.size());
    file.close();
    return count == data.size();
  }

  bool writeFile(const std::vector<uint8_t> &data) {
    File file = LittleFS.open(TEMP_PATH, "w");
    if (!file) return false;
    size_t count = file.write(data.data(), data.size());
    file.close();
    return count == data.size() && LittleFS.rename(TEMP_PATH, FILE_PATH);
  }
};
