"""Exports a font with the font tool and compares every letter with FreeType's rendering, pixel for pixel.

    python3 tests/test_font_tool.py               a small test font, drawn by this script
    python3 tests/test_font_tool.py Silver.ttf    any other pixel font
"""
import pathlib
import random
import struct
import subprocess
import sys
import tempfile

import freetype
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.ttLib import TTFont

ROOT = pathlib.Path(__file__).resolve().parent.parent


def make_test_font(path, pixel, size):
    """Letters made of random pixels, also above the line and left of the pen, each pixel a square of the outline."""
    random.seed(1)
    names, characters = [".notdef"], {}
    glyphs, widths = {".notdef": TTGlyphPen(None).glyph()}, {".notdef": (size * pixel, 0)}
    for character in [*range(0x20, 0x7F), *range(0x391, 0x3AA), *range(0x3041, 0x3097), 0x4E00, 0x1F600]:
        name = f"u{character:05X}"
        pen = TTGlyphPen(None)
        for _ in range(0 if character == 0x20 else 25):
            x, y = random.randint(-2, 10) * pixel, random.randint(-4, 14) * pixel
            for i, corner in enumerate([(x, y), (x, y + pixel), (x + pixel, y + pixel), (x + pixel, y)]):
                pen.lineTo(corner) if i else pen.moveTo(corner)
            pen.closePath()
        names.append(name)
        characters[character] = name
        glyphs[name] = pen.glyph()
        widths[name] = (random.randint(1, 12) * pixel, 0)
    builder = FontBuilder(size * pixel, isTTF=True)
    builder.setupGlyphOrder(names)
    builder.setupCharacterMap(characters)
    builder.setupGlyf(glyphs)
    builder.setupHorizontalMetrics({name: (width, glyphs[name].xMin if hasattr(glyphs[name], "xMin") else 0) for name, (width, _) in widths.items()})
    builder.setupHorizontalHeader(ascent=12 * pixel, descent=-4 * pixel)
    builder.setupNameTable({"familyName": "Test", "styleName": "Regular", "fullName": "Test Font", "copyright": "Nobody", "licenseDescription": "Free"})
    builder.setupOS2()
    builder.setupPost()
    builder.save(path)


class PixelFont:
    """Reads a .pixelfont file as docs/font-format.md describes it."""

    def __init__(self, data):
        magic, self.size, self.line_height, self.ascent, count, bitmap_bytes = struct.unpack_from("<4sHhhII", data)
        assert magic == b"PXF1"
        at = 18
        self.texts = []
        for _ in range(3):
            (length,) = struct.unpack_from("<H", data, at)
            self.texts.append(data[at + 2:at + 2 + length].decode())
            at += 2 + length
        bitmaps = at + count * 18
        assert len(data) == bitmaps + bitmap_bytes
        self.glyphs = {}
        for i in range(count):
            character, offset, width, height, x, y, advance = struct.unpack_from("<IIHHhhH", data, at + i * 18)
            row_bytes = (width + 7) // 8
            pixels = {(x + column, y + row) for row in range(height) for column in range(width)
                      if data[bitmaps + offset + row * row_bytes + column // 8] >> (7 - column % 8) & 1}
            self.glyphs[character] = (pixels, advance)


def rendered_by_freetype(face, character, ascent):
    face.load_char(character, freetype.FT_LOAD_RENDER | freetype.FT_LOAD_TARGET_MONO | freetype.FT_LOAD_NO_HINTING)
    glyph, bitmap = face.glyph, face.glyph.bitmap
    return {(glyph.bitmap_left + column, ascent - glyph.bitmap_top + row)
            for row in range(bitmap.rows) for column in range(bitmap.width)
            if bitmap.buffer[row * bitmap.pitch + column // 8] >> (7 - column % 8) & 1}


def check(font_path, folder):
    output = folder / "font.pixelfont"
    print(subprocess.run(["node", ROOT / "tools/export_font.js", font_path, output], check=True, capture_output=True, text=True).stdout.strip())
    font = PixelFont(output.read_bytes())
    face = freetype.Face(str(font_path))
    face.set_pixel_sizes(0, font.size)
    source = TTFont(font_path)
    characters = sorted(c for c in source.getBestCmap() if c >= 32)
    assert sorted(font.glyphs) == characters, "some characters are missing"
    pixel = source["head"].unitsPerEm / font.size
    wrong = []
    for character in characters:
        pixels, advance = font.glyphs[character]
        width = source["hmtx"][source.getBestCmap()[character]][0]
        if pixels != rendered_by_freetype(face, chr(character), font.ascent) or advance != round(width / pixel):
            wrong.append(chr(character))
    assert not wrong, f"{len(wrong)} letters differ from FreeType: {wrong[:20]}"
    print(f"{len(characters)} letters are the same as FreeType draws them")
    return font


def main():
    with tempfile.TemporaryDirectory() as name:
        folder = pathlib.Path(name)
        if len(sys.argv) > 1:
            check(pathlib.Path(sys.argv[1]), folder)
            return
        for pixel, size in [(100, 16), (64, 16), (50, 13)]:
            path = folder / f"test{pixel}.ttf"
            make_test_font(path, pixel, size)
            font = check(path, folder)
            assert (font.size, font.ascent, font.line_height) == (size, 12, 16)
            assert font.texts == ["Test Font", "Nobody", "Free"]


main()
