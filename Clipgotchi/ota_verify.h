// ============================================================================
//  Clipgotchi — checking an online update before it is installed
//  SHA-256 of the downloaded firmware (compared with update.json, to catch a
//  damaged download), and comparing version numbers. Uses only mbedtls calls
//  that are the same in mbedtls 2.x and 3.x.
// ============================================================================
#pragma once
#include <stdint.h>
#include <string.h>
#include "mbedtls/md.h"
#include <stdlib.h>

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
