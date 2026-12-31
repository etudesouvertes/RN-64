# 紹介動画のドラムソロ。3 人のドラマーの奏法の特徴を借りた、書き下ろしの演奏 (実在のソロや曲の採譜ではない)
# 1 小節 = 層 (手・足) の集まり。層は空白区切りの打点を、小節に均等に並べる
#   楽器の名前 + 強さ (! 強い、なし 普通、, 弱い、; ごく弱い)。+ は同時、* 前打音 1 つ、% 前打音 2 つ、= その枠で 2 打、. 休み
import random, re
A = 36
NOTE = dict(k=A, x=A+1, s=A+2, r=A+4, t4=A+5, h=A+6, t3=A+7, p=A+8, t2=A+9, o=A+10, t1=A+11, c=A+13, e=A+14, d=A+15,
            K=52, t0=53, w=68, z=72, Z=73, C=74, b=75, g=76, G=77, q=84, Q=85, M=87, **{f'u{i}': 87 + i for i in range(1, 9)})
FEET = {'k', 'K', 'p'}
VEL = {'!': .97, '': .74, ',': .5, ';': .27}
TOKEN = re.compile(r'([*%]?)([a-zA-Z]\d{0,2})([!,;]?)(=?)$')

class Solo:
    note, feet, players = NOTE, FEET, ''
    def __init__(s, seed):
        s.t, s.ev, s.cmd, s.rnd, s.bars, s.feel = 0.0, [], [], random.Random(seed), [], (0, 0, .003)
    def put(s, t, name, v, foot=False):
        push, back, jit = s.feel
        t += (back if name in ('s', 'r') and v > .8 else push if name in ('h', 'd', 'b') else 0) + s.rnd.gauss(0, jit)
        s.ev.append([max(0, t), name, min(1, max(.06, v * (1 + s.rnd.gauss(0, .045))))])
    def bar(s, bpm, beats, *layers, to=None, g=1.0):
        """to: 小節の終わりのテンポ (だんだん速く・遅く)。g: 小節の終わりに向けた強さの倍率 (始め, 終わり) か 1 つの数"""
        to = to or bpm
        g0, g1 = g if isinstance(g, tuple) else (g, g)
        def when(b): return b * 60 / (bpm + (to - bpm) * b / beats / 2) if to != bpm else b * 60 / bpm
        for text in layers:
            toks = text.split()
            for i, tok in enumerate(toks):
                b = beats * i / len(toks); at = s.t + when(b); slot = when(b + beats / len(toks)) - when(b); gain = g0 + (g1 - g0) * i / len(toks)
                if tok == '.': continue
                for one in tok.split('+'):
                    m = TOKEN.match(one); assert m and m[2] in s.note or any(w + m[2] in s.note for w in s.players), (one, text)
                    pre, name, dyn, dbl = m.groups(); v = VEL[dyn] * gain
                    if pre == '*': s.put(at - .030, name, v * .38)
                    if pre == '%': s.put(at - .085, name, v * .3); s.put(at - .043, name, v * .36)
                    s.put(at, name, v)
                    if dbl: s.put(at + slot / 2, name, v * .74)
        s.bars.append(s.t); s.t += when(beats)
    def rest(s, sec): s.t += sec
    def do(s, line, dt=0): s.cmd.append((s.t + dt, line))
    # 画面: 向き az (度。0 = 奏者の真後ろ)、高さ el (度)、距離、見る点
    def cam(s, a, b, dt=0): s.do('cam {:g} {:g} {:g} {:g} {:g} {:g}  {:g} {:g} {:g} {:g} {:g} {:g}'.format(*a, *b), dt)
    def ui(s, pad, view, dt=0): s.do(f'ui {NOTE[pad] - 36 if isinstance(pad, str) else pad} {view}', dt)

# ---- 音作り: つまみの値を dur 秒かけて動かす (0 = すぐ) ----
def kitsound(s, who, dur, dt=0):
    def pad(name, **kv):
        for k, v in kv.items(): s.do(f'ramp {dur:g} p{NOTE[name] - 35:02d}_{k} {v:g}', dt)
    def glob(**kv):
        for k, v in kv.items(): s.do(f'ramp {dur:g} {k} {v:g}', dt)
    if who == 0:    # 高く張った、短く明るい太鼓。小さな部屋
        pad('k', tune=61, decay=.55, level=2.0, bend=8); pad('r', tune=300, decay=.27, level=1.05)
        for n, t, v in (('t1', 225, 3.0), ('t2', 172, 2.5), ('t3', 128, 2.0), ('t4', 98, 1.75)): pad(n, tune=t, decay=.6, bend=2.5, level=v)
        pad('h', level=1.3); pad('p', level=1.6); pad('o', level=.75); pad('x', level=3.2)
        glob(roomamount=.5, coupling=.5)
    elif who == 1:  # 大きく深い太鼓。大きな部屋
        pad('k', tune=44, decay=1.15, level=2.2, bend=10); pad('s', tune=165, decay=.6, level=1.2, wires=.68, gate=0)
        for n, t, v in (('t1', 140, 2.2), ('t2', 104, 1.7), ('t3', 74, 1.35), ('t4', 55, 1.2)): pad(n, tune=t, decay=1.6, bend=3.5, gate=0, level=v)
        pad('h', level=1.15); pad('c', decay=9); pad('g', decay=10, level=2.2)
        glob(roomamount=.66, coupling=.62)
    else:           # 粒のそろった多点キット。ゲートリバーブを足す
        for n, t, v in (('k', 55, 2.1), ('K', 57, 1.35)): pad(n, tune=t, decay=.42, level=v, bend=9, hardness=.55)
        pad('s', tune=222, decay=.38, level=1.1, wires=.65, gate=.6)
        for n, t, v in (('t0', 214, 2.6), ('t1', 172, 2.5), ('t2', 136, 1.95), ('t3', 104, 1.6), ('t4', 78, 1.4)): pad(n, tune=t, decay=.85, bend=2.5, gate=.6, level=v)
        pad('h', level=1.0); pad('C', decay=7)
        glob(roomamount=.42, coupling=.5)

def setup(s):
    s.do('load 16 0'); s.do('load 17 11')  # B 面の先頭 2 つを、2 台目のキックと、いちばん小さいタムにする
    # 音の位置を、奏者から見た並びにそろえる
    for n, p in dict(h=-.4, p=-.4, o=-.4, c=-.45, z=-.12, C=.4, d=.5, b=.5, Z=.6, w=.12, t0=-.3, t1=-.12, t2=.12, t3=.35, t4=.5, k=.04, K=-.08, s=-.05, r=-.05, x=-.05, g=0, M=-.5, q=.5, Q=-.5).items():
        s.do(f'ramp 0 p{NOTE[n] - 35:02d}_pan {p}')
    for i in range(8): s.do(f'ramp 0 p{53 + i:02d}_pan {-.62 + .06 * i:g}')
    s.do('ramp 0 p17_level 1.9'); s.do('ramp 0 p18_level 2.1'); s.do('ramp 0 gatetype 0'); s.do('ramp 0 gatetime 0.24'); s.do('ramp 0 roomtype 0')
    s.do('ramp 0 human 0.35')  # 叩くたびに、打点と硬さを少し変える

# ==== 1 人目: コープランド風。ハイハットの細かい表情、クロススティック、スプラッシュの不意打ち、オクタバン ====
T1 = 148
OCT = ['u8 u8 u6 . u5! . u8 u6 u5 . u3! . u6 u5 u3 .', 'u1! . u3 u5 . u6! . u8 . u6 u5! . z! . u3 u1']
def cop_hats(s, i):
    H = ['h! . h, h, h . h! h, h . h! . h h, o .', 'h! h, h . h! . h h, o . h! . h, h, h! .',
         'h! . h, h; o . h! h; h, h; h! . h h, h! h,', 'h! h, h, h! h, h, h! h, h, h! h, h, h! h, z! .']
    s.bar(T1, 4, H[i % 4], *([] if i < 2 else ['. . . . . . . . k . . . . . k .']))
def cop_reggae(s, i):
    H = ['h, . h! h, . h h! . h, . h! h; h, h h! .', 'h, h; h! . h, h; h! h, o . h! . h, . z! .',
         'h, . h! h, h . h! . h, h; h! h; h . o! .', 'h . h! h, . h h! h, h . z! . h, h h! h']
    X = ['. . . . . . . . x! . . . . . . .', '. . . . . . . . x! . . x, . . . .', '. . . x, . . . . x! . . . . . x .', '. . . . . . . . x! . . . . x, . .']
    s.bar(T1, 4, H[i % 4], X[i % 4], '. . . . . . . . k! . . . . . . .' if i % 4 != 3 else '. . . . . . . . k! . . k . . k .')
def cop_drive(s, i):
    H = ['h! . h . h! . o . h! . h h, h! . h .', 'h! . h h, h! . h . z! . h . h! . o .', 'b! . b, . b! . b, b, b! . b, . b! . b .', 'b! . b, b, b! . z! . b! . b, . b! b, b .']
    s.bar(T1, 4, H[(i % 2) + (2 if i >= 4 else 0)], '. . . . r! . . r; . r; . . r! . . .' if i % 2 == 0 else '. . r; . r! . . r; . . r . r! . r; r;',
          'k! . . . k . . . k! . . . k . k .' if i % 2 == 0 else 'k! . . k k . . . k! . . . k . . .')
def cop_fill(s, i, g=1.0):
    F = ['r! r, r t1! . t1 t2! . r! r, u8! u6 u5 u3! . c!', 'u8! u8, u6 u8! u6, u5 u6! u5, u3 u5! u3, u1 r! r, r! z!',
         '*r! . u8 u6 *r! . u5 u3 *r! . u3 u1 t2! t2 t4! t4', 'r r, r, r! r, r, r! r, t1! t1 t1, t2! t2 t4! t4 t4']
    s.bar(T1, 4, F[i % 4], 'k . . . p . . k . . k . p . . k', g=g)
def cop_oct(s, i):
    s.bar(T1, 4, OCT[i % 2] if i % 4 != 3 else 'u8! u6 u5 u8! u6 u5 u6! u5 u3 u5! u3 u1 *r! . r! .', 'k . . p . . k . . . k p . . k .')
def copeland(s, long):
    s.feel = (-.005, -.002, .0032); s.do('style 0'); kitsound(s, 0, 0)
    wide = ((-18, 40, 3.7, 0, .75, .7), (6, 36, 3.2, 0, .8, .75))
    hat = ((-62, 30, 1.9, -.45, .55, .8), (-38, 34, 1.75, -.4, .6, .8))
    octo = ((38, 34, 2.1, -.6, .95, .85), (10, 40, 1.9, -.6, .95, .85))
    top = ((0, 80, 3.6, 0, .75, .6), (14, 76, 3.2, 0, .75, .6))
    low = ((52, 16, 2.7, 0, .7, .75), (30, 20, 2.5, 0, .7, .75))
    if long:
        s.cam(*hat)
        for i in range(8):
            if i == 4: s.cam(*wide)
            cop_hats(s, i)
        for i in range(12):
            if i == 0: s.ui('h', 'pads')
            if i == 4: s.cam(*low)
            if i == 8: s.cam(*top)
            cop_reggae(s, i) if i != 7 else cop_fill(s, 0)
        for i in range(8):
            if i == 0: s.cam(*wide)
            if i == 4: s.ui('b', 'pads')
            cop_drive(s, i) if i != 7 else cop_fill(s, 1)
        for i in range(8):
            if i == 0: s.cam(*octo)
            if i == 4: s.ui('u8', 'pads')
            cop_oct(s, i)
        for i in range(8):
            if i == 0: s.cam(*hat)
            if i == 4: s.cam(*top)
            if i % 4 == 3: cop_fill(s, 2 + i // 4)
            elif i < 4: cop_reggae(s, i)
            else: cop_drive(s, i)
        s.cam(*wide)
        for i in range(8):
            cop_drive(s, i) if i in (0, 2, 4) else cop_fill(s, [0, 0, 0, 2, 0, 1, 3, 1][i])
    else:
        s.cam(*hat); cop_hats(s, 0); cop_hats(s, 3)
        s.cam(*low); cop_reggae(s, 1); cop_reggae(s, 2)
        s.cam(*wide); cop_drive(s, 0); cop_drive(s, 1)
        s.cam(*octo); cop_oct(s, 0); cop_oct(s, 3); s.cam(*top); cop_drive(s, 4); cop_fill(s, 1)

# つなぎ 1: タムを打ち続ける間に、太鼓が大きく深くなり、部屋が広がる
def to_bonham(s, long):
    n = 3 if long else 1; bar = 4 * 60 / 118
    s.ui('t4', 'all'); s.do('ramp 0 roomtype 1', .05); kitsound(s, 1, n * bar * .92, .05); s.do(f'morph {n * bar:g} 1')
    for i in range(n):
        s.bar(118 - 9 * i, 4, 't4! t4, t4 t4, t4! t4, t4 t4, t2! t2 t4! t4 t2! t2 t4! t4' if i % 2 == 0 else 't4! t4 t2! t4 t4 t2! t4 t4 t2! t4 t4! t4 r! r t4! t4!', 'k . . . k . . . k . . . k . k .', g=(.7, 1.0), to=109 - 9 * i)

# ==== 2 人目: ボーナム風。重い三連のビート、手 2 つと足 1 つの三連符、素手のタム、ゴング ====
T2 = 82
def bon_beat(s, i, cym='o'):  # ハイハットは半開き (ペダルは bonham で決める)
    H = ['X! . X X! . X X! . X X! . X', 'X! . X X! . X X! . X X! X, X']
    S = ['. . . s! . . . . . s! . .', '. . s; s! . s; . . s; s! . .', '. . . s! . . . s; . s! . s;', '. . s; s! . . . . . s! . s']
    K = ['k! . k . . k k! . k . . k', 'k! . k . k k . . k! . . k', 'k! k k . . k . . k! . k k', 'k! . . . k k k! . k . . .']
    s.bar(T2, 4, H[i % 2].replace('X', cym), S[i % 4], K[i % 4])
def bon_call(s, i):  # スネアの問い、タムと足の答え
    P = ['*s! . s, s! s, s . . t2! t2 t4! k', '*s! . . t3! t4 k t3! t4 k s! . k', 's! s, s s! s, s t2! t2 t2 t3! t3 t4', '*t4! . k *t4! . k *t3! t4 k t3! t4 k']
    s.bar(T2, 4, P[i % 4], 'k . . . . . p . . p . .' if i % 4 == 0 else '. . . p . . . . . p . .' if i % 4 == 2 else 'k . . . . . . . . . . .')
def bon_trip(s, i, bpm, to=None, g=1.0):  # 手・手・足の速い三連符 (1 拍に 2 組)
    P = ['s! t2 k s! t2 k t3! t4 k t3! t4 k s! t2 k s! t2 k t3! t4 k t3! t4 k',
         's! s k t2! t2 k t3! t3 k t4! t4 k t4! t3 k t2! s k t2! t3 k t4! t4 k',
         't4! t4 k t4! t4 k t4! t4 k s! s k t4! t4 k t4! t4 k s! t2 k t3! t4 k',
         'c! t2 k t3! t4 k t3! t4 k t3! t4 k d! t2 k t3! t4 k t3! t4 k t3! t4 k']
    s.bar(bpm, 4, P[i % 4], '. . p . . p . . p . . p' if i % 4 == 0 else '.', to=to, g=g)
def bon_hands(s, i):  # 素手: 響き線を外したスネアとタム、足のハイハット
    P = ['t4! . t2, t2 . s, t4 . t2, s t2, .', 't4 t2, s, t4 t2, s, t3 t2, t2 s! . s,', 't4! . t4, t2 t2, t2, s! . s, t2 t3 t4',
         's, s, t2 t2, t2, t3 t3, t3, t4! t4, t4 t4', 't4! . t2 . t2, t2 . s . s, t2 t3', 't3 t3, t2 t3 t3, t2 s! t2, t3 t4! . .']
    s.bar(96, 4, P[i % 6], '. . . p . . . . . p . .' if i % 2 == 0 else 'k . . p . k . . . p . .', g=.95)
def bon_roll(s, bpm, to, g):
    s.bar(bpm, 4, 's s, s s, s s, s s, s s, s s, t2 t2, t2 t2, t2 t2, t3 t3, t3 t3, t4 t4,', 'k . . p . . k . . p . .', to=to, g=g)
def bon_end(s):
    s.bar(76, 4, 'c!+t4! t4 t4 t4! t4 t4 t4! t4 t4 t4! t4 t4', 'k! . . k! . . k! . . k! . k'); s.bar(76, 4, 'd!+s! . . *t2! . . *t3! . . *t4! . .', 'k! . k . . k . . k k k k', to=60)
    s.bar(60, 2, 'c!+d! . . .', 'k! . . .')
def bonham(s, long):
    s.feel = (0, .011, .0055); s.do('style 1'); s.do('pedal 0.1 0.6')
    wide = ((14, 30, 4.0, .05, .9, .7), (-8, 34, 3.5, .05, .9, .7))
    snare = ((-34, 44, 1.9, 0, .55, .65), (-14, 46, 2.0, .1, .6, .65))
    floor = ((64, 26, 2.2, .5, .5, .6), (42, 30, 2.1, .4, .55, .6))
    top = ((-10, 82, 3.5, .15, .7, .5), (4, 74, 3.2, .15, .7, .5))
    low = ((-48, 14, 2.9, .1, .75, .7), (-28, 18, 2.6, .1, .8, .7))
    if long:
        s.cam(*wide)
        for i in range(4): bon_beat(s, i)
        s.cam(*snare)
        for i in range(4): bon_call(s, i)
        s.cam(*low); bon_beat(s, 1, 'd'); bon_beat(s, 2, 'd')
        s.cam(*floor); bon_trip(s, 0, T2); bon_trip(s, 1, T2)
        s.ui('t4', 'pads')
        for i in (2, 3): bon_trip(s, i, T2)
        # 素手の場面へ: 叩くものを柔らかく、響き線を外す。つまみが動くのを見せる
        s.ui('s', 'knobs'); s.do('bare 1.2 1')
        for n in ('t2', 't3', 't4', 's'): s.do(f'ramp 1.2 p{NOTE[n] - 35:02d}_hardness 0.16'); s.do(f'ramp 1.2 p{NOTE[n] - 35:02d}_level {dict(t2=2.6, t3=2.1, t4=1.9, s=2.0)[n]}')
        s.do('ramp 1.2 p03_wires 0')
        for i in range(10):
            if i == 1: s.cam(*top)
            if i == 6: s.cam(*floor)
            bon_hands(s, i)
        s.do('bare 1 0')
        for n, h, l in (('t2', .5, 1.7), ('t3', .48, 1.35), ('t4', .45, 1.2), ('s', .72, 1.2)): s.do(f'ramp 1.5 p{NOTE[n] - 35:02d}_hardness {h}'); s.do(f'ramp 1.5 p{NOTE[n] - 35:02d}_level {l}')
        s.do('ramp 1.5 p03_wires 0.68')
        s.cam(*snare); bon_roll(s, 80, 86, (.35, .8)); bon_roll(s, 86, 92, (.6, 1.0))
        s.cam(*wide)
        for i in range(4): bon_trip(s, [0, 2, 1, 3][i], 90 + 3 * i, 93 + 3 * i)
        s.cam(*low); bon_trip(s, 3, 100, 104); bon_trip(s, 2, 104, 106)
        s.cam((0, 34, 4.4, .05, 1.0, .75), (0, 26, 3.6, 0, 1.3, .95))
    else:
        s.cam(*wide); bon_beat(s, 0); s.cam(*snare); bon_call(s, 0); bon_call(s, 1)
        s.cam(*floor); bon_trip(s, 0, 86); s.cam(*low); bon_trip(s, 3, 92, 98)
        s.cam((0, 34, 4.4, .05, 1.0, .75), (0, 26, 3.8, 0, 1.3, .95))
    if long: bon_end(s)
    else: s.bar(76, 4, 'c!+d! . . *t2! . . *t3! . . *t4! t4 t4', 'k! . . k . . k . . k! k k', to=66)

# つなぎ 2: ゴングが教会に響き、輪の中から多点キットが立ち上がる
def to_phillips(s, long):
    n = 4.6 if long else 1.9
    if long: s.do('ramp 0 roomtype 3', -.35); s.do('ramp 0.3 roomamount 0.72', -.3)
    s.do(f'morph {n * .9:g} 2', n * .25)
    s.put(s.t, 'g', 1.0); s.put(s.t + .012, 'c', .6)
    if long:
        for i in range(26): s.put(s.t + 1.5 + i * .11, 'M', .1 + .022 * i)
    s.rest(n); s.do('ramp 0 roomtype 0'); kitsound(s, 2, .25, -.1)

# ==== 3 人目: フィリップス風。両足の 16 分、7 拍子、多点タムの旋律、オクタバンとゴングバス ====
T3 = 126
FOOT7 = 'k K . k . K k . k K . k K .'
def phi_seven(s, i):
    H = ['b! . b, b . b, b! . b, . b! . b, .', 'b! . b, b . b, b! . b, b . b! . b', 'h! h, h, h! h, h, h! h, h! h, h, h! h, h,', 'b! . w! . b, b, b! . w! . b! . b .']
    L = ['. . s; . s! . . s; . . . . s! .', '. s; . . s! . . s; . . s; . s! .', '. . . . s! . . . . . . . s! .', '. . . s; s! . . . . s; . . s! .']
    s.bar(T3, 3.5, H[i % 4], L[i % 4], FOOT7)
MOT = ['t0! . t1 t2! . t0 . t1! . t3 . t4! . . t3 .', 't0! . t1 t2! . t0 . t1! . u8 u6 u5! . . u3 .',
       't2! . t1 t0! . t2 . t3! . t4 . q! . . . .', 'u8! . u6 u5! . u8 . u6! . t0 t1 t2! t3 t3 t4! t4']
def phi_melody(s, i, g=1.0):  # 両足 16 分の上で、8 つのタムとオクタバンが旋律を歌う
    s.bar(T3, 4, MOT[i % 4], 'k K k K k K k K k K k K k K k K' if i >= 4 else 'k . k K . K k . k . k K . K k K', g=g)
def phi_groove(s, i):
    H = ['h! . h, h h! . h, . h! h, h . h! . o .', 'h! . h, h h! . Z! . h! h, h . h! . h, .', 'd! . d, d d! . b! . d! . d, d d! . b! .', 'd! . d, d b! . d . Z! . . . b! . C! .']
    s.bar(T3, 4, H[i % 4], '. . s; . s! . . s; . s; . . s! . . s;' if i % 2 == 0 else '. s; . . s! . . . . . s; . s! . s; .',
          'k K . k . . k K . k K . . . k K' if i % 2 == 0 else 'k . k K . . k . k K . k . . k K')
FILL = ['t0! t0 t0 t0 t1! t1 t1 t1 t2! t2 t2 t2 t3! t3 t4! t4', 's! s t0! t1 t2 t3! t4 s! s t0! t1 t2 t3! t4 q! .',
        'u8! u7 u6 u5 u4! u3 u2 u1 t0! t1 t2 t3 t4! t4 q! q', 's! s, s s, t0! t0 t1! t1 t2! t2 t3! t3 t4! t4 q! q']
def phi_stab(s, i, fill):  # 全員の合いの手のような打撃と、間を埋める速い打ち込み
    hit = ['C!+s! . . C!+s! . . . .', 'Z!+s! . . . . . . .', 'c!+s! . C!+s! . . . . .', 'c!+s! . . C!+s! . . Z!+s! .']
    kick = ['k! . . K! . . . .', 'k! . . . . . . .', 'k! . K! . . . . .', 'k! . . K! . . k! .']
    s.bar(T3, 2, hit[i % 4], kick[i % 4])
    s.bar(T3, 2, fill, ' '.join('kK'[j % 2] for j in range(8)))
STAB = ['s! s t0! t0 t1! t1 t2! t2', 't0! t0 t0 t1! t1 t1 t2! t2 t2 t4! t4 t4', 'u8! u6 u5 u3 t0! t1 t2 t3', 's! s s s t0! t0 t0 t0 t2! t2 t2 t2 t4! t4 t4 t4',
        't4! t3 t2 t1 t0! t1 t2 t3', 'u8! u8 u7 u7 u6! u6 u5 u5 u4! u4 u3 u3 u2! u2 u1 u1', 't0! t1 t2 t0! t1 t2 t2! t3 t4 t2! t3 t4', 't0! t0 t0 t0 t1! t1 t1 t1 t3! t3 t3 t3 t4! t4 q! q']
def phi_end(s, long):
    s.bar(T3, 4, 's! s s s s s s s t0! t0 t0 t0 t0 t0 t0 t0 t1! t1 t1 t1 t2! t2 t2 t2 t3! t3 t3 t3 t4! t4 t4 t4', 'k K k K k K k K k K k K k K k K', g=(.8, 1.0))
    if long:
        s.bar(T3, 4, 'u8! u8 u7 u7 u6! u6 u5 u5 u4! u4 u3 u3 u2! u2 u1 u1 t0! t0 t1 t1 t2! t2 t3 t3 t4! t4 t4 t4 q! q q q', 'k K k K k K k K k K k K k K k K')
        s.bar(T3, 4, 'c!+C! . . Z!+C! . . c!+s! . t0! t1 t2 t3 t4! t4 q! q', 'k! . . K! . . k! . k K k K k K k K', to=112)
    s.bar(100, 4, 'c!+C! . . . . . . .', 'k!+K! . . . . . . .'); s.put(s.bars[-1] + .6, 'g', .85); s.put(s.bars[-1] + .6, 'q', .8)
def phillips(s, long):
    s.feel = (0, 0, .0018); s.do('style 2'); s.do('pedal 0.1 0')
    wide = ((0, 34, 4.3, 0, .75, .75), (-14, 40, 3.7, 0, .75, .75))
    toms = ((30, 40, 2.5, .1, .8, .8), (6, 46, 2.3, .15, .75, .8))
    feet = ((-20, 9, 2.9, 0, .95, .45), (12, 13, 2.7, 0, .95, .45))
    left = ((46, 32, 2.5, -.6, .75, .85), (24, 38, 2.2, -.6, .8, .85))
    right = ((-52, 30, 2.7, .55, .5, .8), (-30, 36, 2.5, .5, .55, .8))
    top = ((0, 84, 4.3, 0, .6, .5), (-16, 78, 3.9, 0, .6, .5))
    if long:
        s.cam(*feet)
        for i in range(12):
            if i == 4: s.ui('b', 'pads')
            if i == 8: s.cam(*wide)
            phi_seven(s, i)
        for i in range(8):
            if i == 0: s.cam(*right)
            if i == 4: s.cam(*wide)
            phi_groove(s, i) if i % 4 != 3 else s.bar(T3, 4, FILL[i // 4], 'k K . k . . k K . k K . k K k K')
        for i in range(12):
            if i == 0: s.cam(*toms)
            if i == 4: s.ui('t0', 'pads')
            if i == 8: s.cam(*left)
            phi_melody(s, i)
        for i in range(8):
            if i == 0: s.cam(*top)
            if i == 4: s.ui('t2', 'all')
            phi_stab(s, i, STAB[i])
        s.cam(*toms)
        for i in range(4): s.bar(T3, 4, FILL[[0, 2, 1, 3][i]], 'k K k K k K k K k K k K k K k K')
        s.cam(*wide)
        for i in range(4): phi_groove(s, 2 + i % 2) if i != 3 else s.bar(T3, 4, FILL[2], 'k K k K k K k K k K k K k K k K')
        s.cam((20, 44, 3.2, 0, .75, .75), (-10, 36, 3.9, 0, .8, .75))
        phi_end(s, True)
    else:
        s.cam(*feet); phi_seven(s, 0); phi_seven(s, 1)
        s.cam(*toms); phi_melody(s, 4); phi_melody(s, 5)
        s.ui('t2', 'pads'); phi_stab(s, 0, STAB[1]); s.cam(*left); phi_stab(s, 3, STAB[5])
        s.cam(*wide); phi_end(s, False)

def solo(long):
    s = Solo(64 if long else 65)
    s.rest(.35 if long else .25); setup(s)
    marks = [s.t]
    copeland(s, long); marks.append(s.t); to_bonham(s, long); bonham(s, long); marks.append(s.t); to_phillips(s, long); phillips(s, long)
    s.end = s.bars[-1] + (5.6 if long else 4.6)
    s.ev.sort(); s.marks = marks
    return s
