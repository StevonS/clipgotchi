#!/usr/bin/env python3
"""
make_clip.py — turn normal videos into Clipgotchi .tclp clips.

Needs ffmpeg on your PATH (https://ffmpeg.org).

Examples
  python make_clip.py shrek.mp4 --title "Get out of my swamp" --ref "Shrek (2001)"
  python make_clip.py clip.mp4 --start 1:23 --duration 12
  python make_clip.py *.mp4 -o out/            # batch: titles come from file names

.tclp layout (little-endian)
  128-byte header: "TCLP", version, fps, width, height, frames,
                   audio rate, audio bytes, title[40], ref[40], padding
  audio:  unsigned 8-bit mono PCM (all of it, so the player can load it at once)
  frames: for each frame, a 4-byte length then a baseline JPEG
"""
import argparse
import pathlib
import struct
import subprocess
import sys
import tempfile

W, H = 160, 80
HEADER = struct.Struct("<4sBBHHIII40s40s26x")
assert HEADER.size == 128


def run(cmd):
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    return r.returncode == 0, r.stderr.decode(errors="replace")


def fixed(text, n=40):
    b = text.encode("ascii", "replace")[:n]   # the device font is plain ASCII
    return b


def convert(src, dst, title, ref, fps, start, duration, quality, rate, fit):
    timing = []
    if start:
        timing += ["-ss", str(start)]
    if duration:
        timing += ["-t", str(duration)]

    if fit == "crop":
        scale = f"scale={W}:{H}:force_original_aspect_ratio=increase,crop={W}:{H}"
    else:  # letterbox
        scale = (f"scale={W}:{H}:force_original_aspect_ratio=decrease,"
                 f"pad={W}:{H}:(ow-iw)/2:(oh-ih)/2:black")

    with tempfile.TemporaryDirectory() as td:
        td = pathlib.Path(td)
        ok, err = run(["ffmpeg", "-v", "error", "-y", *timing, "-i", str(src),
                       "-vf", f"fps={fps},{scale},format=yuvj420p",
                       "-q:v", str(quality), str(td / "f%05d.jpg")])
        if not ok:
            raise RuntimeError(f"video conversion failed:\n{err}")
        frames = sorted(td.glob("f*.jpg"))
        if not frames:
            raise RuntimeError("no frames came out — is the start time past the end?")

        # Tiny speakers can't do bass: cut lows and highs, then even out the loudness.
        ok, _ = run(["ffmpeg", "-v", "error", "-y", *timing, "-i", str(src), "-vn",
                     "-af", "highpass=f=250,lowpass=f=3400,dynaudnorm",
                     "-ac", "1", "-ar", str(rate), "-f", "u8", str(td / "a.raw")])
        audio = (td / "a.raw").read_bytes() if ok and (td / "a.raw").exists() else b""
        # Keep audio the same length as the video.
        want = len(frames) * rate // fps
        audio = audio[:want] + b"\x80" * max(0, want - len(audio))

        with open(dst, "wb") as out:
            out.write(HEADER.pack(b"TCLP", 1, fps, W, H, len(frames), rate, len(audio),
                                  fixed(title), fixed(ref)))
            out.write(audio)
            for f in frames:
                data = f.read_bytes()
                out.write(struct.pack("<I", len(data)))
                out.write(data)

    size = pathlib.Path(dst).stat().st_size
    print(f"{dst}: {len(frames)} frames at {fps} fps, {len(frames)/fps:.1f} s, {size/1024:.0f} KB")


def main():
    p = argparse.ArgumentParser(description="Make Clipgotchi .tclp clips from videos")
    p.add_argument("inputs", nargs="+", help="video file(s)")
    p.add_argument("-o", "--out", help="output file (one input) or folder (several)")
    p.add_argument("--title", help="name shown in the clip list (default: file name)")
    p.add_argument("--ref", default="", help="what it references, shown when it starts")
    p.add_argument("--fps", type=int, default=15, help="frames per second (default 15)")
    p.add_argument("--start", help="start time, e.g. 83 or 1:23")
    p.add_argument("--duration", type=float, default=15, help="seconds to keep (default 15)")
    p.add_argument("--quality", type=int, default=5, help="JPEG quality 2 (best) to 15 (smallest)")
    p.add_argument("--rate", type=int, default=8000, help="audio sample rate (default 8000)")
    p.add_argument("--fit", choices=["crop", "letterbox"], default="crop",
                   help="fill the screen and crop, or show bars (default crop)")
    a = p.parse_args()

    if not 1 <= a.fps <= 30:
        sys.exit("fps must be 1-30")
    many = len(a.inputs) > 1
    if many and a.title:
        sys.exit("--title only works with one input; titles come from file names in batch mode")
    out_dir = pathlib.Path(a.out) if (a.out and many) else None
    if out_dir:
        out_dir.mkdir(parents=True, exist_ok=True)

    failed = 0
    for src in a.inputs:
        src = pathlib.Path(src)
        title = a.title or src.stem.replace("_", " ")
        if out_dir:
            dst = out_dir / (src.stem + ".tclp")
        elif a.out:
            dst = pathlib.Path(a.out)
        else:
            dst = src.with_suffix(".tclp")
        try:
            convert(src, dst, title, a.ref, a.fps, a.start, a.duration, a.quality, a.rate, a.fit)
        except Exception as e:  # keep going in batch mode
            failed += 1
            print(f"{src}: {e}", file=sys.stderr)
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
