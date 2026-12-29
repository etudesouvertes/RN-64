// 部屋の響き（JUCE を使わない）。
// 早い反射: 直方体の部屋の壁・床・天井に映った鏡像 (3 回の反射まで) を、2 本のマイクで拾う
// 後の残響: 16 本か 32 本の遅延線を、エネルギーを変えない行列 (アダマール) で混ぜ続ける回路。線ごとに、高い音ほど早く減らす
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace rn64 {

// 広さ (m)、低い方と高い方の余韻 (秒)、壁 1 回の反射率、早い反射と残響の音量、遅延線の数、入り口で音を散らす長さの倍率。
// 音量は、同梱のデモ曲で、部屋の量 100 % の響きが元の音と同じ大きさになる値。広さと量は見立てで、録音とは比べていない
struct RoomSpec { const char* name; double x, y, z, rtLow, rtHigh, reflect, early, late; int lines; double diffuse; };
constexpr int kRooms = 4;
inline constexpr std::array<RoomSpec, kRooms> kRoomSpecs { {
    { "Small Room",   5.2,  4.1,  2.7, 0.38, 0.20, 0.72, 0.584, 0.1459, 16, 1 },
    { "Large Room",   11.5, 8.3,  4.6, 1.15, 0.50, 0.82, 0.463, 0.1103, 16, 1 },
    { "Small Church", 9,    18,   8,   3.0,  0.80, 0.86, 0.280, 0.0793, 32, 2.5 },
    { "Large Church", 20,   45,   18,  6.5,  1.10, 0.88, 0.254, 0.0725, 32, 4 },
} };

class Room
{
public:
    void prepare (double fs, const RoomSpec& s)
    {
        taps.clear();
        // キットの左右 2 つの音源と、離して立てた 2 本のマイク
        const double src[2][3] { { s.x * 0.5 - 0.6, s.y * 0.34, 0.8 }, { s.x * 0.5 + 0.6, s.y * 0.34, 0.8 } };
        const double mic[2][3] { { s.x * 0.5 - 0.9, s.y * 0.71, 1.7 }, { s.x * 0.5 + 1.0, s.y * 0.73, 1.75 } };
        const double size[3] { s.x, s.y, s.z };
        for (int a = 0; a < 2; ++a)
            for (int m = 0; m < 2; ++m)
            {
                const double direct = distance (src[a], mic[m]);
                for (int i = -3; i <= 3; ++i)
                    for (int j = -3; j <= 3; ++j)
                        for (int k = -2; k <= 2; ++k)
                        {
                            const int order = std::abs (i) + std::abs (j) + std::abs (k), n[3] { i, j, k };
                            if (order == 0 || order > 3) continue;
                            double image[3];
                            for (int c = 0; c < 3; ++c) image[c] = n[c] * size[c] + (n[c] % 2 ? size[c] - src[a][c] : src[a][c]);
                            const double r = distance (image, mic[m]), t = (r - direct) / 343 * fs;  // 直接音が届いてからの遅れ
                            taps.push_back ({ a, m, order - 1, (int) t, (float) (t - (int) t), (float) (std::pow (s.reflect, order) * direct / r * s.early) });
                        }
            }
        std::sort (taps.begin(), taps.end(), [] (const Tap& a, const Tap& b) { return a.delay < b.delay; });

        // 遅延線の長さは、音が壁から壁へ渡る平均の時間のまわりに散らし、重ならないように素数にする
        const double crossing = 4 * s.x * s.y * s.z / (2 * (s.x * s.y + s.y * s.z + s.x * s.z)) / 343;
        count = s.lines;
        for (int i = 0; i < count; ++i)
        {
            int d = (int) (crossing * fs * 1.9 * std::pow (3.2, (i + 0.37 * std::sin (i * 2.4)) / (count - 1.0) - 0.35));
            while (! prime (d)) ++d;
            line[i].assign ((size_t) d, 0.0f);
            const double g0 = std::pow (10, -3 * d / (fs * s.rtLow)), r = std::pow (10, -3 * d / (fs * s.rtHigh)) / g0;
            damp[i] = (float) std::pow ((1 - r) / (1 + r), 48000 / fs);  // 48 kHz で決めた減り方を、ほかのサンプルレートでも保つ
            gain[i] = (float) (g0 * (1 - damp[i]));
        }
        static constexpr double ms[2][kDiffusers] { { 1.13, 2.37, 3.91, 5.83 }, { 1.31, 2.11, 4.27, 5.47 } };
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < kDiffusers; ++i) diffuser[c][i].assign ((size_t) (ms[c][i] * 0.001 * s.diffuse * fs), 0.0f);
        pre = (int) (crossing * fs * 0.9);
        late = (float) s.late;
        mix = 1 / std::sqrt ((float) count);
        lowCut = (float) std::exp (-2 * 3.14159265358979 * 45 / fs);
        wall = 0.6f * (float) std::exp (-2 * 3.14159265358979 * 7000 / fs);
        size_t need = 1;
        while (need < (size_t) std::max (pre, taps.back().delay) + 2) need *= 2;
        for (auto& b : in) b.assign (need, 0.0f);
        clear();
    }

    void clear()
    {
        for (auto& b : in) std::fill (b.begin(), b.end(), 0.0f);
        for (auto& b : line) std::fill (b.begin(), b.end(), 0.0f);
        for (auto& c : diffuser) for (auto& b : c) std::fill (b.begin(), b.end(), 0.0f);
        at = {}; diffAt = {}; damped = {}; bounced = {}; cutIn = {}; cutOut = {};
        pos = 0;
    }

    // 部屋の響きだけを oL・oR に書く
    void process (const float* L, const float* R, float* oL, float* oR, int n)
    {
        const int mask = (int) in[0].size() - 1;
        for (int t = 0; t < n; ++t)
        {
            const float x[2] { L[t], R[t] };
            for (int c = 0; c < 2; ++c)
            {
                cutOut[c] = lowCut * (cutOut[c] + x[c] - cutIn[c]);
                cutIn[c] = x[c];
                in[c][(size_t) pos] = cutOut[c];
            }
            float echo[2][3] {}, out[2] {};
            for (const auto& p : taps)
            {
                const auto& b = in[(size_t) p.source];
                const float s0 = b[(size_t) ((pos - p.delay) & mask)], s1 = b[(size_t) ((pos - p.delay - 1) & mask)];
                echo[p.mic][p.bounce] += p.gain * (s0 + p.part * (s1 - s0));
            }
            for (int m = 0; m < 2; ++m)  // 壁に当たった回数だけ、高い音を減らす
                for (int o = 2; o >= 0; --o)
                {
                    const float y = out[m] + echo[m][o];
                    bounced[m][o] = y + wall * (bounced[m][o] - y);
                    out[m] = bounced[m][o];
                }
            float d[2];
            for (int c = 0; c < 2; ++c)
            {
                float y = in[c][(size_t) ((pos - pre) & mask)];
                for (int i = 0; i < kDiffusers; ++i)
                {
                    auto& b = diffuser[c][i];
                    auto& k = diffAt[c][i];
                    const float z = b[k], w = y + 0.6f * z;
                    y = z - 0.6f * w;
                    b[k] = w;
                    if (++k == b.size()) k = 0;
                }
                d[c] = y;
            }
            float h[kLines], sum[2] {};
            for (int i = 0; i < count; ++i)
            {
                damped[i] = gain[i] * line[i][at[i]] + damp[i] * damped[i];
                h[i] = damped[i];
                sum[i & 1] += i & 2 ? -h[i] : h[i];
            }
            for (int s = 1; s < count; s *= 2)
                for (int i = 0; i < count; ++i)
                    if (! (i & s)) { const float a = h[i], b = h[i | s]; h[i] = a + b; h[i | s] = a - b; }
            for (int i = 0; i < count; ++i)
            {
                line[i][at[i]] = mix * h[i] + (i & 4 ? -1.0f : 1.0f) * (0.8f * d[i & 1] + (i & 8 ? -0.35f : 0.35f) * d[1 - (i & 1)]);
                if (++at[i] == line[i].size()) at[i] = 0;
            }
            oL[t] = out[0] + late * sum[0];
            oR[t] = out[1] + late * sum[1];
            pos = (pos + 1) & mask;
        }
    }

private:
    static constexpr int kLines = 32, kDiffusers = 4;
    struct Tap { int source, mic, bounce, delay; float part, gain; };
    static double distance (const double* a, const double* b) { return std::hypot (a[0] - b[0], a[1] - b[1], a[2] - b[2]); }
    static bool prime (int n) { for (int k = 2; k * k <= n; ++k) if (n % k == 0) return false; return true; }

    std::vector<Tap> taps;
    std::array<std::vector<float>, 2> in;
    std::array<std::vector<float>, kLines> line;
    std::array<std::array<std::vector<float>, kDiffusers>, 2> diffuser;
    std::array<size_t, kLines> at {};
    std::array<std::array<size_t, kDiffusers>, 2> diffAt {};
    std::array<float, kLines> gain {}, damp {}, damped {};
    std::array<std::array<float, 3>, 2> bounced {};
    std::array<float, 2> cutIn {}, cutOut {};
    float mix = 0, late = 0, lowCut = 0, wall = 0;
    int count = 16, pos = 0, pre = 0;
};

// 4 つの部屋の切り替えと、響きの量。全部を先に用意しておき、鳴らすのは選んだ 1 つだけ
class Rooms
{
public:
    static constexpr int kBlock = 64;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (size_t i = 0; i < kRoomSpecs.size(); ++i) room[i].prepare (fs, kRoomSpecs[i]);
        glide = 1.0f - (float) std::exp (-1 / (0.02 * fs));
        now = wanted;
        level = levelTarget;
        reset();
    }
    void reset() { room[(size_t) now].clear(); fade = 0; resting = true; quiet = 0; }

    // 量は 0〜1。2 乗して使うので、50 % で -12 dB。0 なら何も足さない
    void set (int type, float amount)
    {
        wanted = std::clamp (type, 0, kRooms - 1);
        levelTarget = std::clamp (amount, 0.0f, 1.0f) * std::clamp (amount, 0.0f, 1.0f);
    }

    // sL・sR は各パッドが部屋へ送った音。響きを L・R に足す。n は kBlock 以下
    void process (const float* sL, const float* sR, float* L, float* R, int n)
    {
        if (now != wanted && fade <= 0)  // 前の部屋は、余韻だけを短く残して消す
        {
            before = now;
            now = wanted;
            room[(size_t) now].clear();
            if (! resting) fade = 1;
        }
        if (levelTarget == 0 && level < 1e-5f)
        {
            level = 0;
            if (! resting) reset();
            return;
        }
        float most = 0;
        for (int i = 0; i < n; ++i) most = std::max ({ most, std::abs (sL[i]), std::abs (sR[i]) });
        if (most > 1e-7f) { quiet = 0; resting = false; }
        else if (! resting && (quiet += n) > 2 * kRoomSpecs[(size_t) now].rtLow * fs) reset();  // 120 dB 減ったら休む
        if (resting) { level = levelTarget; return; }

        float a[kBlock], b[kBlock], c[kBlock] {}, d[kBlock] {};
        room[(size_t) now].process (sL, sR, a, b, n);
        if (fade > 0)
        {
            const float none[kBlock] {};
            room[(size_t) before].process (none, none, c, d, n);
        }
        const float step = 1 / (0.25f * (float) fs);
        for (int i = 0; i < n; ++i)
        {
            level += glide * (levelTarget - level);
            L[i] += level * (a[i] + fade * c[i]);
            R[i] += level * (b[i] + fade * d[i]);
            fade = std::max (0.0f, fade - step);
        }
    }

private:
    std::array<Room, kRooms> room;
    double fs = 48000, quiet = 0;
    int now = 0, before = 0, wanted = 0;
    float level = 0, levelTarget = 0, fade = 0, glide = 0;
    bool resting = true;
};

}  // namespace rn64
