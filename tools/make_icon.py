"""Build the Windows .ico and the Qt window icon from the source art.

Reads  resources/icons/app-icon.png
Writes resources/icons/app.ico   (16..256 px, for the exe and the installer)
       resources/icons/app.png   (256 px, for the Qt window icon)
"""

from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent / "resources" / "icons"
SOURCE = ROOT / "app-icon.png"
ICO = ROOT / "app.ico"
PNG = ROOT / "app.png"

SIZES = [16, 24, 32, 48, 64, 128, 256]


def main() -> None:
    if not SOURCE.is_file():
        raise SystemExit(f"missing source image: {SOURCE}")

    image = Image.open(SOURCE).convert("RGBA")

    # Keep a square crop, in case the art is not square.
    side = min(image.size)
    left = (image.width - side) // 2
    top = (image.height - side) // 2
    image = image.crop((left, top, left + side, top + side))

    frames = [image.resize((s, s), Image.LANCZOS) for s in SIZES]
    frames[-1].save(ICO, format="ICO", sizes=[(s, s) for s in SIZES])
    frames[-1].save(PNG, format="PNG")

    print(f"wrote {ICO}")
    print(f"wrote {PNG}")


if __name__ == "__main__":
    main()
