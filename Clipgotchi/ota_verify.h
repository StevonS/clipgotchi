// ============================================================================
//  Clipgotchi — checking an online update before it is installed
//  SHA-256 of the firmware file, and an ECDSA P-256 signature over it made by
//  tools/make_update.py with the private key only the maker keeps. Uses only
//  mbedtls calls that are the same in mbedtls 2.x and 3.x.
// ============================================================================
#pragma once
#include <stdint.h>
#include <string.h>
#include "mbedtls/md.h"
#include "mbedtls/pk.h"
#include "mbedtls/base64.h"

struct Sha256Stream {
  mbedtls_md_context_t ctx;
  bool ok = false;
  void begin() {
    mbedtls_md_init(&ctx);
    ok = mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 0) == 0 && mbedtls_md_starts(&ctx) == 0;
  }
  void update(const uint8_t* b, size_t n) { if (ok) ok = mbedtls_md_update(&ctx, b, n) == 0; }
  bool finish(uint8_t out[32]) { bool r = ok && mbedtls_md_finish(&ctx, out) == 0; mbedtls_md_free(&ctx); ok = false; return r; }
  void abort() { mbedtls_md_free(&ctx); ok = false; }
};

inline void hashToHex(const uint8_t h[32], char out[65]) {
  static const char* d = "0123456789abcdef";
  for (int i = 0; i < 32; i++) { out[i * 2] = d[h[i] >> 4]; out[i * 2 + 1] = d[h[i] & 15]; }
  out[64] = 0;
}

// True only if sigB64 is a valid signature, by the key in pubPem, over this hash.
inline bool verifyUpdateSignature(const uint8_t hash[32], const char* sigB64, const char* pubPem) {
  if (!pubPem || !*pubPem || !sigB64 || !*sigB64) return false;
  unsigned char sig[160]; size_t sigLen = 0;
  if (mbedtls_base64_decode(sig, sizeof sig, &sigLen, (const unsigned char*)sigB64, strlen(sigB64)) != 0) return false;
  mbedtls_pk_context pk; mbedtls_pk_init(&pk);
  bool ok = mbedtls_pk_parse_public_key(&pk, (const unsigned char*)pubPem, strlen(pubPem) + 1) == 0 &&
            mbedtls_pk_can_do(&pk, MBEDTLS_PK_ECDSA) &&
            mbedtls_pk_verify(&pk, MBEDTLS_MD_SHA256, hash, 32, sig, sigLen) == 0;
  mbedtls_pk_free(&pk);
  return ok;
}

// "0.14.1" vs "0.14.0": >0 if a is newer.
inline int versionCompare(const char* a, const char* b) {
  while (*a || *b) {
    long x = strtol(a, (char**)&a, 10), y = strtol(b, (char**)&b, 10);
    if (x != y) return x > y ? 1 : -1;
    if (*a == '.') a++;
    if (*b == '.') b++;
    if (!*a && !*b) break;
    if ((*a && (*a < '0' || *a > '9')) || (*b && (*b < '0' || *b > '9'))) break;
  }
  return 0;
}
