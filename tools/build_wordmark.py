"""Build the Glimlow wordmark from its original outlines.

Run python tools/build_wordmark.py with fonttools and brotli installed.
Only the letters in the name are drawn. The site ships the resulting WOFF2.
"""

from pathlib import Path

from fontTools.fontBuilder import FontBuilder
from fontTools.pens.cu2quPen import Cu2QuPen
from fontTools.pens.reverseContourPen import ReverseContourPen
from fontTools.pens.transformPen import TransformPen
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.svgLib.path import parse_path


ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT / "public/assets/glimlow-display.woff2"
X_HEIGHT = 530
glyphs = {}
metrics = {}


def glyph(name, advance, path="", *, left=0, flip=False, reverse=False):
    """Draw in font units with the baseline at zero and the y axis pointing up."""
    pen = TTGlyphPen(None)
    outline = Cu2QuPen(pen, 0.5)
    if flip or reverse:
        outline = ReverseContourPen(outline)
    transform = (1, 0, 0, -1 if flip else 1, left, X_HEIGHT if flip else 0)
    if path:
        parse_path(path, TransformPen(outline, transform))
    shape = pen.glyph()
    shape.recalcBounds(None)
    glyphs[name] = shape
    metrics[name] = (advance, shape.xMin)


glyph(".notdef", 500)
glyph("space", 225)
glyph("G", 791, """
    M726 515 C678 657 543 750 379 750 C163 750 0 584 0 369
    C0 154 163 -12 380 -12 C595 -12 748 136 748 350 V417 H505
    C424 417 372 366 372 290 H603 C578 180 494 118 380 118
    C243 118 142 224 142 369 C142 514 243 620 379 620
    C462 620 534 581 574 515 Z
""", left=28, reverse=True)
glyph("l", 205, "M0 0 V630 Q0 744 133 744 V114 Q133 0 0 0 Z", left=39)
glyph("i", 205, """
    M0 530 H133 V0 H0 Z
    M-11 606 C-11 711 57 758 145 758 C145 664 86 606 -11 606 Z
""", left=39)
glyph("o", 615, """
    M278 -12 C120 -12 0 111 0 265 C0 419 120 542 278 542
    C436 542 556 419 556 265 C556 111 436 -12 278 -12 Z
    M278 111 C360 111 421 179 421 265 C421 351 360 419 278 419
    C196 419 135 351 135 265 C135 179 196 111 278 111 Z
""", left=29)

# Reflect the arches about the middle of the lowercase letters.
arches = """
    M0 0 V315 C0 447 94 542 221 542 C289 542 349 514 389 465
    C429 514 489 542 557 542 C684 542 778 447 778 315 V0 H653
    V313 C653 379 612 427 556 427 C499 427 452 379 452 313
    V108 Q452 0 326 0 V313 C326 379 279 427 222 427
    C166 427 125 379 125 313 V0 Z
"""
glyph("m", 850, arches, left=36)
glyph("w", 838, arches, left=30, flip=True)

font = FontBuilder(1000, isTTF=True)
font.setupGlyphOrder(list(glyphs))
font.setupCharacterMap({ord(c): c for c in "Glimow"} | {32: "space"})
font.setupGlyf(glyphs)
font.setupHorizontalMetrics(metrics)
font.setupHorizontalHeader(ascent=880, descent=-140)
font.setupNameTable({
    "familyName": "Glimlow Display",
    "styleName": "Regular",
    "psName": "GlimlowDisplay-Regular",
    "fullName": "Glimlow Display Regular",
    "version": "Version 1.000",
})
font.setupOS2(sTypoAscender=880, sTypoDescender=-140, usWinAscent=880,
              usWinDescent=140, sCapHeight=740, sxHeight=X_HEIGHT)
font.setupPost()
font.setupMaxp()
# Fix the OpenType timestamps so unchanged outlines produce the same file.
font.font.recalcTimestamp = False
font.font["head"].created = font.font["head"].modified = 3880137600
font.font.flavor = "woff2"
font.save(OUTPUT)
