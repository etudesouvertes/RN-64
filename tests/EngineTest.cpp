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
static std::string text (const char* f, A... a) { char s[240]; std::snprintf (s, sizeof s, f, a...); return s; }

static void loadKit (Engine& e, int pads)
{
    for (int p = 0; p < pads; ++p)
    {
        auto pp = protoKit()[(size_t) (p % kProtoPads)].p;
        pp.tune *= 1.0f + 0.13f * (float) (p / kProtoPads);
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
        while (h < hits.size() && hits[h].t * fs <= i) { e.strike (hits[h].pad, hits[h].vel); ++h; }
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
    FILE* f = nullptr;
    if (fopen_s (&f, path.c_str(), "wb") != 0 || ! f) { std::printf ("cannot write %s\n", path.c_str()); return; }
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

    for (int p = 0; p < kProtoPads; ++p)
        checks.push_back ({ std::string ("level ") + protoKit()[(size_t) p].name, [p] (std::string& d)
        {
            Engine e (3); loadKit (e, 3); e.prepare (48000);
            auto x = play (e, { { 0, p, 1.0f } }, 6, 48000);
            const double pk = peak (x, 0, x.size()), end = rms (x, x.size() - 4800, x.size());
            d = text ("peak %.1f dB, end %.0f dB", db (pk), db (end));
            return pk > 0.05 && pk < 1.0 && end < 0.01;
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
                    const int n = 2 + (int) (u (g) * 14);
                    Engine e (n);
                    auto rnd = [&] {
                        PadParams pp;
                        pp.tune = 25 * std::pow (160.0f, u (g)); pp.material = u (g); pp.decay = 0.05f * std::pow (120.0f, u (g));
                        pp.tone = u (g); pp.hardness = u (g); pp.position = u (g); pp.mass = 0.1f * std::pow (100.0f, u (g));
                        pp.bend = 24 * u (g); pp.wires = u (g); pp.send = u (g) < 0.2f ? 0.0f : u (g);
                        return pp; };
                    for (int p = 0; p < n; ++p) e.setPad (p, rnd());
                    e.setCoupling (1);
                    e.setReact (trial % 3 == 0 ? 0.0f : u (g));
                    if (trial % 2) e.testRateScale = 80;  // 半分は、つまみの上限の 80 倍の結合で
                    e.prepare (fs);
                    std::vector<float> L (256), R (256);
                    for (int b = 0; b < (int) (1.5 * fs / 256); ++b)
                    {
                        if (b % 8 == 0) e.strike ((int) (u (g) * (float) n), u (g));
                        if (b % 50 == 0) e.setReact (u (g));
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
                    if (e1 > 0) worst = std::max (worst, 10 * std::log10 ((e2 + 1e-30) / e1));
                }
                d = text ("loudest %.0f dB, after 0.5 s at worst %+.2f dB", loudest, worst);
                return worst < 0.05 && loudest < 45;
            } });

    checks.push_back ({ "coupling 0 keeps pads silent", [] (std::string& d)
    {
        Engine e (3); loadKit (e, 3); e.prepare (48000);
        play (e, { { 0, 0, 1.0f } }, 0.5, 48000);
        const double a = e.pad (1).energy() + e.pad (2).energy();
        d = text ("others' energy %g", a);
        return a == 0;
    } });

    for (int src = 0; src < 3; ++src)
        checks.push_back ({ std::string ("resonance from ") + protoKit()[(size_t) src].name, [src] (std::string& d)
        {
            // ほかのパッドだけの音を、叩いたパッドの音量を 0 にして測る
            double own = 0; std::string s;
            bool ok = true; double last = 0;
            for (float c : { 0.0f, 0.25f, 0.5f, 1.0f })
            {
                Engine e (3); loadKit (e, 3); e.setCoupling (c);
                if (c > 0) { auto pp = protoKit()[(size_t) src].p; pp.level = 0; e.setPad (src, pp); }
                e.prepare (48000);
                auto x = play (e, { { 0, src, 1.0f } }, 1, 48000);
                const double r = rms (x, 0, 24000);
                if (c == 0) own = r;
                else { s += text ("%.0f%%: %.1f dB  ", c * 100, db (r / own)); ok = ok && r > last; last = r; }
            }
            d = "others vs own " + s;
            return ok && last > own * 0.18;  // 100 % で -15 dB より大きく
        } });

    checks.push_back ({ "pitch with coupling", [] (std::string& d)
    {
        double worst = 0; std::string s;
        for (int p = 0; p < 3; ++p)
            for (float c : { 0.0f, 0.5f, 1.0f })
            {
                Engine e (3); loadKit (e, 3);
                auto pp = protoKit()[(size_t) p].p; pp.bend = 0; pp.wires = 0; pp.decay = 3; e.setPad (p, pp);
                e.setCoupling (c); e.prepare (48000);
                auto x = play (e, { { 0, p, 0.8f } }, 1.2, 48000);
                const double f = findFreq (x, 9600, 38400, pp.tune, 0.12, 48000), cents = 1200 * std::log2 (f / pp.tune);
                s += text ("%.0f ", cents);
                worst = std::max (worst, std::abs (cents));
            }
        d = "cents: " + s;
        return worst < 50;
    } });

    // キックが、鳴っている金属の響きをどれだけ作り変えるか: 一緒に鳴らした音と「別々に鳴らした音の和」との差を、金属の余韻と比べる
    checks.push_back ({ "React: kick reshapes the metal", [] (std::string& d)
    {
        std::string s; double at0 = 0, at100 = 0;
        for (float react : { 0.0f, 0.5f, 1.0f })
        {
            auto go = [react] (std::vector<Hit> h) {
                Engine e (3); loadKit (e, 3); e.setCoupling (0.5f); e.setReact (react); e.prepare (48000);
                return play (e, h, 1.2, 48000); };
            auto diff = go ({ { 0, 2, 1 }, { 0.3, 0, 1 } });
            const auto metal = go ({ { 0, 2, 1 } }), kick = go ({ { 0.3, 0, 1 } });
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
        Engine e (3); loadKit (e, 3); e.setReact (1); e.prepare (48000);
        play (e, { { 0, 0, 1.0f } }, 0.5, 48000);
        const double a = e.pad (1).energy() + e.pad (2).energy();
        d = text ("others' energy at Resonance 0: %g", a);
        return a == 0;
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
    for (int n : { 3, 16, 64 })
    {
        Engine e (n); loadKit (e, n); e.setCoupling (0.5f); e.prepare (48000);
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
        std::vector<Hit> beat;
        for (int bar = 0; bar < 2; ++bar)
        {
            const double b = bar * 2.0;  // 120 BPM
            for (auto h : std::initializer_list<Hit> { { 0, 0, 1 }, { 0.5, 1, 0.9f }, { 0.75, 0, 0.7f }, { 1.0, 2, 0.5f }, { 1.25, 0, 0.9f }, { 1.5, 1, 1 }, { 1.875, 1, 0.35f } })
                beat.push_back ({ b + h.t, h.pad, h.vel });
        }
        beat.push_back ({ 4.0, 0, 1 });
        for (int c : { 0, 25, 50, 100 })
        {
            Engine e (3); loadKit (e, 3); e.setCoupling ((float) c / 100); e.prepare (48000);
            std::vector<float> R;
            auto L = play (e, beat, 7, 48000, &R);
            std::printf ("beat coupling %3d%%: peak %.1f dB\n", c, db (std::max (peak (L, 0, L.size()), peak (R, 0, R.size()))));
            writeWav (dir + text ("/beat_coupling_%03d.wav", c), L, R, 48000);
        }
    }
    if (argc > 1)
    {
        const std::string dir = argv[1];
        auto write = [&] (const std::string& name, int resonance, int react, bool muteKick, const std::vector<Hit>& h, double secs)
        {
            Engine e (3); loadKit (e, 3);
            if (muteKick) { auto pp = protoKit()[0].p; pp.level = 0; e.setPad (0, pp); }
            e.setCoupling ((float) resonance / 100); e.setReact ((float) react / 100); e.prepare (48000);
            std::vector<float> R;
            auto L = play (e, h, secs, 48000, &R);
            std::printf ("%-28s peak %.1f dB\n", name.c_str(), db (std::max (peak (L, 0, L.size()), peak (R, 0, R.size()))));
            writeWav (dir + "/" + name + ".wav", L, R, 48000);
        };
        // キックだけのリズム
        std::vector<Hit> kicks, metalKicks, groove;
        for (int bar = 0; bar < 2; ++bar)
            for (auto h : std::initializer_list<Hit> { { 0, 0, 1 }, { 0.375, 0, 0.6f }, { 0.75, 0, 0.8f }, { 1.25, 0, 1 }, { 1.5, 0, 0.5f } })
                kicks.push_back ({ bar * 2.0 + h.t, h.pad, h.vel });
        // 小節の頭で金属を鳴らし、その響きの中でキックを打つ。後半はキックの位置だけを変える
        for (int bar = 0; bar < 4; ++bar)
        {
            const double b = bar * 2.0;
            metalKicks.push_back ({ b, 2, 1 });
            for (double t : bar < 2 ? std::vector<double> { 0.5, 1.0, 1.5 } : std::vector<double> { 0.375, 0.75, 1.125, 1.625 }) metalKicks.push_back ({ b + t, 0, 1 });
            for (auto h : std::initializer_list<Hit> { { 0, 0, 1 }, { 0.25, 2, 0.8f }, { 0.5, 1, 0.9f }, { 0.75, 2, 0.6f }, { 0.875, 0, 0.8f }, { 1.25, 0, 0.9f }, { 1.375, 2, 0.7f }, { 1.5, 1, 1 }, { 1.875, 1, 0.35f } })
                groove.push_back ({ b + h.t, h.pad, h.vel });
        }
        write ("kick_only_000", 0, 0, false, kicks, 5.5);
        write ("kick_only_050", 50, 0, false, kicks, 5.5);
        write ("kick_only_100", 100, 0, false, kicks, 5.5);
        write ("kick_only_100_kick_muted", 100, 0, true, kicks, 5.5);
        for (int react : { 0, 50, 100 })
        {
            write (text ("react_%03d_metal_and_kicks", react), 50, react, false, metalKicks, 10);
            write (text ("react_%03d_groove", react), 50, react, false, groove, 10);
        }
    }
    std::printf ("%s\n", ok ? "all ok" : "FAILED");
    return ok ? 0 : 1;
}
