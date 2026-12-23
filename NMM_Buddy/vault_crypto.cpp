#include "vault_crypto.h"
#include <mbedtls/gcm.h>
#include <mbedtls/md.h>
#include <mbedtls/pkcs5.h>

bool vaultDeriveKey(const char *password, size_t length, const uint8_t *salt, uint32_t iterations, uint8_t *key) {
  mbedtls_md_context_t md;
  mbedtls_md_init(&md);
  int result = mbedtls_md_setup(&md, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 1);
  if (result == 0) {
    result = mbedtls_pkcs5_pbkdf2_hmac(&md, (const unsigned char *)password, length, salt, VAULT_SALT_SIZE,
                                       iterations, VAULT_KEY_SIZE, key);
  }
  mbedtls_md_free(&md);
  return result == 0;
}

bool vaultEncrypt(const uint8_t *key, const uint8_t *iv, const uint8_t *header, size_t headerSize,
                  const uint8_t *plain, size_t size, uint8_t *cipher, uint8_t *tag) {
  mbedtls_gcm_context gcm;
  mbedtls_gcm_init(&gcm);
  int result = mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, key, VAULT_KEY_SIZE * 8);
  if (result == 0) {
    result = mbedtls_gcm_crypt_and_tag(&gcm, MBEDTLS_GCM_ENCRYPT, size, iv, VAULT_IV_SIZE, header, headerSize,
                                       plain, cipher, VAULT_TAG_SIZE, tag);
  }
  mbedtls_gcm_free(&gcm);
  return result == 0;
}

bool vaultDecrypt(const uint8_t *key, const uint8_t *iv, const uint8_t *header, size_t headerSize,
                  const uint8_t *cipher, size_t size, const uint8_t *tag, uint8_t *plain) {
  mbedtls_gcm_context gcm;
  mbedtls_gcm_init(&gcm);
  int result = mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, key, VAULT_KEY_SIZE * 8);
  if (result == 0) {
    result = mbedtls_gcm_auth_decrypt(&gcm, size, iv, VAULT_IV_SIZE, header, headerSize, tag, VAULT_TAG_SIZE,
                                      cipher, plain);
  }
  mbedtls_gcm_free(&gcm);
  return result == 0;
}
