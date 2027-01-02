// 音源の検査: NaN・安定性・結合・音程・速度。引数にフォルダーを渡すと、試聴用の WAV も書き出す
#include "Engine.h"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <functional>
#include <random>
#include <string>
#include <thread>

using namespace rn64;

struct Check { std::string name; std::function<bool (std::string&)> run; };
struct Hit { double t; int pad; float vel; };

template <typename... A>
static std::string text (const char* f, A... a) { char s[400]; std::snprintf (s, sizeof s, f, a...); return s; }

static void loadKit (Engine& e, int pads)
{
    for (int p = 0; p < pads; ++p)
    {
        auto pp = factoryKit()[(size_t) (p % kKitPads)].p;
        pp.tune *= 1.0f + 0.07f * (float) (p / kKitPads);
        e.setPad (p, pp);
    }
}

static std::vector<float> play (Engine& e, const std::vector<Hit>& hits, double secs, double fs, std::vector<float>* right = nullptr)
{
    const int n = (int) (secs * fs);
    std::vector<float> L ((size_t) n), R ((size_t) n);
    size_t h = 0;
    for (int i = 0; i < n;)
    {
        while (h < hits.size() && hits[h].t * fs <= i) 
        {
            // 負の番号は、-1 = ペダルを vel まで動かす、-2 = Open Hat を止める
            if (hits[h].pad == -1) e.setPedal (hits[h].vel);
            else if (hits[h].pad == -2) e.choke (kit::OpenHat);
            else e.strike (hits[h].pad, hits[h].vel);
            ++h;
        }
        int next = std::min (n, i + 256);
        if (h < hits.size()) next = std::min (next, std::max (i + 1, (int) std::ceil (hits[h].t * fs)));
        e.render (&L[(size_t) i], &R[(size_t) i], next - i);
        i = next;
    }
    if (right) *right = R;
    return L;
}

static double peak (const std::vector<float>& x, size_t a, size_t b)
{
    double m = 0;
    for (size_t i = a; i < std::min (b, x.size()); ++i) { if (! std::isfinite (x[i])) return 1e30; m = std::max (m, (double) std::abs (x[i])); }
    return m;
}
static double rms (const std::vector<float>& x, size_t a, size_t b)
{
    double s = 0; b = std::min (b, x.size());
    for (size_t i = a; i < b; ++i) s += (double) x[i] * x[i];
    return std::sqrt (s / (double) std::max<size_t> (1, b - a));
}
static double db (double x) { return 20 * std::log10 (std::max (x, 1e-12)); }

// f の近くで最も強い周波数
static double findFreq (const std::vector<float>& x, size_t a, size_t n, double f, double span, double fs)
{
    double best = 0, bf = 0;
    for (double g = f * (1 - span); g <= f * (1 + span); g += f * span / 200)
    {
        double re = 0, im = 0;
        for (size_t i = 0; i < n; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (2 * kPi * (double) i / (double) n), ph = 2 * kPi * g * (double) i / fs;
            re += w * x[a + i] * std::cos (ph); im += w * x[a + i] * std::sin (ph);
        }
        const double m = re * re + im * im;
        if (m > best) { best = m; bf = g; }
    }
    return bf;
}

static void writeWav (const std::string& path, const std::vector<float>& L, const std::vector<float>& R, int fs)
{
#ifdef _MSC_VER
    FILE* f = nullptr;
    if (fopen_s (&f, path.c_str(), "wb") != 0) f = nullptr;
#else
    FILE* f = std::fopen (path.c_str(), "wb");
#endif
    if (! f) { std::printf ("cannot write %s\n", path.c_str()); return; }
    auto u32 = [f] (std::uint32_t x) { fwrite (&x, 4, 1, f); };
    auto u16 = [f] (std::uint16_t x) { fwrite (&x, 2, 1, f); };
    const auto bytes = (std::uint32_t) L.size() * 4;
    fwrite ("RIFF", 1, 4, f); u32 (36 + bytes); fwrite ("WAVEfmt ", 1, 8, f); u32 (16); u16 (1); u16 (2); u32 ((std::uint32_t) fs); u32 ((std::uint32_t) fs * 4); u16 (4); u16 (16);
    fwrite ("data", 1, 4, f); u32 (bytes);
    for (size_t i = 0; i < L.size(); ++i)
        for (float x : { L[i], R[i] }) u16 ((std::uint16_t) (std::int16_t) std::lround (std::clamp (x, -1.0f, 1.0f) * 32767));
    fclose (f);
}

int main (int argc, char** argv)
{
    std::vector<Check> checks;

    for (int p = 0; p < kKitPads; ++p)
        checks.push_back ({ std::string ("level ") + factoryKit()[(size_t) p].name, [p] (std::string& d)
        {
            Engine e (kKitPads); loadKit (e, kKitPads); e.prepare (48000);
            std::vector<float> R;
            auto x = play (e, { { 0, p, 1.0f } }, 6, 48000, &R);
            const double pk = std::max (peak (x, 0, x.size()), peak (R, 0, R.size())), end = rms (x, x.size() - 4800, x.size());
            d = text ("peak %.1f dB, end %.0f dB", db (pk), db (end));
            return pk > 0.1 && pk < 0.7 && end < 0.01;
        } });

    // 無作為のキットを最大の結合で乱打し、手を止めたあと必ず減ること
    for (double fs : { 44100.0, 48000.0, 96000.0 })
        for (int part = 0; part < 4; ++part)
            checks.push_back ({ text ("stability %.0f Hz #%d", fs, part), [fs, part] (std::string& d)
            {
                std::mt19937 g ((unsigned) (part * 100 + (int) fs));
                std::uniform_real_distribution<float> u (0, 1);
                double worst = -999, loudest = -999;
                for (int trial = 0; trial < 12; ++trial)
                {
                    const int n = trial % 4 == 3 ? 40 : 2 + (int) (u (g) * 14);  // 一部は 3 面にまたがる数で
                    Engine e (n);
                    auto rnd = [&] {
                        PadParams pp;
                        pp.tune = 25 * std::pow (160.0f, u (g)); pp.material = u (g); pp.decay = 0.05f * std::pow (120.0f, u (g));
                        pp.tone = u (g); pp.hardness = u (g); pp.position = u (g); pp.mass = 0.1f * std::pow (100.0f, u (g));
                        pp.bend = 24 * u (g); pp.wires = u (g); pp.send = u (g) < 0.2f ? 0.0f : u (g);
                        if (u (g) < 0.4f) { pp.density = u (g); pp.shimmer = u (g); }
                        if (u (g) < 0.4f) pp.tube = u (g);
                        if (u (g) < 0.4f) pp.pedal = u (g);
                        if (u (g) < 0.3f) { pp.hits = std::floor (1 + 16 * u (g)); pp.spread = 2 + 98 * u (g); }
                        if (u (g) < 0.3f) pp.air = u (g);
                        return pp; };
                    for (int p = 0; p < n; ++p) e.setPad (p, rnd());
                    e.setCoupling (1);
                    e.setReact (trial % 3 == 0 ? 0.0f : u (g));
                    e.setLink (u (g));
                    if (trial % 2) e.testRateScale = 80;  // 半分は、つまみの上限の 80 倍の結合で
                    e.prepare (fs);
                    std::vector<float> L (256), R (256);
                    for (int b = 0; b < (int) (1.5 * fs / 256); ++b)
                    {
                        if (b % 8 == 0) e.strike ((int) (u (g) * (float) n), u (g));
                        if (b % 50 == 0) e.setReact (u (g));
                        if (b % 30 == 0) e.setPedal (u (g));
                        if (b % 40 == 0) e.setHuman (u (g));
                        if (b % 40 == 0) e.setPad ((int) (u (g) * (float) n), rnd());  // 鳴らしながら素材・音程・重さを動かす
                        e.render (L.data(), R.data(), 256);
                        // 重さをかけて、叩いた強さと比べられる量にする
                        for (int p = 0; p < n; ++p) loudest = std::max (loudest, 10 * std::log10 (e.pad (p).energy() * e.pad (p).params().mass + 1e-30));
                    }
                    auto energy = [&] { double s = 0; for (int p = 0; p < n; ++p) s += e.pad (p).energy(); return s; };
                    const int half = (int) (fs * 1.0 / 256);
                    double e1 = 0, e2 = 0;
                    for (int b = 0; b < half; ++b) { e.render (L.data(), R.data(), 256); if (b > half / 4 && b < half / 2) e1 = std::max (e1, energy()); if (b > half * 3 / 4) e2 = std::max (e2, energy()); }
                    if (! std::isfinite (e2)) { d = "NaN"; return false; }
                    if (e1 > 1e-15) worst = std::max (worst, 10 * std::log10 ((e2 + 1e-30) / e1));  // 全部が眠ったあとの、0 に近い値どうしは比べない
                }
                d = text ("loudest %.0f dB, after 0.5 s at worst %+.2f dB", loudest, worst);
                return worst < 0.05 && loudest < 45;
            } });

    checks.push_back ({ "coupling 0 keeps pads silent", [] (std::string& d)
    {
        Engine e (kKitPads); loadKit (e, kKitPads); e.prepare (48000);
        play (e, { { 0, 0, 1.0f } }, 0.5, 48000);
        double a = 0;
        for (int p = 1; p < kKitPads; ++p) a += e.pad (p).energy();
        d = text ("others' energy %g", a);
        return a == 0;
    } });

    for (int src : { (int) kit::Kick, (int) kit::Snare, (int) kit::LowTom, (int) kit::HighTom, (int) kit::Metal, 16, 40, 48 })
        checks.push_back ({ std::string ("resonance from ") + factoryKit()[(size_t) src].name, [src] (std::string& d)
        {
            // ほかのパッドだけの音を、叩いたパッドの音量を 0 にして測る
            double own = 0; std::string s;
            bool ok = true; double last = 0;
            for (float c : { 0.0f, 0.25f, 0.5f, 1.0f })
            {
                Engine e (kKitPads); loadKit (e, kKitPads); e.setCoupling (c);
                if (c > 0) { auto pp = factoryKit()[(size_t) src].p; pp.level = 0; e.setPad (src, pp); }
                e.prepare (48000);
                auto x = play (e, { { 0, src, 1.0f } }, 1, 48000);
                const double r = rms (x, 0, 24000);
                if (c == 0) own = r;
                else { s += text ("%.0f%%: %.1f dB  ", c * 100, db (r / own)); ok = ok && r > last; last = r; }
            }
            d = "others vs own " + s;
            return ok && last > own * (src < kBank ? 0.18 : 0.05);  // 100 % で、面 A は -15 dB、音程や質感の違うほかの面は -26 dB より大きく
        } });

    for (int p = 0; p < kKitPads; ++p)
        if (factoryKit()[(size_t) p].p.density == 0)  // シンバル類は、決まった音程がない
        checks.push_back ({ std::string ("pitch ") + factoryKit()[(size_t) p].name, [p] (std::string& d)
        {
            // このパッドの音だけを聴く。響き線と Bend は、音程を測る邪魔になるので切る
            double shift[3] {}; int i = 0;
            for (float c : { 0.0f, 0.5f, 1.0f })
            {
                Engine e (kKitPads); loadKit (e, kKitPads);
                for (int o = 0; o < kKitPads; ++o)
                {
                    auto pp = factoryKit()[(size_t) o].p;
                    if (o == p) { pp.bend = 0; pp.wires = 0; pp.decay = std::max (pp.decay, 1.0f); } else pp.level = 0;
                    e.setPad (o, pp);
                }
                e.setCoupling (c); e.prepare (48000);
                auto x = play (e, { { 0, p, 0.8f } }, 0.7, 48000);
                shift[i++] = 1200 * std::log2 (findFreq (x, 4800, 28800, factoryKit()[(size_t) p].p.tune, 0.1, 48000) / factoryKit()[(size_t) p].p.tune);
            }
            d = text ("cents at Resonance 0/50/100%%: %+.0f %+.0f %+.0f", shift[0], shift[1], shift[2]);
            return std::abs (shift[0]) < 5 && std::abs (shift[1]) < 10 && std::abs (shift[2]) < 50;
        } });

    // Shimmer はエネルギーを移すだけで、作らないこと: 余韻をごく長くして強く叩き、増えないことを見る
    checks.push_back ({ "shimmer makes no energy", [] (std::string& d)
    {
        double worst = 0;
        for (double fs : { 44100.0, 96000.0 })
            for (float sh : { 0.3f, 1.0f })
            {
                Engine e (1); PadParams p; p.material = 1; p.density = 1; p.shimmer = sh; p.decay = 1e6f; p.tone = 1; p.tune = 60; p.mass = 0.1f; p.hardness = 1;
                e.setPad (0, p); e.prepare (fs); e.strike (0, 1);
                std::vector<float> L (4096), R (4096);
                e.render (L.data(), R.data(), 4096);
                double lo = 1e30, hi = 0;
                for (int b = 0; b < 40; ++b) { e.render (L.data(), R.data(), 4096); const double en = e.pad (0).energy(); lo = std::min (lo, en); hi = std::max (hi, en); }
                worst = std::max (worst, 10 * std::log10 (hi / lo));
            }
        d = text ("energy stays within %.2f dB over 1.7-3.7 s", worst);
        return worst < 0.1;
    } });

    // 皮の高い響き: タムの 3〜8 kHz が、聴いて選んだ量で出ること。Density で消していくとき、音量が飛ばないこと
    checks.push_back ({ "skins reach the high range", [] (std::string& d)
    {
        auto high = [] (float material, float density)
        {
            Engine e (1); auto p = factoryKit()[kit::FloorTom].p; p.material = material; p.density = density;
            e.setPad (0, p); e.prepare (48000);
            auto x = play (e, { { 0, 0, 0.8f } }, 0.5, 48000);
            double all = 1e-20, hi = 1e-20;
            for (float y : x) all += (double) y * y;
            for (double f = 3000; f < 8000; f += 20)  // 20 Hz おきのフーリエ変換で、3〜8 kHz の割合を求める
            {
                const double c = 2 * std::cos (2 * kPi * f / 48000); double p1 = 0, p2 = 0;
                for (float y : x) { const double o = y + c * p1 - p2; p2 = p1; p1 = o; }
                hi += (p1 * p1 + p2 * p2 - c * p1 * p2) * 2 * 20 / 48000;
            }
            return 10 * std::log10 (hi / all);
        };
        const double on = high (0, 0), without = high (0, 0.25f);
        double jump = 0, last = on;
        for (int i = 1; i <= 20; ++i) { const double x = high (0, i * 0.01f); jump = std::max (jump, std::abs (x - last)); last = x; }
        d = text ("floor tom 3-8 kHz: %.1f dB (faded out: %.1f). Largest step per 1 %% of Density: %.1f dB", on, without, jump);
        return on > -48 && on < -37 && without < on - 15 && jump < 4;
    } });

    // 部屋: 余韻が狙いの長さで、どのサンプルレートでもそろい、ふくらまないこと
    for (int type = 0; type < kRooms; ++type)
        checks.push_back ({ std::string ("room ") + kRoomSpecs[(size_t) type].name, [type] (std::string& d)
        {
            const double want[kRooms] { 0.36, 1.0, 2.8, 5.6 };
            double t60[3] {}; int k = 0; bool good = true;
            for (double fs : { 44100.0, 48000.0, 96000.0 })
            {
                Room r; r.prepare (fs, kRoomSpecs[(size_t) type]);
                const size_t n = (size_t) (2.2 * want[type] * fs);
                std::vector<float> x (n), a (n), b (n);
                std::mt19937 g (5);
                for (size_t i = 0; i < (size_t) (0.02 * fs); ++i) x[i] = (float) ((double) g() / 4294967296.0 - 0.5);
                r.process (x.data(), x.data(), a.data(), b.data(), (int) n);
                const double early = db (rms (a, (size_t) (0.4 * want[type] * fs), (size_t) (0.6 * want[type] * fs))), after = db (rms (a, (size_t) (0.9 * want[type] * fs), (size_t) (1.1 * want[type] * fs)));
                t60[k++] = 60 * 0.5 * want[type] / (early - after);
                good &= std::abs (std::log (t60[k - 1] / want[type])) < 0.2 && peak (a, 0, n) < 10;
            }
            d = text ("rings for %.2f / %.2f / %.2f s at 44.1 / 48 / 96 kHz", t60[0], t60[1], t60[2]);
            return good;
        } });
    checks.push_back ({ "room switches and rests", [] (std::string& d)
    {
        // 部屋の量 0 では元の音のまま。鳴っている途中で部屋を替えても飛ばず、鳴り終わったら完全な無音になる
        auto run = [] (float amount, int second, double secs)
        {
            Engine e (kKitPads); loadKit (e, kKitPads); e.setRoom (kRooms - 1, amount); e.prepare (48000);
            auto x = play (e, { { 0, kit::Snare, 0.9f } }, 0.6, 48000);
            e.setRoom (second, amount);
            auto y = play (e, {}, secs, 48000);
            x.insert (x.end(), y.begin(), y.end());
            return x;
        };
        Engine plain (kKitPads); loadKit (plain, kKitPads); plain.prepare (48000);
        const auto dry = play (plain, { { 0, kit::Snare, 0.9f } }, 1, 48000), off = run (0, 0, 0.4), kept = run (1, kRooms - 1, 0.4), moved = run (1, 0, 2);
        auto step = [] (const std::vector<float>& x) { double m = 0; for (size_t i = 28000; i < 29600; ++i) m = std::max (m, (double) std::abs (x[i + 1] - x[i])); return m; };
        const double ratio = step (moved) / step (kept), end = rms (moved, moved.size() - 4800, moved.size());
        d = text ("largest step while switching: %.2f of staying; 2 s later %.0f dB", ratio, db (end));
        return dry.size() == off.size() && std::equal (dry.begin(), dry.end(), off.begin()) && ratio < 1.5 && end < 1e-5;
    } });

    // ゲートリバーブ: 決めた長さまでは続き、そのあと急に消えること。Gate Cut では、太鼓自身の余韻も消えること
    for (int type = 0; type < kGates; ++type)
        checks.push_back ({ std::string ("gate ") + kGateNames[(size_t) type], [type] (std::string& d)
        {
            bool good = true;
            for (double fs : { 44100.0, 96000.0 })
                for (float time : { 0.15f, 0.28f, 0.5f })
                {
                    auto run = [&] (float send, float cut)
                    {
                        Engine e (kKitPads); loadKit (e, kKitPads);
                        auto p = factoryKit()[kit::FloorTom].p; p.gate = send; p.cut = cut;
                        e.setPad (kit::FloorTom, p); e.setGate (type, time); e.prepare (fs);
                        return play (e, { { 0, kit::FloorTom, 0.9f } }, 1, fs);
                    };
                    const auto dry = run (0, 0), sent = run (1, 0), cut = run (0, 1);
                    std::vector<float> wet (dry.size());
                    for (size_t i = 0; i < dry.size(); ++i) wet[i] = sent[i] - dry[i];
                    auto level = [&] (const std::vector<float>& x, double a, double b) { return db (rms (x, (size_t) (a * fs), (size_t) (b * fs))); };
                    const double first = level (wet, 0.03, 0.06), last = level (wet, time - 0.05, time - 0.02), after = level (wet, time + 0.05, time + 0.08);
                    const double body = level (dry, time + 0.05, time + 0.1), gone = level (cut, time + 0.05, time + 0.1);
                    good &= last > first - 8 && after < last - 30 && gone < body - 30 && peak (sent, 0, sent.size()) < 1;
                    if (fs < 50000 && time == 0.28f) d = text ("holds %+.1f dB until %.2f s, then %.0f dB; the drum itself %.0f dB with Cut", last - first, time, after - last, gone - body);
                }
            return good;
        } });

    // 筒: 片側が閉じた筒なので、基音の 1・3・5・7 倍が鳴り、皮の 1.59 倍の音より前に出る。Tube 0 では逆
    checks.push_back ({ "tube rings at 1 3 5 7", [] (std::string& d)
    {
        double margin[2] {};
        for (int k = 0; k < 2; ++k)
        {
            Engine e (1); auto p = factoryKit()[52].p; if (k == 0) p.tube = 0; e.setPad (0, p); e.prepare (48000);
            auto x = play (e, { { 0, 0, 0.9f } }, 0.4, 48000);
            auto amp = [&] (double ratio) {
                double re = 0, im = 0; const size_t a = 1440, n = 9600;
                for (size_t i = 0; i < n; ++i) { const double w = 0.5 - 0.5 * std::cos (2 * kPi * (double) i / (double) n), ph = 2 * kPi * p.tune * ratio * (double) i / 48000; re += w * x[a + i] * std::cos (ph); im += w * x[a + i] * std::sin (ph); }
                return db (std::sqrt (re * re + im * im)); };
            double low = amp (1);
            for (double o : { 3.0, 5.0, 7.0 }) low = std::min (low, amp (o) + 6 * std::log2 (o));  // 高い倍音ほど小さいのは自然なので、オクターブあたり 6 dB まで許す
            margin[k] = low - amp (1.593);
        }
        d = text ("weakest of 1 3 5 7 vs the head's 1.59: %+.1f dB without, %+.1f dB with", margin[0], margin[1]);
        return margin[1] > 6 && margin[1] > margin[0] + 6;
    } });

    // Tube も、エネルギーを移すだけで作らないこと
    checks.push_back ({ "tube makes no energy", [] (std::string& d)
    {
        double worst = -999;
        for (double fs : { 44100.0, 96000.0 })
            for (float tune : { 60.0f, 260.0f, 1200.0f })
            {
                Engine e (1); PadParams p; p.tune = tune; p.tube = 1; p.decay = 1e6f; p.tone = 1; e.setPad (0, p); e.prepare (fs); e.strike (0, 1);
                std::vector<float> L (1024), R (1024);
                e.render (L.data(), R.data(), 1024);
                double last = e.pad (0).energy();
                for (int b = 0; b < 100; ++b) { e.render (L.data(), R.data(), 1024); const double en = e.pad (0).energy(); worst = std::max (worst, 10 * std::log10 (en / last)); last = en; }
            }
        d = text ("largest step %+.4f dB (the air loses energy, so it must not rise)", worst);
        return worst < 0.001;
    } });

    // 柔らかいもので叩いたシンバルの、高い響きが遅れて湧くこと。弱く叩いたときは湧き方が小さいこと
    checks.push_back ({ "cymbal blooms after a soft mallet", [] (std::string& d)
    {
        // 6 kHz より上の音量が、叩いた直後からどれだけ増えるか (rise) と、80〜200 ms の音全体に占める割合 (share)
        auto measure = [] (float vel, double fs, double& rise, double& share) {
            Engine e (1); auto p = factoryKit()[kit::Crash].p; p.hardness = 0.5f; e.setPad (0, p); e.prepare (fs);
            auto x = play (e, { { 0, 0, vel } }, 0.4, fs);
            const auto at = [fs] (double t) { return (size_t) (t * fs); };
            const double all = rms (x, at (0.08), at (0.2));
            for (int k = 0; k < 2; ++k) { const float c = (float) std::exp (-2 * kPi * 6000 / fs); float s1 = 0, p1 = 0; for (auto& v : x) { s1 = c * (s1 + v - p1); p1 = v; v = s1; } }
            const double late = rms (x, at (0.08), at (0.2));
            rise = db (late / rms (x, 0, at (0.015))); share = db (late / all); };
        double hard, soft, hard96, sh, ss, s96;
        measure (1, 48000, hard, sh); measure (0.4f, 48000, soft, ss); measure (1, 96000, hard96, s96);
        d = text ("6 kHz up: rises %+.1f dB (96 kHz %+.1f); share hard %.1f, soft %.1f dB", hard, hard96, sh, ss);
        return hard > 6 && std::abs (hard - hard96) < 4 && sh > ss + 3;
    } });

    // 面どうしの響き合い: 0 なら独立。上げるほど増え、面の中の共鳴を大きく超えない
    checks.push_back ({ "bank link", [] (std::string& d)
    {
        std::string s; double last = -1, first = 0, inside = 0; bool ok = true;
        for (float link : { 0.0f, 0.3f, 0.6f, 1.0f })
        {
            Engine e (kKitPads); loadKit (e, kKitPads); e.setCoupling (0.5f); e.setLink (link); e.prepare (48000);
            // 面 A のうち、叩くキック以外と、ほかの 3 面を別々に聴く
            auto level = [&] (bool same) {
                for (int p = 0; p < kKitPads; ++p) { auto pp = factoryKit()[(size_t) p].p; if (p == 0 || (p < kBank) != same) pp.level = 0; e.setPad (p, pp); }
                e.reset(); e.prepare (48000);
                auto x = play (e, { { 0, 0, 1.0f } }, 0.5, 48000);
                return rms (x, 0, x.size()); };
            const double other = level (false);
            if (link == 0) { first = other; inside = level (true); }
            ok = ok && other > last; last = other;
            s += text ("%.0f%%: %.1f dB  ", link * 100, db (other / inside));
        }
        d = "other banks vs own bank " + s;
        return ok && first == 0 && last > 0.2 * inside && last < 2 * inside;
    } });

    // ハイハットを刻んでも結合が開きっぱなしにならないこと
    checks.push_back ({ "hats leave the coupling closed", [] (std::string& d)
    {
        double e2[2];
        for (int k = 0; k < 2; ++k)
        {
            Engine e (kKitPads); loadKit (e, kKitPads);
            auto hat = factoryKit()[kit::ClosedHat].p; hat.react = (float) k; e.setPad (kit::ClosedHat, hat);
            e.setCoupling (0.5f); e.setReact (1); e.prepare (48000);
            std::vector<Hit> h { { 0, kit::Metal, 1 } };
            for (int i = 0; i < 8; ++i) h.push_back ({ 0.25 + i * 0.125, kit::ClosedHat, 0.8f });
            play (e, h, 1.3, 48000);
            e2[k] = e.pad (kit::Snare).energy() + e.pad (kit::LowTom).energy() + e.pad (kit::MidTom).energy();
        }
        d = text ("drums moved by the metal under hats: %.0f dB lower than if hats opened it", 10 * std::log10 (e2[1] / std::max (e2[0], 1e-15)));
        return e2[1] > 10 * e2[0];
    } });

    // キックが、鳴っている金属の響きをどれだけ作り変えるか: 一緒に鳴らした音と「別々に鳴らした音の和」との差を、金属の余韻と比べる
    checks.push_back ({ "React: kick reshapes the metal", [] (std::string& d)
    {
        std::string s; double at0 = 0, at100 = 0;
        for (float react : { 0.0f, 0.5f, 1.0f })
        {
            auto go = [react] (std::vector<Hit> h) {
                Engine e (kKitPads); loadKit (e, kKitPads); e.setCoupling (0.5f); e.setReact (react); e.prepare (48000);
                return play (e, h, 1.2, 48000); };
            auto diff = go ({ { 0, kit::Metal, 1 }, { 0.3, 0, 1 } });
            const auto metal = go ({ { 0, kit::Metal, 1 } }), kick = go ({ { 0.3, 0, 1 } });
            for (size_t i = 0; i < diff.size(); ++i) diff[i] -= metal[i] + kick[i];
            const double r = db (rms (diff, 14400, 57600) / rms (metal, 14400, 57600));
            (react == 0 ? at0 : at100) = r;
            s += text ("%.0f%%: %.1f dB  ", react * 100, r);
        }
        d = "changed part vs metal tail " + s;
        return at100 > at0 + 8;
    } });

    checks.push_back ({ "React needs Resonance", [] (std::string& d)
    {
        Engine e (kKitPads); loadKit (e, kKitPads); e.setReact (1); e.prepare (48000);
        play (e, { { 0, 0, 1.0f } }, 0.5, 48000);
        double a = 0;
        for (int p = 1; p < kKitPads; ++p) a += e.pad (p).energy();
        d = text ("others' energy at Resonance 0: %g", a);
        return a == 0;
    } });

    // 揺らぎ: 0 % なら毎回同じ。上げるほど 1 打ごとの音量と明るさが散るが、平均の音量は変わらない
    checks.push_back ({ "human: hits differ, level stays", [] (std::string& d)
    {
        bool ok = true;
        for (int pad : { (int) kit::Kick, (int) kit::Snare, (int) kit::FloorTom, (int) kit::ClosedHat, (int) kit::Ride })
        {
            d += factoryKit()[(size_t) pad].name + text (": ");
            double spread[3] {}, mean[3] {};
            for (int h = 0; h < 3; ++h)
            {
                Engine e (kKitPads); loadKit (e, kKitPads); e.setHuman (0.5f * (float) h); e.prepare (48000);
                auto pp = factoryKit()[(size_t) pad].p; pp.wires = 0; e.setPad (pad, pp);  // 響き線の雑音は、もともと毎回違う
                play (e, {}, 0.3, 48000);
                std::vector<double> level, tone;
                for (int k = 0; k < 40; ++k)
                {
                    e.pad (pad).reset();
                    const auto x = play (e, { { 0, pad, 0.8f } }, 0.12, 48000);
                    double p = 1e-20, q = 1e-20;
                    for (size_t i = 1; i < x.size(); ++i) { p += (double) x[i] * x[i]; q += (double) (x[i] - x[i - 1]) * (x[i] - x[i - 1]); }
                    level.push_back (10 * std::log10 (p)); tone.push_back (100 * std::log (std::sqrt (q / p)));
                }
                auto stat = [] (const std::vector<double>& a) { double m = 0, s = 0; for (double v : a) m += v / (double) a.size(); for (double v : a) s += (v - m) * (v - m) / (double) a.size(); return std::pair { m, std::sqrt (s) }; };
                mean[h] = stat (level).first; spread[h] = stat (level).second;
                d += text ("%.1f dB/%.0f%% ", spread[h], stat (tone).second);
            }
            d += text ("(mean %+.1f) | ", mean[2] - mean[0]);
            ok &= spread[0] < 1e-3 && spread[1] > 0.2 && spread[2] > spread[1] && std::abs (mean[2] - mean[0]) < 2;
        }
        return ok;
    } });

    // ペダル: 踏むほど余韻が短くなり、鳴っている途中で踏んでも締まる。効かせていないパッドは変わらない
    auto hatTail = [] (float from, float to, int pad, float rattle, std::string* d)
    {
        Engine e (kKitPads); loadKit (e, kKitPads); e.pedalRattle = rattle; e.setPedal (from); e.prepare (48000);
        auto x = play (e, { { 0, pad, 0.8f } }, 0.1, 48000);
        e.setPedal (to);
        auto y = play (e, {}, 2.4, 48000);
        x.insert (x.end(), y.begin(), y.end());
        double total = 0, sum = 0;
        for (float s : x) total += (double) s * s;
        size_t at = 0;
        while (at < x.size() && sum < 0.999 * total) { sum += (double) x[at] * x[at]; ++at; }  // エネルギーの 99.9 % が出終わるまで
        if (d != nullptr)
        {
            auto bright = [&x] (size_t a, size_t b) { double p = 1e-20, q = 1e-20; for (size_t i = a + 1; i < b; ++i) { p += (double) x[i] * x[i]; q += (double) (x[i] - x[i - 1]) * (x[i] - x[i - 1]); } return std::sqrt (q / p) * 48000 / (2 * kPi) / 1000; };
            *d += text ("%.0f>%.0f%%: %.2f s, peak %.1f, %.1f/%.1f kHz | ", from * 100, to * 100, (double) at / 48000, db (peak (x, 0, x.size())), bright (0, 1440), bright (2400, 7200));
        }
        return (double) at / 48000;
    };
    for (float rattle : { 0.0f, 1.0f })
        checks.push_back ({ text ("pedal closes the hat (rattle %.1f)", rattle), [hatTail, rattle] (std::string& d)
        {
            bool ok = true; double last = 1e9;
            for (float c : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f }) { const double t = hatTail (c, c, kit::OpenHat, rattle, &d); ok = ok && t < last; last = t; }
            d += " Closed Hat: "; hatTail (0, 0, kit::ClosedHat, rattle, &d);
            return ok && last < 0.3;
        } });
    checks.push_back ({ "pedal while the hat rings", [hatTail] (std::string& d)
    {
        const double open = hatTail (0, 0, kit::OpenHat, 1, &d), shut = hatTail (0, 1, kit::OpenHat, 1, &d);
        return shut < 0.35 && open > 2 * shut && hatTail (0, 0, kit::Crash, 1, nullptr) == hatTail (1, 1, kit::Crash, 1, nullptr);
    } });

    // 1 回叩いて何度も鳴らす: 回数ぶんの時間に広がり、毎回ほぼ同じ大きさで、処理の区切り方によらず、止めれば残りの打も鳴らない
    auto cluster = [] (float hits, float spread, float air, int block, bool stop)
    {
        Engine e (kKitPads); loadKit (e, kKitPads);
        auto c = factoryKit()[kit::Block].p; c.hits = hits; c.spread = spread; c.air = air; c.decay = 0.1f; c.room = c.gate = 0;
        e.setPad (kit::Block, c); e.setCoupling (0); e.prepare (48000);
        std::vector<float> L (48000), R (48000);
        e.strike (kit::Block, 0.8f);
        for (int i = 0; i < 48000;)
        {
            if (stop && i == 480) e.choke (kit::Block);
            const int n = std::min (stop && i < 480 ? 480 - i : block, 48000 - i);
            e.render (&L[(size_t) i], &R[(size_t) i], n); i += n;
        }
        return L;
    };
    checks.push_back ({ "hits, spread and air", [cluster] (std::string& d)
    {
        auto power = [] (const std::vector<float>& x, size_t a, size_t b) { double s = 1e-20; for (size_t i = a; i < b; ++i) s += (double) x[i] * x[i]; return s; };
        bool good = true;
        for (float air : { 0.0f, 1.0f })
        {
            const auto one = cluster (1, 100, air, 64, false), four = cluster (4, 90, air, 64, false), again = cluster (4, 90, air, 37, false), cut = cluster (12, 100, air, 64, true);
            // 30 ミリ秒おきの 4 打。それぞれの頭が、直前より大きい
            int onsets = 0;
            for (size_t k = 0; k < 4; ++k) { const size_t at = k * 1440; onsets += k == 0 || power (four, at, at + 336) > 1.5 * power (four, at - 336, at - 48); }
            const double late = 10 * std::log10 (power (cut, 4800, 9600) / power (cut, 0, 480));
            good = good && onsets == 4 && four == again && power (one, 0, 48000) > 1e-6 && late < -40;
            d += text ("air %.0f: %d onsets, after choke %.0f dB | ", air, onsets, late);
        }
        return good;
    } });

    std::vector<char> pass (checks.size());
    std::vector<std::string> det (checks.size());
    std::atomic<size_t> next { 0 };
    std::vector<std::thread> th;
    for (unsigned t = 0; t < std::min (12u, std::max (1u, std::thread::hardware_concurrency())); ++t)
        th.emplace_back ([&] { for (size_t i; (i = next++) < checks.size();) pass[i] = checks[i].run (det[i]); });
    for (auto& t : th) t.join();
    bool ok = true;
    for (size_t i = 0; i < checks.size(); ++i) { std::printf ("%-32s %-72s %s\n", checks[i].name.c_str(), det[i].c_str(), pass[i] ? "ok" : "FAIL"); ok &= pass[i] != 0; }

    // 速度は、ほかの検査が終わってから 1 スレッドで測る
    for (int n : { 16, 64 })
    {
        Engine e (n); loadKit (e, n); e.setCoupling (0.5f); e.setReact (0.5f); e.setLink (0.3f); e.prepare (48000);
        std::vector<float> L (256), R (256);
        for (int p = 0; p < n; ++p) e.strike (p, 1);
        const auto t0 = std::chrono::steady_clock::now();
        const int blocks = 48000 * 2 / 256;
        for (int b = 0; b < blocks; ++b) { if (b % 47 == 0) for (int p = 0; p < n; ++p) e.strike (p, 1); e.render (L.data(), R.data(), 256); }
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("speed: %2d pads all ringing at 48 kHz: %.1f%% of one core\n", n, sec / 2 * 100);
    }

    if (argc > 1)
    {
        const std::string dir = argv[1];
        std::vector<std::thread> jobs;  // 1 曲ずつ別のスレッドで書き出す
        // ハイハットのペダル: 開→閉の 5 段、半開きを混ぜた 8 ビート、鳴らしながら踏む
        std::vector<Hit> hat;
        for (int s = 0; s < 5; ++s)
        {
            hat.push_back ({ s * 1.5, -1, 0.25f * (float) s });
            for (int i = 0; i < 4; ++i) hat.push_back ({ s * 1.5 + 0.02 + i * 0.32, kit::OpenHat, i % 2 ? 0.55f : 0.85f });
        }
        for (int i = 0; i < 32; ++i)
        {
            const double at = 8.2 + i * 0.27; const int k = i % 8;
            const float closed = i < 8 ? 1.0f : i < 16 ? 0.75f : i < 24 ? 0.5f : 0.3f;
            hat.push_back ({ at - 0.02, -1, closed });
            if (k == 0 || k == 5) hat.push_back ({ at, kit::Kick, 0.9f });
            if (k == 2 || k == 6) hat.push_back ({ at, kit::Snare, 0.85f });
            hat.push_back ({ at, kit::OpenHat, k % 2 ? 0.5f : 0.8f });
        }
        for (int i = 0; i < 4; ++i)
        {
            const double at = 17.4 + i * 1.1;
            hat.push_back ({ at - 0.05, -1, 0 });
            hat.push_back ({ at, kit::OpenHat, 0.85f });
            for (int k = 1; k <= 10; ++k) hat.push_back ({ at + 0.15 + k * 0.01 * (1 + 2 * i), -1, 0.1f * (float) k });  // 速く踏む〜ゆっくり踏む
        }
        for (auto [name, rattle] : { std::pair { "hat_1_no_rattle", 0.0f }, { "hat_2_light_rattle", 1.0f }, { "hat_3_strong_rattle", 2.4f } })
            jobs.emplace_back ([dir, hat, name, rattle]
            {
                Engine e (kKitPads); loadKit (e, kKitPads); e.pedalRattle = rattle;
                e.setCoupling (0.5f); e.setReact (0.5f); e.setLink (0.3f); e.setRoom (0, 0.5f); e.prepare (48000);
                std::vector<float> R;
                auto L = play (e, hat, 22.5, 48000, &R);
                std::printf ("%-28s peak %.1f dB\n", name, db (std::max (peak (L, 0, L.size()), peak (R, 0, R.size()))));
                writeWav (dir + "/" + name + ".wav", L, R, 48000);
            });
        // 揺らぎ: 同じ強さのハイハット・スネア・タム・ライドの連打と、強弱を付けない 8 ビート
        std::vector<Hit> human;
        for (int i = 0; i < 16; ++i) human.push_back ({ 0.1 + i * 0.13, kit::ClosedHat, 0.75f });
        for (int i = 0; i < 16; ++i) human.push_back ({ 2.6 + i * 0.13, kit::Snare, 0.7f });
        for (int i = 0; i < 12; ++i) human.push_back ({ 5.2 + i * 0.17, i < 6 ? kit::HighTom : kit::FloorTom, 0.75f });
        for (int i = 0; i < 12; ++i) human.push_back ({ 7.8 + i * 0.2, kit::Ride, 0.7f });
        for (int i = 0; i < 48; ++i)
        {
            const double at = 11.2 + i * 0.25; const int k = i % 8;
            if (k == 0 || k == 3 || k == 4) human.push_back ({ at, kit::Kick, 0.9f });
            if (k == 2 || k == 6) human.push_back ({ at, kit::Snare, 0.85f });
            human.push_back ({ at, kit::ClosedHat, 0.75f });
        }
        for (int h : { 0, 50, 100 })
            jobs.emplace_back ([dir, human, h]
            {
                Engine e (kKitPads); loadKit (e, kKitPads); e.setHuman ((float) h / 100);
                e.setCoupling (0.5f); e.setReact (0.5f); e.setLink (0.3f); e.setRoom (0, 0.5f); e.prepare (48000);
                std::vector<float> R;
                auto L = play (e, human, 24.5, 48000, &R);
                for (auto* x : { &L, &R }) for (float& s : *x) s *= 1.2f;
                std::printf ("human %d %%  peak %.1f dB\n", h, db (std::max (peak (L, 0, L.size()), peak (R, 0, R.size()))));
                writeWav (dir + "/human_" + std::to_string (h) + ".wav", L, R, 48000);
            });
        auto write = [&] (const std::string& name, int resonance, int react, const std::vector<Hit>& h, double secs, int link = 0)
        {
            jobs.emplace_back ([dir, name, resonance, react, h, secs, link]
            {
                Engine e (kKitPads); loadKit (e, kKitPads);
                e.setCoupling ((float) resonance / 100); e.setReact ((float) react / 100); e.setLink ((float) link / 100); e.prepare (48000);
                std::vector<float> R;
                auto L = play (e, h, secs, 48000, &R);
                std::printf ("%-28s peak %.1f dB\n", name.c_str(), db (std::max (peak (L, 0, L.size()), peak (R, 0, R.size()))));
                writeWav (dir + "/" + name + ".wav", L, R, 48000);
            });
        };
        // 1 音ずつ
        std::vector<Hit> each;
        for (int p = 0; p < kKitPads; ++p) each.push_back ({ p * 0.5, p, 0.9f });
        write ("kit_each_pad", 0, 0, each, 35);

        // ハイハットとシンバル: 刻み、開閉、ペダル、ライド、クラッシュの弱・中・強、柔らかい打撃を重ねた盛り上がり
        std::vector<Hit> cy;
        for (int i = 0; i < 16; ++i) cy.push_back ({ i * 0.136, i % 8 == 6 ? kit::OpenHat : kit::ClosedHat, i % 4 == 0 ? 0.95f : i % 2 ? 0.5f : 0.75f });
        for (int i = 0; i < 4; ++i) cy.push_back ({ 2.6 + i * 0.4, i % 2 ? kit::PedalHat : kit::OpenHat, 0.8f });
        for (int i = 0; i < 12; ++i) if (i % 3 != 1) cy.push_back ({ 4.6 + i * 0.182, kit::Ride, i % 3 ? 0.6f : 0.85f });
        for (int i = 0; i < 3; ++i) cy.push_back ({ 8.5 + i * 2.2, kit::Crash, 0.4f + 0.3f * (float) i });
        write ("cymbals", 0, 0, cy, 16.5);
        {
            Engine e (kKitPads); loadKit (e, kKitPads); auto p = factoryKit()[kit::Crash].p; p.hardness = 0.45f; e.setPad (kit::Crash, p); e.prepare (48000);
            std::vector<Hit> roll; for (int i = 0; i < 40; ++i) roll.push_back ({ i * 0.07, kit::Crash, 0.25f + 0.6f * (float) i / 40 });
            std::vector<float> R; auto L = play (e, roll, 7, 48000, &R);
            std::printf ("%-28s peak %.1f dB\n", "cymbal_swell", db (std::max (peak (L, 0, L.size()), peak (R, 0, R.size()))));
            writeWav (dir + "/cymbal_swell.wav", L, R, 48000);
        }

        // 面 D: ゴングバス 4 種、筒を低い方から、長い筒、速い下降のフィル 2 回
        std::vector<Hit> dd;
        for (int i = 0; i < 4; ++i) dd.push_back ({ i * 1.2, 48 + i, 0.95f });
        for (int i = 0; i < 8; ++i) dd.push_back ({ 5.2 + i * 0.35, 52 + i, 0.9f });
        for (int i = 0; i < 4; ++i) dd.push_back ({ 8.4 + i * 0.45, 60 + i, 0.9f });
        for (int k = 0; k < 2; ++k)
        {
            for (int i = 0; i < 16; ++i) dd.push_back ({ 10.8 + k * 2.4 + i * 0.09, 59 - i / 2, i % 2 ? 0.65f : 0.95f });
            dd.push_back ({ 10.8 + k * 2.4 + 16 * 0.09, 48, 1.0f });
        }
        write ("bank_d_dry", 0, 0, dd, 18);
        write ("bank_d_resonance", 50, 50, dd, 18, 30);

        // 4 小節 (110 BPM): 前半は刻み、後半はタムと金属
        std::vector<Hit> groove;
        const double st = 60.0 / 110 / 4;
        auto line = [&] (int bar, int pad, const char* steps) { for (int i = 0; i < 16; ++i) if (steps[i] != '.') groove.push_back ({ (bar * 16 + i) * st, pad, (float) (steps[i] - '0') / 9 }); };
        for (int bar = 0; bar < 4; ++bar)
        {
            line (bar, kit::Kick, bar % 2 ? "9..5..8...9....." : "9.....8...9..6..");
            line (bar, kit::Snare, "....9..3.2..9...");
            line (bar, kit::ClosedHat, bar < 2 ? "6.4.6.4.6.4.6..." : "6...6...6...6...");
            line (bar, kit::OpenHat, bar < 2 ? "..............6." : "................");
            if (bar == 0) line (bar, kit::Crash, "7...............");
            if (bar >= 2)
            {
                line (bar, kit::Metal, "..7.......6.....");
                line (bar, kit::Block, ".....5.....6....");
                line (bar, kit::Bell, bar == 2 ? "........5......." : "................");
            }
            if (bar == 3) { line (bar, kit::HighTom, "........87......"); line (bar, kit::MidTom, "..........78...."); line (bar, kit::LowTom, "............87.."); line (bar, kit::FloorTom, "..............99"); }
        }
        groove.push_back ({ 64 * st, kit::Kick, 1 });
        groove.push_back ({ 64 * st, kit::Crash, 0.8f });
        std::stable_sort (groove.begin(), groove.end(), [] (const Hit& a, const Hit& b) { return a.t < b.t; });
        const double secs = 64 * st + 3;
        write ("groove_res000", 0, 0, groove, secs);
        write ("groove_res050_react000", 50, 0, groove, secs);
        write ("groove_res050_react050", 50, 50, groove, secs);
        write ("groove_res050_react100", 50, 100, groove, secs);
        write ("groove_link000", 50, 50, groove, secs, 0);
        write ("groove_link030", 50, 50, groove, secs, 30);
        write ("groove_link100", 50, 50, groove, secs, 100);

        // 4 面を使うリズム: コンガとログ、カウベル、ゴングバスと筒
        std::vector<Hit> all;
        std::swap (groove, all);
        for (int bar = 0; bar < 4; ++bar)
        {
            line (bar, kit::Kick, "9.....7...8.....");
            line (bar, kit::Snare, "....8.......8..3");
            line (bar, kit::ClosedHat, "6.3.6.3.6.3.6.3.");
            line (bar, 16, "..6...6....5..6.");
            line (bar, 17, "...5...6.6......");
            line (bar, 27, ".5......5....5..");
            line (bar, 32, bar % 2 ? "7..5..7...5....." : "7..5..7.........");
            // ゴングバスは小節の頭、筒は小節の後ろへ下っていく
            line (bar, bar % 2 ? 49 : 48, "8...............");
            if (bar % 2) for (int i = 0; i < 8; ++i) { std::string s (16, '.'); s[(size_t) (8 + i)] = (char) ('6' + i % 3); line (bar, 59 - i, s.c_str()); }
            if (bar == 0) line (bar, 40, "5...............");
            if (bar == 3) line (bar, 37, "............6...");
        }
        std::stable_sort (groove.begin(), groove.end(), [] (const Hit& a, const Hit& b) { return a.t < b.t; });
        write ("four_banks_link000", 50, 50, groove, secs, 0);
        write ("four_banks_link030", 50, 50, groove, secs, 30);
        write ("four_banks_link100", 50, 50, groove, secs, 100);
        for (auto& j : jobs) j.join();
    }
    std::printf ("%s\n", ok ? "all ok" : "FAILED");
    return ok ? 0 : 1;
}
