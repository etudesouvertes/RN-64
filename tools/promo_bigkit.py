# 128 パッドの巨大なキットの独奏 (約 10 分)。RN-64 を 2 台使い、1 人で叩く。promo_bozzio.py の続き (書き下ろし。実在のソロや曲の採譜ではない)
# 1 台目 = 太鼓と木と足、2 台目 = 上の段の小さなタムとシンバルと銅鑼。キックは 8 つ、タムは 26 + 18 個、シンバルは 36 枚。2 台の間は共鳴しない
# 数字はタムの音階の番号で、0 = 低いニ (73 Hz) 〜 25 = 高いイ (880 Hz)。m0〜m17 は上の段のタムで、m0 = ニ (147 Hz、タムの 7 と同じ高さ) 〜 m17 = ト (784 Hz)
import math, re
from promo_bozzio import Bozzio, ring, hz, FRONT
def tom(i): return f't{i}'
DRUMS = ['k', 'K', 'f', 'q1', 'q2', 'q3', 'q4', 'q5', 's', 'r', 'x'] + [tom(i) for i in range(26)] + [f'w{i}' for i in range(10)] + [f'y{i}' for i in range(6)] + [f'b{i}' for i in range(8)]
METAL = [f'm{i}' for i in range(18)] + [f'z{i}' for i in range(16)] + [f'c{i}' for i in range(12)] + ['d', 'e', 'D', 'E', 'H', 'g0', 'g1', 'g2', 'a'] + [f'i{i}' for i in range(8)] + ['y6']
free = [i for i in range(64) if i not in (6, 8, 10)]  # ハイハット 3 枚は、止め合いとペダルの付いた元の場所のまま
PADS = dict(h=6, p=8, o=10, **dict(zip(DRUMS, free)), **{n: 64 + i for i, n in enumerate(METAL)})
assert len(PADS) == len(set(PADS.values())) == 128
RIGHT, LEFT = {'k', 'f', 'q1', 'q3', 'y0', 'y1', 'y4'}, {'K', 'q2', 'q4', 'q5', 'p', 'y2', 'y3', 'y5', 'y6'}  # 右足・左足の持ち場

# 元にする同梱の音
SOURCE = dict(k=0, K=0, f=48, **{f'q{i}': 48 for i in range(1, 6)}, s=2, r=4, x=1, h=6, p=8, o=10, **{tom(i): 5 if i < 4 else 7 if i < 8 else 11 for i in range(26)}, **{f'w{i}': 27 if i < 5 else 28 for i in range(10)},
              y0=32, y1=28, y2=33, y3=27, y4=34, y5=29, y6=31, **{f'b{i}': 47 for i in range(8)}, **{f'm{i}': 11 for i in range(18)}, **{f'z{i}': 37 if i % 2 == 0 else 36 for i in range(16)}, **{f'c{i}': 37 if i % 3 == 2 else 13 if i < 8 else 38 for i in range(12)},
              d=15, e=39, D=15, E=39, H=6, g0=40, g1=41, g2=40, a=45, **{f'i{i}': 46 for i in range(8)})
note = lambda m: 440 * 2 ** ((m - 69) / 12)
BELLS, GONGS, BASS = [587.3, 698.5, 784, 880, 1046.5, 1174.7, 1396.9, 1568], [note(m) for m in (50, 53, 55, 57, 60, 62, 64, 65)], dict(f=36.7, q1=49, q2=55, q3=65.4, q4=73.4, q5=87.3)

# ---- 並び。奏者を囲む段: 太鼓 2 段 → 上の段のタム → 重ねた金属とスプラッシュ → クラッシュとチャイナ → 銅鑼の棚。右が低く、左が高い ----
low = {tom(i): ring(a, R, z, r, 0, d) for i, (a, R, z, r, d) in enumerate([(163, .95, .62, .24, .42), (-136, .95, .64, .22, .4), (-110, .9, .68, .2, .36), (142, .9, .66, .18, .35), (119, .88, .72, .158, .3), (97, .86, .78, .142, .25), (76, .86, .84, .128, .21), (56, .86, .88, .115, .18)])}
high = {tom(8 + j): ring(36 - 7.1 * j, .74 if j % 2 == 0 else .96, .86 if j % 2 == 0 else 1.02, .092 - .0024 * j, 0, .13 - .003 * j, None, .45) for j in range(18)}
tuned = {f'm{i}': ring(72 - 8.7 * i, 1.18, 1.24 + .02 * (i % 2), .08 - .0017 * i, 0, .15 - .004 * i, None, .45) for i in range(18)}
stacks = {f'z{i}': ring(104 - 13.6 * i, 1.4, 1.42 + .05 * (i % 2), .15 - .0045 * i, 1, tip=.4) for i in range(16)}
crashes = {f'c{i}': ring(112 - 20.4 * i, 1.72, 1.66 + .06 * (i % 2), .27 - .008 * i, 1, tip=.35) for i in range(12)}
bells = {f'b{i}': ring(31 - 9 * i, 1.32, 1.68, .045, 1, tip=.4) for i in range(8)}
def hang(x, y, z, r): q = math.hypot(x, y); return (x, y, z, r, (round(-x / q, 3), round(-y / q, 3), .02), 1, 0)
gongs = dict(g0=hang(0, 2.55, 1.35, .62), g1=hang(-1.35, 2.2, 1.35, .46), g2=hang(1.35, 2.2, 1.35, .4), a=hang(-2.1, 1.25, 1.4, .34), **{f'i{i}': hang(round(1.4 - .4 * i, 2), 2.3, 2.3, round(.2 - .009 * i, 3)) for i in range(8)})
def kick(a, R, r): t = math.radians(a); x, y = R * math.sin(t), R * math.cos(t); return (round(x, 3), round(y, 3), r + .03, r, (round(-math.sin(t), 3), round(-math.cos(t), 3), .02), 0, .4)
rest = dict(k=kick(9, 1.0, .28), K=kick(-22, 1.0, .26), q1=kick(40, 1.12, .31), f=kick(69, 1.2, .36), q3=kick(98, 1.2, .27), q2=kick(-52, 1.1, .29), q4=kick(-81, 1.15, .25), q5=kick(-108, 1.2, .22),
            s=(-.03, .4, .64, .175, (0, -.12, 1), 0, .1), x=(-.03, .4, .655, .19, (0, -.12, 1), 2, 0), r=ring(-50, .47, .72, .13, 0, .08), h=ring(-82, .54, .96, .15, 1), o=ring(-82, .54, 1.03, .152, 1), p=ring(-82, .54, .925, .15, 1), H=ring(44, .5, .98, .14, 1),
            d=ring(92, 1.12, 1.12, .25, 1), e=ring(92, 1.12, 1.15, .065, 1), D=ring(-88, 1.16, 1.14, .24, 1), E=ring(-88, 1.16, 1.17, .06, 1),
            **{f'w{i}': ring(66 + 12 * i, .52 if i % 2 == 0 else .62, .98, .05 - .0015 * i) for i in range(10)},
            y0=(.32, .62, .16, .06, (0, -.5, 1), 0, .06), y1=(.45, .55, .16, .055, (0, -.5, 1), 0, .05), y4=(.57, .46, .16, .05, (0, -.5, 1), 0, .05), y2=(-.32, .62, .16, .055, (0, -.5, 1), 0, .05), y3=(-.45, .55, .16, .055, (0, -.5, 1), 0, .05), y5=(-.57, .46, .16, .05, (0, -.5, 1), 0, .05), y6=(-.67, .34, .16, .07, (0, -.5, 1), 1, 0))
KITS = [{**gongs}, {**gongs, **bells, **tuned, **low}, {**gongs, **bells, **tuned, **low, **high, **stacks, **crashes, **rest}]
assert set(KITS[2]) == set(PADS), set(KITS[2]) ^ set(PADS)

# ---- 音色 ----
def sound(s):
    for n, i in PADS.items():
        if i < 64 or i - 64 != SOURCE[n]: s.do(f'load {i} {SOURCE[n]}') if i != SOURCE[n] else None
    for n, i in PADS.items(): s.cmd.append((0, f'choke {i} {int(n in "hpo")}'))
    for n, i in PADS.items(): s.knob(0, n, pan=round(max(-.75, min(.75, KITS[2][n][0] * .52)), 2))
    for i in range(26):
        s.knob(0, tom(i), tune=round(hz(i), 2), decay=round(max(.55, 1.5 - .055 * i), 2), bend=round(max(.3, 1.6 - .06 * i), 2), hardness=HARD(i), position=.24, wires=0, tube=0, room=.8)
    s.knob(0, 'k', tune=50, decay=.55, bend=8, hardness=.5); s.knob(0, 'K', tune=55, decay=.5, bend=7, hardness=.5)
    for n, t in BASS.items(): s.knob(0, n, tune=t, decay=.9, bend=2.5, hardness=.5, room=.6)  # 足で弾く低音の旋律
    s.knob(0, 's', tune=232, decay=.36, wires=.62); s.knob(0, 'r', tune=330, decay=.24)
    for i in range(10): s.knob(0, f'w{i}', tune=round(note([62, 65, 67, 69, 72, 74, 77, 79, 81, 84][i]), 1), decay=.14)
    for i, f in enumerate(BELLS): s.knob(0, f'b{i}', tune=f, decay=3.2, room=1)
    for i in range(18): s.knob(0, f'm{i}', tune=round(hz(i + 7), 2), decay=round(max(.55, 1.5 - .055 * (i + 7)), 2), bend=round(max(.3, 1.6 - .06 * (i + 7)), 2), hardness=HARD(i + 8), position=.24, wires=0, tube=0, room=.8)  # 上の段のタム
    for i, f in enumerate(GONGS): s.knob(0, f'i{i}', tune=round(f, 1), decay=round(5.5 - .3 * i, 2), hardness=.24, room=1)
    for i in range(16): s.knob(0, f'z{i}', decay=[.2, .5, .28, .8, .16, .6, .35, 1.0, .18, .45, .24, .8, .14, .5, .2, .7][i], tune=round(62 * 1.06 ** i, 1))
    for i in range(12): s.knob(0, f'c{i}', tune=round((44 if i % 3 != 2 else 58) * 1.05 ** i, 1))
    s.knob(0, 'D', tune=66); s.knob(0, 'H', tune=75)
    for n in PADS: s.knob(0, n, level=round(LEVEL(n), 3))
HARD = lambda i: .5 if i < 8 else .62 if i < 18 else .7
# 1 打ずつ (Level 1 で) 鳴らして測った大きさ (LUFS)。どの高さでもそろって聞こえるように Level を決める
SOFT = lambda i: round(.2 + .32 * min(1, max(0, i - 5) / 12), 2)  # 柔らかいマレット。小さなタムは、柔らかすぎると鳴らないので少し硬くする
MEASURED = {k: float(v) for k, v in (q.split(' ') for q in 'k -33.4, K -34.1, f -30.0, q1 -31.1, q2 -31.7, q3 -32.8, q4 -33.6, q5 -35.0, s -32.1, r -29.8, x -47.3, t0 -31.9, t1 -32.9, t2 -33.6, t3 -34.8, t4 -35.8, t5 -36.9, t6 -37.6, t7 -38.7, t8 -35.0, t9 -35.8, t10 -37.0, t11 -38.2, t12 -39.3, t13 -40.0, t14 -41.1, t15 -42.1, t16 -42.8, t17 -42.7, t18 -41.8, t19 -42.5, t20 -42.9, t21 -43.6, t22 -44.3, t23 -44.6, t24 -45.4, t25 -46.1, w0 -46.3, w1 -46.6, w2 -46.9, w3 -47.2, w4 -47.7, w5 -47.8, w6 -48.4, w7 -48.9, w8 -49.4, w9 -50.4, y0 -43.9, y1 -47.4, y2 -42.5, y3 -45.9, y4 -45.4, y5 -52.3, b0 -38.0, b1 -38.5, b2 -38.8, b3 -39.0, b4 -39.4, b5 -39.6, b6 -39.9, b7 -40.1, h -38.1, p -43.9, o -32.1, m0 -33.8, m1 -35.0, m2 -35.8, m3 -37.0, m4 -38.2, m5 -39.3, m6 -40.0, m7 -41.1, m8 -42.1, m9 -42.8, m10 -41.0, m11 -41.8, m12 -42.5, m13 -42.9, m14 -43.6, m15 -44.3, m16 -44.6, m17 -45.4, z0 -38.4, z1 -35.0, z2 -37.5, z3 -33.5, z4 -40.7, z5 -36.2, z6 -37.0, z7 -33.4, z8 -41.0, z9 -38.0, z10 -40.0, z11 -35.5, z12 -42.9, z13 -38.6, z14 -42.4, z15 -36.9, c0 -29.1, c1 -29.3, c2 -28.0, c3 -29.7, c4 -30.1, c5 -28.6, c6 -30.4, c7 -31.0, c8 -29.0, c9 -29.8, c10 -30.5, c11 -29.7, d -28.2, e -36.4, D -30.0, E -36.4, H -38.0, g0 -36.6, g1 -38.7, g2 -36.6, a -37.2, i0 -41.4, i1 -41.9, i2 -42.5, i3 -43.6, i4 -45.3, i5 -46.9, i6 -49.3, i7 -50.7, y6 -38.8'.split(', '))}
WANT = dict(k=-29, K=-29.3, f=-30, q=-30.5, s=-31, r=-30, x=-38, h=-37.5, p=-40, o=-34.5, H=-37.5, t=-30.5, w=-35, y=-38.5, b=-33.5, m=-30.5, z=-35, c=-31, d=-31, e=-36, D=-32, E=-36, g0=-27.7, g1=-28, g2=-28.3, a=-29.5, i=-32)
def LEVEL(n): return min(4, 10 ** ((WANT[n if n in WANT else n[0]] - 4.5 - MEASURED[n]) / 20))  # 高い小さなタムが Level の上限 (4) に収まるよう、全体を 4.5 dB 下げる

class Big(Bozzio):
    note, feet, kits = {n: 36 + i for n, i in PADS.items()}, RIGHT | LEFT, KITS
    ring = 4.0
    def knob(s, dur, name, dt=0, **kv):
        for k, v in kv.items(): s.do(f'ramp {dur:g} p{PADS[name] + 1:02d}_{k} {v:g}', dt)

    def view(s, name):
        a, b = VIEWS[name]; s.flip[name] = not s.flip.get(name, False); s.cam(*((a, b) if s.flip[name] else (b, a)))
    def m(s, bpm, hands, feet='', beats=4, g=1.0, gf=.72, to=None):
        s.step(); t0 = s.t
        s.bar(bpm, beats, *[q for q in toms(hands).split('|') if q.strip()], to=to, g=g); s.bars.pop(); s.t = t0
        s.bar(bpm, beats, *[q for q in feet.split('|') if q.strip()], to=to, g=gf)
    def mallets(s, on, dur=.8):
        s.do(f'bare {dur:g} {int(on)}')
        for i in range(26): s.knob(dur, tom(i), hardness=SOFT(i) if on else HARD(i), level=round(min(4, LEVEL(tom(i)) * (1.35 if on else 1)), 3))
        for i in range(18): s.knob(dur, f'm{i}', hardness=SOFT(i + 7) if on else HARD(i + 8), level=round(min(4, LEVEL(f'm{i}') * (1.35 if on else 1)), 3))

VIEWS = dict(
    intro=((0, 6, 7.4, 0, 1.6, 1.5), (0, 14, 5.8, 0, 1.4, 1.4)), far=((-18, 24, 6.9, 0, .8, .95), (12, 30, 6.2, 0, .8, .95)), wide=((14, 34, 5.6, 0, .75, .9), (-14, 40, 5.1, 0, .75, .9)), top=((0, 84, 6.0, 0, .6, .6), (26, 76, 5.4, 0, .6, .6)),
    row=((26, 44, 2.9, -.15, .7, .95), (0, 50, 2.7, -.1, .7, .95)), left=((54, 34, 3.4, -.7, .4, 1.0), (28, 40, 3.2, -.6, .5, 1.0)), right=((-56, 34, 3.5, .7, .35, 1.0), (-30, 40, 3.3, .6, .4, 1.0)),
    feet=((-14, 54, 2.7, 0, .75, .4), (16, 48, 2.5, 0, .75, .4)), feet2=((24, 58, 2.5, .05, .7, .35), (-8, 62, 2.7, 0, .7, .35)), over=((-10, 60, 4.2, 0, .55, .9), (16, 64, 3.9, 0, .55, .9)),
    metal=((-22, 14, 4.3, 0, 1.1, 1.45), (16, 20, 4.0, 0, 1.1, 1.45)), tiers=((-60, 18, 3.9, .5, .9, 1.35), (-34, 24, 3.6, .4, .95, 1.35)), tiers2=((60, 18, 3.9, -.5, .9, 1.35), (34, 24, 3.6, -.4, .95, 1.35)),
    front=((158, 52, 6.0, 0, .4, .8), (198, 56, 5.6, 0, .4, .8)), side=((92, 44, 5.4, 0, .45, .9), (64, 46, 5.0, 0, .5, .9)), side2=((-94, 44, 5.4, 0, .45, .9), (-66, 46, 5.0, 0, .5, .9)),
    gong=((-10, 10, 5.4, 0, 1.9, 1.75), (10, 15, 4.8, 0, 1.9, 1.75)), bell=((-22, 24, 3.4, 0, 1.1, 1.45), (8, 30, 3.0, 0, 1.1, 1.45)), end=((0, 40, 5.4, 0, .7, .9), (0, 14, 7.6, 0, 1.2, 1.2)))

DIGITS = r'(?<![a-zA-Z\d])\d+'
def toms(text): return re.sub(DIGITS, lambda m: tom(int(m[0])), text)
def up(text, k): return re.sub(DIGITS, lambda m: str(int(m[0]) + k), text)
def upper(text, k=0):  # タムの旋律を、上の段のタムに移す (k = 0 で 1 オクターブ上)
    def one(m): i = int(m[0]) + k; return f'm{i + 7 if i < 0 else i - 7 if i > 17 else i}'
    return re.sub(DIGITS, one, text)
def both(text): return ' '.join(q if not re.match(r'\d', q) else q + '+' + upper(q) for q in text.split())  # 下の段と上の段を、両手で同時に
def cells(*heads, name='', step=-1, n=4): return ' '.join(f'{name}{h + step * j}{"!" if j == 0 else ""}' for h in heads for j in range(n))

from promo_bozzio import A, AB, B, C5, L5, M7
# 足は「右足 | 左足」。8 つのキックを弾き分けて、低音の旋律にする
F1 = 'k . . q1 . . k . q3 . . k . q1 . .|. . p . q4 . p . . . p . q5 . p .'
F2 = 'f . . k . . q1 . k . . q1 . . k .|. . p . q2 . p . . . p . q4 . q2 .'
F3 = 'f . k . q1 . k . f . q3 . q1 . k .|. y2 . p . y2 . p . y2 . p . y2 . p'
F5 = 'k . . q1 . . y0 . q3 . . k . . y0 . k . y1 .|p . . . q4 . . . p . . . q2 . . . p . . .'
F7 = 'k . y0 . k . . q1 . . y1 . k .|. . p . . y2 . . p . . y6 . p'
F34 = 'k . . q1 . . k . . q3 . . k . . .|p . p . p . p . p . p . p . p .'
DBL = 'k . k . k . k . k . k . k . k .|. K . K . K . K . K . K . K . K'
EIGHT = ['k . q1 . q3 . q1 . f . k . q1 . k .|. K . q2 . q4 . q5 . q4 . q2 . K . K', 'f . f . q1 . q1 . q3 . q3 . q1 . k .|. q2 . q2 . q4 . q4 . q5 . q5 . q4 . K']
BIG = 'k . . k . . q1 . . k . . q3 . k .|. . p . . . p . . . p . . . p .'

# ---- 1. 銅鑼の棚が歌い、太鼓とシンバルが順に立ち上がる ----
def summon(s):
    s.do('style 2'); s.mallets(True, 0); s.shots(3, 'intro', 'gong', 'bell', 'right', 'far', 'top', 'wide'); T = 56
    for q in ('g0! . . . i0 . i3 .', 'i5! . i4 . i3 . i2 .', 'i0! . i2 . i3 . i5 .|g1 . . . . . . .', 'i7! . i6 . i5 . i3 .', 'g0! . i0 . i2 . i3 .|. . . . . . . i5', 'i4! . i3 . i2 . i0! .|a . . . . . . .'): s.m(T, q)
    s.do('morph 5 1', -2.2)
    s.m(T, '0! . . 4 . 7 . .|g1 . i5 . i4 . i3 .'); s.m(T, '6! . 4 . 3! . m14 m12|. i0! . i4 . i2! . .')
    s.m(T, '0! 4 7 m7 m11! m14 m11 m7 7! 4 0 4|g2! . . . i3! .', g=.85); s.m(T, '1! 5 6 m8 m12! m15 m12 m8 6! 5 1 5|i1! . . . i4! .', g=.9); s.m(T, '3! 5 7 m9 m11! m16 m17 m16 m11! m9 7 5|g1! . . . i5! .', g=.95)
    s.m(T, 'i5! . i3 . i4 . i2 .|g2 . . 4 . . 7 .'); s.m(T, 'i4! . i2 . i3 . b0! .|1 . . 5 . . 4 .')
    s.do('morph 6 2'); s.do('style 0', 2)
    s.m(T, '0 4 7 m7 m11 m14 1 5 6 m8 m12 m15 2 6 7 m9 m13 m16 3 5 7 m10 m14 m17', g=(.5, .85)); s.m(T, '4 6 7 m4 m7 m11 m14 m11 m7 m4 7 4 5 7 m2 m5 m9 m12 m16 m12 m9 m5 m2 7', g=(.7, 1.05)); s.glob(4, roomamount=.5)
    s.roll(['t0', 't4'], 2.6, .15, .7, 7, at=.3); s.m(T, 'g0!+0! . . . . . i3 i5', 'f! . . . . . . .', gf=1); s.mallets(False, 2); s.rest(.6); s.glob(1.2, roomamount=.4); s.do('ramp 0 roomtype 1', .6)

# ---- 2. 足が低音の旋律を弾き、その上で下の段と上の段のタムが主題を受け渡す ----
def roots(s):
    T = 100; s.shots(4, 'feet', 'row', 'wide', 'metal', 'feet2', 'over', 'side', 'top')
    for i in range(4): s.m(T, '.' if i < 2 else 'h, . h; h, . h; h, . h; h, . h; h, h; o, .', [F1, F2][i % 2], gf=(.6, .85) if i == 0 else .85)
    for i in range(4): s.m(T, A[i], [F1, F2][i % 2], g=.85)
    # 半小節ずつ、下の段の問いに、上の段が同じ節で答える
    for i in range(4): q = ' '.join(A[i].split()[:8]); s.m(T, q + ' ' + upper(q), [F1, F2][i % 2], g=.92)
    for i in range(4): s.m(T, both(A[i]), F1 if i % 2 == 0 else F3, g=.95)
    for i in range(4): s.m(T, upper(B[i]) + '|' + AB[(i + 1) % 4], [F1, F2][i % 2], g=.92)
    for i in range(4): s.m(T, up(B[i], 7) + '|' + upper(up(AB[(i + 1) % 4], 7)), F3, g=.95)
    for i in range(3): s.m(T, both(B[i]), [F2, F1][i % 2], g=1.0)
    s.m(T, cells(25, 23, 21, 19, 17, 15), F3, g=(.75, .95)); s.m(T, cells(13, 11, 9, 7, 5, 3), F1, g=(.9, 1.05)); s.m(T, 'c0!+0! . . c4!+7! . . c7!+14! . . c10!+21! . . c2! . c5! .', 'k! . . k! . . q1! . . q3! . . f! . . .', g=1.0, gf=.95)

# ---- 3. 5 拍子。下の段と上の段が、追いかけ、入れ替わる ----
def mirror(s):
    T = 112; s.do('style 1'); s.shots(4, 'feet2', 'tiers', 'left', 'wide', 'tiers2', 'front', 'over')
    for i in range(2): s.m(T, L5[i], F5, 5, g=.8)
    for i in range(8): s.m(T, upper(C5[i % 4]) + '|' + L5[i % 4], F5, 5, g=.85 if i < 4 else .95)
    def late(text, k): q = text.split(); return ' '.join(['.'] * k + q[:len(q) - k])
    for i in range(4): s.m(T, C5[i] + '|' + late(upper(C5[i]), 4), F5, 5, g=.95)      # 1 拍遅れて、上の段が追う
    for i in range(4): s.m(T, upper(C5[i]) + '|' + late(up(C5[i], 7), 2), F5, 5, g=.95)  # 今度は高いタムが、半拍遅れて追う
    # 下の段から上の段まで駆け上がり、駆け下りる
    for i in range(4): s.m(T, ['0! 4 7 11 14! 18 21 25 m7! m9 m11 m14 m17! m14 m11 m9 25! 21 18 14', '1! 5 8 12 15! 19 22 25 m8! m10 m12 m15 m17! m15 m12 m10 24! 22 19 15', '2! 6 9 13 16! 20 23 25 m9! m11 m13 m16 m17! m16 m13 m11 23! 20 16 13', '3! 7 10 14 17! 21 24 m7 m10! m14 m17 m14 m10! m7 24 21 17! 14 10 7'][i], F5, 5, g=(.8, 1.0))
    s.m(T, 'c1!+14 . z0 z2 11! . z4 z6 c5!+9 . z8 z10 7! . z12 z14 c8!+4 . d d', F5, 5); s.m(T, 'c0!+0 . z15 z13 4! . z11 z9 c3!+7 . z7 z5 9! . z3 z1 c11!+11 . r r', F5, 5)
    s.m(T, 's! s 25 24 s! s 21 20 s! s 17 16 s! s 13 12 s! s 9 8', F5, 5); s.m(T, cells(7, 5, 11, 9, 15, 13, 19, 17, 23, 21, step=1, n=2), 'k . . . q1 . . . q3 . . . k . . . k . k .|. . K . . . q2 . . . q4 . . . K . . K . K', 5, g=(.8, 1.1), gf=.95)

# ---- 4. シンバルの合奏。7 拍子。重ねた金属の列が拍子を刻み、チャイナが句読点を打つ ----
Z7 = ['z12! . z8 z12 . z10 z4! . z6 z12 . z8 z2 .', 'z14! z14 z10 . z12 . z6! . z10 z8 . z4 z0! .', 'z13! . z14 z9 . z12 z5! . z8 z10 . z6 z3 .', 'H! H z4 . H H z2! . H z6 . z8 z0 .']
WOOD = ['w9! . w7 w5 . w7 w2! . w4 w5 . w7 w0 .', 'w3! w4 w5 . w7 . w9! . w7 w5 . w4 w2 .', 'w8! w8 w6 . w4 w4 w1! . w3 w4 . w6 w8 .', 'w0! w2 w4 w5 . w7 w9! . w7 . w5 . x! .']
FW = 'y4 . . k . . y1 . . k . y0 . .|. . y3 . p . . . y5 . p . y3 .'
def cymbals(s):
    T = 134; s.do('style 0'); s.glob(1, coupling=.5, roomamount=.32); s.shots(4, 'metal', 'tiers2', 'feet', 'tiers', 'right', 'feet2', 'bell', 'left', 'top', 'over', 'right', 'wide', 'left', 'front')
    for i in range(4): s.m(T, Z7[i], F7 if i > 1 else '', 3.5, g=.95)
    for i in range(4): s.m(T, Z7[i] + '|' + ['. . s; . s! . . s; . s; . s! . .', '. s; . . s! . s; . . . s! . s; .'][i % 2], F7, 3.5, g=.95)
    for i in range(8): s.m(T, upper(M7[i % 4], 0 if i < 4 else 3) + '|' + ['0 . . . . . . . 4 . . . . .', '1 . . . . . . . 5 . . . . .', '2 . . . . . . . 6 . . . . .', '3 . . . . . . . 0 . . . . .'][i % 4], F7, 3.5, g=.95)
    # 間奏: 木の踊り。足もカウベルと木に移り、鐘が答える
    for i in range(8): s.m(T, WOOD[i % 4] + ('' if i < 4 else '|' + ['. . . . . . . . . . . . b5 .', '. . . b7 . . . . . . b3 . . .', '. . . . . b4 . . . . . . b1 .', '. . . . . . . . b2 . . . . .'][i % 4]), FW, 3.5, g=.95)
    for i in range(8): s.m(T, WOOD[i // 2] if i % 2 == 0 else ['m17! . m14 m11 . m14 m7! . m9 m11 . m14 m8 .', '21! 20 18 . 17 . 14! . 16 17 . 18 20 .', 'm14! m14 m11 . m9 m9 m7! . m8 m9 . m11 m14 .', 'w9! w8 w7 w6 w5! w4 w3 w2 s! 7 s! 4 0! .'][i // 2], FW if i < 6 else F7, 3.5, g=1.0)
    # 列を端から端まで: シンバルの問い、同じ形の太鼓の答え
    for i in range(8): s.m(T, ['z15! z14 z13 z12 z11! z10 z9 z8 z7! z6 z5 z4 c2! .', '25! 23 21 19 17! 15 13 11 9! 7 5 3 0! .', 'z0! z2 z4 z6 z8! z10 z12 z14 c11! . c8! . c5! .', '0! 3 6 9 12! 15 18 21 24! . 25! . 25! .', 'c11! . m17 m14 c8! . m11 m9 c5! . m7 m4 c2! .', 's! . 23 20 s! . 17 14 s! . 11 8 4! .', 'z15! z15 m16 z11! z11 m12 z7! z7 m8 z3! z3 m4 c0! .', '22! 22 20 18! 18 16 14! 14 12 9! 9 7 s! s'][i], F7, 3.5, g=1.0)
    for i in range(8): s.m(T, ['d! . d H d . e! . d . d e d .', 'D! . D D . D E! . D D . E D .'][i // 2 % 2] + '|' + ['. . s; . s! . . s; . s; . s! . .', '. s; . . s! . s; . . . s! . s; .'][i % 2] if i % 4 != 3 else ['c0!+s! 25 23 z4! 20 18 c5!+s! 16 14 z8! 11 9 s! s', 's! m17 m15 s! m13 m11 s! 14 12 s! 9 7 4! 0!'][i // 4], F7, 3.5)
    for i in range(4): s.m(T, both(M7[i]), F7, 3.5, g=1.0)
    s.m(T, 'c0!+0! . . c4!+4! . . c8!+7! . . . . . . .', 'k! . . k! . . f! . . . . . . .', 3.5, gf=1.0)

# ---- 5. 小さなタムの歌。3、5、7 と 4 が同時に進む ----
def piccolo(s):
    T = 104; s.do('style 2'); s.glob(1, coupling=.6, roomamount=.42); s.shots(4, 'row', 'tiers2', 'over', 'top', 'side2')
    for i in range(4): s.m(T, ['21! 20 18', '25! 23 21 20 18', '20! 18 16', '24! 23 21 19 17 16 15'][i] + '|' + ['0! 4 7 4', '0! 3 6 4', '2! 6 4 3', '1! 5 8 5'][i], F34, g=.9)
    for i in range(4): s.m(T, ['25! 23 21 20 18', '24! 22 20 19 17', '23! 21 19 18 16', '22! 24 25 24 22'][i] + '|' + ['m7! m11 m14 m11', 'm8! m12 m15 m12', 'm9! m13 m16 m13', 'm10! m11 m14 m16'][i], F34, g=.95)
    # 右手は高いタム、左手は低いタム。同じ節を、鏡に映して
    for i in range(4): q = ['21! . 20 21 . 23 25! . 23 . 21 20 18! . . .', '20! . 18 20 . 21 24! . 23 . 20 18 17! . . .', '19! . 18 19 . 21 23! . 21 . 19 18 16! . . .', '18! . 20 21 . 23 25! . 25 . 23 21 18! . . .'][i]; s.m(T, q + '|' + re.sub(DIGITS, lambda m: str(25 - int(m[0])), q), F1, g=.95)
    for i in range(4): s.m(T, ['25! 24 22 24! 22 20 22! 20 18 20! 18 16 18! 16 14 16! 14 12 14! 12 10 12! 10 8', '0! 2 4 2! 4 6 4! 6 8 6! 8 10 8! 10 12 10! 12 14 12! 14 16 14! 16 18', '25! 21 18 m11! m7 m4 24! 20 17 m10! m6 m3 23! 19 16 m9! m5 m2 22! 18 15 m8! m4 m1', 'm17! m14 m11 25! 22 19 m14! m11 m9 21! 18 15 m11! m9 m7 17! 14 11 m7! m4 m0 11! 7 4'][i], F34, g=(.8, 1.0))
    s.m(T, 'c3!+s! . . . c7!+s! . . . c10!+s! . c11!+s! . g1!+0! . . .', 'k! . . . k! . . . k! . k! . f! . . .', gf=1.0)

# ---- 6. 夜。銅鑼の旋律と、鐘の合いの手 ----
def night(s):
    T = 64; s.do('style 2'); s.mallets(True, 1.5); s.do('ramp 0 roomtype 3', .8); s.glob(2, dt=.8, roomamount=.72, coupling=.75); s.rest(1.6); s.shots(2, 'gong', 'bell', 'far', 'top', 'tiers', 'gong', 'left', 'over', 'metal')
    G = ['i0! . i3 . i5 . i4 .', 'i3! . . i2 . i1 i0 .', 'i2! . i3 . i5 . i7 .', 'i6! . i5 . i3 . . .']; N = ['i5! . . i4 . i5 i3 .', '. . i2 . i3 . i0! .', 'i5! . . i7 . i6 i5 .', 'i4 . i3 . i2! . . b0']
    s.m(T, 'g0! . . . g1 . . .'); s.roll(['a'], 3.3, .2, .6, 7); s.m(T, G[0], g=.9); s.m(T, G[1], g=.9)
    for i in range(4): s.m(T, G[i] + '|' + ['. . . . . b5 . b3', '. b4 . . b1 . . b0', '. . . b5 . . b7 .', '. b6 . b5 . . b2 .'][i], g=.9)
    for i in range(4): s.m(T, ['14 . 11 . 9 . 11 .', '13 . 11 . 8 . . .', '12 . 9 . 11 . 7 .', '6 . 8 . 7! . . .'][i] + '|' + ['0 . i0 . 4 . i3 .', '1 . i4 . 5 . i2 .', '2 . i1 . 6 . i4 .', '3 . i2 . 4 . i0 .'][i], 'p, . . . p, . . .', g=.9)
    for i in range(4): s.m(T, N[i] + '|' + ['0 4 7 11 7 4 0 4', '3 6 9 13 9 6 3 6', '5 9 12 16 12 9 5 9', '4 8 11 15 11 8 6 4'][i], g=(.75, .85))
    s.do('style 1', 2); s.m(T, 'g2 . . . b7 . b5 .|. . i5 . . . i3 .'); dur = 4 * 60 / T * 2; s.view('metal'); s.roll(['c0', 'c4', 'c1', 'c3'], dur, .05, .85, 14); s.roll(['f'], dur, .15, .85, 3.2)
    s.m(T, '.'); s.mallets(False, 1.2); s.m(T, '.')

# ---- 7. 全力。両足の 16 分の上で、2 つの段のタムを駆ける ----
RUNS = [cells(25, 22, 19, 16, 13, 10, 7, 4), cells(0, 3, 6, 9, 12, 15, 18, 21, step=1), 'm17! m16 m15 m14 21! 20 19 18 m13! m12 m11 m10 17! 16 15 14 m9! m8 m7 m6 13! 12 11 10 m5! m4 m3 m2 9! 8 7 6',
        's! s s, s 25! 24 23 22 s! s s, s 19! 18 17 16 s! s s, s 13! 12 11 10 s! s s, s 7! 6 5 4', 'z15! z14 z13 z12 25! 23 21 19 z11! z10 z9 z8 18! 16 14 12 z7! z6 z5 z4 11! 9 7 5 z3! z2 z1 z0 4! 3 2 0', '25! 25 25 25 21! 21 21 21 18! 18 18 18 14! 14 14 14 11! 11 11 11 7! 7 7 7 4! 4 4 4 0! 0 0 0']
SIXES = ['25! 21 18 25! 21 18 24! 20 17 24! 20 17 23! 19 16 23! 19 16 22! 18 15 22! 18 15', '14! 18 21 25! 21 18 15! 19 22 25! 22 19 16! 20 23 25! 23 20 17! 21 24 25! 24 21', 'c0! 0 0 4 4 7 c4! 1 1 5 5 8 c7! 2 2 6 6 9 c10! 3 3 7 7 11', 's! 25 23 21 19 17 s! 21 19 17 15 13 s! 17 15 13 11 9 s! 13 11 9 7 4']
def fire(s):
    T = 126; s.do('ramp 0 roomtype 1'); s.glob(.4, roomamount=.4, coupling=.5); s.feel = (0, 0, .0018); s.shots(4, 'feet', 'wide', 'tiers', 'over', 'feet2', 'top', 'metal', 'left', 'front', 'side', 'wide')
    s.m(T, 'c0!+c4! . . . . . . . . . . . . . . .', DBL, gf=1); s.m(T, '. . . . 14! . . . . . . . 21! . 18 .', DBL, gf=.85); s.m(T, '. . . . m7! . . . . . . . m14! . m11 .', DBL, gf=.85); s.m(T, RUNS[0], DBL, gf=.8)
    for i in range(8): s.m(T, both((A if i < 4 else B)[i % 4]) if i not in (3, 7) else RUNS[1 + i // 4], DBL, gf=.8)
    for i in range(4): s.m(T, SIXES[i], DBL, g=(.85, 1.0), gf=.8)
    # 足だけが 8 つのキックで歌い、手はチャイナと銅鑼を置く
    for i in range(4): s.m(T, ['c2!+c5! . . . . . . .', '. . . . c8! . . .', 'g1!+c0! . . . . . . .', '. . . . s! s! s! s!'][i], EIGHT[i % 2], gf=1)
    for i in range(4): s.m(T, RUNS[[4, 3, 2, 5][i]], DBL, gf=.8)
    for i in range(4):
        s.m(T, ['c0!+14! . . c5!+11! . . c8!+7! .', 'c11!+0! . . . c3!+4! . . .', 'c2!+21! . c7!+16! . . c10!+11! . .', 'c4!+25! . . c9!+18! . . z0! z1!'][i], ['k! . . k! . . k! .', 'k! . . . k! . . .', 'k! . k! . . k! . .', 'k! . . k! . . k! .'][i], 2, gf=1)
        s.m(T, ['m17! m16 m14 m13 m11 m9 m8 m7', '0! 0 4 4 7! 7 11 11 14! 14 18 18 21! 21 25 25', 'z15! z13 z11 z9 z7! z5 z3 z1', '25! 23 21 24 22 20 18! 16 14 17 15 13'][i], 'k . k . k . k .|. K . K . K . K', 2, gf=.85)
    G = ['c2! . d d c2! . d . c2! d . d c2! . d .', 'c5! . D . D! D . D c5! . D D D! . c5! .']
    for i in range(4): s.m(T, G[i % 2] + '|' + ['. . s; . s! . . s; . s; . . s! . . s;', '. s; . . s! . s; . . . s; . s! . s! .'][i % 2] if i != 3 else RUNS[3], 'k . . k . . k . k . . k . . k .|. K . . . K . . . K . . . K . .' if i != 3 else DBL, gf=.85)
    for i in range(6): s.m(T, [RUNS[0], SIXES[1], RUNS[4], SIXES[0], RUNS[2], RUNS[1]][i], DBL, g=(.9, 1.05), gf=.85)
    s.m(T, 's s s s s s s s s s s s s s s s 25 25 25 25 18 18 18 18 11! 11 11 11 0! 0 0 0', DBL, g=(.55, 1.1), gf=(.6, 1.0))

# ---- 8. 主題が、全部の段で戻る ----
def returning(s):
    T = 100; s.do('style 0'); s.do('ramp 0 roomtype 2'); s.glob(.3, roomamount=.5, coupling=.62); s.feel = (0, .003, .003); s.shots(4, 'far', 'metal', 'side2', 'wide', 'top')
    crash = ['c0!', 'c4!', 'c7!', 'c10!']
    for i in range(4): q = both(A[i]).split(); q[0] = crash[i] + '+' + A[i].split()[0]; s.m(T, ' '.join(q), ('f!' + BIG[1:]) if i % 2 == 0 else BIG, g=1.0, gf=.95)
    for i in range(4): s.m(T, upper(A[i]) + '|' + up(A[i], 0 if i % 2 else 7), BIG, g=1.0, gf=.95)
    for i in range(4): s.m(T, both(B[i]), BIG, g=1.0, gf=.9)
    slow = ['c0!+14! . . 13! . 14 . 11!', 'c4!+9! . . 11! . 8 . 7!', 'c7!+14! . . 16! . 14 . 13!', 'c10!+11! . . 9! . 8 . 7!']
    for i in range(4): s.m(T, slow[i] + '|' + '. . . . m7 m4 m0 m4 . . m7 m9 . . m11 .', DBL, g=1.0, gf=(.65, .85))
    for i in range(4): s.m(T, both(A[i]), BIG, g=1.0, gf=.9)
    s.m(T, 'g0!+0! . . . . . . .', 'f! . . . . . . .', gf=1.1)

# ---- 9. 独白、全部の段の一巡、終わり ----
def cadenza(s):
    s.do('style 2'); s.do('ramp 0 roomtype 3', .1); s.glob(1.5, dt=.1, roomamount=.62); s.shots(2, 'row', 'tiers2', 'left', 'over', 'wide', 'metal', 'side')
    s.m(60, 'i0! . 21! . 20 . 18! .|g1 . . . i3 . . .', g=.85); s.m(62, 'm14 . m13 . m11! . . .|i4 . . . i2 . i0! .', g=.85); s.m(66, '7! 11 14 18 . . m11! m9 m7 m4 . . 4 . 0! .', g=.85, to=72)
    s.m(72, '0! 4 7 11 14 18 21 . m7! m11 m14 m17 m14 m11 . .', g=.85, to=80); s.m(80, '1! 5 8 12 15 19 22 m15 2! 6 9 13 16 20 23 m16', 'k . . . . . . . q1 . . . . . . .', g=.9, to=88)
    s.m(88, '4! 11 18 25 18 11 5! 12 19 25 19 12 6! 13 20 25 20 13 7! 14 21 25 21 14', F1, g=.85, to=98)
    for i, bpm in enumerate((104, 110, 116, 122)): s.m(bpm, SIXES[[0, 1, 3, 2][i]], DBL, g=(.8, 1.0), gf=.75, to=bpm + 6)
    s.m(126, RUNS[0], DBL, g=1.0, gf=.85); s.m(126, RUNS[4], DBL, g=1.0, gf=.9, to=112)
    s.m(96, 'c0!+14! . . c4!+11! . . c7!+9! . c10!+7! . . . c5!+4! . 0! .', 'k! . . k! . . q1! . q3! . . . k! . f! .', gf=1, to=80); s.rest(.9)
    # 一巡: 低いタムから高いタム、上の段のタム、重ねた金属、クラッシュ、銅鑼まで 80 個を続けて叩く
    s.view('far'); tour = [tom(i) for i in range(26)] + [f'm{i}' for i in range(17, -1, -1)] + [f'z{i}' for i in range(16)] + [f'c{i}' for i in range(11, -1, -1)] + [f'i{i}' for i in range(8)]; at = s.t
    for i, n in enumerate(tour): x = i / (len(tour) - 1); s.put(at, n, .45 + .5 * x); at += .115 - .045 * math.sin(math.pi * x)
    s.t = at + .12; s.view('end'); s.m(60, 'c0!+0! . . . . . . .', 'f!+K! . . . . . . .', gf=1.1); s.put(s.bars[-1] + .5, 'g0', 1.0); s.put(s.bars[-1] + 1.3, 'g1', .75); s.put(s.bars[-1] + 2.5, 'g2', .7); s.put(s.bars[-1] + 3.4, 'g0', .8)
    s.do('bare .8 1', -2.4); s.m(50, '. . i5 . i3 . i2 .', g=.85); s.m(44, 'i0! . . . b5 . b0 .', g=.75); s.put(s.bars[-1] + 4.6, 'g0', .42)

def bigkit():
    s = Big(128); s.rest(.5); sound(s); s.glob(0, human=.35, coupling=.55, link=.6, roomtype=3, roomamount=.6, gatetype=0, gatetime=.24); s.marks = [s.t]; s.names = []; s.kitat = []
    for part in (summon, roots, mirror, cymbals, piccolo, night, fire, returning, cadenza):
        if part is not summon: s.marks.append(s.t)
        s.names.append(part.__name__); part(s)
    s.end = s.bars[-1] + 8.5; s.ev.sort(); m = [t for t, c in s.cmd if c.startswith('morph')]; s.timeline = [(-1, KITS[0]), (m[0] + 2, KITS[1]), (m[1] + 3, KITS[2])]
    feet(s); return s

def feet(s):  # 片足ずつの間隔
    for name, own in (('right', RIGHT), ('left', LEFT)):
        t = [(q[0], q[1]) for q in s.ev if q[1] in own]; gap = [(b[0] - a[0], a, b) for a, b in zip(t, t[1:])]; print(name, 'foot: shortest %.0f ms, under 150 ms: %d' % (min(gap)[0] * 1e3, sum(g[0] < .15 for g in gap)), min(gap)[1:])


def calibration():
    s = Big(1); s.rest(.1); sound(s); s.glob(0, human=0, coupling=0, roomamount=0)
    names = [DRUMS + ['h', 'p', 'o'], METAL]; s.order = names
    for q in names:
        for i, n in enumerate(q): s.ev.append([.5 + 2 * i, n, .74])
    s.end = .5 + 128; s.ev.sort(); s.timeline = [(-1, KITS[2])]; s.marks = [0]; return s
