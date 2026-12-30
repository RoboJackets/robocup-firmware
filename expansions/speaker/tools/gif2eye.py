# gif2eye.py  -  usage: python gif2eye.py input.gif output.eye [threshold] [--dither]
import sys, struct
try:
    from PIL import Image, ImageSequence
except ImportError:
    sys.exit("Pillow is required: pip install -r tools/requirements.txt")

src, dst = sys.argv[1], sys.argv[2]
thresh = int(sys.argv[3]) if len(sys.argv) > 3 and sys.argv[3].isdigit() else 128
dither = "--dither" in sys.argv

gif = Image.open(src)
frames, delays = [], []
for f in ImageSequence.Iterator(gif):
    delays.append(f.info.get("duration", 50))
    img = f.convert("L").resize((128, 64), Image.LANCZOS)
    if dither:
        img = img.convert("1")  # Floyd-Steinberg by default
    else:
        img = img.point(lambda p: 255 if p > thresh else 0).convert("1")
    frames.append(img)

delay = round(sum(delays) / len(delays))   # fixed rate: average GIF frame delay

with open(dst, "wb") as out:
    out.write(b"EYE1" + struct.pack("<HH", len(frames), delay))
    for img in frames:
        px = img.load()
        for page in range(8):
            for x in range(128):
                b = 0
                for bit in range(8):
                    if px[x, page * 8 + bit]:   # white pixel = lit
                        b |= 1 << bit
                out.write(bytes([b]))

print(f"{len(frames)} frames, {delay} ms/frame -> {dst}")