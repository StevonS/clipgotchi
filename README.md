# Clipgotchi

A tiny ESP32 clip player with a pet living inside. It plays short video clips on a 0.96" colour screen, and a little Tamagotchi-style pet on the home screen gets happier the more clips you watch together.

Clips are added from a phone over the player's own WiFi network: the phone converts videos in the browser and sends them across. The same WiFi page changes settings, stars clips, draws custom characters and installs updates.

## What's here

| Path | What it is |
|---|---|
| `Clipgotchi/` | The Arduino sketch: open `Clipgotchi.ino` in the Arduino IDE. Its `README.md` covers parts, wiring, setup, controls and every feature. |
| `Clipgotchi/tools/make_clip.py` | Converts videos to `.tclp` clips on a computer (the WiFi page does this on a phone too). |
| `Clipgotchi/tools/make_update.py` | Makes the update signing key (once) and signs each release. |
| `Clipgotchi/tools/pets.py` | Generates the built-in pets in `pet.h`. |
| `update.json` | Appears here with the first release: the players read it to find new versions. |

## Hardware

Seeed XIAO ESP32-S3, Adafruit 3533 (0.96" 160×80 colour TFT with microSD), a small speaker driven through a transistor, five buttons, an 820 mAh LiPo and a slide switch. Full parts list and wiring: `Clipgotchi/README.md`.

## Charging

The board's charger isn't wired to the ESP32, so the player works out charging from the battery voltage and USB data: ⚡ while charging, **Full** when done. On a computer it shows at once; on a wall charger it takes about 2 minutes. Thresholds are in `Clipgotchi/config.h` (`CHG_*`).

## Building

Arduino IDE with the ESP32 boards package (3.x). Board **XIAO_ESP32S3**, PSRAM **OPI PSRAM**, USB CDC On Boot **Enabled**, Partition Scheme **8M with spiffs (3MB APP/1.5MB SPIFFS)**. Libraries: Adafruit ST7735 and ST7789, Adafruit GFX, JPEGDEC.

## Updates

Players can be updated three ways: by USB, by uploading a `.bin` on the WiFi page, or **online**, over the owner's home WiFi, from this repository's releases.

Online updates must be signed with the maker's private key. The public key is built into the firmware (`update_key.h`); the private key never goes in this repository (`.gitignore` blocks `*.pem`). A player refuses any download whose signature, checksum or version doesn't check out, so nothing unsigned can be installed even over a tampered connection.

### Publishing a release

1. Raise `FW_VERSION` in `Clipgotchi/version.h`, then **Sketch › Export Compiled Binary** in the Arduino IDE.
2. **Releases › Draft a new release** here, tag it (e.g. `v0.14.2`), attach `Clipgotchi.ino.bin` from the sketch's `build/...` folder, and publish. Copy the file's download link.
3. From the repository folder:
   ```
   python Clipgotchi/tools/make_update.py release <path to Clipgotchi.ino.bin> --url <download link> --notes "What's new"
   ```
   This writes `update.json` at the top of the repository.
4. Commit and push `update.json`. Players see the new version within about 5 minutes.

The one-time key setup is in `Clipgotchi/README.md`, section 8b.
