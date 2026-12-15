#!/usr/bin/env python3
"""
Convert a video into the compact MJPEG container that the firmware plays.

    python3 tools/make_video_bin.py input.mp4 video.bin [--quality 80] [--width 480] [--height 270] [--thresh 0.6]

Requires: ffmpeg on PATH, plus `pip install opencv-python numpy`.

Container layout (all little-endian), read in place from flash by the firmware:
    u32 magic  'MJV1' (0x3156564D)
    u16 width
    u16 height
    u16 fps          (frames per second, integer)
    u16 reserved
    u32 frame_count
    frame_count x { u32 offset_from_file_start, u32 length }
    ...JPEG data (each blob 4-byte aligned)...

Frames that are visually almost identical to the previous kept frame are not stored
again: their index entry simply points at the previous JPEG. Slide-style videos shrink a lot.
"""
import argparse, struct, subprocess, sys
import numpy as np
import cv2


def probe_fps(path):
    out = subprocess.check_output(
        ["ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries",
         "stream=r_frame_rate", "-of", "csv=p=0", path], text=True).strip()
    n, d = out.split("/")
    return float(n) / float(d)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("input")
    ap.add_argument("output")
    ap.add_argument("--width", type=int, default=480)
    ap.add_argument("--height", type=int, default=270)
    ap.add_argument("--quality", type=int, default=80, help="JPEG quality 1-100")
    ap.add_argument("--thresh", type=float, default=0.6,
                    help="mean abs gray difference below which a frame reuses the previous one")
    a = ap.parse_args()

    fps = probe_fps(a.input)
    fps_i = int(round(fps))
    if abs(fps - fps_i) > 0.01:
        print(f"warning: source fps {fps} is not an integer, rounding to {fps_i}", file=sys.stderr)

    W, H = a.width, a.height
    cmd = ["ffmpeg", "-v", "error", "-i", a.input, "-vf",
           f"scale={W}:{H}:flags=lanczos", "-pix_fmt", "bgr24", "-f", "rawvideo", "-"]
    proc = subprocess.Popen(cmd, stdout=subprocess.PIPE)
    fsize = W * H * 3

    blobs, index = [], []          # index[i] = blob number for frame i
    last_gray = None
    while True:
        buf = proc.stdout.read(fsize)
        if len(buf) < fsize:
            break
        frame = np.frombuffer(buf, np.uint8).reshape(H, W, 3)
        gray = cv2.cvtColor(frame, cv2.COLOR_BGR2GRAY).astype(np.int16)
        if last_gray is not None and np.abs(gray - last_gray).mean() < a.thresh:
            index.append(len(blobs) - 1)
            continue
        ok, jpg = cv2.imencode(".jpg", frame, [
            cv2.IMWRITE_JPEG_QUALITY, a.quality,
            cv2.IMWRITE_JPEG_PROGRESSIVE, 0,      # JPEGDEC only handles baseline
            cv2.IMWRITE_JPEG_OPTIMIZE, 1])
        assert ok
        blobs.append(jpg.tobytes())
        index.append(len(blobs) - 1)
        last_gray = gray
    proc.wait()

    n = len(index)
    header_size = 16 + 8 * n
    offsets, pos = [], header_size
    for b in blobs:
        offsets.append(pos)
        pos += (len(b) + 3) & ~3

    with open(a.output, "wb") as f:
        f.write(struct.pack("<IHHHHI", 0x3156564D, W, H, fps_i, 0, n))
        for i in index:
            f.write(struct.pack("<II", offsets[i], len(blobs[i])))
        for b in blobs:
            f.write(b + b"\0" * (-len(b) & 3))

    total = header_size + sum((len(b) + 3) & ~3 for b in blobs)
    print(f"{n} frames @ {fps_i} fps ({n / fps_i:.1f} s), {len(blobs)} unique JPEGs, "
          f"{total / 1e6:.2f} MB -> {a.output}")


if __name__ == "__main__":
    main()
