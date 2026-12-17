// ============================================================================
//  Clipgotchi — tiny QR code generator (byte mode, error level L, versions 1-5)
//  Enough for WiFi join codes and short web addresses. Follows the QR spec;
//  structure modelled on Project Nayuki's reference encoder.
// ============================================================================
#pragma once
#include <stdint.h>
#include <string.h>

struct QRCode {
  uint8_t size = 0;            // modules per side (21..37); 0 = failed
  bool dark[37][37];
};

namespace qrimpl {
static bool fn[37][37];

inline uint8_t gfMul(uint8_t x, uint8_t y) {
  int z = 0;
  for (int i = 7; i >= 0; i--) {
    z = (z << 1) ^ ((z >> 7) * 0x11D);
    z ^= ((y >> i) & 1) * x;
  }
  return (uint8_t)z;
}

inline void setFn(QRCode& q, int x, int y, bool d) { q.dark[y][x] = d; fn[y][x] = true; }

inline void finder(QRCode& q, int cx, int cy) {
  for (int dy = -4; dy <= 4; dy++)
    for (int dx = -4; dx <= 4; dx++) {
      int x = cx + dx, y = cy + dy;
      if (x < 0 || y < 0 || x >= q.size || y >= q.size) continue;
      int d = dx < 0 ? -dx : dx, e = dy < 0 ? -dy : dy, m = d > e ? d : e;
      setFn(q, x, y, m != 2 && m != 4);
    }
}

inline void align(QRCode& q, int cx, int cy) {
  for (int dy = -2; dy <= 2; dy++)
    for (int dx = -2; dx <= 2; dx++) {
      int d = dx < 0 ? -dx : dx, e = dy < 0 ? -dy : dy, m = d > e ? d : e;
      setFn(q, cx + dx, cy + dy, m != 1);
    }
}

inline void formatBits(QRCode& q, int mask) {
  int data = (1 << 3) | mask;                 // error level L = 01
  int rem = data;
  for (int i = 0; i < 10; i++) rem = (rem << 1) ^ ((rem >> 9) * 0x537);
  int bits = ((data << 10) | rem) ^ 0x5412;
  auto b = [&](int i) { return ((bits >> i) & 1) != 0; };
  int s = q.size;
  for (int i = 0; i <= 5; i++) setFn(q, 8, i, b(i));
  setFn(q, 8, 7, b(6)); setFn(q, 8, 8, b(7)); setFn(q, 7, 8, b(8));
  for (int i = 9; i < 15; i++) setFn(q, 14 - i, 8, b(i));
  for (int i = 0; i < 8; i++) setFn(q, s - 1 - i, 8, b(i));
  for (int i = 8; i < 15; i++) setFn(q, 8, s - 15 + i, b(i));
  setFn(q, 8, s - 8, true);                   // always-dark module
}

inline bool maskBit(int m, int x, int y) {
  switch (m) {
    case 0: return (x + y) % 2 == 0;
    case 1: return y % 2 == 0;
    case 2: return x % 3 == 0;
    case 3: return (x + y) % 3 == 0;
    case 4: return (x / 3 + y / 2) % 2 == 0;
    case 5: return x * y % 2 + x * y % 3 == 0;
    case 6: return (x * y % 2 + x * y % 3) % 2 == 0;
    default: return ((x + y) % 2 + x * y % 3) % 2 == 0;
  }
}

inline void applyMask(QRCode& q, int m) {
  for (int y = 0; y < q.size; y++)
    for (int x = 0; x < q.size; x++)
      if (!fn[y][x] && maskBit(m, x, y)) q.dark[y][x] = !q.dark[y][x];
}

inline long penalty(const QRCode& q) {
  int s = q.size; long p = 0; int darkCount = 0;
  for (int pass = 0; pass < 2; pass++)
    for (int a = 0; a < s; a++) {
      int run = 0; bool last = false;
      for (int b = 0; b < s; b++) {
        bool c = pass ? q.dark[b][a] : q.dark[a][b];
        if (b > 0 && c == last) run++; else { if (run >= 5) p += 3 + run - 5; run = 1; last = c; }
      }
      if (run >= 5) p += 3 + run - 5;
      for (int b = 0; b + 10 < s; b++) {        // finder-like 1011101 with 4 light beside
        static const bool pat1[11] = {1,0,1,1,1,0,1,0,0,0,0}, pat2[11] = {0,0,0,0,1,0,1,1,1,0,1};
        bool m1 = true, m2 = true;
        for (int k = 0; k < 11; k++) {
          bool c = pass ? q.dark[b + k][a] : q.dark[a][b + k];
          if (c != pat1[k]) m1 = false;
          if (c != pat2[k]) m2 = false;
        }
        if (m1) p += 40;
        if (m2) p += 40;
      }
    }
  for (int y = 0; y + 1 < s; y++)
    for (int x = 0; x + 1 < s; x++) {
      bool c = q.dark[y][x];
      if (c == q.dark[y][x + 1] && c == q.dark[y + 1][x] && c == q.dark[y + 1][x + 1]) p += 3;
    }
  for (int y = 0; y < s; y++) for (int x = 0; x < s; x++) darkCount += q.dark[y][x];
  int total = s * s;
  int k = ((darkCount * 20 - total * 10) < 0 ? -(darkCount * 20 - total * 10) : (darkCount * 20 - total * 10));
  p += (k + total - 1) / total - 1 > 0 ? ((k + total - 1) / total - 1) * 10 : 0;
  return p;
}
}  // namespace qrimpl

// Returns false if the text is too long (more than 106 bytes).
inline bool qrEncode(const char* text, QRCode& q) {
  using namespace qrimpl;
  static const uint8_t DATA[6] = { 0, 19, 34, 55, 80, 108 };   // data codewords, level L
  static const uint8_t ECC[6]  = { 0, 7, 10, 15, 20, 26 };
  static const uint8_t ALIGN[6] = { 0, 0, 18, 22, 26, 30 };
  int len = strlen(text), ver = 1;
  while (ver <= 5 && len + 2 > DATA[ver]) ver++;
  if (ver > 5) { q.size = 0; return false; }

  // Data bits: mode 0100, 8-bit length, bytes, terminator, padding.
  uint8_t cw[134]; int nd = DATA[ver], ne = ECC[ver];
  memset(cw, 0, sizeof cw);
  int bit = 0;
  auto put = [&](uint32_t v, int n) { for (int i = n - 1; i >= 0; i--, bit++) if ((v >> i) & 1) cw[bit >> 3] |= 0x80 >> (bit & 7); };
  put(4, 4); put(len, 8);
  for (int i = 0; i < len; i++) put((uint8_t)text[i], 8);
  int cap = nd * 8;
  put(0, (cap - bit) < 4 ? cap - bit : 4);
  bit = (bit + 7) & ~7;
  for (uint8_t pad = 0xEC; bit < cap; pad ^= 0xEC ^ 0x11) put(pad, 8);

  // Reed-Solomon error correction (one block for versions 1-5 at level L).
  uint8_t div[26], rem[26];
  memset(div, 0, ne); div[ne - 1] = 1;
  uint8_t root = 1;
  for (int i = 0; i < ne; i++) {
    for (int j = 0; j < ne; j++) { div[j] = gfMul(div[j], root); if (j + 1 < ne) div[j] ^= div[j + 1]; }
    root = gfMul(root, 2);
  }
  memset(rem, 0, ne);
  for (int i = 0; i < nd; i++) {
    uint8_t f = cw[i] ^ rem[0];
    memmove(rem, rem + 1, ne - 1); rem[ne - 1] = 0;
    for (int j = 0; j < ne; j++) rem[j] ^= gfMul(div[j], f);
  }
  memcpy(cw + nd, rem, ne);
  int total = nd + ne;

  // Function patterns.
  q.size = 17 + 4 * ver;
  int s = q.size;
  memset(q.dark, 0, sizeof q.dark); memset(fn, 0, sizeof fn);
  for (int i = 0; i < s; i++) { setFn(q, 6, i, i % 2 == 0); setFn(q, i, 6, i % 2 == 0); }
  finder(q, 3, 3); finder(q, s - 4, 3); finder(q, 3, s - 4);
  if (ALIGN[ver]) align(q, ALIGN[ver], ALIGN[ver]);
  formatBits(q, 0);                            // reserve the format areas

  // Place codewords in the zig-zag order.
  int i = 0;
  for (int right = s - 1; right >= 1; right -= 2) {
    if (right == 6) right = 5;
    for (int v = 0; v < s; v++)
      for (int j = 0; j < 2; j++) {
        int x = right - j;
        bool up = ((right + 1) & 2) == 0;
        int y = up ? s - 1 - v : v;
        if (!fn[y][x] && i < total * 8) { q.dark[y][x] = (cw[i >> 3] >> (7 - (i & 7))) & 1; i++; }
      }
  }

  // Pick the mask with the lowest penalty.
  int best = 0; long bestP = -1;
  for (int m = 0; m < 8; m++) {
    applyMask(q, m); formatBits(q, m);
    long p = penalty(q);
    if (bestP < 0 || p < bestP) { bestP = p; best = m; }
    applyMask(q, m);
  }
  applyMask(q, best); formatBits(q, best);
  return true;
}
