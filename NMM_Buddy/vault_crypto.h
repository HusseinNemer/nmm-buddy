#pragma once
#include <stddef.h>
#include <stdint.h>

const size_t VAULT_KEY_SIZE = 32;
const size_t VAULT_SALT_SIZE = 16;
const size_t VAULT_IV_SIZE = 12;
const size_t VAULT_TAG_SIZE = 16;

bool vaultDeriveKey(const char *password, size_t length, const uint8_t *salt, uint32_t iterations, uint8_t *key);
bool vaultEncrypt(const uint8_t *key, const uint8_t *iv, const uint8_t *header, size_t headerSize,
                  const uint8_t *plain, size_t size, uint8_t *cipher, uint8_t *tag);
bool vaultDecrypt(const uint8_t *key, const uint8_t *iv, const uint8_t *header, size_t headerSize,
                  const uint8_t *cipher, size_t size, const uint8_t *tag, uint8_t *plain);
