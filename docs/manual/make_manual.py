#!/usr/bin/env python3
# X-9 Bass Synth Compressor - Copyright (C) 2026 LexLongcoding
# SPDX-License-Identifier: AGPL-3.0-or-later
"""
Builds docs/X9Compressor-User-Manual.pdf (same layout as the Bassline YF-21 manual).

Control names, ranges, defaults and menu choices are read straight from Source/Parameters.h, and the
preset table from Source/FactoryPresets.h, so the manual stays in step with the plugin. Panel pictures
are cropped from docs/images/editor.png (written by the X9Tests program).
Requires: pip install reportlab pillow     Run from anywhere: python3 docs/manual/make_manual.py
"""
import os, re, math
from reportlab.lib.pagesizes import letter
from reportlab.lib.units import inch
from reportlab.lib import colors
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.enums import TA_CENTER
from reportlab.platypus import (BaseDocTemplate, PageTemplate, Frame, Paragraph, Spacer, Table,
                                TableStyle, Image, PageBreak, KeepTogether, NextPageTemplate, CondPageBreak)
from reportlab.graphics.shapes import Drawing, Line, Polygon, PolyLine, Rect, String, Circle
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from PIL import Image as PILImage

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT = os.path.join(ROOT, "docs", "X9Compressor-User-Manual.pdf")
IMG = os.path.join(ROOT, "docs", "images")
CROPS = os.path.join(IMG, "manual")
VERSION = re.search(r"project\(X9Compressor VERSION ([0-9.]+)\)", open(os.path.join(ROOT, "CMakeLists.txt")).read()).group(1)
NAME = "X-9 Bass Synth Compressor"

# ---------------------------------------------------------------- fonts & colours (same as Bassline YF-21 / Decu6000)
FONTS = os.path.join(ROOT, "Resources", "Fonts")
pdfmetrics.registerFont(TTFont("DecuDisplay", os.path.join(FONTS, "DecuDisplay-Bold.ttf")))
pdfmetrics.registerFont(TTFont("DecuBlack", os.path.join(FONTS, "DecuDisplay-Black.ttf")))
pdfmetrics.registerFont(TTFont("DecuMono", os.path.join(FONTS, "ShareTechMono-Regular.ttf")))

BG     = colors.HexColor("#12102B")
PANEL  = colors.HexColor("#2A2150")
ORANGE = colors.HexColor("#FF7A1A")
PINK   = colors.HexColor("#FF2E93")
CYAN   = colors.HexColor("#3DE8FF")
INK    = colors.HexColor("#1D1838")
SOFT   = colors.HexColor("#F3F1FB")
RULE   = colors.HexColor("#D8D2FF")
MUTED  = colors.HexColor("#5E5885")
TEAL   = colors.HexColor("#1F6F86")
MAGENTA = colors.HexColor("#8E1D57")
BURNT  = colors.HexColor("#B4520E")   # orange, darkened for paper

S = {
    "h1":   ParagraphStyle("h1", fontName="DecuDisplay", fontSize=20, leading=24, textColor=INK, spaceBefore=4, spaceAfter=10),
    "h2":   ParagraphStyle("h2", fontName="DecuDisplay", fontSize=13, leading=17, textColor=PINK, spaceBefore=12, spaceAfter=5),
    "h3":   ParagraphStyle("h3", fontName="Helvetica-Bold", fontSize=10.5, leading=14, textColor=INK, spaceBefore=8, spaceAfter=3),
    "body": ParagraphStyle("body", fontName="Helvetica", fontSize=9.6, leading=13.6, textColor=INK, spaceAfter=6),
    "bul":  ParagraphStyle("bul", fontName="Helvetica", fontSize=9.6, leading=13.4, textColor=INK, leftIndent=14,
                           bulletIndent=3, spaceAfter=2.5),
    "cell": ParagraphStyle("cell", fontName="Helvetica", fontSize=8.6, leading=11, textColor=INK),
    "cells":ParagraphStyle("cells", fontName="Helvetica", fontSize=7.9, leading=10, textColor=INK),
    "head": ParagraphStyle("head", fontName="DecuMono", fontSize=8.6, leading=11, textColor=colors.white),
    "cap":  ParagraphStyle("cap", fontName="Helvetica-Oblique", fontSize=8.4, leading=11, textColor=MUTED,
                           alignment=TA_CENTER, spaceBefore=3, spaceAfter=10),
    "note": ParagraphStyle("note", fontName="Helvetica", fontSize=9, leading=12.6, textColor=INK),
    "toc":  ParagraphStyle("toc", fontName="Helvetica", fontSize=10.5, leading=18, textColor=INK),
}

S["h2"].keepWithNext = 1
S["h3"].keepWithNext = 1

def P(t, s="body"): return Paragraph(t, S[s])
def M(t): return f"<font face='DecuMono'>{t}</font>"
def bullets(items): return [Paragraph(i, S["bul"], bulletText="•") for i in items]

def note(text, colour=CYAN):
    t = Table([[Paragraph(text, S["note"])]], colWidths=[6.5 * inch])
    t.setStyle(TableStyle([("BACKGROUND", (0, 0), (-1, -1), SOFT), ("LINEBEFORE", (0, 0), (0, -1), 3, colour),
                           ("LEFTPADDING", (0, 0), (-1, -1), 10), ("RIGHTPADDING", (0, 0), (-1, -1), 10),
                           ("TOPPADDING", (0, 0), (-1, -1), 7), ("BOTTOMPADDING", (0, 0), (-1, -1), 7)]))
    return t

def table(rows, widths, header=True, accent=PANEL, style="cell"):
    data = []
    for r, row in enumerate(rows):
        st = "head" if (header and r == 0) else style
        data.append([c if not isinstance(c, str) else Paragraph(c, S[st]) for c in row])
    t = Table(data, colWidths=widths, repeatRows=1 if header else 0)
    ts = [("VALIGN", (0, 0), (-1, -1), "MIDDLE"), ("LINEBELOW", (0, 0), (-1, -1), 0.4, RULE),
          ("TOPPADDING", (0, 0), (-1, -1), 4), ("BOTTOMPADDING", (0, 0), (-1, -1), 4),
          ("LEFTPADDING", (0, 0), (-1, -1), 5), ("RIGHTPADDING", (0, 0), (-1, -1), 5)]
    if header:
        ts += [("BACKGROUND", (0, 0), (-1, 0), accent)]
    for r in range(1 if header else 0, len(rows)):
        if r % 2 == 0:
            ts.append(("BACKGROUND", (0, r), (-1, r), SOFT))
    t.setStyle(TableStyle(ts))
    return t

def shot(path, width=6.5 * inch, caption=None):
    if not os.path.isabs(path): path = os.path.join(IMG, path)
    from reportlab.lib.utils import ImageReader
    iw, ih = ImageReader(path).getSize()
    out = [Image(path, width=width, height=width * ih / iw)]
    if caption: out.append(P(caption, "cap"))
    return KeepTogether(out)

def figure(drawing, caption):
    return KeepTogether([drawing, P(caption, "cap")])

# ---------------------------------------------------------------- panel crops from the editor screenshot
# Panel rectangles on the 1280x640 design canvas (see PluginEditor.cpp resized()).
PANELS = {
    "header":    (0, 0, 1280, 92),
    "input":     (20, 105, 170, 290),
    "comp":      (200, 105, 600, 290),
    "transfer":  (810, 105, 450, 290),
    "sidechain": (20, 405, 290, 215),
    "lowend":    (320, 405, 340, 215),
    "history":   (670, 405, 310, 215),
    "output":    (990, 405, 270, 215),
}
os.makedirs(CROPS, exist_ok=True)
_editor = PILImage.open(os.path.join(IMG, "editor.png")).convert("RGB")
assert _editor.size == (1280, 640), "docs/images/editor.png should be the 1280x640 editor screenshot"
_editor808 = PILImage.open(os.path.join(IMG, "editor_808.png")).convert("RGB")
def crop(name, src=None, pad=6):
    x, y, w, h = PANELS[name]
    box = (max(0, x - pad), max(0, y - pad), min(1280, x + w + pad), min(640, y + h + pad))
    path = os.path.join(CROPS, f"panel_{name}.png")
    (src or _editor).crop(box).save(path)
    return path
for n in PANELS: crop(n)
crop("lowend", _editor808); crop("history", _editor808)   # the 808 preset shows the sub controls in use

def panel(name, width, caption=None):
    path = os.path.join(CROPS, f"panel_{name}.png")
    return shot(path, width, caption)

def panel_img(name, width):
    """Plain image for use inside a table cell (KeepTogether can't go there)."""
    path = os.path.join(CROPS, f"panel_{name}.png")
    iw, ih = PILImage.open(path).size
    return Image(path, width=width, height=width * ih / iw)

# ---------------------------------------------------------------- parameters from source
src = open(os.path.join(ROOT, "Source", "Parameters.h")).read()
CHOICE_CONSTS = {m[0]: m[1] for m in re.findall(r'constexpr const char\*\s*(\w+)\s*=\s*"([^"]*)"', src, re.S)}
NUM = r'([-0-9.]+)f?'
SPEC_RE = re.compile(r'\{\s*"(\w+)",\s*"([^"]+)",\s*"([^"]+)",\s*' + NUM + r',\s*' + NUM + r',\s*' + NUM + r',\s*' + NUM
                     + r',\s*U::(\w+),\s*([^,]+?),\s*(true|false)\s*\}')
SPECS = {}
for m in SPEC_RE.findall(src):
    ch = m[8].strip()
    choices = None
    if ch.startswith('"'): choices = ch.strip('"').split("|")
    elif ch in CHOICE_CONSTS: choices = CHOICE_CONSTS[ch].split("|")
    SPECS[m[0]] = dict(id=m[0], name=m[1], knob=m[2], lo=float(m[3]), hi=float(m[4]), default=float(m[6]),
                       unit=m[7], choices=choices, patch=m[9] == "true")
assert len(SPECS) == 26, f"couldn't read Parameters.h ({len(SPECS)} parameters)"

def signed(v): return f"{'+' if v > 0 else ''}{v:g}"

def fmt(v, s):
    u = s["unit"]
    if u == "Percent": return f"{round(v * 100)}%"
    if u == "Bipolar": return f"{signed(round(v * 100))}%"
    if u == "Hz":      return f"{v / 1000:g} kHz" if v >= 1000 else f"{round(v)} Hz"
    if u == "Time":
        ms = v * 1000
        if v >= 1: return f"{v:g} s"
        if ms < 1: return f"{ms:.2f} ms".replace("0.10 ms", "0.1 ms")
        return f"{ms:.1f} ms".replace(".0 ms", " ms") if ms < 10 else f"{round(ms)} ms"
    if u == "Db":      return f"{signed(round(v, 1))} dB" if v != 0 else "0 dB"
    if u == "Ratio":   return f"{v:g}:1"
    if u == "Toggle":  return "ON" if v >= 0.5 else "OFF"
    if u == "Choice":  return s["choices"][int(v)]
    return f"{v:g}"

def rng(s):
    if s["unit"] == "Toggle": return "ON / OFF"
    if s["unit"] == "Choice": return ", ".join(s["choices"]) if len(s["choices"]) <= 4 else f"{s['choices'][0]} to {s['choices'][-1]}"
    return f"{fmt(s['lo'], s)} to {fmt(s['hi'], s)}"

def controls(ids_desc, accent=PANEL, widths=None):
    rows = [["CONTROL", "WHAT IT DOES", "RANGE", "DEFAULT"]]
    for pid, desc in ids_desc:
        s = SPECS[pid]
        rows.append([f"<b>{s['knob']}</b>", desc, rng(s), fmt(s["default"], s)])
    return table(rows, widths or [0.9 * inch, 3.5 * inch, 1.3 * inch, 0.8 * inch], accent=accent)

# ---------------------------------------------------------------- presets from source
psrc = open(os.path.join(ROOT, "Source", "FactoryPresets.h")).read()
PRESETS = []
for m in re.finditer(r'\{\s*"([A-Z0-9 /\-]+)",\s*\{(.*?)\}\s*\},', psrc, re.S):
    vals = {k: float(v) for k, v in re.findall(r'\{\s*"(\w+)",\s*([-0-9.]+)\s*\}', m.group(2))}
    PRESETS.append((m.group(1), vals))
assert len(PRESETS) >= 18 and PRESETS[0][0] == "INIT", "couldn't read FactoryPresets.h"

def pval(vals, pid):
    return vals.get(pid, SPECS[pid]["default"])

# ---------------------------------------------------------------- diagrams
def signal_flow():
    W = 6.5 * inch
    k = W / 540.0
    d = Drawing(W, 182 * k)
    def box(x, y, w, h, label, col, sub=None):
        d.add(Rect(x, y, w, h, rx=4, ry=4, fillColor=SOFT, strokeColor=col, strokeWidth=1.3))
        d.add(Rect(x, y + h - 3, w, 3, fillColor=col, strokeColor=None))
        d.add(String(x + w / 2, y + h / 2 - (0 if sub is None else -3), label, fontName="DecuMono", fontSize=7.6,
                     fillColor=INK, textAnchor="middle"))
        if sub: d.add(String(x + w / 2, y + h / 2 - 9, sub, fontName="Helvetica", fontSize=5.8, fillColor=MUTED, textAnchor="middle"))
    def arrow(x0, y0, x1, y1, col=MUTED):
        d.add(Line(x0, y0, x1, y1, strokeColor=col, strokeWidth=1))
        ang = math.atan2(y1 - y0, x1 - x0); a = 4.2
        d.add(Polygon([x1, y1, x1 - a * math.cos(ang - 0.45), y1 - a * math.sin(ang - 0.45),
                       x1 - a * math.cos(ang + 0.45), y1 - a * math.sin(ang + 0.45)], fillColor=col, strokeColor=None))
    bh = 26
    # main path (middle row)
    ym = 92
    xs = [0, 58, 136, 218, 296, 368, 425]
    box(0, ym, 50, bh, "INPUT", ORANGE)
    box(58, ym, 70, bh, "X-OVER", PINK, "split at X-OVER")
    # upper band / sub band
    box(150, ym + 34, 74, bh, "UPPER x GR", CYAN, "full reduction")
    box(150, ym - 34, 74, bh, "SUB x GR", PINK, "x SUB COMP, LEVEL")
    box(232, ym - 34, 60, bh, "SUB DRIVE", PINK)
    box(306, ym, 56, bh, "MODEL", CYAN, "colour")
    box(370, ym, 50, bh, "DRIVE", PINK)
    box(428, ym, 50, bh, "MIX", PINK, "with dry")
    box(486, ym, 50, bh, "OUTPUT", PINK, "+ CLIP")
    arrow(50, ym + bh / 2, 58, ym + bh / 2)
    arrow(128, ym + bh / 2 + 4, 150, ym + 34 + bh / 2)
    arrow(128, ym + bh / 2 - 4, 150, ym - 34 + bh / 2)
    arrow(224, ym - 34 + bh / 2, 232, ym - 34 + bh / 2)
    arrow(292, ym - 34 + bh / 2, 306, ym + bh / 2 - 4)
    arrow(224, ym + 34 + bh / 2, 306, ym + bh / 2 + 4)
    arrow(362, ym + bh / 2, 370, ym + bh / 2)
    arrow(420, ym + bh / 2, 428, ym + bh / 2)
    arrow(478, ym + bh / 2, 486, ym + bh / 2)
    # dry path (top)
    yd = ym + 70
    d.add(Line(93, ym + bh, 93, yd, strokeColor=MUTED, strokeWidth=0.8, strokeDashArray=[3, 2]))
    d.add(Line(93, yd, 453, yd, strokeColor=MUTED, strokeWidth=0.8, strokeDashArray=[3, 2]))
    arrow(453, yd, 453, ym + bh)
    d.add(String(270, yd + 4, "DRY (same crossover, so MIX never combs)", fontName="Helvetica", fontSize=6.3,
                 fillColor=MUTED, textAnchor="middle"))
    # detector (bottom row)
    yb = 6
    box(0, yb, 64, bh, "SIDECHAIN", ORANGE, "INT or EXT")
    box(76, yb, 58, bh, "SC HPF", ORANGE)
    box(146, yb, 58, bh, "FOCUS", ORANGE, "bell, BOOST")
    box(216, yb, 72, bh, "DETECTOR", CYAN, "peak <-> RMS: ACCENT")
    box(300, yb, 92, bh, "GAIN COMPUTER", CYAN, "THRESH RATIO KNEE")
    box(404, yb, 74, bh, "ATTACK / REL", CYAN, "-> GR")
    for x0, x1 in [(64, 76), (134, 146), (204, 216), (288, 300), (392, 404)]:
        arrow(x0, yb + bh / 2, x1, yb + bh / 2)
    arrow(25, ym, 25, yb + bh, ORANGE)
    d.add(String(29, (ym + yb + bh) / 2, "internal", fontName="Helvetica", fontSize=6, fillColor=BURNT))
    # GR feeds the gain stages
    d.add(Line(478, yb + bh / 2, 500, yb + bh / 2, strokeColor=CYAN, strokeWidth=1))
    d.add(Line(500, yb + bh / 2, 500, ym - 46, strokeColor=CYAN, strokeWidth=1))
    d.add(Line(500, ym - 46, 140, ym - 46, strokeColor=CYAN, strokeWidth=1))
    arrow(140, ym - 46, 140, ym - 34, CYAN)
    d.add(Line(144, ym - 46, 144, ym + 34 + bh / 2, strokeColor=CYAN, strokeWidth=1, strokeDashArray=[2, 1.5]))
    arrow(144, ym + 34 + bh / 2, 150, ym + 34 + bh / 2, CYAN)
    d.add(String(505, ym - 44, "GR", fontName="DecuMono", fontSize=7, fillColor=TEAL))
    d.scale(k, k)
    return d

def transfer_curves():
    W, H = 6.5 * inch, 2.35 * inch
    d = Drawing(W, H)
    def gc(x, t, r, w):
        over = x - t
        if w > 0 and 2 * abs(over) <= w:
            return x + (1 / r - 1) * (over + w / 2) ** 2 / (2 * w)
        return t + over / r if over > 0 else x
    def plot(ox, title, curves, t=-24):
        size = 1.95 * inch
        lo, hi = -48.0, 0.0
        sx = lambda v: ox + size * (v - lo) / (hi - lo)
        sy = lambda v: 14 + size * (max(lo, min(hi, v)) - lo) / (hi - lo)
        d.add(Rect(ox, 14, size, size, fillColor=SOFT, strokeColor=RULE, strokeWidth=0.6))
        for g in range(-36, 0, 12):
            d.add(Line(sx(g), 14, sx(g), 14 + size, strokeColor=RULE, strokeWidth=0.4))
            d.add(Line(ox, sy(g), ox + size, sy(g), strokeColor=RULE, strokeWidth=0.4))
        d.add(Line(sx(lo), sy(lo), sx(hi), sy(hi), strokeColor=MUTED, strokeWidth=0.6, strokeDashArray=[3, 2]))
        d.add(Line(sx(t), 14, sx(t), 14 + size, strokeColor=PINK, strokeWidth=0.6, strokeDashArray=[2, 2]))
        d.add(String(sx(t) + 2, 17, "THRESHOLD", fontName="DecuMono", fontSize=5.5, fillColor=PINK))
        for n, (r, w, col, label, ly) in enumerate(curves):
            pts = []
            for i in range(97):
                x = lo + (hi - lo) * i / 96
                pts += [sx(x), sy(gc(x, t, r, w))]
            d.add(PolyLine(pts, strokeColor=col, strokeWidth=1.4))
            ly = 14 + size - 12 - n * 11
            d.add(Line(ox + size + 8, ly + 2, ox + size + 20, ly + 2, strokeColor=col, strokeWidth=1.6))
            d.add(String(ox + size + 24, ly, label, fontName="DecuMono", fontSize=6.4, fillColor=col))
        d.add(String(ox, 14 + size + 6, title, fontName="DecuDisplay", fontSize=8.5, fillColor=INK))
        d.add(String(ox + size, 4, "IN dB", fontName="DecuMono", fontSize=5.5, fillColor=MUTED, textAnchor="end"))
    plot(4, "RATIO", [(1, 0, MUTED, "1:1", -2), (2, 0, TEAL, "2:1", -12.5), (4, 0, CYAN, "4:1", -18.5),
                      (20, 0, PINK, "20:1", -23.5)])
    plot(3.3 * inch, "KNEE (4:1)", [(4, 0, PINK, "0 dB  hard", -17), (4, 12, TEAL, "12 dB", -20.5), (4, 24, ORANGE, "24 dB soft", -26)])
    return d

def envelope_figure():
    """808 hit: before, with a long release, and with a fast attack + ~100 ms release (shape only)."""
    W, H = 6.5 * inch, 1.4 * inch
    d = Drawing(W, H)
    x0, y0, w, h = 30, 16, W - 150, H - 30
    d.add(Rect(x0, y0, w, h, fillColor=SOFT, strokeColor=RULE, strokeWidth=0.6))
    def curve(f, col, width=1.4, dash=None):
        pts = []
        for i in range(121):
            t = i / 120
            pts += [x0 + w * t, y0 + h * max(0.0, min(1.0, f(t)))]
        d.add(PolyLine(pts, strokeColor=col, strokeWidth=width, strokeDashArray=dash))
    dry = lambda t: math.exp(-t / 0.32) * min(1, t / 0.01)
    long_rel = lambda t: dry(t) * 0.55
    sustain = lambda t: (dry(t) ** 0.55) * 0.62 if t > 0.012 else dry(t)
    curve(dry, MUTED, 1.0, [3, 2])
    curve(long_rel, TEAL)
    curve(sustain, PINK, 1.8)
    for (label, col, y) in [("DRY 808", MUTED, 0.9), ("LONG RELEASE: hit turned down", TEAL, 0.62),
                            ("FAST ATTACK + ~100 ms: tail lifted", PINK, 0.34)]:
        d.add(Line(x0 + w + 8, y0 + h * y, x0 + w + 20, y0 + h * y, strokeColor=col, strokeWidth=1.6))
        d.add(String(x0 + w + 24, y0 + h * y - 2, label.split(":")[0], fontName="DecuMono", fontSize=6, fillColor=col))
        if ":" in label:
            d.add(String(x0 + w + 24, y0 + h * y - 9, label.split(":")[1].strip(), fontName="Helvetica", fontSize=5.8, fillColor=MUTED))
    d.add(String(x0, y0 - 10, "time ->", fontName="DecuMono", fontSize=6, fillColor=MUTED))
    d.add(String(x0 - 4, y0 + h - 6, "level", fontName="DecuMono", fontSize=6, fillColor=MUTED, textAnchor="end"))
    return d

# ---------------------------------------------------------------- page decoration
def on_cover(c, doc):
    w, h = letter
    c.setFillColor(BG); c.rect(0, 0, w, h, stroke=0, fill=1)
    c.setFillColor(colors.Color(0.24, 0.91, 1.0, alpha=0.035))
    for y in range(0, int(h), 3): c.rect(0, y, w, 1, stroke=0, fill=1)
    bw = w - 1.5 * inch
    c.setFillColor(ORANGE); c.rect(0.75 * inch, h - 3.05 * inch, bw * 0.5, 3, stroke=0, fill=1)
    c.setFillColor(PINK);   c.rect(0.75 * inch + bw * 0.5, h - 3.05 * inch, bw * 0.333, 3, stroke=0, fill=1)
    c.setFillColor(CYAN);   c.rect(0.75 * inch + bw * 0.833, h - 3.05 * inch, bw * 0.167, 3, stroke=0, fill=1)
    c.setFont("DecuBlack", 46)
    word = "X-9 "
    c.setFillColor(PINK);   c.drawString(0.75 * inch, h - 2.2 * inch, word)
    c.setFillColor(ORANGE); c.drawString(0.75 * inch + pdfmetrics.stringWidth(word, "DecuBlack", 46), h - 2.2 * inch, "COMPRESSOR")
    c.setFillColor(colors.HexColor("#D8D2FF")); c.setFont("DecuMono", 13)
    c.drawString(0.78 * inch, h - 2.65 * inch, "BASS SYNTH COMPRESSOR // TUNED FOR 303 ACID + 808 SUB")
    c.setFont("DecuDisplay", 26); c.setFillColor(colors.white)
    c.drawString(0.75 * inch, h - 3.75 * inch, "USER MANUAL")
    c.setFont("DecuMono", 11); c.setFillColor(CYAN)
    c.drawString(0.78 * inch, h - 4.1 * inch, f"VERSION {VERSION}  //  VST3 + STANDALONE  //  WINDOWS + LINUX")
    iw = w - 1.5 * inch; ih = iw * 640 / 1280
    c.drawImage(os.path.join(IMG, "editor.png"), 0.75 * inch, 1.55 * inch, iw, ih)
    c.setStrokeColor(colors.HexColor("#3A3170")); c.setLineWidth(1); c.rect(0.75 * inch, 1.55 * inch, iw, ih)
    c.setFont("DecuMono", 9); c.setFillColor(colors.HexColor("#8A83B8"))
    c.drawString(0.78 * inch, 0.8 * inch, "FREE & OPEN SOURCE  //  GNU AGPL v3.0 OR LATER  //  A SISTER OF BASSLINE YF-21")

def on_page(c, doc):
    w, h = letter
    c.setFillColor(BG); c.rect(0, h - 0.42 * inch, w, 0.42 * inch, stroke=0, fill=1)
    c.setFont("DecuBlack", 11); c.setFillColor(PINK); c.drawString(0.75 * inch, h - 0.28 * inch, "X-9 ")
    c.setFillColor(ORANGE); c.drawString(0.75 * inch + pdfmetrics.stringWidth("X-9 ", "DecuBlack", 11), h - 0.28 * inch, "COMPRESSOR")
    c.setFont("DecuMono", 8.5); c.setFillColor(colors.HexColor("#D8D2FF"))
    c.drawRightString(w - 0.75 * inch, h - 0.28 * inch, "USER MANUAL  //  v" + VERSION)
    c.setFillColor(ORANGE); c.rect(0, h - 0.45 * inch, w * 0.5, 2, stroke=0, fill=1)
    c.setFillColor(PINK); c.rect(w * 0.5, h - 0.45 * inch, w * 0.333, 2, stroke=0, fill=1)
    c.setFillColor(CYAN); c.rect(w * 0.833, h - 0.45 * inch, w * 0.167, 2, stroke=0, fill=1)
    c.setFont("DecuMono", 8.5); c.setFillColor(MUTED)
    c.drawCentredString(w / 2, 0.45 * inch, str(doc.page))

# ---------------------------------------------------------------- content
story = [NextPageTemplate("body"), PageBreak()]

TOC = ["1  Welcome", "2  Installing", "3  Quick start", "4  The editor", "5  How it works", "6  Input",
       "7  Compressor", "8  Transfer curve, GR meter and history", "9  Sidechain", "10  Low end // 808",
       "11  Output", "12  Presets", "13  Recipes: 303, 808 and in between", "14  With Bassline YF-21",
       "15  MIDI learn", "16  Troubleshooting", "17  Credits and license"]
story += [P("Contents", "h1")] + [P(t, "toc") for t in TOC]
story += [Spacer(1, 14), note("<b>In a hurry?</b> Section 3 gets you from loading the plugin to a good-sounding bass in "
                              "a minute, and section 13 has settings for the common jobs. The rest is reference.", ORANGE),
          PageBreak()]

# 1 welcome
story += [P("1  Welcome", "h1"),
          P(f"{NAME} is a compressor made for bass synths: the squelchy, accented lines of a 303-style acid "
            "synth, the long, booming subs of an 808, and everything in between. It is the sister of the Bassline YF-21 "
            "acid synth and shares its look: the same panels, knobs, fonts, LCDs, preset system and MIDI learn."),
          P("A general-purpose compressor fights a bass synth in two ways. The sub dominates what the compressor hears, so "
            "the whole sound pumps with every note; and the 303's resonance spikes and accents either jump out or get "
            "squashed flat. X-9 is built around those two problems."),
          P("What's inside", "h2")]
story += bullets([
    "<b>Four models</b> - VCA (clean and exact), OPTO (smooth, release follows the note), FET (fast and biting) and "
    "DIODE (wide knee, warm - a nod to the 303's diode filter).",
    "<b>ACCENT</b> - chooses whether 303 accents and resonance spikes are evened out or allowed to punch through.",
    "<b>Sidechain filtering</b> - a high-pass so the sub doesn't pump the compressor, and a FOCUS bell to make it "
    "react to the squelch. LISTEN lets you hear what the compressor hears.",
    "<b>External sidechain input</b> - duck the bass under a kick.",
    "<b>LOW END // 808</b> - the sub is split off so it can be compressed less (or not at all), driven for small "
    "speakers, and levelled on its own.",
    "<b>Adaptive AUTO makeup</b> - the output stays as loud as the input, so comparing with BYPASS is fair.",
    "<b>Release tempo sync</b>, parallel <b>MIX</b>, <b>DRIVE</b> and a soft <b>CLIP</b>.",
    "<b>Live displays</b> - transfer curve with a moving dot, gain-reduction meter, 3-second history and level meters.",
    f"<b>{len(PRESETS)} factory presets</b> from 303 to 808, all level-matched, plus your own presets and MIDI learn on "
    "every control.",
])
story += [PageBreak()]

# 2 installing
story += [P("2  Installing", "h1"),
          P(f"{NAME} comes as a <b>VST3 plugin</b> for your DAW (Reaper, Bitwig, Ableton Live, Cubase, FL Studio, "
            "Studio One, Ardour...) and a <b>Standalone</b> app that processes your audio input live."),
          P("Windows (64-bit)", "h2")]
story += bullets([
    f"<b>VST3:</b> copy the whole {M('X-9 Bass Synth Compressor.vst3')} folder to "
    f"{M('C:&#92;Program Files&#92;Common Files&#92;VST3&#92;')} (Windows asks for administrator permission). Rescan "
    "plugins in your DAW - it appears as an effect in the <b>Dynamics</b> category.",
    f"<b>Standalone:</b> double-click {M('X-9 Bass Synth Compressor.exe')}. No installation needed.",
    "The first time, Windows may show <i>\"Windows protected your PC\"</i> because the app isn't signed with a paid "
    "certificate. Click <b>More info</b>, then <b>Run anyway</b>.",
])
story += [P("Linux (x86_64)", "h2")]
story += bullets([
    f"<b>VST3:</b> copy {M('X-9 Bass Synth Compressor.vst3')} to {M('~/.vst3/')} and rescan in your DAW.",
    f"<b>Standalone:</b> run {M('./&quot;X-9 Bass Synth Compressor&quot;')} (if needed, first {M('chmod +x')} it). "
    f"ALSA and JACK are supported; with PipeWire, {M('pw-jack')} works too.",
])
story += [P("Setting up the Standalone", "h2"),
          P("Click <b>Options</b> (top-left of the window), then <b>Audio/MIDI Settings...</b> Pick your audio input "
            "(where the synth is plugged in) and output. A 128-256 sample buffer is a good start."),
          Spacer(1, 6),
          note("If you hear feedback in the Standalone, your input is picking up your speakers: use headphones, or turn "
               "the input off in the Standalone's settings while you set things up.", ORANGE),
          PageBreak()]

# 3 quick start
story += [P("3  Quick start", "h1")]
story += bullets([
    "<b>1. Load it</b> as an insert effect on your bass track, after the synth (and after any distortion you want "
    "controlled).",
    "<b>2. Pick a preset.</b> Click the arrows beside the preset LCD in the header, or click the LCD for the menu. The "
    "menu is grouped: <b>303 // ACID</b>, <b>HYBRID</b>, <b>808 // SUB</b> and <b>ANY BASS</b>. Try a few from "
    "the group that fits your sound - they are level-matched, so the loudest one won't fool you.",
    "<b>3. Set the amount.</b> Turn <b>THRESHOLD</b> down until the <b>GR</b> readout in the header shows a few dB "
    "on the loud notes (3-6 dB is a good start). <b>RATIO</b> sets how firmly it holds.",
    "<b>4. Check the sub.</b> If the sound pumps or the low end wobbles, raise <b>SC HPF</b> (sidechain panel) or lower "
    "<b>SUB COMP</b> (low end panel).",
    "<b>5. Compare.</b> Click <b>BYPASS</b>. With <b>AUTO</b> on, both should be about as loud - so judge the shape, "
    "not the volume.",
    "<b>6. Save it</b> from the preset LCD menu (Save As...) if you want it in other projects. Your DAW project "
    "remembers everything anyway.",
])
story += [Spacer(1, 6), panel("header", 6.5 * inch, "The header: logo, GR readout, BYPASS, preset LCD with arrows, MIDI LEARN."),
          PageBreak()]

# 4 editor
story += [P("4  The editor", "h1"),
          P("Everything is on one page: the header, then two rows of panels. The top row is the compressor itself; the "
            "bottom row is what it listens to (SIDECHAIN), the sub (LOW END // 808), what it did (GR HISTORY) and the "
            "OUTPUT."),
          shot("editor.png", caption="The whole editor with the 303 SQUELCH TAMER preset on an acid line.")]
story += [P("The header", "h2")]
story += bullets([
    f"<b>GR readout</b> - the gain reduction right now, in dB (e.g. {M('-4.2')}), with the deepest reduction of the "
    "last 2 seconds under it in cyan. The pink dot lights while the compressor is working. Click it to reset the peak. "
    f"It shows {M('NO SC')} if SOURCE is EXTERNAL but nothing is routed to the sidechain (section 9).",
    "<b>BYPASS</b> - switches the processing off with a short, click-free fade. It is the same switch as your DAW's "
    "bypass button for the plugin, so either one works.",
    f"<b>Preset LCD</b> - the current preset, e.g. {M('PRESET 03 // 303 SQUELCH TAMER')}. A {M('*')} means you "
    "changed it since loading. While you turn a knob it shows the value. Click it for the preset menu; the arrows step "
    "through presets.",
    "<b>MIDI LEARN</b> - assign controller knobs to the plugin's controls (section 15).",
])
story += [P("Handy everywhere", "h2")]
story += bullets([
    "<b>Double-click</b> a knob to reset it to its default.",
    "<b>Right-click</b> any knob, button or menu to MIDI-learn it, clear its controller, or reset it.",
    "<b>Hover</b> over a control to see its full name and what it does.",
    "<b>Resize</b> the window from its bottom-right corner (50% to 150%); it keeps its shape and remembers its size.",
])
story += [PageBreak()]

# 5 how it works
story += [P("5  How it works", "h1"),
          P("A compressor has two halves: a <b>detector</b> that listens and decides how much to turn the sound down "
            "(the <b>gain reduction</b>, GR), and a <b>gain stage</b> that does the turning down. In X-9 both halves "
            "have bass-specific extras."),
          figure(signal_flow(), "Signal flow. Top: the sound you hear. Bottom: the detector, which you only hear with LISTEN.")]
story += bullets([
    "<b>The detector</b> listens to the bass itself (INTERNAL) or to the sidechain input (EXTERNAL). The signal is "
    "high-passed (SC HPF), optionally boosted around the FOCUS frequency, and measured - from instant peaks to a "
    "smoothed average, as set by ACCENT. THRESHOLD, RATIO and KNEE turn that level into a target reduction, and "
    "ATTACK and RELEASE set how fast it gets there and lets go.",
    "<b>The gain stage</b> splits the bass at the X-OVER frequency. The upper band gets the full reduction; the sub "
    "gets SUB COMP's share of it. The sub can be driven (SUB DRIVE), then the model adds its colour, DRIVE adds "
    "saturation and makeup restores the level.",
    "<b>MIX</b> blends with the dry signal - split by the same crossover, so the two line up perfectly.",
    "Everything runs at twice the sample rate, so drive and colour stay clean. Latency is 3 samples, reported to your DAW.",
])
story += [CondPageBreak(3.6 * inch)]

# 6 input
story += [P("6  Input", "h1"),
          Table([[panel_img("input", 1.45 * inch),
                  [P("The input stage sets how hard the bass hits the compressor."),
                   controls([("in_gain", "Gain before everything else. More input means more compression and more model "
                                         "colour - like turning a hardware unit's input up.")], accent=BURNT,
                            widths=[0.65 * inch, 2.15 * inch, 1.2 * inch, 0.7 * inch]),
                   Spacer(1, 6),
                   P(f"The meter and the {M('PEAK dB')} readout show the level after INPUT, held for 1.5 seconds. "
                     "The readout turns pink above about 0 dBFS. Bass synths are often hot: if the readout sits near or "
                     "above 0, turn INPUT down - X-9 has plenty of headroom inside, but it keeps THRESHOLD in a "
                     "sensible place.")]]],
                colWidths=[1.65 * inch, 4.85 * inch],
                style=TableStyle([("VALIGN", (0, 0), (-1, -1), "TOP"), ("LEFTPADDING", (0, 0), (-1, -1), 0)])),
          Spacer(1, 4)]

# 7 compressor
story += [CondPageBreak(4 * inch), P("7  Compressor", "h1"),
          panel("comp", 6.5 * inch, "The compressor panel. The line under the knobs describes the selected model."),
          controls([("cmp_model", "The character of the compressor (table below)."),
                    ("cmp_thresh", "The level where compression starts. Lower = more of the bass is compressed."),
                    ("cmp_ratio", "How firmly it holds above the threshold. 2:1 is gentle, 4:1 firm, 10:1 and up "
                                  "is limiting."),
                    ("cmp_attack", "How fast it reacts when the level goes up. Fast catches spikes; slower lets the "
                                   "start of each note (the click, the pluck) through."),
                    ("cmp_release", "How fast it lets go when the level drops."),
                    ("cmp_knee", "How gradually compression starts around the threshold. 0 = sudden, high = smooth."),
                    ("cmp_accent", "Detector character: 0% reacts to instant peaks and evens out accents and "
                                   "resonance spikes; 100% reacts to the average level and lets accents punch."),
                    ("cmp_makeup", "Extra level after compression, on top of AUTO."),
                    ("cmp_auto", "Adaptive makeup: keeps the output as loud as the input (below)."),
                    ("cmp_relsync", "Release follows your DAW's tempo instead of the RELEASE knob."),
                    ("cmp_reldiv", "Release length when SYNC is on: 1/64 note to a whole bar, with triplets (T) and "
                                   "dotted (.) values.")], accent=TEAL)]
story += [P("The four models", "h2"),
          table([["MODEL", "HOW IT BEHAVES", "GOOD FOR"],
                 ["<b>VCA</b>", "Clean and exact: does what the knobs say, adds nothing.", "Everything; precise control."],
                 ["<b>OPTO</b>", "Slower attack, softer knee, and a release that follows the music: short notes let go "
                                 "quickly, long held notes let go slowly. Barely any colour.",
                  "808 tails, slides and glides; smooth levelling."],
                 ["<b>FET</b>", "Fast and grabby (attack about 2.5x quicker than the knob), with odd-harmonic bite "
                                "that grows as it works harder.", "Acid lines, aggressive and parallel squash."],
                 ["<b>DIODE</b>", "Always a wide knee (10 dB or more) and warm, even-harmonic thickness as it works.",
                  "303 squash and glue; gritty hybrid basses."]],
                [0.75 * inch, 3.6 * inch, 2.15 * inch], accent=TEAL)]
story += [P("ACCENT: flatten or punch", "h2"),
          P("A 303 accent is a sudden jump in level and brightness, and a high-resonance filter sweep makes sharp peaks. "
            "With <b>ACCENT at 0%</b> the detector reacts to those instant peaks, so it clamps them: the line comes out "
            "even and controlled. Towards <b>100%</b> it reacts to the average level instead, which takes a moment to "
            "rise - so each accent's first punch gets through before the compressor catches up. Use low settings to tame "
            "a wild line, high settings to keep its attitude while still controlling the overall level.")]
story += [P("AUTO makeup", "h2"),
          P("Compression makes things quieter, and louder always sounds \"better\" - which makes compressors hard to "
            "judge. With <b>AUTO</b> on, X-9 measures the long-term level (about 1.5 seconds) before and after the gain "
            "reduction and adds the difference back, so the output stays level with the input whatever level the "
            "bass arrives at. It holds still during silence, so it doesn't jump when the next note comes in."),
          P("DRIVE, the model's colour and SUB LEVEL still change the level on top, as you'd expect. Turn AUTO off when "
            "you want the level to drop, such as ducking under a kick (the 808 KICK DUCK preset does this)."),
          figure(transfer_curves(), "How RATIO and KNEE shape the compressor (threshold -24 dB, no makeup). "
                                    "The dashed diagonal is no compression."),
          note("<b>Release SYNC</b> sets the release to a note length at your DAW's tempo (the Standalone assumes "
               "120 BPM). Short divisions (1/32, 1/16) make the bass breathe in time; longer ones (1/8, 1/4) give a "
               "slow, pumping swell. RELEASE is dimmed while SYNC is on.", CYAN),
          PageBreak()]

# 8 displays
story += [P("8  Transfer curve, GR meter and history", "h1"),
          panel("transfer", 4.8 * inch, "TRANSFER // GR: the curve, the GR meter and the readouts.")]
story += bullets([
    "<b>Transfer curve</b> - input level across, output level up, both in dB. It is drawn from THRESHOLD, RATIO, KNEE "
    "(including the model's own knee) and the current makeup. The pink line is the threshold and the dashed diagonal is "
    "\"no change\". The <b>orange dot</b> is where the detector is right now - watch it ride up the curve on each note.",
    "<b>GR meter</b> - gain reduction from 0 down to -24 dB, growing down from the top. The white tick holds the "
    "deepest reduction for 1.5 seconds.",
    f"<b>Readouts</b> - {M('IN')} and {M('OUT')} levels in dB, {M('MKUP')} the makeup being applied (with "
    f"{M('A')} when AUTO is on) and {M('SC')}: the sidechain source, {M('LISTEN')} when you're auditioning the "
    f"detector, or {M('NO INPUT')} in pink if EXTERNAL has nothing routed.",
])
story += [Spacer(1, 4),
          Table([[panel_img("history", 2.6 * inch),
                  [P("GR history", "h2"),
                   P("The last 3 seconds, scrolling right to left: the <b>input</b> level as a filled cyan shape, the "
                     "<b>output</b> as a cyan line and the <b>gain reduction</b> in pink, hanging from the top (deeper = "
                     "more reduction)."),
                   P("Use it to see the attack and release at work: on an 808 the pink shape should drop on the hit and "
                     "recover through the tail; on an acid line it should dip on accents. If it never comes back up "
                     "between notes, the release is too long for the tempo.")]]],
                colWidths=[2.75 * inch, 3.75 * inch],
                style=TableStyle([("VALIGN", (0, 0), (-1, -1), "TOP"), ("LEFTPADDING", (0, 0), (-1, -1), 0)])),
          PageBreak()]

# 9 sidechain
story += [P("9  Sidechain", "h1"),
          Table([[panel_img("sidechain", 2.2 * inch),
                  P("The sidechain is what the compressor <i>listens</i> to. Nothing here changes the sound directly - it "
                    "changes what makes the compressor react. Turn on <b>LISTEN</b> to hear the detector's signal "
                    "instead of the output while you set these up (remember to switch it off: LISTEN is never saved "
                    "in presets).")]],
                colWidths=[2.35 * inch, 4.15 * inch],
                style=TableStyle([("VALIGN", (0, 0), (-1, -1), "TOP"), ("LEFTPADDING", (0, 0), (-1, -1), 0)])),
          Spacer(1, 6),
          controls([("sc_source", "<b>INTERNAL</b>: the bass itself (after INPUT). <b>EXTERNAL</b>: the plugin's "
                                  "sidechain input - typically a kick drum."),
                    ("sc_listen", "Hear the detector's signal (after SC HPF and FOCUS)."),
                    ("sc_hpf", "High-pass filter on the detector (24 dB/oct). Raising it stops the sub from pumping "
                               "the compressor: it then reacts to the harmonics and click instead."),
                    ("sc_focus", "Centre of a bell boost in the detector. Put it on the 303's squelch (often "
                                 "1-1.5 kHz) to make the compressor react to the resonance."),
                    ("sc_amount", "How much FOCUS is boosted. 0 dB = off.")], accent=BURNT)]
story += [P("Taming squelch with FOCUS", "h2"),
          P("Turn on LISTEN, set BOOST to about +9 dB and sweep FOCUS while the line plays until the resonant peaks jump "
            "out. Switch LISTEN off: now the compressor clamps those peaks harder than the rest of the line. A fast "
            "attack (under 1 ms) and ACCENT near 0% make this most effective - see the 303 SQUELCH TAMER preset.")]
story += [P("Ducking under a kick (EXTERNAL)", "h2"),
          P("Route the kick to X-9's sidechain input, set SOURCE to EXTERNAL and load <b>808 KICK DUCK</b>, or set a "
            "fast attack, a high ratio and a synced release of about 1/8. How to route a sidechain depends on your DAW "
            "(and its version); typically:")]
story += [table([["DAW", "ROUTING"],
                 ["<b>Reaper</b>", "Give the bass track 4 channels, send the kick track to channels 3/4 of the bass track."],
                 ["<b>Ableton Live</b>", "Open the plugin's sidechain section in the device title bar and pick the kick track."],
                 ["<b>Bitwig</b>", "Choose the kick in the plugin's sidechain input selector."],
                 ["<b>Cubase / Nuendo</b>", "Activate side-chain on the plugin, then add a side-chain send from the kick."],
                 ["<b>Studio One</b>", "Click the sidechain button in the plugin window and add a send from the kick."],
                 ["<b>FL Studio</b>", "Send the kick's mixer track to the bass's mixer track (sidechain), then pick it "
                                     "as the plugin's input in the wrapper's processing settings."]],
                [1.3 * inch, 5.2 * inch], accent=BURNT),
          PageBreak()]

# 10 low end
story += [P("10  Low end // 808", "h1"),
          panel("lowend", 2.9 * inch, "LOW END // 808 with the 808 SUB LOCK preset: the sub is compressed only 20% and driven a little."),
          P("A crossover splits the bass at X-OVER into a <b>sub band</b> and everything above. The compressor still "
            "listens to everything (as set in the sidechain panel), but you choose how much of its work reaches the sub."),
          controls([("low_xover", "Where the sub band ends. 80-120 Hz suits most 808s; lower for very deep subs."),
                    ("low_comp", "How much of the gain reduction reaches the sub. 100% = the whole bass is compressed "
                                 "together; 0% = the sub is never compressed, only the harmonics and click are."),
                    ("low_drive", "Saturates the sub band, adding 2nd and 3rd harmonics so the 808 is heard on "
                                  "phones and small speakers. Kept roughly level at normal bass levels."),
                    ("low_level", "Level of the sub band.")], accent=MAGENTA)]
story += [P("Why it helps", "h2")]
story += bullets([
    "<b>Steady sub, controlled top:</b> with SUB COMP low, the fundamental stays rock solid while the knock and "
    "harmonics are compressed - punchy without the low end wobbling (808 SUB LOCK).",
    "<b>Fewer low-frequency artefacts:</b> very fast attack and release times can distort a slow sub wave. Lowering "
    "SUB COMP keeps those settings off the sub.",
    "<b>Translation:</b> SUB DRIVE makes the 808 audible on small speakers without turning it up.",
    "The dry signal (for MIX) goes through the same crossover, so with SUB COMP 100%, SUB DRIVE 0% and SUB LEVEL "
    "0 dB the split is completely transparent.",
])
story += [Spacer(1, 2), figure(envelope_figure(), "Lifting an 808 tail (shape only). A long release turns the whole hit "
                                                   "down; a fast attack with a release around 100 ms clamps the head "
                                                   "and lets the tail come up."),
          PageBreak()]

# 11 output
story += [P("11  Output", "h1"),
          Table([[panel_img("output", 2.5 * inch),
                  P("The last stage: saturation, the parallel blend and the final level. The meter shows the output "
                    "peak level.")]],
                colWidths=[2.65 * inch, 3.85 * inch],
                style=TableStyle([("VALIGN", (0, 0), (-1, -1), "TOP"), ("LEFTPADDING", (0, 0), (-1, -1), 0)])),
          Spacer(1, 6),
          controls([("out_drive", "Saturation on the compressed signal: warmth at low settings, grit at high ones. "
                                  "Normalised so it adds character rather than a big jump in level."),
                    ("out_mix", "Dry / wet. Below 100% = parallel (\"New York\") compression: heavy squash blended "
                                "with the untouched bass keeps the transients and adds density."),
                    ("out_gain", "Final level."),
                    ("out_clip", "Soft clipper: rounds off peaks above about -3 dBFS and never goes over 0 dBFS. "
                                 "Handy after heavy DRIVE."),
                    ("out_bypass", "The same as the BYPASS button in the header (and your DAW's bypass).")],
                   accent=MAGENTA),
          Spacer(1, 6),
          note("<b>Parallel trick:</b> set RATIO 20:1, THRESHOLD around -40 dB, a fast attack and MIX around 30-40%. The "
               "bass keeps its natural attack, but the quiet parts come up underneath it (BASS PARALLEL PUNCH).", PINK),
          PageBreak()]

# 12 presets
DESC = {
    "INIT": "Every control at its default: VCA, -18 dB, 4:1, AUTO on. A clean start.",
    "303 ACID GLUE": "Gentle 3:1 with a soft knee - holds a 303 line together without dulling the squelch.",
    "303 SQUELCH TAMER": "DIODE with the detector focused on 1.2 kHz (+9 dB): reins in screaming resonance peaks.",
    "303 ACCENT PUNCH": "12 ms attack and ACCENT 90%: a steady line, but accents still snap through.",
    "303 RESO LIMITER": "FET at 20:1 with a 0.1 ms attack and CLIP: a safety net for wild resonance sweeps.",
    "303 ACID SMASH": "Heavy FET squash with drive, blended 55% wet: parallel aggression.",
    "303 DIODE SQUASH": "Deep DIODE compression, wide knee and some drive: thick, warm and gluey.",
    "303 TEMPO PUMP": "Release synced to 1/16 notes: the line breathes in time.",
    "303/808 RUBBER THUMP": "OPTO with the sub only 60% compressed and a little sub drive: bouncy and round.",
    "303/808 SUB LAYER": "For a bass with a sub oscillator: sub less compressed and lifted, detector leaning on the mids.",
    "303/808 VOLCA GRIT": "DIODE plus sub drive and output drive: gritty small-synth bass.",
    "808 SUSTAIN": "Fast attack, 100 ms release: lifts the tail of long 808s.",
    "808 OPTO TAIL": "The same idea with OPTO's note-following release: smoother on long notes.",
    "808 KNOCK": "30 ms FET attack lets the click through before it clamps; sub drive adds knock.",
    "808 SUB LOCK": "SC HPF at 150 Hz and SUB COMP 20%: a rock-steady fundamental with a controlled top.",
    "808 TRAP DIRT": "DIODE, heavy sub drive, output drive and CLIP: a distorted trap 808.",
    "808 GLIDE SMOOTH": "Soft OPTO with a wide knee: evens out 808 glides and slides.",
    "808 KICK DUCK": "EXTERNAL sidechain, 10:1, release 1/8, AUTO off: ducks the bass under a kick (route it first).",
    "BASS PARALLEL PUNCH": "20:1 FET smash at 35% mix: density without losing the attack.",
    "BASS GENTLE LEVELER": "2:1 OPTO with a soft knee: just evens things out.",
}
missing = [n for n, _ in PRESETS if n not in DESC]
assert not missing, f"describe these presets in make_manual.py: {missing}"

def group_of(name):
    for pre, title in [("303/808 ", "HYBRID"), ("303 ", "303 // ACID"), ("808 ", "808 // SUB"), ("BASS ", "ANY BASS")]:
        if name.startswith(pre): return title
    return "START"

rows = [["PRESET", "WHAT IT DOES", "MODEL", "THRESH", "RATIO", "ATTACK", "RELEASE"]]
group_rows = []
last = None
for name, vals in PRESETS:
    g = group_of(name)
    if g != last:
        group_rows.append(len(rows)); rows.append([f"<b>{g}</b>", "", "", "", "", "", ""]); last = g
    rel = (SPECS["cmp_reldiv"]["choices"][int(pval(vals, "cmp_reldiv"))] + " sync") if pval(vals, "cmp_relsync") >= 0.5 \
          else fmt(pval(vals, "cmp_release"), SPECS["cmp_release"])
    rows.append([f"<b>{name}</b>", DESC[name], fmt(pval(vals, "cmp_model"), SPECS["cmp_model"]),
                 fmt(pval(vals, "cmp_thresh"), SPECS["cmp_thresh"]), fmt(pval(vals, "cmp_ratio"), SPECS["cmp_ratio"]),
                 fmt(pval(vals, "cmp_attack"), SPECS["cmp_attack"]), rel])
pt = table(rows, [1.3 * inch, 2.3 * inch, 0.52 * inch, 0.6 * inch, 0.5 * inch, 0.6 * inch, 0.68 * inch],
           accent=PANEL, style="cells")
pt.setStyle(TableStyle([s for r in group_rows for s in
                        [("SPAN", (0, r), (-1, r)), ("BACKGROUND", (0, r), (-1, r), RULE)]]))
story += [P("12  Presets", "h1"),
          P(f"{len(PRESETS)} factory presets, in order from 303 to 808. Every one was level-matched: a bassline peaking "
            "at -6 dBFS comes out within about 1.5 dB of where it went in, so you can flip through them by ear. "
            "Thresholds assume a fairly hot bass; if a preset barely moves the GR readout, lower THRESHOLD or raise INPUT."),
          pt,
          P("Your own presets", "h2")]
story += bullets([
    "<b>Load:</b> click the preset LCD for the list (factory first, grouped; then yours). The arrows step through "
    "all of them.",
    "<b>Save:</b> click the LCD - <b>Save As...</b> names a new preset, <b>Save</b> updates the user preset you "
    "loaded. <b>Delete</b> removes it from the library (the current settings stay loaded).",
    "A preset holds every control except <b>BYPASS</b> and <b>LISTEN</b>. MIDI controller assignments aren't part "
    "of presets either (section 15).",
    "Your project remembers the loaded preset, including unsaved changes. Choose presets here rather than from your "
    "DAW's preset menu - DAW presets still work, they store everything.",
])
story += [P("Where they are stored", "h3"),
          table([["SYSTEM", "FOLDER"],
                 ["Windows", "%APPDATA%&#92;X-9 Bass Synth Compressor&#92;Presets   (paste into the Explorer address bar)"],
                 ["Linux", "~/.config/X-9 Bass Synth Compressor/Presets"]],
                [1.1 * inch, 5.4 * inch]),
          P(f"Presets are small {M('.x9preset')} text files (XML), so you can back them up or share them. Values are "
            "stored in real units by control name, so presets keep working in future versions; anything a preset "
            "doesn't mention loads at its default. <b>Open preset folder</b> in the menu takes you there.")]

# 13 recipes
story += [P("13  Recipes: 303, 808 and in between", "h1"),
          P("Starting points for common jobs. Set THRESHOLD for 3-8 dB of gain reduction on the loud notes, then adjust."),
          table([["GOAL", "MODEL", "ATTACK", "RELEASE", "ALSO"],
                 ["<b>Tame 303 resonance spikes</b>", "DIODE / FET", "0.1-1 ms", "40-80 ms",
                  "ACCENT 0-20%, FOCUS 1-1.5 kHz, BOOST +6-9 dB"],
                 ["<b>Even a 303 line, keep the squelch</b>", "VCA", "3-6 ms", "60-120 ms", "RATIO 3:1, KNEE 6-10 dB"],
                 ["<b>Let accents punch</b>", "VCA", "10-15 ms", "80-120 ms", "ACCENT 80-100%"],
                 ["<b>Pump in time</b>", "VCA", "1 ms", "SYNC 1/16", "RATIO 6:1, SC HPF 50 Hz"],
                 ["<b>Lift an 808 tail</b>", "VCA / OPTO", "3-6 ms", "80-120 ms", "RATIO 4-6:1, ACCENT 50%"],
                 ["<b>Keep the 808 click</b>", "FET", "20-30 ms", "100-150 ms", "ACCENT high, SUB DRIVE"],
                 ["<b>Stop the sub pumping</b>", "any", "-", "-", "SC HPF 80-150 Hz, or SUB COMP 20-60%"],
                 ["<b>808 on small speakers</b>", "any", "-", "-", "SUB DRIVE 25-50%, X-OVER 100-120 Hz"],
                 ["<b>Duck under the kick</b>", "VCA", "0.5 ms", "SYNC 1/8", "EXTERNAL, RATIO 10:1, AUTO off"],
                 ["<b>Parallel density</b>", "FET", "0.1-0.5 ms", "50-80 ms", "RATIO 12-20:1, MIX 30-55%"],
                 ["<b>Just level it</b>", "OPTO", "10 ms", "300 ms", "RATIO 2:1, KNEE 12 dB"]],
                [1.85 * inch, 0.85 * inch, 0.75 * inch, 0.8 * inch, 2.25 * inch], accent=ORANGE),
          P("Rules of thumb", "h2")]
story += bullets([
    "<b>Attack shapes the front of the note.</b> Under 1 ms catches resonance spikes; 10-30 ms lets the pluck or "
    "click through and makes the note sound punchier.",
    "<b>Release shapes the tail.</b> Short enough to recover before the next note, or every note after the first gets "
    "turned down too. On long 808s, around 100 ms lifts the tail; much longer just turns the whole hit down.",
    "<b>Pumping you don't want</b> is nearly always the sub driving the detector: raise SC HPF first.",
    "<b>Judge with BYPASS.</b> With AUTO on, bypassed and processed are about equally loud - listen to the shape, "
    "not the volume.",
    "<b>Distortion before or after?</b> Compressing after distortion controls the extra peaks it makes; distorting "
    "after compression gives a more even, constant grit. Try X-9 in both places.",
])
story += [PageBreak()]

# 14 with YF-21
story += [P("14  With Bassline YF-21", "h1"),
          P("X-9 was made as a partner for the Bassline YF-21 acid synth. Put it on the same track, after YF-21."),
          ]
story += bullets([
    "<b>Accents:</b> YF-21's accents (and its accent sweep, which pushes the cutoff higher on each accent in a row) "
    "are exactly what X-9's ACCENT control is about. Low ACCENT keeps a rising accent run under control; high ACCENT "
    "keeps its scream.",
    "<b>Resonance:</b> with high RESO on YF-21's 303 DIODE filter, try 303 SQUELCH TAMER and sweep FOCUS onto the "
    "peak with LISTEN on.",
    "<b>Slides:</b> slides hold the gate open, so the level stays up through a glide. OPTO's note-following release "
    "handles long slides smoothly.",
    "<b>Sub oscillator:</b> if you use YF-21's OSC 3 as a sub an octave down, 303/808 SUB LAYER keeps it steady "
    "under the squelch.",
    "<b>YF-21's distortion</b> comes before X-9 on the track, so X-9 controls its peaks. For grit that stays even, use "
    "X-9's own DRIVE instead.",
    "<b>Tempo:</b> both follow your DAW's tempo - YF-21's sequencer and X-9's synced release stay locked together.",
    "<b>MIDI learn:</b> both use the same MIDI learn. Learn X-9's THRESHOLD next to YF-21's CUTOFF and ride them "
    "together.",
])
story += [Spacer(1, 6),
          note("<b>Starting chain for acid:</b> YF-21 (any acid patch) -> X-9 303 ACID GLUE -> your reverb or delay. "
               "For a sub-heavy patch, start from 303/808 RUBBER THUMP instead.", ORANGE)]

# 15 MIDI learn
story += [PageBreak(), P("15  MIDI learn", "h1")]
story += bullets([
    "Click <b>MIDI LEARN</b> in the header. Every control gets a yellow outline with its controller number "
    f"({M('CC 74')}) or {M('--')} if it has none.",
    "Click a control, then move a knob or fader on your controller. Done - click the next one to keep going.",
    "<b>Esc</b> cancels; click MIDI LEARN again when you're finished. Right-click a control in learn mode to clear it.",
    "Outside learn mode, right-click any knob, button or menu and choose <b>Learn MIDI CC...</b>",
    "Each control listens to one controller; giving a controller to a new control frees the old one.",
    "Buttons switch on above the middle of the controller's travel; menus step through their choices.",
    "Your DAW must send MIDI to the effect: in most DAWs, route your controller (or a MIDI track) to X-9's MIDI input.",
])
story += [shot("learn_mode.png", width=5.6 * inch, caption="MIDI LEARN mode."),
          note("Controller assignments are saved with your <b>project</b>, not with presets - they describe your "
               "controller, so they stay put when you change presets.", ORANGE)]

# 16 troubleshooting
trouble = [
    ("The bass pumps / the low end wobbles", "Raise <b>SC HPF</b> so the sub doesn't drive the detector, or lower "
     "<b>SUB COMP</b>. A longer RELEASE also smooths it."),
    ("A preset barely does anything", "Your bass is quieter than the presets expect. Lower <b>THRESHOLD</b> or raise "
     "<b>INPUT</b> until the GR readout shows a few dB."),
    ("It sounds lifeless / the notes lost their punch", "Slower <b>ATTACK</b> (10-30 ms), higher <b>ACCENT</b>, less "
     "ratio - or use MIX for parallel compression."),
    ("808 sounds distorted or buzzy", "Very fast attack and release can bend a slow sub wave. Lengthen ATTACK and "
     "RELEASE a little, or lower SUB COMP so the sub is left alone. Check SUB DRIVE and DRIVE are where you want them."),
    ("The level jumps when I switch AUTO", "AUTO adds back what the compression takes away; switching it off drops "
     "the level by that much. Use MAKEUP instead if you want a fixed amount."),
    ("I hear a strange, filtered sound", "<b>LISTEN</b> is on - you're hearing the detector. Switch it off (sidechain panel)."),
    (f"The header says {M('NO SC')}", "SOURCE is EXTERNAL but nothing reaches the sidechain input, so X-9 is "
     "listening to the bass itself instead. Route a track to it (section 9) or set SOURCE to INTERNAL."),
    ("The ducking doesn't follow the kick", "Check the kick reaches the sidechain (LISTEN lets you hear it) and SOURCE "
     "is EXTERNAL. Lower SC HPF if the kick is very low."),
    ("The synced release is the wrong length", "SYNC uses the DAW's tempo; the Standalone assumes 120 BPM."),
    ("Output is clipping", "Lower <b>OUTPUT</b>, or switch on <b>CLIP</b> to keep peaks under 0 dBFS."),
    ("MIDI learn doesn't react", "Your DAW isn't sending MIDI to the effect - route the controller or a MIDI track to X-9."),
    ("No sound from the Standalone", "Options > Audio/MIDI Settings: pick an input and output device. On Linux, try "
     "another ALSA device, or JACK / pw-jack."),
    ("DAW doesn't list the plugin", "Check the .vst3 folder is in your VST3 folder (section 2) and rescan plugins. "
     "Look under effects / Dynamics, not instruments."),
    ("Windows says the app is unsafe", "Click More info > Run anyway. The app isn't signed with a paid certificate."),
]
story += [PageBreak(), P("16  Troubleshooting", "h1"),
          table([["PROBLEM", "WHAT TO DO"]] + [[f"<b>{a}</b>", b] for a, b in trouble], [2.3 * inch, 4.2 * inch]),
          PageBreak()]

# 17 credits
story += [P("17  Credits and license", "h1"),
          P(f"{NAME} is free software: you can redistribute it and/or modify it under the terms of the "
            "<b>GNU Affero General Public License</b>, version 3 or (at your option) any later version. It is "
            "distributed in the hope that it will be useful, but <b>without any warranty</b>; see the LICENSE file."),
          P("In short: you can use, study, change and share it. If you distribute a modified version, you must make its "
            "source code available under the same license."),
          P("It shares its user-interface code, fonts and preset system with Bassline YF-21 "
            f"({M('https://github.com/LexLongcoding/BasslineYF21')}), under the same license."),
          P("Built with", "h2")]
story += bullets([
    "<b>JUCE 8</b> (juce.com), used under the AGPLv3.",
    "<b>VST 3 SDK</b> by Steinberg Media Technologies GmbH. VST is a trademark of Steinberg Media Technologies GmbH; "
    f"{NAME} is not affiliated with Steinberg.",
    "<b>Orbitron</b> by The League of Moveable Type (instanced and renamed \"Decu Display\") and <b>Share Tech Mono</b> "
    "by Carrois Type Design - both under the SIL Open Font License 1.1.",
    "Made for basses in the spirit of the Roland TB-303 and TR-808. Not affiliated with Roland.",
])
story += [Spacer(1, 10), P(f"{NAME} - Copyright (C) 2026 LexLongcoding. Manual for version {VERSION}.", "cap")]

# ---------------------------------------------------------------- build
doc = BaseDocTemplate(OUT, pagesize=letter, leftMargin=inch, rightMargin=inch, topMargin=0.85 * inch,
                      bottomMargin=0.8 * inch, title=f"{NAME} User Manual", author="LexLongcoding")
frame = Frame(doc.leftMargin, doc.bottomMargin, doc.width, doc.height, id="f")
doc.addPageTemplates([PageTemplate(id="cover", frames=[frame], onPage=on_cover),
                      PageTemplate(id="body", frames=[frame], onPage=on_page)])
doc.build(story)
print("wrote", OUT)
