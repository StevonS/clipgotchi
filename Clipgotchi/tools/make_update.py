#!/usr/bin/env python3
"""
Clipgotchi online updates: write update.json for a new firmware release.
Needs only Python 3 (no extra packages).

  python tools/make_update.py release path/to/Clipgotchi.ino.bin \
      --url https://github.com/StevonS/clipgotchi/releases/download/v0.16.0/Clipgotchi.ino.bin \
      --notes "Fixes the clock"

Writes update.json at the top of the git repo (or --out). Upload the .bin to
that URL as a GitHub release asset, then commit update.json to main.

Players trust updates because they only talk to servers with a real HTTPS
certificate (GitHub's), so keep two-factor sign-in on the GitHub account.
"""
import argparse, datetime, hashlib, json, os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
# update.json belongs at the top of the git repository (UPDATE_MANIFEST_URL in
# config.h points at <repo>/main/update.json); outside a repo, next to the sketch.
REPO = os.path.dirname(ROOT) if os.path.isdir(os.path.join(os.path.dirname(ROOT), ".git")) else ROOT

def release(a):
    data = open(a.bin, "rb").read()
    if len(data) < 64 or data[0] != 0xE9 or data[32:36] != bytes([0x32, 0x54, 0xCD, 0xAB]):
        sys.exit("That isn't an app firmware image. Use Clipgotchi.ino.bin from Sketch > Export Compiled Binary\n"
                 "(not the .merged.bin, .bootloader.bin or .partitions.bin).")
    m = re.search(rb"CLIPGOTCHI-FW:([ -~]{1,15})\x00", data)
    if not m: sys.exit("No Clipgotchi version marker in that file: is it the right .bin?")
    version = m.group(1).decode()
    if a.version and a.version != version:
        sys.exit(f"The file says v{version}, not v{a.version}. Did you export after changing version.h?")
    if not a.url.startswith("https://"): sys.exit("--url must start with https:// (players refuse anything else).")
    man = {"version": version, "url": a.url, "size": len(data), "sha256": hashlib.sha256(data).hexdigest(),
           "notes": "".join(ch for ch in (a.notes or "") if ch not in "\"\\" and " " <= ch <= "~")[:120],
           "date": datetime.date.today().isoformat()}
    with open(a.out, "w") as f: json.dump(man, f, indent=2); f.write("\n")
    print(f"v{version}: {len(data)} bytes. Wrote {a.out}")
    print("Next: make sure the .bin is at the --url, then commit and push update.json.")

p = argparse.ArgumentParser(description="Clipgotchi online update manifest")
sub = p.add_subparsers(dest="cmd", required=True)
r = sub.add_parser("release", help="check a firmware .bin and write update.json")
r.add_argument("bin"); r.add_argument("--url", required=True); r.add_argument("--notes", default="")
r.add_argument("--version", help="optional: check the file is this version")
r.add_argument("--out", default=os.path.join(REPO, "update.json"))
r.set_defaults(fn=release)
a = p.parse_args(); a.fn(a)
