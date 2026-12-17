// ============================================================================
//  Clipgotchi — shared types
//  These live in a header because the Arduino IDE adds function declarations
//  to the top of the .ino, before any types defined there would exist.
// ============================================================================
#pragma once
#include <Arduino.h>

struct __attribute__((packed)) ClipHeader {
  char     magic[4];      // "TCLP"
  uint8_t  version;       // 1
  uint8_t  fps;
  uint16_t width, height; // 160 x 80
  uint32_t frames;
  uint32_t audioRate;     // usually 8000
  uint32_t audioBytes;    // unsigned 8-bit mono PCM, stored right after the header
  char     title[40];
  char     ref[40];       // what the clip is a reference to
  uint8_t  reserved[26];
};
static_assert(sizeof(ClipHeader) == 128, "header must be 128 bytes");

struct Clip { String path, file, title, ref; uint32_t mtime = 0; bool fav = false; };

enum Page : uint8_t { P_HOME, P_CLIPS, P_SETTINGS, P_WIFI, P_BTEST, P_BTRUN, P_SETUP };   // P_BT*: the battery test; P_SETUP: first-start setup

enum Btn : uint8_t { BN = 0, BUP, BDOWN, BBACK, BNEXT, BOK };
enum EvType : uint8_t { EV_NONE, EV_PRESS, EV_LONG, EV_REPEAT };
struct Ev { Btn b; EvType t; };

enum PlayRes { PR_EXIT, PR_NEXT, PR_SLEEP, PR_END };   // PR_END: played to the end
