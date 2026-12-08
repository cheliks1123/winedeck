"""Проверка иконки приложения: iconset полный, размеры верные, углы прозрачные, .icns есть, package.sh её подключает."""
import pathlib, sys
from PIL import Image
root = pathlib.Path(__file__).resolve().parent.parent
fails = []
def check(n, c):
    print(("PASS " if c else "FAIL ") + n)
    if not c: fails.append(n)
for base in (16, 32, 128, 256, 512):
    for k in (1, 2):
        f = root / f"assets/AppIcon.iconset/icon_{base}x{base}{'@2x' if k == 2 else ''}.png"
        ok = f.exists() and Image.open(f).size == (base * k, base * k)
        check(f"{f.name} {base*k}px", ok)
        if ok and base >= 128:
            im = Image.open(f).convert("RGBA")
            check(f"{f.name}: углы прозрачные, центр непрозрачный", im.getpixel((0, 0))[3] == 0 and im.getpixel((im.width // 2, im.height // 2))[3] > 200)
check("AppIcon.icns не пустой", (root / "assets/AppIcon.icns").stat().st_size > 10000)
pk = (root / "package.sh").read_text()
check("package.sh кладёт иконку и указывает её в Info.plist", "AppIcon.icns" in pk and "CFBundleIconFile" in pk)
sys.exit(1 if fails else 0)
