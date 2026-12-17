# Clipgotchi

A pocket pet that lives on a tiny screen and loves watching short clips. Watching clips keeps it happy and levels it up. Leave it alone too long and it gets bored.

Hardware: Seeed XIAO ESP32S3, Adafruit 0.96" 160×80 TFT with microSD (3533), a 32Ω speaker on a 2N3904, 5 buttons, an 820 mAh LiPo. Wiring follows the diagram from the build notes. All pins are set in `config.h`.

## 1. Set up the Arduino IDE

1. **Boards Manager:** install **esp32 by Espressif Systems**, version **3.x**.
2. **Library Manager:** install these three:
   - Adafruit ST7735 and ST7789 Library (this also installs Adafruit GFX)
   - Adafruit GFX Library
   - JPEGDEC by Larry Bank
3. **Tools menu:**
   - Board: **XIAO_ESP32S3**
   - PSRAM: **OPI PSRAM** (required, because clips are loaded into PSRAM)
   - USB CDC On Boot: **Enabled**
   - Partition Scheme: **8M with spiffs (3MB APP/1.5MB SPIFFS)**, or any scheme with two app slots. Needed for firmware updates over WiFi (section 8). The start-up report says `Updates: WiFi update ready` when it's right.
4. Open `Clipgotchi.ino` and upload.

Flash every player this way once by USB before you give it away. After that, updates can go over WiFi.

## 1b. Testing on a breadboard

The firmware runs with any mix of parts connected. In `config.h`:

| Not wired yet | Set | What happens |
|---|---|---|
| VOL−, VOL+, BACK, NEXT ladder | `HAS_BUTTON_LADDER 0` | Those buttons are ignored. Otherwise the floating D0 pin makes phantom presses |
| Battery divider (R8, R9) | `HAS_BATTERY_SENSE 0` | It assumes USB power. Otherwise a floating D3 can look like a flat battery and keep putting it to sleep |
| Screen | nothing | Everything still runs, with no picture |
| SD card | nothing | It shows "No SD card" |
| Speaker | nothing | Silent |
| BC327 power switch | nothing | Wire the screen's Vin straight to 3V3 for now |
| Battery | nothing | Runs from USB |

**Serial Monitor** (115200 baud) shows a start-up report: PSRAM, SD card, battery and button readings. With `SERIAL_CONTROLS 1` you can type to press buttons that aren't wired yet: `w` VOL+/up, `s` VOL−/down, `a` BACK, `d` NEXT, `e` OK, `l` hold OK (sleep), `?` help.

**Sleep:** only the OK button can wake it. Until OK is wired, press the reset button on the XIAO to wake it. Set *Sleep after* to 5 min so it doesn't keep dozing off while you work.

**If an upload fails because the board is asleep:** press OK or reset, then upload again. If that doesn't work, hold the XIAO's BOOT button while plugging in USB.

## 2. Prepare the SD card

- A 32 GB card usually comes formatted as **FAT32**, which is what the ESP32 needs. If yours is exFAT, reformat it as FAT32.
- Make a folder called `clips` at the top of the card. The player also creates it on first boot.
- Copy `.tclp` files into `/clips`, or upload them over WiFi (see step 4).

## 3. Make clips

You need Python 3 and [ffmpeg](https://ffmpeg.org).

```
python tools/make_clip.py movie.mp4 --start 1:23 --duration 12 --title "Get out of my swamp" --ref "Shrek (2001)"
python tools/make_clip.py *.mp4 -o converted/
```

- `--title` is the name shown in the clip list. `--ref` is the caption shown for the first couple of seconds.
- Defaults: 15 fps, 15 seconds, cropped to fill the screen. Use `--fit letterbox` to show the whole frame with bars instead.
- A 12-second clip comes out at roughly 0.3–1 MB, so a 32 GB card holds tens of thousands.
- Audio is converted to 8 kHz, 8-bit mono and filtered for a tiny speaker.

## 4. Controls

| Button | Home | Clip list | Settings | Playing |
|---|---|---|---|---|
| **OK** (play) | Open clips | Play | Change value | Pause / resume |
| **VOL+** | Pet it | Up | Up | Volume up |
| **VOL−** | Surprise clip | Down | Down | Volume down |
| **NEXT** | Settings | Random clip | Change value | Next clip |
| **BACK** | Stats view | Home | Save and home | Back to list |
| **Hold NEXT** | | Star / unstar | | Star / unstar |
| **Hold BACK** | | | | Unlock (with Button lock on) |
| **Hold OK** | Sleep | Sleep | Sleep | Sleep |

OK, BACK and NEXT act when you let go, so holding them can do something else. It also falls asleep on its own after the time set in Settings. Press OK to wake it.

## 5. Settings

**WiFi upload** is first in the list. The player starts its own network, `Clipgotchi-XXXX`, and shows two QR codes that swap every 6 seconds: scan the first to join (the page should pop up by itself, like hotel WiFi), or the second to open it, or go to **192.168.4.1**. The password starts as `clips1234` and can be changed on the page's Device tab. Hold the phone 5–10 cm from the screen. Press BACK when you're done.

| Setting | What it does |
|---|---|
| Character | Pixel, Mochi, Bolt, Ollie, or your own from the WiFi page. Level and XP carry over. |
| Pet | Off makes it a plain clip player: no pet, hearts or levels, and a big clock on the home screen. |
| Pet needs | How fast it gets bored: Relaxed (half as fast), Normal, Needy (twice as fast). |
| Volume / Max volume | The volume can never go above Max volume. |
| Wake volume | *Last* keeps the volume you left it at; a number always wakes at that volume. |
| 8-bit sound, Beeps | Extra crunch; the button chirps. |
| Quality, Tint | Colour, Greyscale or Mono, with a Neutral, Pocket (green) or Amber tint. Applied while playing. |
| Flip screen | Turns the picture upside down, for holding it (or building the case) the other way round. |
| Clip list | *List* of titles, or *Previews*: one clip at a time as a still from about a second in. |
| Play order | A–Z, Newest first, or Shuffle (every clip once before any repeats). |
| Stars only | Random, auto-next and shuffle only pick starred clips. |
| Auto-next, Loop clip | Play the next one at the end; or repeat the same clip until you press NEXT. |
| Show title | The caption for the first couple of seconds of each clip. |
| Button lock | 4 seconds into a clip the buttons lock, so it doesn't skip in a pocket. Hold BACK to unlock. |
| Clock | 12 h, 24 h or Off. Set from the phone whenever the WiFi page opens. Shown on the home screen. |
| Sleep after | How long before it sleeps on its own. |
| Battery saver | Below 20%: sleeps after 30 s and plays half the frames. |
| Low warning | The pet asks to be charged once when the battery drops to this level. |
| Sound test, Battery, SD free, Reset pet, Version | Reset needs OK pressed twice. |

**About the clock:** it keeps time through sleep but not when switched off with the slide switch. The chip's sleep clock isn't very precise and can drift a few minutes a day; opening the WiFi page sets it again.

## 3b. The WiFi page

Settings > WiFi upload turns on the player's own network and shows two QR codes: scan the first to join, the second to open the page (or go to http://192.168.4.1).

- **Clips:** every clip on the player is listed with a thumbnail and a star you can tap. Pick one or several videos, edit their titles, and press *Convert and upload*. Each video is converted on the phone and sent to the player, one after another. If the browser can't read a video's sound directly, it plays the video silently and records it, so that takes about as long as the clip. Keep the screen on and stay on the page until they're all done. Clips on the player can be deleted here, and ready-made `.tclp` files uploaded.
- **Settings:** the same settings as on the player, in groups, plus the pet's **name**. Changes are saved straight away.
- **Character:** draw your own pet on a 16×16 grid, starting from a blank blob or one of the built-in pets. Draw the eyes with Eye white and Pupil on the two rows marked *eyes*, and the mouth on the row marked *mouth*. The happy, sad, blinking and asleep faces are made from that, and you can touch each one up. *Save to player* stores it on the SD card as `/pet.txt`; it appears after the built-in pets in Settings > Character. One custom character at a time.
- **Device:** battery, storage, the pet's stats, the clock, the firmware version, the **WiFi password**, *Erase all clips*, *Reset settings* (keeps the pet, clips, custom character and password), the firmware update box, and *Finish*, which turns WiFi off.

## 5a. First-start setup and Ship reset

The first time a player starts (and after a **Ship reset**), it shows a short setup instead of the home screen:

1. **Hello:** OK to start, or BACK to skip setup.
2. **Power:** the battery level, and what to do. If the chip's temperature sensor reads below 5 °C (it has been out in the cold), the pet says to let it warm up for an hour before charging. The sensor is inside the chip, so it's a rough guide.
3. **Pick a buddy:** VOL+/VOL− to flip through the characters, OK to choose.
4. **How loud?** VOL+/VOL− with a test beep, OK when it's right.
5. **Phone:** OK starts WiFi upload, to add clips and set the clock; NEXT skips. After WiFi it comes back here.
6. **All set:** OK goes to the clips (or home if there are none).

BACK steps back a screen. If it falls asleep half-way, setup starts again when it wakes, until it's finished.

**Getting a player ready to give away:** load its clips, run *Battery test › Ship prep* if you want it at shipping charge, then **Settings › Ship reset** (press OK twice). That gives it a fresh pet and no name, sets the character back to Pixel, turns setup back on, and puts it to sleep. Clips and your settings stay. Then slide the switch off and box it.

Flashing this version onto a player for the first time also shows setup once (BACK skips it).

## 5b. Battery test (temporary)

**Settings › Battery test** runs the battery down or logs a charge, without ever sleeping, and writes a line every 30 seconds to `/battlog/runNNN.csv` on the SD card: time, voltage (raw and corrected), battery %, and how many clips have played.

| Test | What it does | Ends |
|---|---|---|
| Drain: play clips | Plays every clip in turn, non-stop, at your current volume and settings | At 3.40 V (about 5%), then sleeps |
| Drain: home screen | Sits on a status screen, screen on | At 3.40 V (about 5%), then sleeps |
| Ship prep | Plays clips until the battery reaches the *Ship target* (25, 30, 40 or 50%) | At the target, then sleeps |
| Log charging | Plug in USB first; logs the charge | When it has stayed at 4.15 V+ for 30 minutes |

Press BACK during clips, or hold BACK on the status screen, to stop early (the log is kept). Each finished test shows a summary: how long, % and volts at start and end, and clips played. The WiFi page's **Device** tab charts every run and lets you download or delete the CSV files.

**Looking after the battery:** the drain tests stop at about 5% (3.40 V), well above the ~3.0 V where lithium cells start to be damaged, then the player goes into deep sleep, which draws almost nothing. Recharge within a few days. One or two full cycles to measure it are harmless; avoid running it flat over and over. The charger is a gentle 110 mA. For storage or shipping, about 30–50% is easiest on the cell: use *Ship prep*, then slide the switch off.

To remove the test from the firmware for the final players, set `BATTERY_TEST` to `0` in `config.h`.

## 6. The pet

- **Fun** (hearts) drops by 1 every 10 minutes, including while it sleeps. Watching a clip gives +15, and petting gives +2.
- You get **XP** for each clip watched most of the way through. Every 5 XP is a level.
- Its colour changes at Lv 5 (sky blue) and Lv 10 (gold, with a crown).
- Switching the player off with the slide switch pauses time for the pet. Only deep sleep keeps the clock running.

## 7. If something looks wrong

| Problem | Fix |
|---|---|
| Random pixels along the edges, or the picture is shifted | In `config.h`, switch `TFT_INIT` between `INITR_MINI160x80_PLUGIN` (newer boards, the default) and `INITR_MINI160x80` (older boards) |
| Colours look like a photo negative (white background) | Set `TFT_INVERT` to `1`, and if that is still wrong, `0` |
| Picture is upside down | Change `TFT_ROTATION` to `1` |
| A button does the wrong thing | Set `DEBUG_LADDER 1`, open Serial Monitor and press each button: it prints the step and the button it maps to. Fix the mapping with `LADDER_STEP_0`–`LADDER_STEP_3` and `DIRECT_BUTTON` in `config.h`, or the `LADDER_STEP*_MAX` values if your resistors differ |
| "No SD card" | Reformat as FAT32, then check the SD CS (CCS) wire and that D5 turns the screen power on |
| Audio is too quiet or buzzy | Turn off 8-bit sound and raise the volume. Some buzz is normal with a PWM speaker |
| WiFi upload closes, or the phone can't join | Open Serial Monitor and try again. If it restarts and the report says *Reset: BROWNOUT*, the power supply is dipping when WiFi starts: fix loose or breadboard power wiring, or lower `WIFI_TX_POWER`. The WiFi lines show when the network starts and when a phone joins |
| Video stutters | Use `--quality 8` or `--fps 12` when converting |

## Files

- `version.h`, `CHANGELOG.md`: the firmware version and what changed in each one

- `Clipgotchi.ino`: pages, player, WiFi upload, sleep
- `config.h`: pins and tuning
- `pet.h`: the pets. Each is a 16×16 grid of letters (k outline, b body, a accent and so on), so you can draw your own original characters and add them to the `PETS` list
- `qr.h`: built-in QR code generator (no extra library needed)
- `types.h`, `webpage.h`: shared types and the upload page
- `tools/make_clip.py`: video converter

The `.tclp` format is a 128-byte header, then the whole audio track as 8-bit PCM, then each frame as a 4-byte length followed by a JPEG. `make_clip.py` has the details.

## 8. Firmware updates over WiFi

For when a player is already with a friend and needs a fix.

**Making the update file (you):**
1. Change `FW_VERSION` in `version.h` (for example to `0.10.1`).
2. In the Arduino IDE: **Sketch > Export Compiled Binary**, with the same Tools settings you flash with (partition scheme included).
3. Open the sketch folder's `build/esp32.esp32.XIAO_ESP32S3/` folder and send your friend **`Clipgotchi.ino.bin`**. Not the `.merged.bin`, `.bootloader.bin` or `.partitions.bin`: the player refuses those.

**Installing it (your friend):**
1. Charge the player above 30% or plug it in.
2. Turn on WiFi upload, open the page, go to **Device > Firmware update**, pick the `.bin` file and press *Install update*.
3. The screen shows a progress bar. When it finishes, the player restarts on the new version. Clips, settings, the pet and the custom character are all kept.

**Safety checks:** the player only accepts a file that is a real app image *and* contains Clipgotchi firmware, checks it's complete before switching to it, and refuses to start below 30% battery. Until the new version has been fully received and checked, the old one stays in charge, so a dropped connection or a wrong file changes nothing. If a new version has a bug that stops it starting at all, the fix is a USB flash, so test each update on your own player first.

## 8b. Online updates (over the internet)

A third way to update, on top of USB and the WiFi page's update box (both still work). Your friend saves their home WiFi once on the WiFi page (**Device › Home WiFi**); after that **Settings › Update online** joins it, checks for a newer version, shows what's new and, after they press OK, downloads and installs it.

**Safety:** every online update is **signed** with a private key that only you have. The player installs a download only if its signature checks out against your public key (built into the firmware), its SHA-256 matches, it's a Clipgotchi app image of the version announced, and the battery is 30%+ or on USB. Otherwise nothing changes and the old firmware stays. Because the signature is what's trusted, a tampered connection can't push anything.

### One-time setup (you)

1. `pip install cryptography`
2. In the Clipgotchi folder: `python tools/make_update.py keygen`
   - This creates `tools/update_signing_key.pem`. It is **secret**: back it up (a USB stick, a password manager), and never commit or share it. It's listed in `tools/.gitignore`.
   - It writes your public key into `update_key.h`.
   - **If you lose the key,** players can't take online updates any more until they're re-flashed by USB with a new one.
3. The releases live in the public GitHub repository **StevonS/clipgotchi**, and `UPDATE_MANIFEST_URL` in `config.h` already points at its `update.json`.
4. Flash every player by USB with these files (OTA partition scheme, section 2). The start-up report then says `Online:  ready`.

### Each new version (you)

1. Raise `FW_VERSION` in `version.h`, then **Sketch › Export Compiled Binary**.
2. On GitHub (github.com/StevonS/clipgotchi): **Releases › Draft a new release**, tag it `v0.14.1` (say), attach `Clipgotchi.ino.bin` from the `build/...` folder, and publish. Copy the file's download link.
3. Sign it:
   `python tools/make_update.py release build/esp32.esp32.XIAO_ESP32S3/Clipgotchi.ino.bin --url <that link> --notes "What's new, in one line"`
   It refuses the wrong file, or a file whose version doesn't match.
4. Commit the new `update.json` to the repository's main branch. Players see it within about 5 minutes (GitHub caches the raw file).

To test, update your own player first. If a version turns out broken, publish a fixed one with a higher number; players only ever move forward.

### Notes

- The home WiFi password is stored on the player. *Forget* on the Device tab erases it, and *Reset settings* keeps it.
- Online updates are off until both `update_key.h` has a key and `UPDATE_MANIFEST_URL` is set. Until then the row says *Off*.
- Home WiFi must be 2.4 GHz (the ESP32 can't use 5 GHz).
