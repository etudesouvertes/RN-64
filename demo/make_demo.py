# RN-64 の試聴用 Reaper プロジェクトを作る。A〜D の 4 つの MIDI トラックが、1 台の RN-64 を鳴らす。
# 使い方: python make_demo.py  (同じフォルダーに「RN-64 Demo.rpp」を書く)
import os, random, re, sys, uuid
random.seed(64)
HERE = os.path.dirname(os.path.abspath(__file__))
BPM, BARS, PPQ, STEP = 112, 280, 960, 240
SEC = 240 / BPM  # 1 小節の秒数
src = open(os.path.join(HERE, '..', 'Source', 'Engine.h'), encoding='utf-8').read()
NAMES = {int(n): s for s, n in re.findall(r'\{ "([^"]+)",\s+(\d+),\s+\{', src)}
assert sorted(NAMES) == list(range(36, 100)), len(NAMES)
notes = {t: [] for t in 'ABCD'}  # (小節, 16 分の位置, ノート, 強さ)
items, markers = [], []
def bank(n): return 'ABCD'[(n - 36) // 16]
def hit(bar, step, n, v):
    if bar < BARS: notes[bank(n)].append((bar, step, n, v))
def pat(bar, n, s, gain=1.0):
    s = s.replace(' ', '')
    assert len(s) == 16, (n, s)
    for i, c in enumerate(s):
        if c != '.': hit(bar, i, n, int(c) / 9 * gain)
def section(start, bars, name, tracks): markers.append((start, name)); items.extend((t, start, bars, name) for t in tracks)
def grow(i, n, a=.6, b=1.0): return a + (b - a) * i / max(1, n - 1)

# ---- くり返しの型 ----
def beat_a(b, i, g=1, cym='hat', snare=38):
    pat(b, 36, ['9... ..6. ..8. ....', '9... ...5 ..8. .6..', '9..6 .... ..8. ....', '9... ..6. .78. ....'][i % 4], g)
    pat(b, snare, ['.... 8..2 .2.. 8...', '.... 8... .2.2 8..3'][i % 2], g)
    if cym == 'hat':
        pat(b, 42, '7.4. 6.4. 7.4. 6...' if i % 2 else '7.42 6.4. 7.42 6.4.', g)
        if i % 2: hit(b, 14, 46, .7 * g)
    elif cym == 'ride':
        pat(b, 51, '8.4. 7.4. 8.4. 7.45', g); pat(b, 44, '.... 6... .... 6...', g)
        if i % 4 == 3: hit(b, 14, 50, .7 * g)
def fill_a(b, g=1):
    for i, (n, v) in enumerate([(38,.8),(38,.5),(47,.9),(47,.6),(45,.9),(45,.6),(43,.95),(41,1)]): hit(b, 8 + i, n, v * g)
def beat_b(b, i, g=1):
    pat(b, 53, ['..5. .... ..6. ..7.', '..5. ..4. ..6. ..7.'][i % 2], g)
    pat(b, 54, '.... 7... .... 7...', g)
    pat(b, 52, ['8... ..7. .... ....', '8... .... ..7. 7...'][i % 2], g)
    pat(b, 66, '5.36 5.36 5.36 5.36', g * .8)
def bongos(b, i, g=1):
    pat(b, 57, '7.45 ..45 7.45 ..4.', g); pat(b, 56, '.... 7... .... 7.5.', g)
def clave(b, i, g=1): pat(b, 65, ['8..8 ..8. .... ....', '.... 8... 8... ....'][i % 2], g)
def logs(b, i, g=1):
    pat(b, 62, ['7..5 .... 7... ..5.', '7... ..5. 7..5 ....'][i % 2], g); pat(b, 63, ['.... 6.6. ..5. 6...', '..6. 6... .... 6.5.'][i % 2], g)
def bells(b, i, g=1):
    pat(b, 69, ['7... ..6. 7... ....', '7... .... ..6. 7...'][i % 2], g); pat(b, 70, ['..6. 6... ..6. 6.5.', '..6. 6.6. .... ..6.'][i % 2], g)
def cow(b, i, g=1): pat(b, 68, '7... 5... 7... 5.4.' if i % 2 else '7... 5... 7... 5...', g)
def scrap(b, i, g=1):  # 工場の音
    pat(b, 78, ['8... .... ..6. ....', '.... ..7. .... ....'][i % 2], g); pat(b, 79, ['...5 .6.. .... 6..5', '..6. ...5 .6.. ....'][i % 2], g); pat(b, 80, ['.... 7... .... 7...', '.... 7... ...5 7...'][i % 2], g)
PHR = [[88,None,90,92,None,94,None,92], [95,None,92,90,None,88,None,None], [88,90,92,None,93,None,91,None], [94,None,93,91,None,89,88,None]]
def tubes(b, i, g=1):  # 筒の旋律
    for k, n in enumerate(PHR[i % 4]):
        if n: hit(b, 2 * k, n, (.9 if k % 4 == 0 else .7) * g)
def gongbass(b, i, g=1):
    hit(b, 0, 84, .95 * g)
    if i % 2: hit(b, 10, 85, .75 * g)
def longs(b, i, g=1): pat(b, [96, 97, 98, 99][i % 4], '8... ..5. ..6. ....', g)
def run_down(b, g=1):
    for k in range(16): hit(b, k, 95 - k // 2, (.95 if k % 2 == 0 else .6) * g)
def run_up(b, g=1):
    for k in range(16): hit(b, k, 88 + k // 2, (.55 + .025 * k) * g)

# ---- 面の紹介: 前半 16 小節は 1 小節に 1 パッド、後半 16 小節はその面だけの合奏 ----
RING = {49,50,51,46,48,71,72,73,74,76,77,81,82,83,84,85,86,87}  # 長く鳴るもの: 余韻を聴けるよう、音を少なく
def tour(start, first):
    t = bank(first); items.append((t, start, 16, f'{t} pads 1-16'))
    for k in range(16):
        markers.append((start + k, f'{t}{k + 1:02d} {NAMES[first + k]}'))
        pat(start + k, first + k, '9... .... 4... ....' if first + k in RING else '9... 5... 7.35 9...')
def groove_mark(start, name, t): section(start, 16, name, t)

tour(0, 36); groove_mark(16, 'A groove', 'A')
for i in range(16):
    b = 16 + i
    beat_a(b, i, 1, 'hat' if i < 8 else 'ride', 38 if i < 8 else 40)
    if i in (0, 8): hit(b, 0, 49, .85)
    if i % 8 == 7: fill_a(b)
    if 4 <= i < 8: pat(b, 39, '...5 .... ..6. ....')
    if 12 <= i: pat(b, 37, '..5. ...4 ..5. ....'); hit(b, 6, 48, .6)

tour(32, 52); groove_mark(48, 'B groove', 'B')
for i in range(16):
    b = 48 + i
    beat_b(b, i, .85 if i < 4 else 1)
    if i >= 2: clave(b, i, .8)
    if 4 <= i < 8 or i >= 12: bongos(b, i, .85)
    if 8 <= i: logs(b, i, .8); pat(b, 67, '.... 5... .... 6...')
    if i >= 8: hit(b, 0, 60, .8); hit(b, 11, 55, .85)
    if i % 4 == 3: pat(b, 59, '.... .... ..6. 7.88'); pat(b, 58, '.... .... .... .8..')
    if i % 4 == 2: pat(b, 61, '.... ..46 .57. ....'); hit(b, 7, 64, .7)

tour(64, 68); groove_mark(80, 'C groove', 'C')
for i in range(16):
    b = 80 + i
    cow(b, i, .75); bells(b, i, .7 + .02 * i)
    if i >= 4: pat(b, 75, '7.4. 6.4. 7.4. 6.4.', .75)
    if i >= 8: scrap(b, i, .75)
    if i % 2 == 0: pat(b, 71, '.... ..5. .... 4...')
    if i % 4 == 0: hit(b, 0, [76, 82, 77, 82][i // 4], .8)
    if i % 4 == 3: hit(b, 12, [72, 74, 73, 72][i // 4], .85)
    if i in (7, 15): hit(b, 4, 81, .7); hit(b, 8, 83, .7)

tour(96, 84); groove_mark(112, 'D groove', 'D')
for i in range(16):
    b = 112 + i
    gongbass(b, i)
    if i < 8: longs(b, i, .85)
    if i >= 4 and i % 8 != 7: tubes(b, i, .9)
    if i >= 8 and i % 2: longs(b, i // 2, .7)
    if i == 7: run_down(b)
    if i == 15: run_up(b)
    if i in (4, 12): hit(b, 8, 86, .7)

# ---- 面の組み合わせ (各 24 小節) ----
section(128, 24, 'A+B  skins', 'AB')
for i in range(24):
    b = 128 + i
    beat_b(b, i, .9)
    if i >= 4: beat_a(b, i, .85, 'hat' if i < 16 else 'ride')
    if i % 8 >= 4: bongos(b, i, .75)
    if i >= 8: clave(b, i, .7)
    if i >= 16: logs(b, i, .7)
    if i % 8 == 7: fill_a(b, .9); pat(b, 59, '7.77 5.5. .... ....')
    if i in (4, 16): hit(b, 0, 49, .8)
section(152, 24, 'A+C  metal', 'AC')
for i in range(24):
    b = 152 + i
    beat_a(b, i, .9, 'none' if i < 8 else 'hat', 40)
    scrap(b, i, .8)
    if i >= 8: cow(b, i, .6)
    if i >= 16: bells(b, i, .7); hit(b, 6, 48, .6)
    if i % 8 == 0: hit(b, 0, [76, 74, 77][i // 8], .85)
    if i % 8 == 7: hit(b, 8, 73, .85); hit(b, 12, 81, .7); fill_a(b, .8)
section(176, 24, 'A+D  low end', 'AD')
for i in range(24):
    b = 176 + i
    pat(b, 36, '9... .... ..8. ....'); pat(b, 38, '.... .... 8... ..2.')  # 半分の速さ
    pat(b, 51, '7... 5... 7... 5.4.', .8)
    gongbass(b, i, .85)
    if i % 8 == 7: run_down(b, .95)
    elif i >= 4: tubes(b, i, .85)
    if i >= 16: longs(b, i, .7); pat(b, 42, '..4. ..4. ..4. ..4.')
    if i in (0, 8, 16): hit(b, 0, 49, .75)

# ---- 静かな部分: 余韻と共鳴を聴く (32 小節) ----
section(200, 32, 'B+C+D  quiet, listen to the resonance', 'BCD')
for i in range(32):
    b = 200 + i
    if i % 4 == 0: hit(b, 0, 87, .8)
    if i % 8 == 2: hit(b, 0, 76, .5)
    if i % 8 == 6: hit(b, 0, 77, .45)
    if i % 4 == 1: hit(b, 4, 83, .5); hit(b, 10, 71, .4)
    if i % 4 == 3: hit(b, 8, 82, .45)
    if i >= 8:
        for k, n in enumerate(PHR[(i // 2) % 4][(i % 2) * 4:(i % 2) * 4 + 4]):
            if n: hit(b, 4 * k, n, .5)
    if i >= 16: hit(b, 0, 60, .5); hit(b, 6, 61, .4); hit(b, 11, 61, .35)
    if i >= 20 and i % 2: hit(b, 3, 63, .35); hit(b, 14, 62, .4)
    if i >= 24: pat(b, 66, '3.23 3.23 3.23 3.23', grow(i - 24, 8, .7, 1.3))
    if i == 31: hit(b, 8, 81, .5)

# ---- 全部 (40 小節) と終わり (8 小節) ----
section(232, 16, 'A+B+C+D  build', 'ABCD')
section(248, 24, 'A+B+C+D  full kit', 'ABCD')
for i in range(40):
    b = 232 + i; g = grow(i, 16, .65, .95) if i < 16 else .95
    beat_b(b, i, g * .8)
    if i % 2 == 0 or i >= 16: gongbass(b, i, g * .85)
    if i >= 4 and i % 8 != 7: tubes(b, i, g * .75)
    if i >= 8: beat_a(b, i, g, 'hat' if i < 24 else 'ride')
    if i >= 12: cow(b, i, g * .55)
    if i >= 16: clave(b, i, .6)
    if 24 <= i: bells(b, i, .55)
    if 32 <= i: scrap(b, i, .6); logs(b, i, .6)
    if i in (8, 16, 24, 32): hit(b, 0, 49, .85); hit(b, 0, 76, .6)
    if i % 8 == 7:
        if i >= 8: fill_a(b, .9)
        (run_up if i == 15 else run_down)(b, .85)
section(272, 8, 'Ending', 'ABCD')
for i in range(3):
    b = 272 + i; g = .9 - .2 * i
    hit(b, 0, 36, g); hit(b, 0, 84, g); hit(b, 4, 95 - 2 * i, g); hit(b, 8, 92 - 2 * i, g); hit(b, 8, 52, g * .8); hit(b, 12, 70, g * .6)
for n, v in ((36, 1), (84, 1), (87, .8), (49, .8), (76, .85), (77, .6), (55, .8), (88, .8), (96, .8)): hit(275, 0, n, v)

# ---- MIDI ----
def events(t, start, bars):
    best = {}
    for b, s, n, v in notes[t]:
        if start <= b < start + bars:
            tick = (b - start) * 16 * STEP + s * STEP
            best[(tick, n)] = max(best.get((tick, n), 0), v)
    ev = []
    for (tick, n), v in best.items():
        late = 0 if tick % (4 * STEP) == 0 else random.randint(0, 14)  # 拍の頭以外は、人が叩くように少しずらす (最大 8 ms)
        vel = max(1, min(127, round(v * 122 + random.uniform(-5, 5))))
        ev += [(tick + late, 1, f'90 {n:02x} {vel:02x}'), (tick + late + 200, 0, f'80 {n:02x} 00')]
    return sorted(ev), len(best)

guid = lambda: '{' + str(uuid.UUID(int=random.getrandbits(128), version=4)).upper() + '}'
def track(name, colour, extra, volume=1):
    g = guid(); r, gg, bl = colour
    return [f'  <TRACK {g}', f'    NAME "{name}"', f'    PEAKCOL {0x1000000 | r | gg << 8 | bl << 16}', '    BEAT -1', '    AUTOMODE 0', f'    VOLPAN {volume} 0 -1 -1 1',
            '    MUTESOLO 0 0 0', '    IPHASE 0', '    ISBUS 0 0', '    SHOWINMIX 1 0.6667 0.5 1 0.5 0 0 0 0', '    SEL 0', '    REC 0 0 1 0 0 0 0 0', '    TRACKHEIGHT 0 0 0 0 0 0 0',
            '    NCHAN 2', '    FX 1', f'    TRACKID {g}', '    PERF 0'] + extra + ['  >']
def build(path, volume, render=None):
    random.seed(64)
    out = ['<REAPER_PROJECT 0.1 "7.86/win64" 1798468558 0', '  RIPPLE 0 0', '  GRID 3199 8 1 8 1 0 0 0', '  TIMEMODE 1 5 -1 30 0 0 -1 0', '  PANLAW 1', '  CURSOR 0', '  ZOOM 2.2 0 0', '  LOOP 0',
           f'  RENDER_FILE "{render or ""}"', '  RENDER_PATTERN ""', '  RENDER_FMT 0 2 0', '  RENDER_1X 0 0', '  RENDER_RANGE 1 0 0 0 1000', '  SAMPLERATE 44100 0 0',
           '  <RENDER_CFG', '    ZXZhdxgAAQ==', '  >', f'  TEMPO {BPM} 4 4 0']
    for k, (bar, name) in enumerate(sorted(markers)): out.append(f'  MARKER {k + 1} {bar * SEC:.9f} "{name}" 0')
    # 1 台の RN-64 に、4 つのトラックから MIDI だけを送る
    recv = [f'    AUXRECV {k + 1} 0 1 0 0 0 0 -1 0 -1:U 0 -1 \'\'' for k in range(4)]
    out += track('RN-64', (255, 159, 69), recv + ['    MIDIOUT -1 -1', '    MAINSEND 1 0', '    <FXCHAIN', '      SHOW 0', '      LASTSEL 0', '      DOCKED 0', '      BYPASS 0 0 0',
        '      <VST "VST3i: RN-64 (Etudes ouvertes)" RN-64.vst3 0 "" 1028922338{ABCDEF019182FAEB54796F73526E3634} ""'] + STATE + ['      >', '      FLOATPOS 0 0 0 0', f'      FXID {guid()}', '      WAK 0 0', '    >'], volume)
    for t, name, colour in (('A', 'A  Drum kit', (230, 90, 80)), ('B', 'B  Skins & wood', (205, 150, 70)), ('C', 'C  Metal', (90, 150, 210)), ('D', 'D  Gong bass & tubes', (110, 180, 110))):
        extra, total = ['    MIDIOUT -1 -1', '    MAINSEND 0 0'], 0
        for tt, start, bars, label in sorted(items, key=lambda x: x[1]):
            if tt != t: continue
            ev, n = events(t, start, bars); total += n
            extra += ['    <ITEM', f'      POSITION {start * SEC:.9f}', '      SNAPOFFS 0', f'      LENGTH {bars * SEC:.9f}', '      LOOP 0', '      ALLTAKES 0', '      FADEIN 0 0 0', '      FADEOUT 0 0 0', '      MUTE 0 0', '      SEL 0',
                      f'      IGUID {guid()}', f'      NAME "{label}"', '      VOLPAN 1 0 1 -1', '      SOFFS 0', '      PLAYRATE 1 1 0 -1 0 0.0025', '      CHANMODE 0', f'      GUID {guid()}',
                      '      <SOURCE MIDI', f'        HASDATA 1 {PPQ} QN']
            now = 0
            for tick, _, data in ev: extra.append(f'        E {tick - now} {data}'); now = tick
            extra += [f'        E {bars * 16 * STEP - now} b0 7b 00', '      >', '    >']
        assert total == len({(b, s, n) for b, s, n, _ in notes[t]}), f'{t}: 区間の外に音がある'
        out += track(name, colour, extra)
        print(t, total, 'notes,', len({n for _, _, n, _ in notes[t]}), 'pads')
    open(path, 'w', encoding='utf-8', newline='\r\n').write('\n'.join(out + ['>']) + '\n')
VOLUME = 1.0
# RN-64 の音色 (Factory Kit)。Reaper が書き出したもの。空にすると、Reaper は「プラグインがない」と扱って音が出ない
STATE = ['        ' + l.strip() for l in open(os.path.join(HERE, 'factory_state.txt'))]
build(os.path.join(HERE, 'RN-64 Demo.rpp'), VOLUME)
assert open(os.path.join(HERE, 'RN-64 Demo.rpp'), encoding='utf-8').read().count('<VST ') == 1  # 音源は 1 台だけ
if len(sys.argv) > 1: build(sys.argv[1], VOLUME, sys.argv[2])
print(f'{BARS * SEC:.0f} s')
