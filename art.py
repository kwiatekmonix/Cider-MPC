#!/usr/bin/env python3
"""Draws the page background into assets/."""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "tools"))
import skin_art as A
OUT = os.path.join(HERE, "assets"); os.makedirs(OUT, exist_ok=True)
c = A.Canvas(A.PAGE_W, A.PAGE_H)
c.gradient("ff2a1a12", "ff0b0908"); c.glow(640, 640, 460, "ff8a2f0a", .55)
for row in (0, 1):
    c.panel(A.row_rect(row), radius=14, fill="66090605", outline="30ffb080")
c.text("CIDER", A.PAGE_W / 2, 450, 96, "ffff7a2f", "Bold", anchor="mm")
c.text("high gain distortion", A.PAGE_W / 2, 530, 30, "ffb3a394", anchor="mm")
c.save(os.path.join(OUT, "page.png"))
