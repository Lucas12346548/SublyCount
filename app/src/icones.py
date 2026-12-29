"""Dessine notes.bin : six icônes de 54 x 54 points, un octet d'opacité par point.
Ordre : nouveautés, améliorations, corrections, performances, interface, croix. À relancer seulement pour changer un dessin."""
import math, pathlib, cairocffi as ca
N = 54  # dessinées sur une grille de 18, trois fois plus fines : nettes jusqu'en 4K
def icone(f):
    s = ca.ImageSurface(ca.FORMAT_A8, N, N); c = ca.Context(s); c.scale(N / 18, N / 18); c.set_line_cap(ca.LINE_CAP_ROUND); c.set_line_join(ca.LINE_JOIN_ROUND); c.set_line_width(1.6); f(c); s.flush(); p = s.get_stride(); d = bytes(s.get_data())
    return b"".join(d[y * p:y * p + N] for y in range(N))
def ligne(c, *p):
    c.move_to(*p[0]); [c.line_to(*q) for q in p[1:]]
def etoile(c, x, y, r):
    c.move_to(x, y - r)
    for a in (0, 90, 180, 270):
        b = math.radians(a); c.curve_to(x + r * .34 * math.cos(b - math.pi / 4), y + r * .34 * math.sin(b - math.pi / 4), x + r * .34 * math.cos(b - math.pi / 4), y + r * .34 * math.sin(b - math.pi / 4), x + r * math.cos(b), y + r * math.sin(b))
    c.fill()
def nouveau(c): etoile(c, 7.5, 10, 7); etoile(c, 14, 4, 3.4)
def cle(c):
    c.set_line_width(2.6); ligne(c, (3.6, 14.4), (10, 8)); c.stroke(); c.set_line_width(2.2); c.arc(12.2, 5.8, 3.6, math.radians(-10), math.radians(280)); c.stroke()
def insecte(c):
    c.save(); c.translate(9, 10.4); c.scale(3.6, 4.8); c.arc(0, 0, 1, 0, 2 * math.pi); c.restore(); c.fill(); c.arc(9, 5, 2.2, math.pi, 0); c.fill(); c.set_line_width(1.4)
    for k in (-1, 1):
        for a, b in ((8, 6.2), (10.6, 10.6), (13, 15.2)): ligne(c, (9 + k * 3.4, a), (9 + k * 6.8, b)); c.stroke()
        ligne(c, (9 + k * 1.2, 3.4), (9 + k * 2.8, 1.4)); c.stroke()
def eclair(c): ligne(c, (10.8, 1.2), (3.6, 10.4), (8.2, 10.4), (7, 16.8), (14.4, 7.4), (9.7, 7.4)); c.close_path(); c.fill()
def palette(c):
    c.set_fill_rule(ca.FILL_RULE_EVEN_ODD); c.arc(9, 9, 7.4, 0, 2 * math.pi)
    for x, y in ((5.4, 8.2), (8.2, 5), (12.2, 6)): c.new_sub_path(); c.arc(x, y, 1.35, 0, 2 * math.pi)
    c.new_sub_path(); c.arc(12.6, 12, 2.3, 0, 2 * math.pi); c.fill()
def croix(c): ligne(c, (5, 5), (13, 13)); c.stroke(); ligne(c, (13, 5), (5, 13)); c.stroke()
pathlib.Path(__file__).with_name("notes.bin").write_bytes(b"".join(icone(f) for f in (nouveau, cle, insecte, eclair, palette, croix)))
