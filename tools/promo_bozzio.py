# 巨大な調律キットの独奏 (約 10 分)。テリー・ボジオの奏法の特徴 (足の反復の上で、音階に調律したタムに旋律と対旋律を歌わせる) を借りた、
# 書き下ろしの演奏 (実在のソロや曲の採譜ではない)
# 記号は promo_solo.py と同じ。数字は音階の番号で、0 = 低いニ (73 Hz) 〜 17 = 高いト (392 Hz)。ニ調のドリア旋法を 18 個のタムで隙間なく並べる
import math, re
from promo_solo import Solo
def ring(deg, R, z, r, kind=0, depth=0, n=None, tip=.3):
    a = math.radians(deg); x, y = R * math.sin(a), R * math.cos(a)
    return (round(x, 3), round(y, 3), z, r, n or (round(-tip * x, 3), round(-tip * y, 3), 1), kind, depth)
SCALE = [38, 40, 41, 43, 45, 47, 48]  # ニ ホ ヘ ト イ ロ ハ
def hz(i): return 440 * 2 ** ((SCALE[i % 7] + 12 * (i // 7) - 69) / 12)
def tom(i): return f't{i}' if i < 8 else f'n{i - 8}'

# パッドの番号。h・p・o は、止め合いの付いた元の場所のまま
PADS = dict(k=0, x=1, s=2, r=4, K=5, h=6, f=7, p=8, o=10, c0=13, e=14, d=15, c1=3, c2=9, c3=11, c4=12,
            **{f't{i}': 16 + i for i in range(8)}, **{f'n{i}': 24 + i for i in range(10)}, z0=34, z1=35, z2=36, z3=37, g0=38, g1=39, g2=40, a=41,
            **{f'b{i}': 42 + i for i in range(8)}, **{f'w{i}': 50 + i for i in range(4)}, y0=54, y1=55, y2=56, y3=57, c5=58)
# 元にする同梱の音
SOURCE = dict(k=0, K=0, f=48, x=1, s=2, r=4, h=6, p=8, o=10, c0=38, c1=13, c2=13, c3=37, c4=13, c5=37, d=15, e=39, z0=36, z1=36, z2=37, z3=36, g0=40, g1=41, g2=40, a=45,
              y0=32, y1=28, y2=33, y3=31, w0=28, w1=28, w2=27, w3=29, **{f't{i}': 5 if i < 4 else 7 for i in range(8)}, **{f'n{i}': 11 for i in range(10)}, **{f'b{i}': 47 for i in range(8)})
BELLS = [587.3, 698.5, 784, 880, 1046.5, 1174.7, 1396.9, 1568]  # ニ ヘ ト イ ハ ニ ヘ ト
FRONT = (0, -1, .02)
low = dict(t7=ring(35, .82, .88, .115, 0, .18), t6=ring(57, .82, .84, .128, 0, .21), t5=ring(80, .82, .78, .142, 0, .25), t4=ring(103, .82, .72, .158, 0, .3), t3=ring(128, .84, .66, .178, 0, .35),
           t2=ring(-94, .82, .68, .2, 0, .36), t1=ring(-122, .88, .64, .22, 0, .4), t0=ring(156, .92, .62, .24, 0, .42))
high = {f'n{i}': ring(22 - 9.4 * i, .66 if i % 2 == 0 else .87, .84 if i % 2 == 0 else .98, .1 - .0035 * i, 0, .13, None, .45) for i in range(10)}
bells = {f'b{i}': ring(-58 + 13 * i, 1.12, 1.17, .05, 1) for i in range(8)}
gongs = dict(g0=(0, 2.15, 1.55, .58, FRONT, 1, 0), g1=(-1.25, 1.75, 1.5, .42, (.58, -.81, .02), 1, 0), g2=(1.25, 1.75, 1.5, .36, (-.58, -.81, .02), 1, 0), a=(-1.75, .85, 1.45, .3, (.9, -.43, .02), 1, 0))
rest = dict(k=(.16, 1.0, .32, .28, FRONT, 0, .42), K=(-.42, .96, .32, .26, (.25, -.97, .02), 0, .4), f=(.74, .86, .36, .33, (-.5, -.86, .02), 0, .4), s=(-.03, .4, .64, .175, (0, -.12, 1), 0, .1), x=(-.03, .4, .655, .19, (0, -.12, 1), 2, 0),
            r=ring(-52, .46, .72, .13, 0, .08), h=ring(-80, .52, .96, .15, 1), o=ring(-80, .52, 1.03, .152, 1), p=ring(-80, .52, .925, .15, 1),
            c0=ring(-72, 1.22, 1.32, .19, 1), c1=ring(-40, 1.36, 1.4, .22, 1), c2=ring(-8, 1.42, 1.45, .23, 1), c3=ring(26, 1.4, 1.42, .23, 1), c4=ring(56, 1.3, 1.34, .25, 1), c5=ring(-104, 1.2, 1.22, .24, 1), d=ring(84, 1.16, 1.12, .26, 1), e=ring(84, 1.16, 1.15, .07, 1),
            z0=ring(-24, 1.2, 1.3, .1, 1), z1=ring(8, 1.22, 1.32, .11, 1), z2=ring(40, 1.16, 1.24, .13, 1), z3=ring(110, 1.12, 1.06, .12, 1),
            w0=ring(36, .52, .98, .05), w1=ring(48, .55, .99, .048), w2=ring(60, .57, 1.0, .045), w3=ring(72, .58, 1.0, .042), y0=(.30, .62, .16, .06, (0, -.5, 1), 0, .06), y1=(.44, .56, .16, .055, (0, -.5, 1), 0, .05), y2=(-.30, .62, .16, .055, (0, -.5, 1), 0, .05), y3=(-.44, .56, .16, .08, (0, -.5, 1), 1, 0))
KITS = [{**low, **bells, **gongs}, {**low, **bells, **gongs, **high, **rest}]

VIEWS = dict(
    far=((-16, 24, 6.3, 0, .95, .8), (10, 30, 5.6, 0, .9, .8)), wide=((12, 34, 4.8, 0, .8, .75), (-12, 40, 4.4, 0, .75, .75)), top=((0, 82, 4.9, 0, .65, .6), (24, 74, 4.4, 0, .65, .6)),
    row=((26, 40, 2.5, -.18, .8, .9), (2, 46, 2.3, -.1, .8, .9)), left=((52, 30, 2.7, -.6, .45, .8), (28, 38, 2.5, -.5, .5, .8)), right=((-54, 30, 2.8, .6, .4, .8), (-30, 38, 2.6, .55, .45, .8)),
    feet=((-16, 36, 2.0, 0, .75, .38), (14, 30, 1.8, 0, .75, .4)), feet2=((22, 32, 1.75, .06, .75, .36), (-6, 36, 1.9, 0, .75, .38)), over=((-8, 58, 3.3, 0, .6, .75), (14, 62, 3.0, 0, .6, .75)),
    metal=((-20, 12, 3.5, 0, 1.2, 1.2), (14, 18, 3.2, 0, 1.2, 1.2)), front=((160, 50, 4.4, 0, .45, .75), (196, 54, 4.1, 0, .45, .75)), side=((88, 42, 4.0, 0, .5, .75), (62, 44, 3.8, 0, .55, .75)), side2=((-90, 42, 4.0, 0, .5, .75), (-64, 44, 3.8, 0, .55, .75)),
    gong=((-10, 10, 4.6, 0, 1.5, 1.2), (8, 16, 4.0, 0, 1.5, 1.2)), bell=((-28, 30, 2.6, 0, 1.0, 1.1), (4, 38, 2.3, .05, 1.0, 1.1)), intro=((0, 8, 7.2, 0, 1.3, 1.1), (0, 20, 5.2, 0, 1.1, 1.0)), end=((0, 40, 4.6, 0, .8, .8), (0, 14, 7.2, 0, 1.2, 1.1)))
# 足: 右 (キック・足のカウベル・木) | 左 (ハイハット・2 つ目のキック・高いカウベル・タンバリン)
O1 = 'k . . y0 . . k . y0 . k . y0 . . .|. . p . . . p . . . p . . . p .'
O1b = 'k . . y0 . . k . y0 . k . y0 . k .|. . p . . . p . . . p . . y2 p .'
O5 = 'k . . k . . y0 . k . . k . . y0 . k . y0 .|p . . . p . . . p . . . p . . . p . . .'
O7 = 'k . y1 . k . y1 k . . y1 . k .|. . p . . . p . . . p . . y3'
CLAVE = 'k . . k . . k . . . k . k . . .|y3 . p . y3 . p . y3 . p . y3 . p .'
DBL = 'k K k K k K k K k K k K k K k K'

class Bozzio(Solo):
    note, feet, kits = {n: 36 + i for n, i in PADS.items()}, {'k', 'K', 'f', 'p', 'y0', 'y1', 'y2', 'y3'}, KITS
    ring = 2.7
    def __init__(s, seed): super().__init__(seed); s.queue, s.every, s.count, s.flip = [], 4, 0, {}; s.feel = (0, 0, .0028)
    def shots(s, every, *names): s.every, s.count, s.queue = every, 0, list(names)
    def view(s, name):
        a, b = VIEWS[name]; s.flip[name] = not s.flip.get(name, False); s.cam(*((a, b) if s.flip[name] else (b, a)))
    def step(s):
        if s.queue and s.count % s.every == 0: s.view(s.queue.pop(0))
        s.count += 1
    def m(s, bpm, hands, feet='', beats=4, g=1.0, gf=.72, to=None, up=0):
        """手と足を別の強さで。up は旋律を音階で何段上げるか"""
        s.step(); t0 = s.t
        s.bar(bpm, beats, *[q for q in notes(hands, up).split('|') if q.strip()], to=to, g=g); s.bars.pop(); s.t = t0
        s.bar(bpm, beats, *[q for q in feet.split('|') if q.strip()], to=to, g=gf)
    def roll(s, names, dur, v0, v1, rate=13, at=0):  # 2 本のマレットの連打
        n = int(dur * rate)
        for i in range(n): x = i / n; s.put(s.t + at + i / rate, names[i % len(names)], v0 + (v1 - v0) * x ** 1.3)
    def knob(s, dur, name, dt=0, **kv):
        for k, v in kv.items(): s.do(f'ramp {dur:g} p{PADS[name] + 1:02d}_{k} {v:g}', dt)
    def glob(s, dur, dt=0, **kv):
        for k, v in kv.items(): s.do(f'ramp {dur:g} {k} {v:g}', dt)
    def mallets(s, on, dur=.8):
        s.do(f'bare {dur:g} {int(on)}')
        for i in range(18): s.knob(dur, tom(i), hardness=.2 if on else HARD[i >= 8], level=LEVEL[tom(i)] * (1.35 if on else 1))

def notes(text, up=0):
    def one(m): i = int(m[0]) + up; i += 7 if i < 0 else -7 if i > 17 else 0; return tom(i)
    return re.sub(r'(?<![a-zA-Z\d])\d+', one, text)
def flat(text, k): return ' '.join(text.split()[:k])
HARD = (.5, .62)
LEVEL = dict(k=1.65, K=1.6, f=1.0, s=1.1, r=1.05, x=2.8, h=1.1, p=1.5, o=.75, g0=2.8, g1=3.4, g2=2.6, a=2.4)
# 1 打ずつ鳴らして測り、旋律がどの高さでもそろって聞こえるようにした値
T_LUFS = [-32.3, -32.8, -32.9, -33.6, -34.1, -33.5, -33.8, -34.5, -31.5, -31.9, -32.8, -33.6, -32.8, -33.1, -33.9, -34.7, -35.1, -36.0]
LEVEL.update({tom(i): (1.3 + .1 * i) * 10 ** ((-33.4 + .03 * i - q) / 20) for i, q in enumerate(T_LUFS)})

def setup(s):
    for n, i in PADS.items():
        if SOURCE[n] != i: s.do(f'load {i} {SOURCE[n]}')
    for n, i in PADS.items():
        x = {**KITS[1]}[n][0]; s.knob(0, n, pan=round(max(-.7, min(.7, x * .6)), 2))
    for i in range(18):
        s.knob(0, tom(i), tune=hz(i), decay=round(1.5 - .055 * i, 2), bend=round(1.6 - .06 * i, 2), hardness=HARD[i >= 8], position=.24, wires=0, tube=0, room=.8)
    s.knob(0, 'k', tune=50, decay=.55, bend=8, hardness=.5); s.knob(0, 'K', tune=58, decay=.5, bend=7, hardness=.5); s.knob(0, 'f', tune=36.7)
    s.knob(0, 's', tune=232, decay=.36, wires=.62); s.knob(0, 'r', tune=330, decay=.24)
    for i, f in enumerate(BELLS): s.knob(0, f'b{i}', tune=f, decay=3.2, room=1, level=round(1.58 * 10 ** (.23 * i / 20), 2))
    for i, f in enumerate((392, 523, 659, 784)): s.knob(0, f'w{i}', tune=f, decay=.14)
    for n, t in dict(c1=62, c2=52, c4=44).items(): s.knob(0, n, tune=t)
    for n, d in dict(z0=.35, z1=.55, z2=.4, z3=.3).items(): s.knob(0, n, decay=d)  # 重ねた、短い金属
    for n, v in LEVEL.items(): s.knob(0, n, level=round(v, 3))
    s.glob(0, human=.35, coupling=.55, link=.6, roomtype=3, roomamount=.6, gatetype=0, gatetime=.24)

# ---- 1. 呼びかけ。銅鑼と鐘、柔らかいマレット ----
def invocation(s):
    s.do('style 2'); s.mallets(True, 0); s.shots(2, 'intro', 'gong', 'bell', 'right', 'far', 'top', 'bell', 'wide')
    T = 56
    s.m(T, 'g0! . . g1 . . g0 .|. . . . . 0, . .'); s.m(T, 'g1 . 0, b0 . b3 g0 b2!')
    s.m(T, 'g1 . . b5! . b4 . b3'); s.m(T, '. b2 . b0! . . 0 .')
    s.m(T, '0! . . 4 . 7! . .|. . . . b5 . b3 .'); s.m(T, '6! . 4 . 3! . . .|. . . . . b1 b2 b4!')
    s.m(T, '0! . 4 . 7! . 8 .'); s.m(T, '9! . 8 . 6 . 4! .|g2 . . . . . b6 .')
    s.roll(['t0', 't1'], 3.6, .12, .55, 6.5); s.m(T, 'b7! . b5 . b4 . b3 .'); s.roll(['t0', 't4'], 3.8, .18, .75, 6.5); s.m(T, 'b6! . b4 . b2 . b0! .')
    s.do('morph 5.5 1'); s.do('style 0', 2); s.m(T, '0 4 7 0 4 7 3 6 9 3 6 9 1 5 8 1 5 8 4 6 8 4 6 8', g=(.45, .8))
    s.m(T, '0 4 7 9 7 4 1 5 8 10 8 5 2 6 9 11 9 6 4 8 11 13 11 8', g=(.6, 1.05)); s.glob(5, roomamount=.5)
    s.m(T, 'g0!+0! . . . . b5 . b7', 'f! . . . . . . .', gf=1); s.mallets(False, 2); s.rest(1.0); s.glob(1.2, roomamount=.4); s.do('ramp 0 roomtype 1', 1.0)

# ---- 2. 足の反復と主題 ----
A = ['14! . . 13 . 14 . 11! . . 12 . 11 . 9 .', '7! . 8 . 11! . . 12 . . 11 . 9 . 8 .', '14! . . 15 . 16 . 14! . . 13 . 11 . 9 .', '12! . 11 . 9! . 8 . 7! . . . . . . .']
AB = ['0! . . . . . 4 . . . . . 0 . . .', '0! . . . . . 4 . . . . . 3 . . .', '5! . . . . . 2 . . . . . 5 . . .', '3! . . . . . 4 . . . 0! . 4 . 0 .']
B = ['11! 12 13 14! . 13 . 11! . 9 . 11 . . . .', '10! 11 12 13! . 12 . 10! . 8 . 10 . . . .', '9! 10 11 12! . 11 . 9! . 8 . 7 . 9 . 11', '13! . 11 13! . 11 14! . . 11 . 9 8! . 7 .']
def theme(s):
    T = 100; s.shots(4, 'feet2', 'row', 'wide', 'left', 'over', 'feet', 'side', 'right')
    for i in range(4): s.m(T, '. . . . . . . . . . . . . . . .' if i < 2 else 'h, . h; h, . h; h, . h; h, . h; h, h; o, .', O1, gf=(.5, .72) if i == 0 else .72)
    for i in range(4): s.m(T, A[i], O1, g=.8)
    for i in range(4): s.m(T, A[i] + '|' + AB[i], O1 if i % 2 == 0 else O1b, g=.88)
    for i in range(4): s.m(T, B[i] + '|' + AB[(i + 1) % 4], O1 if i % 2 == 0 else O1b, g=.92)
    # 主題の隙間を、小さなスネアの弱音で埋める
    fill = lambda q: ' '.join(t if t != '.' else ('s;' if i % 4 != 2 else 'r;') for i, t in enumerate(q.split()))
    for i in range(4): s.m(T, fill(A[i]), O1, g=.95)
    for i in range(4): s.m(T, fill(B[i]), O1b, g=1.0)
    for i in range(4): s.m(T, A[i] + '|' + ['4! . . . . . 0 . . . . . 4 . . .', '2! . . . . . 5 . . . . . 2 . . .', '6! . . . . . 3 . . . . . 6 . . .', '4! . . . . . 3 . . . 0! . . . 0 .'][i], O1b, g=1.0)
    s.m(T, 'z0!+14 13 11 9 z1!+13 11 9 8 c1!+12 11 9 7 11 9 7 4', O1); s.m(T, 's! 14 13 s! 12 11 s! 9 8 s! 7 6 4! 3 2 0!', O1b)
    s.m(T, '0! 1 2 3 4! 5 6 7 8! 9 10 11 12! 13 14 16', O1, g=(.6, 1.0)); s.m(T, 'c2!+14! . . 14! . . c4!+14! . . . z2! . z1! . z0! .', 'k! . . k! . . k! . . . . . . . . .', g=1.05)

# ---- 3. 5 拍子。右手と左手が別々の旋律を歌う ----
C5 = ['11! . . 12 . 11 . 14! . . 13 . 11 . 9! . 8 . 9 .', '11! . . 12 . 14 . 16! . . 14 . 13 . 11! . 9 . 8 .', '9! . . 11 . 9 . 13! . . 11 . 9 . 8! . 6 . 8 .', '7! . 9 . 11 . 14! . 13 . 11! . 9 . 8! . 9 . 7 .']
L5 = ['0! . . . 4 . . . 7 . 0! . . . 4 . . . 6 .', '2! . . . 6 . . . 9 . 2! . . . 6 . . . 4 .', '5 . . . 2! . . . 6 . 5 . . . 2! . . . 5 .', '3! . . . 0 . . . 4 . 3! . . . 4! . . . 0 .']
def fives(s):
    T = 112; s.do('style 1'); s.shots(4, 'feet', 'wide', 'over', 'right', 'front', 'left', 'top')
    for i in range(4): s.m(T, L5[i], O5, 5, g=.75)
    for i in range(8): s.m(T, C5[i % 4] + '|' + L5[i % 4], O5, 5, g=.85 if i < 4 else .95)
    # 上の声を 1 拍ずらした追いかけ (カノン)
    for i in range(4):
        q = C5[i].split(); late = ['.'] * 4 + [str(int(t.rstrip('!')) - 7) + ('!' if '!' in t else '') if t != '.' else '.' for t in q[:16]]
        s.m(T, C5[i] + '|' + ' '.join(late), O5, 5, g=.95)
    for i in range(4): s.m(T, ['14! 11 9 14! 11 9 13! 11 8 13! 11 8 12! 9 7 12! 9 7 11! 8', '9! 7 4 9! 7 4 11! 8 5 11! 8 5 12! 9 6 12! 9 6 13! 14', '16! 14 11 16! 14 11 15! 13 11 15! 13 11 14! 12 9 14! 12 9 13! 9', '7! 4 0 7! 4 0 8! 5 1 8! 5 1 9! 6 2 9! 6 2 11! 14'][i], O5, 5, g=(.85, 1.0))
    s.m(T, 'c1!+14 . z0 z0 11! . z1 z1 c3!+9 . z2 z2 7! . z3 z3 c4!+4 . d d', O5, 5); s.m(T, 'c0!+0 . z0 z0 4! . z1 z1 c2!+7 . z2 z2 9! . z3 z3 c5!+11 . r r', O5, 5)
    s.m(T, 's! s 17 16 s! s 14 13 s! s 12 11 s! s 9 8 s! s 7 6', O5, 5); s.m(T, '4! 4 3 3 2! 2 1 1 0! 0 0 0 4! 4 4 4 7! 7 7 7', 'k . . . k . . . k . . . k . k . k k k k', 5, g=(.8, 1.1), gf=.95)

# ---- 4. 時間を重ねる。3、4、5、7、9 が同時に進む ----
def layers(s):
    T = 104; s.do('style 2'); s.glob(1, coupling=.62); s.shots(4, 'top', 'row', 'side2', 'over', 'feet2', 'metal', 'wide')
    p4, beat = 'p . . . p . . . p . . . p . . .', 'k . . . . . . . k . . . . . . .'
    up3, up5, up7 = '14! 11 9', '14! 13 11 9 8', '16! 14 13 11 9 8 7'
    s.m(T, 'c2!+0! . . .', 'k! . . .'); s.m(T, 'w0 w1 w2', beat + '|' + p4, g=.8); s.m(T, 'w0 w1 w2 w3 w2', beat + '|' + p4, g=.8); s.m(T, 'w0 w1 w2 w3 w2 w1 w0', beat + '|' + p4, g=.8)
    for lowv in ('0! 4 7 4', '0! 3 6 4'): s.m(T, up3 + '|' + lowv, beat + '|' + p4, g=.9); s.m(T, up5 + '|' + lowv, beat + '|' + p4, g=.9)
    for lowv in ('0! 4 7 4', '2! 6 4 3'): s.m(T, up7 + '|' + lowv, beat + '|' + p4, g=.95); s.m(T, '9! 11 13 14 16 14 13|' + lowv, beat + '|' + p4, g=.95)
    f3 = 'k . . k . . k . . k . . k . . k|p . p . p . p . p . p . p . p .'
    for i in range(4): s.m(T, ['14! 13 11 9 8', '13! 11 9 8 6', '12! 11 9 7 6', '11! 13 14 16 17'][i] + '|' + ['0! . 4 . 0 . 4 .', '1! . 5 . 1 . 5 .', '3! . 6 . 3 . 6 .', '4! . 6 . 4 . 7 .'][i], f3, g=1.0)
    for i in range(4): s.m(T, ['b5! b4 b3 b2 b1 b0 b2|w0 . w1 . w2 . w1 .', 'b7! b6 b5 b4 b3|w3 . w2 . w1 . w0 .', 'b0! b2 b3 b5 b7 b5 b3|0 . 4 . 7 . 4 .', 'b7! b5 b4 b3 b2|0! . 4 . 3 . 1 .'][i], f3, g=.9)
    for i in range(4): s.m(T, ['11! 12 14|0 2 4 7 4', '13! 11 9 8 6|1! 4 6', '14! 16 17 16 14 13 11|3! 2 1 0 4', '9! 8 7 6 4|0! 1 2 3 4 6 7'][i], beat + '|' + p4, g=.95)
    # 手は 3 連の 9 つ割り、足は 4 つ
    for i in range(3): s.m(T, ['14! 13 11 13! 11 9 11! 9 8 9! 8 7 8! 7 6 7! 6 4 6! 4 3 4! 3 2', '0! 2 4 2! 4 6 4! 6 7 6! 7 9 7! 9 11 9! 11 13 11! 13 14 13! 14 16', '17! 14 11 16! 13 10 15! 12 9 14! 11 8 13! 10 7 12! 9 6 11! 8 5 10! 7 4'][i], f3, g=(.8, 1.0))
    s.m(T, 'c1!+s! . . . c3!+s! . . . c4!+s! . c5!+s! . g1!+0! . . .', 'k! . . . k! . . . k! . k! . f! . . .', gf=1.05)

# ---- 5. 木と短い金属の踊り。7 拍子、足はカウベル ----
W7 = ['w0! . w1 w2 . w1 z0! . w3 w2 . w1 z1 .', 'w2! . w1 w0 . w1 z2! . w1 w0 z3 . w0 .', 'w0! w0 w1 . w2 w2 z0! . w3 . w2 z1 w1 .', 'w3! w2 w1 w0 . w1 z2! . z1! . z0! . r .']
M7 = ['11! . 9 11 . 12 14! . . 13 . 11 9 .', '8! . 9 11 . 9 13! . . 11 . 9 8 .', '7! . 9 11 . 14 16! . 14 . 13 . 11 .', '12! 11 9 . 11 9 7! . 4 . 7 . 9 .']
def dance(s):
    T = 134; s.do('style 0'); s.glob(1, coupling=.5, roomamount=.32); s.shots(4, 'feet2', 'metal', 'left', 'wide', 'over', 'right', 'front', 'row', 'side', 'top')
    for i in range(4): s.m(T, '.' if i < 2 else 'x . . . x . . . . . x . . .', O7, 3.5)
    for i in range(8): s.m(T, W7[i % 4], O7, 3.5, g=.85 if i < 4 else .95)
    for i in range(8): s.m(T, M7[i % 4] + ('' if i < 4 else '|' + ['0 . . . . . . . 4 . . . . .', '1 . . . . . . . 5 . . . . .', '2 . . . . . . . 6 . . . . .', '3 . . . . . . . 0 . . . . .'][i % 4]), O7, 3.5, g=.95)
    # 木の問いに、太鼓が答える
    for i in range(8): s.m(T, W7[i // 2 % 4] if i % 2 == 0 else ['14! 13 11 . 9 8 7! . 4 . 3 . 0! .', 's! . 16 14 . 13 s! . 11 9 . 8 7! .', '0! 0 4 4 7! 7 9 9 11! 11 13 13 14! 14', '17! 14 11 16! 13 9 14! 11 8 13! 9 7 s! s'][i // 2], O7, 3.5)
    for i in range(8): s.m(T, ['d! . d h d . e! . d . d e d .', 'd! . d d . d e! . d d . e d .'][i % 2] + '|' + ['. . s; . s! . . s; . s; . s! . .', '. s; . . s! . s; . . . s! . s; .'][i % 2] if i % 4 != 3 else ['c0!+s! 14 14 z0! 11 11 c2!+s! 9 9 z2! 7 7 s! s', 's! 17 16 s! 14 13 s! 11 9 s! 7 6 4! 0!'][i // 4], O7 if i % 4 != 3 else 'k . K k . K k . K k . K k K', 3.5)
    for i in range(4): s.m(T, M7[i], O7, 3.5, up=2)
    for i in range(3): s.m(T, M7[i], O7, 3.5)
    s.m(T, 'c1!+0! . . 0! . . c4!+0! . . . . . . .', 'k! . . k! . . f! . . . . . . .', 3.5, gf=1.0)

# ---- 6. 夜。鐘の旋律と、遠くの銅鑼 ----
def night(s):
    T = 66; s.do('style 2'); s.mallets(True, 1.5); s.do('ramp 0 roomtype 3', .8); s.glob(2, dt=.8, roomamount=.72, coupling=.75)
    s.rest(1.6); s.shots(2, 'gong', 'bell', 'top', 'right', 'far', 'bell', 'left', 'over')
    N = ['b5! . . b4 . b5 b3! .', '. . b2 . b3 . b0! .', 'b5! . . b6 . b7 b5! .', 'b4 . b3 . b2! . . .']
    s.m(T, 'g1! . . . g0 . . .|. . 0, . . . 0, .'); s.roll(['a'], 3.4, .2, .6, 7); s.m(T, 'g1 . b3 . b5! . . .')
    for i in range(4): s.m(T, N[i] + ('|0 . . . . . . .' if i % 2 == 0 else '|3 . . . 4 . . .'), g=.8)
    for i in range(4): s.m(T, ['14 . 11 . 9 . 11 .', '13 . 11 . 8 . . .', '12 . 9 . 11 . 7 .', '6 . 8 . 7! . . .'][i] + '|' + ['0 . . 4 . . 7 .', '1 . . 5 . . 8 .', '2 . . 6 . . 4 .', '3 . . 4 . . 0 .'][i], 'p, . . . p, . . .', g=.85)
    for i in range(4): s.m(T, N[i] + '|' + ['0 4 7 4 0 4 7 4', '3 6 9 6 3 6 8 6', '5 9 12 9 5 9 11 9', '4 8 11 8 4 8 6 4'][i], g=(.7, .8))
    for i in range(4): s.m(T, ['b7 . b6 . b5 . . b3', 'b4! . . b5 . . b2 .', 'b6 . b5 . b3 . . b1', 'b2! . . b3 . . b0 .'][i] + '|' + ['0 . 7 . 4 . 7 .', '1 . 8 . 5 . 8 .', '2 . 9 . 6 . 9 .', '4 . 8 . 6 . 4 .'][i], 'p, . . . p, . . .', g=.8)
    s.do('style 1', 2); s.roll(['t0', 't3'], 3.4, .12, .6); s.m(T, 'g2 . . . b7 . b5 .')
    dur = 4 * 60 / T * 2; s.view('metal'); s.roll(['c2', 'c4'], dur, .05, .85, 14); s.roll(['f'], dur, .1, .8, 3.2)
    s.m(T, '.'); s.mallets(False, 1.2); s.m(T, '.')

# ---- 7. 両足と両手の全力 ----
RUN = ['17! 16 14 13 16! 14 13 11 14! 13 11 9 13! 11 9 8 11! 9 8 7 9! 8 7 6 8! 7 6 4 7! 6 4 3', '0! 1 2 3 1! 2 3 4 2! 3 4 5 3! 4 5 6 4! 5 6 7 6! 7 8 9 8! 9 10 11 11! 12 13 14',
       '14! 14 14 14 11! 11 11 11 9! 9 9 9 7! 7 7 7 13! 13 13 13 11! 11 11 11 8! 8 8 8 6! 6 6 6', 's! s s, s 17! 16 14 13 s! s s, s 13! 11 9 8 s! s s, s 9! 8 7 6 s! s s, s 4! 3 2 0']
SIX = ['14! 11 7 14! 11 7 13! 9 6 13! 9 6 12! 9 4 12! 9 4 11! 8 3 11! 8 3', '7! 9 11 14! 11 9 8! 11 13 15! 13 11 9! 11 13 16! 13 11 11! 13 14 17! 14 13', 's! 14 13 11 9 8 s! 13 11 9 8 6 s! 11 9 8 7 4 s! 9 7 4 2 0', 'c1! 0 0 4 4 7 c3! 1 1 5 5 8 c4! 2 2 6 6 9 c2! 3 3 7 7 11']
def fire(s):
    T = 126; s.do('ramp 0 roomtype 1'); s.glob(.4, roomamount=.4, coupling=.5); s.feel = (0, 0, .0018)
    s.shots(4, 'feet', 'wide', 'over', 'right', 'metal', 'row', 'front', 'left', 'top', 'side', 'wide')
    s.m(T, 'c2!+c4! . . . . . . . . . . . . . . .', DBL, gf=1)
    for i in range(3): s.m(T, '. . . . 14! . . . . . . . 11! . 13 .' if i < 2 else '. . 14! . . 13 . 11! . . 9 . 8 . 7 .', DBL, gf=.85)
    for i in range(8): s.m(T, (A if i < 4 else B)[i % 4] + '|' + ['. . . . s! . . . . . . . s! . . .', '. . . . s! . . s; . . s; . s! . . .'][i % 2] if i not in (3, 7) else RUN[i // 4], DBL, gf=.8)
    for i in range(4): s.m(T, SIX[i], DBL, g=(.85, 1.0), gf=.8)
    for i in range(4): s.m(T, RUN[[2, 0, 3, 1][i]], DBL, gf=.8)
    # 金属と太鼓の打ち合い。間 (ま) を挟む
    for i in range(4):
        s.m(T, ['c1!+14! . . c3!+11! . . c4!+7! .', 'c5!+0! . . . c0!+4! . . .', 'c2!+13! . c4!+9! . . c1!+6! . .', 'c3!+14! . . c5!+7! . . z0! z1!'][i], ['k! . . k! . . k! .', 'k! . . . k! . . .', 'k! . k! . . k! . .', 'k! . . k! . . k! .'][i], 2, gf=1)
        s.m(T, ['17! 16 14 13 11 9 8 7', '0! 0 4 4 7! 7 11 11 14! 14 17 17', 's! s s s 13! 13 13 13 9! 9 9 9 4! 4 4 4', '14! 13 11 14 13 11 9! 8 7 9 8 7'][i], 'k K k K k K k K', 2, gf=.85)
    # 足だけが歌い、手は大きな音符だけを置く
    for i in range(4): s.m(T, ['c1!+14! . . . . . . .', '. . . . 11!+7! . . .', 'c4!+13! . . . . . . .', '. . . . s! s! s! s!'][i], ['k K k . f . k K k . f . y0 y0 y2 .', 'k K k K f . k K k K f . y2 . y0 .', 'k k K K f . y0 y0 y2 y2 f . k K k K', 'k K k K k K k K f . f . f . f .'][i], gf=1)
    G = ['d! . d d e! . d . d! d . d e! . d .', 'e! . d . d! d . d e! . d d d! . e! .']
    for i in range(8): s.m(T, G[i % 2] + '|' + ['. . s; . s! . . s; . s; . . s! . . s;', '. s; . . s! . s; . . . s; . s! . s! .'][i % 2] if i % 4 != 3 else SIX[2 + i // 4 % 2], 'k K . k . K k . k K . k k . k K' if i % 4 != 3 else DBL, gf=.85)
    for i in range(6): s.m(T, [RUN[0], SIX[1], RUN[3], SIX[0], RUN[2], RUN[1]][i], DBL, g=(.9, 1.05), gf=.85)
    s.m(T, 's s s s s s s s s s s s s s s s 7 7 7 7 7 7 7 7 4! 4 4 4 0! 0 0 0', DBL, g=(.55, 1.1), gf=(.6, 1.0))

# ---- 8. 主題が、全部の楽器で戻る ----
def returning(s):
    T = 100; s.do('style 0'); s.do('ramp 0 roomtype 2'); s.glob(.3, roomamount=.5, coupling=.62); s.feel = (0, .003, .003); s.shots(4, 'far', 'wide', 'side2', 'row', 'top')
    big = 'k . . k . . k . . k k . k . k .|. . p . . . p . . . p . . . p .'
    crash = ['c2!', 'c4!', 'c1!', 'c3!']
    for r in range(2):
        for i in range(4):
            q = A[i].split(); up = [t if t == '.' else t + '+' + str(int(t.rstrip('!')) - 7) + ('!' if '!' in t else '') for t in q]
            up[0] = crash[i] + '+' + q[0]; s.m(T, ' '.join(up), ('f!' + big[1:]) if i % 2 == 0 else big, g=1.0, gf=.95)
    for i in range(4): s.m(T, B[i] + '|' + AB[(i + 1) % 4], big, g=1.0, gf=.9)
    # 主題を半分の速さで大きく、足は倍の速さで
    slow = ['c2!+14! . . 13! . 14 . 11!', 'c4!+9! . . 11! . 8 . 7!', 'c1!+14! . . 16! . 14 . 13!', 'c3!+11! . . 9! . 8 . 7!']
    for i in range(4): s.m(T, slow[i] + '|' + '. . . . 0 0 0 0 . . 0 0 . . 4 .', DBL, g=1.0, gf=(.65, .85))
    for i in range(4): s.m(T, A[i] + '|' + AB[i], big, g=(1.0, 1.0), gf=.9, up=0)
    s.m(T, 'g0!+0! . . . . . . .', 'f! . . . . . . .', gf=1.1)

# ---- 9. 独白と終わり。遅く始めて、だんだん速く ----
def cadenza(s):
    s.do('style 2'); s.do('ramp 0 roomtype 3', .1); s.glob(1.5, dt=.1, roomamount=.62); s.shots(2, 'row', 'right', 'left', 'over', 'wide', 'metal', 'side')
    s.m(60, '. . 14! . 13 . 11! .', g=.7); s.m(62, '9 . 8 . 7! . . .', g=.7); s.m(66, '7! 9 11 14 . . 13! 11 9 8 . . 4 . 0! .', g=.8, to=72)
    s.m(72, '0! 4 7 11 14 . . . 1! 5 8 12 15 . . .', g=.85, to=80); s.m(80, '2! 6 9 13 16 13 9 6 3! 7 10 14 17 14 10 7', 'k . . . . . . . k . . . . . . .', g=.9, to=88)
    s.m(88, '4! 8 11 8 4! 8 11 8 5! 9 12 9 5! 9 12 9', O1, g=.85, to=96); s.m(96, '6! 9 13 9 6! 9 13 9 7! 11 14 11 7! 11 14 11', O1, g=(.85, 1.0), to=104)
    for i, bpm in enumerate((104, 110, 116, 122)): s.m(bpm, SIX[i], DBL, g=(.8, 1.0), gf=.75, to=bpm + 6)
    s.m(128, RUN[0], DBL, g=1.0, gf=.85); s.m(128, RUN[1], DBL, g=(.8, 1.1), gf=.9, to=112)
    s.m(100, 'c2!+14! . . c4!+11! . . c1!+9! . c3!+7! . . . c5!+4! . 0! .', 'k! . . k! . . k! . k! . . . k! . k! .', gf=1, to=80)
    s.view('end'); s.m(60, 'c2!+0! . . . . . . .', 'f!+k! . . . . . . .', gf=1.1); s.put(s.bars[-1] + .5, 'g0', 1.0); s.put(s.bars[-1] + 1.3, 'g1', .75)
    s.do('bare .8 1', -2.4)
    s.m(50, '. . b5 . b3 . b2 .', g=.75); s.m(44, 'b0! . . . . . . .', g=.7); s.put(s.bars[-1] + 2.2, 'g0', .42)

def bozzio():
    s = Bozzio(88); s.rest(.5); setup(s); s.marks = [s.t]; s.names = []
    for part in (invocation, theme, fives, layers, dance, night, fire, returning, cadenza):
        if part is not invocation: s.marks.append(s.t)
        s.names.append(part.__name__); part(s)
    s.end = s.bars[-1] + 7.5; s.ev.sort(); s.timeline = [(-1, KITS[0]), (s.marks[1] - 9, KITS[1])]
    return s
