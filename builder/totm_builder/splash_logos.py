"""Pixel-perfect PSP versions of the WebGL developer logos (SplashScreen).

The WebGL SplashScreen canvas is 1370 x 2436 matched to the height, so on the
PSP 1 unit = 272 / 2436 px: LogoPG (1018 x 162, white PLAYGENDARY on a red
plate) becomes 114 x 18 px, LogoHM (822 x 460, white happymagenta) 92 x 51.
builder/totm_builder/assets.py extracts the sprites from the APK and hints
them onto PSP pixels with fit_logo().
"""
from collections import Counter

import numpy as np
from PIL import Image


def shelzy(src):
    """the APK's Shelzy title sprite (Title_layer, scale 0.5) fitted onto
    PSP pixels: 33 px wide, white"""
    w, h, rows = fit_logo(src.convert('RGBA'), 33 / src.width)
    im = Image.new('RGBA', (w, h), (0, 0, 0, 0))
    for y, row in enumerate(rows):
        for x, (r, g, b, a) in enumerate(row):
            if a:
                im.putpixel((x, y), (255, 255, 255, 255))
    return im


# ---- grid fitting of the WebGL logo sprites themselves (LogoPG, LogoHM)
_PAD = 64
# a pixel a 1 px stroke covers this much is ink: keeps square corners square
# (the font's look) instead of rounding every corner of the centre line off
KEEP = 0.9


def _coverage(src):
    """(ink, bg, coverage float array) of a two-colour logo"""
    src = src.convert('RGBA')
    a = np.asarray(src).astype(np.float64)
    common = [c for n, c in sorted(src.getcolors(1 << 22), reverse=True) if c[3] == 255]
    if (a[..., 3] < 255).any():
        return common[0], (0, 0, 0, 0), a[..., 3] / 255.0
    bg, ink = common[0], common[1]
    d = np.array(ink[:3], float) - bg[:3]
    cov = ((a[..., :3] - bg[:3]) @ d) / (d @ d)
    return ink, bg, np.clip(cov, 0, 1)


def _labels(mask, diag=False):
    """4- (or 8-) connected components: label array, boxes (x0, y0, x1, y1)"""
    h, w = mask.shape
    lab = np.zeros((h, w), np.int32)
    boxes = []
    for y0, x0 in zip(*np.nonzero(mask)):
        if lab[y0, x0]:
            continue
        n = len(boxes) + 1
        lab[y0, x0] = n
        st, bx = [(y0, x0)], [x0, y0, x0, y0]
        while st:
            y, x = st.pop()
            bx = [min(bx[0], x), min(bx[1], y), max(bx[2], x), max(bx[3], y)]
            nb = [(y, x - 1), (y, x + 1), (y - 1, x), (y + 1, x)]
            if diag:
                nb += [(y - 1, x - 1), (y - 1, x + 1), (y + 1, x - 1), (y + 1, x + 1)]
            for q in nb:
                if 0 <= q[0] < h and 0 <= q[1] < w and mask[q] and not lab[q]:
                    lab[q] = n
                    st.append(q)
        boxes.append((bx[0], bx[1], bx[2] + 1, bx[3] + 1))
    return lab, boxes


def _rows(boxes):
    """group glyph indices into text rows by vertical overlap"""
    rows = []
    for i in sorted(range(len(boxes)), key=lambda i: boxes[i][1]):
        b = boxes[i]
        for r in rows:
            if min(b[3], r[2]) - max(b[1], r[1]) > 0.3 * min(b[3] - b[1], r[2] - r[1]):
                r[0].append(i)
                r[1], r[2] = min(r[1], b[1]), max(r[2], b[3])
                break
        else:
            rows.append([[i], b[1], b[3]])
    return rows


def _stem(mask, limit):
    """the commonest ink run along the rows of mask, runs >= limit left out"""
    c = Counter()
    for row in mask:
        d = np.diff(np.r_[0, row.astype(np.int8), 0])
        for n in np.nonzero(d == -1)[0] - np.nonzero(d == 1)[0]:
            if n < limit:
                c[int(n)] += 1
    return c.most_common(1)[0][0] if c else 0


def _offset(cov, r, axis):
    """erode (r > 0) or embolden (r < 0) the coverage by |r| px along axis"""
    if not r:
        return cov
    f = np.minimum if r > 0 else np.maximum
    out = cov.copy()
    for s in range(1, abs(r) + 1):
        for sh in (s, -s):
            out = f(out, np.roll(cov, sh, axis=axis))
    return out


def _render(cov, x0, sx, X, y0, sy, Y, W, H):
    """box-filter cov onto a W x H grid: output (X, Y) <- source (x0, y0), scales sx, sy"""
    im = Image.fromarray(cov.astype(np.float32), 'F')
    box = (x0 - X / sx, y0 - Y / sy, x0 + (W - X) / sx, y0 + (H - Y) / sy)
    return np.asarray(im.resize((W, H), Image.BOX, box=box))


def _blur(g):
    return float(np.minimum(g, 1 - g).clip(0).sum())


def _join(g, m):
    """add the best-covered pixels that join the pieces of a glyph into one"""
    m = m.copy()
    h, w = m.shape
    while True:
        lab, boxes = _labels(m, diag=True)
        if len(boxes) <= 1:
            return m
        sizes = np.bincount(lab.ravel())[1:]
        main = 1 + int(np.argmax(sizes))
        near = np.zeros((h, w), bool)
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0), (1, 1), (1, -1), (-1, 1), (-1, -1)):
            near |= np.roll(np.roll((lab != 0) & (lab != main), dy, 0), dx, 1)
        cand = ~m & near
        if not cand.any():
            return m
        y, x = np.unravel_index(np.argmax(np.where(cand, g, -1)), g.shape)
        m[y, x] = True


def _thin(mask):
    """Zhang-Suen thinning: the 1 px wide (8-connected) centre line of mask"""
    m = np.pad(mask, 1).astype(np.uint8)
    while True:
        changed = False
        for step in (0, 1):
            P = [np.roll(np.roll(m, -dy, 0), -dx, 1) for dy, dx in
                 ((-1, 0), (-1, 1), (0, 1), (1, 1), (1, 0), (1, -1), (0, -1), (-1, -1))]
            b = sum(P)
            a = sum((P[i] == 0) & (P[(i + 1) % 8] == 1) for i in range(8))
            n, e, s_, w = P[0], P[2], P[4], P[6]
            c = (n * e * s_ == 0) & (e * s_ * w == 0) if step == 0 else (n * e * w == 0) & (n * s_ * w == 0)
            kill = (m == 1) & (b >= 2) & (b <= 6) & (a == 1) & c
            if kill.any():
                m[kill] = 0
                changed = True
        if not changed:
            return m[1:-1, 1:-1].astype(bool)


def _neighbours(m, y, x):
    h, w = m.shape
    return [(dy, dx) for dy in (-1, 0, 1) for dx in (-1, 0, 1)
            if (dy or dx) and 0 <= y + dy < h and 0 <= x + dx < w and m[y + dy, x + dx]]


_RING = [(dy, dx) for dy in (-1, 0, 1) for dx in (-1, 0, 1) if dy or dx]


def _groups(cells, near):
    """the groups of cells joined by the near(a, b) relation"""
    left, out = set(cells), []
    while left:
        g = {left.pop()}
        st = list(g)
        while st:
            c = st.pop()
            for d in [d for d in left if near(c, d)]:
                left.discard(d)
                g.add(d)
                st.append(d)
        out.append(g)
    return out


def _simple(m, y, x):
    """removing pixel (y, x) keeps the topology (8-connected ink, 4-connected
    background) and is not a line end"""
    h, w = m.shape
    ink = [d for d in _RING if 0 <= y + d[0] < h and 0 <= x + d[1] < w and m[y + d[0], x + d[1]]]
    if len(ink) < 2:
        return False
    gap = [d for d in _RING if d not in ink]
    near8 = lambda a, b: max(abs(a[0] - b[0]), abs(a[1] - b[1])) == 1
    near4 = lambda a, b: abs(a[0] - b[0]) + abs(a[1] - b[1]) == 1
    touching = [g for g in _groups(gap, near4) if any(d[0] * d[1] == 0 for d in g)]
    return len(_groups(ink, near8)) == 1 and len(touching) == 1


def _clean(m, raw, keep=KEEP):
    """thin a 1 px line drawing to its pixel-perfect form: drop the doubled
    pixels (corner clumps) that the drawing does not need, the least covered
    first; pixels the glyph covers >= keep stay"""
    m = m.copy()
    changed = True
    while changed:
        changed = False
        for y, x in sorted(zip(*np.nonzero(m & (raw < keep))), key=lambda p: raw[p]):
            if _simple(m, y, x):
                m[y, x] = False
                changed = True
    return m


def _extend(m, raw, at=0.4):
    """carry each line end on while the glyph still covers the next pixel: the
    centre line stops half a stroke short of the stroke's end"""
    m = m.copy()
    h, w = m.shape
    for y, x in zip(*np.nonzero(m)):
        nb = _neighbours(m, y, x)
        if len(nb) != 1:
            continue
        dy, dx = -nb[0][0], -nb[0][1]
        while 0 <= y + dy < h and 0 <= x + dx < w and not m[y + dy, x + dx] \
                and raw[y + dy, x + dx] >= at and len(_neighbours(m, y + dy, x + dx)) == 1:
            y, x = y + dy, x + dx
            m[y, x] = True
    return m


def _same(lab, boxes, idx):
    """group the glyphs that are copies of one letter (same box, IoU >= 0.9)"""
    def mask(i):
        x0, y0, x1, y1 = boxes[i]
        return lab[y0:y1, x0:x1] == i + 1

    def alike(i, j):
        a, b = mask(i), mask(j)
        if abs(a.shape[0] - b.shape[0]) > 2 or abs(a.shape[1] - b.shape[1]) > 2:
            return False
        h, w = min(a.shape[0], b.shape[0]), min(a.shape[1], b.shape[1])
        a, b = a[:h, :w], b[:h, :w]
        return (a & b).sum() >= 0.9 * (a | b).sum()

    groups = []
    for i in idx:
        for g in groups:
            if alike(g[0], i):
                g.append(i)
                break
        else:
            groups.append([i])
    return groups




def _fit_glyph(i, lab, boxes, cov, rcov, k, ry0, ry1, sy, Y, thin):
    """glyph i on the grid at the row's vertical scale sy and position Y:
    (error, bitmap, its top row, its sub-pixel phase)"""
    x0, _, x1, _ = boxes[i]
    gcov = rcov * np.pad(lab == i + 1, _PAD, constant_values=False)
    Yi = int(np.floor(Y))
    Hh = int(np.ceil(Y + (ry1 - ry0) * sy)) - Yi + 1
    tries = []
    for sx in k * np.linspace(0.92, 1.08, 17):
        for dx in np.arange(-0.5, 0.5, 0.0625):
            X = x0 * k + dx
            Xi = int(np.floor(X))
            Ww = int(np.ceil(X + (x1 - x0) * sx)) - Xi + 1
            g = _render(gcov, x0 + _PAD, sx, X - Xi, ry0 + _PAD, sy, Y - Yi, Ww, Hh)
            s = _blur(g) + 4 * abs(sx / k - 1) * (x1 - x0) * k + 0.5 * abs(dx)
            s += 0.5 * abs(float((g >= 0.5).sum()) - float(g.sum()))
            tries.append((s, sx, X, g))
    tries.sort(key=lambda t: t[0])
    if not thin:
        s, sx, X, g = tries[0]
        return s, _join(g, g >= 0.5), Yi, X - np.floor(X)
    # 1 px strokes: the glyph's centre line onto the grid, at the phases that
    # fit best; the drawing closest to the glyph's real coverage wins
    skel = np.nonzero(_thin(lab[ry0:ry1, x0:x1] == i + 1))
    graw = np.pad(np.where(lab == i + 1, cov, 0.0), _PAD)
    best = None
    for _, sx, X, g in tries[:24]:
        Xi = int(np.floor(X))
        raw = _render(graw, x0 + _PAD, sx, X - Xi, ry0 + _PAD, sy, Y - Yi, g.shape[1], Hh)
        m = np.zeros(g.shape, bool)
        u = np.floor(X + (skel[1] + 0.5) * sx).astype(int) - Xi
        v = np.floor(Y + (skel[0] + 0.5) * sy).astype(int) - Yi
        ok = (u >= 0) & (u < m.shape[1]) & (v >= 0) & (v < m.shape[0])
        m[v[ok], u[ok]] = True
        m = _clean(_extend(m | (raw >= KEEP), raw), raw)
        err = float(np.abs(m - raw).sum())
        if best is None or err < best[0]:
            best = (err, m, Yi, X - Xi)
    return best


def fit_logo(src, k):
    """Scale a smooth two-colour logo by k onto hard PSP pixels (hinting).

    A plain downscale + threshold gives uneven 1/2/3 px strokes, because the
    stems and glyph edges fall anywhere between pixels. Here, per text row
    (glyphs that overlap vertically), the dominant stem width S along each
    axis is measured and the ink eroded so it becomes a whole number of PSP
    pixels round(S * k); then the row gets one vertical scale and phase
    (shared baseline and x-height) and every glyph its own horizontal ones,
    each chosen within +-8 % / +-0.5 px to make the box-filtered coverage as
    close to 0 or 1 as possible. A glyph the 0.5 threshold breaks apart is
    rejoined (8-connected) with its best-covered pixels.
    A row whose strokes are 1 px (small text) is drawn as lines instead: each
    glyph's centre line (thinning) is put on the grid, line ends carried on,
    corner clumps removed (pixel-perfect), and of the best-fitting phases the
    drawing closest to the glyph's real coverage wins. Copies of one letter
    are drawn alike.
    An image with transparency has ink = its commonest opaque colour on
    clear; an opaque one (LogoPG) has ink = its second colour on the first.
    Returns (w, h, rows of RGBA tuples)."""
    ink, bg, cov = _coverage(src)
    h, w = cov.shape
    ow, oh = round(w * k), round(h * k)
    lab, boxes = _labels(cov > 0.5)
    out = np.zeros((oh, ow), bool)
    for idx, ry0, ry1 in _rows(boxes):
        rmask = np.isin(lab, [i + 1 for i in idx])
        lim = 0.5 * (ry1 - ry0)
        rcov = np.pad(np.where(rmask, cov, 0.0), _PAD)   # pad: np.roll must not wrap ink
        # a row whose thinner strokes come out 1 px is drawn as 1 px lines:
        # strokes near 1.5 px (LogoHM's text) would else round to 1 px on one
        # axis and 2 px on the other, and the letters look torn
        stems = [(st, ax) for st, ax in ((_stem(rmask, lim), 1), (_stem(rmask.T, lim), 0)) if st]
        thin = any(max(1, round(st * k)) == 1 for st, _ in stems) if stems else True
        for st, ax in stems:
            t = 1 if thin else max(1, round(st * k))
            rcov = _offset(rcov, round((st - t / k) / 2), ax)
        # vertical: one scale and phase for the whole row (shared baseline)
        best = None
        for sy in k * np.linspace(0.92, 1.08, 17):
            for dy in np.arange(-0.5, 0.5, 0.0625):
                Y = ry0 * k + dy
                Yi = int(np.floor(Y))
                Hh = int(np.ceil(Y + (ry1 - ry0) * sy)) - Yi + 1
                g = _render(rcov, _PAD, k, 0, ry0 + _PAD, sy, Y - Yi, int(np.ceil(w * k)) + 1, Hh)
                s = _blur(g) + 4 * abs(sy / k - 1) * (ry1 - ry0) * k + 0.5 * abs(dy)
                if best is None or s < best[0]:
                    best = (s, sy, Y)
        _, sy, Y = best
        done = {i: _fit_glyph(i, lab, boxes, cov, rcov, k, ry0, ry1, sy, Y, thin) for i in idx}
        # the same letter drawn the same: every copy of a glyph gets the
        # bitmap of its best-fitting copy, at that copy's sub-pixel phase
        for group in _same(lab, boxes, idx):
            _, m, Yi, f = done[min(group, key=lambda i: done[i][0])]
            for i in group:
                Xi = round(boxes[i][0] * k - f)
                for yy, xx in zip(*np.nonzero(m)):
                    if 0 <= Yi + yy < oh and 0 <= Xi + xx < ow:
                        out[Yi + yy, Xi + xx] = True
    rows = [[ink if out[y, x] else bg for x in range(ow)] for y in range(oh)]
    return ow, oh, rows
