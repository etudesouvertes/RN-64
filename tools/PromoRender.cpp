// 紹介動画の書き出し: 台本どおりに本物の RN-64 を鳴らし、各パッドの揺れを使って画面を描く。tools/make_promo.py から使う。
// 奏者は 2 人まで (hit の手の番号 0〜2 が 1 人目、3〜5 が 2 人目)。
// パッドの番号が 64 以上の台本では、RN-64 を 2 台使う (64〜127 が 2 台目。2 台の間は共鳴しない)。
// 使い方: PromoRender <台本> audio <出力フォルダー> [台]     audio.f32 (48 kHz、ステレオ) と motion.f32 (コマごとの 64 パッドの揺れ)。2 台目は audio2.f32 と motion2.f32
//         PromoRender <台本> state <出力フォルダー>          state.bin (始めの音色) と moves.txt (その後のつまみの動き。値は 0〜1)。demo/make_duet.py から使う
//         PromoRender <台本> frames <出力フォルダー> <始め> <終わり> [間隔]   コマ (1920×1080 BGR) を標準出力へ
// 画面は 2 種類: cam = 64 パッドの輪とドラムセットの立体図、ui = 本物のプラグイン画面に寄ったもの
#include "PluginProcessor.h"
#define private public  // 画面のタイマー・面の切り替えを、時計を待たずに直接呼ぶため (この道具の中だけ)
#include "PluginEditor.h"
#undef private
#include "../Source/PluginEditor.cpp"
#include <cstdio>
#include <fcntl.h>
#include <io.h>
#include <fstream>
#include <map>
#include <sstream>

namespace {
constexpr double SR = 48000, FPS = 60;
constexpr int W = 1920, H = 1080, B = 64, UNIT = 64, N = 2 * UNIT;  // UNIT: 1 台のパッドの数、N: 2 台分
constexpr float PI = 3.14159265f;

struct V { float x = 0, y = 0, z = 0; };
V operator+ (V a, V b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
V operator- (V a, V b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
V operator* (V a, float k) { return { a.x * k, a.y * k, a.z * k }; }
float dot (V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V cross (V a, V b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
V unit (V a) { return a * (1 / std::sqrt (std::max (1e-9f, dot (a, a)))); }
V mix (V a, V b, float k) { return a + (b - a) * k; }
float ease (double x) { x = std::clamp (x, 0.0, 1.0); return (float) (x * x * (3 - 2 * x)); }

struct Hit { double t; int pad; float vel; int hand; };             // hand: 0 右、1 左、2 足。2 人目は +3
struct Ramp { double t0, t1; juce::String id; float to, from = 0; };
struct Shot { double t; bool ui; std::array<float, 12> c; int pad; std::string view; };
struct Morph { double t0, t1; int kit; };
struct Foot { double t0, t1; float to; };                            // ハイハットのペダル (0 開き、1 閉じ)
struct Place { bool on = false; V c, n { 0, 0, 1 }; float r = 0.075f, depth = 0; int kind = 2; };  // kind: 0 太鼓、1 シンバル、2 輪だけ
struct Seat { V at; float turn = 0; };                              // 奏者の場所と向き (度。0 = +y、90 = +x)
struct Script
{
    std::vector<Hit> hits; std::vector<Ramp> ramps; std::vector<Shot> shots; std::vector<Morph> morphs; std::vector<std::pair<double, int>> styles, rooms;
    std::vector<Foot> feet; std::vector<Morph> bare; std::vector<std::pair<int, int>> loads, chokes; std::array<std::array<Place, N>, 3> place; double end = 0;
    std::array<std::array<Seat, 2>, 3> seat {}; std::array<bool, N> cool {}; int players = 1, pads = UNIT; float ring = 2.15f;
};

Script read (const char* path)
{
    Script s; std::ifstream f (path); std::string line;
    while (std::getline (f, line))
    {
        std::istringstream i (line); std::string c; double t; i >> c >> t;
        if (c == "on") { Hit h { t, 0, 0, 0 }; i >> h.pad >> h.vel >> h.hand; s.hits.push_back (h); }
        else if (c == "ramp") { double d; std::string id; float v; i >> d >> id >> v; s.ramps.push_back ({ t, t + d, id.c_str(), v }); }
        else if (c == "cam") { Shot q { t, false, {}, 0, {} }; for (auto& x : q.c) i >> x; s.shots.push_back (q); }
        else if (c == "ui") { Shot q { t, true, {}, 0, {} }; i >> q.pad >> q.view; s.shots.push_back (q); }
        else if (c == "morph") { double d; int k; i >> d >> k; s.morphs.push_back ({ t, t + d, k }); }
        else if (c == "bare") { double d; int k; i >> d >> k; s.bare.push_back ({ t, t + d, k }); }
        else if (c == "pedal") { double d; float v; i >> d >> v; s.feet.push_back ({ t, t + d, v }); }
        else if (c == "style") { int k; i >> k; s.styles.push_back ({ t, k }); }
        else if (c == "load") { int a, b; i >> a >> b; s.loads.push_back ({ a, b }); }
        else if (c == "choke") { int g; i >> g; s.chokes.push_back ({ (int) t, g }); }
        else if (c == "cool") s.cool[(size_t) t] = true;  // 青く光らせるパッド (2 人目)
        else if (c == "ring") s.ring = (float) t;
        else if (c == "seat") { int d; i >> d; auto& q = s.seat[(size_t) t][(size_t) d]; i >> q.at.x >> q.at.y >> q.turn; s.players = std::max (s.players, d + 1); }
        else if (c == "end") s.end = t;
        else if (c == "place") { int k = (int) t, p; i >> p; auto& q = s.place[(size_t) k][(size_t) p]; q.on = true; i >> q.c.x >> q.c.y >> q.c.z >> q.r >> q.n.x >> q.n.y >> q.n.z >> q.kind >> q.depth; q.n = unit (q.n); }
        else { std::fprintf (stderr, "? %s\n", line.c_str()); std::exit (1); }
    }
    for (auto& h : s.hits) if (h.pad >= UNIT) s.pads = N;
    return s;
}

struct Params
{
    RN64Processor& p; Script& s; std::vector<Ramp> ramps; std::map<juce::String, float> now;
    Params (RN64Processor& pr, Script& sc, int unit = 0) : p (pr), s (sc)
    {
        for (auto [a, b] : s.loads) if (a / UNIT == unit) p.loadFactoryPad (a % UNIT, b);
        for (auto [a, g] : s.chokes) if (a / UNIT == unit) p.setPadChoke (a % UNIT, g);
        for (auto r : s.ramps)  // p65_ 〜 p128_ は 2 台目のパッド、「1:」「2:」で始まる全体のつまみは片方の台だけ
        {
            if (r.id[0] == 'p' && juce::CharacterFunctions::isDigit (r.id[1]))
            {
                const int pad = r.id.substring (1).getIntValue() - 1; if (pad / UNIT != unit) continue;
                r.id = "p" + juce::String (pad % UNIT + 1).paddedLeft ('0', 2) + r.id.fromFirstOccurrenceOf ("_", true, false);
            }
            else if (r.id[1] == ':') { if (r.id[0] != '1' + unit) continue; r.id = r.id.substring (2); }
            ramps.push_back (r);
        }
        for (auto& r : ramps)
        {
            auto* q = p.apvts.getParameter (r.id);
            if (q == nullptr) { std::fprintf (stderr, "no parameter %s\n", r.id.toRawUTF8()); std::exit (1); }
            r.to = q->convertTo0to1 (r.to);
            r.from = now.count (r.id) ? now[r.id] : q->getValue();
            now[r.id] = r.to;
        }
        now.clear();
    }
    void at (double t)
    {
        for (auto& r : ramps)
        {
            if (t < r.t0) continue;
            const float v = t >= r.t1 ? r.to : r.from + (r.to - r.from) * ease ((t - r.t0) / (r.t1 - r.t0));
            pending[r.id] = v;
        }
        for (auto& [id, v] : pending) if (! now.count (id) || now[id] != v) { now[id] = v; p.apvts.getParameter (id)->setValueNotifyingHost (v); }
        pending.clear();
        float foot = 0; for (auto& f : s.feet) if (t >= f.t0) foot += (f.to - foot) * (t >= f.t1 ? 1.0f : ease ((t - f.t0) / (f.t1 - f.t0)));
        p.hatPedal = foot;
    }
    std::map<juce::String, float> pending;
};

int audio (Script& s, const juce::File& dir, int unit)
{
    RN64Processor p; p.setPlayConfigDetails (0, 2, SR, B);
    Params prm (p, s, unit); prm.at (0); const juce::String tail = (unit ? "2.f32" : ".f32");
    p.prepareToPlay (SR, B);
    auto* fa = std::fopen (dir.getChildFile ("audio" + tail).getFullPathName().toRawUTF8(), "wb");
    auto* fm = std::fopen (dir.getChildFile ("motion" + tail).getFullPathName().toRawUTF8(), "wb");
    juce::AudioBuffer<float> b (2, B);
    const auto total = (juce::int64) (s.end * SR);
    size_t k = 0; int frame = 0;
    for (juce::int64 at = 0; at < total; at += B)
    {
        prm.at (at / SR);
        juce::MidiBuffer m;
        for (; k < s.hits.size() && s.hits[k].t * SR < (double) (at + B); ++k)
            if (s.hits[k].pad / UNIT == unit) m.addEvent (juce::MidiMessage::noteOn (10, p.padNote (s.hits[k].pad % UNIT), s.hits[k].vel), std::max (0, (int) (s.hits[k].t * SR - (double) at)));
        p.processBlock (b, m);
        float o[2 * B]; for (int i = 0; i < B; ++i) { o[2 * i] = b.getSample (0, i); o[2 * i + 1] = b.getSample (1, i); }
        std::fwrite (o, 4, 2 * B, fa);
        while (frame / FPS <= (double) (at + B) / SR) { float g[UNIT]; for (int i = 0; i < UNIT; ++i) g[i] = p.motion[(size_t) i].load(); std::fwrite (g, 4, UNIT, fm); ++frame; }
    }
    std::fclose (fa); std::fclose (fm);
    return 0;
}

int state (Script& s, const juce::File& dir)
{
    RN64Processor p; Params prm (p, s);
    constexpr double start = 0.7;  // 台本は、最初の 1 打の前 (0.6 秒) に音色を決める
    prm.at (start);
    juce::MemoryBlock m; p.getStateInformation (m);
    if (! dir.getChildFile ("state.bin").replaceWithData (m.getData(), m.getSize())) return 1;
    juce::String out;
    for (auto& r : prm.ramps)
        if (r.t0 > start) out << p.apvts.getParameter (r.id)->getParameterIndex() << " " << r.id << " " << juce::String (r.t0, 5) << " " << juce::String (r.t1, 5) << " " << juce::String (r.from, 6) << " " << juce::String (r.to, 6) << "\n";
    return dir.getChildFile ("moves.txt").replaceWithText (out) ? 0 : 1;
}

// ---- 描画: 光を足していく画布と、奥から手前への塗り ----
struct Canvas
{
    std::vector<float> c = std::vector<float> ((size_t) W * H * 3);
    void add (int x, int y, const V& k, float a) { if (x < 0 || y < 0 || x >= W || y >= H) return; float* p = &c[(size_t) (y * W + x) * 3]; p[0] += k.z * a; p[1] += k.y * a; p[2] += k.x * a; }
    void line (float x0, float y0, float x1, float y1, V k, float w)
    {
        if (std::max (x0, x1) < -9 || std::min (x0, x1) > W + 9 || std::max (y0, y1) < -9 || std::min (y0, y1) > H + 9) return;
        const bool steep = std::abs (y1 - y0) > std::abs (x1 - x0);
        if (steep) { std::swap (x0, y0); std::swap (x1, y1); }
        if (x0 > x1) { std::swap (x0, x1); std::swap (y0, y1); }
        const float dx = x1 - x0, slope = dx > 1e-4f ? (y1 - y0) / dx : 0, half = 0.5f * w * std::sqrt (1 + slope * slope);
        for (int i = std::max (-2, (int) std::floor (x0)); i <= std::min ((steep ? H : W) + 1, (int) std::floor (x1)); ++i)
        {
            const float cover = std::clamp (std::min ((float) i + 1, x1) - std::max ((float) i, x0), 0.0f, 1.0f);
            if (cover <= 0) continue;
            const float m = y0 + slope * (std::clamp ((float) i + 0.5f, x0, x1) - x0);
            for (int j = (int) std::floor (m - half - 0.5f); j <= (int) std::floor (m + half + 0.5f); ++j)
            {
                const float a = cover * std::clamp (std::min ((float) j + 1, m + half) - std::max ((float) j, m - half), 0.0f, 1.0f);
                if (a > 0) { if (steep) add (j, i, k, a); else add (i, j, k, a); }
            }
        }
    }
    void fill (const std::vector<std::array<float, 2>>& p, V k, float a)
    {
        float lo = 1e9f, hi = -1e9f; for (auto& q : p) { lo = std::min (lo, q[1]); hi = std::max (hi, q[1]); }
        for (int y = std::max (0, (int) std::ceil (lo - 0.5f)); y <= std::min (H - 1, (int) std::floor (hi - 0.5f)); ++y)
        {
            const float yy = (float) y + 0.5f; float l = 1e9f, r = -1e9f;  // 凸な形だけを塗る
            for (size_t i = 0; i < p.size(); ++i)
            {
                auto& u = p[i]; auto& v = p[(i + 1) % p.size()];
                if ((u[1] <= yy) == (v[1] <= yy)) continue;
                const float x = u[0] + (v[0] - u[0]) * (yy - u[1]) / (v[1] - u[1]); l = std::min (l, x); r = std::max (r, x);
            }
            for (int x = std::max (0, (int) std::ceil (l - 0.5f)); x <= std::min (W - 1, (int) std::floor (r - 0.5f)); ++x)
            {
                float* q = &c[(size_t) (y * W + x) * 3];
                q[0] += (k.z - q[0]) * a; q[1] += (k.y - q[1]) * a; q[2] += (k.x - q[2]) * a;
            }
        }
    }
    void glow (float x, float y, float r, V k)
    {
        for (int j = (int) (y - r); j <= (int) (y + r); ++j) for (int i = (int) (x - r); i <= (int) (x + r); ++i)
        { const float d = std::hypot ((float) i - x, (float) j - y) / r; if (d < 1) add (i, j, k, (1 - d) * (1 - d) * (1 - d)); }
    }
    // にじみ: 4 分の 1 に縮め、箱でならしたものを 2 種類足す
    void bloom()
    {
        constexpr int w = W / 4, h = H / 4; std::vector<float> s ((size_t) w * h * 3), t;
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) for (int k = 0; k < 3; ++k)
        { float a = 0; for (int j = 0; j < 4; ++j) for (int i = 0; i < 4; ++i) a += std::min (3.0f, c[(size_t) ((y * 4 + j) * W + x * 4 + i) * 3 + (size_t) k]); s[(size_t) (y * w + x) * 3 + (size_t) k] = a / 16; }
        auto blur = [&] (std::vector<float>& q, int r)
        {
            t = q;
            auto pass = [&] (const std::vector<float>& a, std::vector<float>& b, int n, int m, int sn, int sm)
            {
                for (int y = 0; y < m; ++y) for (int k = 0; k < 3; ++k)
                {
                    float sum = 0; auto at = [&] (int i) { return a[(size_t) ((y * sm + std::clamp (i, 0, n - 1) * sn) * 3 + k)]; };
                    for (int i = -r; i <= r; ++i) sum += at (i);
                    for (int i = 0; i < n; ++i) { b[(size_t) ((y * sm + i * sn) * 3 + k)] = sum / (float) (2 * r + 1); sum += at (i + r + 1) - at (i - r); }
                }
            };
            for (int i = 0; i < 2; ++i) { pass (q, t, w, h, 1, w); pass (t, q, h, w, w, 1); }
        };
        auto a = s, b = s; blur (a, 3); blur (b, 16);
        for (int y = 0; y < H; ++y)
        {
            const float fy = std::clamp (((float) y + 0.5f) / 4 - 0.5f, 0.0f, (float) h - 1.001f); const int iy = (int) fy; const float v = fy - (float) iy;
            for (int x = 0; x < W; ++x)
            {
                const float fx = std::clamp (((float) x + 0.5f) / 4 - 0.5f, 0.0f, (float) w - 1.001f); const int ix = (int) fx; const float u = fx - (float) ix;
                for (int k = 0; k < 3; ++k)
                {
                    auto g = [&] (int i, int j) { const size_t q = (size_t) ((iy + j) * w + ix + i) * 3 + (size_t) k; return 0.55f * a[q] + 0.6f * b[q]; };
                    c[(size_t) (y * W + x) * 3 + (size_t) k] += (g (0, 0) * (1 - u) + g (1, 0) * u) * (1 - v) + (g (0, 1) * (1 - u) + g (1, 1) * u) * v;
                }
            }
        }
    }
};

constexpr int RINGS = 7, SEG = 60;
struct Shapes
{
    float z[4][RINGS + 1][SEG], plate[3][RINGS + 1][SEG];
    Shapes()
    {
        for (int i = 0; i <= RINGS; ++i) for (int j = 0; j < SEG; ++j)
        {
            const double r = (double) i / RINGS, a = 2 * PI * j / SEG;
            z[0][i][j] = (float) std::cyl_bessel_j (0, 2.4048 * r); z[1][i][j] = (float) (1.72 * std::cyl_bessel_j (1, 3.8317 * r) * std::cos (a - 0.6));
            z[2][i][j] = (float) (2.05 * std::cyl_bessel_j (2, 5.1356 * r) * std::cos (2 * a)); z[3][i][j] = (float) std::cyl_bessel_j (0, 5.5201 * r);
            plate[0][i][j] = (float) (r * r * std::cos (2 * a)); plate[1][i][j] = (float) (r * r * r * std::cos (3 * a + 0.5)); plate[2][i][j] = (float) (r * std::cos (a - 1.2));
        }
    }
};

struct Scene
{
    Script& s; const std::vector<float>& motion; Canvas& cv; Shapes shapes;
    V eye, right, up, fwd; float focal = 1;
    std::array<Place, N> now;
    static constexpr V kInkC { 0.80f, 0.86f, 0.92f }, kGlowC { 1.0f, 0.46f, 0.13f }, kBrass { 1.0f, 0.78f, 0.42f }, kCool { 0.16f, 0.58f, 1.0f }, kSteel { 0.52f, 0.82f, 1.0f };
    std::array<Seat, 2> seats {};
    std::array<V, N> tone;  // 光の色。1 人のときは画面のパッドと同じ色分け、2 人のときは人ごとの色

    std::array<float, 3> project (V p) const { p = p - eye; const float d = std::max (0.05f, dot (p, fwd)); return { W * 0.5f + focal * dot (p, right) / d, H * 0.5f - focal * dot (p, up) / d, d }; }
    void line3 (V a, V b, V k, float w) { if (dot (a - eye, fwd) < 0.1f || dot (b - eye, fwd) < 0.1f) return; auto p = project (a), q = project (b); cv.line (p[0], p[1], q[0], q[1], k, w); }

    V home (int i) const { const float a = 2 * PI * ((float) i + 0.5f) / (float) s.pads; return { s.ring * std::sin (a), 0.65f + s.ring * std::cos (a), 0 }; }
    Place at (int kit, int i) const { auto p = s.place[(size_t) kit][(size_t) i]; if (! p.on) { p = {}; p.c = home (i); p.r *= s.ring / 2.15f; } return p; }
    void layout (double t)
    {
        for (int i = 0; i < s.pads; ++i)
        {
            int kit = 0; Place p = at (0, i);
            // 始まり: 輪の中から最初のキットが立ち上がる
            const auto blend = [&] (const Place& a, const Place& b, double t0, double t1)
            {
                const double late = 0.45 * (i * 37 % s.pads) / (double) s.pads, k = ((t - t0) / (t1 - t0) - late) / 0.55;
                const float e = ease (k); if (e <= 0) return a; if (e >= 1) return b;
                Place q = e < 0.5f ? a : b; q.c = mix (a.c, b.c, e); q.c.z += 0.35f * std::sin (PI * e) * (a.on == b.on ? 0.3f : 1.0f); q.n = unit (mix (a.n, b.n, e)); q.r = a.r + (b.r - a.r) * e; q.depth = a.depth + (b.depth - a.depth) * e; q.on = a.on || b.on; return q;
            };
            for (auto& m : s.morphs) { if (t >= m.t0) p = blend (at (kit, i), at (m.kit, i), m.t0, m.t1); kit = m.kit; if (t < m.t1) break; }
            now[(size_t) i] = p;
        }
    }
    void seating (double t)
    {
        int kit = 0; seats = s.seat[0];
        for (auto& m : s.morphs)
        {
            if (t < m.t0) break;
            const float e = ease ((t - m.t0) / (m.t1 - m.t0));
            for (size_t d = 0; d < 2; ++d) { auto &a = s.seat[(size_t) kit][d], &b = s.seat[(size_t) m.kit][d]; seats[d] = { mix (a.at, b.at, e), a.turn + (b.turn - a.turn) * e }; }
            kit = m.kit;
        }
    }
    float level (int frame, int pad) const { const size_t n = (size_t) s.pads, q = (size_t) std::clamp (frame, 0, (int) (motion.size() / n) - 1) * n + (size_t) pad; return motion[q] / 6.0f; }

    void draw (double t, int frame, const std::array<float, 12>& c, double k)
    {
        const float e = (float) k; std::array<float, 6> q; for (size_t i = 0; i < 6; ++i) q[i] = c[i] + (c[i + 6] - c[i]) * e;
        const float az = q[0] * PI / 180, el = q[1] * PI / 180; const V aim { q[3], q[4], q[5] };
        eye = aim + V { std::sin (az) * std::cos (el), -std::cos (az) * std::cos (el), std::sin (el) } * q[2];
        fwd = unit (aim - eye); right = unit (cross (fwd, { 0, 0, 1 })); up = cross (right, fwd); focal = 1.45f * H * 0.8f;

        // 背景: キットごとに少しだけ色みを変える
        static constexpr V tint[3] { { 0.010f, 0.030f, 0.038f }, { 0.040f, 0.016f, 0.008f }, { 0.018f, 0.016f, 0.044f } };
        V bg = tint[0]; double since = 0; for (auto& [ts, st] : s.styles) if (t >= ts) { since = ease ((t - ts) / 2); bg = mix (bg, tint[st], (float) since); }
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x)
        {
            const float u = ((float) x / W - 0.5f) * 1.5f, v = ((float) y / H - 0.55f) * 1.5f, a = 0.35f + 0.95f * std::exp (-2.2f * (u * u + v * v)); float* p = &cv.c[(size_t) (y * W + x) * 3];
            p[0] = bg.z * a; p[1] = bg.y * a; p[2] = bg.x * a;
        }
        layout (t); seating (t);
        for (int j = 0; j < 180; ++j) { auto w = [&] (int m) { const float a = 2 * PI * (float) m / 180; return V { s.ring * std::sin (a), 0.65f + s.ring * std::cos (a), 0 }; }; line3 (w (j), w (j + 1), kInkC * 0.055f, 1.2f); }

        // 最後に叩かれた時刻と強さ
        std::array<double, N> last; last.fill (-9); std::array<float, N> vel {};
        for (auto& h : s.hits) { if (h.t > t) break; last[(size_t) h.pad] = h.t; vel[(size_t) h.pad] = h.vel; }

        std::array<int, N> order; for (int i = 0; i < N; ++i) order[(size_t) i] = i;
        std::array<float, N> far; for (int i = 0; i < s.pads; ++i) far[(size_t) i] = dot (now[(size_t) i].c - eye, fwd) + (now[(size_t) i].c.z < 0.05f ? 9.0f : 0.0f);
        std::sort (order.begin(), order.begin() + s.pads, [&] (int a, int b) { return far[(size_t) a] > far[(size_t) b]; });
        links (t, frame, last, vel);
        for (int j = 0; j < s.pads; ++j) { const int i = order[(size_t) j]; body (i, t, frame, last[(size_t) i], vel[(size_t) i]); }
        sticks (t);
        cv.bloom();
    }

    // 叩いたパッドから、実際に揺らされたパッドへの線。明るさは、相手の今の揺れの大きさ
    void links (double t, int frame, const std::array<double, N>& last, const std::array<float, N>& vel)
    {
        for (int a = 0; a < s.pads; ++a)
        {
            const double dt = t - last[(size_t) a]; if (dt < 0 || dt > 0.6) continue;
            for (int b = a / UNIT * UNIT; b < a / UNIT * UNIT + UNIT; ++b)  // 共鳴するのは同じ台の中だけ
            {
                if (a == b || t - last[(size_t) b] < 0.35) continue;
                const float g = 1 + std::log10 (std::max (1e-6f, level (frame, b))) / 3; if (g < 0.12f) continue;
                const float amount = vel[(size_t) a] * g * g * std::exp (-(float) dt / 0.16f) * 0.5f; if (amount < 0.004f) continue;
                const V p = now[(size_t) a].c, q = now[(size_t) b].c, m = (p + q) * 0.5f + V { 0, 0, 0.12f + 0.12f * std::sqrt (dot (p - q, p - q)) };
                V before = p; const float head = (float) dt / 0.22f;
                for (int i = 1; i <= 20; ++i)
                {
                    const float u = (float) i / 20; const V x = p * ((1 - u) * (1 - u)) + m * (2 * u * (1 - u)) + q * (u * u);
                    const float d = (u - head) * 5; line3 (before, x, tone[(size_t) a] * (amount * (0.35f + 1.6f * std::exp (-d * d))), 1.3f); before = x;
                }
            }
        }
    }

    void body (int i, double t, int frame, double hitAt, float hitVel)
    {
        const auto& p = now[(size_t) i]; const float amp = std::min (1.5f, level (frame, i)), g = std::clamp (1 + std::log10 (std::max (1e-6f, amp)) / 3, 0.0f, 1.0f);
        const float since = (float) (t - hitAt), flash = since >= 0 ? hitVel * std::exp (-since / 0.09f) : 0.0f;
        const bool metal = p.kind == 1; const float nearness = std::clamp (3.4f * s.ring / 2.15f / std::max (1.0f, dot (p.c - eye, fwd)), 0.45f, 1.5f);
        V n = p.n;
        if (metal && since >= 0) n = unit (n + V { 0.0f, 1, 0 } * (0.28f * hitVel * std::exp (-since / 0.7f) * std::sin (since * 13)));  // 叩かれたシンバルの傾き
        const V u = unit (cross (std::abs (n.x) < 0.9f ? V { 1, 0, 0 } : V { 0, 0, 1 }, n)), v = cross (n, u);
        const float speed = std::sqrt (0.2f / std::max (0.08f, p.r)), size = p.r * (metal ? 0.16f : 0.42f) * std::pow (amp, 0.55f);
        std::array<float, 4> m; const std::array<float, 4> hz { 8, 11.3f, 14.7f, 17.9f }, w { 0.75f, 0.5f, 0.35f, 0.3f };
        const float ph = since >= 0 ? since : (float) t; for (size_t k = 0; k < 4; ++k) m[k] = size * w[k] * std::cos (2 * PI * hz[k] * speed * ph + (float) k * 0.4f);
        const int rings = p.kind == 2 ? 1 : RINGS;
        auto point = [&] (int r, int j)
        {
            j %= SEG; const float rr = p.r * (float) r / (float) rings, a = 2 * PI * (float) j / SEG; const int q = r * RINGS / rings;
            float z = 0; if (metal) { for (int k = 0; k < 3; ++k) z += 1.6f * m[(size_t) k] * shapes.plate[k][q][j]; z += p.r * 0.22f * (1 - (float) r / (float) rings) * (1 - (float) r / (float) rings); }  // カップのふくらみ
            else for (int k = 0; k < 4; ++k) z += m[(size_t) k] * shapes.z[k][q][j];
            return p.c + u * (rr * std::cos (a)) + v * (rr * std::sin (a)) + n * z;
        };
        const bool cool = s.cool[(size_t) i]; const V glow = tone[(size_t) i], brass = cool ? kSteel : kBrass, base = metal ? brass : kInkC;
        if (p.depth > 0.001f)  // 胴
        {
            const float ink = 0.13f * nearness; std::vector<std::array<float, 2>> quad (4);
            for (int pass = 0; pass < 2; ++pass)
                for (int j = 0; j < SEG; j += 2)
                {
                    const V a = point (rings, j), b = point (rings, j + 2), c = a - n * p.depth, d = b - n * p.depth, out = unit (a - p.c);
                    if ((dot (out, eye - a) > 0) != (pass == 1)) continue;
                    if (pass == 1) { size_t k = 0; for (auto& x : { a, b, d, c }) { auto s2 = project (x); quad[k++] = { s2[0], s2[1] }; } cv.fill (quad, V { 0.020f, 0.024f, 0.030f } + glow * (0.05f * g * g), 0.93f); }
                    line3 (c, d, base * (ink * (pass ? 1.2f : 0.35f)), 1.4f);
                    if (j % 10 == 0) line3 (a, c, base * (ink * (pass ? 0.8f : 0.2f)), 1.2f);
                }
        }
        std::vector<std::array<float, 2>> disc; disc.reserve (SEG); for (int j = 0; j < SEG; ++j) { auto x = project (point (rings, j)); disc.push_back ({ x[0], x[1] }); }
        const V heat = metal && s.players > 1 ? mix (glow, brass, 0.6f) : glow;
        cv.fill (disc, V { 0.016f, 0.019f, 0.024f } + heat * (0.20f * g * g + 0.30f * flash), p.kind == 2 && p.on ? 0.0f : metal ? 0.72f : 0.9f);
        const float rest = (p.on ? 0.20f : 0.12f) * nearness; const V hot = heat * (nearness * (0.95f * g * g + 0.9f * flash)) + (cool ? V { 0.7f, 0.88f, 1 } : V { 1, 0.85f, 0.7f }) * (0.5f * flash);
        for (int r = 1; r <= rings; ++r)
        {
            const bool rim = r == rings; const V k = rim ? base * (rest * 1.9f) + hot * 1.15f : base * (rest * 0.42f) + hot * (metal ? 0.38f : 0.5f);
            V a = point (r, 0); for (int j = 2; j <= SEG; j += 2) { const V b = point (r, j); line3 (a, b, k, rim ? 2.2f : 1.15f); a = b; }
        }
        if (p.kind != 2) for (int j = 0; j < SEG; j += 5)
        {
            const V k = base * (rest * 0.26f) + hot * 0.24f; V a = point (1, j); for (int r = 2; r <= rings; ++r) { const V b = point (r, j); line3 (a, b, k, 1.0f); a = b; }
        }
        // 打点から広がる輪
        if (since >= 0 && since < 0.25f && p.r > 0.06f && p.on)
        {
            const float rr = p.r * (0.25f + 3.4f * since), a = hitVel * (1 - since / 0.25f); V before = p.c + n * 0.012f + u * rr;
            if (rr < p.r * 1.25f) for (int j = 1; j <= 40; ++j) { const float x = 2 * PI * (float) j / 40; const V b = p.c + n * 0.012f + u * (rr * std::cos (x)) + v * (rr * std::sin (x)); line3 (before, b, (cool ? V { 0.6f, 0.82f, 1 } : V { 1, 0.8f, 0.6f }) * (0.9f * a * a), 2.0f); before = b; }
        }
    }

    // 見えない奏者のスティック。打点から打点へ、間の長さと次の強さに合わせて振り上げる
    void sticks (double t)
    {
        float bare = 0; for (auto& b : s.bare) if (t >= b.t0) bare = b.kit ? ease ((t - b.t0) / (b.t1 - b.t0)) : 1 - ease ((t - b.t0) / (b.t1 - b.t0));
        for (int limb = 0; limb < 2 * s.players; ++limb)
        {
            const int hand = limb % 2, who = limb / 2; const auto& seat = seats[(size_t) who]; const float turn = seat.turn * PI / 180, cs = std::cos (turn), sn = std::sin (turn);
            auto world = [&] (V p) { return seat.at + V { p.x * cs + p.y * sn, p.y * cs - p.x * sn, p.z }; };
            const Hit *a = nullptr, *b = nullptr; for (auto& h : s.hits) if (h.hand == hand + 3 * who) { if (h.t <= t) a = &h; else { b = &h; break; } }
            const float side = hand == 0 ? 1.0f : -1.0f; const V rest = world ({ 0.32f * side, 0.18f, 0.95f }), shoulder = world ({ 0.24f * side, -0.35f, 1.35f }), aside = world ({ 0.035f * side, 0, 0 }) - seat.at, elbow = world ({ 0.24f * side + 0.12f * side, -0.25f, 1.0f });
            auto spot = [&] (const Hit* h) { if (! h) return rest; const auto& p = now[(size_t) h->pad]; const bool edge = p.kind == 1; V to = shoulder - p.c; to = to - p.n * dot (to, p.n); return p.c + p.n * 0.015f + unit (to) * (p.r * (edge ? 0.72f : 0.22f)) + aside; };
            auto tip = [&] (double at)
            {
                const double t0 = a ? a->t : (b ? b->t - 1.2 : 0), t1 = b ? b->t : t0 + 1.4; const float gap = (float) (t1 - t0), x = (float) std::clamp ((at - t0) / std::max (0.02, t1 - t0), 0.0, 1.0);
                V p = mix (spot (a), b ? spot (b) : rest, ease (std::clamp (x * 1.15, 0.0, 1.0)));
                const float lift = std::min (0.55f, 0.06f + 0.9f * gap) * (b ? 0.45f + 0.75f * b->vel : 0.3f); p.z += lift * std::pow (std::sin (PI * std::pow (x, 1.25f)), 0.8f) * (1 - 0.35f * bare); return p;
            };
            for (int k = 7; k >= 0; --k)
            {
                const double at = std::max (t - k * 0.0045, a ? a->t : t - k * 0.0045); const V p = tip (at), dir = unit (elbow - p); const float light = k == 0 ? 1.0f : 0.16f * (1 - (float) k / 8);
                line3 (p, p + dir * (0.42f - 0.34f * bare), V { 0.95f, 0.92f, 0.86f } * (light * 0.8f), 3.4f + 6 * bare);
                if (k == 0) { auto q = project (p); cv.glow (q[0], q[1], (16 + 26 * bare) * 3 / q[2], V { 1, 0.9f, 0.75f } * 0.8f); }
            }
        }
    }
};

int frames (Script& s, const juce::File& dir, int from, int to, int step)
{
    const int units = s.pads / UNIT; std::vector<float> motion;
    for (int u = 0; u < units; ++u)
    {
        juce::MemoryBlock mb; dir.getChildFile (u ? "motion2.f32" : "motion.f32").loadFileAsData (mb);
        const size_t rows = mb.getSize() / 4 / UNIT; motion.resize (rows * (size_t) s.pads); const auto* from1 = static_cast<const float*> (mb.getData());
        for (size_t i = 0; i < rows; ++i) std::memcpy (&motion[i * (size_t) s.pads + (size_t) (u * UNIT)], from1 + i * UNIT, UNIT * 4);
    }
    RN64Processor p, p2; p.setPlayConfigDetails (0, 2, SR, B); Params prm (p, s), prm2 (p2, s, 1);
    std::unique_ptr<RN64Editor> ed;
    _setmode (_fileno (stdout), _O_BINARY);
    auto cv = std::make_unique<Canvas>(); auto scene = std::make_unique<Scene> (Scene { s, motion, *cv, {}, {}, {}, {}, {}, 1, {}, {}, {} });
    std::vector<unsigned char> out ((size_t) W * H * 3); juce::Random rnd (from + 1);
    for (int f = from; f < to; f += step)
    {
        const double t = f / FPS; size_t k = 0; while (k + 1 < s.shots.size() && s.shots[k + 1].t <= t + 1e-6) ++k;
        const auto& shot = s.shots[k]; const double t1 = k + 1 < s.shots.size() ? s.shots[k + 1].t : s.end, x = std::clamp ((t - shot.t) / std::max (0.1, t1 - shot.t), 0.0, 1.0);
        prm.at (t); if (units > 1) prm2.at (t);
        for (int i = 0; i < s.pads; ++i)
        {
            const auto q = soundColour (i < UNIT ? p : p2, i % UNIT); auto& v = scene->tone[(size_t) i];
            if (s.players > 1) v = s.cool[(size_t) i] ? Scene::kCool : Scene::kGlowC;
            else v = q == kPaper ? V { 0.95f, 0.90f, 0.80f } : q == kYellow ? V { 1.0f, 0.62f, 0.06f } : q == kViolet ? V { 0.50f, 0.34f, 1.0f } : q == kPink ? V { 1.0f, 0.36f, 0.62f } : V { 1.0f, 0.22f, 0.12f };
        }
        const float dim = ease (t / 0.6) * (1 - ease ((t - (s.end - 1.6)) / 1.5));
        if (shot.ui)
        {
            if (! ed) ed.reset (new RN64Editor (p));
            for (int i = 0; i < UNIT; ++i) p.motion[(size_t) i] = motion[(size_t) std::min (f, (int) (motion.size() / (size_t) s.pads) - 1) * (size_t) s.pads + (size_t) i];
            const bool knobs = shot.view == "knobs", all = shot.view == "all"; if (ed->selected != shot.pad) { ed->showBank (shot.pad / 16); ed->selectPad (shot.pad); }
            ed->timerCallback();
            // 見出しの行 (名前のある所) は写さない。pads = パッドとつまみの左 3 列、knobs = つまみの面と右の列、all = pads から引いて全体
            constexpr float head = 38; const float e = all ? ease (x) : 0, full = (float) ed->getWidth(), tall = (float) ed->getHeight();
            const float w = knobs ? 804 : 784 + (full - 784) * e, left = knobs ? full - w : 4 * (1 - e), top = (knobs ? head : 41) * (1 - e) + (0.5f * (head + tall) - full * 9 / 32) * e;
            juce::Image img (juce::Image::RGB, W, H, true, juce::SoftwareImageType());
            { juce::Graphics g (img); g.fillAll (kSky); g.addTransform (juce::AffineTransform::translation (-left, -top).scaled (W / w)); ed->paintEntireComponent (g, true); g.setColour (kSky); g.fillRect (0.0f, 0.0f, full, head); }
            juce::Image::BitmapData d (img, juce::Image::BitmapData::readOnly);
            for (int y = 0; y < H; ++y) { auto* q = d.getLinePointer (y); for (int i = 0; i < W; ++i) for (int c = 0; c < 3; ++c) out[(size_t) (y * W + i) * 3 + (size_t) c] = (unsigned char) ((float) q[i * d.pixelStride + c] * dim); }
        }
        else
        {
            scene->draw (t, f, shot.c, x);
            for (size_t i = 0; i < out.size(); ++i) out[i] = (unsigned char) std::clamp (255 * dim * std::pow (1 - std::exp (-1.25f * cv->c[i]), 0.72f) + rnd.nextFloat(), 0.0f, 255.0f);
        }
        if (std::fwrite (out.data(), 1, out.size(), stdout) != out.size()) return 1;
    }
    std::fflush (stdout);
    return 0;
}
}  // namespace

int main (int argc, char** argv)
{
    if (argc < 4) return 2;
    juce::ScopedJuceInitialiser_GUI gui;
    auto s = read (argv[1]); const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile (argv[3]);
    if (std::string (argv[2]) == "audio") return audio (s, dir, argc > 4 ? std::atoi (argv[4]) - 1 : 0);
    if (std::string (argv[2]) == "state") return state (s, dir);
    return argc < 6 ? 2 : frames (s, dir, std::atoi (argv[4]), std::atoi (argv[5]), argc > 6 ? std::atoi (argv[6]) : 1);
}
