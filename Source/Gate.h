// ゲートリバーブ（JUCE を使わない）。送ったパッドを叩くと響き、決めた長さで突然切れる。
// Studio: 明るい部屋の残響を強く圧縮し、打点からの時間で切る。Digital: 平らに続いて突然終わる、まばらな雑音の反射
// 開くきっかけは音の大きさではなく打撃そのものなので、弱い音でも開き、ほかのパッドには反応しない
#pragma once
#include "Room.h"
#include <cstdint>

namespace rn64 {

constexpr int kGates = 2;
inline constexpr std::array<const char*, kGates> kGateNames { "Studio Gate", "Digital Gate" };
constexpr float kGateMin = 0.08f, kGateMax = 0.6f;

class Gate
{
public:
    static constexpr int kBlock = Rooms::kBlock;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        room.prepare (fs, { "", 6.5, 5.2, 3.4, 1.9, 1.1, 0.86, 0.30, 0.16, 32, 1.6 });
        lowCut = coef (110); highCut = coef (8500);
        // 反射の並びは、いちばん長いときの分を先に決めておく。長さを変えても、並びは動かない
        std::uint32_t r = 777u;
        auto rnd = [&r] { r ^= r << 13; r ^= r >> 17; r ^= r << 5; return r / 4294967296.0; };
        for (auto& side : taps)
        {
            side.clear();
            for (double t = kStart; t < kStart + kGateMax; t += 1 / kRate)
            {
                const double at = t + rnd() / kRate;
                side.push_back ({ (int) (at * fs), (float) at, rnd() < 0.5 ? -1.0f : 1.0f, 0.0f });
            }
        }
        size_t need = 1;
        while (need < (size_t) (taps[0].back().delay + 2 * kBlock)) need *= 2;
        for (auto& b : in) b.assign (need + kBlock, 0.0f);  // 後ろの kBlock 個は、先頭の写し
        now = wanted;
        shapedFor = -1;
        reset();
    }

    void reset()
    {
        room.clear();
        for (auto& b : in) std::fill (b.begin(), b.end(), 0.0f);
        cutIn = {}; cutOut = {}; soft = {};
        env = open = target = 0;
        pos = left = 0; quiet = 0; resting = true;
        duck = 1;
    }

    void set (int type, float seconds) { wanted = std::clamp (type, 0, kGates - 1); time = std::clamp (seconds, kGateMin, kGateMax); }
    float seconds() const { return time; }

    // amount は、パッドの送り量。Studio は圧縮で強弱が消えるので、叩いた強さと送り量を、開く量に使う
    void strike (float velocity, float amount)
    {
        const float a = std::pow (velocity, 1.3f) * amount;
        target = left > 0 ? std::max (0.7f * target, a) : a;
        left = (int) (time * fs);
    }

    // sL・sR は各パッドが送った音。響きを L・R に足す。n は kBlock 以下
    void process (const float* sL, const float* sR, float* L, float* R, int n)
    {
        float most = 0;
        for (int i = 0; i < n; ++i) most = std::max ({ most, std::abs (sL[i]), std::abs (sR[i]) });
        if (most > 1e-7f) { quiet = 0; resting = false; }
        else if (! resting && (quiet += n) > 3 * fs) { const int l = left; const float t = target; reset(); left = l; target = t; }
        if (resting) { now = wanted; left = std::max (0, left - n); return; }

        float a[kBlock], b[kBlock];
        if (now == 0) studio (sL, sR, a, b, n); else digital (sL, sR, a, b, n);
        const float step = 1 / (0.005f * (float) fs);
        for (int i = 0; i < n; ++i)
        {
            duck = std::clamp (duck + (now == wanted ? step : -step), 0.0f, 1.0f);  // 種類を替えるときは、いったん絞ってから替える
            const float x[2] { a[i], b[i] };
            float y[2];
            for (size_t c = 0; c < 2; ++c) { cutOut[c] = lowCut * (cutOut[c] + x[c] - cutIn[c]); cutIn[c] = x[c]; y[c] = cutOut[c]; }
            L[i] += duck * y[0];
            R[i] += duck * y[1];
        }
        if (now != wanted && duck <= 0) { const int l = left; const float t = target; reset(); left = l; target = t; resting = false; duck = 0; now = wanted; }
    }

private:
    static constexpr double kRate = 2600, kStart = 0.006;            // 反射の数 (1 秒あたり) と、最初の反射までの時間
    static constexpr float kStudioLevel = 0.194f, kDigitalLevel = 0.0628f;  // 聴き比べで選ばれた量
    struct Tap { int delay; float at, sign, gain; };
    float coef (double hz) const { return (float) std::exp (-2 * 3.14159265358979 * hz / fs); }

    void studio (const float* sL, const float* sR, float* a, float* b, int n)
    {
        room.process (sL, sR, a, b, n);
        const float fall = 1 / (0.09f * (float) fs), rise = 1 / (0.0015f * (float) fs), shut = 1 - 1 / (0.007f * (float) fs);
        for (int i = 0; i < n; ++i)
        {
            const float m = std::max (std::abs (a[i]), std::abs (b[i]));
            env = m > env ? m : env + fall * (m - env);
            if (left > 0) { --left; open += rise * (target - open); } else open *= shut;
            const float g = open > 1e-6f ? kStudioLevel * open * std::pow (env + 3e-4f, -0.8f) : 0.0f;
            a[i] *= g;
            b[i] *= g;
        }
    }

    void digital (const float* sL, const float* sR, float* a, float* b, int n)
    {
        if (shapedFor != time)
        {
            shapedFor = time;
            const double length = time - 0.01;
            for (size_t c = 0; c < 2; ++c)
            {
                used[c] = 0;
                for (auto& t : taps[c])
                {
                    const double z = (t.at - kStart) / length;
                    if (z >= 1.02) break;
                    t.gain = kDigitalLevel * t.sign * (float) (std::min (1.0, z / 0.05) * std::pow (10, -z * 3 / 20) * std::min (1.0, (1.02 - z) / 0.03));
                    ++used[c];
                }
            }
        }
        const int size = (int) in[0].size() - kBlock, mask = size - 1;
        for (int i = 0; i < n; ++i)
        {
            const int p = (pos + i) & mask;
            const float x[2] { 0.75f * sL[i] + 0.25f * sR[i], 0.75f * sR[i] + 0.25f * sL[i] };
            for (size_t c = 0; c < 2; ++c) { in[c][(size_t) p] = x[c]; if (p < kBlock) in[c][(size_t) (size + p)] = x[c]; }
        }
        float* const out[2] { a, b };
        for (size_t c = 0; c < 2; ++c)
        {
            float y[kBlock] {};
            for (int k = 0; k < used[c]; ++k)
            {
                const auto& t = taps[c][(size_t) k];
                const float* x = in[c].data() + ((pos - t.delay) & mask);
                for (int i = 0; i < n; ++i) y[i] += t.gain * x[i];
            }
            for (int i = 0; i < n; ++i) { soft[c] = y[i] + highCut * (soft[c] - y[i]); out[c][i] = soft[c]; }
        }
        pos = (pos + n) & mask;
        left = std::max (0, left - n);
    }

    Room room;
    std::array<std::vector<Tap>, 2> taps;
    std::array<std::vector<float>, 2> in;
    std::array<int, 2> used {};
    std::array<float, 2> cutIn {}, cutOut {}, soft {};
    double fs = 48000, quiet = 0;
    float time = 0.28f, shapedFor = -1, env = 0, open = 0, target = 0, duck = 1, lowCut = 0, highCut = 0;
    int now = 0, wanted = 0, pos = 0, left = 0;
    bool resting = true;
};

}  // namespace rn64
