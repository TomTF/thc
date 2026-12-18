# Combines the rendered PGM images of one folder into one overview image
# (OLED look, 4x scale). Usage: python sheet.py out/en out/overview_en.png
import glob, os, sys
from PIL import Image, ImageDraw
src = sys.argv[1] if len(sys.argv) > 1 else "out/en"
dst = sys.argv[2] if len(sys.argv) > 2 else os.path.join(src, "overview.png")
files = sorted(glob.glob(os.path.join(src, "*.pgm")))
S, PAD, LAB = 4, 16, 18
cols = 3; rows = (len(files) + cols - 1) // cols
cw, ch = 128 * S + 2 * PAD, 64 * S + 2 * PAD + LAB
sheet = Image.new("RGB", (cols * cw, rows * ch), (40, 44, 48))
d = ImageDraw.Draw(sheet)
for i, f in enumerate(files):
    im = Image.open(f).convert("L").resize((128 * S, 64 * S), Image.NEAREST)
    col = Image.new("RGB", im.size, (6, 8, 10))
    col.paste((225, 238, 255), mask=im)
    x, y = (i % cols) * cw + PAD, (i // cols) * ch + PAD
    sheet.paste(col, (x, y + LAB))
    d.text((x, y), os.path.basename(f)[:-4], fill=(200, 205, 210))
sheet.save(dst)
print(dst, sheet.size)
