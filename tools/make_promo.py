# RN-64 の紹介動画を作る: promo_solo.py の演奏を台本にし、RN64PromoRender で本物の音と画面を書き出し、ffmpeg で MP4 にまとめる。
# duet は、2 人の奏者のデュオ (promo_duet.py)。
# bozzio は、調律した巨大なキットの独奏 (promo_bozzio.py)。
# bigkit は、RN-64 を 2 台使う 128 パッドのキットの独奏 (promo_bigkit.py)。
# 使い方: python tools/make_promo.py short|long|duet|bozzio|bigkit <出力フォルダー> [--audio | --stills <秒ごと>] [--jobs N] [--no-panel]
# --no-panel は duet だけ。プラグインの画面を映さず、duet_nopanel として書き出す
import argparse, os, shutil, subprocess, sys, wave
from concurrent.futures import ThreadPoolExecutor
import numpy as np
from scipy.ndimage import maximum_filter1d, uniform_filter1d
from scipy.signal import resample_poly
from promo_solo import solo
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXE = os.path.join(ROOT, 'build', 'Release', 'RN64PromoRender.exe')
FPS, SR, LOW = 60, 48000, getattr(subprocess, 'BELOW_NORMAL_PRIORITY_CLASS', 0)

# ---- ドラムセットの並び (m)。奏者は原点で +y を向く。楽器: (x, y, z, 半径, 面の向き, 種類 0 太鼓・1 シンバル・2 輪だけ, 胴の深さ) ----
UP = (0, -.12, 1); FRONT = (0, -1, .02)
def tilt(x, y, a=.35): return (-a * x, -a * y, 1)  # 奏者の方へ傾ける
def drum(x, y, z, r, d, n=None): return (x, y, z, r, n or tilt(x, y), 0, d)
def cym(x, y, z, r, n=None): return (x, y, z, r, n or tilt(x, y, .22), 1, 0)
def hats(x, y, z): return dict(p=cym(x, y, z, .17, (0, 0, 1)), h=cym(x, y, z + .035, .17, (0, 0, 1)), o=cym(x, y, z + .075, .172, (0, 0, 1)))
def tubes(x, y, z):
    return {f'u{i}': drum(x + .175 * ((i - 1) % 4) + (.09 if i > 4 else 0), y + (.17 if i > 4 else 0) + .05 * ((i - 1) % 4), z + (.08 if i > 4 else 0), .078, .5 - .035 * i, (.1, -.35, 1)) for i in range(1, 9)}
KITS = [
    dict(k=drum(.1, .92, .32, .29, .42, FRONT), r=drum(-.1, .42, .64, .18, .10, UP), x=(-.1, .42, .655, .197, UP, 2, 0), t1=drum(-.13, .80, .88, .135, .2), t2=drum(.22, .82, .86, .155, .23),
         t3=drum(.56, .50, .62, .2, .36), t4=drum(.74, .08, .60, .21, .38), **hats(-.55, .52, .88), **tubes(-1.12, .86, .98), z=cym(.03, 1.12, 1.22, .13), C=cym(.52, 1.10, 1.24, .22), c=cym(-.42, 1.22, 1.32, .23), d=cym(.82, .74, 1.02, .27), b=cym(.82, .74, 1.05, .07)),
    dict(k=drum(.08, 1.0, .37, .36, .42, FRONT), s=drum(-.1, .42, .64, .19, .17, UP), x=(-.1, .42, .655, .207, UP, 2, 0), t2=drum(.10, .84, .90, .19, .28), t3=drum(.56, .48, .62, .22, .40), t4=drum(.80, -.02, .60, .25, .42),
         **hats(-.56, .50, .88), c=cym(-.42, 1.08, 1.26, .25), d=cym(.72, .92, 1.10, .31), g=cym(0, 1.95, 1.45, .52, FRONT), M=drum(-.92, .02, .66, .34, .42)),
    dict(k=drum(.30, 1.0, .32, .29, .42, (-.2, -1, .02)), K=drum(-.36, 1.0, .32, .29, .42, (.2, -1, .02)), s=drum(0, .42, .64, .18, .15, UP), r=drum(-.46, .22, .66, .15, .10), t0=drum(-.30, .76, .92, .125, .18), t1=drum(-.01, .80, .91, .14, .2), t2=drum(.31, .78, .89, .155, .22),
         t3=drum(.62, .58, .80, .18, .27), t4=drum(.80, .18, .68, .21, .32), q=drum(1.22, -.18, .80, .31, .3), **hats(-.60, .56, .92), **tubes(-1.22, .84, 1.0), w=cym(.15, 1.02, 1.06, .05),
         C=cym(.42, 1.20, 1.30, .22), c=cym(-.34, 1.24, 1.32, .23), z=cym(.04, 1.26, 1.22, .12), Z=cym(1.02, .80, 1.18, .24), d=cym(.98, .52, 1.04, .27), b=cym(.98, .52, 1.07, .07), g=cym(0, 2.0, 1.5, .55, FRONT))]

def hands(s):
    """打点ごとに、右手・左手を割り当てる。近い手・休んでいた手を選び、速い連打は交互にする。奏者が 2 人なら別々に"""
    if s.players:
        out = []
        for w in s.players: out += one_player(s, [e for e in s.ev if e[1][0] == w], s.timeline[w], w, 3 * s.players.index(w))
        return sorted(out, key=lambda q: q[0][0])
    if hasattr(s, 'kits'): return sorted(one_player(s, s.ev, s.timeline, '', 0), key=lambda q: q[0][0])
    return sorted(one_player(s, s.ev, [(-1, KITS[0]), (s.marks[1], KITS[1]), (s.marks[2], KITS[2])], '', 0), key=lambda q: q[0][0])

def one_player(s, ev, kits, who, shift):
    pos = [np.array([.32, .18, .95]), np.array([-.32, .18, .95])]; last = [-9., -9.]; out = []; fast = [9, 9]; i = crowd = tight = 0
    def where(n, t):
        k = [k for m, k in kits if t >= m][-1]; n = n[len(who):]
        for j in [k] + [kits[q][1] for q in (1, 2, 0) if q < len(kits)]:
            if n in j: return np.array(j[n][:3])
        return np.array([0, .5, .7])
    while i < len(ev):
        j = i
        while j < len(ev) and ev[j][0] - ev[i][0] < .022: j += 1
        group = [e for e in ev[i:j] if e[1] not in s.feet]; crowd += len(group) > 2
        out += [(e, 2 + shift) for e in ev[i:j] if e[1] in s.feet]
        def cost(h, e):
            p = where(e[1], e[0]); gap = max(.02, e[0] - last[h])
            return np.linalg.norm(p - pos[h]) / min(gap, .5) * .35 + max(0, .16 - gap) * 60 + max(0, (-p[0] if h == 0 else p[0]) - .25) * 1.2 + (0 if h == 0 else .08)
        if len(group) == 2:
            a, b = group; pick = [(a, 0), (b, 1)] if cost(0, a) + cost(1, b) <= cost(0, b) + cost(1, a) else [(b, 0), (a, 1)]
        else: pick = [(e, 0 if cost(0, e) <= cost(1, e) else 1) for e in group]
        for e, h in pick:
            if e[0] - last[h] > .02: fast[h] = min(fast[h], e[0] - last[h]); tight += e[0] - last[h] < .075
            pos[h] = where(e[1], e[0]); last[h] = e[0]; out.append((e, h + shift))
        i = j
    print('%s fastest same-hand interval: right %.0f ms, left %.0f ms (%d under 75 ms), more than two hands: %d' % (who, fast[0] * 1e3, fast[1] * 1e3, tight, crowd))
    return out

def write_script(s, path):
    kits = getattr(s, 'kits', KITS)
    rows = [f'place {k} {s.note[n] - 36} {x} {y} {z} {r} {a[0]:g} {a[1]:g} {a[2]:g} {kind} {d}' for k, kit in enumerate(kits) for n, (x, y, z, r, a, kind, d) in kit.items()]
    if not s.players and hasattr(s, 'ring'): rows.append(f'ring {s.ring}')
    if s.players:
        rows += ['ring 3.4'] + [f'seat {k} {i} {q[w][0]} {q[w][1]} {q[w][2]}' for k, q in enumerate(s.seats) for i, w in enumerate(s.players)] + [f'cool {p}' for p in range(32, 64)]
    rows += [c if c.startswith('choke') else '{} {:.5f} {}'.format(c.split(' ', 1)[0], max(0, t), c.split(' ', 1)[1]) for t, c in sorted(s.cmd, key=lambda q: q[0])]
    rows += [f'on {e[0]:.5f} {s.note[e[1]] - 36} {e[2]:.3f} {h}' for e, h in hands(s)] + [f'end {s.end:.4f}']
    open(path, 'w', encoding='utf-8').write('\n'.join(rows) + '\n')

def master(x, s, target=-17.0):
    """全体の音量をそろえるだけ: 1 つの倍率 + 先読みのピーク制限 (上限 -1 dB)。打撃の勢いを残すため、配信の基準 (-14) より控えめにする"""
    print('raw peak %.2f' % np.abs(x).max()); lufs = loudness(x); gain = 10 ** ((target - lufs) / 20); top = 10 ** (-1.2 / 20)
    for _ in range(3):
        y = x * gain; peak = np.abs(resample_poly(y, 4, 1, axis=0)).max(1).reshape(-1, 4).max(1); n = int(.004 * SR)
        need = np.minimum(1, top / np.maximum(peak, 1e-9)); g = -maximum_filter1d(-need, 2 * n + 1)
        rel = np.exp(-1 / (.08 * SR)); lg = np.empty_like(g); v = 1.0  # 戻りは 80 ms
        for i, q in enumerate(g): v = q if q < v else q + (v - q) * rel; lg[i] = v
        g = uniform_filter1d(lg, n); y *= g[:, None]; gain *= 10 ** ((target - loudness(y)) / 20 * .9)
    fade = int(1.4 * SR); y[-fade:] *= np.cos(np.linspace(0, np.pi / 2, fade))[:, None] ** 2
    print('loudness raw %.1f -> %.1f LUFS, limiter: max %.1f dB, working %.1f %% of the time (>1 dB)' % (lufs, loudness(y), 20 * np.log10(g.min()), 100 * (g < .89).mean()))
    m = [0] + s.marks[1:] + [s.end]
    print('per part LUFS', [round(loudness(y[int(a * SR):int(b * SR)]), 1) for a, b in zip(m, m[1:])])
    return y

def loudness(x):  # ITU-R BS.1770 (48 kHz)
    from scipy.signal import lfilter
    y = lfilter([1.53512485958697, -2.69169618940638, 1.19839281085285], [1, -1.69065929318241, .73248077421585], x, axis=0); y = lfilter([1, -2, 1], [1, -1.99004745483398, .99007225036621], y, axis=0)
    c = np.cumsum(np.vstack([[0, 0], y ** 2]), 0); n, h = int(.4 * SR), int(.1 * SR); i = np.arange(0, len(y) - n, h); p = ((c[i + n] - c[i]) / n).sum(1); L = -.691 + 10 * np.log10(p + 1e-12)
    p2 = p[L > -70]; r = -.691 + 10 * np.log10(p2.mean()) - 10; return -.691 + 10 * np.log10(p[(L > -70) & (L > r)].mean())

def main():
    a = argparse.ArgumentParser(); a.add_argument('which', choices=['short', 'long', 'duet', 'bozzio', 'bigkit']); a.add_argument('out'); a.add_argument('--audio', action='store_true'); a.add_argument('--stills', type=float); a.add_argument('--jobs', type=int, default=12); a.add_argument('--no-panel', action='store_true'); p = a; a = p.parse_args()
    if a.no_panel and a.which != 'duet': p.error('--no-panel works with duet only')
    name = a.which + ('_nopanel' if a.no_panel else '')
    work = os.path.join(a.out, name + '_work'); os.makedirs(work, exist_ok=True); script = os.path.join(work, 'script.txt')
    wav = os.path.join(work, 'audio.wav'); before = open(script, encoding='utf-8').read() if os.path.exists(script) and os.path.exists(wav) else None
    if a.which == 'duet': from promo_duet import duet
    if a.which == 'bozzio': from promo_bozzio import bozzio
    if a.which == 'bigkit': from promo_bigkit import bigkit
    s = duet(not a.no_panel) if a.which == 'duet' else bigkit() if a.which == 'bigkit' else bozzio() if a.which == 'bozzio' else solo(a.which == 'long'); write_script(s, script); print('%s: %.1f s, parts from %s' % (a.which, s.end, ['%.1f' % m for m in s.marks]))
    heard = lambda text: text and [q for q in text.split('\n') if q.split(' ')[0] in ('on', 'ramp', 'load', 'choke', 'pedal', 'end')]
    if heard(before) != heard(open(script, encoding='utf-8').read()):  # 音に関わる行が前と同じなら、音は作り直さない
        units = 1 + (max(s.note.values()) - 36 >= 64)  # 使う RN-64 の台数。2 台は並べて計算し、音を足す
        with ThreadPoolExecutor(units) as ex: list(ex.map(lambda u: subprocess.run([EXE, script, 'audio', work, str(u + 1)], check=True, creationflags=LOW), range(units)))
        x = sum(np.fromfile(os.path.join(work, f), '<f4').reshape(-1, 2).astype(float) for f in ('audio.f32', 'audio2.f32')[:units])
        y = master(x, s, -19.0 if a.which in ('duet', 'bozzio', 'bigkit') else -17.0)  # 2 台分の強打を抑えすぎないよう、デュオは低めにする
        q = (np.clip(y, -1, 1) * 8388607).round().astype('<i4').reshape(-1, 1).view('u1').reshape(-1, 4)[:, :3]
        with wave.open(wav, 'wb') as f: f.setnchannels(2); f.setsampwidth(3); f.setframerate(SR); f.writeframes(q.tobytes())
    if a.audio: return
    total = int(s.end * FPS); ff = shutil.which('ffmpeg') or 'ffmpeg'; raw = [ff, '-v', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'bgr24', '-s', '1920x1080', '-r', str(FPS), '-i', '-']
    def run(args, enc):
        p = subprocess.Popen([EXE, script, 'frames', work, *map(str, args)], stdout=subprocess.PIPE, creationflags=LOW); e = subprocess.run(raw + enc, stdin=p.stdout, creationflags=LOW); p.stdout.close()
        if p.wait() or e.returncode: raise SystemExit(f'failed at frame {args}')
    if a.stills:
        step = int(a.stills * FPS); n = (total + step - 1) // step
        run((0, total, step), ['-vf', f'scale=640:-1,tile=5x{(n + 4) // 5}', '-frames:v', '1', os.path.join(a.out, name + '_stills.png')]); return
    size = FPS * 6; parts = [(i, min(total, i + size)) for i in range(0, total, size)]; names = [os.path.join(work, f'part{i:03d}.mp4') for i in range(len(parts))]
    enc = ['-vf', 'scale=out_color_matrix=bt709:out_range=tv,format=yuv420p', '-colorspace', 'bt709', '-color_primaries', 'bt709', '-color_trc', 'bt709', '-c:v', 'libx264', '-preset', 'medium', '-crf', '17', '-threads', '2']
    with ThreadPoolExecutor(a.jobs) as ex: list(ex.map(lambda q: run(q[0], enc + [q[1]]), zip(parts, names)))
    lst = os.path.join(work, 'parts.txt'); open(lst, 'w').write(''.join(f"file '{os.path.basename(n)}'\n" for n in names)); out = os.path.join(a.out, f'RN-64_intro_{name}.mp4')
    subprocess.run([ff, '-v', 'error', '-y', '-f', 'concat', '-safe', '0', '-i', lst, '-i', wav, '-map', '0:v', '-map', '1:a', '-c:v', 'copy', '-c:a', 'aac', '-b:a', '320k', '-shortest', '-movflags', '+faststart', out], check=True)
    for n in names: os.remove(n)
    print(out, os.path.getsize(out) // 1000000, 'MB')

if __name__ == '__main__': main()
