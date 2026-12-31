#!/usr/bin/env python3
"""Regenerate the README figures: python3 tools/battle-qa-art.py (standard library only)."""

import re
from html import escape
from math import atan2, cos, sin
from pathlib import Path

out = Path(__file__).resolve().parents[1] / "image" / "qa"
out.mkdir(parents=True, exist_ok=True)
# Draw each figure once. Resolve the semantic colors to literal SVG colors for each theme.
colors = {
    "paper": ("ffffff", "0d1117"),
    "panel": ("f6f8fa", "161b22"),
    "edge": ("d0d7de", "384351"),
    "ink": ("172438", "f0f6fc"),
    "dim": ("526479", "a8b8cb"),
    "line": ("8193a8", "8296af"),
    "blue": ("095fb9", "79c0ff"),
    "sky": ("eaf4ff", "102b47"),
    "green": ("00705a", "56dfbc"),
    "mint": ("e4f7ef", "0b332d"),
    "red": ("b53228", "ff938b"),
    "rose": ("fff0ec", "411e23"),
}
items = []


def add(s):
    items.append(s)


def group(name):
    add(f'<g id="{name}">')


def end():
    add("</g>")


def rect(x, y, w, h, c="panel", s="", r=7, sw=1):
    line = f' stroke="var(--{s})" stroke-width="{sw}"' if s else ""
    add(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{r}" fill="var(--{c})"{line}/>')


def dot(x, y, c="blue", r=5, stroke=None):
    line = f' stroke="var(--{stroke})" stroke-width="2"' if stroke else ""
    add(f'<circle cx="{x}" cy="{y}" r="{r}" fill="var(--{c})"{line}/>')


def text(x, y, t, n=18, c="ink", b=False, a="middle", mono=False):
    attr = (' font-weight="700"' if b else "") + (' font-family="monospace"' if mono else "")
    if a != "middle":
        attr += f' text-anchor="{a}"'
    add(f'<text x="{x}" y="{y}" fill="var(--{c})" font-size="{n}"{attr}>{escape(str(t))}</text>')


def left(x, y, t, n=18, c="ink", b=False):
    text(x, y, t, n, c, b, "start")


def path(d, c="line", w=2, dash=""):
    attr = f' stroke-dasharray="{dash}"' if dash else ""
    add(f'<path d="{d}" fill="none" stroke="var(--{c})" stroke-width="{w}"{attr}/>')


def line(x, y, x2, y2, c="line", w=2, dash=""):
    path(f"M{x} {y}L{x2} {y2}", c, w, dash)


def arrow(x, y, x2, y2, c="line", w=2):
    angle = atan2(y2 - y, x2 - x)
    x3 = x2 - 9 * cos(angle)
    y3 = y2 - 9 * sin(angle)
    line(x, y, round(x3, 1), round(y3, 1), c, w)
    a = 4.7 * sin(angle)
    b = 4.7 * cos(angle)
    add(f'<path d="M{x2} {y2}L{x3 + a:g} {y3 - b:g}L{x3 - a:g} {y3 + b:g}Z" fill="var(--{c})"/>')


def cross(x, y):
    path(f"M{x - 5} {y - 5}l10 10m0 -10l-10 10", "red", 2.6)


def label(x, y, t, c="blue"):
    left(x, y, t, 16, c, True)


def save(name, h, title, desc):
    body = ""
    depth = 1
    for node in items:
        if node == "</g>":
            depth -= 1
        body += "  " * depth + node + "\n"
        if node.startswith("<g "):
            depth += 1
    assert depth == 1
    template = f'''<svg xmlns="http://www.w3.org/2000/svg" width="720" height="{h}" viewBox="0 0 720 {h}" role="img" aria-labelledby="title desc" font-family="-apple-system, BlinkMacSystemFont, 'Segoe UI', sans-serif" text-anchor="middle">
  <title id="title">{escape(title)}</title>
  <desc id="desc">{escape(desc)}</desc>
  <rect x="0.5" y="0.5" width="719" height="{h - 1}" rx="12" fill="var(--paper)" stroke="var(--edge)"/>
{body}</svg>
'''
    for i, theme in enumerate(["light", "dark"]):
        src = template
        for key, pair in colors.items():
            src = src.replace(f"var(--{key})", f"#{pair[i]}")
        assert "var(--" not in src
        (out / f"{name}-{theme}.svg").write_text(src, encoding="utf-8")
    items.clear()


# The two axes deliberately use different scales: the second enlarges the window.
group("timer")
left(32, 38, "Morag", 21, "ink", True)
text(688, 38, "143 s observed  −  15 s offset  =  128 s", 18, "dim", False, "end")
rect(68, 90, 73, 24, "sky", r=2)
line(32, 102, 688, 102, "line")
for i in range(18):
    x = 69 + 36 * i
    line(
        x,
        96 if i not in (1, 16) else 90,
        x,
        109 if i not in (1, 16) else 114,
        "blue" if i == 1 else "line",
        1.5,
    )
arrow(645, 75, 105, 75, "blue")
text(375, 67, "15 s", 16, "blue", True)
dot(105, 102)
dot(645, 102, "ink")
text(645, 136, "143 s", 17, "dim")
text(105, 136, "128 s", 17, "blue", True)
path("M69 116L42 181M141 116L678 181", "line", 1.5, "5 5")
end()
group("search-window")
rect(42, 181, 636, 36, "sky", r=3)
for i in range(1, 40):
    x = 42 + 15.9 * i
    x = round(x, 1)
    line(x, 182, x, 216 if i % 5 == 0 else 194, "blue", 1)
line(42, 216, 678, 216, "blue")
dot(42, 216, "blue", 6)
dot(678, 216, "paper", 5, "blue")
for x, v, a in [(42, "127 s", "start"), (360, "128 s", "middle"), (678, "129 s", "end")]:
    text(x, 246, v, 18, "ink", True, a)
text(42, 273, "66,504,308", 17, "dim", False, "start", True)
text(678, 273, "67,551,619", 17, "dim", False, "end", True)
text(360, 273, "timer ticks", 16, "dim")
end()
# README Morag demo, published isilyudaru_v6 build 52686110500-1.
for x, name, n in [(194, "Full range", "1,047,311"), (526, "Fixed phase", "7,684")]:
    rect(x - 155, 296, 310, 71, "sky")
    text(x, 322, name, 16, "blue", True)
    text(x, 350, f"{n} candidates", 19, "ink", True)
path("M194 367V385H526V367")
arrow(360, 385, 360, 404)
rect(99, 406, 522, 51, "mint")
text(360, 439, "One match in both scans: seed 66960167", 19, "green", True)
save(
    "seed-window",
    480,
    "Morag: from observed time to timer ticks",
    "The full two-second window contains 1,047,311 seeds. The fixed phase leaves 7,684 candidates. Both scans match only seed 66960167.",
)

# public/app.js represents a frame in units of 1/32 tick to avoid drift.
clock_hz = 33_513_982
frame_clocks = 355 * 263 * 6
period32 = frame_clocks // 2
morag_seed = 66_960_167

group("frame-period")
left(32, 38, "One DS frame", 20, "ink", True)
text(688, 38, "64 clock cycles per timer tick", 17, "dim", False, "end")
rect(32, 62, 295, 67, "sky")
text(180, 90, "355 × 263 × 6", 18, "blue", True)
text(180, 115, f"{frame_clocks:,} clock cycles", 16, "ink")
text(360, 83, "÷ 64", 16, "dim", True)
arrow(336, 98, 384, 98)
rect(393, 62, 295, 67, "mint")
text(540, 90, f"{period32 / 32:,.5f} ticks", 18, "green", True)
text(540, 115, "1/32 tick short of 8,753", 16, "ink")
end()
group("drift")
left(32, 177, "Accumulated error in ticks", 18, "ink", True)
for err in (0, 8, 16, 24, 32):
    y = 372 - err * 5
    text(64, y + 6, err, 16, "dim", False, "end")
    line(80, y, 648, y, "edge", 1)
for count in (0, 256, 512, 768, 1024):
    x = 80 + count * 568 // 1024
    y = 372 - count * 5 // 32
    line(x, 212, x, 372, "edge", 1)
    text(x, 399, f"{count:,}", 16, "dim")
    dot(x, y, "red", 4)
line(80, 372, 648, 212, "red", 3)
line(80, 372, 648, 372, "green", 3)
left(112, 243, "8,753 ticks per frame", 17, "red", True)
text(648, 198, "+32 ticks", 17, "red", True, "end")
text(635, 356, "Exact period: no drift", 17, "green", True, "end")
text(360, 431, "Frames elapsed", 16, "dim")
end()
save(
    "frame-drift",
    455,
    "Rounding the frame period accumulates an error of 32 ticks",
    "A DS frame takes 560,190 clock cycles. Rounding its length up by 1/32 tick each time moves the predicted boundary 32 ticks ahead after 1,024 frames.",
)

# Use the same demo seed as the time-window diagram. The phase is signed:
# the remainder is closer to the following frame than to the previous one.
group("frame-distance")
frame_index = (32 * morag_seed + period32 // 2) // period32
boundary = frame_index * period32 / 32
phase = morag_seed - boundary
left(32, 38, "Morag · seed 66,960,167", 20, "ink", True)
text(688, 38, "Distance in timer ticks", 16, "dim", False, "end")
left(46, 84, f"Frame {frame_index - 1:,}", 16, "dim", True)
text(674, 84, f"Frame {frame_index:,}", 16, "dim", True, "end")
text(360, 84, "8,752.96875 ticks", 17, "ink", True)
line(46, 109, 674, 109)
for x in (46, 674):
    line(x, 96, x, 122, "ink")
# Magnify the final 80 ticks of the frame, not the whole interval.
start_x = round(674 - 628 * 80 * 32 / period32, 2)
rect(start_x, 96, round(674 - start_x, 2), 26, "blue", r=0)
line(start_x, 122, 46, 204, "line", 1.5, "5 5")
line(674, 122, 674, 204, "line", 1.5, "5 5")
left(46, 154, "Last 80 ticks", 16, "blue", True)
end()
group("signed-phase")
scale = 628 / 80
seed_x = round(674 + phase * scale, 2)
rect(108.8, 204, 502.4, 34, "mint", r=2)
line(46, 221, 674, 221)
for offset in (-72, -8, 0):
    x = round(674 + offset * scale, 1)
    line(x, 201, x, 243, "ink" if offset == 0 else "green")
    text(x, 266, str(offset).replace("-", "−"), 17, "ink" if offset == 0 else "green", True)
arrow(674, 188, seed_x, 188, "blue")
text((674 + seed_x) / 2, 175, f"{phase:g} ticks", 18, "blue", True)
line(seed_x, 188, seed_x, 243, "blue")
dot(seed_x, 221, "blue", 6)
text(seed_x, 266, "Seed", 17, "blue", True)
rect(32, 299, 656, 81, "panel")
text(360, 330, f"{morag_seed:,} − {boundary:,.4f} = {phase:g}", 19, "ink", True)
text(360, 359, "The seed falls inside the fixed window. Keep it.", 17, "green", True)
end()
save(
    "signed-phase",
    404,
    "The Morag seed falls just before the nearest frame boundary",
    "The nearest frame boundary is 66,960,210.9375. The seed lies 43.9375 ticks before it, inside the accepted interval from minus 72 to minus 8 ticks.",
)

# The same 30-second example feeds the timestamp and seed-window diagrams.
# querySeedRanges subtracts two perfNow readings before converting ms to µs.
start_ms, end_ms = 12_000, 42_000
delta_us = (end_ms - start_ms) * 1000
seconds = delta_us // 1_000_000
numerator = delta_us * clock_hz
denominator = 1_000_000 * frame_clocks
estimated = numerator / denominator
frames = (numerator + denominator // 2) // denominator

group("timestamps")
left(32, 38, "Two readings on the same clock", 20, "ink", True)
text(688, 38, "Manual or BGM", 16, "dim", False, "end")
for x, name, stamp in [(110, "Reference battle", start_ms), (610, "Next battle", end_ms)]:
    text(x, 84, name, 17, "ink", True)
    text(x, 112, f"{stamp:,} ms", 18, "blue", True)
    line(x, 126, x, 154, "blue")
    dot(x, 140, "blue", 5)
arrow(114, 140, 602, 140, "blue")
text(360, 124, f"Δt = {delta_us:,} µs", 18, "blue", True)
text(360, 188, f"{delta_us:,} µs ÷ {denominator / clock_hz:,.3f} µs per frame", 18, "ink")
end()
line(32, 212, 688, 212, "edge", 1)
group("nearest-frame")
left(32, 249, "Round to the nearest frame", 18, "ink", True)
low = int(estimated)
marker = round(86 + (estimated - low) * 548, 2)
rect(360, 300, 274, 30, "mint", r=2)
line(86, 315, 634, 315)
for x, value in [(86, f"{low:,}"), (360, f"{low:,}.5"), (634, f"{low + 1:,}")]:
    line(x, 295, x, 335, "dim" if x != 634 else "green")
    text(x, 360, value, 17, "dim" if x != 634 else "green", True)
text(marker, 287, f"{estimated:,.3f}", 18, "blue", True)
dot(marker, 315, "blue", 6)
arrow(marker + 10, 315, 632, 315, "green", 3)
text(360, 404, f"Estimated gap: {frames:,} frames", 20, "green", True)
end()
save(
    "frame-estimate",
    431,
    "From two timestamps to an estimated frame count",
    "Readings of 12,000 and 42,000 milliseconds are 30,000,000 microseconds apart. The gap spans 1,794.783 frames, closer to 1,795 than to 1,794.",
)

# The predicted seed windows below show inclusive endpoints.
group("elapsed-time")
left(32, 38, "Next encounter", 20, "ink", True)
text(688, 38, f"Reference seed: {morag_seed:,}", 17, "dim", False, "end")
rect(32, 61, 656, 64, "sky")
frame_ms = 1000 * frame_clocks / clock_hz
text(360, 101, f"{seconds * 1000:,} ms ÷ {frame_ms:.6f} ms ≈ {estimated:,.3f} frames", 19, "blue", True)
arrow(360, 126, 360, 150)
text(360, 179, f"Nearest frame count: {frames:,}", 19, "ink", True)
path("M360 191V207H141M360 207H579")
end()
group("three-centers")
for x, step in [(141, -1), (360, 0), (579, 1)]:
    k = frames + step
    center = morag_seed + (k * period32 + 16) // 32
    arrow(x, 207, x, 228)
    rect(x - 102, 230, 204, 161, "mint" if step == 0 else "panel", "edge")
    text(x, 260, f"{k:,} frames", 17, "ink", True)
    text(x, 294, f"{center:,}", 20, "green", True)
    line(x - 85, 310, x + 85, 310, "edge", 1)
    for y, sign in [(340, -1), (370, 1)]:
        text(
            x,
            y,
            f"{'−' if sign < 0 else '+'}32: {center + sign * 32:,}",
            16,
            "dim",
            False,
            "middle",
            True,
        )
text(360, 427, "Each center includes 32 ticks on either side.", 17, "dim")
text(360, 464, "65 + 65 + 65 = 195 candidates", 21, "green", True)
end()
save(
    "predicted-frames",
    490,
    "Predicting three candidate windows from a 30-second gap",
    "Starting at the Morag seed, an illustrative 30 seconds gives about 1,794.783 frames. Search 65 seeds around each of the centers for 1,794, 1,795 and 1,796 frames.",
)

# public/app.js: phaseSeedWindows and battleAutoTimer.querySeedRanges.
group("fixed-phase")
label(32, 37, "First encounter")
text(688, 37, "Ticks relative to a frame boundary", 16, "dim", False, "end")
rect(104, 64, 448, 30, "sky", r=3)
line(48, 79, 672, 79)
line(104, 79, 552, 79, "blue", 4)
for x, s in [(104, "−72"), (328, "−40"), (552, "−8"), (608, "0")]:
    line(x, 60, x, 98, "blue" if x != 608 else "ink")
    text(x, 120, s, 17, "blue" if x != 608 else "ink", True)
dot(328, 79)
end()
line(32, 142, 688, 142, "edge", 1)
group("relative-phase")
label(32, 174, "Reference seed available")
text(688, 174, "Ticks from the reference phase", 16, "dim", False, "end")
rect(192, 199, 336, 30, "sky", r=3)
line(48, 214, 672, 214)
line(192, 214, 528, 214, "blue", 4)
for x, s in [(192, "−24"), (360, "0"), (528, "+24")]:
    line(x, 195, x, 233, "blue")
    text(x, 255, s, 17, "blue", True)
dot(360, 214)
end()
line(32, 276, 688, 276, "edge", 1)
group("external-timer")
label(32, 310, "Reference seed + external timer", "green")
text(688, 310, "Three predicted frames", 16, "dim", False, "end")
for x, cap in [(138, "One earlier"), (360, "Estimate"), (582, "One later")]:
    text(x, 350, cap, 17, "ink", True)
    rect(x - 88, 364, 176, 36, "mint", r=3)
    for j in range(-8, 9):
        line(x + j * 10, 370 if j % 4 == 0 else 376, x + j * 10, 394, "green", 1.5)
    text(x, 426, "±32 ticks", 17, "green", True)
text(360, 470, "3 × 65 = 195 seeds", 23, "green", True)
text(360, 500, "No match? Retry with the normal phase window.", 17, "dim")
end()
save(
    "phase-windows",
    525,
    "Phase windows on real hardware",
    "Use the fixed phase for the first encounter or the reference phase for later encounters. With external timing, first try 65 seeds around each of three predicted centers. The frames are shown separately, not to scale.",
)

# A hypothetical 8-byte record, not an allocated lookup table.
group("stored-seeds")
left(32, 37, "One day of timer values", 20, "ink", True)
text(688, 37, "8 bytes per seed", 17, "dim", False, "end")
for i in range(24):
    rect(36 + i * 27, 59, 24, 31, "sky", r=2)
left(36, 116, "0 h", 16, "dim")
text(684, 116, "24 h", 16, "dim", False, "end")
text(360, 116, "362 GB of seeds alone", 19, "blue", True)
end()
line(32, 143, 688, 143, "edge", 1)
group("possible-commands")
text(360, 179, "One seed", 20, "blue", True)
dot(360, 197, "blue", 5)
path("M360 197V212H135M360 212H585")
for x, t in [(135, "Attack"), (360, "Defend"), (585, "Heal")]:
    arrow(x, 212, x, 232)
    rect(x - 92, 234, 184, 42, "panel", "edge")
    text(x, 261, t, 18, "ink", True)
    for dx in [-54, 0, 54]:
        line(x, 277, x + dx, 314, "line", 1.5)
        dot(x + dx, 314, "paper", 5, "blue")
text(360, 354, "Each command can change the next state and RNG position.", 17, "dim")
end()
save(
    "precomputation",
    380,
    "What would a table of seeds contain?",
    "A day of 8-byte timer values takes about 362 GB. Storing seeds does not store the outcomes of every possible command sequence. The branches are illustrative.",
)

# bilyouma_new_arugo: lcg.h streaming and cached draws (schematic indices).
group("stream")
label(32, 36, "BruteForcer")
text(688, 36, "One observation history, many seeds", 17, "dim", False, "end")
for row, (t, n, result) in enumerate(
    [("Seed A", 2, "Mismatch"), ("Seed B", 4, "Mismatch"), ("Seed C", 7, "Match")]
):
    y = 80 + row * 45
    left(35, y + 6, t, 17, "ink", True)
    for j in range(7):
        x = 146 + j * 55
        if j >= n:
            line(x + 9, y, x + 37, y, "edge", 2, "4 4")
            continue
        fail = j == n - 1 and row != 2
        rect(x, y - 16, 46, 32, "rose" if fail else "mint" if row == 2 else "sky", r=4)
        if fail:
            cross(x + 23, y)
        else:
            text(x + 23, y + 6, j + 1, 16, "green" if row == 2 else "blue", True)
    left(556, y + 6, result, 17, "green" if row == 2 else "red", True)
end()
line(32, 210, 688, 210, "edge", 1)
group("shared-table")
label(32, 245, "Searcher", "green")
text(688, 245, "One seed, many commands", 17, "dim", False, "end")
left(35, 297, "Seed C", 17, "ink", True)
for j in range(7):
    x = 146 + j * 55
    rect(x, 275, 46, 32, "mint", r=4)
    text(x + 23, 297, j + 1, 16, "green", True)
left(556, 297, "C table", 17, "green", True)
for k, (t, n) in enumerate([("Attack", 5), ("Defend", 3)]):
    y = 345 + k * 45
    left(35, y + 5, t, 17, "ink", True)
    line(169, y, 169 + (n - 1) * 55, y, "green", 2)
    for j in range(n):
        dot(169 + j * 55, y, "green", 5)
    arrow(169 + (n - 1) * 55, y, 169 + n * 55 - 9, y, "green")
    dot(169 + n * 55, y, "paper", 6, "green")
    left(187 + n * 55, y + 5, "next draw", 16, "green")
text(360, 440, "Illustrative draw positions. Both commands reuse the same values.", 16, "dim")
end()
save(
    "rng-access",
    466,
    "Generating draws on demand versus reusing a C table",
    "For matching, stop when an observation disagrees. For search, reuse the same table for all commands. Different commands can leave the cursor at different positions.",
)

# RandomScale.h: the two adjacent binary32 values below and at 0.5.
group("boundary")
left(32, 37, "Two-way choice", 20, "ink", True)
text(688, 37, "x = 0x7fffffc0", 18, "dim", False, "end", True)
for y in (97, 188):
    rect(66, y - 12, 294, 24, "sky", r=1)
    rect(360, y - 12, 294, 24, "mint", r=1)
    line(66, y, 654, y, "line", 1.5)
    line(360, y - 18, 360, y + 18, "ink", 1.5)
left(66, 70, "0.4999999702…", 16, "dim")
text(360, 70, "Midpoint", 16, "ink", True)
text(654, 70, "0.5", 17, "green", True, "end")
line(66, 79, 66, 115, "ink", 1.5)
arrow(374, 97, 646, 97, "green")
dot(654, 97, "green", 6)
end()

# One binary32 step below 0.5 is 2^-25. The original 2.3 px gap becomes 147 px.
group("midpoint-zoom")
zoom = 64
half_width = 294 / zoom
for direction in (-1, 1):
    x = 360 + direction * half_width
    line(x, 82, x, 112, "line", 1)
    line(x, 112, 360 + direction * 294, 176, "line", 1.5, "5 5")
text(360, 153, "64× zoom", 16, "dim", True)
midpoint = 0x7FFFFFC0 / 2**32
unit = 0x7FFFFFC0 / (2**32 - 1)
point = round(360 + (unit - midpoint) * 2**25 * 588 * zoom, 2)
dot(point, 188, "blue", 7)
path("M360 206V215H200V225", "ink", 1.5)
line(point, 195, point, 225, "blue", 1.5)
text(200, 247, "x / 2³²  (midpoint)", 17, "ink", True)
text(point, 247, "x / (2³² − 1)", 17, "blue", True)
for x, value, color in [(200, midpoint, "dim"), (point, unit, "blue")]:
    text(x, 272, f"{value:.16f}"[:14] + "…", 17, color, mono=True)
end()
line(32, 295, 688, 295, "edge", 1)
line(360, 317, 360, 436, "edge", 1)
for x, t, n, d, c, bg in [
    (183, "Integer approximation", "x / 2³² < 0.5", "0", "blue", "sky"),
    (537, "Game rounding", "Rounded unit = 0.5", "1", "green", "mint"),
]:
    text(x, 333, t, 18, "ink", True)
    text(x, 364, n, 18, "dim")
    rect(x - 135, 385, 270, 51, bg)
    text(x, 418, "× 2, truncate  →  " + d, 19, c, True)
save(
    "binary32",
    463,
    "A value just above the binary32 midpoint",
    "The high word divided by 2³² − 1 lies just above the midpoint between two binary32 values and rounds to 0.5. Scaling by two then gives 1, while integer scaling gives 0.",
)

# Gernick: reduce HP per recipient, compare only the displayed average.
group("hits")
text(360, 39, "Multithrust", 21, "ink", True)
path("M360 52V68H180M360 68H540")
for x, who, n in [(180, "Armored enemy", 46), (540, "Gernick", 122)]:
    arrow(x, 68, x, 89)
    rect(x - 143, 91, 286, 83, "sky")
    text(x, 121, who, 18, "blue", True)
    text(x, 154, f"{n} damage", 21, "ink", True)
    arrow(x, 175, x, 217, "blue")
    text(x, 243, f"HP − {n}", 21, "blue", True)
end()
group("display")
path("M268 174V193H452V174", "green", 2)
arrow(360, 193, 360, 262, "green")
rect(152, 264, 416, 81, "mint")
text(360, 294, "Displayed average", 17, "green", True)
text(360, 327, "(46 + 122) / 2 = 84", 22, "ink", True)
text(360, 378, "Compare 84 with the observation. Keep both HP updates.", 17, "dim")
end()
save(
    "multithrust",
    405,
    "One displayed average, two HP updates",
    "The armored enemy loses 46 HP and Gernick loses 122 HP. The observed damage is the average, 84, not the damage to either target.",
)

# reokonn_lv8_new_arugo: a possible one-draw difference while defending.
group("equipment")
left(32, 37, "Wight Knight · Lv8", 20, "ink", True)
text(688, 37, "Same command: Defend", 17, "dim", False, "end")
for j in range(6):
    text(275 + j * 72, 86, ["…", "n − 1", "n", "n + 1", "n + 2", "…"][j], 16, "dim", True)
for i, (caption, atk, k, col, bg) in enumerate(
    [("Sword", "57 ATK", 3, "blue", "sky"), ("Bare hands", "28 ATK", 2, "green", "mint")]
):
    y = 145 + i * 107
    left(32, y - 4, caption, 19, "ink", True)
    left(32, y + 21, atk, 17, "dim")
    for j in range(6):
        x = 275 + j * 72
        rect(
            x - 31,
            y - 21,
            62,
            42,
            bg if j <= k else "panel",
            col if j == k else "edge",
            5,
            2 if j == k else 1,
        )
        if j == k:
            text(x, y + 6, "Next", 16, col, True)
        elif j < k:
            path(f"M{x - 8} {y}l6 6l11 -13", col, 2.6)
    arrow(275 + k * 72, y + 54, 275 + k * 72, y + 25, col)
end()
text(360, 335, "Defending unarmed can consume one fewer draw.", 18, "ink", True)
text(360, 364, "Re-equipping the sword does not move the cursor back.", 17, "dim")
save(
    "equipment",
    392,
    "How removing a sword changes the next roll",
    "In this example, defending with the sword leaves the next draw at n + 1. Defending without it leaves the next draw at n. Checked cells have already been consumed.",
)

# The capture outline and message box use the proportions in vision_new.js.
group("capture")
label(32, 37, "OBS capture")
label(336, 37, "Battle messages")
rect(32, 56, 240, 180, "panel", "edge", 5)
line(51, 152, 253, 152, "edge", 1)
for x, y, w in [(54, 76, 44), (54, 87, 70), (201, 76, 49)]:
    rect(x, y, w, 5, "edge", r=2)
rect(48, 198, 216, 34, "sky", "blue", 2)
path("M264 198L336 63M264 232L336 118", "line", 1.5, "5 5")
rect(336, 63, 352, 55, "sky", "blue", 3)
for x, y, w in [
    (353, 77, 56),
    (418, 77, 78),
    (505, 77, 25),
    (353, 96, 83),
    (445, 96, 38),
    (492, 96, 57),
    (558, 96, 61),
]:
    rect(x, y, w, 8, "blue", r=1)
text(152, 265, "958 × 718 px", 17, "dim")
text(512, 147, "864 × 136 px", 17, "dim")
arrow(512, 159, 512, 186)
rect(336, 188, 352, 78, "panel", "edge")
text(512, 218, "Align the DS pixel grid", 18, "ink", True)
text(512, 246, "Two lines, 217 × 13 samples each", 16, "dim")
end()
group("recognition")
path("M512 266V286H180M512 286H540")
for x, cap, sub in [
    (180, "Read the message", "Action and target"),
    (540, "Check the digits", "Damage and amount type"),
]:
    arrow(x, 286, x, 306)
    rect(x - 148, 308, 296, 72, "sky")
    text(x, 337, cap, 18, "blue", True)
    text(x, 362, sub, 16, "dim")
path("M180 380V400H540V380")
arrow(360, 400, 360, 418)
rect(124, 420, 472, 54, "mint")
text(360, 454, "Confirmed events → seed matching", 19, "green", True)
end()
save(
    "video-input",
    500,
    "From an OBS frame to battle observations",
    "Sample the two message lines near the bottom of the frame. Read actions and numbers separately, then confirm them across frames before matching seeds.",
)

# A hand-drawn example, not a glyph extracted from the game. Each 2x2 block
# on the left produces the corresponding number on the right.
mask = [
    "000000000000",
    "000111110000",
    "001111111000",
    "011000011100",
    "011000001100",
    "000000011100",
    "000001111000",
    "000111100000",
    "001110000000",
    "011111111100",
    "011111111100",
    "000000000000",
]
group("mask")
text(164, 40, "12 × 12 pixel mask", 19, "ink", True)
text(556, 40, "6 × 6 ink counts", 19, "ink", True)
for row, pixels in enumerate(mask):
    for col, bit in enumerate(pixels):
        rect(
            44 + 20 * col, 65 + 20 * row, 20, 20, "blue" if bit == "1" else "paper", "edge", 0, 0.6
        )
for j in range(7):
    line(44 + j * 40, 65, 44 + j * 40, 305, "line", 1)
    line(44, 65 + j * 40, 284, 65 + j * 40, "line", 1)
end()
group("features")
for row in range(6):
    for col in range(6):
        count = sum(int(mask[row * 2 + i][col * 2 + j]) for i in range(2) for j in range(2))
        x = 436 + 40 * col
        y = 65 + 40 * row
        rect(x, y, 40, 40, ["paper", "panel", "sky", "mint", "blue"][count], "edge", 0)
        text(x + 20, y + 26, count, 18, ["dim", "ink", "blue", "green", "paper"][count], count > 0)
end()
group("example")
for x in (84, 476):
    path(f"M{x} 105h40v40h-40Z", "red", 3)
text(360, 159, "2 × 2", 18, "dim", True)
arrow(307, 182, 413, 182, "green", 2.5)
text(360, 212, "blocks", 16, "dim")
text(360, 349, "The outlined block has 3 ink pixels out of 4.", 18, "ink", True)
text(360, 379, "Compare 36 counts with each dictionary entry.", 17, "dim")
end()
save(
    "glyph-features",
    405,
    "How the OCR reader encodes a glyph",
    "An illustrative 12 by 12 digit is divided into 36 blocks of four pixels. The reader counts the foreground pixels in each block, producing values from zero to four.",
)

# The two OCR diagrams share a synthetic 24-column line. Each integer is a
# column of 12 foreground bits, as passed to VisionNew.decode in the README.
columns = [
    0,
    0,
    0,
    988,
    0,
    3123,
    0,
    3123,
    0,
    2005,
    16,
    0,
    0,
    0,
    988,
    0,
    3123,
    0,
    3123,
    0,
    2005,
    16,
    0,
    0,
]
reader = (out.parents[1] / "public" / "vision_new.js").read_text(encoding="utf-8")
references = {
    int(digit): list(map(int, vector))
    for digit, vector in re.findall(r'"([６８])"\s*:\s*"([0-4]{36})"', reader)
}


def signature(start):
    # vision_new.js stores each column of six block counts consecutively.
    return [
        sum(((columns[x] >> shift) & 3).bit_count() for x in (col, col + 1))
        for col in range(start, start + 12, 2)
        for shift in range(0, 12, 2)
    ]


def distance(sample, digit):
    return sum(abs(a - b) for a, b in zip(sample, references[digit]))


group("dictionary-match")
left(32, 37, "Which digit is closer?", 20, "ink", True)
text(688, 37, "Sample at column 1", 17, "dim", False, "end")
sample = signature(1)
for cx, digit, caption in [
    (132, 6, "Dictionary: 6"),
    (360, None, "Sample"),
    (588, 8, "Dictionary: 8"),
]:
    counts = sample if digit is None else references[digit]
    text(cx, 82, caption, 18, "blue" if digit is None else "ink", True)
    for i, count in enumerate(counts):
        x = cx - 90 + (i // 6) * 30
        y = 99 + (i % 6) * 30
        differs = count != sample[i]
        fill = "rose" if differs else ("sky" if count else "panel")
        rect(x, y, 30, 30, fill, "edge", 0)
        color = "red" if differs else ("blue" if count else "dim")
        text(x + 15, y + 21, count, 16, color, bool(count))
    for i, count in enumerate(counts):
        if count != sample[i]:
            path(f"M{cx - 90 + (i // 6) * 30} {99 + (i % 6) * 30}h30v30h-30Z", "red", 2)
    text(cx, 310, f"{sum(counts)} ink pixels", 16, "dim")
    if digit is not None:
        rect(cx - 90, 328, 180, 46, "mint" if digit == 8 else "panel")
        text(
            cx,
            358,
            f"Distance = {distance(sample, digit)}",
            18,
            "green" if digit == 8 else "ink",
            True,
        )
arrow(260, 189, 232, 189)
arrow(460, 189, 488, 189)
text(360, 414, "Each outlined cell differs from the sample by one ink pixel.", 17, "dim")
end()
save(
    "glyph-distance",
    441,
    "Comparing a sample with the dictionary entries for 6 and 8",
    "The 6 has the same total ink as the sample but differs in two blocks. The 8 differs by one pixel in just one block, so it is closer.",
)


# At column 1 the best single match conflicts with the window starting at 12.
# The two rows below show that conflict, then the best non-overlapping pair.
def glyph_window(start, digit, y, color, fill):
    feature = signature(start)
    score = sum(feature) - 1.5 * distance(feature, digit)
    x = 48 + start * 26
    rect(x + 1, y, 310, 44, fill, color, 5)
    text(x + 156, y + 29, f"Digit {digit}  ·  {score:g} points", 17, color, True)
    return score


group("overlap")
left(32, 38, "Two windows share column 12", 19, "ink", True)
text(688, 38, "12 columns per glyph", 16, "dim", False, "end")
for col in range(24):
    text(61 + col * 26, 79, col, 15, "red" if col == 12 else "dim", col == 12)
    line(48 + col * 26, 88, 48 + col * 26, 204, "edge", 1)
line(672, 88, 672, 204, "edge", 1)
glyph_window(1, 8, 92, "blue", "sky")
glyph_window(12, 8, 156, "blue", "sky")
rect(360, 92, 26, 108, "rose", "red", 2, 2)
cross(373, 146)
text(360, 238, "Taking columns 1–12 leaves only 11 columns for the next glyph.", 17, "dim")
end()
line(32, 262, 688, 262, "edge", 1)
group("best-pair")
left(32, 301, "Best non-overlapping pair", 19, "green", True)
text(204, 337, "Columns 0–11", 16, "dim")
text(516, 337, "Columns 12–23", 16, "dim")
score6 = glyph_window(0, 6, 352, "green", "mint")
score8 = glyph_window(12, 8, 352, "green", "mint")
text(360, 440, f"Decoded line: 68    ·    Total score: {score6 + score8:g}", 20, "green", True)
end()
save(
    "glyph-windows",
    469,
    "Choosing non-overlapping character windows",
    "The two 8s at columns 1 and 12 overlap. Taking the 6 at column 0 instead lets the decoder also take the 8 at column 12, scoring 51.5 points.",
)

# vision_new.js confirms two readings. vision.js consumes the pending slot once.
group("samples")
left(32, 38, "One damage message", 20, "ink", True)
text(688, 38, "Example at 12 frames/s", 17, "dim", False, "end")
arrow(54, 85, 683, 85)
for i, (stamp, v, caption, col, bg) in enumerate(
    [
        ("0 ms", "34", "First reading", "dim", "panel"),
        ("83 ms", "84", "Value changed", "blue", "sky"),
        ("167 ms", "84", "Confirmed", "green", "mint"),
        ("250 ms", "84", "Still visible", "dim", "panel"),
    ]
):
    x = 105 + 170 * i
    dot(x, 85, col)
    text(x, 72, stamp, 16, "dim")
    rect(x - 70, 108, 140, 64, bg, "edge")
    text(x, 149, v, 27, col, True)
    text(x, 200, caption, 16, col, True)
end()
group("agreement")
path("M275 212V230H445V212", "green", 2)
arrow(360, 230, 360, 250, "green")
rect(155, 252, 410, 53, "mint")
text(360, 285, "Record 84 damage once", 20, "green", True)
end()
text(360, 341, "A changed value restarts the check. Repeated frames add no hits.", 16, "dim")
save(
    "damage-tracking",
    368,
    "Confirming a damage reading across frames",
    "A first reading of 34 is replaced by 84. A second 84 at the same location confirms the amount. The same message staying on screen is not another attack.",
)

# 021E1958 writes the ID, class and pointer. Each observed word below is
# at +4 in a different 12-byte row, not four consecutive words in one row.
group("actor-row")
left(32, 38, "One actor row", 20, "ink", True)
text(688, 38, "021E1958 · 12 bytes", 17, "dim", False, "end", True)
for offset in range(12):
    text(63 + offset * 54, 79, f"+{offset}", 15, "dim", mono=True)
for offset, size, caption, fill, color in [
    (0, 1, "ID", "sky", "blue"),
    (1, 1, "Class", "sky", "blue"),
    (2, 2, "—", "panel", "dim"),
    (4, 4, "Not written", "rose", "red"),
    (8, 4, "Object pointer", "sky", "blue"),
]:
    rect(37 + offset * 54, 93, 54 * size - 2, 48, fill, r=4)
    text(36 + offset * 54 + size * 27, 123, caption, 15 if size == 1 else 17, color, True)
path("M252 148v8h216v-8", "red")
text(360, 183, "row+4 keeps the previous four bytes", 17, "red", True)
end()
line(32, 207, 688, 207, "edge", 1)
group("renderer-residue")
left(32, 244, "After HUD rendering", 19, "ink", True)
text(688, 244, "Four rows on the same stack", 16, "dim", False, "end")
for i, (source, value) in enumerate(
    [
        ("Saved r7", "0x02392920"),
        ("Saved r10", "0x02392920"),
        ("Glyph width", "8"),
        ("Drawing value", "15"),
    ]
):
    x = 114 + i * 164
    text(x, 284, source, 16, "dim")
    rect(x - 77, 298, 154, 43, "panel", "edge")
    text(x, 326, value, 17, "ink", True, mono=True)
    arrow(x, 342, x, 369)
    text(x, 393, f"Row {i} · +4", 16, "dim")
    rect(x - 77, 408, 154, 43, "mint")
    text(x, 436, "Nonzero", 17, "green", True)
text(360, 489, "The camera tests each word for zero. All four pass as nonzero.", 17, "ink")
end()
save(
    "camera-stack",
    518,
    "How HUD values reach four camera rows",
    "The row builder leaves bytes 4 through 7 untouched. In the observed HUD example, two saved pointers, a glyph width of 8 and a drawing value of 15 leave all four rows nonzero.",
)

# Synthetic input checked with ChooseFallbackPresentationGoal: actor 0 starts
# and aims at 40, conflictInvalidated is false, only 30, 31 and 40 are occupied.
group("fallback-grid")
left(32, 38, "Same grid, different goals", 20, "ink", True)
text(688, 38, "Example · no conflict", 16, "dim", False, "end")
line(360, 68, 360, 431, "edge", 1)
for cx, condition, goal, reason in [
    (184, "row+4 = 0", 40, "Four free neighbors: return"),
    (536, "row+4 ≠ 0", 39, "Bypass the early return"),
]:
    text(cx, 88, condition, 20, "ink", True, mono=True)
    for row in range(9):
        for col in range(9 - row % 2):
            node = 9 * row + col
            x = cx + 36 * (col - 4) + 18 * (row % 2)
            y = 122 + row * 31
            if node in (30, 31):
                dot(x, y, "rose", 13, "red")
                cross(x, y)
            elif node in (39, 40, 41, 48, 49):
                dot(x, y, "blue" if node == 40 else "paper", 13, "blue" if node == 40 else "line")
                text(x, y + 5, node, 14, "paper" if node == 40 else "ink", True)
            else:
                dot(x, y, "edge", 4)
            if node == goal:
                add(
                    f'<circle cx="{x}" cy="{y}" r="17" fill="none" stroke="var(--green)" stroke-width="3"/>'
                )
    text(cx, 408, reason, 16, "dim")
    text(cx, 439, f"Goal: {goal}", 21, "green", True)
end()
group("node-key")
line(32, 461, 688, 461, "edge", 1)
for x, caption, fill, stroke in [
    (53, "Actor", "blue", "blue"),
    (193, "Blocked", "rose", "red"),
    (355, "Free neighbor", "paper", "line"),
    (571, "Goal", "paper", "green"),
]:
    dot(x, 496, fill, 10, stroke)
    if stroke == "red":
        cross(x, 496)
    left(x + 20, 502, caption, 16, "ink")
end()
save(
    "camera-goals",
    527,
    "A single stack field changes the goal on the presentation grid",
    "The actor starts at node 40. Nodes 30 and 31 are blocked, leaving four free neighbors. With no conflict, a zero row field keeps goal 40. A nonzero field selects goal 39 on the same grid.",
)

# gerunikku1_gouketu build 52686110500-1, empty prefix, seed 95000000.
group("hidden-state")
left(32, 38, "Gernick", 20, "ink", True)
text(688, 38, "Seed 95000000", 18, "dim", False, "end", True)
text(360, 84, "Turn 1 · Defense Champion → 301 HP", 20, "ink", True)
path("M360 99V114H180M360 114H540")
for x, cap in [(180, "Camera history A"), (540, "Camera history B")]:
    arrow(x, 114, x, 135)
    rect(x - 126, 137, 252, 48, "sky")
    text(x, 168, cap, 18, "blue", True)
path("M180 185V206H540V185")
arrow(360, 206, 360, 227)
end()
group("common-action")
rect(158, 229, 404, 76, "panel", "edge")
text(360, 257, "Turn 2 · Common command", 16, "dim")
text(360, 286, "Cast Zaki on guard B", 20, "ink", True)
arrow(360, 305, 360, 329)
text(360, 356, "Which result appeared on the DS?", 18, "ink", True)
end()
group("observed-outcomes")
path("M360 372V386H180M360 386H540", "green")
for x, first, hp in [(180, "[1] Merami first", 216), (540, "[2] Zaki first", 298)]:
    arrow(x, 386, x, 407, "green")
    rect(x - 148, 409, 296, 88, "mint")
    text(x, 441, first, 17, "ink", True)
    text(x, 477, f"{hp} HP", 23, "green", True)
text(360, 538, "Keep the histories that match the observed result and search again.", 16, "dim")
end()
save(
    "camera-branches",
    565,
    "Resolving camera uncertainty on the DS",
    "At seed 95000000, casting Zaki on guard B is safe across the modeled histories. Observing 216 or 298 remaining HP lets the emulator discard incompatible histories and replan.",
)
