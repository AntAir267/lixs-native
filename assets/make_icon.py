#!/usr/bin/env python3
"""Draws assets/icon.png: a stunt ramp, a flying wheel and an island (our own drawing; needs Pillow)."""
import math, os
from PIL import Image, ImageDraw
S = 1024
im = Image.new('RGBA', (S, S))
bg = Image.new('RGBA', (S, S))
d = ImageDraw.Draw(bg)
for y in range(S):                                              # the sky
    t = y / S
    d.line([(0, y), (S, y)], (int(30 + 90 * t), int(110 + 110 * t), int(200 + 45 * t), 255))
d.ellipse([640, 90, 860, 310], (255, 214, 64, 255))             # the sun
d.ellipse([-260, 700, 700, 1300], (84, 170, 70, 255))           # the island
d.rectangle([0, 880, S, S], (28, 96, 176, 255))                 # the sea
for x in range(-40, S, 130):
    d.arc([x, 895, x + 130, 955], 200, 340, (180, 220, 250, 255), 10)
ramp = [(90, 880)]                                              # the ramp, curving up
for i in range(41):
    a = math.radians(i * 62 / 40)
    ramp.append((90 + 620 * math.sin(a), 880 - 620 * (1 - math.cos(a)) * 0.95))
ramp.append((ramp[-1][0], 880))
d.polygon(ramp, (222, 62, 44, 255))
d.line(ramp[1:-1], (255, 236, 220, 255), 22, 'curve')
for x in (300, 430, 560):                                       # its struts
    d.line([(x, 880), (x, 880 - max(0, (x - 220) * 0.55))], (160, 36, 28, 255), 18)
cx, cy, r = 610, 330, 150                                       # the wheel in the air
for k in range(3):
    d.line([(cx - 330 + 50 * k, cy + 230 - 70 * k), (cx - 190 + 40 * k, cy + 130 - 60 * k)], (255, 255, 255, 220), 20)
d.ellipse([cx - r, cy - r, cx + r, cy + r], (34, 36, 44, 255))
d.ellipse([cx - 100, cy - 100, cx + 100, cy + 100], (214, 220, 228, 255))
for k in range(6):
    a = math.radians(60 * k + 15)
    d.line([(cx, cy), (cx + 98 * math.cos(a), cy + 98 * math.sin(a))], (90, 96, 110, 255), 18)
d.ellipse([cx - 30, cy - 30, cx + 30, cy + 30], (222, 62, 44, 255))
mask = Image.new('L', (S, S))
ImageDraw.Draw(mask).rounded_rectangle([24, 24, S - 24, S - 24], 190, 255)
im.paste(bg, (0, 0), mask)
im.resize((256, 256), Image.LANCZOS).save(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'icon.png'), optimize=True)
