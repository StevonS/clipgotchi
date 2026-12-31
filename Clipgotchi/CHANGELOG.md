# Clipgotchi changelog

The version shows in Serial Monitor, in **Settings → Version**, and at the bottom of the WiFi upload page. Each zip is named after its version, for example `Clipgotchi-v0.9.0.zip`.

## v0.17.1
- The screen is only sent a new picture when something on it changed, instead of about 40 times a second. This saves some battery and may cure a slight, regular flicker in the backlight.

## v0.17.0
- **OK wakes the player again, now from the button ladder.** VOL- (on D1) no longer does. The player goes back to sleep if BACK is what pulled the pin low; a very quick tap of BACK can still wake it.
- **New default button layout:** BACK straight to GND, OK through 2.2k, NEXT through 4.7k, VOL+ through 10k, VOL- on D1. The firmware refuses to compile if OK is on a step that can't wake it.
- **Flip screen is on by default.** Players that already had settings saved switch to flipped once too; turning it off in Settings is remembered.
- Start-up report: the "OK btn" line is now "D1 btn".

## v0.16.0
- **Online updates no longer need a signing key.** The player now checks GitHub's HTTPS certificate (using the Mozilla certificate list built into the ESP32 core) instead of a signature, so there's no keygen step and nothing secret to back up. The SHA-256, size, Clipgotchi marker and version checks stay. Keep two-factor sign-in on the GitHub account.
- `update_key.h` is gone; `tools/make_update.py release` needs only Python 3 (no `cryptography` package), and `keygen` is removed.

## v0.15.1
- **Fixed compile error** "'s' was not declared in this scope" (line 456). The Arduino IDE copied a template function's declaration incorrectly; the USB check now lives in its own file, `usb_detect.h`, which the IDE leaves alone.

## v0.15.0
- **Fixed compile error** "'enterSleep' / 'playClip' was not declared in this scope". The Arduino IDE's automatic function list missed them, so every function is now declared at the top of `Clipgotchi.ino` and the sketch no longer depends on the IDE guessing.
- **Charging shown on the player.** A ⚡ appears next to the battery while it charges and the % reads **Full** when done; Settings → Battery shows "Chg 62%" or "Full". The WiFi page shows "⚡ 62%", "Charging, 62% (3.95 V)" or "Plugged in, full".
- The board has no charging signal wired to the ESP32, so charging is worked out from the battery voltage (a jump when the cable goes in, then a steady climb) and from USB data when plugged into a computer. A computer is spotted instantly; a wall charger within about 2 minutes. Unplugging a full player is noticed once it drains a little.
- While charging, the % no longer jumps up from the charger lifting the voltage, Battery saver and Low warning stay off, and the pet says "Yum, power!".
- Battery test CSV has a 9th column, `charge` (0 on battery, 1 charging, 2 full). Tunable in `config.h`: `CHG_STEP_MV`, `CHG_FULL_MV`, `CHG_RISE_MV`.

## v0.14.1
- The "new version" screen wraps its notes at word boundaries; the Battery test menu no longer has a Back row (BACK leaves it).
- Online updates now look at `https://raw.githubusercontent.com/StevonS/clipgotchi/main/update.json`. They switch on once `update_key.h` has your public key (`python tools/make_update.py keygen`).

## v0.14.0
- **Online updates:** Settings › Update online joins the owner's home WiFi, checks `UPDATE_MANIFEST_URL`, shows what's new and installs after OK. Updates must be signed (ECDSA P-256) with the maker's key, match their SHA-256, be a Clipgotchi app image of the announced version, and have 30%+ battery. The USB and WiFi-page methods still work.
- `tools/make_update.py`: `keygen` (once) and `release` (signs a .bin and writes update.json).
- WiFi page, Device tab: **Home WiFi** card with Find networks, Save and Forget.
- Reset settings keeps the home WiFi and doesn't bring setup back.
- Start-up report shows whether online updates are ready.

## v0.13.0
- **First-start setup** on the player: hello, a power check (battery, plus a warm-up warning when the chip reads below 5 °C), pick a character, set the volume, connect a phone (or later), all set. Shows on a new player and after Ship reset; BACK on the first screen skips it.
- **Settings › Ship reset** (OK twice): fresh pet, no name, character back to Pixel, setup turned back on, then sleep. Keeps clips and settings.

## v0.12.0
- **Battery test (temporary):** Settings › Battery test, with Drain: play clips, Drain: home screen, Ship prep (stop at 25, 30, 40 or 50%) and Log charging. No sleeping while it runs; a CSV line every 30 s in `/battlog/`; a summary at the end. Drain tests stop at 3.40 V (about 5%) and then sleep, to protect the battery. Turn it off with `BATTERY_TEST 0` in `config.h`.
- WiFi page: a Battery tests card on the Device tab charts each run, with Download CSV and Delete.
- Links on the page are now green, so they're readable on the dark background.

## v0.11.0
- **Previews:** Settings > Clip list > Previews shows one clip at a time as a still from about a second in. The WiFi page shows a thumbnail for every clip.
- **Stars:** hold NEXT on a clip (in the list or while it plays) to star it, or tap the star on the WiFi page. *Stars only* makes random, auto-next and shuffle pick only starred clips. Saved as `/favs.txt`.
- **Playback:** Play order (A–Z, Newest, Shuffle), Loop clip, Show title, Button lock (hold BACK to unlock).
- **Pet:** a name (set on the WiFi page), Pet on/off (off: a plain player with a big clock), and Pet needs (Relaxed, Normal, Needy).
- **Screen:** Flip screen, and a clock on the home screen, set from the phone whenever the WiFi page opens.
- **Sound:** Max volume and Wake volume.
- **Battery:** Battery saver (below 20%: 30 s sleep, half the frames) and a Low warning level.
- **WiFi page:** settings grouped, plus the pet name; change the WiFi password; Erase all clips; Reset settings.
- BACK and NEXT now act when released, so they can also be held. WiFi upload moved to the top of the settings list.
- The page's timers stop cleanly after Finish.

## v0.10.0
- The WiFi page is now a control panel for the player, with four tabs:
  - **Clips:** choose several videos at once and convert them in one go, with a title for each. Duplicate names get a number added.
  - **Settings:** every player setting, saved as soon as it changes, plus a sound test.
  - **Character:** draw a custom pet (16×16 pixels). The other faces are made automatically and can be touched up. Saved to the SD card as `/pet.txt` and listed after the built-in pets.
  - **Device:** battery, storage, pet stats, version, a Finish button that turns WiFi off, and firmware updates.
- **Firmware updates over WiFi:** upload a `Clipgotchi.ino.bin` from the Device tab. Accepts only Clipgotchi app images, checks the whole file before switching, needs 30% battery or USB, and shows progress on the screen. Requires a partition scheme with OTA (see README section 8).
- Sound recording now reuses one player for every video in the queue, so a single tap covers them all.
- Start-up report shows whether WiFi updates are possible.

## v0.9.6
- Sound is now automatic: tapping **Convert and upload** starts recording the clip's sound straight away (phones only allow this right after a tap), while the quick direct read is tried at the same time. The Read sound and Upload without sound buttons are gone.
- More reliable recording: nothing else runs while it records, and a short or empty recording is retried once.

## v0.9.5
- Upload page: if the browser can't read a video's sound directly, a **Read sound** button records it by playing the clip once, silently. **Upload without sound** skips it.

## v0.9.4
- The upload page is never cached, so phones always get the current version.
- The upload page reports what the browser found in a video's sound (sample rate, channels, loudness), to track down silent clips.

## v0.9.3
- Fixed: clips converted on a phone could come out silent. The upload page now does the sound conversion itself (mix, resample, filter, level) instead of relying on a browser audio feature that renders silence on some phones.

## v0.9.2
- Simpler upload page: just pick a video, give it a title and upload. The reference, start and length options are gone; videos longer than 60 seconds use the first 60.

## v0.9.1
- Settings → **Sound test** plays a short scale, to check the speaker circuit (works even with Beeps off).
- Serial Monitor prints each clip's audio as it plays, and says why if there is none (no audio, PSRAM off, or silent).
- The upload page says when a video's sound couldn't be read, instead of quietly saving a silent clip.

## v0.9.0
- Fixed: WiFi upload closed itself as soon as your phone opened the page. The idle timer was compared against a time taken earlier in the same loop.
- Fixed: the same timer mistake could make the player fall asleep right after a clip finished.
- Added version numbers (here, in Settings, in Serial Monitor and on the upload page).

## v0.8.0
- Battery percentage works like a phone's: smoothed, ignores the dips from playback and WiFi, only goes down while in use, goes up after charging, and is kept through sleep.
- The low-battery check uses the smoothed reading, so a WiFi dip can't trigger "Charge me!".
- Lower WiFi transmit power (`WIFI_TX_POWER`) to avoid resets from the start-up surge.
- Serial Monitor shows why the board last reset, and WiFi status messages.

## v0.7.2
- Buttons mapped to your wiring: VOL+ step 0, BACK step 1, OK step 2, NEXT step 3, VOL− on its own pin (D1, also the wake button).
- The button that wakes the player is ignored until released, so waking doesn't also count as a press.

## v0.7.1
- `TFT_INVERT` setting for screens whose colours look like a negative.
- `TFT_INIT` now defaults to the newer screen panel (`INITR_MINI160x80_PLUGIN`).

## v0.7.0
- Button remapping in `config.h` (`LADDER_STEP_0`–`3`, `DIRECT_BUTTON`). `DEBUG_LADDER` prints which button each press maps to.

## v0.6.0
- Fixed the Arduino IDE compile error ("'Btn' does not name a type"): shared types moved to `types.h`, the upload page to `webpage.h`.

## v0.5.0
- Character picker: Pixel, Mochi, Bolt and Ollie (Settings → Character).

## v0.4.0
- Breadboard testing: `HAS_BUTTON_LADDER`, `HAS_BATTERY_SENSE`, Serial Monitor controls and a start-up report.

## v0.3.0
- WiFi upload opens by itself (captive portal), with QR codes on the screen to join and to open the page.

## v0.2.0
- The upload page converts normal videos in your browser.

## v0.1.0
- First version: home with the pet, clip list, settings, player, WiFi upload and deep sleep.
