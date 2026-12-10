"""Regenerate the original tnum test font. Not needed to build or run Etch tests."""
from pathlib import Path

from fontTools.feaLib.builder import addOpenTypeFeaturesFromString
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen

digits = [f"d{i}" for i in range(10)]
glyphs = [".notdef", "space", *digits, "tabular"]
font = FontBuilder(1000, isTTF=True)
font.setupGlyphOrder(glyphs)
font.setupCharacterMap({32: "space", **{48 + i: name for i, name in enumerate(digits)}})
outlines = {}
for name in glyphs:
    pen = TTGlyphPen(None)
    if name != "space":
        # Identical simple ink outlines isolate advance metrics from artwork.
        pen.moveTo((32, 0)); pen.lineTo((32, 680))
        pen.lineTo((232, 680)); pen.lineTo((232, 0)); pen.closePath()
    outlines[name] = pen.glyph()
font.setupGlyf(outlines)
advances = {".notdef": 500, "space": 250, "tabular": 800}
advances.update({name: 320 + 40 * i for i, name in enumerate(digits)})
font.setupHorizontalMetrics({name: (advances[name], 0 if name == "space" else 32) for name in glyphs})
font.setupHorizontalHeader(ascent=800, descent=-200)
font.setupNameTable({"familyName": "Etch Test Digits", "styleName": "Regular"})
font.setupOS2(sTypoAscender=800, sTypoDescender=-200, usWinAscent=800, usWinDescent=200)
font.setupPost()
font.setupMaxp()
addOpenTypeFeaturesFromString(font.font, "languagesystem DFLT dflt; languagesystem latn dflt; "
    "feature tnum { sub [" + " ".join(digits) + "] by tabular; } tnum;")
font.font.recalcTimestamp = False
font.font["head"].created = font.font["head"].modified = 3155760000  # Fixed, not build time.
font.save(Path(__file__).with_name("tnum_digits.ttf"))
