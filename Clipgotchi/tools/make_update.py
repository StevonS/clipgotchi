#!/usr/bin/env python3
"""
Clipgotchi online updates: make your signing key, and sign each release.

  pip install cryptography

  1. Once:   python tools/make_update.py keygen
             Makes tools/update_signing_key.pem (SECRET: back it up, never share
             or commit it) and writes its public half into update_key.h.
             Then flash every player by USB with that update_key.h.

  2. Each release:
     python tools/make_update.py release path/to/Clipgotchi.ino.bin \
         --url https://github.com/YOU/clipgotchi/releases/download/v0.14.1/Clipgotchi.ino.bin \
         --notes "Fixes the clock"
     Writes update.json at the top of the git repo (or --out). Upload the .bin
     to that URL and publish update.json at UPDATE_MANIFEST_URL (config.h).

If the signing key is lost, players can't take online updates any more until
they're flashed by USB with a new key. Keep a backup.
"""
import argparse, base64, datetime, hashlib, json, os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
# update.json belongs at the top of the git repository (UPDATE_MANIFEST_URL in
# config.h points at <repo>/main/update.json); outside a repo, next to the sketch.
REPO = os.path.dirname(ROOT) if os.path.isdir(os.path.join(os.path.dirname(ROOT), ".git")) else ROOT
DEFAULT_KEY = os.path.join(HERE, "update_signing_key.pem")

def need_crypto():
    try:
        from cryptography.hazmat.primitives import hashes, serialization
        from cryptography.hazmat.primitives.asymmetric import ec
        return hashes, serialization, ec
    except ImportError:
        sys.exit("This needs the 'cryptography' package:  pip install cryptography")

def keygen(a):
    hashes, serialization, ec = need_crypto()
    if os.path.exists(a.key) and not a.force:
        sys.exit(f"{a.key} already exists. Players already flashed trust it; making a new one\n"
                 "means they can only be updated by USB again. Use --force if you really mean it.")
    k = ec.generate_private_key(ec.SECP256R1())
    with open(a.key, "wb") as f:
        f.write(k.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8, serialization.NoEncryption()))
    try: os.chmod(a.key, 0o600)
    except OSError: pass
    pub = k.public_key().public_bytes(serialization.Encoding.PEM, serialization.PublicFormat.SubjectPublicKeyInfo).decode()
    lines = '\n'.join('  "' + l + '\\n"' for l in pub.strip().splitlines())
    h = ("// ============================================================================\n"
         "//  The public key that online updates must be signed with.\n"
         "//  Made by:  python tools/make_update.py keygen\n"
         "// ============================================================================\n"
         "#pragma once\n#define UPDATE_PUBKEY_PEM \\\n" + lines.replace('\n', ' \\\n') + "\n")
    with open(a.header, "w") as f: f.write(h)
    print(f"Signing key:  {a.key}   <- SECRET. Back it up somewhere safe; don't commit or share it.")
    print(f"Public key:   written into {a.header}. Flash every player once by USB with it.")

def release(a):
    hashes, serialization, ec = need_crypto()
    data = open(a.bin, "rb").read()
    if len(data) < 64 or data[0] != 0xE9 or data[32:36] != bytes([0x32, 0x54, 0xCD, 0xAB]):
        sys.exit("That isn't an app firmware image. Use Clipgotchi.ino.bin from Sketch > Export Compiled Binary\n"
                 "(not the .merged.bin, .bootloader.bin or .partitions.bin).")
    m = re.search(rb"CLIPGOTCHI-FW:([ -~]{1,15})\x00", data)
    if not m: sys.exit("No Clipgotchi version marker in that file: is it the right .bin?")
    version = m.group(1).decode()
    if a.version and a.version != version:
        sys.exit(f"The file says v{version}, not v{a.version}. Did you export after changing version.h?")
    if not os.path.exists(a.key): sys.exit(f"No signing key at {a.key}. Run 'keygen' first (once).")
    key = serialization.load_pem_private_key(open(a.key, "rb").read(), password=None)
    sig = key.sign(data, ec.ECDSA(hashes.SHA256()))
    man = {"version": version, "url": a.url, "size": len(data), "sha256": hashlib.sha256(data).hexdigest(),
           "sig": base64.b64encode(sig).decode(), "notes": "".join(ch for ch in (a.notes or "") if ch not in "\"\\" and " " <= ch <= "~")[:120],
           "date": datetime.date.today().isoformat()}
    with open(a.out, "w") as f: json.dump(man, f, indent=2); f.write("\n")
    print(f"v{version}: {len(data)} bytes, signed. Wrote {a.out}")
    print("Next: upload the .bin to the --url, then publish update.json at UPDATE_MANIFEST_URL.")

p = argparse.ArgumentParser(description="Clipgotchi online update signing")
sub = p.add_subparsers(dest="cmd", required=True)
g = sub.add_parser("keygen", help="make the signing key (once)")
g.add_argument("--key", default=DEFAULT_KEY); g.add_argument("--header", default=os.path.join(ROOT, "update_key.h"))
g.add_argument("--force", action="store_true"); g.set_defaults(fn=keygen)
r = sub.add_parser("release", help="sign a firmware .bin and write update.json")
r.add_argument("bin"); r.add_argument("--url", required=True); r.add_argument("--notes", default="")
r.add_argument("--version", help="optional: check the file is this version")
r.add_argument("--key", default=DEFAULT_KEY); r.add_argument("--out", default=os.path.join(REPO, "update.json"))
r.set_defaults(fn=release)
a = p.parse_args(); a.fn(a)
