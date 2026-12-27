# Brute-force check that the burn-in drift never pushes drawn pixels off the screen.
# Mirrors drawText / drawCountdown / drawImage's fallback / drawEyes in main.cpp line for line.
# Classic 5x7 font in a 6x8 cell: a glyph at cursor (x,y), size s, lights x..x+5s-1, y..y+7s-1.
import random, math, sys

BOARDS = {0: (280, 240, 0), 1: (128, 64, 1), 2: (448, 368, 0), 3: (600, 450, 0)}
ORBIT = [(0, 0), (3, 0), (3, 3), (0, 3), (-3, 3), (-3, 0), (-3, -3), (0, -3)]
fails = []; checks = 0

def text_box(x, y, s, n):
    return (x, y, x + n * 6 * s - s - 1, y + 7 * s - 1)

def ok(box, W, H):
    return box[0] >= 0 and box[1] >= 0 and box[2] <= W - 1 and box[3] <= H - 1

def layout(message, W, H):
    szMin = 2 if H >= 200 else 1
    for sz in range(5 if H >= 200 else 3, szMin - 1, -1):
        cols = (W - 6) // (6 * sz); rows = (H - 6) // (8 * sz + 4)
        lines = []; cur = ""; word = ""; fits = True
        m = message + " "
        for c in m:
            if not fits: break
            if c in " \n":
                if len(word) > cols and sz > szMin: fits = False; break
                while len(word) > cols:
                    if cur:
                        if len(lines) >= 23: fits = False; break
                        lines.append(cur); cur = ""
                    if len(lines) >= 23: fits = False; break
                    lines.append(word[:cols]); word = word[cols:]
                if not fits: break
                if len(cur) + len(word) + (1 if cur else 0) > cols:
                    if len(lines) >= 23: fits = False; break
                    lines.append(cur); cur = word
                else: cur += (" " if cur else "") + word
                word = ""
                if c == "\n":
                    if len(lines) >= 23: fits = False; break
                    lines.append(cur); cur = ""
            else: word += c
        if cur: lines.append(cur)
        assert len(lines) <= 24, "lines[] overflow"
        n = len(lines)
        if not fits or n > rows:
            if sz > szMin: continue
            last = min(n, rows) - 1
            if last >= 0:
                L = lines[last]
                if len(L) > cols - 3: L = L[:cols - 3]
                lines[last] = L + "..."
        return sz, rows, lines

def check_text(msg, W, H, tag):
    global checks
    sz, rows, lines = layout(msg, W, H)
    lh = 8 * sz + 4
    for ox, oy in ORBIT:
        y0 = (H - min(len(lines), rows) * lh) // 2 + oy  # C integer division: operands non-negative here
        for i, L in enumerate(lines[:rows]):
            if not L: continue
            x = (W - len(L) * 6 * sz)
            x = int(x / 2) + ox      # C truncates toward zero
            b = text_box(x, y0 + i * lh, sz, len(L)); checks += 1
            if not ok(b, W, H): fails.append((tag, msg[:40], sz, (ox, oy), b)); return

def words(r, n):
    out = []
    while sum(len(w) + 1 for w in out) < n:
        k = r.choice([1, 2, 3, 4, 5, 6, 7, 8, 10, 14, 20, 40, 90, 150])
        out.append("".join(r.choice("abcdefghijklmnopqrstuvwxyz!?.") for _ in range(k)))
    s = " ".join(out)[:n]
    if r.random() < 0.2: s = s.replace(" ", "\n", r.randint(0, 5))
    return s

def main():
    r = random.Random(7)
    for bd, (W, H, mono) in BOARDS.items():
        # text: every length 1..600 of a few shapes, plus random messages
        for n in range(1, 601):
            check_text("w" * n, W, H, f"b{bd} oneword")
            check_text(("ab " * 300)[:n], W, H, f"b{bd} short")
            check_text("\n" * min(n, 40) + "x", W, H, f"b{bd} newlines")
        for _ in range(4000):
            check_text(words(r, r.randint(1, 600)), W, H, f"b{bd} random")
        # countdown: every day count 0..9999 and "?", label up to 24 chars plus "today! "
        global checks
        for d in list(range(-1, 10000)):
            n = "?" if d < 0 else str(d)
            for lab in ["", "x" * 24]:
                l = ("today! " + lab) if d == 0 else (("day " if d == 1 else "days ") + lab)
                sz = 5 if mono else 11; ls = 1 if mono else 2
                while sz > 1 and len(n) * 6 * sz > W: sz -= 1
                maxc = (W - 6) // (6 * ls)
                if len(l) > maxc: l = l[:maxc]
                for ox, oy in ORBIT:
                    bx = int((W - len(n) * 6 * sz) / 2) + sz // 2 + ox
                    b1 = text_box(bx, (4 if mono else 40) + oy, sz, len(n))
                    b2 = text_box(int((W - len(l) * 6 * ls) / 2) + ox, (52 if mono else 160) + oy, ls, len(l))
                    checks += 2
                    if not ok(b1, W, H): fails.append((f"b{bd} count number", n, sz, (ox, oy), b1))
                    if not ok(b2, W, H): fails.append((f"b{bd} count label", l, ls, (ox, oy), b2))
        # "no picture yet"
        s = 1 if mono else 2
        for ox, oy in ORBIT:
            b = text_box(W // 7 + ox, H // 2 - 8 + oy, s, 14); checks += 1
            if not ok(b, W, H): fails.append((f"b{bd} nopic", "", s, (ox, oy), b))
        # eyes: every mood at the gaze extremes (floating LOVE hearts rise off screen on purpose: not checked)
        U = lambda v: int(math.floor(v * H / 240.0 + 0.5))
        ew, eh, gap, cy = U(62), U(86), U(44), U(104)
        for lx in (-1.0, 1.0, 0.0):
            for ly in (-1.0, 1.0, 0.0):
                for ox, oy in ORBIT:
                    px = int(lx * U(10)) + ox; py = int(ly * U(8)) + oy
                    boxes = []
                    for side in (-1, 1):
                        cx = W // 2 + side * (gap // 2 + ew // 2) + px; y = cy + py
                        boxes.append(("eye", cx - ew // 2, y - eh // 2, cx - ew // 2 + ew - 1, y - eh // 2 + eh - 1))
                        boxes.append(("surprised", cx - U(40), y - U(40), cx + U(40), y + U(40)))
                        for t in (0.0, 0.26, 0.5):  # heart radius wobbles by U(4)
                            rr = U(30) + int(U(4) * math.sin(t * 6)); hy = y - U(6)
                            boxes.append(("heart", cx - rr - 1, hy - rr // 4 - rr // 2 - 1, cx + rr + 1, hy + rr + rr // 4))
                    my = U(190) + int((py - oy) / 2) + oy; mx = W // 2 + int((px - ox) / 2) + ox
                    boxes.append(("mouth", mx - U(18), my - U(8) - U(18), mx + U(18), my + U(14) + U(16)))
                    for name, *b in boxes:
                        checks += 1
                        if not ok(b, W, H): fails.append((f"b{bd} {name}", f"look {lx},{ly}", 0, (ox, oy), tuple(b)))
    print(f"checks {checks}, fails {len(fails)}")
    seen = set()
    for f in fails:
        k = f[0]
        if k in seen: continue
        seen.add(k); print("  FAIL", f)
    return 1 if fails else 0

sys.exit(main())
