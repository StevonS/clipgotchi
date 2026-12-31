// ============================================================================
//  Clipgotchi — a pocket pet that loves watching tiny clips
//  Seeed XIAO ESP32S3 + Adafruit 0.96" 160x80 TFT with microSD (3533)
//
//  Pages:   Home (pet) -> Clips list -> Player
//                      -> Settings -> WiFi upload
//  Clips:   /clips/*.tclp on the SD card (make them with tools/make_clip.py)
// ============================================================================
#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <Update.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include "ota_verify.h"
#include "usb_detect.h"          // usbHostConnected()
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <JPEGDEC.h>
#include <vector>
#include <algorithm>
#include <time.h>
#include "esp_timer.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "esp_ota_ops.h"
#include <sys/time.h>
#include "driver/rtc_io.h"
#include "driver/gpio.h"
#include "config.h"
#include "version.h"
#include "pet.h"
#include "qr.h"
#include "types.h"     // the sketch's own types, kept in a header so the Arduino IDE sees them first
#include "webpage.h"
#if BATTERY_TEST
#define BT_ON bt.on
#else
#define BT_ON false
#endif   // the upload page, kept out of the .ino so the IDE doesn't scan its JavaScript

// ---------------------------------------------------------------- colours ---
const uint16_t C_BG    = rgb(16, 19, 26);
const uint16_t C_PANEL = rgb(34, 40, 56);
const uint16_t C_TEXT  = rgb(240, 242, 248);
const uint16_t C_DIM   = rgb(130, 140, 160);
const uint16_t C_SEL   = rgb(61, 220, 151);
const uint16_t C_ACC   = rgb(255, 207, 90);
const uint16_t C_HEART = rgb(255, 77, 109);
const uint16_t C_BAD   = rgb(255, 90, 90);

// ---------------------------------------------------------------- objects ---
Adafruit_ST7735 tft(&SPI, PIN_TFT_CS, PIN_TFT_DC, -1);   // RST tied to switched 3V3
GFXcanvas16 cv(SCREEN_W, SCREEN_H);                      // everything draws here first
JPEGDEC jpeg;
Preferences prefs;
WebServer server(80);
DNSServer dns;
QRCode qrWifi, qrUrl;
uint32_t wifiShownAt = 0;

// --------------------------------------------------------------- settings ---
struct Settings {
  uint8_t quality  = 0;   // 0 colour, 1 greyscale, 2 mono
  uint8_t tint     = 0;   // 0 neutral, 1 pocket green, 2 amber
  uint8_t volume   = 6;   // 0..10
  uint8_t crush    = 0;   // 8-bit crunch on/off
  uint8_t beeps    = 1;
  uint8_t autoNext = 0;
  uint8_t sleepIdx = 1;
  uint8_t chr      = 0;   // which pet: index into PETS in pet.h
  // playback
  uint8_t order    = 0;   // 0 A-Z, 1 newest first, 2 shuffle
  uint8_t loopClip = 0;
  uint8_t showTitle = 1;
  uint8_t favOnly  = 0;   // random, auto-next and shuffle only pick starred clips
  uint8_t listView = 0;   // 0 list, 1 previews
  // pet
  uint8_t petOn    = 1;   // 0: a plain clip player
  uint8_t difficulty = 1; // 0 relaxed, 1 normal, 2 needy
  // screen and buttons
  uint8_t flip     = 1;   // rotate 180 degrees (on by default: how the case holds the screen)
  uint8_t lock     = 0;   // ignore buttons during playback until BACK is held
  uint8_t clock    = 1;   // 0 off, 1 12-hour, 2 24-hour (shown once a phone has set the time)
  // sound
  uint8_t maxVol   = 10;
  uint8_t wakeVol  = 0;   // 0: keep the last volume, 1..10: wake at this volume
  // battery
  uint8_t saver    = 1;   // below 20%: shorter sleep timer, half the frames
  uint8_t lowWarn  = 1;   // index into LOW_WARN_PCT
  int16_t tzMin    = 0;   // time zone, minutes east of UTC (set by the phone)
  String  petName  = "";  // shown on the home screen; empty = the character's name
  String  apPass   = AP_PASS;
  String  homeSsid = "";  // the owner's home WiFi, for online updates
  String  homePass = "";
  uint8_t setupDone = 0;  // 0: show the first-start setup (new player, or after Ship reset)
} S;
const char* const QUALITY_NAMES[] = { "Colour", "Greyscale", "Mono" };
const char* const TINT_NAMES[]    = { "Neutral", "Pocket", "Amber" };
const uint16_t    SLEEP_SECS[]    = { 30, 60, 120, 300 };
const char* const SLEEP_NAMES[]   = { "30 s", "1 min", "2 min", "5 min" };
const char* const ORDER_NAMES[]   = { "A-Z", "Newest", "Shuffle" };
const char* const VIEW_NAMES[]    = { "List", "Previews" };
const char* const DIFF_NAMES[]    = { "Relaxed", "Normal", "Needy" };
const uint16_t    DIFF_SECS[]     = { FUN_DECAY_S * 2, FUN_DECAY_S, FUN_DECAY_S / 2 };
const char* const CLOCK_NAMES[]   = { "Off", "12 h", "24 h" };
const uint8_t     LOW_WARN_PCT[]  = { 5, 10, 15, 20 };
const char* const LOW_WARN_NAMES[] = { "5%", "10%", "15%", "20%" };
// ---- Every function, declared up front ------------------------------------
// The Arduino IDE normally adds these itself, but it can miss some (it did for
// enterSleep and playClip), so they are all spelled out here. Default values
// for parameters live only in these declarations.
uint8_t limitVol(int v);
uint32_t petLevel();
uint8_t petTier();
static void audioTick(void*);
void audioBegin();
void audioStart(uint8_t* buf, uint32_t len, uint32_t rate);
void audioStop();
void beep(uint16_t freq, uint16_t ms);
void chirpClick();
void chirpSelect();
void chirpBack();
void chirpPet();
void chirpLevel();
void chirpSleep();
Btn readLadder();
Btn rawBtn();
Ev pollButtons();
int battPct(int mv);
void updateBattery();
bool onUsbOnly();
void loadState();
void saveState();
void petDecay();
Mood petMood();
String readFixed(const char* src, size_t n);
void scanClips();
void loadFavs();
void saveFavs();
int favCount();
void sortClips();
bool pickable(int i);
int randomClip(int notThis = -1);
int shuffleNext(int cur);
int nextClip(int cur);
bool clockSet();
String clockText();
void setClock(uint32_t epoch, int tz);
bool saverOn();
void push();
void text(int x, int y, const String& s, uint16_t col);
void chargeDetect(int comp, bool steady);
bool charging();
bool chargedFull();
void drawBolt(int x, int y, uint16_t c);
int batteryIcon(int x, int y);
String battText();
const char* onOff(uint8_t v);
bool wakeOnLadder();
int wakePin();
void waitButtonsUp();
void deepSleep();
void drawBattery();
void statusBar(const String& title);
void homeBar(const String& name);
String petTitle();
void drawStar(int x, int y, uint16_t col);
void showMessage(const String& a, const String& b, Mood m, uint16_t ms);
String bubbleText();
void drawHomePlain();
void drawHome();
uint32_t seekPreviewFrame(File& f, const ClipHeader& h);
bool decodePreview(int idx);
void drawClipPreview();
void drawClips();
String setValue(int i);
void drawSettings();
void applyRotation();
void changeSetting(int i);
void soundTest();
bool petRowOk(const String& r);
uint16_t hexColour(const String& h);
String applyCustomPet(const String& txt);
void loadCustomPet();
String htmlEsc(const String& s);
bool safeName(String n, String& out);
String jsonEsc(const String& s);
String jsonList(const char* const* a, int n);
void handleRoot();
void handleState();
uint8_t argU8(const char* k, uint8_t cur, uint8_t maxV);
void handleSettings();
void handleTime();
void handleThumb();
void handleFav();
void handleWifiPass();
void handleErase();
void handleBattLogs();
bool battLogName(String& out);
void handleBattLog();
void handleBattLogDelete();
void handleScan();
void handleHomeWifi();
void handleHomeWifiForget();
void handleResetSettings();
void handlePetSave();
void handlePetDelete();
void handleSound();
void handleFinish();
void handleUpload();
void drawUpdateScreen(int pct, const String& line);
void fwFail(const String& why);
void fwScan(const uint8_t* b, size_t n);
void handleUpdateUpload();
void handleUpdateDone();
void uploadDone();
void handleDelete();
void handleCaptive();
String wifiEscape(const String& s);
void wifiStart();
void wifiStop();
int drawQR(const QRCode& q, int x, int y, int scale);
void drawWifi();
String btElapsed(uint32_t ms);
void btWriteRow();
bool btStart(uint8_t mode);
bool btTick();
void btFinish(const char* why);
void drawBtMenu();
void drawBtRun();
void btPlayLoop();
bool otaConfigured();
void otaScreen(const String& a, const String& b, const String& foot = "");
void otaSay(const String& a, const String& b, Mood m);
String manifestField(const String& j, const char* key);
bool homeConnect();
void homeDisconnect();
bool httpGet(HTTPClient& http, WiFiClientSecure& c, const String& url);
String otaInstall(const String& url, uint32_t size, const String& sha, const String& ver);
void onlineUpdate();
void setupBar();
void drawSetup();
void finishSetup();
void setupInput(Ev e);
int jpegDrawCb(JPEGDRAW* d);
void buildPalette();
void applyQuality();
void drawPlayerOverlay(const Clip& c, uint32_t startedAt, uint32_t volUntil, bool paused);
PlayRes playClip(int idx, bool reward = true);
void playFrom(int idx, Page backTo);
void enterSleep();

uint8_t limitVol(int v) { return v < 0 ? 0 : (v > S.maxVol ? S.maxVol : v); }

// -------------------------------------------------------------------- pet ---
struct Pet {
  uint32_t xp = 0;
  uint8_t  fun = 70;
  uint32_t lastTick = 0;
  uint32_t watched = 0;
} pet;
uint32_t petHappyUntil = 0, lastPetAt = 0, lastDecayCheck = 0;

uint32_t petLevel() { return 1 + pet.xp / XP_PER_LEVEL; }
uint8_t  petTier()  { uint32_t l = petLevel(); return l >= 10 ? 2 : (l >= 5 ? 1 : 0); }

// ------------------------------------------------------------------ clips ---


std::vector<Clip> clips;
uint8_t* jpgBuf = nullptr;     // one JPEG frame read from the SD card
size_t jpgMax = 0;
bool sdOk = false;
String sdFreeText = "";

// ------------------------------------------------------------------ pages ---
Page page = P_HOME;
int clipSel = 0, clipTop = 0, setSel = 0, setTop = 0;
bool statsView = false;
uint32_t resetArmedUntil = 0;
int resetWhich = -1;           // which reset row is waiting for its second OK

// ================================================================ audio ======
// Samples are played by a 8 kHz esp_timer callback that sets the PWM duty.
// The callback also acts as the playback clock that video frames sync to.
uint8_t* volatile aBuf = nullptr;
volatile uint32_t aLen = 0, aPos = 0;
volatile bool aRun = false, aPaused = false, aCrush = false;
volatile uint8_t aVol = 6, aLast = 128;
esp_timer_handle_t aTimer = nullptr;

static void audioTick(void*) {
  if (!aRun || aPaused) return;
  uint32_t p = aPos;
  if (p < aLen && aBuf) {
    uint8_t s = aBuf[p];
    if (aCrush) { if (p & 1) s = aLast; else { s &= 0xF0; aLast = s; } }
    ledcWrite(PIN_SPK, (uint32_t)s * aVol / 10);   // lower volume = lower DC too
  } else {
    ledcWrite(PIN_SPK, 0);                          // silence draws no current
  }
  aPos = p + 1;
}

void audioBegin() {
  ledcAttach(PIN_SPK, PWM_HZ, 8);
  ledcWrite(PIN_SPK, 0);
  esp_timer_create_args_t a = {};
  a.callback = &audioTick;
  a.name = "audio";
  esp_timer_create(&a, &aTimer);
}

void audioStart(uint8_t* buf, uint32_t len, uint32_t rate) {
  esp_timer_stop(aTimer);
  aBuf = buf; aLen = len; aPos = 0;
  aPaused = false; aVol = S.volume; aCrush = S.crush; aRun = true;
  esp_timer_start_periodic(aTimer, 1000000UL / rate);
}

void audioStop() {
  aRun = false;
  esp_timer_stop(aTimer);
  ledcWrite(PIN_SPK, 0);
  aBuf = nullptr; aLen = 0;
}

void beep(uint16_t freq, uint16_t ms) {
  if (!S.beeps || S.volume == 0 || aRun) return;
  ledcChangeFrequency(PIN_SPK, freq, 8);
  ledcWrite(PIN_SPK, 8 + S.volume * (BEEP_DUTY_MAX - 8) / 10);
  delay(ms);
  ledcWrite(PIN_SPK, 0);
  ledcChangeFrequency(PIN_SPK, PWM_HZ, 8);
}
void chirpClick()  { beep(2400, 10); }
void chirpSelect() { beep(1800, 22); beep(2700, 28); }
void chirpBack()   { beep(1600, 22); beep(1100, 28); }
void chirpPet()    { beep(1500, 30); beep(2000, 30); beep(2600, 45); }
void chirpLevel()  { beep(1046, 70); beep(1318, 70); beep(1568, 70); beep(2093, 140); }
void chirpSleep()  { beep(1200, 60); beep(900, 60); beep(600, 90); }

// ============================================================== buttons ======

Btn readLadder() {
#if !HAS_BUTTON_LADDER
  return BN;                                         // not wired yet: ignore the floating pin
#endif
  int mv = analogReadMilliVolts(PIN_LADDER);
  int step = mv < LADDER_STEP0_MAX ? 0 : mv < LADDER_STEP1_MAX ? 1 : mv < LADDER_STEP2_MAX ? 2 : mv < LADDER_STEP3_MAX ? 3 : -1;
  static const Btn STEP_BTN[4] = { LADDER_STEP_0, LADDER_STEP_1, LADDER_STEP_2, LADDER_STEP_3 };
#if DEBUG_LADDER
  static int lastStep = -2; static uint32_t t = 0;
  if (step != lastStep && millis() - t > 40) {             // print only when it changes
    static const char* const NAMES[] = { "none", "VOL+", "VOL-", "BACK", "NEXT", "OK" };
    t = millis(); lastStep = step;
    if (step < 0) Serial.printf("ladder %4d mV  released\n", mv);
    else Serial.printf("ladder %4d mV  step %d -> %s\n", mv, step, NAMES[STEP_BTN[step]]);
  }
#endif
  return step < 0 ? BN : STEP_BTN[step];
}
Btn rawBtn() { return digitalRead(PIN_OK) == LOW ? DIRECT_BUTTON : readLadder(); }

// Which pin wakes the player: the one OK is on. On the ladder, OK pulls D0 to about
// 0.6 V, which the sleeping chip sees as "low". So does the button wired straight to
// GND, so setup() checks which one it was and goes back to sleep if it wasn't OK.
bool wakeOnLadder() {
  static_assert(DIRECT_BUTTON == BOK || !HAS_BUTTON_LADDER || LADDER_STEP_0 == BOK || LADDER_STEP_1 == BOK,
                "OK must be on D1, or on ladder step 0 or 1, so it can wake the player");
  return HAS_BUTTON_LADDER && DIRECT_BUTTON != BOK;
}
int wakePin() { return wakeOnLadder() ? PIN_LADDER : PIN_OK; }
// Wait until every button has been up for 60 ms.
void waitButtonsUp() {
  uint32_t t = millis();
  while (millis() - t < 60) { if (rawBtn() != BN) t = millis(); delay(5); }
}

Btn stableB = BN, lastRaw = BN;
uint32_t rawSince = 0, pressAt = 0, lastRep = 0, lastInput = 0;
bool longFired = false;

// OK, BACK and NEXT fire on release, so holding them can mean something else
// (OK: sleep; BACK: unlock; NEXT: star a clip). VOL+/VOL- fire on press and repeat.
Ev pollButtons() {
  uint32_t now = millis();
#if SERIAL_CONTROLS
  // Type into Serial Monitor to press buttons that aren't wired yet.
  while (Serial.available()) {
    char c = Serial.read();
    Btn b = BN; EvType t = EV_PRESS;
    switch (c) {
      case 'w': b = BUP; break;   case 's': b = BDOWN; break;
      case 'a': b = BBACK; break; case 'd': b = BNEXT; break;
      case 'e': case ' ': b = BOK; break;
      case 'l': b = BOK; t = EV_LONG; break;
      case 'A': b = BBACK; t = EV_LONG; break;
      case 'D': b = BNEXT; t = EV_LONG; break;
      case '?': Serial.println("w=VOL+/up  s=VOL-/down  a=BACK  d=NEXT  e=OK  l=hold OK (sleep)  A=hold BACK  D=hold NEXT"); break;
    }
    if (b != BN) { lastInput = now; Serial.printf("[serial] %c\n", c); return { b, t }; }
  }
#endif
  Btn r = rawBtn();
  if (r != lastRaw) { lastRaw = r; rawSince = now; }
  if (now - rawSince < 25) return { BN, EV_NONE };
  if (r != stableB) {
    Btn prev = stableB; stableB = r;
    if (r != BN) {
      pressAt = lastRep = lastInput = now; longFired = false;
      if (r == BUP || r == BDOWN) return { r, EV_PRESS };
    } else if ((prev == BOK || prev == BBACK || prev == BNEXT) && !longFired) {
      lastInput = now; return { prev, EV_PRESS };
    }
    return { BN, EV_NONE };
  }
  if (stableB == BOK && !longFired && now - pressAt > 1200) { longFired = true; return { BOK, EV_LONG }; }
  if ((stableB == BBACK || stableB == BNEXT) && !longFired && now - pressAt > 800) { longFired = true; return { stableB, EV_LONG }; }
  if ((stableB == BUP || stableB == BDOWN) && now - pressAt > 450 && now - lastRep > 120) {
    lastRep = lastInput = now; return { stableB, EV_REPEAT };
  }
  return { BN, EV_NONE };
}

// ============================================================== battery ======
int bMv = 0, bPct = 0, lowCount = 0, bRawMv = 0;   // bRawMv: the last uncorrected reading
uint32_t lastBatt = 0;

int battPct(int mv) {
  static const int T[][2] = { {4200,100},{4100,90},{4000,80},{3920,70},{3850,60},{3800,50},
                              {3750,40},{3700,30},{3650,20},{3550,10},{3450,5},{3300,0} };
  if (mv >= 4200) return 100;
  for (int i = 1; i < 12; i++)
    if (mv >= T[i][0])
      return T[i][1] + (mv - T[i][0]) * (T[i-1][1] - T[i][1]) / (T[i-1][0] - T[i][0]);
  return 0;
}
// Phone-style battery percentage:
//  - the reading is smoothed (about 30 s), and the dip caused by playback or WiFi
//    is added back, so busy moments don't make it jump;
//  - while you use it, it only ever goes down, 1% at a time, and only once a drop
//    has lasted (quickly when idle, more slowly while a clip plays or WiFi is on);
//  - it goes up when you wake it after charging asleep, or slowly while it sits
//    idle on USB;
//  - the values are kept through deep sleep (RTC memory), so waking doesn't jump.
extern bool wifiOn;
RTC_DATA_ATTR float rtcFiltMv = 0;     // survive deep sleep; reset when switched off
RTC_DATA_ATTR int   rtcShownPct = -1;
int downCount = 0, upCount = 0, quietReadings = 0;
uint8_t lastBusy = 0xFF;
bool firstReading = true;

// ---- Charging, worked out ----------------------------------------------------
// The XIAO doesn't wire USB power or the charger's status to a pin we can read,
// so this is inferred:
//  - plugged into a computer: the S3's own USB says so straight away;
//  - plug in / unplug: the voltage jumps by CHG_STEP_MV between readings;
//  - charging: the voltage climbs over a 2-minute window (on battery alone a
//    running player's voltage never rises);
//  - full: CHG_FULL_MV or more and holding steady for 2 minutes while charging;
//    it then stays "full" until the voltage clearly changes (unplugging a full
//    player is only noticed once it has drained a little).
// A wall charger takes a minute or two to be noticed. Readings taken while
// playback or WiFi start or stop are ignored, because their load moves the voltage too.
enum ChargeState : uint8_t { CH_NONE, CH_CHARGING, CH_FULL };
ChargeState chargeState = CH_NONE;
bool usbData = false;
int chgHist[24], chgN = 0, chgI = 0, lastComp = 0;


void chargeDetect(int comp, bool steady) {
  usbData = usbHostConnected();
  static int flat = 0;
  if (!steady) { chgN = 0; chgI = 0; lastComp = comp; flat = 0; return; }   // load just changed: start over
  int step = lastComp ? comp - lastComp : 0;
  lastComp = comp;
  chgHist[chgI] = comp; chgI = (chgI + 1) % 24; if (chgN < 24) chgN++;
  // Trend: the newest 30 s against the oldest 30 s of the last 2 minutes, averaged so noise can't flip it.
  int slope = 0;
  if (chgN == 24) {
    long newest = 0, oldest = 0;
    for (int k = 0; k < 6; k++) { newest += chgHist[(chgI + 23 - k) % 24]; oldest += chgHist[(chgI + k) % 24]; }
    slope = (int)((newest - oldest) / 6);
  }
  ChargeState was = chargeState;
  switch (chargeState) {
    case CH_NONE:
      if (step >= CHG_STEP_MV || (chgN == 24 && slope >= 8)) chargeState = CH_CHARGING;
      break;
    case CH_CHARGING:
      if (!usbData && (step <= -CHG_STEP_MV || (chgN == 24 && slope <= -8))) { chargeState = CH_NONE; break; }
      flat = (comp >= CHG_FULL_MV && chgN == 24 && abs(slope) <= 4) ? flat + 1 : 0;
      if (flat >= 24) chargeState = CH_FULL;                     // 2 minutes at the top, not climbing
      break;
    case CH_FULL:                                                 // sticks until something clearly changes
      if (step >= CHG_STEP_MV) chargeState = CH_CHARGING;         // the charger topped up again
      else if (!usbData && comp < CHG_FULL_MV - 60) chargeState = CH_NONE;   // drained well below full: unplugged
      break;
  }
  if (usbData && chargeState == CH_NONE) chargeState = comp >= CHG_FULL_MV ? CH_FULL : CH_CHARGING;
  if (chargeState != CH_CHARGING) flat = 0;
  if (chargeState != was) Serial.printf("Battery: %s (%d mV)\n", chargeState == CH_CHARGING ? "charging" : chargeState == CH_FULL ? "plugged in, full" : "on battery", comp);
}
bool charging() { return chargeState == CH_CHARGING; }
bool chargedFull() { return chargeState == CH_FULL; }

void updateBattery() {
  lastBatt = millis();
#if !HAS_BATTERY_SENSE
  bMv = 0; bPct = 100; lowCount = 0;                 // no divider wired: treat as USB power
  return;
#endif
  uint32_t s = 0;
  for (int i = 0; i < 16; i++) s += analogReadMilliVolts(PIN_BATT);
  int raw = (int)(s / 16 * BATT_DIVIDER);
  bRawMv = raw;
  if (raw < NO_BATT_MV) {                            // no battery: running from USB
    bMv = raw; bPct = 0; lowCount = 0; rtcFiltMv = 0; rtcShownPct = -1;
    return;
  }
  uint8_t busyNow = (aRun ? 1 : 0) | (wifiOn ? 2 : 0);
  quietReadings = busyNow != lastBusy ? 0 : quietReadings + 1;
  lastBusy = busyNow;
  int comp = raw + (aRun ? SAG_PLAYBACK_MV : 0) + (wifiOn ? SAG_WIFI_MV : 0);
  chargeDetect(comp, quietReadings > 0);
  if (charging()) comp -= CHG_RISE_MV;               // the charger lifts the reading; take that back off

  if (rtcFiltMv < NO_BATT_MV) rtcFiltMv = comp;                       // very first reading
  else if (firstReading && comp > rtcFiltMv + 60) {                    // charged while asleep
    rtcFiltMv = comp; rtcShownPct = battPct(comp);
  } else rtcFiltMv += (comp - rtcFiltMv) * 0.15f;
  firstReading = false;
  bMv = (int)rtcFiltMv;

  int target = battPct(bMv);
  if (rtcShownPct < 0) rtcShownPct = target;
  else if (chargeState != CH_NONE) {                 // on a charger: climb smoothly, never drop
    static int chargeTicks = 0;
    int goal = chargedFull() ? 100 : min(target, 99);
    if (goal > rtcShownPct && ++chargeTicks >= (chargedFull() ? 1 : 6)) { rtcShownPct++; chargeTicks = 0; }
    downCount = upCount = 0;
  } else {
    bool settled = quietReadings >= 24 && !busyNow;                    // 2 quiet minutes
    int gap = rtcShownPct - target;
    downCount = gap >= 2 ? downCount + 1 : 0;
    if (downCount >= (settled ? 3 : (gap >= 6 ? 6 : 24))) { rtcShownPct--; downCount = 0; }
    upCount = (target >= rtcShownPct + 3 && settled && quietReadings >= 36) ? upCount + 1 : 0;
    if (upCount >= 12 && rtcShownPct < 100) { rtcShownPct++; upCount = 0; }   // charging on USB
  }
  bPct = rtcShownPct;
  if (bMv < LOW_BATT_MV && chargeState == CH_NONE) lowCount++; else lowCount = 0;
}
bool onUsbOnly() { return bMv < NO_BATT_MV; }

// =============================================================== storage =====
void loadState() {
  prefs.begin("clipg", true);
  S.quality  = prefs.getUChar("q", 0);    S.tint   = prefs.getUChar("t", 0);
  S.volume   = prefs.getUChar("v", 6);    S.crush  = prefs.getUChar("c", 0);
  S.beeps    = prefs.getUChar("b", 1);    S.autoNext = prefs.getUChar("a", 0);
  S.sleepIdx = prefs.getUChar("s", 1);
  S.chr      = prefs.getUChar("ch", 0);
  S.order    = prefs.getUChar("o", 0);    S.loopClip = prefs.getUChar("lp", 0);
  S.showTitle = prefs.getUChar("ti", 1);  S.favOnly = prefs.getUChar("fo", 0);
  S.listView = prefs.getUChar("lv", 0);   S.petOn  = prefs.getUChar("po", 1);
  S.difficulty = prefs.getUChar("df", 1); S.flip   = prefs.getUChar("fl2", 1);
  S.lock     = prefs.getUChar("lk", 0);   S.clock  = prefs.getUChar("ck", 1);
  S.maxVol   = prefs.getUChar("mv", 10);  S.wakeVol = prefs.getUChar("wv", 0);
  S.saver    = prefs.getUChar("sv", 1);   S.lowWarn = prefs.getUChar("lw", 1);
  S.tzMin    = prefs.getShort("tz", 0);
  S.petName  = prefs.getString("pn", "");
  S.apPass   = prefs.getString("ap", AP_PASS);
  S.homeSsid = prefs.getString("hs", "");
  S.homePass = prefs.getString("hp", "");
  S.setupDone = prefs.getUChar("su", 0);
  pet.xp = prefs.getUInt("xp", 0);        pet.fun = prefs.getUChar("fun", 70);
  pet.lastTick = prefs.getUInt("tick", 0); pet.watched = prefs.getUInt("w", 0);
  prefs.end();
  if (S.quality > 2) S.quality = 0;
  if (S.tint > 2) S.tint = 0;
  if (S.volume > 10) S.volume = 6;
  if (S.sleepIdx > 3) S.sleepIdx = 1;
  if (S.order > 2) S.order = 0;
  if (S.listView > 1) S.listView = 0;
  if (S.difficulty > 2) S.difficulty = 1;
  if (S.clock > 2) S.clock = 1;
  if (S.maxVol < 1 || S.maxVol > 10) S.maxVol = 10;
  if (S.wakeVol > 10) S.wakeVol = 0;
  if (S.lowWarn > 3) S.lowWarn = 1;
  if (S.apPass.length() < 8 || S.apPass.length() > 32) S.apPass = AP_PASS;
  S.volume = limitVol(S.volume);
  if (S.chr > PET_COUNT) S.chr = 0;    // PET_COUNT itself is the custom pet, checked once the SD card is up
  g_petChar = S.chr;
}
void saveState() {
  prefs.begin("clipg", false);
  prefs.putUChar("q", S.quality);   prefs.putUChar("t", S.tint);
  prefs.putUChar("v", S.volume);    prefs.putUChar("c", S.crush);
  prefs.putUChar("b", S.beeps);     prefs.putUChar("a", S.autoNext);
  prefs.putUChar("s", S.sleepIdx);
  prefs.putUChar("ch", S.chr);
  prefs.putUChar("o", S.order);     prefs.putUChar("lp", S.loopClip);
  prefs.putUChar("ti", S.showTitle); prefs.putUChar("fo", S.favOnly);
  prefs.putUChar("lv", S.listView); prefs.putUChar("po", S.petOn);
  prefs.putUChar("df", S.difficulty); prefs.putUChar("fl2", S.flip);
  prefs.putUChar("lk", S.lock);     prefs.putUChar("ck", S.clock);
  prefs.putUChar("mv", S.maxVol);   prefs.putUChar("wv", S.wakeVol);
  prefs.putUChar("sv", S.saver);    prefs.putUChar("lw", S.lowWarn);
  prefs.putShort("tz", S.tzMin);
  prefs.putString("pn", S.petName);
  prefs.putString("ap", S.apPass);
  prefs.putString("hs", S.homeSsid);
  prefs.putString("hp", S.homePass);
  prefs.putUChar("su", S.setupDone);
  prefs.putUInt("xp", pet.xp);      prefs.putUChar("fun", pet.fun);
  prefs.putUInt("tick", pet.lastTick); prefs.putUInt("w", pet.watched);
  prefs.end();
}

// The RTC clock keeps running in deep sleep (not when switched off),
// so fun drains while the pet sleeps but not while it is powered down.
void petDecay() {
  uint32_t now = (uint32_t)time(nullptr);
  if (pet.lastTick == 0 || now < pet.lastTick) { pet.lastTick = now; return; }
  if (!S.petOn) { pet.lastTick = now; return; }      // pet switched off: its clock stands still
  uint32_t per = DIFF_SECS[S.difficulty];
  uint32_t steps = (now - pet.lastTick) / per;
  if (steps) {
    pet.fun = steps >= pet.fun ? 0 : pet.fun - steps;
    pet.lastTick += steps * per;
  }
}
Mood petMood() {
  if (petHappyUntil > millis()) return MOOD_HAPPY;
  if (!onUsbOnly() && bPct < 10) return MOOD_SLEEP;
  if (pet.fun >= 70) return MOOD_HAPPY;
  if (pet.fun >= 30) return MOOD_OK;
  return MOOD_SAD;
}

String readFixed(const char* src, size_t n) {
  char t[41]; size_t m = n < 40 ? n : 40;
  memcpy(t, src, m); t[m] = 0;
  return String(t);
}

void scanClips() {
  clips.clear();
  sdFreeText = "";
  if (!sdOk) return;
  File dir = SD.open("/clips");
  if (!dir) { SD.mkdir("/clips"); return; }
  File f = dir.openNextFile();
  while (f) {
    String n = f.name();
    int slash = n.lastIndexOf('/');
    if (slash >= 0) n = n.substring(slash + 1);
    if (!f.isDirectory() && !n.startsWith(".") && n.endsWith(".tclp")) {
      ClipHeader h;
      if (f.read((uint8_t*)&h, sizeof h) == sizeof h && memcmp(h.magic, "TCLP", 4) == 0) {
        Clip c;
        c.path = "/clips/" + n;
        c.file = n;
        c.mtime = (uint32_t)f.getLastWrite();
        c.title = readFixed(h.title, 40);
        c.ref = readFixed(h.ref, 40);
        if (c.title.length() == 0) c.title = n.substring(0, n.length() - 5);
        clips.push_back(c);
      }
    }
    f.close();
    f = dir.openNextFile();
  }
  dir.close();
  loadFavs();
  sortClips();
}

// ---- Favourites: /favs.txt, one file name per line --------------------------
const char* const FAV_FILE = "/favs.txt";
void loadFavs() {
  if (!sdOk || !SD.exists(FAV_FILE)) return;
  File f = SD.open(FAV_FILE);
  if (!f) return;
  while (f.available()) {
    String n = f.readStringUntil('\n'); n.trim();
    for (Clip& c : clips) if (c.file == n) c.fav = true;
  }
  f.close();
}
void saveFavs() {
  if (!sdOk) return;
  File f = SD.open(FAV_FILE, FILE_WRITE);
  if (!f) return;
  for (const Clip& c : clips) if (c.fav) f.println(c.file);
  f.close();
}
int favCount() { int n = 0; for (const Clip& c : clips) n += c.fav; return n; }

// A-Z, or newest first (by the file's date; uploads are dated by the phone's clock).
void sortClips() {
  String keep = (clipSel >= 0 && clipSel < (int)clips.size()) ? clips[clipSel].file : String("");
  std::sort(clips.begin(), clips.end(), [](const Clip& a, const Clip& b) {
    if (S.order == 1 && a.mtime != b.mtime) return a.mtime > b.mtime;
    return strcasecmp(a.title.c_str(), b.title.c_str()) < 0;
  });
  clipSel = 0;
  for (int i = 0; i < (int)clips.size(); i++) if (clips[i].file == keep) clipSel = i;
}

// Which clips random, auto-next and shuffle may pick: the starred ones if
// "Favourites only" is on and there are any, otherwise all of them.
bool pickable(int i) { return !S.favOnly || favCount() == 0 || clips[i].fav; }

std::vector<int> shuffleBag;
int randomClip(int notThis) {
  std::vector<int> c;
  for (int i = 0; i < (int)clips.size(); i++) if (pickable(i) && i != notThis) c.push_back(i);
  if (c.empty()) return clips.empty() ? -1 : (notThis >= 0 ? notThis : 0);
  return c[random(c.size())];
}
// Shuffle plays every clip once in a random order before repeating any.
int shuffleNext(int cur) {
  if (shuffleBag.empty()) {
    for (int i = 0; i < (int)clips.size(); i++) if (pickable(i) && i != cur) shuffleBag.push_back(i);
    for (int i = shuffleBag.size() - 1; i > 0; i--) std::swap(shuffleBag[i], shuffleBag[random(i + 1)]);
    if (shuffleBag.empty()) return cur;
  }
  int n = shuffleBag.back(); shuffleBag.pop_back();
  return n < (int)clips.size() ? n : 0;
}
int nextClip(int cur) {
  int n = clips.size();
  if (n == 0) return -1;
  if (S.order == 2) return shuffleNext(cur);
  for (int k = 1; k <= n; k++) { int i = (cur + k) % n; if (pickable(i)) return i; }
  return (cur + 1) % n;
}

// ================================================================ clock ======
// The phone sets the time whenever the WiFi page opens. The ESP32 keeps it
// through deep sleep (its sleep clock can drift a few minutes a day), but not
// when switched off.
bool clockSet() { return time(nullptr) > 1700000000; }
String clockText() {
  if (!clockSet() || S.clock == 0) return "";
  time_t t = time(nullptr) + S.tzMin * 60;
  struct tm tmv; gmtime_r(&t, &tmv);
  char b[10];
  if (S.clock == 2) snprintf(b, sizeof b, "%02d:%02d", tmv.tm_hour, tmv.tm_min);
  else snprintf(b, sizeof b, "%d:%02d%s", tmv.tm_hour % 12 ? tmv.tm_hour % 12 : 12, tmv.tm_min, tmv.tm_hour < 12 ? "am" : "pm");
  return b;
}
// Setting the clock moves time() a long way; move the pet's reference with it so
// the jump doesn't count as hours of neglect.
void setClock(uint32_t epoch, int tz) {
  uint32_t before = (uint32_t)time(nullptr);
  struct timeval tv = { (time_t)epoch, 0 };
  settimeofday(&tv, nullptr);
  if (pet.lastTick) pet.lastTick += epoch - before;
  S.tzMin = tz;
  saveState();
}

bool saverOn() { return S.saver && !onUsbOnly() && chargeState == CH_NONE && bPct < 20; }

// ============================================================== drawing ======
// Sends the finished picture to the screen, but only if it changed since the last
// one. The pages redraw about 40 times a second; sending every copy wasted battery
// and put a steady ripple on the screen's power.
bool pushAlways = true;                                // set when the screen was reset or rotated
void push() {
  static uint16_t* last = (uint16_t*)ps_malloc(SCREEN_W * SCREEN_H * 2);   // none: always send
  const size_t bytes = SCREEN_W * SCREEN_H * 2;
  if (last) {
    if (!pushAlways && memcmp(last, cv.getBuffer(), bytes) == 0) return;
    memcpy(last, cv.getBuffer(), bytes);
  }
  pushAlways = false;
  tft.startWrite();
  tft.setAddrWindow(0, 0, SCREEN_W, SCREEN_H);
  tft.writePixels(cv.getBuffer(), SCREEN_W * SCREEN_H, true, false);
  tft.endWrite();
}

void text(int x, int y, const String& s, uint16_t col) {
  cv.setTextColor(col); cv.setCursor(x, y); cv.print(s);
}

void drawBolt(int x, int y, uint16_t c) {           // 5x8 lightning bolt
  static const char* R[8] = { "..XX.", ".XX..", "XX...", "XXXX.", ".XXXX", "..XX.", ".XX..", "XX..." };
  for (int r = 0; r < 8; r++) for (int i = 0; i < 5; i++) if (R[r][i] == 'X') cv.drawPixel(x + i, y + r, c);
}
// The battery icon at x (12-wide fill), with a bolt while charging. Returns the left edge used.
int batteryIcon(int x, int y) {
  uint16_t col = chargeState != CH_NONE ? C_SEL : bPct < 20 ? C_BAD : C_SEL;
  cv.drawRect(x, y, 14, 7, C_DIM);
  cv.fillRect(x + 14, y + 2, 2, 3, C_DIM);
  cv.fillRect(x + 1, y + 1, bPct * 12 / 100, 5, col);
  if (charging()) { drawBolt(x - 7, y - 1, C_ACC); return x - 7; }
  return x;
}
String battText() { return chargedFull() ? String("Full") : String(bPct) + "%"; }
void drawBattery() {
  if (onUsbOnly()) { text(130, 1, "USB", C_DIM); return; }
  int left = batteryIcon(141, 2);
  String p = battText();
  text(left - 3 - p.length() * 6, 1, p, chargeState != CH_NONE ? C_ACC : C_DIM);
}

void statusBar(const String& title) {
  cv.fillRect(0, 0, SCREEN_W, 10, C_PANEL);
  text(3, 1, title, C_TEXT);
  drawBattery();
}
// Home's bar: the name, then the clock in place of the battery %.
void homeBar(const String& name) {
  String clk = clockText();
  if (!clk.length()) { statusBar(name); return; }
  cv.fillRect(0, 0, SCREEN_W, 10, C_PANEL);
  text(3, 1, name.length() > 12 ? name.substring(0, 12) : name, C_TEXT);
  text((charging() ? 131 : 138) - clk.length() * 6, 1, clk, C_ACC);
  if (onUsbOnly()) { text(141, 1, "~", C_DIM); return; }
  batteryIcon(141, 2);
}
String petTitle() { return S.petName.length() ? S.petName : String(petDef(g_petChar).name); }

void drawStar(int x, int y, uint16_t col) {          // 5x5
  static const char* R[5] = { "..X..", ".XXX.", "XXXXX", ".XXX.", ".X.X." };
  for (int r = 0; r < 5; r++) for (int c = 0; c < 5; c++) if (R[r][c] == 'X') cv.drawPixel(x + c, y + r, col);
}

void showMessage(const String& a, const String& b, Mood m, uint16_t ms) {
  cv.fillScreen(C_BG);
  int x = 62;
  if (S.petOn) drawPet(cv, 8, 16, 3, m, false, petTier());
  else x = (SCREEN_W - (int)max(a.length(), b.length()) * 6) / 2;
  text(x, 28, a, C_TEXT);
  text(x, 42, b, C_DIM);
  push();
  delay(ms);
}

// ---- Home ------------------------------------------------------------------
String bubbleText() {
  uint32_t now = millis();
  if (petHappyUntil > now) return "Hehe!";
  if (!sdOk) return "No SD card!";
  if (clips.empty()) return "Feed me clips!";
  if (!onUsbOnly() && bPct < 10) return "So sleepy...";
  if (pet.fun < 30) return "I'm bored...";
  if (pet.fun < 70) return "Clip time?";
  return (now / 6000) % 2 ? "Best day ever!" : "Another one?";
}

// Home without a pet: a plain player screen.
void drawHomePlain() {
  uint32_t t = millis();
  cv.fillScreen(C_BG);
  statusBar(S.petName.length() ? S.petName : String("Clipgotchi"));
  String clk = clockText();
  cv.setTextSize(clk.length() > 5 ? 3 : 4);
  if (clk.length()) {
    int sz = clk.length() > 5 ? 3 : 4;
    text((SCREEN_W - clk.length() * 6 * sz) / 2, 18, clk, C_TEXT);
  } else {
    cv.setTextSize(2);
    String n = String(clips.size()) + (clips.size() == 1 ? " clip" : " clips");
    text((SCREEN_W - n.length() * 12) / 2, 26, n, C_TEXT);
  }
  cv.setTextSize(1);
  String sub = clk.length() ? String(clips.size()) + " clips" + (favCount() ? ", " + String(favCount()) + " starred" : "")
                            : (sdOk ? String("Ready") : String("No SD card"));
  text((SCREEN_W - sub.length() * 6) / 2, 52, sub, C_DIM);
  text(3, 71, (t / 3500) % 2 ? "VOL- surprise" : "OK clips  NEXT settings", C_DIM);
  push();
}

void drawHome() {
  if (!S.petOn) { drawHomePlain(); return; }
  uint32_t t = millis();
  cv.fillScreen(C_BG);
  homeBar(petTitle());
  int bob = (t / 500) % 2;
  bool blink = (t % 4200) < 140;
  drawPet(cv, 6, 18 + bob, 3, petMood(), blink, petTier());
  if (petHappyUntil > t) {                          // floating heart when petted
    int rise = (1500 - (int)(petHappyUntil - t)) / 80;
    drawHeart(cv, 46, 22 - rise, C_HEART);
  }
  int x = 62;
  if (statsView) {
    text(x, 14, "Lv " + String(petLevel()) + "  XP " + String(pet.xp), C_TEXT);
    text(x, 26, "Watched " + String(pet.watched), C_TEXT);
    text(x, 38, "Clips " + String(clips.size()), C_TEXT);
    text(x, 50, onUsbOnly() ? String("On USB") : battText() + "  " + String(bMv / 1000.0f, 2) + " V" + (charging() ? " chg" : saverOn() ? " S" : ""), C_DIM);
  } else {
    text(x, 14, "Lv " + String(petLevel()), C_ACC);
    for (int i = 0; i < 5; i++)
      drawHeart(cv, x + i * 9, 26, pet.fun > i * 20 ? C_HEART : C_PANEL);
    cv.drawRect(x, 36, 94, 5, C_PANEL);
    cv.fillRect(x + 1, 37, (pet.xp % XP_PER_LEVEL) * 92 / XP_PER_LEVEL, 3, C_SEL);
    cv.fillRoundRect(x - 2, 45, 98, 13, 3, C_PANEL);
    text(x + 2, 48, bubbleText(), C_TEXT);
  }
  cv.fillRect(0, 70, SCREEN_W, 10, C_BG);
  text(3, 71, (t / 3500) % 2 ? "VOL+ pet  VOL- surprise" : "OK clips  NEXT settings", C_DIM);
  push();
}

// ---- Clips list ------------------------------------------------------------
// ---- Previews: one clip at a time, as a still from about a second in --------
uint16_t* thumbBuf = nullptr;    // the decoded still, so it isn't decoded every frame
int thumbFor = -1;
uint8_t thumbLook = 0xFF;        // quality/tint it was drawn with

// Leaves f at the start of the preview frame's JPEG and returns its length (0: none).
uint32_t seekPreviewFrame(File& f, const ClipHeader& h) {
  uint32_t want = h.frames ? min<uint32_t>(h.frames - 1, h.fps) : 0;
  f.seek(sizeof h + h.audioBytes);
  for (uint32_t i = 0; i < h.frames; i++) {
    uint32_t len = 0;
    if (f.read((uint8_t*)&len, 4) != 4 || len == 0) return 0;
    if (i == want) return len;
    if (!f.seek(f.position() + len)) return 0;
  }
  return 0;
}

bool decodePreview(int idx) {
  if (!thumbBuf) thumbBuf = (uint16_t*)ps_malloc(SCREEN_W * SCREEN_H * 2);
  if (!thumbBuf || idx < 0 || idx >= (int)clips.size()) return false;
  File f = SD.open(clips[idx].path);
  if (!f) return false;
  ClipHeader h; bool ok = false;
  if (f.read((uint8_t*)&h, sizeof h) == sizeof h && memcmp(h.magic, "TCLP", 4) == 0) {
    uint32_t len = seekPreviewFrame(f, h);
    if (len && len <= jpgMax && f.read(jpgBuf, len) == len && jpeg.openRAM(jpgBuf, len, jpegDrawCb)) {
      cv.fillScreen(C_BG);
      jpeg.setPixelType(RGB565_LITTLE_ENDIAN);
      jpeg.decode(0, 0, 0);
      jpeg.close();
      buildPalette(); applyQuality();
      memcpy(thumbBuf, cv.getBuffer(), SCREEN_W * SCREEN_H * 2);
      ok = true;
    }
  }
  f.close();
  return ok;
}

void drawClipPreview() {
  uint8_t look = S.quality * 3 + S.tint;
  if (thumbFor != clipSel || thumbLook != look) {
    thumbLook = look;
    thumbFor = decodePreview(clipSel) ? clipSel : -2;
  }
  if (thumbFor == clipSel) memcpy(cv.getBuffer(), thumbBuf, SCREEN_W * SCREEN_H * 2);
  else { cv.fillScreen(C_BG); text(40, 34, "No preview", C_DIM); }
  const Clip& c = clips[clipSel];
  String n = String(clipSel + 1) + "/" + String(clips.size());
  cv.fillRect(SCREEN_W - n.length() * 6 - 4, 0, n.length() * 6 + 4, 10, C_BG);
  text(SCREEN_W - n.length() * 6 - 2, 1, n, C_TEXT);
  if (c.fav) { cv.fillRect(0, 0, 10, 10, C_BG); drawStar(2, 2, C_ACC); }
  String t = c.title;
  const int maxChars = 26;
  if ((int)t.length() > maxChars) {
    int span = t.length() - maxChars + 4, off = (millis() / 250) % span;
    off = off > (int)t.length() - maxChars ? t.length() - maxChars : off;
    t = t.substring(off, off + maxChars);
  }
  cv.fillRect(0, 68, SCREEN_W, 12, C_BG);
  text(2, 70, t, C_TEXT);
  push();
}

void drawClips() {
  if (sdOk && !clips.empty() && S.listView == 1) { drawClipPreview(); return; }
  cv.fillScreen(C_BG);
  statusBar("Clips " + String(clips.empty() ? 0 : clipSel + 1) + "/" + String(clips.size()));
  if (!sdOk || clips.empty()) {
    drawPet(cv, 6, 20, 3, MOOD_SAD, false, petTier());
    text(62, 20, sdOk ? "No clips yet" : "No SD card", C_TEXT);
    text(62, 34, sdOk ? "Settings >" : "Check card", C_DIM);
    text(62, 44, sdOk ? "WiFi upload" : "is FAT32", C_DIM);
    push();
    return;
  }
  const int rows = 6, maxChars = 24;
  if (clipSel < clipTop) clipTop = clipSel;
  if (clipSel >= clipTop + rows) clipTop = clipSel - rows + 1;
  for (int i = 0; i < rows; i++) {
    int idx = clipTop + i;
    if (idx >= (int)clips.size()) break;
    int y = 12 + i * 11;
    bool sel = idx == clipSel;
    String t = clips[idx].title;
    if (sel && (int)t.length() > maxChars) {        // marquee for long titles
      int span = t.length() - maxChars + 4;
      int off = (millis() / 250) % span;
      off = off > (int)t.length() - maxChars ? t.length() - maxChars : off;
      t = t.substring(off, off + maxChars);
    } else if ((int)t.length() > maxChars) {
      t = t.substring(0, maxChars - 1) + "~";
    }
    if (sel) cv.fillRect(0, y - 1, SCREEN_W - 3, 11, C_SEL);
    text(3, y + 1, t, sel ? C_BG : C_TEXT);
    if (clips[idx].fav) drawStar(SCREEN_W - 10, y + 2, sel ? C_BG : C_ACC);
  }
  int n = clips.size();
  if (n > rows) {                                   // scrollbar
    int h = max(6, 66 * rows / n), y = 11 + (66 - h) * clipTop / (n - rows);
    cv.fillRect(SCREEN_W - 2, y, 2, h, C_DIM);
  }
  push();
}

// ---- Settings --------------------------------------------------------------
enum SetItem { SI_WIFI, SI_CHAR, SI_PET, SI_DIFF, SI_VOLUME, SI_MAXVOL, SI_WAKEVOL, SI_CRUSH, SI_BEEPS,
               SI_QUALITY, SI_TINT, SI_FLIP, SI_VIEW, SI_ORDER, SI_FAVONLY, SI_AUTONEXT, SI_LOOP, SI_TITLE,
               SI_LOCK, SI_CLOCK, SI_SLEEP, SI_SAVER, SI_LOWWARN, SI_SOUND, SI_BATT,
#if BATTERY_TEST
               SI_BTEST,
#endif
               SI_SD, SI_ONLINE, SI_RESET, SI_SHIPRESET,
               SI_VERSION, SI_COUNT };
const char* const SET_LABELS[SI_COUNT] = { "WiFi upload", "Character", "Pet", "Pet needs", "Volume", "Max volume",
  "Wake volume", "8-bit sound", "Beeps", "Quality", "Tint", "Flip screen", "Clip list", "Play order", "Stars only",
  "Auto-next", "Loop clip", "Show title", "Button lock", "Clock", "Sleep after", "Battery saver", "Low warning",
  "Sound test", "Battery",
#if BATTERY_TEST
  "Battery test",
#endif
  "SD free", "Update online", "Reset pet", "Ship reset", "Version" };

const char* onOff(uint8_t v) { return v ? "On" : "Off"; }
String setValue(int i) {
  switch (i) {
    case SI_WIFI:     return "Start >";
    case SI_CHAR:     return petDef(S.chr).name;
    case SI_PET:      return onOff(S.petOn);
    case SI_DIFF:     return DIFF_NAMES[S.difficulty];
    case SI_VOLUME:   return String(S.volume) + "/" + String(S.maxVol);
    case SI_MAXVOL:   return String(S.maxVol) + "/10";
    case SI_WAKEVOL:  return S.wakeVol ? String(S.wakeVol) + "/10" : String("Last");
    case SI_CRUSH:    return onOff(S.crush);
    case SI_BEEPS:    return onOff(S.beeps);
    case SI_QUALITY:  return QUALITY_NAMES[S.quality];
    case SI_TINT:     return TINT_NAMES[S.tint];
    case SI_FLIP:     return onOff(S.flip);
    case SI_VIEW:     return VIEW_NAMES[S.listView];
    case SI_ORDER:    return ORDER_NAMES[S.order];
    case SI_FAVONLY:  return onOff(S.favOnly);
    case SI_AUTONEXT: return onOff(S.autoNext);
    case SI_LOOP:     return onOff(S.loopClip);
    case SI_TITLE:    return onOff(S.showTitle);
    case SI_LOCK:     return onOff(S.lock);
    case SI_CLOCK:    return S.clock && !clockSet() ? String("Not set") : String(CLOCK_NAMES[S.clock]);
    case SI_SLEEP:    return SLEEP_NAMES[S.sleepIdx];
    case SI_SAVER:    return saverOn() ? String("Saving") : String(onOff(S.saver));
    case SI_LOWWARN:  return LOW_WARN_NAMES[S.lowWarn];
    case SI_SOUND:    return "Play >";
#if BATTERY_TEST
    case SI_BTEST:    return "Open >";
#endif
    case SI_BATT:     return onUsbOnly() ? String("USB") : chargedFull() ? String("Full") : charging() ? String("Chg ") + bPct + "%" : String(bPct) + "%";
    case SI_SD:       return sdFreeText.length() ? sdFreeText : String("...");
    case SI_RESET:    return resetArmedUntil > millis() && resetWhich == SI_RESET ? "Sure? OK" : ">";
    case SI_SHIPRESET: return resetArmedUntil > millis() && resetWhich == SI_SHIPRESET ? "Sure? OK" : ">";
    case SI_VERSION:  return String("v") + FW_VERSION;
    case SI_ONLINE:   return !otaConfigured() ? String("Off") : S.homeSsid.length() ? String("Check >") : String("No WiFi");
  }
  return "";
}

void drawSettings() {
  cv.fillScreen(C_BG);
  statusBar("Settings");
  const int rows = 6;
  if (setSel < setTop) setTop = setSel;
  if (setSel >= setTop + rows) setTop = setSel - rows + 1;
  for (int i = 0; i < rows; i++) {
    int idx = setTop + i;
    if (idx >= SI_COUNT) break;
    if (idx == SI_SD && sdFreeText.length() == 0) {     // measured once, it can be slow
      if (sdOk) {
        uint64_t freeB = SD.totalBytes() - SD.usedBytes();
        sdFreeText = String(freeB / 1e9, 1) + " GB";
      } else sdFreeText = "No card";
    }
    int y = 12 + i * 11;
    bool sel = idx == setSel;
    if (sel) cv.fillRect(0, y - 1, SCREEN_W, 11, C_SEL);
    uint16_t fg = sel ? C_BG : C_TEXT;
    text(3, y + 1, SET_LABELS[idx], fg);
    String v = setValue(idx);
    text(SCREEN_W - 3 - v.length() * 6, y + 1, v, sel ? C_BG : C_ACC);
  }
  push();
}

void applyRotation() { tft.setRotation((TFT_ROTATION + (S.flip ? 2 : 0)) % 4); pushAlways = true; }

void changeSetting(int i) {
  switch (i) {
    case SI_CHAR:     S.chr = (S.chr + 1) % petCount(); g_petChar = S.chr; break;
    case SI_PET:      petDecay(); S.petOn = !S.petOn; pet.lastTick = (uint32_t)time(nullptr); break;
    case SI_DIFF:     petDecay(); S.difficulty = (S.difficulty + 1) % 3; break;
    case SI_VOLUME:   S.volume = S.volume >= S.maxVol ? 0 : S.volume + 1; break;
    case SI_MAXVOL:   S.maxVol = S.maxVol % 10 + 1; S.volume = limitVol(S.volume); break;
    case SI_WAKEVOL:  S.wakeVol = (S.wakeVol + 1) % 11; break;
    case SI_CRUSH:    S.crush = !S.crush; break;
    case SI_BEEPS:    S.beeps = !S.beeps; break;
    case SI_QUALITY:  S.quality = (S.quality + 1) % 3; break;
    case SI_TINT:     S.tint = (S.tint + 1) % 3; break;
    case SI_FLIP:     S.flip = !S.flip; applyRotation(); break;
    case SI_VIEW:     S.listView = !S.listView; break;
    case SI_ORDER:    S.order = (S.order + 1) % 3; shuffleBag.clear(); sortClips(); break;
    case SI_FAVONLY:  S.favOnly = !S.favOnly; shuffleBag.clear(); break;
    case SI_AUTONEXT: S.autoNext = !S.autoNext; break;
    case SI_LOOP:     S.loopClip = !S.loopClip; break;
    case SI_TITLE:    S.showTitle = !S.showTitle; break;
    case SI_LOCK:     S.lock = !S.lock; break;
    case SI_CLOCK:    S.clock = (S.clock + 1) % 3; break;
    case SI_SLEEP:    S.sleepIdx = (S.sleepIdx + 1) % 4; break;
    case SI_SAVER:    S.saver = !S.saver; break;
    case SI_LOWWARN:  S.lowWarn = (S.lowWarn + 1) % 4; break;
    case SI_SOUND: soundTest(); return;
    case SI_SHIPRESET:                                   // for a player about to be given away
      if (resetArmedUntil > millis() && resetWhich == SI_SHIPRESET) {
        resetArmedUntil = 0;
        pet = Pet(); pet.lastTick = (uint32_t)time(nullptr);
        S.petName = ""; S.chr = 0; g_petChar = 0; S.setupDone = 0;
        saveState();
        Serial.println("Ship reset: fresh pet, setup on next start");
        showMessage("Ready to ship!", "Switch me off", MOOD_HAPPY, 2500);
        enterSleep();
      } else { resetArmedUntil = millis() + 3000; resetWhich = SI_SHIPRESET; }
      break;
    case SI_RESET:
      if (resetArmedUntil > millis() && resetWhich == SI_RESET) {
        pet = Pet(); pet.lastTick = (uint32_t)time(nullptr);
        resetArmedUntil = 0; saveState();
        showMessage("Hello again!", "New pet", MOOD_HAPPY, 1200);
      } else { resetArmedUntil = millis() + 3000; resetWhich = SI_RESET; }
      break;
    default: return;                                     // read-only rows
  }
  chirpClick();
}

void soundTest() {                                   // speaker check: plays even with Beeps off
  Serial.printf("Sound test: volume %u/10\n", S.volume);
  uint8_t vol = S.volume ? S.volume : 6, b = S.beeps;
  S.beeps = 1; uint8_t keep = S.volume; S.volume = vol;
  const uint16_t notes[] = { 523, 659, 784, 1046, 1318, 1568, 2093 };
  for (uint16_t f : notes) beep(f, 120);
  S.beeps = b; S.volume = keep;
}

// ========================================================== custom pet =======
// /pet.txt, written by the web page:
//   CLIPGOTCHI-PET 1 / name / 16 sprite rows / 10 expression rows /
//   body light accent panel mouth (RRGGBB each, one line)
const char* const PET_FILE = "/pet.txt";
const char PET_CHARS[] = ".kblwecmag";

bool petRowOk(const String& r) {
  if (r.length() != 16) return false;
  for (unsigned i = 0; i < 16; i++) if (!strchr(PET_CHARS, r[i])) return false;
  return true;
}
uint16_t hexColour(const String& h) {
  long v = strtol(h.c_str(), nullptr, 16);
  return rgb((v >> 16) & 255, (v >> 8) & 255, v & 255);
}

// Checks the text and, if it's good, makes it the custom pet. Returns "" or the problem.
String applyCustomPet(const String& txt) {
  String lines[29]; int n = 0, at = 0;
  while (n < 29 && at <= (int)txt.length()) {
    int e = txt.indexOf('\n', at); if (e < 0) e = txt.length();
    String l = txt.substring(at, e); l.trim();
    if (l.length() || n > 0) lines[n++] = l;
    at = e + 1;
  }
  if (n < 29 || !lines[0].startsWith("CLIPGOTCHI-PET")) return "not a pet file";
  String name = lines[1]; if (!name.length()) name = "Custom";
  for (int i = 0; i < 26; i++) if (!petRowOk(lines[2 + i])) return "row " + String(i + 1) + " is not 16 valid pixels";
  String c[5]; int k = 0, p = 0; const String& cl = lines[28];
  while (k < 5 && p < (int)cl.length()) {
    int e = cl.indexOf(' ', p); if (e < 0) e = cl.length();
    if (e > p) c[k++] = cl.substring(p, e);
    p = e + 1;
  }
  if (k < 5) return "missing colours";
  strlcpy(g_customName, name.c_str(), sizeof g_customName);
  for (int i = 0; i < 26; i++) memcpy(g_customRows[i], lines[2 + i].c_str(), 17);
  g_custom.name = g_customName;
  for (int i = 0; i < 16; i++) g_custom.base[i] = g_customRows[i];
  for (int i = 0; i < 10; i++) g_custom.ov[i] = g_customRows[16 + i];
  for (int t = 0; t < 3; t++) { g_custom.body[t] = hexColour(c[0]); g_custom.light[t] = hexColour(c[1]); }
  g_custom.accent = hexColour(c[2]); g_custom.panel = hexColour(c[3]); g_custom.mouth = hexColour(c[4]);
  g_hasCustom = true;
  return "";
}

void loadCustomPet() {
  g_hasCustom = false;
  if (!sdOk || !SD.exists(PET_FILE)) return;
  File f = SD.open(PET_FILE);
  if (!f) return;
  String t = f.readString(); f.close();
  String err = applyCustomPet(t);
  if (err.length()) Serial.println("Custom pet: " + err);
  else Serial.printf("Custom pet: %s\n", g_customName);
}

// ================================================================= WiFi ======
bool wifiOn = false, routesAdded = false;
uint32_t wifiLastReq = 0;
String wifiSsid, wifiMsg;
File upFile;
String upName;
bool upOk = false;

// ---- Firmware update from the upload page -----------------------------------
// The marker below is baked into every Clipgotchi firmware. An uploaded file
// must contain one, so a random .bin from another project can't be installed.
const char FW_MARKER[] = "CLIPGOTCHI-FW:" FW_VERSION;
enum FwState { FW_IDLE, FW_WRITING, FW_DONE, FW_FAILED };
FwState fwState = FW_IDLE;
String fwMsg, fwNewVer;
uint32_t fwSize = 0, fwWritten = 0;
int fwMatch = 0;                // how much of "CLIPGOTCHI-FW:" we've seen so far
bool fwFoundMarker = false;
uint8_t fwHead[40]; int fwHeadLen = 0;

String htmlEsc(const String& s) {
  String o; o.reserve(s.length() + 8);
  for (char c : s) {
    if (c == '<') o += "&lt;"; else if (c == '>') o += "&gt;"; else if (c == '&') o += "&amp;";
    else if (c == '"') o += "&quot;"; else if (c == '\'') o += "&#39;"; else o += c;
  }
  return o;
}

// Only plain names ending in .tclp, no folders, no "..".
bool safeName(String n, String& out) {
  int s = max(n.lastIndexOf('/'), n.lastIndexOf('\\'));
  if (s >= 0) n = n.substring(s + 1);
  if (n.length() < 6 || n.length() > 60 || !n.endsWith(".tclp") || n.indexOf("..") >= 0 || n[0] == '.') return false;
  for (size_t i = 0; i < n.length(); i++) {
    char c = n[i];
    if (!(isalnum((unsigned char)c) || c == ' ' || c == '_' || c == '-' || c == '.' || c == '(' || c == ')')) n[i] = '_';
  }
  out = n;
  return true;
}

// The web page (HTML + JavaScript) is in webpage.h: PAGE. It talks to the /api/... handlers below.


String jsonEsc(const String& s) {
  String o; o.reserve(s.length() + 2); o += '"';
  for (char c : s) {
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if ((uint8_t)c < 32) o += ' ';
    else o += c;
  }
  return o + '"';
}
String jsonList(const char* const* a, int n) {
  String o = "[";
  for (int i = 0; i < n; i++) { if (i) o += ','; o += jsonEsc(a[i]); }
  return o + "]";
}

void handleRoot() {
  wifiLastReq = millis();
  server.sendHeader("Cache-Control", "no-store");    // always serve the current page, never a cached one
  server.send_P(200, "text/html", PAGE);
}

// Everything the page shows, in one go.
void handleState() {
  wifiLastReq = millis();
  String j; j.reserve(3000);
  j += "{\"version\":" + jsonEsc(FW_VERSION);
  j += ",\"battery\":{\"pct\":" + String(bPct) + ",\"mv\":" + String(bMv) + ",\"usb\":" + String(onUsbOnly() ? "true" : "false") +
       ",\"charging\":" + String(charging() ? "true" : "false") + ",\"full\":" + String(chargedFull() ? "true" : "false") + "}";
  j += ",\"sd\":";
  if (sdOk) j += "{\"total\":" + String((double)SD.totalBytes(), 0) + ",\"used\":" + String((double)SD.usedBytes(), 0) + "}";
  else j += "null";
  j += ",\"pet\":{\"level\":" + String(petLevel()) + ",\"xp\":" + String(pet.xp) + ",\"fun\":" + String(pet.fun) + ",\"watched\":" + String(pet.watched) + "}";
  j += ",\"settings\":{";
  const struct { const char* k; uint8_t v; } SV[] = {
    {"chr", S.chr}, {"quality", S.quality}, {"tint", S.tint}, {"volume", S.volume}, {"crush", S.crush},
    {"beeps", S.beeps}, {"autoNext", S.autoNext}, {"sleep", S.sleepIdx}, {"order", S.order}, {"loopClip", S.loopClip},
    {"showTitle", S.showTitle}, {"favOnly", S.favOnly}, {"listView", S.listView}, {"petOn", S.petOn},
    {"difficulty", S.difficulty}, {"flip", S.flip}, {"lock", S.lock}, {"clock", S.clock}, {"maxVol", S.maxVol},
    {"wakeVol", S.wakeVol}, {"saver", S.saver}, {"lowWarn", S.lowWarn} };
  for (size_t k = 0; k < sizeof SV / sizeof SV[0]; k++) { if (k) j += ','; j += "\"" + String(SV[k].k) + "\":" + String(SV[k].v); }
  j += ",\"petName\":" + jsonEsc(S.petName) + "}";
  j += ",\"options\":{\"quality\":" + jsonList(QUALITY_NAMES, 3) + ",\"tint\":" + jsonList(TINT_NAMES, 3) + ",\"sleep\":" + jsonList(SLEEP_NAMES, 4) +
       ",\"order\":" + jsonList(ORDER_NAMES, 3) + ",\"listView\":" + jsonList(VIEW_NAMES, 2) + ",\"difficulty\":" + jsonList(DIFF_NAMES, 3) +
       ",\"clock\":" + jsonList(CLOCK_NAMES, 3) + ",\"lowWarn\":" + jsonList(LOW_WARN_NAMES, 4) + "}";
  j += ",\"homeSsid\":" + jsonEsc(S.homeSsid) + ",\"onlineUpdates\":" + String(otaConfigured() ? "true" : "false");
  j += ",\"wifiPass\":" + jsonEsc(S.apPass) + ",\"clockSet\":" + String(clockSet() ? "true" : "false") + ",\"saving\":" + String(saverOn() ? "true" : "false");
  j += ",\"customIndex\":" + String(PET_COUNT) + ",\"hasCustom\":" + String(g_hasCustom ? "true" : "false");
  j += ",\"pets\":[";
  for (int i = 0; i < petCount(); i++) {
    const PetDef& d = petDef(i);
    if (i) j += ',';
    j += "{\"name\":" + jsonEsc(d.name) + ",\"rows\":[";
    for (int r = 0; r < 16; r++) { if (r) j += ','; j += jsonEsc(d.base[r]); }
    j += "],\"ov\":[";
    for (int r = 0; r < 10; r++) { if (r) j += ','; j += jsonEsc(d.ov[r]); }
    char col[64];
    auto hx = [](uint16_t c) { return (uint32_t)(((c >> 11) & 31) * 255 / 31) << 16 | (uint32_t)(((c >> 5) & 63) * 255 / 63) << 8 | (uint32_t)((c & 31) * 255 / 31); };
    snprintf(col, sizeof col, "\"%06lX\",\"%06lX\",\"%06lX\",\"%06lX\",\"%06lX\"",
             (unsigned long)hx(d.body[0]), (unsigned long)hx(d.light[0]), (unsigned long)hx(d.accent), (unsigned long)hx(d.panel), (unsigned long)hx(d.mouth));
    j += "],\"colours\":[" + String(col) + "]}";
  }
  j += "],\"clips\":[";
  int count = 0;
  File dir = sdOk ? SD.open("/clips") : File();
  File f = dir ? dir.openNextFile() : File();
  while (f) {
    String n = f.name();
    int sl = n.lastIndexOf('/'); if (sl >= 0) n = n.substring(sl + 1);
    if (!f.isDirectory() && n.endsWith(".tclp")) {
      ClipHeader h; String title = n;
      if (f.read((uint8_t*)&h, sizeof h) == sizeof h && memcmp(h.magic, "TCLP", 4) == 0) title = readFixed(h.title, 40);
      if (count++) j += ',';
      bool fav = false; for (const Clip& c : clips) if (c.file == n) fav = c.fav;
      j += "{\"file\":" + jsonEsc(n) + ",\"title\":" + jsonEsc(title) + ",\"kb\":" + String((unsigned)(f.size() / 1024)) + ",\"fav\":" + String(fav ? "true" : "false") + "}";
    }
    f.close();
    f = dir.openNextFile();
  }
  if (dir) dir.close();
  j += "]}";
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", j);
}

uint8_t argU8(const char* k, uint8_t cur, uint8_t maxV) {
  if (!server.hasArg(k)) return cur;
  long v = server.arg(k).toInt();
  return (v < 0 || v > maxV) ? cur : (uint8_t)v;
}

void handleSettings() {
  wifiLastReq = millis();
  uint8_t flipWas = S.flip, orderWas = S.order;
  S.chr      = argU8("chr", S.chr, petCount() - 1);  g_petChar = S.chr;
  S.quality  = argU8("quality", S.quality, 2);
  S.tint     = argU8("tint", S.tint, 2);
  S.maxVol   = argU8("maxVol", S.maxVol, 10); if (S.maxVol < 1) S.maxVol = 1;
  S.volume   = limitVol(argU8("volume", S.volume, 10));
  S.crush    = argU8("crush", S.crush, 1);
  S.beeps    = argU8("beeps", S.beeps, 1);
  S.autoNext = argU8("autoNext", S.autoNext, 1);
  S.sleepIdx = argU8("sleep", S.sleepIdx, 3);
  S.order    = argU8("order", S.order, 2);
  S.loopClip = argU8("loopClip", S.loopClip, 1);
  S.showTitle = argU8("showTitle", S.showTitle, 1);
  S.favOnly  = argU8("favOnly", S.favOnly, 1);
  S.listView = argU8("listView", S.listView, 1);
  if (server.hasArg("petOn") || server.hasArg("difficulty")) petDecay();
  S.petOn    = argU8("petOn", S.petOn, 1);
  S.difficulty = argU8("difficulty", S.difficulty, 2);
  S.flip     = argU8("flip", S.flip, 1);
  S.lock     = argU8("lock", S.lock, 1);
  S.clock    = argU8("clock", S.clock, 2);
  S.wakeVol  = argU8("wakeVol", S.wakeVol, 10);
  S.saver    = argU8("saver", S.saver, 1);
  S.lowWarn  = argU8("lowWarn", S.lowWarn, 3);
  if (server.hasArg("petName")) {
    String n; for (char ch : server.arg("petName")) if (ch >= 32 && ch < 127 && n.length() < 12) n += ch;
    n.trim(); S.petName = n;
  }
  if (S.flip != flipWas) applyRotation();
  if (S.order != orderWas) sortClips();
  shuffleBag.clear();
  saveState();
  Serial.println("Web: settings saved");
  server.send(200, "text/plain", "Saved");
}

// The phone's clock: seconds since 1970 (UTC) and its time zone in minutes east of UTC.
void handleTime() {
  wifiLastReq = millis();
  long t = server.arg("t").toInt(), tz = server.arg("tz").toInt();
  if (t < 1700000000 || tz < -840 || tz > 840) { server.send(400, "text/plain", "Bad time"); return; }
  bool was = clockSet();
  if (!was || labs((long)time(nullptr) - t) > 2 || tz != S.tzMin) setClock((uint32_t)t, (int)tz);
  if (!was) Serial.println("Clock: set from the phone, " + clockText());
  server.send(200, "text/plain", "ok");
}

// The preview frame of a clip, as the JPEG stored in the file.
void handleThumb() {
  wifiLastReq = millis();
  String n;
  if (!server.hasArg("f") || !safeName(server.arg("f"), n)) { server.send(404, "text/plain", ""); return; }
  File f = SD.open("/clips/" + n);
  ClipHeader h; uint32_t len = 0;
  if (f && f.read((uint8_t*)&h, sizeof h) == sizeof h && memcmp(h.magic, "TCLP", 4) == 0) len = seekPreviewFrame(f, h);
  if (!len || len > jpgMax || f.read(jpgBuf, len) != len) { if (f) f.close(); server.send(404, "text/plain", ""); return; }
  f.close();
  server.sendHeader("Cache-Control", "max-age=600");
  server.send_P(200, "image/jpeg", (const char*)jpgBuf, len);
}

void handleFav() {
  wifiLastReq = millis();
  String n; bool on = server.arg("on") == "1";
  if (!safeName(server.arg("f"), n)) { server.send(400, "text/plain", "Bad name"); return; }
  bool found = false;
  for (Clip& c : clips) if (c.file == n) { c.fav = on; found = true; }
  if (!found) { server.send(404, "text/plain", "No such clip"); return; }
  saveFavs(); shuffleBag.clear();
  server.send(200, "text/plain", on ? "Starred" : "Unstarred");
}

void handleWifiPass() {
  wifiLastReq = millis();
  String p = server.arg("pass");
  bool ok = p.length() >= 8 && p.length() <= 32;
  for (char ch : p) if (ch < 32 || ch > 126) ok = false;
  if (!ok) { server.send(400, "text/plain", "Use 8 to 32 letters, numbers or symbols"); return; }
  S.apPass = p; saveState();
  server.send(200, "text/plain", "Saved. It's used from the next time WiFi upload starts.");
}

void handleErase() {
  wifiLastReq = millis();
  int n = 0;
  File dir = sdOk ? SD.open("/clips") : File();
  std::vector<String> names;
  for (File f = dir ? dir.openNextFile() : File(); f; f = dir.openNextFile()) {
    String nm = f.name(); int sl = nm.lastIndexOf('/'); if (sl >= 0) nm = nm.substring(sl + 1);
    if (!f.isDirectory() && nm.endsWith(".tclp")) names.push_back(nm);
    f.close();
  }
  if (dir) dir.close();
  for (const String& nm : names) if (SD.remove("/clips/" + nm)) n++;
  if (sdOk) SD.remove(FAV_FILE);
  scanClips();
  Serial.printf("Web: erased %d clips\n", n);
  server.send(200, "text/plain", "Erased " + String(n) + " clips");
}

// Settings back to how they ship. The pet, clips, custom character and WiFi password stay.
// Battery test logs in /battlog, for the Device tab.
void handleBattLogs() {
  wifiLastReq = millis();
  String j = "[";
  File dir = sdOk ? SD.open("/battlog") : File();
  int n = 0;
  for (File f = dir ? dir.openNextFile() : File(); f; f = dir.openNextFile()) {
    String nm = f.name(); int sl = nm.lastIndexOf('/'); if (sl >= 0) nm = nm.substring(sl + 1);
    if (!f.isDirectory() && nm.endsWith(".csv")) { if (n++) j += ','; j += "{\"file\":" + jsonEsc(nm) + ",\"size\":" + String((unsigned)f.size()) + "}"; }
    f.close();
  }
  if (dir) dir.close();
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", j + "]");
}
bool battLogName(String& out) {
  String n = server.arg("f");
  if (!n.endsWith(".csv") || n.length() > 40 || n.indexOf('/') >= 0 || n.indexOf("..") >= 0) return false;
  out = "/battlog/" + n; return true;
}
void handleBattLog() {
  wifiLastReq = millis();
  String p;
  if (!battLogName(p) || !SD.exists(p)) { server.send(404, "text/plain", "No such log"); return; }
  File f = SD.open(p);
  server.sendHeader("Cache-Control", "no-store");
  server.streamFile(f, "text/csv");
  f.close();
}
void handleBattLogDelete() {
  wifiLastReq = millis();
  String p;
  if (!battLogName(p) || !SD.remove(p)) { server.send(400, "text/plain", "Could not delete"); return; }
  server.send(200, "text/plain", "Deleted");
}

// Nearby networks, for picking the home WiFi. Scanning needs the station side
// switched on alongside the player's own network for a moment.
void handleScan() {
  wifiLastReq = millis();
  WiFi.mode(WIFI_AP_STA);
  int n = WiFi.scanNetworks();
  std::vector<std::pair<int, String>> seen;
  for (int i = 0; i < n; i++) {
    String ss = WiFi.SSID(i);
    if (!ss.length()) continue;
    bool dup = false; for (auto& p : seen) if (p.second == ss) { dup = true; p.first = max(p.first, (int)WiFi.RSSI(i)); }
    if (!dup) seen.push_back({ (int)WiFi.RSSI(i), ss });
  }
  WiFi.scanDelete();
  WiFi.mode(WIFI_AP);
  std::sort(seen.begin(), seen.end(), [](const std::pair<int, String>& a, const std::pair<int, String>& b) { return a.first > b.first; });
  String j = "[";
  for (size_t i = 0; i < seen.size() && i < 20; i++) { if (i) j += ','; j += jsonEsc(seen[i].second); }
  server.send(200, "application/json", j + "]");
}
void handleHomeWifi() {
  wifiLastReq = millis();
  String ss = server.arg("ssid"), pw = server.arg("pass");
  if (!ss.length() || ss.length() > 32) { server.send(400, "text/plain", "Pick or type a network name"); return; }
  if (pw.length() > 63 || (pw.length() > 0 && pw.length() < 8)) { server.send(400, "text/plain", "WiFi passwords are 8 to 63 characters"); return; }
  S.homeSsid = ss; S.homePass = pw; saveState();
  server.send(200, "text/plain", "Saved. Use Settings > Update online on the player to check for updates.");
}
void handleHomeWifiForget() {
  wifiLastReq = millis();
  S.homeSsid = ""; S.homePass = ""; saveState();
  server.send(200, "text/plain", "Forgotten");
}

void handleResetSettings() {
  wifiLastReq = millis();
  String pass = S.apPass, hs = S.homeSsid, hp = S.homePass; int16_t tz = S.tzMin;
  S = Settings(); S.apPass = pass; S.tzMin = tz; S.homeSsid = hs; S.homePass = hp; S.setupDone = 1;
  g_petChar = S.chr; applyRotation(); sortClips(); shuffleBag.clear();
  saveState();
  server.send(200, "text/plain", "Settings reset");
}

void handlePetSave() {
  wifiLastReq = millis();
  if (!sdOk) { server.send(400, "text/plain", "No SD card"); return; }
  String txt = server.arg("pet");
  String err = applyCustomPet(txt);
  if (err.length()) { loadCustomPet(); server.send(400, "text/plain", "Not saved: " + err); return; }
  File f = SD.open(PET_FILE, FILE_WRITE);
  if (!f) { server.send(500, "text/plain", "Could not write to the SD card"); return; }
  f.print(txt); f.close();
  if (server.arg("use") == "1") { S.chr = PET_COUNT; g_petChar = S.chr; saveState(); }
  Serial.printf("Web: custom pet saved (%s)\n", g_customName);
  server.send(200, "text/plain", String("Saved ") + g_customName);
}

void handlePetDelete() {
  wifiLastReq = millis();
  if (sdOk) SD.remove(PET_FILE);
  g_hasCustom = false;
  if (S.chr >= petCount()) { S.chr = 0; g_petChar = 0; saveState(); }
  server.send(200, "text/plain", "Custom character removed");
}

void handleSound() { wifiLastReq = millis(); server.send(200, "text/plain", "Playing"); soundTest(); }

bool wifiExitReq = false;
void handleFinish() { wifiLastReq = millis(); server.send(200, "text/plain", "Bye"); wifiExitReq = true; }

void handleUpload() {
  HTTPUpload& u = server.upload();
  wifiLastReq = millis();
  if (u.status == UPLOAD_FILE_START) {
    upOk = safeName(u.filename, upName);
    if (upOk) {
      String p = "/clips/" + upName;
      if (SD.exists(p)) SD.remove(p);
      upFile = SD.open(p, FILE_WRITE);
      upOk = (bool)upFile;
    }
    if (!upOk) wifiMsg = "Skipped: needs a .tclp name";
  } else if (u.status == UPLOAD_FILE_WRITE) {
    if (upOk && upFile) upFile.write(u.buf, u.currentSize);
  } else if (u.status == UPLOAD_FILE_END) {
    if (upFile) {
      upFile.close();
      File chk = SD.open("/clips/" + upName);       // make sure it really is a clip
      char m[4] = {0};
      if (chk) { chk.read((uint8_t*)m, 4); chk.close(); }
      if (memcmp(m, "TCLP", 4) == 0) wifiMsg = "Got " + upName;
      else { SD.remove("/clips/" + upName); wifiMsg = "Not a clip"; }
    }
  } else if (u.status == UPLOAD_FILE_ABORTED) {
    if (upFile) { upFile.close(); SD.remove("/clips/" + upName); }
    wifiMsg = "Upload failed";
  }
}

void drawUpdateScreen(int pct, const String& line) {
  cv.fillScreen(C_BG);
  text(4, 6, "Updating firmware", C_ACC);
  text(4, 22, line, C_TEXT);
  cv.drawRect(4, 40, SCREEN_W - 8, 12, C_TEXT);
  int w = (SCREEN_W - 12) * constrain(pct, 0, 100) / 100;
  cv.fillRect(6, 42, w, 8, C_ACC);
  text(4, 60, "Don't turn it off", C_DIM);
  push();
}

void fwFail(const String& why) {
  if (fwState == FW_WRITING) Update.abort();
  fwState = FW_FAILED; fwMsg = why;
  Serial.println("Update: FAILED, " + why + ". The old firmware is still installed.");
}

// Looks for the marker across chunk boundaries and reads the version after it.
void fwScan(const uint8_t* b, size_t n) {
  static const char pre[] = "CLIPGOTCHI-FW:";
  const int L = sizeof(pre) - 1;
  for (size_t i = 0; i < n && !fwFoundMarker; i++) {
    char c = (char)b[i];
    if (fwMatch < L) { fwMatch = (c == pre[fwMatch]) ? fwMatch + 1 : (c == pre[0] ? 1 : 0); fwNewVer = ""; }
    else if (c == 0) { if (fwNewVer.length()) fwFoundMarker = true; else fwMatch = 0; }   // the bare prefix alone doesn't count
    else if (isPrintable(c) && fwNewVer.length() < 15) fwNewVer += c;
    else { fwMatch = 0; fwNewVer = ""; }
  }
}

void handleUpdateUpload() {
  HTTPUpload& u = server.upload();
  wifiLastReq = millis();
  if (u.status == UPLOAD_FILE_START) {
    fwState = FW_IDLE; fwMsg = ""; fwNewVer = ""; fwMatch = 0; fwFoundMarker = false; fwWritten = 0; fwHeadLen = 0;
    fwSize = server.hasArg("size") ? (uint32_t)server.arg("size").toInt() : 0;
    Serial.printf("Update: receiving %s (%u bytes)\n", u.filename.c_str(), (unsigned)fwSize);
    if (!u.filename.endsWith(".bin")) { fwFail("that isn't a .bin firmware file"); return; }
#if HAS_BATTERY_SENSE
    if (!onUsbOnly() && bPct < MIN_UPDATE_PCT) { fwFail("battery too low (" + String(bPct) + "%), charge it first"); return; }
#endif
    const esp_partition_t* slot = esp_ota_get_next_update_partition(NULL);
    if (!slot) { fwFail("this player can't update by WiFi yet, it needs one USB flash with an OTA partition scheme"); return; }
    if (fwSize && fwSize > slot->size) { fwFail("file too big (" + String(fwSize / 1024) + " KB, room for " + String(slot->size / 1024) + " KB)"); return; }
    if (!Update.begin(fwSize ? fwSize : UPDATE_SIZE_UNKNOWN)) { fwFail(String("could not start: ") + Update.errorString()); return; }
    fwState = FW_WRITING;
    drawUpdateScreen(0, "Receiving...");
  } else if (u.status == UPLOAD_FILE_WRITE) {
    if (fwState != FW_WRITING) return;
    // An app image has the app-descriptor magic 0x32 0x54 0xCD 0xAB at byte 32.
    // This rejects the bootloader, partition table and merged.bin files.
    if (fwHeadLen < 36) {
      size_t take = min((size_t)(36 - fwHeadLen), u.currentSize);
      memcpy(fwHead + fwHeadLen, u.buf, take); fwHeadLen += take;
      if (fwHeadLen >= 36 && !(fwHead[0] == 0xE9 && fwHead[32] == 0x32 && fwHead[33] == 0x54 && fwHead[34] == 0xCD && fwHead[35] == 0xAB)) {
        fwFail("not an app firmware (send the .ino.bin file, not merged/bootloader)"); return;
      }
    }
    fwScan(u.buf, u.currentSize);
    if (Update.write(u.buf, u.currentSize) != u.currentSize) { fwFail(String("write failed: ") + Update.errorString()); return; }
    fwWritten += u.currentSize;
    static uint32_t lastShow = 0;
    if (millis() - lastShow > 250) {
      lastShow = millis();
      int pct = fwSize ? (int)(100ULL * fwWritten / fwSize) : 50;
      drawUpdateScreen(pct, String(fwWritten / 1024) + " KB" + (fwFoundMarker ? "  v" + fwNewVer : ""));
    }
  } else if (u.status == UPLOAD_FILE_END) {
    if (fwState != FW_WRITING) return;
    if (!fwFoundMarker) { fwFail("that isn't Clipgotchi firmware"); return; }
    if (fwSize && fwWritten != fwSize) { fwFail("the file arrived incomplete, try again"); return; }
    // end(true) checks the whole image before switching to it; until then the old firmware stays in charge
    if (!Update.end(true)) { fwState = FW_WRITING; fwFail(String("check failed: ") + Update.errorString()); return; }
    fwState = FW_DONE;
    Serial.printf("Update: installed v%s (was v%s), restarting\n", fwNewVer.c_str(), FW_VERSION);
    drawUpdateScreen(100, "Installed v" + fwNewVer);
  } else if (u.status == UPLOAD_FILE_ABORTED) {
    fwFail("the upload was interrupted");
  }
}

void handleUpdateDone() {
  wifiLastReq = millis();
  server.sendHeader("Connection", "close");
  if (fwState == FW_DONE) {
    server.send(200, "text/plain", "ok:" + fwNewVer);
    delay(800);                                   // let the reply reach the phone
    saveState();
    showMessage("Updated!", "v" + fwNewVer, MOOD_HAPPY, 1200);
    ESP.restart();
  }
  if (fwState == FW_IDLE) fwFail("no file received");
  server.send(400, "text/plain", "Update failed: " + fwMsg + ". The old firmware is still installed.");
  fwState = FW_IDLE;
}

void uploadDone() { server.send(wifiMsg.startsWith("Got ") ? 200 : 400, "text/plain", wifiMsg); scanClips(); }

void handleDelete() {
  wifiLastReq = millis();
  String n;
  if (server.hasArg("f") && safeName(server.arg("f"), n) && SD.remove("/clips/" + n)) server.send(200, "text/plain", "Deleted " + n);
  else server.send(400, "text/plain", "Could not delete");
  scanClips();
}

// Captive portal: every web address a phone tries (including the checks phones
// make when they join a network) is sent to our page, so it pops up by itself.
void handleCaptive() {
  wifiLastReq = millis();
  server.sendHeader("Location", "http://192.168.4.1/", true);
  server.send(302, "text/plain", "");
}

String wifiEscape(const String& s) {        // for the WIFI: QR format
  String o;
  for (char c : s) { if (c == '\\' || c == ';' || c == ',' || c == ':' || c == '"') o += '\\'; o += c; }
  return o;
}

void wifiStart() {
  uint64_t mac = ESP.getEfuseMac();
  char ssid[24];
  snprintf(ssid, sizeof ssid, "Clipgotchi-%04X", (uint16_t)(mac >> 32));
  wifiSsid = ssid; wifiMsg = ""; wifiExitReq = false;
  WiFi.mode(WIFI_AP);
  if (!WiFi.softAP(ssid, S.apPass.c_str())) {
    Serial.println("WiFi: could not start the network");
    WiFi.mode(WIFI_OFF);
    showMessage("WiFi failed", "Try again", MOOD_SAD, 1500);
    return;
  }
  WiFi.setTxPower(WIFI_TX_POWER);
  Serial.printf("WiFi: network %s started, password %s, page at http://192.168.4.1\n", ssid, S.apPass.c_str());
  dns.start(53, "*", WiFi.softAPIP());
  if (!routesAdded) {
    server.on("/", HTTP_GET, handleRoot);
    server.on("/api/state", HTTP_GET, handleState);
    server.on("/api/settings", HTTP_POST, handleSettings);
    server.on("/api/pet", HTTP_POST, handlePetSave);
    server.on("/api/pet/delete", HTTP_POST, handlePetDelete);
    server.on("/api/sound", HTTP_POST, handleSound);
    server.on("/api/finish", HTTP_POST, handleFinish);
    server.on("/api/time", HTTP_POST, handleTime);
    server.on("/api/thumb", HTTP_GET, handleThumb);
    server.on("/api/fav", HTTP_POST, handleFav);
    server.on("/api/wifipass", HTTP_POST, handleWifiPass);
    server.on("/api/erase", HTTP_POST, handleErase);
    server.on("/api/reset-settings", HTTP_POST, handleResetSettings);
    server.on("/api/battlogs", HTTP_GET, handleBattLogs);
    server.on("/api/scan", HTTP_GET, handleScan);
    server.on("/api/homewifi", HTTP_POST, handleHomeWifi);
    server.on("/api/homewifi/forget", HTTP_POST, handleHomeWifiForget);
    server.on("/api/battlog", HTTP_GET, handleBattLog);
    server.on("/api/battlog/delete", HTTP_POST, handleBattLogDelete);
    server.on("/upload", HTTP_POST, uploadDone, handleUpload);
    server.on("/delete", HTTP_POST, handleDelete);
    server.on("/update", HTTP_POST, handleUpdateDone, handleUpdateUpload);
    server.onNotFound(handleCaptive);
    routesAdded = true;
  }
  server.begin();
  String join = "WIFI:T:WPA;S:" + wifiEscape(wifiSsid) + ";P:" + wifiEscape(S.apPass) + ";;";
  qrEncode(join.c_str(), qrWifi);
  qrEncode("http://192.168.4.1/", qrUrl);
  wifiOn = true; wifiLastReq = wifiShownAt = millis();
  page = P_WIFI;
}

void wifiStop() {
  dns.stop();
  server.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
  wifiOn = false;
  scanClips();
}

// Draws a QR code on white with a 2-module quiet zone; returns its width.
int drawQR(const QRCode& q, int x, int y, int scale) {
  int full = (q.size + 4) * scale;
  cv.fillRect(x, y, full, full, 0xFFFF);
  for (int my = 0; my < q.size; my++)
    for (int mx = 0; mx < q.size; mx++)
      if (q.dark[my][mx]) cv.fillRect(x + (mx + 2) * scale, y + (my + 2) * scale, scale, scale, 0x0000);
  return full;
}

// Alternates between "scan to join WiFi" and "scan to open the page".
void drawWifi() {
  cv.fillScreen(C_BG);
  bool second = ((millis() - wifiShownAt) / 6000) % 2;
  const QRCode& q = second ? qrUrl : qrWifi;
  int w = 0;
  if (q.size) {
    int scale = SCREEN_H / (q.size + 4);
    if (scale < 1) scale = 1;
    int full = (q.size + 4) * scale;
    w = drawQR(q, 2, (SCREEN_H - full) / 2, scale) + 2;
  }
  int x = w + 2;
  if (!second) {
    text(x, 3,  "1. Scan to", C_TEXT);
    text(x, 13, "join WiFi", C_TEXT);
    text(x, 27, wifiSsid, C_DIM);
    text(x, 37, "Pass " + S.apPass, C_DIM);
  } else {
    text(x, 3,  "2. No page?", C_TEXT);
    text(x, 13, "Scan this or", C_TEXT);
    text(x, 23, "go to", C_TEXT);
    text(x, 35, "192.168.4.1", C_ACC);
  }
  String status = wifiMsg.length() ? wifiMsg : "Connected " + String(WiFi.softAPgetStationNum());
  text(x, 51, status.substring(0, (SCREEN_W - x) / 6), C_SEL);
  text(x, 69, "BACK: done", C_DIM);
  cv.fillCircle(SCREEN_W - 12, 73, 2, second ? C_PANEL : C_TEXT);   // page dots
  cv.fillCircle(SCREEN_W - 5, 73, 2, second ? C_TEXT : C_PANEL);
  push();
}

// ========================================================= battery test ======
// A temporary tool (BATTERY_TEST in config.h). Runs the battery down (or logs a
// charge) without ever sleeping, writing a line to /battlog/runNNN.csv every
// BT_LOG_SECS. Drain tests stop at BT_CUTOFF_MV (about 5%), well above where a
// lithium cell is harmed, then the player goes into deep sleep.
#if BATTERY_TEST
enum BtMode : uint8_t { BT_PLAY, BT_IDLE, BT_SHIP, BT_CHARGE, BT_MODES };
const char* const BT_NAMES[BT_MODES] = { "Drain: play clips", "Drain: home screen", "Ship prep", "Log charging" };
const char* const BT_SHORT[BT_MODES] = { "play", "idle", "ship", "charge" };
const uint8_t BT_SHIP_PCT[] = { 25, 30, 40, 50 };
struct BtRun {
  bool on = false;
  uint8_t mode = BT_PLAY, shipIdx = 1;
  uint32_t startMs = 0, lastLog = 0, fullSince = 0, rows = 0;
  uint16_t clipsPlayed = 0;
  int startPct = 0, startMv = 0;
  String name, endReason;
  File f;
} bt;
int btSel = 0;                                         // cursor in the test menu

String btElapsed(uint32_t ms) {
  uint32_t m = ms / 60000;
  char b[16]; snprintf(b, sizeof b, "%luh %02lum", (unsigned long)(m / 60), (unsigned long)(m % 60));
  return b;
}
void btWriteRow() {
  if (!bt.f) return;
  bt.f.printf("%lu,%lu,%d,%d,%d,%d,%u,%d,%d\n", (unsigned long)((millis() - bt.startMs) / 1000),
              (unsigned long)(clockSet() ? time(nullptr) : 0), bRawMv, bMv, bPct, onUsbOnly() ? 1 : 0,
              (unsigned)bt.clipsPlayed, aRun ? 1 : 0, (int)chargeState);
  bt.f.flush();
  bt.rows++;
}

bool btStart(uint8_t mode) {
  if (!HAS_BATTERY_SENSE || onUsbOnly()) { showMessage("No battery", "reading", MOOD_SAD, 1500); return false; }
  if (!sdOk) { showMessage("No SD card", "to log to", MOOD_SAD, 1500); return false; }
  if ((mode == BT_PLAY || mode == BT_SHIP) && clips.empty()) { showMessage("Add clips", "first", MOOD_SAD, 1500); return false; }
  if (mode == BT_SHIP && bPct <= BT_SHIP_PCT[bt.shipIdx]) { showMessage("Already at", String(bPct) + "%", MOOD_OK, 1500); return false; }
  SD.mkdir("/battlog");
  int n = 1; char nm[32];
  do { snprintf(nm, sizeof nm, "/battlog/run%03d.csv", n++); } while (SD.exists(nm) && n < 1000);
  bt.f = SD.open(nm, FILE_WRITE);
  if (!bt.f) { showMessage("Can't write", "the log", MOOD_SAD, 1500); return false; }
  bt.name = String(nm).substring(9);
  bt.mode = mode; bt.on = true; bt.startMs = millis(); bt.lastLog = 0; bt.fullSince = 0; bt.rows = 0; bt.clipsPlayed = 0;
  updateBattery();
  bt.startPct = bPct; bt.startMv = bMv; bt.endReason = "";
  bt.f.printf("# Clipgotchi battery test,mode=%s,fw=%s,volume=%u,quality=%u", BT_SHORT[mode], FW_VERSION, S.volume, S.quality);
  if (mode == BT_SHIP) bt.f.printf(",target=%u", BT_SHIP_PCT[bt.shipIdx]);
  bt.f.print("\nt_s,unix,raw_mv,mv,pct,usb,clips,audio,charge\n");   // charge: 0 battery, 1 charging, 2 full
  btWriteRow(); bt.lastLog = millis();
  Serial.printf("Battery test: %s started, logging to %s\n", BT_NAMES[mode], nm);
  return true;
}

// Logs on time and says whether the test should end (and why, in bt.endReason).
bool btTick() {
  if (!bt.on) return false;
  if (millis() - lastBatt > 5000) updateBattery();
  if (millis() - bt.lastLog >= BT_LOG_SECS * 1000UL) { bt.lastLog = millis(); btWriteRow(); }
  if (bt.mode != BT_CHARGE && bMv > 0 && bMv < BT_CUTOFF_MV) { bt.endReason = "empty"; return true; }
  if (bt.mode == BT_SHIP && bPct <= BT_SHIP_PCT[bt.shipIdx]) { bt.endReason = "ship level reached"; return true; }
  if (bt.mode == BT_CHARGE) {                          // full: held at the top for BT_FULL_MINS
    if (bMv >= 4150 || chargedFull()) { if (!bt.fullSince) bt.fullSince = millis(); }
    else bt.fullSince = 0;
    if (bt.fullSince && millis() - bt.fullSince > BT_FULL_MINS * 60000UL) { bt.endReason = "full"; return true; }
  }
  return false;
}

// Ends the test: last row, summary line, a results screen; drain tests then sleep.
void btFinish(const char* why) {
  if (!bt.on) return;
  if (!bt.endReason.length()) bt.endReason = why;
  audioStop();
  updateBattery(); btWriteRow();
  uint32_t dur = millis() - bt.startMs;
  bt.f.printf("# end,reason=%s,duration_s=%lu,start_pct=%d,end_pct=%d,start_mv=%d,end_mv=%d,clips=%u\n",
              bt.endReason.c_str(), (unsigned long)(dur / 1000), bt.startPct, bPct, bt.startMv, bMv, (unsigned)bt.clipsPlayed);
  bt.f.close();
  bt.on = false;
  Serial.printf("Battery test: done (%s) after %s, %d%% -> %d%%, %d -> %d mV\n", bt.endReason.c_str(), btElapsed(dur).c_str(), bt.startPct, bPct, bt.startMv, bMv);
  cv.fillScreen(C_BG);
  statusBar("Test done");
  text(4, 14, bt.endReason, C_ACC);
  text(4, 26, btElapsed(dur) + (bt.clipsPlayed ? "  " + String(bt.clipsPlayed) + " clips" : String("")), C_TEXT);
  text(4, 38, String(bt.startPct) + "% -> " + String(bPct) + "%", C_TEXT);
  text(4, 50, String(bt.startMv / 1000.0f, 2) + " V -> " + String(bMv / 1000.0f, 2) + " V", C_TEXT);
  text(4, 62, "Saved " + bt.name, C_DIM);
  text(4, 71, bt.mode == BT_CHARGE || bt.endReason == "stopped" ? "Press any button" : "Sleeps in 60 s", C_DIM);
  push();
  chirpLevel();
  uint32_t t0 = millis();
  while (millis() - t0 < 60000) { Ev e = pollButtons(); if (e.t == EV_PRESS || e.t == EV_LONG) break; delay(20); }
  lastInput = millis();
  bool drained = bt.endReason == "empty" || bt.endReason == "ship level reached";
  if (drained) enterSleep();                           // protect the battery: almost no draw while asleep
  page = P_SETTINGS;
}

void drawBtMenu() {
  cv.fillScreen(C_BG);
  statusBar("Battery test");
  const int n = BT_MODES + 1;                           // the modes and Ship target; BACK leaves
  for (int i = 0; i < n; i++) {
    int y = 12 + i * 11;
    bool sel = i == btSel;
    if (sel) cv.fillRect(0, y - 1, SCREEN_W, 11, C_SEL);
    String l = i < BT_MODES ? String(BT_NAMES[i]) : String("Ship target");
    text(3, y + 1, l, sel ? C_BG : C_TEXT);
    if (i == BT_MODES) { String v = String(BT_SHIP_PCT[bt.shipIdx]) + "%"; text(SCREEN_W - 3 - v.length() * 6, y + 1, v, sel ? C_BG : C_ACC); }
  }
  text(3, 71, onUsbOnly() ? "Needs the battery" : String("Now ") + bPct + "%  " + String(bMv / 1000.0f, 2) + " V", C_DIM);
  push();
}

// The screen for the home-screen and charging tests (the clip test shows clips).
void drawBtRun() {
  uint32_t t = millis();
  cv.fillScreen(C_BG);
  statusBar(String("TEST ") + BT_SHORT[bt.mode]);
  drawPet(cv, 4, 16, 3, bt.mode == BT_CHARGE ? MOOD_HAPPY : MOOD_OK, (t % 4200) < 140, petTier());
  int x = 60;
  text(x, 14, btElapsed(t - bt.startMs), C_ACC);
  text(x, 26, String(bPct) + "%  " + String(bMv / 1000.0f, 2) + " V", C_TEXT);
  text(x, 38, "raw " + String(bRawMv / 1000.0f, 2) + " V", C_DIM);
  text(x, 50, String(bt.rows) + " rows saved", C_DIM);
  text(3, 71, "Hold BACK to stop", C_DIM);
  push();
}

// Clip test: plays every clip in turn, with no sleep, until the test ends.
void btPlayLoop() {
  int idx = 0;
  while (bt.on) {
    if (clips.empty()) { btFinish("no clips"); return; }
    PlayRes r = playClip(idx, false);
    if (!bt.on) return;                                // ended inside the clip
    if (bt.endReason.length()) { btFinish(""); return; }
    if (r == PR_EXIT || r == PR_SLEEP) { bt.endReason = "stopped"; btFinish(""); return; }
    bt.clipsPlayed++;
    idx = (idx + 1) % clips.size();
  }
}
#endif

// ================================================================ setup ======
// First start (a new player, or after Settings > Ship reset): a few screens that
// check the battery, pick a character and volume, and offer to connect a phone.
// BACK on the first screen skips it.
// ======================================================== online update ======
// Settings > Update online: joins the owner's home WiFi, reads a small manifest
// (UPDATE_MANIFEST_URL, made by tools/make_update.py), and if there's a newer
// version asks before downloading it.
// Trust comes from HTTPS: every connection checks the server's certificate
// against the Mozilla list built into the ESP32 core, so the manifest and the
// firmware can only come from the real GitHub (anyone who controls the repo
// controls updates; keep two-factor sign-in on that account). On top of that,
// nothing is installed unless it's an app image with a Clipgotchi marker of the
// version the manifest names and its SHA-256 matches the manifest. The old
// firmware stays until all of that has passed.
bool otaConfigured() {
  return strncmp(UPDATE_MANIFEST_URL, "https://", 8) == 0 && !strstr(UPDATE_MANIFEST_URL, "YOUR_");
}

void otaScreen(const String& a, const String& b, const String& foot) {
  cv.fillScreen(C_BG);
  statusBar("Update online");
  drawPet(cv, 6, 18, 3, MOOD_OK, false, petTier());
  text(62, 24, a, C_TEXT);
  text(62, 38, b, C_DIM);
  if (foot.length()) text(3, 71, foot, C_ACC);
  push();
}
void otaSay(const String& a, const String& b, Mood m) { showMessage(a, b, m, 2200); }

// A string or number field from our own flat manifest (no escapes needed in it).
String manifestField(const String& j, const char* key) {
  int k = j.indexOf(String("\"") + key + "\"");
  if (k < 0) return "";
  int c = j.indexOf(':', k);
  if (c < 0) return "";
  int i = c + 1;
  while (i < (int)j.length() && (j[i] == ' ' || j[i] == '\n' || j[i] == '\r' || j[i] == '\t')) i++;
  if (i < (int)j.length() && j[i] == '"') { int e = j.indexOf('"', i + 1); return e < 0 ? String("") : j.substring(i + 1, e); }
  int e = i; while (e < (int)j.length() && j[e] != ',' && j[e] != '}' && j[e] != '\n') e++;
  String v = j.substring(i, e); v.trim(); return v;
}

bool homeConnect() {
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.begin(S.homeSsid.c_str(), S.homePass.c_str());
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) {
    otaScreen("Connecting to", S.homeSsid.length() > 15 ? S.homeSsid.substring(0, 15) : S.homeSsid);
    Ev e = pollButtons(); if (e.t == EV_PRESS && e.b == BBACK) break;
    delay(150);
  }
  bool ok = WiFi.status() == WL_CONNECTED;
  Serial.printf("Update: home WiFi %s %s\n", S.homeSsid.c_str(), ok ? "connected" : "did not connect");
  return ok;
}
void homeDisconnect() { WiFi.disconnect(true); WiFi.mode(WIFI_OFF); }

bool httpGet(HTTPClient& http, WiFiClientSecure& c, const String& url) {
  c.useBuiltinCACertBundle();                          // only a server with a real certificate (see above)
  c.setTimeout(15000);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);   // GitHub release links redirect
  http.setTimeout(15000);
  if (!http.begin(c, url)) return false;
  int code = http.GET();
  if (code != HTTP_CODE_OK) { Serial.printf("Update: %s -> HTTP %d\n", url.c_str(), code); http.end(); return false; }
  return true;
}

// Downloads, checks and installs. Returns "" on success, or what went wrong.
String otaInstall(const String& url, uint32_t size, const String& sha, const String& ver) {
  WiFiClientSecure c; HTTPClient http;
  if (!httpGet(http, c, url)) return "couldn't download it";
  int len = http.getSize();
  if (len <= 0 || (uint32_t)len != size) { http.end(); return "the file is the wrong size"; }
  const esp_partition_t* slot = esp_ota_get_next_update_partition(NULL);
  if (!slot || size > slot->size) { http.end(); return "no room (needs an OTA partition scheme)"; }
  if (!Update.begin(size)) { http.end(); return String("can't start: ") + Update.errorString(); }
  fwMatch = 0; fwFoundMarker = false; fwNewVer = ""; fwHeadLen = 0;
  Sha256Stream h; h.begin();
  NetworkClient* st = http.getStreamPtr();
  static uint8_t buf[4096];
  uint32_t got = 0, lastShow = 0, lastData = millis();
  String err = "";
  while (got < size && err.isEmpty()) {
    size_t avail = st->available();
    if (!avail) {
      if (!http.connected() || millis() - lastData > 20000) err = "the download stopped";
      else delay(2);
      continue;
    }
    size_t n = st->readBytes(buf, min(min(avail, sizeof buf), (size_t)(size - got)));
    if (!n) continue;
    lastData = millis();
    if (fwHeadLen < 36) {
      size_t take = min((size_t)(36 - fwHeadLen), n);
      memcpy(fwHead + fwHeadLen, buf, take); fwHeadLen += take;
      if (fwHeadLen >= 36 && !(fwHead[0] == 0xE9 && fwHead[32] == 0x32 && fwHead[33] == 0x54 && fwHead[34] == 0xCD && fwHead[35] == 0xAB)) { err = "not an app firmware"; break; }
    }
    fwScan(buf, n);
    h.update(buf, n);
    if (Update.write(buf, n) != n) { err = String("write failed: ") + Update.errorString(); break; }
    got += n;
    if (millis() - lastShow > 250) { lastShow = millis(); drawUpdateScreen((int)(100ULL * got / size), String(got / 1024) + " of " + String(size / 1024) + " KB"); }
  }
  http.end();
  uint8_t hash[32]; char hex[65];
  bool hashed = h.finish(hash);
  if (err.isEmpty() && !hashed) err = "couldn't check it";
  if (err.isEmpty()) {
    hashToHex(hash, hex);
    if (!sha.equalsIgnoreCase(hex)) err = "the file didn't match (damaged?)";
    else if (!fwFoundMarker || fwNewVer != ver) err = "that isn't the right Clipgotchi firmware";
  }
  if (!err.isEmpty()) { Update.abort(); return err; }
  if (!Update.end(true)) return String("final check failed: ") + Update.errorString();
  return "";
}

void onlineUpdate() {
  if (!otaConfigured()) { otaSay("Online updates", "aren't set up", MOOD_SAD); return; }
  if (!S.homeSsid.length()) { otaSay("Add home WiFi", "on the WiFi page", MOOD_SAD); return; }
  if (!homeConnect()) { homeDisconnect(); otaSay("Couldn't join", "the home WiFi", MOOD_SAD); return; }

  otaScreen("Checking for", "updates...");
  WiFiClientSecure c; HTTPClient http; String man;
  if (httpGet(http, c, UPDATE_MANIFEST_URL)) { man = http.getString(); http.end(); }
  String ver = manifestField(man, "version"), url = manifestField(man, "url"), sha = manifestField(man, "sha256"),
         notes = manifestField(man, "notes");
  uint32_t size = (uint32_t)manifestField(man, "size").toInt();
  if (!ver.length() || !url.startsWith("https://") || sha.length() != 64 || !size) {
    homeDisconnect(); otaSay("Couldn't reach", "the update info", MOOD_SAD); return;
  }
  Serial.printf("Update: online v%s, this is v%s\n", ver.c_str(), FW_VERSION);
  if (versionCompare(ver.c_str(), FW_VERSION) <= 0) { homeDisconnect(); otaSay("Up to date!", String("v") + FW_VERSION, MOOD_HAPPY); return; }

  // Ask first, showing what's new.
  uint32_t t0 = millis(); bool yes = false;
  while (millis() - t0 < 60000) {
    cv.fillScreen(C_BG); statusBar("Update online");
    drawPet(cv, 6, 18, 3, MOOD_HAPPY, false, petTier());
    text(62, 14, "v" + ver + " is out!", C_SEL);
    String n = notes; int y = 28;                         // word-wrapped, 16 characters a line
    while (n.length() && y <= 52) {
      int cut = n.length() <= 16 ? n.length() : n.lastIndexOf(' ', 16);
      if (cut <= 0) cut = min(16, (int)n.length());
      text(62, y, n.substring(0, cut), C_DIM);
      n = n.substring(cut); n.trim(); y += 10;
    }
    text(3, 71, "OK install  BACK later", C_ACC);
    push();
    Ev e = pollButtons();
    if (e.t == EV_PRESS && e.b == BOK) { yes = true; break; }
    if (e.t == EV_PRESS && e.b == BBACK) break;
    delay(30);
  }
  if (!yes) { homeDisconnect(); lastInput = millis(); return; }
  updateBattery();
  if (HAS_BATTERY_SENSE && !onUsbOnly() && bPct < MIN_UPDATE_PCT) { homeDisconnect(); otaSay("Charge me first", String(MIN_UPDATE_PCT) + "% needed", MOOD_SAD); return; }

  audioStop();
  drawUpdateScreen(0, "Downloading...");
  String err = otaInstall(url, size, sha, ver);
  homeDisconnect();
  if (err.length()) {
    Serial.println("Update: FAILED, " + err + ". The old firmware is still installed.");
    showMessage("Update failed", err.substring(0, 16), MOOD_SAD, 3000);
    lastInput = millis(); return;
  }
  Serial.printf("Update: installed v%s online, restarting\n", ver.c_str());
  saveState();
  showMessage("Updated!", "v" + ver, MOOD_HAPPY, 1500);
  ESP.restart();
}

enum SetupStep : uint8_t { SU_HELLO, SU_POWER, SU_CHAR, SU_VOLUME, SU_PHONE, SU_DONE, SU_STEPS };
uint8_t setupStep = SU_HELLO;
bool setupViaWifi = false;      // WiFi was started from setup: come back to it afterwards

void setupBar() {
  cv.fillRect(0, 0, SCREEN_W, 10, C_PANEL);
  text(3, 1, "Setup", C_TEXT);
  for (int i = 0; i < SU_STEPS; i++)                   // progress dots
    cv.fillRect(SCREEN_W - 8 - (SU_STEPS - 1 - i) * 8, 3, 5, 5, i <= setupStep ? C_SEL : C_DIM);
}

void drawSetup() {
  uint32_t t = millis();
  cv.fillScreen(C_BG);
  setupBar();
  int bob = (t / 500) % 2, x = 62;
  bool blink = (t % 4200) < 140;
  switch (setupStep) {
    case SU_HELLO:
      drawPet(cv, 6, 18 + bob, 3, MOOD_HAPPY, blink, 0);
      text(x, 16, "Hi! I'm new", C_TEXT);
      text(x, 28, "here.", C_TEXT);
      text(x, 44, "Let's set me", C_DIM);
      text(x, 54, "up together.", C_DIM);
      text(3, 71, "OK start   BACK skip", C_ACC);
      break;
    case SU_POWER: {
      float tc = temperatureRead();                    // the chip's own sensor: a rough guide
      bool cold = tc < 5.0f;
      drawPet(cv, 6, 18 + bob, 3, cold ? MOOD_SAD : MOOD_OK, blink, 0);
      if (onUsbOnly()) { text(x, 14, "On USB power", C_TEXT); text(x, 26, "(no battery?)", C_DIM); }
      else {
        text(x, 14, "Battery " + String(bPct) + "%", bPct < 20 ? C_BAD : C_TEXT);
        cv.drawRect(x, 25, 90, 7, C_DIM); cv.fillRect(x + 1, 26, bPct * 88 / 100, 5, bPct < 20 ? C_BAD : C_SEL);
      }
      if (cold) { text(x, 38, "Brr, I'm cold!", C_ACC); text(x, 48, "Warm me an hour", C_DIM); text(x, 58, "before charging", C_DIM); }
      else if (!onUsbOnly() && bPct < 80) { text(x, 38, "Charge me with", C_DIM); text(x, 48, "USB-C. Red light", C_DIM); text(x, 58, "= charging", C_DIM); }
      else { text(x, 38, "All good!", C_SEL); text(x, 48, "Charge with", C_DIM); text(x, 58, "USB-C any time", C_DIM); }
      text(3, 71, "OK next", C_ACC);
      break;
    }
    case SU_CHAR: {
      drawPet(cv, 6, 18 + bob, 3, MOOD_HAPPY, blink, 0);
      text(x, 14, "Pick a buddy", C_TEXT);
      String n = petDef(S.chr).name;
      cv.setTextSize(2); text(x, 30, n.length() > 7 ? n.substring(0, 7) : n, C_ACC); cv.setTextSize(1);
      text(x, 50, String(S.chr + 1) + " of " + String(petCount()), C_DIM);
      text(3, 71, "VOL+/- change  OK pick", C_ACC);
      break;
    }
    case SU_VOLUME:
      drawPet(cv, 6, 18 + bob, 3, MOOD_HAPPY, blink, 0);
      text(x, 14, "How loud?", C_TEXT);
      for (int i = 0; i < 10; i++) cv.fillRect(x + i * 9, 30, 7, 10, i < S.volume ? C_SEL : C_PANEL);
      text(x, 46, S.volume ? String(S.volume) + " of 10" : String("Silent"), C_DIM);
      text(3, 71, "VOL+/- change  OK next", C_ACC);
      break;
    case SU_PHONE:
      drawPet(cv, 6, 18 + bob, 3, MOOD_OK, blink, 0);
      text(x, 14, "Add clips and", C_TEXT);
      text(x, 24, "set my clock", C_TEXT);
      text(x, 34, "with your phone", C_TEXT);
      text(x, 50, clips.empty() ? "No clips yet!" : String(clips.size()) + " clips here", C_DIM);
      text(3, 71, "OK connect  NEXT later", C_ACC);
      break;
    case SU_DONE:
      drawPet(cv, 6, 18 + bob, 3, MOOD_HAPPY, blink, 0);
      if ((t / 400) % 2) drawHeart(cv, 46, 18, C_HEART);
      text(x, 16, "All set!", C_SEL);
      text(x, 32, "Watch clips", C_TEXT);
      text(x, 42, "with me to", C_TEXT);
      text(x, 52, "make me happy.", C_TEXT);
      text(3, 71, "OK let's go!", C_ACC);
      break;
  }
  push();
}

void finishSetup() {
  S.setupDone = 1; saveState();
  Serial.println("Setup: done");
  chirpLevel();
  page = clips.empty() ? P_HOME : P_CLIPS;
}

void setupInput(Ev e) {
  if (e.t != EV_PRESS && e.t != EV_REPEAT) return;
  bool press = e.t == EV_PRESS;
  switch (setupStep) {
    case SU_HELLO:
      if (press && e.b == BOK) { chirpSelect(); setupStep = SU_POWER; }
      else if (press && e.b == BBACK) { chirpBack(); finishSetup(); }
      break;
    case SU_POWER:
      if (press && (e.b == BOK || e.b == BNEXT)) { chirpSelect(); setupStep = SU_CHAR; }
      else if (press && e.b == BBACK) { chirpBack(); setupStep = SU_HELLO; }
      break;
    case SU_CHAR:
      if (e.b == BUP || e.b == BDOWN) {
        int n = petCount();
        S.chr = (S.chr + (e.b == BUP ? 1 : n - 1)) % n; g_petChar = S.chr; chirpClick();
      }
      else if (press && (e.b == BOK || e.b == BNEXT)) { chirpPet(); setupStep = SU_VOLUME; }
      else if (press && e.b == BBACK) { chirpBack(); setupStep = SU_POWER; }
      break;
    case SU_VOLUME:
      if (e.b == BUP || e.b == BDOWN) {
        S.volume = limitVol(S.volume + (e.b == BUP ? 1 : -1));
        bool b = S.beeps; S.beeps = 1; beep(1318, 60); S.beeps = b;   // let them hear it
      }
      else if (press && (e.b == BOK || e.b == BNEXT)) { chirpSelect(); setupStep = SU_PHONE; }
      else if (press && e.b == BBACK) { chirpBack(); setupStep = SU_CHAR; }
      break;
    case SU_PHONE:
      if (press && e.b == BOK) { chirpSelect(); setupViaWifi = true; setupStep = SU_DONE; saveState(); wifiStart(); }
      else if (press && e.b == BNEXT) { chirpSelect(); setupStep = SU_DONE; }
      else if (press && e.b == BBACK) { chirpBack(); setupStep = SU_VOLUME; }
      break;
    case SU_DONE:
      if (press && (e.b == BOK || e.b == BNEXT)) finishSetup();
      else if (press && e.b == BBACK) { chirpBack(); setupStep = SU_PHONE; }
      break;
  }
}

// =============================================================== player ======
uint16_t pal[16];
const uint8_t BAYER[4][4] = { {0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5} };

int jpegDrawCb(JPEGDRAW* d) {
  uint16_t* fb = cv.getBuffer();
  int w = d->iWidth;
  if (d->x + w > SCREEN_W) w = SCREEN_W - d->x;
  if (w <= 0) return 1;
  for (int y = 0; y < d->iHeight; y++) {
    int yy = d->y + y;
    if (yy < 0 || yy >= SCREEN_H) continue;
    memcpy(fb + yy * SCREEN_W + d->x, d->pPixels + y * d->iWidth, w * 2);
  }
  return 1;
}

void buildPalette() {
  static const uint8_t LO[3][3] = { {6, 6, 8},     {15, 56, 15},  {24, 10, 0} };
  static const uint8_t HI[3][3] = { {236, 240, 250}, {155, 188, 15}, {255, 176, 0} };
  const uint8_t* lo = LO[S.tint]; const uint8_t* hi = HI[S.tint];
  for (int i = 0; i < 16; i++)
    pal[i] = rgb(lo[0] + (hi[0] - lo[0]) * i / 15, lo[1] + (hi[1] - lo[1]) * i / 15, lo[2] + (hi[2] - lo[2]) * i / 15);
}

// Greyscale = 16 shades with a light dither; Mono = 1-bit ordered (Bayer) dither,
// which stays stable between frames instead of shimmering.
void applyQuality() {
  if (S.quality == 0) return;
  uint16_t* b = cv.getBuffer();
  for (int y = 0; y < SCREEN_H; y++) {
    for (int x = 0; x < SCREEN_W; x++) {
      uint16_t c = b[y * SCREEN_W + x];
      int r = (c >> 11) << 3, g = ((c >> 5) & 63) << 2, bl = (c & 31) << 3;
      int L = (r * 77 + g * 150 + bl * 29) >> 8;
      int t = BAYER[y & 3][x & 3];
      if (S.quality == 1) {
        int v = L + t - 8;
        v = v < 0 ? 0 : (v > 255 ? 255 : v);
        b[y * SCREEN_W + x] = pal[v >> 4];
      } else {
        b[y * SCREEN_W + x] = L > t * 16 + 8 ? pal[15] : pal[0];
      }
    }
  }
}


String playerToast; uint32_t toastUntil = 0;           // "Hold BACK to unlock", "Starred", ...
void drawPlayerOverlay(const Clip& c, uint32_t startedAt, uint32_t volUntil, bool paused) {
  uint32_t now = millis();
  if (toastUntil > now) {
    int w = playerToast.length() * 6 + 8;
    cv.fillRoundRect((SCREEN_W - w) / 2, 2, w, 12, 3, C_BG);
    text((SCREEN_W - w) / 2 + 4, 4, playerToast, C_ACC);
  }
  if (S.showTitle && now - startedAt < 2500) {         // caption: what it references
    String cap = c.ref.length() ? c.ref : c.title;
    if (cap.length() > 26) cap = cap.substring(0, 25) + "~";
    cv.fillRect(0, 69, SCREEN_W, 11, C_BG);
    text(2, 71, cap, C_TEXT);
  }
  if (volUntil > now) {
    cv.fillRect(SCREEN_W - 58, 2, 56, 9, C_BG);
    for (int i = 0; i < 10; i++)
      cv.fillRect(SCREEN_W - 56 + i * 5, 4, 4, 5, i < S.volume ? C_SEL : C_PANEL);
  }
  if (paused) {
    cv.fillRoundRect(68, 28, 24, 24, 4, C_BG);
    cv.fillRect(74, 33, 4, 14, C_TEXT);
    cv.fillRect(82, 33, 4, 14, C_TEXT);
  }
}

PlayRes playClip(int idx, bool reward) {
  if (idx < 0 || idx >= (int)clips.size()) return PR_EXIT;
  Clip& c = clips[idx];
  File f = SD.open(c.path);
  if (!f) { showMessage("Can't open", "that clip", MOOD_SAD, 1200); return PR_EXIT; }
  ClipHeader h;
  if (f.read((uint8_t*)&h, sizeof h) != sizeof h || memcmp(h.magic, "TCLP", 4) != 0 ||
      h.width != SCREEN_W || h.height != SCREEN_H || h.fps == 0) {
    f.close(); showMessage("Bad clip", "file", MOOD_SAD, 1200); return PR_EXIT;
  }
  uint32_t rate = h.audioRate ? h.audioRate : 8000;
  uint8_t* audio = nullptr;
  uint32_t alen = 0;
  if (h.audioBytes) {
    audio = (uint8_t*)ps_malloc(h.audioBytes);
    if (audio && f.read(audio, h.audioBytes) == h.audioBytes) alen = h.audioBytes;
    else f.seek(sizeof h + h.audioBytes);
  }

  {
    uint32_t loud = 0;
    for (uint32_t k = 0; k < alen; k += 4) if (audio[k] > 132 || audio[k] < 124) loud++;
    Serial.printf("Play: \"%s\" %u frames at %u fps, audio %u bytes at %u Hz%s\n", c.title.c_str(),
                  (unsigned)h.frames, (unsigned)h.fps, (unsigned)h.audioBytes, (unsigned)rate,
                  h.audioBytes == 0 ? "  <- clip has no audio" :
                  alen == 0 ? "  <- NOT LOADED (is PSRAM on? Tools > PSRAM > OPI PSRAM)" :
                  loud < alen / 400 ? "  <- audio is silent (the converter couldn't read the sound)" : "");
    if (S.volume == 0) Serial.println("Play: volume is 0");
  }
  buildPalette();
  audioStart(audio, alen, rate);
  uint32_t spf = rate / h.fps, startedAt = millis(), volUntil = 0, shown = 0, lastAct = millis();
  bool paused = false, saver = saverOn();
  int action = 0;                                       // 0 keep going, 1 exit, 2 next, 3 sleep
  const uint32_t LOCK_AFTER_MS = 4000;                  // Button lock: locks after 4 s without a press
  toastUntil = 0;

  auto toast = [&](const char* t) { playerToast = t; toastUntil = millis() + 1500; };
  auto handle = [&](Ev e) {
    if (e.t == EV_NONE) return;
    if (S.lock && !BT_ON && millis() - lastAct > LOCK_AFTER_MS) {  // locked: only a held BACK gets through
      if (e.b == BBACK && e.t == EV_LONG) { lastAct = millis(); toast("Unlocked"); chirpClick(); }
      else if (e.t != EV_REPEAT) toast("Hold BACK to unlock");
      return;
    }
    lastAct = millis();
    if (e.b == BOK && e.t == EV_LONG) { action = 3; return; }
    if (e.b == BOK) {
      paused = !paused; aPaused = paused;
      if (paused) ledcWrite(PIN_SPK, 0);
    } else if (e.b == BUP || e.b == BDOWN) {
      S.volume = limitVol(S.volume + (e.b == BUP ? 1 : -1));
      aVol = S.volume; volUntil = millis() + 1200;
    } else if (e.b == BNEXT && e.t == EV_LONG) {         // star it while watching
      c.fav = !c.fav; saveFavs(); toast(c.fav ? "Starred" : "Unstarred");
    } else if (e.b == BBACK) action = 1;
    else if (e.b == BNEXT) action = 2;
  };

  uint32_t i = 0;
  for (; i < h.frames && !action; i++) {
    uint32_t len = 0;
    if (f.read((uint8_t*)&len, 4) != 4) break;
    uint64_t target = (uint64_t)i * rate / h.fps;
    if (len > jpgMax || aPos > target + 2 * spf || (saver && (i & 1))) {   // too big, late, or saving power: skip
      f.seek(f.position() + len);
      continue;
    }
    if (f.read(jpgBuf, len) != len) break;
    if (jpeg.openRAM(jpgBuf, len, jpegDrawCb)) {
      jpeg.setPixelType(RGB565_LITTLE_ENDIAN);
      jpeg.decode(0, 0, 0);
      jpeg.close();
    }
    applyQuality();
    drawPlayerOverlay(c, startedAt, volUntil, false);
#if BATTERY_TEST
    if (bt.on) {                                        // a small badge, and the log keeps going
      String b = String("TEST ") + bPct + "%";
      cv.fillRect(0, 0, b.length() * 6 + 4, 10, C_BG); text(2, 1, b, C_ACC);
      if (btTick()) action = 1;
    }
#endif
    while ((aPos < target || paused) && !action) {      // wait for this frame's moment
      handle(pollButtons());
      if (paused) {
        static uint32_t lastDraw = 0;
        if (millis() - lastDraw > 200) { lastDraw = millis(); drawPlayerOverlay(c, 0, volUntil, true); push(); }
        lastInput = millis();
      }
      delay(1);
    }
    if (action) break;
    push();
    shown++;
    handle(pollButtons());
    lastInput = millis();
  }

  audioStop();
  if (audio) free(audio);
  f.close();

  bool finished = i >= h.frames;
  if (reward && S.petOn && (finished || i > h.frames * 6 / 10) && h.frames) {   // watched most of it: reward
    uint32_t before = petLevel();
    pet.xp++; pet.watched++;
    pet.fun = pet.fun + FUN_PER_CLIP > 100 ? 100 : pet.fun + FUN_PER_CLIP;
    saveState();
    if (action != 3) {
      if (petLevel() > before) { chirpLevel(); showMessage("Level up!", "Lv " + String(petLevel()), MOOD_HAPPY, 1500); }
      else { chirpPet(); showMessage("Fun +" + String(FUN_PER_CLIP), "Thanks!", MOOD_HAPPY, 900); }
    }
  }
  lastInput = millis();
  if (action == 3) return PR_SLEEP;
  if (action == 2) return PR_NEXT;
  if (action == 1) return PR_EXIT;
  return PR_END;
}

void enterSleep();

void playFrom(int idx, Page backTo) {
  if (!sdOk || clips.empty()) { chirpBack(); return; }
  chirpSelect();
  bool reward = true;
  while (true) {
    PlayRes r = playClip(idx, reward);
    if (r == PR_SLEEP) enterSleep();
    if (r == PR_END && S.loopClip) { reward = false; continue; }   // loop: the same clip again, rewarded once
    if (r == PR_EXIT || (r == PR_END && !S.autoNext)) break;
    idx = nextClip(idx); reward = true;
    if (idx < 0) break;
  }
  clipSel = idx;
  page = backTo;
}

// ================================================================ sleep ======
void enterSleep() {
  audioStop();
  if (wifiOn) { server.stop(); WiFi.mode(WIFI_OFF); wifiOn = false; }
  saveState();
  cv.fillScreen(C_BG);
  if (S.petOn) drawPet(cv, 56, 18, 3, MOOD_SLEEP, true, petTier());
  text(108, 22, "z", C_DIM); text(116, 14, "Z", C_TEXT);
  push();
  chirpSleep();
  delay(600);
  waitButtonsUp();                                    // don't wake straight back up

  SD.end();
  SPI.end();
  ledcDetach(PIN_SPK);
  deepSleep();
}

// Screen, SD and speaker off, then sleep until OK.
void deepSleep() {
  pinMode(PIN_SPK, OUTPUT); digitalWrite(PIN_SPK, LOW);
  gpio_hold_en((gpio_num_t)PIN_SPK);
  // Float the bus so the unpowered screen/SD are not fed through their data pins.
  const int floatPins[] = { PIN_SCK, PIN_MISO, PIN_MOSI, PIN_TFT_CS, PIN_SD_CS, PIN_TFT_DC };
  for (int p : floatPins) pinMode(p, INPUT);
  pinMode(PIN_PWR, OUTPUT); digitalWrite(PIN_PWR, HIGH);   // BC327 off: screen + SD unpowered
  gpio_hold_en((gpio_num_t)PIN_PWR);
  gpio_deep_sleep_hold_en();

  gpio_num_t wake = (gpio_num_t)wakePin();
  esp_sleep_enable_ext0_wakeup(wake, 0);
  if (wakeOnLadder()) rtc_gpio_pullup_dis(wake);       // the ladder has its own 10k; a second pull-up would lift OK's voltage
  else                rtc_gpio_pullup_en(wake);
  rtc_gpio_pulldown_dis(wake);
  esp_deep_sleep_start();
}

// ================================================================ setup ======
void setup() {
  gpio_hold_dis((gpio_num_t)PIN_SPK);
  gpio_hold_dis((gpio_num_t)PIN_PWR);
  gpio_deep_sleep_hold_dis();
  pinMode(PIN_OK, INPUT_PULLUP);
  if (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_EXT0) {
    rtc_gpio_deinit((gpio_num_t)wakePin());
    if (wakeOnLadder()) {                              // was it OK? (a quick tap may already be over: count that as OK)
      delay(5);
      Btn b = readLadder();
      if (b != BN && b != BOK) { delay(15); if (readLadder() == b) { waitButtonsUp(); deepSleep(); } }
    }
  }

  Serial.begin(115200);
  pinMode(PIN_PWR, OUTPUT); digitalWrite(PIN_PWR, LOW);     // power the screen + SD
  pinMode(PIN_SD_CS, OUTPUT); digitalWrite(PIN_SD_CS, HIGH);
  delay(60);

  loadState();
  SPI.begin(PIN_SCK, PIN_MISO, PIN_MOSI);
  tft.initR(TFT_INIT);
  applyRotation();
#if TFT_INVERT >= 0
  tft.invertDisplay(TFT_INVERT);   // override the panel's colour inversion (see config.h)
#endif
  tft.setSPISpeed(TFT_SPI_HZ);
  cv.setTextWrap(false);
  cv.setTextSize(1);
  cv.fillScreen(C_BG);
  push();

  jpgMax = 64 * 1024;
  jpgBuf = (uint8_t*)ps_malloc(jpgMax);
  if (!jpgBuf) { jpgMax = 16 * 1024; jpgBuf = (uint8_t*)malloc(jpgMax); }

  audioBegin();
  sdOk = SD.begin(PIN_SD_CS, SPI, SD_SPI_HZ);
  if (sdOk) scanClips();
  loadCustomPet();
  if (S.chr >= petCount()) S.chr = 0;
  g_petChar = S.chr;
  updateBattery();
  petDecay();
  if (S.wakeVol) S.volume = limitVol(S.wakeVol);

  // Start-up report for Serial Monitor (115200 baud). Waits briefly for USB on a cold boot only.
  if (esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_EXT0) {
    uint32_t t0 = millis();
    while (!Serial && millis() - t0 < 1500) delay(10);
  }
  Serial.println("\n=== Clipgotchi ===");
  Serial.printf("Version: %s (built %s %s)\n", FW_VERSION, __DATE__, __TIME__);
  {
    esp_reset_reason_t rr = esp_reset_reason();
    const char* why = rr == ESP_RST_POWERON ? "power on" : rr == ESP_RST_DEEPSLEEP ? "woke from sleep" :
                      rr == ESP_RST_BROWNOUT ? "BROWNOUT: the 3.3 V supply dipped too low" :
                      rr == ESP_RST_PANIC ? "CRASH (panic)" : rr == ESP_RST_SW ? "software restart" :
                      (rr == ESP_RST_INT_WDT || rr == ESP_RST_TASK_WDT || rr == ESP_RST_WDT) ? "WATCHDOG (froze)" :
                      rr == ESP_RST_USB ? "USB reset (upload)" : "other";
    Serial.printf("Reset:   %s\n", why);
  }
  Serial.printf("Marker:  %s\n", FW_MARKER);       // also keeps the marker in the firmware file
  Serial.printf("USB:     %s\n", usbHostConnected() ? "connected to a computer" : "no computer seen (a wall charger is noticed from the battery voltage)");
  Serial.printf("Online:  %s\n", !otaConfigured() ? "updates off (no manifest URL set)"
                                 : S.homeSsid.length() ? ("ready, home WiFi " + S.homeSsid).c_str() : "ready, no home WiFi saved yet");
  {
    const esp_partition_t* run = esp_ota_get_running_partition();
    const esp_partition_t* nxt = esp_ota_get_next_update_partition(NULL);
    if (nxt) Serial.printf("Updates: WiFi update ready (running from %s, %u KB free slot)\n", run ? run->label : "?", (unsigned)(nxt->size / 1024));
    else     Serial.println("Updates: WiFi update NOT possible  <- Tools > Partition Scheme: pick one with OTA, then flash by USB");
  }
  Serial.printf("PSRAM:   %u bytes%s\n", (unsigned)ESP.getPsramSize(), ESP.getPsramSize() ? "" : "  <- turn on Tools > PSRAM > OPI PSRAM");
  Serial.printf("SD card: %s, %u clips in /clips\n", sdOk ? "OK" : "not found", (unsigned)clips.size());
#if HAS_BATTERY_SENSE
  Serial.printf("Battery: %d mV (%d%%)%s\n", bMv, bPct, onUsbOnly() ? "  (reads as USB only)" : "");
#else
  Serial.println("Battery: reading off (HAS_BATTERY_SENSE 0)");
#endif
#if HAS_BUTTON_LADDER
  Serial.printf("Ladder:  %d mV with no button pressed (expect about 3100)\n", (int)analogReadMilliVolts(PIN_LADDER));
#else
  Serial.println("Ladder:  off (HAS_BUTTON_LADDER 0)");
#endif
  Serial.printf("D1 btn:  %s\n", digitalRead(PIN_OK) == LOW ? "PRESSED (check wiring if you aren't holding it)" : "released");
#if SERIAL_CONTROLS
  Serial.println("Serial controls: w=VOL+/up  s=VOL-/down  a=BACK  d=NEXT  e=OK  l=hold OK (sleep)  A=hold BACK  D=hold NEXT");
#endif
  // The button that woke us may still be held: treat it as already handled,
  // so waking up doesn't also count as a press (or a hold-to-sleep).
  stableB = lastRaw = rawBtn();
  rawSince = millis();
  longFired = true;
  lastInput = millis();
  if (!S.setupDone) { page = P_SETUP; setupStep = SU_HELLO; Serial.println("Setup: first start, showing setup"); }
  chirpSelect();
}

// ================================================================= loop ======
void loop() {
  Ev e = pollButtons();
  uint32_t now = millis();

  if (now - lastBatt > 5000) updateBattery();
  if (now - lastDecayCheck > 60000) { lastDecayCheck = now; petDecay(); }
#if BATTERY_TEST
  if (bt.on && btTick()) btFinish("");
#endif
  if (lowCount >= 3 && !BT_ON) { showMessage("Charge me!", "Battery low", MOOD_SAD, 2000); enterSleep(); }
  {                                                     // Low warning: once each time it drops below the level
    static bool warned = false;
    int lvl = LOW_WARN_PCT[S.lowWarn];
    if (onUsbOnly() || bPct > lvl + 3) warned = false;
    else if (!warned && bPct <= lvl && page != P_WIFI && !BT_ON) {
      warned = true;
      showMessage("Charge me!", String(bPct) + "% left", MOOD_SAD, 1800);
      lastInput = millis();
    }
  }
  if (e.t == EV_LONG && e.b == BOK && page != P_WIFI && !BT_ON) enterSleep();

  switch (page) {
    case P_HOME:
      if (e.t == EV_PRESS) {
        if (e.b == BOK)        { chirpSelect(); page = P_CLIPS; }
        else if (e.b == BNEXT) { chirpSelect(); page = P_SETTINGS; }
        else if (e.b == BBACK) { chirpClick(); statsView = !statsView; }
        else if (e.b == BUP && S.petOn && now - lastPetAt > 2500) {
          lastPetAt = now; petHappyUntil = now + 1500;
          if (pet.fun < 100) pet.fun += 2;
          chirpPet();
        }
        else if (e.b == BDOWN && !clips.empty()) playFrom(randomClip(), P_HOME);
      }
      if (page == P_HOME) drawHome();
      break;

    case P_CLIPS:
      if (e.t == EV_PRESS || e.t == EV_REPEAT) {
        int n = clips.size();
        if (e.b == BUP && n)        { clipSel = (clipSel - 1 + n) % n; chirpClick(); }
        else if (e.b == BDOWN && n) { clipSel = (clipSel + 1) % n; chirpClick(); }
        else if (e.t == EV_PRESS && e.b == BOK)   playFrom(clipSel, P_CLIPS);
        else if (e.t == EV_PRESS && e.b == BNEXT && n) playFrom(randomClip(), P_CLIPS);
        else if (e.t == EV_PRESS && e.b == BBACK) { chirpBack(); page = P_HOME; }
      }
      if (e.t == EV_LONG && e.b == BNEXT && clipSel < (int)clips.size()) {   // hold NEXT: star / unstar
        clips[clipSel].fav = !clips[clipSel].fav; saveFavs(); shuffleBag.clear();
        if (clips[clipSel].fav) chirpPet(); else chirpBack();
      }
      if (page == P_CLIPS) drawClips();
      break;

    case P_SETTINGS:
      if (e.t == EV_PRESS || e.t == EV_REPEAT) {
        if (e.b == BUP)        { setSel = (setSel - 1 + SI_COUNT) % SI_COUNT; chirpClick(); }
        else if (e.b == BDOWN) { setSel = (setSel + 1) % SI_COUNT; chirpClick(); }
        else if (e.t == EV_PRESS && (e.b == BOK || e.b == BNEXT)) {
          if (setSel == SI_WIFI) { chirpSelect(); wifiStart(); }
          else if (setSel == SI_ONLINE) { chirpSelect(); onlineUpdate(); }
#if BATTERY_TEST
          else if (setSel == SI_BTEST) { chirpSelect(); btSel = 0; page = P_BTEST; }
#endif
          else changeSetting(setSel);
        }
        else if (e.t == EV_PRESS && e.b == BBACK) { saveState(); chirpBack(); page = P_HOME; }
      }
      if (page == P_SETTINGS) drawSettings();
      break;

#if BATTERY_TEST
    case P_BTEST:
      if (e.t == EV_PRESS || e.t == EV_REPEAT) {
        const int n = BT_MODES + 1;
        if (e.b == BUP)        { btSel = (btSel - 1 + n) % n; chirpClick(); }
        else if (e.b == BDOWN) { btSel = (btSel + 1) % n; chirpClick(); }
        else if (e.t == EV_PRESS && e.b == BBACK) { chirpBack(); page = P_SETTINGS; }
        else if (e.t == EV_PRESS && (e.b == BOK || e.b == BNEXT)) {
          if (btSel == BT_MODES) { bt.shipIdx = (bt.shipIdx + 1) % 4; chirpClick(); }
          else if (btStart(btSel)) {
            chirpSelect();
            if (bt.mode == BT_PLAY || bt.mode == BT_SHIP) btPlayLoop();
            else page = P_BTRUN;
          }
        }
      }
      if (page == P_BTEST) drawBtMenu();
      break;

    case P_BTRUN:
      if (!bt.on) { page = P_SETTINGS; break; }
      if (e.t == EV_LONG && e.b == BBACK) { bt.endReason = "stopped"; btFinish(""); break; }
      { static uint32_t lastDraw = 0; if (now - lastDraw > 500) { lastDraw = now; drawBtRun(); } }
      lastInput = now;                                // never sleep during a test
      break;
#endif

    case P_SETUP:
      setupInput(e);
      if (page == P_SETUP) drawSetup();
      break;

    case P_WIFI:
      dns.processNextRequest();
      server.handleClient();
      {
        static int lastClients = -1;
        int n = WiFi.softAPgetStationNum();
        if (n != lastClients) { lastClients = n; Serial.printf("WiFi: %d device(s) connected\n", n); }
      }
      // millis() here, not 'now': the web server may have just set wifiLastReq later than 'now'
      if ((e.t == EV_PRESS && e.b == BBACK) || wifiExitReq || millis() - wifiLastReq > WIFI_IDLE_MS) {
        if (wifiExitReq) { delay(300); Serial.println("WiFi: stopped (Finish pressed on the page)"); }
        else if (e.t == EV_PRESS && e.b == BBACK) Serial.println("WiFi: stopped (BACK pressed)");
        else Serial.printf("WiFi: stopped (no activity for %lu s)\n", (unsigned long)((millis() - wifiLastReq) / 1000));
        wifiStop(); chirpBack(); page = P_SETTINGS;
        if (setupViaWifi) { setupViaWifi = false; page = P_SETUP; setupStep = SU_DONE; }   // back to setup's last screen
      } else {
        static uint32_t lastDraw = 0;
        if (now - lastDraw > 300) { lastDraw = now; drawWifi(); }
      }
      lastInput = now;                                // never sleep mid-upload
      break;

    default: break;
  }

  // millis() here, not 'now': playing a clip updates lastInput after 'now' was taken
  uint32_t sleepMs = (saverOn() ? min<uint16_t>(SLEEP_SECS[S.sleepIdx], 30) : SLEEP_SECS[S.sleepIdx]) * 1000UL;
  if (page != P_WIFI && !BT_ON && millis() - lastInput > sleepMs) enterSleep();
  delay(page == P_WIFI ? 2 : 15);
}
