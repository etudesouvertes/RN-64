# 紹介動画のデュオ (tools/promo_duet.py) を、RN-64 を 2 台使う Reaper プロジェクトにする。
# 使い方: python demo/make_duet.py  (同じフォルダーに「RN-64 Duet.rpp」を書く。先に RN64PromoRender を組んでおく)
#
# 2 台とも、2 人分の太鼓がそろった同じキットを持つ。1 台目は 1 人目 (面 A・B)、2 台目は 2 人目 (面 C・D) の演奏だけを受ける。
# 叩かれない側の面は「相手の太鼓」として共鳴するので、2 台の音を足すと、1 台で 2 人が叩いた動画とほぼ同じ響きになる。
import base64, os, random, re, struct, subprocess, sys, uuid
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE); sys.path.insert(0, os.path.join(ROOT, 'tools'))
import promo_duet
from make_promo import EXE, write_script
WORK = os.path.join(ROOT, 'out', 'duet'); PPQ = 960; LEAD = .06  # 演奏は拍より少し早く始まることがあるので、項目は小節の頭より LEAD 秒前から置く
TITLES = dict(stools='椅子とスティック', to_kits='セットが立ち上がる', tribal='タムのユニゾン', trades='掛け合い', spaces='コリンズ風の見せ場', fusion='トンプソン風の見せ場', mallets='マレット、7 拍子', hocket='11 個のタムの旋律', twin='2 台で 1 つのビート', shuffle='シャッフル', finale='終曲')
PLAYERS = (('P', 'RN-64 (1)  Collins style  [A・B]', (255, 159, 69)), ('C', 'RN-64 (2)  Thompson style  [C・D]', (90, 165, 235)))
VOLUME, CEILING = 1.41, -1.0
random.seed(64)

# ---- 演奏と、その小節・テンポ ----
grid = []  # (始まりの秒, 拍数, 1 拍ごとの秒の一覧)。休みは、その長さの 1 拍の小節にする
class Logged(promo_duet.Duet):
    def b(s, bpm, P='', C='', beats=4, to=None, g=1.0, gc=None):
        to = to or bpm; when = lambda b: b * 60 / (bpm + (to - bpm) * b / beats / 2)
        grid.append((s.t, beats, [when(min(beats, b + 1)) - when(b) for b in range(int(beats + .5))])); super().b(bpm, P, C, beats, to, g, gc)
        assert abs(grid[-1][0] + sum(grid[-1][2]) - s.t) < 1e-9
    def rest(s, sec): grid.append((s.t, 1, [sec])); super().rest(sec)
promo_duet.Duet = Logged
s = promo_duet.duet(); os.makedirs(WORK, exist_ok=True); script = os.path.join(WORK, 'script.txt'); write_script(s, script)
subprocess.run([EXE, script, 'state', WORK], check=True)

tempo, knots, q = [], [], 0.0  # tempo: (秒, BPM, 拍子の分子, 分母)。knots: (秒, 4 分音符の数)
for t0, beats, lens in grid:
    t = t0; num, den = (int(beats), 4) if beats == int(beats) else (int(beats * 2), 8)
    for i, sec in enumerate(lens):
        n = min(1, beats - i); tempo.append((t, 60 * n / sec, (num, den) if i == 0 else None)); knots.append((t, q)); t += sec; q += n
knots.append((t, q))
slim, last, sig = [], None, None
for t, bpm, ts in tempo:  # 変わったところだけ残す
    ts = ts if ts != sig else None
    if ts or last is None or abs(bpm - last) > 1e-6: slim.append((t, bpm, ts))
    last, sig = bpm, ts or sig
def quarter(t):
    import bisect
    i = min(len(knots) - 2, max(0, bisect.bisect_right([k[0] for k in knots], t) - 1)); (a, x), (b, y) = knots[i], knots[i + 1]
    return x + (t - a) * (y - x) / (b - a)

# ---- 音色とつまみの動き ----
names = {}
for w in 'PC':
    who = 'Collins' if w == 'P' else 'Thompson'
    label = dict(k='Kick', K='Kick 2', x='Rim', s='Snare', e='Sticks', h='Closed Hat', p='Pedal Hat', o='Open Hat', c='Crash 1', C='Crash 2', d='Ride', b='Ride Cup', z='Splash', Z='China', m='Stool', n='Stool Edge', q='Gong Bass', **{f't{i}': f'Tom {i}' for i in range(1, 7)})
    for n, i in promo_duet.PADS[w].items(): names[i] = label[n]
raw = open(os.path.join(WORK, 'state.bin'), 'rb').read(); xml = raw[raw.index(b'<?xml'):raw.rindex(b'>') + 1].decode()
def state(kit):
    x = re.sub(r'kitName="[^"]*"', f'kitName="{kit}"', xml, count=1)
    for i, n in names.items(): x, k = re.subn(rf'(\bp{i + 1:02d}_name=)"[^"]*"', rf'\1"{n}"', x); assert k == 1
    x = x.encode(); body = b'VC2!' + struct.pack('<I', len(x)) + x + b'\0'
    old = [l.strip() for l in open(os.path.join(HERE, 'factory_state.txt')) if l.strip()]; chunk = base64.b64decode(''.join(old[1:-1])); tail = chunk[chunk.index(b'</RN64>') + 8:]  # 前後の決まった部分は、Reaper が書き出したものを使う
    first = struct.unpack('<I', chunk[:4])[0]; body += tail[:len(tail) - (len(chunk) - 8 - first)] if first < len(chunk) - 8 else tail; rest = chunk[8 + first:]
    data = struct.pack('<I', len(body)) + chunk[4:8] + body + rest
    head = bytearray(base64.b64decode(old[0])); i = head.rindex(struct.pack('<I', len(chunk))); head[i:i + 4] = struct.pack('<I', len(data))
    enc = base64.b64encode(data).decode(); return [base64.b64encode(head).decode()] + [enc[i:i + 128] for i in range(0, len(enc), 128)] + [old[-1]]
moves = {}
for line in open(os.path.join(WORK, 'moves.txt')):
    i, name, t0, t1, a, b = line.split(); moves.setdefault((int(i), name), []).append(tuple(map(float, (t0, t1, a, b))))

guid = lambda: '{' + str(uuid.UUID(int=random.getrandbits(128), version=4)).upper() + '}'
def envelopes():
    out = []
    for (i, name), list_ in sorted(moves.items()):
        pts = [(0, list_[0][2], 1)]
        for k, (t0, t1, a, b) in enumerate(list_):  # 形 1 = 次の点まで保つ、2 = ゆっくり始まりゆっくり終わる
            assert t0 >= pts[-1][0] - 1e-6, (name, t0, pts[-1])
            pts += [(t0, a, 2), (t1, b, 1)] if t1 > t0 else [(t0, b, 1)]
        out += [f'      <PARMENV {i}:{name} 0 1 {pts[0][1]:g}', f'        EGUID {guid()}', '        ACT 1 -1', '        VIS 0 1 1', '        LANEHEIGHT 0 0', '        ARM 0', '        DEFSHAPE 0 -1 -1'] + [f'        PT {t:.6f} {v:.7f} {shape}' for t, v, shape in pts] + ['      >']
    return out

# ---- MIDI: 部分ごとの項目 ----
def item(w, a, b, snap, title):
    base = quarter(a); hits = {}
    for t, name, v in s.ev:
        if name[0] == w and a <= t < b:
            key = (round((quarter(t) - base) * PPQ), s.note[name]); hits[key] = max(hits.get(key, 0), max(1, min(127, round(v * 127))))
    ev = []; at = {}
    for tick, n in sorted(hits): at.setdefault(n, []).append(tick)
    for n, ticks in at.items():
        for tick, after in zip(ticks, ticks[1:] + [10 ** 9]): ev += [(tick, 1, f'90 {n:02x} {hits[tick, n]:02x}'), (min(tick + 110, after - 1), 0, f'80 {n:02x} 00')]
    end = round((quarter(b) - base) * PPQ); ev = [(min(t, end - 1) if off == 0 else t, off, d) for t, off, d in ev]; now = 0
    out = ['    <ITEM', f'      POSITION {a:.9f}', f'      SNAPOFFS {snap - a:.9f}', f'      LENGTH {b - a:.9f}', '      LOOP 0', '      ALLTAKES 0', '      FADEIN 0 0 0', '      FADEOUT 0 0 0', '      MUTE 0 0', '      SEL 0',
           f'      IGUID {guid()}', f'      NAME "{title}"', '      VOLPAN 1 0 1 -1', '      SOFFS 0', '      PLAYRATE 1 1 0 -1 0 0.0025', '      CHANMODE 0', f'      GUID {guid()}', '      <SOURCE MIDI', f'        HASDATA 1 {PPQ} QN']
    for tick, _, data in sorted(ev): out.append(f'        E {tick - now} {data}'); now = tick
    return out + [f'        E {end - now} b0 7b 00', '      >', '    >'], len(hits)

def build(path, render=''):
    random.seed(64); end = s.end
    out = ['<REAPER_PROJECT 0.1 "7.86/win64" 1798468558 0', '  RIPPLE 0 0', '  GRID 3199 8 1 8 1 0 0 0', '  TIMEMODE 1 5 -1 30 0 0 -1 0', '  PANLAW 1', '  CURSOR 0', '  ZOOM 2.2 0 0', '  LOOP 0', f'  RENDER_FILE "{render}"', '  RENDER_PATTERN ""', '  RENDER_FMT 0 2 48000', '  RENDER_1X 0 0',
           f'  RENDER_RANGE 0 0 {end:.6f} 0 1000', '  SAMPLERATE 48000 0 0', '  <RENDER_CFG', '    ZXZhdxgAAQ==', '  >', f'  TEMPO {slim[0][1]:.10f} {slim[0][2][0]} {slim[0][2][1]} 0']
    out += ['  <TEMPOENVEX', f'    EGUID {guid()}', '    ACT 1 -1', '    VIS 1 0 1', '    LANEHEIGHT 0 0', '    ARM 0', '    DEFSHAPE 1 -1 -1'] + [f'    PT {t:.12f} {bpm:.10f} 1' + (f' {ts[1] << 16 | ts[0]} 0 1' if ts else '') for t, bpm, ts in slim] + ['  >']
    out += ['  <MASTERFXLIST', '    SHOW 0', '    LASTSEL 0', '    DOCKED 0', '    BYPASS 0 0 0', '    <JS loser/MGA_JSLimiterST ""', f'      0 200 100 {CEILING:g} ' + ' '.join('-' * 60), '    >', '    FLOATPOS 0 0 0 0', f'    FXID {guid()}', '    WAK 0 0', '  >']
    marks = [0] + s.marks[1:]
    for k, (t, n) in enumerate(zip(marks, s.names)): out.append(f'  MARKER {k + 1} {t:.9f} "{TITLES[n]}" 0')
    for w, title, (r, g, b) in PLAYERS:
        me = guid(); count = 0
        out += [f'  <TRACK {me}', f'    NAME "{title}"', f'    PEAKCOL {0x1000000 | r | g << 8 | b << 16}', '    BEAT -1', '    AUTOMODE 0', f'    VOLPAN {VOLUME} 0 -1 -1 1', '    MUTESOLO 0 0 0', '    IPHASE 0', '    ISBUS 0 0', '    SHOWINMIX 1 0.6667 0.5 1 0.5 0 0 0 0', '    SEL 0', '    REC 0 0 1 0 0 0 0 0', '    TRACKHEIGHT 0 0 0 0 0 0 0',
                '    NCHAN 2', '    FX 1', f'    TRACKID {me}', '    PERF 0', '    MIDIOUT -1 -1', '    MAINSEND 1 0', '    <FXCHAIN', '      SHOW 0', '      LASTSEL 0', '      DOCKED 0', '      BYPASS 0 0 0', '      <VST "VST3i: RN-64 (Etudes ouvertes)" RN-64.vst3 0 "" 1028922338{ABCDEF019182FAEB54796F73526E3634} ""']
        out += ['        ' + l for l in state('Duet')] + ['      >', '      FLOATPOS 0 0 0 0', f'      FXID {guid()}'] + envelopes() + ['      WAK 0 0', '    >']
        for k, n in enumerate(s.names):
            a = marks[k] - (LEAD if k else 0); b = marks[k + 1] - LEAD if k + 1 < len(marks) else end; rows, c = item(w, a, b, marks[k], TITLES[n]); out += rows; count += c
        out.append('  >'); assert count == sum(e[1][0] == w for e in s.ev), (w, count); print(title, count, 'notes')
    open(path, 'w', encoding='utf-8', newline='\r\n').write('\n'.join(out + ['>']) + '\n')
if __name__ == '__main__':
    build(os.path.join(HERE, 'RN-64 Duet.rpp')); print(len(slim), 'tempo points,', len(moves), 'moving knobs,', '%.1f s' % s.end)
    if len(sys.argv) > 1: build(os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]))
