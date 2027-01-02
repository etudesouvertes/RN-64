# 2 台のドラムセットのデュオ (約 10 分)。フィル・コリンズとチェスター・トンプソンの奏法の特徴を借りた、書き下ろしの演奏
# (実在のデュオや曲の採譜ではない)。1 台の RN-64 の面 A・B を 1 人目 (P)、面 C・D を 2 人目 (C) が叩くので、2 人の太鼓も互いに共鳴する
# 記号は promo_solo.py と同じ。1 人分は「層 | 層 | 層」と書く
import bisect, math, random
from promo_solo import Solo
# P: 左利きの並び。片面のコンサートタム 6 つ (t1 高い〜t6 低い)。C: 右利き。ツーバスと、両面の深いタム 5 つ、ゴングバス
# e スティックどうし、m 椅子の座面、n 椅子の縁、b ライドのカップ
PADS = dict(P=dict(k=0, x=1, s=2, e=3, t1=11, t2=9, t3=7, t4=5, t5=4, t6=12, h=6, p=8, o=10, c=13, d=15, z=16, Z=17, C=18, m=19, n=20, b=21),
            C=dict(k=32, x=33, s=34, e=35, K=36, t1=44, t2=43, t3=41, t4=39, t5=37, h=38, p=40, o=42, c=45, b=46, d=47, q=48, C=49, Z=50, z=51, m=52, n=53))
SOURCE = dict(k=0, K=0, x=1, s=2, e=29, t1=11, t2=9, t3=7, t4=5, t5=5, t6=5, h=6, p=8, o=10, c=13, d=15, z=36, Z=37, C=38, b=39, m=17, n=1, q=48)  # 元にする同梱の音
NAMES = {w + n: 36 + i for w in PADS for n, i in PADS[w].items()}
TOMS = dict(P=['t1', 't2', 't3', 't4', 't5', 't6'], C=['t1', 't2', 't3', 't4', 't5'])
# つまみの基本: 名前 -> (Tune, Decay, Level)
TUNE = dict(P=dict(t1=(248, .42, 3.38), t2=(202, .46, 3.12), t3=(163, .5, 2.75), t4=(131, .55, 2.44), t5=(104, .62, 2.19), t6=(82, .7, 2.00)),
            C=dict(t1=(184, .8, 2.75), t2=(147, .95, 2.25), t3=(116, 1.1, 1.88), t4=(88, 1.3, 1.62), t5=(66, 1.5, 1.50)))

class Duet(Solo):
    note, feet, players = NAMES, {'Pk', 'Pp', 'Ck', 'CK', 'Cp'}, 'PC'
    panel = True  # False なら、パネルの場面を、その楽器を叩く奏者の映像に替える
    def __init__(s, seed):
        super().__init__(seed); s.who = 'P'; s.queue = []; s.every = 4; s.count = 0; s.flip = {}; s.grid = (0, 110)
    def put(s, t, name, v, foot=False):
        # 人ごとの癖: P は小太鼓と裏の 16 分・3 連の 3 つ目が少し後ろ、C は刻みが少し前
        s.feel = (-.003, .002, .0036) if s.who == 'P' else (0, 0, .0028)
        at = (t - s.grid[0]) * s.grid[1] / 60 % 1; near = lambda x: abs(at - x) < .02
        own = dict(P=(.006, .007, .004), C=(-.002, -.004, -.003))[s.who]
        t += own[0] if near(.25) or near(.75) else own[1] if near(2 / 3) else 0
        t += own[2] if name in ('s', 'h', 'd', 'b') else 0
        super().put(t, s.who + name, v)
    def b(s, bpm, P='', C='', beats=4, to=None, g=1.0, gc=None):
        if s.queue and s.count % s.every == 0: s.view(s.queue.pop(0))
        s.count += 1; t0 = s.t; s.grid = (t0, bpm)
        s.who = 'P'; s.bar(bpm, beats, *[q for q in P.split('|') if q.strip()], to=to, g=g); s.bars.pop(); s.t = t0
        s.who = 'C'; s.bar(bpm, beats, *[q for q in C.split('|') if q.strip()], to=to, g=g if gc is None else gc)
    def shots(s, every, *names): s.every, s.count, s.queue = every, 0, list(names)
    def view(s, name):
        if name[:2] == 'ui' and not s.panel: n = name[3:].split('/')[0]; name = 'back' if n == 'b' else name[2] + ('low' if n == 'k' else 'toms')
        if name[:2] == 'ui': s.ui(NAMES[name[2:].split('/')[0]] - 36, (name + '/pads').split('/')[1]); return
        a, b = VIEWS[name]; s.flip[name] = not s.flip.get(name, False)
        s.cam(*((a, b) if s.flip[name] else (b, a)))
    def knob(s, dur, who, name, dt=0, **kv):
        for k, v in kv.items(): s.do(f'ramp {dur:g} p{PADS[who][name] + 1:02d}_{k} {v:g}', dt)
    def glob(s, dur, dt=0, **kv):
        for k, v in kv.items(): s.do(f'ramp {dur:g} {k} {v:g}', dt)

# 向き・高さ・距離・見る点。奏者の真後ろが 0 度
VIEWS = dict(
    stools=((-14, 34, 2.7, 0, .5, .75), (12, 28, 2.3, 0, .5, .75)), stoolP=((52, 30, 1.7, -.3, .5, .68), (34, 38, 1.6, -.3, .5, .68)), stoolC=((-52, 30, 1.7, .3, .5, .68), (-34, 38, 1.6, .3, .5, .68)),
    stooltop=((0, 82, 2.4, 0, .5, .6), (24, 72, 2.1, 0, .5, .6)), rise=((-26, 30, 3.6, .2, .6, .6), (4, 38, 4.9, .1, .8, .6)),
    wide=((-10, 32, 4.9, 0, .85, .65), (8, 38, 4.5, 0, .85, .65)), far=((14, 22, 5.6, 0, .85, .65), (-12, 30, 5.0, 0, .9, .7)), top=((0, 80, 5.0, 0, .75, .5), (-18, 74, 4.6, 0, .75, .5)),
    P=((-22, 36, 3.3, -1.27, .8, .72), (6, 42, 3.0, -1.22, .8, .72)), C=((22, 36, 3.4, 1.32, .8, .72), (-4, 42, 3.1, 1.27, .8, .72)),
    Ptoms=((34, 42, 2.3, -1.32, .85, .85), (12, 48, 2.1, -1.22, .85, .85)), Ctoms=((-30, 42, 2.4, 1.42, .8, .8), (-8, 48, 2.2, 1.37, .8, .8)),
    Plow=((-52, 14, 3.0, -1.22, .8, .7), (-34, 20, 2.8, -1.22, .8, .7)), Clow=((50, 14, 3.1, 1.32, .8, .7), (32, 20, 2.8, 1.32, .8, .7)),
    across=((66, 18, 4.4, -.3, .8, .75), (50, 24, 4.1, -.2, .8, .75)), back=((-66, 18, 4.4, .3, .8, .75), (-50, 24, 4.1, .2, .8, .75)), mid=((-20, 26, 3.7, 0, 1.0, .8), (20, 30, 3.5, 0, 1.0, .8)),
    end=((0, 30, 5.7, 0, .9, .7), (0, 22, 4.4, 0, 1.0, .75)))

def setup(s):
    for w in PADS:
        for n, i in PADS[w].items():
            if SOURCE[n] != i: s.do(f'load {i} {SOURCE[n]}')
    pan = dict(k=.0, K=.05, x=0, s=-.02, e=0, m=0, n=.05, h=-.3, o=-.3, p=-.3, c=-.28, z=-.05, C=.25, Z=.36, d=.32, b=.32, t1=-.16, t2=-.02, t3=.12, t4=.24, t5=.32, t6=.38, q=.42)
    for w, sign, mid in (('P', -1, -.42), ('C', 1, .42)):
        for n in PADS[w]: s.knob(0, w, n, pan=mid + sign * pan[n], room=.55 if w == 'P' else .85)
        for n in TOMS[w]:
            t, d, l = TUNE[w][n]; s.knob(0, w, n, tune=t, decay=d, level=l, bend=2.2 if w == 'P' else 3, hardness=.6 if w == 'P' else .5, tube=.12 if w == 'P' else 0)
        s.knob(0, w, 'm', tune=150 if w == 'P' else 118, decay=.11, tone=.3, hardness=.42, level=3.5, room=.35); s.knob(0, w, 'n', tune=520 if w == 'P' else 430, decay=.06, level=3.2, room=.35)
        s.knob(0, w, 'e', tune=1900 if w == 'P' else 1620, decay=.07, level=3.8, room=.5); s.knob(0, w, 'x', level=2.8); s.knob(0, w, 'h', level=1.15); s.knob(0, w, 'p', level=1.5); s.knob(0, w, 'z', level=.9)
    s.knob(0, 'P', 'k', tune=57, decay=.5, level=2.8); s.knob(0, 'P', 's', tune=184, decay=.4, level=1.2, wires=.66)
    for n in ('k', 'K'): s.knob(0, 'C', n, tune=49 if n == 'k' else 51, decay=.6, level=1.7 if n == 'k' else 1.35, bend=9, hardness=.5)
    s.knob(0, 'C', 's', tune=226, decay=.42, level=1.1, wires=.62); s.knob(0, 'C', 'q', level=1.2)
    for i in (38, 40, 42): s.do(f'choke {i} 2')  # 2 人のハイハットは別々に止まる
    s.glob(0, roomtype=1, roomamount=.32, gatetype=0, gatetime=.26, coupling=.5, link=.45, human=.35)  # human: 叩くたびに、打点と硬さを少し変える

def gated(s, on, dur=.2, amount=.62):
    for n in TOMS['P'] + ['s']: s.knob(dur, 'P', n, gate=amount if on else 0)

# ---- 1. 2 つの椅子。向かい合い、スティックと椅子だけで話す ----
def stools(s):
    T = 110
    s.do('style 2'); s.view('stools'); s.shots(4, 'stoolP', 'stooltop', 'stoolC', 'stools', 'stooltop', 'stoolP', 'stools')
    # スティックで問いと答え
    for p, c in (('e! . . e . . e! . . . . . . . . .', '. . . . . . . . e! . . e . . e! .'), ('e! . . e . . e! . . e . e! . . . .', '. . . . . . . . . . . . e! . e e!'),
                 ('m! . . m . . m! . . n . n! . . . .', '. . . . . . . . . . . . m! . m m!'), ('m! . . m . . m! . . . . . n! . n .', 'm! . . m . . m! . . . . . n! . n .')): s.b(T, p, c)
    call = ['m! . m, m . m! . n m! . . . . . . .', 'm! m, m n! . m, m . m! . n! . . . . .', '*m! . . m! . . m n! . n m! . . . . .', 'm! m m, n! n n, m! m m, n! . . . . . .']
    answ = ['. . . . . . . . . . m! . m n! . m!', '. . . . . . . . . . . m! m n! m m!', '. . . . . . . . . . . m! . *m! . n!', '. . . . . . . . . . m! m n! m n! n!']
    for i in range(4): s.b(T, call[i], answ[i])
    # 1 人が脈を刻み、もう 1 人が言葉をのせる。途中で入れ替わる
    pulse = 'm! m, m, m m! m, m, m m! m, m, m m! m, m, m'
    talk = ['n! . . n . . n! . . . m! . n . . .', '. . n! . n . m! . . n . n! . . m! .', 'n! n . m! . n . . n! n . m! . m! . .', 'n! n n, m! n n, n! n n, m! n n, n! . m! .']
    for i in range(4): s.b(T, talk[i], pulse, g=(1, 1), gc=.78)
    for i in range(4): s.b(T, pulse, talk[(i + 2) % 4], g=.78, gc=1)
    # 半小節、1 拍と、だんだん短くなるやりとり
    s.b(T, 'm! m n! . m n! m . . . . . . . . .', '. . . . . . . . m! m n! . m n! m .'); s.b(T, 'n! n, n n! n, n m! . . . . . . . . .', '. . . . . . . . n! n, n n! n, n m! .')
    s.b(T, 'm! m n n . . . . n! n m m . . . .', '. . . . m! m n n . . . . n! n m m'); s.b(T, 'e! . e e . . . . e! e . . e! e . .', '. . . . e! . e e . . e! e . . e! e')
    # 2 人で同じ形を。これが曲の主題になり、最後にもう一度、全力で戻ってくる
    U = ['m! . m m! . m m! . m! . n! . m n! . .', 'm! . m m! . m m! . n! n m! n n m! . .']
    for i in range(3): s.b(T, U[i % 2], U[i % 2], g=(.7, .8) if i < 2 else (.8, 1.0))
    s.b(T, 'm! m, m m! m, m m! m, n! n, n n! n, n n! n', 'm! m, m m! m, m m! m, n! n, n n! n, n n! n', g=(.8, 1.05))
U1 = 't4! . t4 t4! . t4 t4! . t3! . t1! . t3 t1! . .|k! . . k . . k! . k . . . k . . .'   # 主題 (太鼓版)
U2 = 't4! . t4 t4! . t4 t4! . s! s t3! t1 t1 s! . .|k! . . k . . k! . k . . k . k . .'
U3 = 't2! . t2 t4! . t4 t2! . t2! . t4! . t4 t5! . .|k! . . k . . k! . k . . . k . . .'
U4 = 't1! t1, t1 t2! t2, t2 t3! t3, t4! t4, t4 t5! t5, t5 s! s|k! . . k . . k . k! . . k . . k! .'

# ---- 2. 2 台のセットが順に立ち上がる ----
def to_kits(s):
    T = 110; ost = 'm! . m, m m! . m, m m! . m, m n! . n m'
    s.shots(4, 'rise', 'C', 'far', 'wide'); s.do('morph 3.6 1', .1); s.glob(4, roomamount=.5); s.do('style 0', .2)
    s.b(T, ost, ''); s.b(T, ost, '. . . . . . . . . . . . . . . .|k . . . . . . . k . . . . . . .')
    G = ['h . h, h h . h, h h . h, h h . o .|. . . . s! . . s; . s; . . s! . . s;|k! . . k . . k . . . k! . . . k .', 'h . h, h h . h, h h . h, h h . h, h|. . s; . s! . . s; . . s; . s! . s; .|k! . . k . . k . . . k! . . K k K']
    for i in range(6): s.b(T, ost if i < 5 else 'm! m m m n! n n n m! . m! . n! . . .', G[i % 2], g=(1, .9))
    s.do('morph 3.8 2'); s.glob(2, dt=1, coupling=.55)
    s.b(T, '', G[0]); s.b(T, '', G[1])
    s.b(T, '. . . . . . . . . . . . . . . .|. . . . . . . . k . . . k . k .', G[0]); gated(s, True); s.b(T, 't6 t6 t5 t5 t4 t4 t3 t3 t2! t2 t1! t1 s! s s! s!|k . . . k . . . k . . . k . k .', G[1], g=(.55, 1.1))

# ---- 3. 太鼓だけの大きなユニゾン。ずらして追いかけ、重ねて歌わせる ----
def tribal(s):
    T = 112; s.shots(4, 'wide', 'uiPt1', 'mid', 'Ctoms', 'top', 'uiCt3', 'across', 'wide')
    for i in range(8): s.b(T, [U1, U1, U3.replace('t5', 't6'), U2][i % 4], [U1.replace('t1', 't2'), U3, U3, U2][i % 4], g=(.86, .92) if i < 4 else (.95, 1.0))
    # 追いかけっこ: 同じ旋律を半小節あとから
    can = ['t1! . t1 t2! . t3 t3! . . . t4! . t3 t2! . .', 't1! t2 t3 t1! t2 t3 t4! . . . t5! . t4 t3! . .']
    low = ['. . . . . . . . t1! . t1 t2! . t3 t3! .', 't4! . t3 t2! . . . . t1! t2 t3 t1! t2 t3 t4! .']
    for i in range(4): s.b(T, can[i % 2] + '|k! . . . k . . . k! . . . k . . .', low[i % 2] + '|k! . . . K . . . k! . . . K . . .')
    # C が低い歩みを続け、P が高いタムで歌う
    bed = 't5! . t4, t5 . t4 t5! . t4, . t5! . t4 . t5 t4,|k! . . . . . k . k! . . . . . k .|. . . . p . . . . . . . p . . .'
    song = ['t1! . . . t3 . t2! . . . . t1 . t3! . .', '. . t4! . t3 . t2 . t1! . . . . . . .', 't1! . t2 . t3! . t1 . t2! . t4 . t5! . . .', '. . t6! . . t4 . . t3! . t2 . t1! t1 t1 .',
            't1! t1 . t2 t2! . t3 . t1! t1 . t2 t4! . . .', 't6! . . t5 . . t4! . . t3 . . t2! . t1 .', 't1! t2 t3 . t2! t3 t4 . t3! t4 t5 . t4! t5 t6 .', 't6! t5 t4 t3 t2! t1 t6 t5 t4! t3 t2 t1 s! s s! s']
    for i in range(8): s.b(T, song[i] + '|k . . . . . . . k . . . . . . .', bed, gc=.82)
    for i in range(6): s.b(T, [U1, U2][i % 2], [U1, U2][i % 2])
    s.b(T, U4, U4); s.b(T, 'c!+t6! . . c! . . c!+t6! . . . . . . . . .|k! . . k! . . k! . . . . . . . . .', 'c!+t5! . . C! . . c!+t5! . . . . . e! . e! .|k! . . k! . . k! . . . . . . . . .')

# ---- 4. かけ合い。4 小節、2 小節、1 小節、半小節 ----
KEEP = ['h . h, . h . h, . h . h, . h . h, .|. . . . s . . . . . . . s . . .|k . . . . . k . k . . . . . k .', 'h . h, . h . h, . h . h, . h . o, .|. . . . s . . s; . . s; . s . . .|k . . . . . k . . . k . . . . .']
PF = ['t1! . . t1 t2! . . t2 t3! . . . s! . . .|k . . . k . . . k . . . k . k .', 's! . t4! t4 . s! . t5! t5 . s! . t6! t6 . .|k . . . . k . . . . k . . . k .',
      't1! t2 t3 t4 . . s! . t1! t2 t3 t4 . . s! .|k . . . k! . . k . . . . k! . . k', '*s! . . *s! . . t6! . t5! . t4! . t3! . t1! .|k . . k . . k . k . k . k . k .',
      't6! . t6 . t4! . t3 . t6! . t6 . t2! . t1 .|. k . k . k . k . k . k . k . k', 's! s s, s t1! t1 t1, t1 t3! t3 t3, t3 t6! t6 t6, t6|k . . . k . . . k . . . k . . .',
      'c! . t3! t3 t5 . c! . t2! t2 t4 . c! . s! .|k! . . . . k k! . . . . k k! . k .', 't1! t1 t2 t2 t3! t3 t4 t4 t5! t5 t6 t6 s! s s s!|k . . k . . k . . k . . k . k .']
CF = ['s! s, s, s! s, s, s! s, s! s, s, s! t2! t2 t4! t4|k . . . k . . . k . . . k K k K', 't1! t1 . . t2! t2 . . t3! t3 . . t5! t5 . .|. . k K . . k K . . k K . . k K',
      's; s; s! s; s; s! s; s; s! s; t1 t2! t3 t4! t5 t5!|k . . K . . k . . K . . k K k K', 'd! . b t2 . d! . b t4 . d! . b t5 t5 .|k . . . k . K . . k . . K . k K',
      't2!= t2= t3! t3 t4!= t4= t5! t5 s!= s= t1! t2 t3! t4 t5! .|k . . . k . . . k . . . k . . .', 's! . . t1! t1 . t3! . . t4! t4 . t5! . q! .|k K k . . K k K k . . K k K k K',
      'C! . s; s! . s; Z! . s; s! . s; C! . t4! t5|k! K k . K k k! K k . K k k! K k K', 's! s t1! t1 s! s t2! t2 s! s t3! t3 s! s t4! t5|k K k K k K k K k K k K k K k K']
def trades(s):
    T = 116; s.do('style 1'); s.shots(4, 'far', 'P', 'C', 'Plow', 'uiCk')
    for i in range(4): s.b(T, KEEP[i % 2].replace('s ', 's! ', 1), 'd . b, d . d b! . d . b, d . d b! .|. . s; . s! . . s; . s; . . s! . . s;|k! . . K . . k . k . . K . . k K')
    fp = lambda i, g=1.0, c=0: s.b(T, PF[i], KEEP[c], g=g, gc=.72)
    fc = lambda i, g=1.0, c=0: s.b(T, KEEP[c], CF[i], g=.72, gc=g)
    for i in range(4): fp([0, 1, 0, 3][i] if i != 2 else 2, c=i % 2)
    for i in range(4): fc([0, 2, 1, 3][i], c=i % 2)
    for i in range(4): fp([4, 1, 6, 5][i], c=i % 2)
    for i in range(4): fc([5, 6, 7, 4][i], c=i % 2)
    s.shots(2, 'Ptoms', 'Ctoms', 'mid', 'across'); fp(6); fp(7); fc(6); fc(4); fp(2); fp(3); fc(1); fc(7)
    s.shots(1, 'P', 'C', 'Ptoms', 'Ctoms', 'Plow', 'Clow', 'wide', 'wide')
    fp(7); fc(5); fp(0, 1.05); fc(2, 1.05); fp(4, 1.05); fc(4, 1.05)
    s.shots(2, 'mid', 'top', 'wide')
    H = lambda a, b: (a + ' . . . . . . . .', '. . . . . . . . ' + b)
    s.b(T, *H('t1! t2 t3 t1! t2 t3 t6! .', 't1! t2 t3 t1! t2 t3 t5! .')); s.b(T, *H('s! s t2! t2 s! s t4! t4', 's! s t3! t3 s! s t5! t5'))
    s.b(T, 's!= s= s! . . . . . t1!= t2= t3! . . . . .', '. . . . s!= s= s! . . . . . t2!= t3= t4! .'); s.b(T, 't1! t1 . . t3! t3 . . t5! t5 . . t6! t6 . .', '. . t1! t1 . . t2! t2 . . t4! t4 . . t5! t5')
    s.b(T, U4, U4, g=(.9, 1.1)); s.b(T, 'c!+s! . . . . . . . . . . . . . . .|k! . . . . . . . . . . . . . . .', 'C!+s! . . . . . . . . . . . . . . .|k! . . . . . . . . . . . . . . .', beats=3)

# ---- 5. P: 間 (ま) を生かした、ゲートの効いた大きなタム。C は静かに支える ----
def spaces(s):
    T = 88; s.glob(1.5, roomamount=.44, gatetime=.34); s.do('style 2'); s.shots(3, 'Plow', 'uiPt4/all', 'P', 'top', 'Ptoms', 'wide'); gated(s, True, .4, .85)
    bed = ['h, . h; h, h; . h, . h, . h; h, h; . h, h;|. . . . x . . . . . . . x . . .|k . . . . . . . . . k . . . . .', 'h, . h; h, h; . h, . h, . h; h, h; . o; .|. . . . x . . . . . . x, . . x .|k . . . . . . k . . k . . . . .']
    P = ['. . . . . . . . . . . . . . . .|k! . . . . . . . . . . . . . . .', '. . . . . . t3! . . t5! . . . . . .|k! . . . . . . . . . . . . . . .', '. . . . t2! . . t4! . . . . . . t6! .|k . . . . . . . k . . . . . . .', '. . . . . . . . t1! . t3! . t2! . . .|k . . k . . . . . . . . . . . .',
         't6! . . t6! . . t4! . . . . . s! . . .|k! . . k! . . . . . . . . . . . .', '. . t2! t3 . . t4! t5 . . t6! . . . . .|k . . . . . . . . . . . k! . . .', 's! . . . . t1! . . t2 . . t3! . . t5! .|k . . . . . . . k . . . . . . .', 't6! . . . t6! . . t5! . . t6! . . . s! s!|k! . . . k! . . k! . . k! . . . . .',
         't4! . t3 t2 . . t1! . . . t3 . t4! . . .|k . . . . . . . k . . . . . . .', 't6! . t5 t4 . . t2! . . . t5 . t6! . . .|k . . . . . . . k . . . . . . .', 's!+t6! . . . . t3! t3 . t4! . . . s!+t6! . . .|k! . . . . . . . . . . . k! . . .', 't1! . t2! . . . t3! . t4! . . . t5! . t6! .|k . . . k . . . k . . . k . . .',
         's! . t1 t1 t3! . t4 t4 s! . t2 t2 t4! . t6 t6|k . . . k . . . k . . . k . . .', 't6! . t6! t5 . t4! . t3 t2! . t1! . s! . s! .|k! . . . k . . . k . . . k . k .', 's!+t6! . . s!+t6! . . t4! . t3! . t2! . t1! . s! .|k! . . k! . . k . k . k . k . k .', 't1! t1 t1 t2! t2 t2 t3! t3 t4! t4 t5! t5 t6! t6 t6 t6!|k . . k . . k . k . k . k! . k! .']
    for i, p in enumerate(P): s.b(T, p, bed[i % 2] if i < 12 else 'd . d, d d . d, d d . d, d d . d, d|. . . . s! . . s; . s; . . s! . . s;|k! . . . . . k K . . k . . . k K', g=(1.0, 1.0), gc=.62 if i < 12 else (.65 + .08 * (i - 12)))

# ---- 6. C: ライドのカップ、ゴーストノート、ツーバス。P はハイハットだけで答える ----
def fusion(s):
    T = 124; s.glob(.6, roomamount=.5, gatetime=.26); gated(s, True, .4, .6); s.do('style 0'); s.shots(4, 'C', 'uiCb', 'Clow', 'Ctoms', 'wide', 'top', 'C')
    R = ['b! . d d . d b! . d . b! . d d b! .|. . s; . s! . . s; . s; . s; s! . . s;|k! . . K . . k . . . k K . . k .', 'b! . d d . d b! . d . b! . d d b! .|. s; . . s! . s; . . s; . . s! . s; s;|k! . . K . . k . k . . K . k . K',
         'b! . d b! . d b! . d b! . d b! . b! .|. . s; . s! . . s; . . s; s; s! . . .|k! . K . . k . K k . . K . k K .', 'b! . d d . d b! . . . t2! t2 t3 t3 t5! t5|. . s; . s! . . s; . . . . . . . .|k! . . K . . k . k K k K k K k K']
    hat = ['. . . . . . . . . . . . . . . .|. . . . p . . . . . . . p . . .', 'h, . . h . . h! . . . . . . . . .|. . . . p . . . . . . . p . . .', '. . . . . . . . z! . . . . . . .|. . . . p . . . . . . . p . . .', '. . . . . . h! h, h . o! . . . . .|. . . . p . . . . . . . p . . .']
    for i in range(8): s.b(T, hat[i % 4], R[i % 4], g=.85, gc=(.8, .85) if i < 4 else .92)
    # 右手はライド、左手がタムと小太鼓で旋律を弾く
    M = ['d . d . d . d . d . d . d . d .|. t2! . s; . t3! . s; . t4! . t3 . t2 . s;|k! . K . . . k . k . K . . . k K', 'd . d . b! . d . d . d . b! . d .|. t4! . t3 . . . t2! . t1 . . . s! . s|k! . . K . . k . k . . K . . k K',
         'd . d . d . d . d . d . d . d .|. t5! . t4! . t3! . t2! . t1! . t2 . t3 . t4|k K . . k K . . k K . . k K . .', 't1! t2 t3 t4 t5! . t1! t2 t3 t4 t5! . s! s s! s|k . . . k K k . . . k K k K k K']
    for i in range(4): s.b(T, hat[(i + 1) % 4], M[i], g=.8)
    # 1 人の独奏へ: 足は 16 分を続け、手が上で自由に動く
    F16 = '|k K k K k K k K k K k K k K k K'
    V = ['C! . . s! . . Z! . . s! . . C! . s! .', 's! s t1 s! s t2 s! s t3 s! s t4 t5! t5 t5! t5', 't1! . t2 . t3! . t4 . t5! . t4 . t3! . t2 .', '*s! . t3! . *s! . t4! . *s! . t5! . q! . q! .',
         's!= s= s= s= t1!= t1= t1= t1= t3!= t3= t3= t3= t5!= t5= t5= t5=', 'C! t1 t2 Z! t2 t3 c! t3 t4 C! t4 t5 Z! . c! .', 's! t5 t5 s! t4 t4 s! t3 t3 s! t2 t2 t1! t1 t1 t1', 't1! t1 t2 t2 t3! t3 t4 t4 t5! t5 q q q! q q! q']
    for i in range(8): s.b(T, 'h, . . . h, . . . h, . . . h, . . .|. . . . p . . . . . . . p . . .' if i < 6 else '', V[i] + F16, g=.8, gc=(.9, .95) if i < 4 else (.95, 1.08))
    s.b(T, 'c! . . c! . . c! . . . . . . . . .|k! . . k! . . k! . . . . . . . . .', 'c!+s! . . C!+s! . . c!+s! . . . . . . . . .|k! . . k! . . k! . . . . . . . . .')
    s.rest(.7)

# ---- 7. 石の部屋で、柔らかいマレット。7 拍子をごく弱くから、2 人で編む ----
SOFT = dict(P=(1.6, .26), C=(1.25, .15))
def mallets(s):
    T = 132; d = 1.0; t0 = s.t
    s.do('style 2', -.6); s.glob(0, -.25, roomtype=2); s.glob(.5, -.2, roomamount=.66); s.do('bare 0.6 1', -.6); gated(s, False, .3)
    for w in 'PC':
        for n in TOMS[w]: s.knob(.5, w, n, -.55, hardness=SOFT[w][1], level=min(4, TUNE[w][n][2] * SOFT[w][0]), decay=TUNE[w][n][1] * 1.5)
    s.shots(6, 'far', 'Ptoms', 'uiCt4/all', 'mid', 'across', 'wide')
    p = ['t3 . . t2, . . t1 . . . t2, . . .', 't3 . . t2, . . t1 . . t3, . t2, . .', 't3 . t4, t2 . . t1 . t3, . t2 . t4, .', 't3 t4, . t2 t3, . t1 t2, . t3 t2, . t4 t3,']
    c = ['t5 . . . . . . . t4, . . . . .', 't5 . . . . . t4, . t5 . . . t4, .', 't5 . . t4, . . t5 . t3, . . t4, . .', 't5 . t4, . t5 . t3 . t5 . t4, . t3 .']
    foot = '|. . . . p . . . . . . p . .'
    for i in range(36):
        lv = .64 + .34 * i / 35
        if i < 4: P, C = '', c[1]
        elif i < 12: P, C = p[(i // 2) % 2], c[(i // 4) % 2]
        elif i < 20: P, C = p[1 + i % 2] + foot, c[2 - i % 2]
        elif i < 28: P, C = p[2 + i % 2] + foot, c[2 + i % 2] + '|k . . . . . . . k . . . . .'
        elif i < 34: P, C = ['t1! t3 t2 t1! t3 t2 t1! t3 t4! t3 t2! t3 t4! t3', 't1! . t2 t3! . t2 t1! . t4! . t5 t6! . .'][i % 2] + foot, ['t5! t4 t3 t5! t4 t3 t5! t4 t2! t3 t4! t3 t2! t3', 't5! . t4 t5! . t4 t5! . t3! . t4 t5! . .'][i % 2] + '|k! . . k . . k . k! . . k . .'
        else: P, C = 't6! t6 t5! t5 t4! t4 t3! t3 t2! t2 t1! t1 t1! t1|k . . k . . k . k . . k . .', 't5! t5 t5! t5 t4! t4 t4! t4 t3! t3 t2! t2 t1! t1|k . . k . . k . k . . k . .'
        s.b(T, P, C, beats=3.5, g=lv, gc=lv)
    s.b(T, 't6! . . . . . .|k! . . . . . .', 't5!+g! . . . . . .|k! . . . . . .'.replace('+g!', '+q!'), beats=3.5); s.rest(.8)
    s.do('bare 0.5 0', -1.0)
    for w in 'PC':
        for n in TOMS[w]: s.knob(.3, w, n, -.5, hardness=.6 if w == 'P' else .5, level=TUNE[w][n][2], decay=TUNE[w][n][1])

# ---- 8. 11 個のタムで 1 本の旋律。1 つの線を 2 人で分け合う ----
def hocket(s):
    T = 120; s.glob(0, -.2, roomtype=1); s.glob(.2, -.15, roomamount=.48); s.do('style 0'); gated(s, True, .2, .5); s.shots(2, 'top', 'mid', 'uiPt3', 'wide', 'Ptoms', 'Ctoms', 'top', 'far', 'mid', 'wide')
    line = [('t1! . t2 . t3! . t4 . t5! . t6 . t1! . t3 .', '. t1 . t2 . t3 . t4 . t5 . t4 . t1 . t2'), ('t6! . t5 . t4! . t3 . t2! . t1 . t2! . t1 .', '. t5 . t4 . t3 . t2 . t1 . t1 . t2 . t1'),
            ('t1! t2 . . t3! t4 . . t5! t6 . . t1! t3 . .', '. . t1! t2 . . t3! t4 . . t5! t4 . . t2! t3'), ('t1! . . t2 . . t3! . . t4 . . t5! . t6 .', '. t1 t2 . t2! t3 . t3 t4! . t4 t5 . t5! . t5'),
            ('s! . . . s! . . . s! . t1 . s! . t2 .', '. . s! . . . s! . . t1 . t2 . t3 . t5!'), ('t1! t1 t1 . . . t3! t3 t3 . . . t6! t6 . .', '. . . t1! t1 t1 . . . t3! t3 t3 . . t5! t5'),
            ('t6! . t6 . t5! . t5 . t4! . t4 . t3! . t3 .', '. t5! . t5 . t4! . t4 . t3! . t3 . t2! . t2'), ('t1! t2 t3 t4 . . . . t1! t2 t3 t4 . . . .', '. . . . t1! t2 t3 t5 . . . . t1! t2 t3 t5!')]
    fp, fc = '|k . . . k . . . k . . . k . . .', '|. . k . . . K . . . k . . . K .'
    for i in range(16): s.b(T, line[i % 8][0] + ('' if i < 4 else fp), line[i % 8][1] + ('' if i < 4 else fc), g=.85 if i < 8 else 1.0)
    s.b(T, 't1!= t1= t2!= t2= t3!= t3= t4!= t4= t5!= t5= t6!= t6= s! . . .' + fp, 't1!= t1= t2!= t2= t3!= t3= t4!= t4= t5!= t5= q! q s! . . .' + fp, g=(.8, 1.05))

# ---- 9. 2 台で 1 つの大きなビート。4 小節目は 1 拍短く、同じ山を 2 人で越える ----
def twin(s):
    T = 118; s.do('style 2'); s.glob(.4, roomamount=.55); s.shots(4, 'wide', 'Clow', 'uiPs', 'P', 'across', 'C', 'far'); gated(s, True, .3, .7)
    p = ['h! . h . h! . h . h! . h . h! . h .|. . . . s! . . . . . . . s! . . .|k! . . k . . . . k! . k . . . . .', 'h! . h . h! . h . h! . h . h! . o .|. . . . s! . . . . . . . s! . . s,|k! . . k . . k . . . k . . . k .', 'h! . h . h! . h . h! . h . h! . h h|. . . . s! . . . . s, . . s! . . .|k! . . k . . . . k! . k . . k . .']
    c = ['b! . d d b . d d b! . d d b . d d|. . s; . s! . . s; . s; . . s! . s; .|k! . . k . . K . k! . k . . . K .', 'b! . d d b . d d b! . d d b . d d|. s; . . s! . s; . . s; . . s! . . s;|k! . . k . . k K . . k . . K k K', 'b! . d d b . d d b! . t3 . b . t4 .|. . s; . s! . . s; . . . . s! . . .|k! . . k . . K . k! . k . . k . K']
    turn = [('t1! t1 t3! t3 t2! t2 t4! t4 s! . s! .|k . . . k . . . k! . k! .', 't1! t1 t3! t3 t2! t2 t4! t4 s! . s! .|k . . . k . . . k! . k! .'), ('s! . t2 s! . t3 s! . t5 s! t6 t6|k . k . . k . . k . k .', 's! . t1 s! . t2 s! . t4 s! t5 t5|k . k . . k . . k . k .'),
            ('t6! t6 . t4! t4 . t2! t2 . t1! t1 t1|k . . k . . k . . k . .', 't5! t5 . t4! t4 . t2! t2 . t1! t1 t1|k . K k . K k . K k . K'), ('*s! . . *t3! . . *t5! . . s! s s!|k! . . k! . . k! . . k . k', '*s! . . *t3! . . *t5! . . s! s s!|k! . . k! . . k! . . k . k')]
    tp = ['t6! . t5 . s! . t4, t4 . t6 t5 . s! . t3 .', 't6! . t4 . s! . t2, t1 . t2 t4 . s! . t6 t6', 't6! . t5 . s! . t4, t4 . t6 t5 . s! t1 t2 t3']; tc = ['. t5 . t4 . t3, . . t5! . . t4 . t2, . t3', '. t5 . t3 . t2, . . t5! . . t3 . t1, . .', '. t5 . t4 . t3, . . t5! . . t4 . t2 t3 t4']
    for q in range(6):
        for i in range(3):
            if q in (2, 3): s.b(T, tp[i] + '|k! . . k . . k . k! . . . k . . .|. . . . p . . . . . . . p . . .', tc[i] + '|k! . . k . . k . k! . . . k . . K')
            else: s.b(T, p[i].replace('h!', 'c!', 1) if i == 0 else p[i], c[i].replace('b!', 'C!', 1) if i == 0 else c[i], g=.95 if q < 4 else 1.03)
        s.b(T, *turn[[0, 1, 0, 2, 1, 3][q]], beats=3)
    s.b(T, U4, U4, g=(.95, 1.1)); s.b(T, 'c!+s! . . . . . . . . . . . . . . .|k! . . . . . . . . . . . . . . .', 'C!+s! . . . . . . . . . . . . . . .|k! . . . . . . . . . . . . . . .', beats=3)

# ---- 10. 2 人のシャッフル。跳ねる 3 連の上で、ときどき同じ山を越える ----
def shuffle(s):
    T = 100; s.do('style 1'); s.glob(.5, roomamount=.54); s.shots(4, 'wide', 'Plow', 'C', 'across', 'uiPs', 'far', 'wide')
    p = ['h! . h h . h h! . h h . h|. . s; . . s; s! . s; . . s;|k! . . . . k . . k k . .', 'h! . h h . h h! . h h . o|. . s; . . s; s! . s; . s; .|k! . k . . k . . . k . k']
    c = ['d! . d d . d d! . d d . d|. s; . . s; . s! . . . s; .|k! . . K . k . . K k . .', 'd! . d d! . d d! . d d! . b!|. s; . s; . . s! . . s; . s;|k! . K . . k . . k K . k']
    hill = ['t1! t1 t2 t2! t3 t3 t4! t4 t5 t5! t6 t6|k . . k . . k . . k . .', 't1! t1 t2 t2! t2 t3 t3! t3 t4 t4! t5 t5|k . . k . . k . . k . .']
    solo = [('*s! . t1 t1! . t2 t3! . . s! s s', None), ('t6! . t4 t3! . t1 *s! . . *s! . .', None), (None, 's! s, s, t2! t2 t2 s! s, s, t4! t4 t4'), (None, 't1! t2 t3 t2! t3 t4 t3! t4 t5 s! s s')]
    for i in range(4): s.b(T, p[i % 2], c[i % 2] if i < 3 else hill[1], g=.95)
    s.b(T, p[0], c[0]); s.b(T, p[1], c[1]); s.b(T, p[0], c[0]); s.b(T, *hill)
    for j in range(2):
        for a, b in solo: s.b(T, a + '|k . . k . . k . . k . .' if a else p[0], b + '|k . K k . K k . K k . K' if b else c[0], g=1 if a else .8, gc=1 if b else .8)
    # 3 と 4: P は 3 連、C は 16 分。同じ 1 拍目で出会う
    pol = [('t1! t2 t3 t1! t2 t3 t1! t2 t3 t1! t2 t3', 't5! t4 t3 t2 t5! t4 t3 t2 t5! t4 t3 t2 t5! t4 t3 t2'), ('t6! t5 t4 t3! t2 t1 t6! t5 t4 t3! t2 t1', 't1! t1 t3 t3 t2! t2 t4 t4 t3! t3 t5 t5 s! s s s')]
    for i in range(4): s.b(T, pol[i % 2][0] + '|k . . k . . k . . k . .', pol[i % 2][1] + '|k . . . k . . . k . . . k . . .', g=(.75 + .08 * i, .83 + .08 * i))
    for i in range(3): s.b(T, p[i % 2], c[i % 2])
    s.b(T, *hill, g=(1, 1.1)); s.b(T, 'c!+s! . . . . . . . . . . .|k! . . . . . . . . . . .', 'c!+s! . . . . . . . . . . .|k! . . . . . . . . . . .', beats=2.5)

# ---- 11. 一番弱いロールから、主題の全力のユニゾンへ ----
def finale(s):
    s.do('style 2'); s.glob(2, roomamount=.6, coupling=.62, link=.6); s.shots(2, 'top', 'uiPs/all', 'mid', 'far'); r = lambda *n: ' '.join(f'{x}= ' * (16 // len(n)) for x in n).strip()
    roll = [('s;', 's;'), ('s;', 's;'), ('s,', 't2, s,'), ('t2, t1,', 't3, t2,'), ('t3 t2 t4 t3', 't4 t3 t2 t1'), ('t5 t4 t3 t2', 't5 t4 t3 t2'), ('t6 t5 t4 t3 t6 t5 t4 t3', 't5 t4 t3 t2 t5 t4 t3 t2'), ('s! t1! s! t2! s! t3! s! t6!', 's! t1! s! t2! s! t3! s! t5!')]
    for i, (a, c) in enumerate(roll):
        ft = '' if i < 2 else '|k . . . . . . . k . . . . . . .' if i < 4 else '|k . . . k . . . k . . . k . . .' if i < 6 else '|k . k . k . k . k . k . k . k .'
        s.b(92 + 3 * i, r(*a.split()) + ft, r(*c.split()) + ft, to=95 + 3 * i, g=(.8 if i < 2 else .75 + .03 * i, .85 if i < 2 else .8 + .035 * i))
    T = 126; s.do('style 1'); s.shots(4, 'wide', 'across', 'uiCt5', 'back', 'top')
    crash = lambda u, a: u.replace('t4! .', a + '!+t4! .', 1)
    for i in range(8):
        a, b = ([U1, U1, U3.replace('t5', 't6'), U2][i % 4], [U1.replace('t1', 't2'), U3, U3, U2][i % 4])
        s.b(T, crash(a, 'c') if i % 4 == 0 else a, crash(b, 'c') if i % 4 == 0 else b)
    # 主題の間に、2 人の速い掛け合いが割り込む
    for i in range(4):
        s.b(T, U1.replace('t4! .', 'c!+t4! .', 1), U1.replace('t4! .', 'C!+t4! .', 1))
        s.b(T, ['t1! t1 t2 t2 t3! t3 t4 t4 . . . . . . . .', 's! t1 t2 s! t2 t3 s! t6 . . . . . . . .', 's!= s= t2!= t2= t4!= t4= t6! . . . . . . . . .', 't1! t2 t3 t4 t5! t6 t1! t2 t3! t4 t5 t6 s! s s! s'][i] + '|k . . . k . . . . . . . . . . .',
            ['. . . . . . . . s! s t2 t2 t4! t4 t5 t5', '. . . . . . . . C! t2 t3 Z! t4 t5 c! t5', '. . . . . . . . s!= s= t3!= t3= t4!= t4= q! q', 't1! t2 t3 t4 t5! t4 t1! t2 t3! t4 t5 t5 s! s s! s'][i] + '|. . . . . . . . k K k K k K k K')
    # 加速: 16 分が 1 本の流れになり、2 人が 1 拍ごとに入れ替わる
    s.shots(2, 'mid', 'Ptoms', 'Ctoms', 'wide', 'top')
    for i in range(8):
        a = [('t1! t1 t2 t2 . . . . t3! t3 t4 t4 . . . .', '. . . . t1! t1 t2 t2 . . . . t4! t4 t5 t5'), ('s! s t1 t1 . . . . s! s t6 t6 . . . .', '. . . . s! s t2 t2 . . . . s! s t5 t5')][i % 2] if i < 4 else \
            [('t1! t2 t3 t4 t5! t6 t1! t2 t3 t4 t5! t6 t1! t2 t3 t4', 't5! t4 t3 t2 t1! t2 t5! t4 t3 t2 t1! t2 t5! t4 t3 t2'), ('s! t6 t6 s! t5 t5 s! t4 t4 s! t3 t3 t2! t2 t1! t1', 's! t5 t5 s! t4 t4 s! t3 t3 s! t2 t2 t1! t1 t1! t1')][i % 2]
        s.b(128 + 2.5 * i, a[0] + '|k . . . k . . . k . . . k . . .', a[1] + '|k K k K k K k K k K k K k K k K', to=130.5 + 2.5 * i, g=(.9 + .015 * i, .92 + .015 * i))
    s.shots(1, 'wide', 'P', 'C', 'end')
    s.b(144, U1.replace('t4! .', 'c!+t4! .', 1), U1.replace('t4! .', 'c!+t4! .', 1)); s.b(144, U4, U4, g=(1, 1.1))
    s.b(144, 'c!+s! . . C!+s! . . c!+s! . . Z!+s! . . c!+s! . s! s|k! . . k! . . k! . . k! . . k! . k .', 'c!+s! . . C!+s! . . c!+s! . . Z!+s! . . c!+s! . s! s|k! . . k! . . k! . . k! . . k! K k K')
    # 終わりのかき回しと、最後の一打
    s.view('end'); s.queue = []
    s.b(84, 'c!+C! t6= t6= t5= t5= t4= t4= t3= t3= t4= t4= t5= t5= t6= t6= t6=|k! . . k . . k . . k . . k . k .', 'c!+C! t5= t5= t4= t4= t3= t3= t2= t2= t3= t3= t4= t4= t5= t5= q=|k! K . k K . k K . k K . k K k K', g=(.75, .8))
    s.b(80, 'c!+d! t1= t1= t2= t2= t3= t3= t4= t4= t5= t5= t6= t6= s!= s!= s!=|k! . k . k . k . k . k . k . k .', 'C!+d! t1= t1= t2= t2= t3= t3= t4= t4= t5= t5= t5= t5= s!= s!= s!=|k! K k K k K k K k K k K k K k K', to=62, g=(.75, 1.0))
    s.b(60, 'c!+t6! . . .|k! . . .', 'c!+q! . . .|k! . . .')

# ---- 2 人の拍のずれ。1 打ごとの乱数ではなく、それぞれの拍がゆっくり揺れ、相手を聴いて戻る ----
# 部分ごとの (ずれの大きさ, P が後ろにいる量 ms)。かみ合わせの旋律と終わりの加速は小さめ、マレットは大きめ
LOOSE = dict(stools=(1.1, 0), to_kits=(1, 4), tribal=(1, 3), trades=(1, 2), spaces=(1.05, 7), fusion=(.95, 0), mallets=(1.25, 0), hocket=(.75, 0), twin=(1, 1), shuffle=(.9, -2), finale=(.95, 1))
def breathe(s, seed=7):
    rnd = random.Random(seed); step = .5; n = int(s.ev[-1][0] / step) + 3; power = {w: [0.] * n for w in 'PC'}
    for t, name, v in s.ev: power[name[0]][int(t / step)] += v * v
    off = dict(P=[], C=[]); x = dict(P=0., C=0.); lead = 0.
    for i in range(n):
        size, back = LOOSE[s.names[max(0, bisect.bisect_right(s.marks, i * step + .1) - 1)]]
        a, b = (sum(power[w][max(0, i - 1):i + 3]) for w in 'PC'); lead += .4 * ((a - b) / (a + b + .5) - lead)  # 前に出ている方がわずかに先に行く
        gap = x['P'] - x['C']
        for w, sign in (('P', 1), ('C', -1)):
            x[w] += rnd.gauss(0, 5.6) - sign * .24 * gap - .10 * x[w]; x[w] = max(-20, min(20, x[w]))
            off[w].append(size * x[w] + sign * (back / 2 - 5 * lead))
    last = dict(P=-9., C=-9.); now = dict(P=0., C=0.)
    for e in s.ev:
        w, t = e[1][0], e[0]; q = t / step; i = int(q); f = q - i
        if t - last[w] > .020: last[w] = t; now[w] = rnd.gauss(0, 3.2)  # 同じ人の同時打ちは一緒に動く
        e[0] = max(0, t + (off[w][i] * (1 - f) + off[w][i + 1] * f + now[w]) / 1000)
    s.ev.sort()

PARTS = [('stools', stools), ('to_kits', to_kits), ('tribal', tribal), ('trades', trades), ('spaces', spaces), ('fusion', fusion), ('mallets', mallets), ('hocket', hocket), ('twin', twin), ('shuffle', shuffle), ('finale', finale)]
def duet(panel=True):
    s = Duet(66); s.panel = panel; s.rest(.6); setup(s); s.marks = []
    for name, part in PARTS: s.marks.append(s.t); part(s)
    s.end = s.bars[-1] + 7.5; s.ev.sort(); s.names = [n for n, _ in PARTS]; breathe(s)
    s.kits, s.seats, s.timeline = stage(s)
    return s

# ---- 並び (m)。奏者は自分の座標の原点で +y を向く。あとで 2 人の場所へ回して置く ----
def stage(s):
    from make_promo import drum, cym, hats, FRONT, UP
    stick = dict(e=(0, .36, 1.02, .045, (0, 0, 1), 2, 0)); seat = dict(m=drum(0, .42, .60, .17, .10, (0, 0, 1)), n=(0, .42, .612, .195, (0, 0, 1), 2, 0))
    P = dict(k=drum(.08, .95, .30, .27, .40, FRONT), s=drum(-.05, .42, .64, .18, .2, UP), x=(-.05, .42, .655, .197, UP, 2, 0), t1=drum(-.36, .80, .97, .11, .15), t2=drum(-.12, .88, .96, .125, .17), t3=drum(.14, .89, .95, .14, .19), t4=drum(.41, .78, .92, .155, .21),
             t5=drum(.63, .50, .76, .18, .26), t6=drum(.74, .12, .68, .205, .30), **hats(-.56, .50, .90), c=cym(-.52, 1.12, 1.30, .22), C=cym(.40, 1.18, 1.32, .21), z=cym(-.08, 1.22, 1.24, .12), d=cym(.86, .82, 1.08, .26), b=cym(.86, .82, 1.11, .07), Z=cym(1.08, .40, 1.14, .23), **stick)
    C = dict(k=drum(.32, 1.0, .32, .29, .42, (-.2, -1, .02)), K=drum(-.34, 1.0, .32, .29, .42, (.2, -1, .02)), s=drum(0, .42, .64, .18, .15, UP), x=(0, .42, .655, .197, UP, 2, 0), t1=drum(-.27, .77, .92, .13, .2), t2=drum(.02, .81, .91, .145, .22), t3=drum(.33, .78, .89, .165, .25),
             t4=drum(.64, .54, .70, .205, .36), t5=drum(.80, .08, .64, .23, .40), q=drum(1.24, -.30, .80, .30, .3), **hats(-.60, .54, .92), c=cym(-.42, 1.18, 1.32, .23), C=cym(.40, 1.22, 1.32, .22), z=cym(0, 1.24, 1.22, .12), Z=cym(1.10, .64, 1.20, .24), d=cym(.92, .72, 1.05, .28), b=cym(.92, .72, 1.08, .07), **stick)
    P = {n: (-v[0], *v[1:4], (-v[4][0], *v[4][1:]), *v[5:]) for n, v in P.items()}  # 左利き
    seats = [dict(P=(-.78, .5, 90), C=(.78, .5, -90)), dict(P=(-.78, .5, 90), C=(1.42, .05, -14)), dict(P=(-1.42, .05, 14), C=(1.42, .05, -14))]
    stools = {**seat, **stick}; local = [dict(P=stools, C=stools), dict(P=stools, C=C), dict(P=P, C=C)]; kits = []
    for where, kit in zip(seats, local):
        out = {}
        for w in 'PC':
            x0, y0, a = where[w]; c, sn = math.cos(math.radians(a)), math.sin(math.radians(a)); turn = lambda x, y: (x * c + y * sn, y * c - x * sn)
            for n, (x, y, z, r, d, kind, depth) in kit[w].items(): X, Y = turn(x, y); out[w + n] = (round(X + x0, 4), round(Y + y0, 4), z, r, (*(round(v, 4) for v in turn(d[0], d[1])), d[2]), kind, depth)
        kits.append(out)
    m1, m2 = [t for t, c in s.cmd if c.startswith('morph')]
    return kits, seats, dict(P=[(-1, stools), (m2, P)], C=[(-1, stools), (m1, C)])
