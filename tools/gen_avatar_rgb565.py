#!/usr/bin/env python3
"""Download Doubao avatar PNG and emit RGB565 C array for the LCD UI."""

import argparse
import io
import urllib.request

try:
    from PIL import Image
except ImportError as exc:
    raise SystemExit("Install Pillow: pip install pillow") from exc

DEFAULT_URL = "https://lf-flow-web-cdn.doubao.com/obj/flow-doubao/doubao/web/doubao_avatar.png"
DEFAULT_OUT = "components/ui/avatar_image_rgb565.c"


def rgb888_to_rgb565(red: int, green: int, blue: int) -> int:
    return ((red & 0xF8) << 8) | ((green & 0xFC) << 3) | (blue >> 3)


def load_avatar_rgb(size: int, url: str) -> Image.Image:
    with urllib.request.urlopen(url, timeout=30) as response:
        png_bytes = response.read()

    image = Image.open(io.BytesIO(png_bytes)).convert("RGBA").resize((size, size), Image.Resampling.LANCZOS)
    pixels = image.load()
    output = Image.new("RGB", (size, size), (0, 0, 0))

    for y in range(size):
        for x in range(size):
            red, green, blue, alpha = pixels[x, y]
            if alpha >= 128:
                output.putpixel((x, y), (red, green, blue))

    return output


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--url", default=DEFAULT_URL)
    parser.add_argument("--out", default=DEFAULT_OUT)
    parser.add_argument("--size", type=int, default=128)
    args = parser.parse_args()

    image = load_avatar_rgb(args.size, args.url)
    width, height = image.size
    pixels = image.load()

    values = []
    for y in range(height):
        row = []
        for x in range(width):
            red, green, blue = pixels[x, y]
            row.append(f"0x{rgb888_to_rgb565(red, green, blue):04X}")
        values.append("    " + ",".join(row))

    body = ",\n".join(values)
    content = f"""#include <stdint.h>

const uint16_t g_avatar_rgb565_width = {width};
const uint16_t g_avatar_rgb565_height = {height};

const uint16_t g_avatar_rgb565[{width * height}] = {{
{body}
}};
"""
    with open(args.out, "w", encoding="utf-8") as handle:
        handle.write(content)
    print(f"Wrote {args.out} ({width}x{height})")


if __name__ == "__main__":
    main()
