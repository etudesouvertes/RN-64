// RN-64: 互いに響き合うドラムキットの音源（JUCE を使わない）。
//
// パッド 1 つ = モードの集まり。各モード: q'' + 2σ q' + ω² q = φ_s F_打撃 + φ_c F_結合（半陰的オイラー）
//
// 結合（ジャイロ結合）: パッドの結合点の速度 u_p を、バスごとに 2 つの和 α = Σ a_p u_p、β = Σ b_p u_p に集め、
//   力 F_p = Σ_バス (a_p β - b_p α) を返す。Σ F_p u_p = 0 なので、結合はエネルギーを作りも捨てもせず、パッドの間で移すだけ。
//   u_p には、サンプルの前と後の速度の平均を使う（小さな連立方程式で解く）。このとき ½v² + ½ω² q_n q_(n-1) の和が結合では厳密に変わらず、
//   dt ω < 2 なら正なので、結合をどれだけ強くしても発散しない。後の速度だけで解くと、強い結合で発散した（試験 stability で確認）。
//   ばねでつなぐ方式は、強くすると音程が 200 セントほどずれたのでやめた（2026-12-28）。
// React: どれかのパッドを叩いた瞬間に結合が開き、すぐ閉じる。結合全体に、時間で動く倍率 g をかける。
//   F_p = g (a_p β - b_p α)、α・β も g 倍の a・b で作るので、g をどう動かしても上の性質 (エネルギーを作らない) は変わらない。
// 総当たりではないので、計算量はパッド数に比例する。
#pragma once
#ifdef _MSC_VER
#pragma warning(disable : 4324)  // alignas によるパディングは意図どおり
#endif
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <immintrin.h>
#include <vector>
#include "Gate.h"

namespace rn64 {

constexpr int kMaxPads = 64;
constexpr int kMinModes = 64;   // Density 0 % のときのモードの数
constexpr int kModes = 512;     // Density 100 % のとき。8 の倍数
constexpr int kHigh = 128;      // 皮の高い響き (最低音の 7〜68 倍) を受け持つモードの数。8 の倍数
constexpr int kAllModes = kModes + kHigh;
constexpr int kBank = 16;       // 1 面のパッドの数
constexpr int kBanks = kMaxPads / kBank;
constexpr int kBuses = 2;       // 面ごとの共鳴バスの数 (面どうしをつなぐバスも同じ数)。1 本では、ほとんど響き合わない組ができる（docs/development.md）
constexpr int kChunk = 32;      // この長さごとに、つまみの値を音源の係数へ移す
constexpr double kPi = 3.14159265358979323846;

struct PadParams
{
    float tune = 100;       // 最低モードの周波数 (Hz)
    float material = 0;     // 0 = 膜、1 = 金属の板
    float decay = 1;        // 最低モードあたりの余韻 T60 (秒)
    float tone = 0.5f;      // 高い倍音の残りやすさ (0〜1)
    float hardness = 0.5f;  // 叩くものの硬さ (0〜1)
    float position = 0.3f;  // 打点 (0 = 中心、1 = 縁)
    float mass = 1;         // 重さ。重いほど、ほかのパッドに揺らされにくい
    float bend = 0;         // 叩いた直後の音程の上がり (半音)
    float wires = 0;        // 響き線 (0〜1)
    float density = 0;      // モードの数 (0 = 64 個、1 = 512 個)。シンバルの密な響きに使う
    float shimmer = 0;      // 強く揺れたときに、響きがモードの間で混ざって高い音が湧く度合い
    float tube = 0;         // 胴の筒の中の空気が鳴る度合い (0〜1)。筒の長さは、Tune の高さで鳴るものとする
    float level = 1;        // 音量 (倍率)
    float pan = 0;          // -1〜1
    float send = 1;         // 共鳴への参加 (0 = 参加しない)
    float react = 1;        // 叩いたときに結合を開く度合い (全体の React にかける)
    float room = 1;         // 部屋の響きへ送る量
    float gate = 0;         // ゲートリバーブへ送る量
    float cut = 0;          // ゲートが閉じるとき、パッド自身の余韻も切る度合い
    float pedal = 0;        // ハイハットのペダルが効く度合い
    float hits = 1;         // 1 回叩いたときに鳴る回数 (整数)。フラムや、大勢の手拍子
    float spread = 20;      // 最初の打から最後の打までの時間 (ミリ秒)
    float air = 0;          // 空気の雑音の割合 (0 = 板や皮の音だけ、1 = 雑音だけ)。雑音の高さは Tune、長さは Decay

    bool operator== (const PadParams&) const = default;
};

// 膜と板のモードの表。起動時に 1 度だけ計算する
struct ModeTables
{
    static constexpr int kR = 129;
    std::array<double, kModes> drumLog {}, plateLog {};  // 最低モードとの周波数の比の対数
    std::array<int, kModes> drumM {};
    std::array<std::array<float, kR>, kModes> drumShape {};  // 半径方向の形 (r = 0〜1)
    std::array<int, kModes> plateMx {}, plateMy {};
    std::array<float, kModes> portDrum {}, portPlate {}, pickDrum {}, pickPlate {};  // 結合点と収音点の値
    std::array<float, kModes> volDrum {}, volPlate {};  // 面全体が押し出す空気の量

    // 皮の高い響き: 実際の膜では何千個もあるモードから、対数の間隔で選んだもの。1 個が代表する数の平方根だけ、音を大きくする
    std::array<double, kHigh> highLog {};
    std::array<std::array<float, kR>, kHigh> highShape {};
    std::array<float, kHigh> highPick {};

    static const ModeTables& get() { static const ModeTables t; return t; }

    float drum (int i, double r, double theta) const { return drumAt (i, r, std::cos (drumM[i] * theta)); }
    float drumAt (int i, double r, double turn) const
    {
        const double x = std::clamp (r, 0.0, 1.0) * (kR - 1);
        const int k = std::min ((int) x, kR - 2);
        const float a = (float) (x - k);
        return (drumShape[i][k] * (1 - a) + drumShape[i][k + 1] * a) * (float) turn;
    }
    float high (int i, double r) const
    {
        const double x = std::clamp (r, 0.0, 1.0) * (kR - 1);
        const int k = std::min ((int) x, kR - 2);
        const float a = (float) (x - k);
        return highShape[i][k] * (1 - a) + highShape[i][k + 1] * a;
    }
    std::array<int, kHigh> highM {};
    // 打点での値に使う cos・sin の引数の倍数 (drumM・highM、plateMx・plateMy) の上限。同じ倍数のモードが多いので、打点ごとに 1 度だけ計算して使い回す
    static constexpr int kTurns = 144, kWaves = 60;
    std::array<int, kModes> plateReach {};  // 0〜i 番の板のモードで、いちばん大きい倍数
    float plate (int i, double x, double y) const
    {
        return 2.0f * (float) (std::sin (plateMx[i] * kPi * x) * std::sin (plateMy[i] * kPi * y));
    }

private:
    ModeTables()
    {
        struct Mode { double z; int m, n; };
        std::vector<Mode> d, p;
        // 円い膜: ベッセル関数 J_m の零点
        for (int m = 0; m < 72; ++m)
        {
            auto J = [m] (double x) { return std::cyl_bessel_j ((double) m, x); };
            double prev = 0.5, fp = J (prev);
            for (double x = 0.6; x < 70; x += 0.1)
            {
                const double f = J (x);
                if (fp * f < 0)
                {
                    double a = prev, b = x, fa = fp;
                    for (int it = 0; it < 50; ++it)
                    {
                        const double c = 0.5 * (a + b), fc = J (c);
                        if (fa * fc <= 0) b = c; else { a = c; fa = fc; }
                    }
                    d.push_back ({ 0.5 * (a + b), m, 0 });
                }
                prev = x; fp = f;
            }
        }
        // 周りを支えた長方形の板: 周波数 ∝ (mx/a)² + (my/b)²。縦横比は、同じ高さのモードが重ならない値
        constexpr double aspect = 1.379;
        for (int mx = 1; mx < 60; ++mx)
            for (int my = 1; my < 60; ++my) p.push_back ({ mx * mx + my * my * aspect * aspect, mx, my });
        auto less = [] (const Mode& a, const Mode& b) { return a.z < b.z; };
        std::sort (d.begin(), d.end(), less);
        std::sort (p.begin(), p.end(), less);
        for (size_t i = 0; i < (size_t) kModes; ++i)
        {
            drumLog[i] = std::log (d[i].z / d[0].z);
            drumM[i] = d[i].m;
            volDrum[i] = d[i].m == 0 ? (float) ((std::cyl_bessel_j (1.0, d[i].z) > 0 ? 2.0 : -2.0) / d[i].z) : 0.0f;
            volPlate[i] = p[i].m % 2 && p[i].n % 2 ? (float) (8 / (kPi * kPi * p[i].m * p[i].n)) : 0.0f;
            const double norm = (d[i].m == 0 ? 1.0 : std::sqrt (2.0)) / std::abs (std::cyl_bessel_j (d[i].m + 1.0, d[i].z));
            for (int k = 0; k < kR; ++k)
                drumShape[i][k] = (float) (norm * std::cyl_bessel_j ((double) d[i].m, d[i].z * k / (kR - 1.0)));
            plateLog[i] = std::log (p[i].z / p[0].z);
            plateMx[i] = p[i].m;
            plateMy[i] = p[i].n;
            plateReach[i] = std::max ({ i > 0 ? plateReach[i - 1] : 0, p[i].m, p[i].n });
        }
        for (int i = 0; i < kModes; ++i)
        {
            portDrum[i] = drum (i, 0.80, 0.55);  portPlate[i] = plate (i, 0.13, 0.19);
            pickDrum[i] = drum (i, 0.42, 0.9);   pickPlate[i] = plate (i, 0.37, 0.29);
        }
        makeHighModes (d[0].z);
    }

    void makeHighModes (double z0)
    {
        constexpr double lo = 17.9, hi = 165;  // 膜のモードの番号 z の範囲。lo は、Density 0 % の 64 個の上の端
        struct Mode { double z; int m; };
        std::vector<Mode> h;
        std::uint32_t r = 99991u;
        for (int i = 0; i < kHigh; ++i)
            while ((int) h.size() == i)
            {
                r ^= r << 13; r ^= r >> 17; r ^= r << 5;
                const double from = lo * std::pow (hi / lo, i / (kHigh - 1.0));
                const int m = (int) (from * 0.85 * (r >> 8) / 16777216.0);
                auto J = [m] (double x) { return std::cyl_bessel_j ((double) m, x); };
                double x = from;
                const double fx = J (x);
                int step = 0;
                while (step < 80 && fx * J (x + 0.05) >= 0) { x += 0.05; ++step; }
                if (step == 80) continue;
                double a = x, b = x + 0.05;
                for (int it = 0; it < 40; ++it) { const double c = 0.5 * (a + b); if (fx * J (c) > 0) a = c; else b = c; }
                if (std::none_of (h.begin(), h.end(), [&] (const Mode& o) { return o.m == m && std::abs (o.z - a) < 0.01; })) h.push_back ({ a, m });
            }
        std::sort (h.begin(), h.end(), [] (const Mode& a, const Mode& b) { return a.z < b.z; });
        for (int i = 0; i < kHigh; ++i)
        {
            const auto [z, m] = h[(size_t) i];
            highLog[i] = std::log (z / z0);
            highM[i] = m;
            const double norm = (m == 0 ? 1.0 : std::sqrt (2.0)) / std::abs (std::cyl_bessel_j (m + 1.0, z));
            for (int k = 0; k < kR; ++k) highShape[i][k] = (float) (norm * std::cyl_bessel_j ((double) m, z * k / (kR - 1.0)));
            const double stands = z / 4 * z * std::log (hi / lo) / (kHigh - 1);  // 膜のモードは、z の幅 1 あたり約 z / 4 個
            highPick[i] = (float) (high (i, 0.42) * std::cos (m * 0.9) * std::sqrt (stands * lo / z));
        }
    }
};

inline float hsum (__m256 x)
{
    const __m128 a = _mm_add_ps (_mm256_castps256_ps128 (x), _mm256_extractf128_ps (x, 1));
    const __m128 b = _mm_add_ps (a, _mm_movehl_ps (a, a));
    return _mm_cvtss_f32 (_mm_add_ss (b, _mm_shuffle_ps (b, b, 1)));
}

// 4 個ずつの exp と sin。キットを替えた直後は、1 ミリ秒に何万回も要るので。誤差は double の最後の桁くらいで、float に直すと std:: と同じになる
inline __m256d exp4 (__m256d x)  // |x| < 700
{
    const __m256d n = _mm256_round_pd (_mm256_mul_pd (x, _mm256_set1_pd (1.4426950408889634)), _MM_FROUND_TO_NEAREST_INT | _MM_FROUND_NO_EXC);
    const __m256d t = _mm256_fnmadd_pd (n, _mm256_set1_pd (1.90821492927058770002e-10), _mm256_fnmadd_pd (n, _mm256_set1_pd (6.93147180369123816490e-01), x));
    __m256d y = _mm256_set1_pd (1.0 / 6227020800.0);
    for (const double c : { 1 / 479001600.0, 1 / 39916800.0, 1 / 3628800.0, 1 / 362880.0, 1 / 40320.0, 1 / 5040.0, 1 / 720.0, 1 / 120.0, 1 / 24.0, 1 / 6.0, 0.5, 1.0, 1.0 })
        y = _mm256_fmadd_pd (y, t, _mm256_set1_pd (c));
    const __m256i power = _mm256_slli_epi64 (_mm256_add_epi64 (_mm256_cvtepi32_epi64 (_mm256_cvtpd_epi32 (n)), _mm256_set1_epi64x (1023)), 52);
    return _mm256_mul_pd (y, _mm256_castsi256_pd (power));
}
inline __m256d sin4 (__m256d x)  // 0 <= x < 1.2
{
    const __m256d z = _mm256_mul_pd (x, x);
    __m256d y = _mm256_set1_pd (1 / 51090942171709440000.0);
    for (const double c : { -1 / 121645100408832000.0, 1 / 355687428096000.0, -1 / 1307674368000.0, 1 / 6227020800.0, -1 / 39916800.0, 1 / 362880.0, -1 / 5040.0, 1 / 120.0, -1 / 6.0 })
        y = _mm256_fmadd_pd (y, z, _mm256_set1_pd (c));
    return _mm256_fmadd_pd (_mm256_mul_pd (x, z), y, x);
}

class Pad
{
public:
    // 結合の計算に使う (Engine が読む)
    float u = 0;       // 結合点の速度の、サンプルの前と後の平均 (結合の力を入れる前)
    double mob = 0;    // 結合点に力 1 を加えたときの、その平均の増え方
    bool awake = false;
    bool advanced = false;  // 次のサンプルの advance を、もう済ませてある

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        dt = (float) (1.0 / fs);
        bendDecay = (float) std::exp (-1.0 / (0.035 * fs));
        wireRelease = (float) std::exp (-1.0 / (0.030 * fs));
        clashRelease = (float) std::exp (-1.0 / (0.004 * fs));
        clashCoef = (float) std::exp (-2.0 * kPi * 5000.0 / fs);
        hpCoef = (float) std::exp (-2.0 * kPi * 1800.0 / fs);
        lpCoef = 1.0f - (float) std::exp (-2.0 * kPi * std::min (9000.0, 0.4 * fs) / fs);
        dirty = true;
        shaped = false;
        handRng = handSeed;
        shiftX = shiftY = 0;
        reset();
    }

    void reset()
    {
        std::fill (std::begin (q), std::end (q), 0.0f);
        std::fill (std::begin (v), std::end (v), 0.0f);
        std::fill (std::begin (airQ), std::end (airQ), 0.0f);
        std::fill (std::begin (airV), std::end (airV), 0.0f);
        aheadOk = false;
        u = clashEnv = clashHp = clashPrev = bendEnv = wireEnv = hpState = hpPrev = lpState = 0;
        pulsePos = pulseLen = tipPos = tipLen = 0;
        queued = nextHit = clock = 0;
        dampMul = 1;
        puffShort = puffTail = puffEnv = puffA = puffB = 0;
        puffLow[0] = puffLow[1] = puffHigh[0] = puffHigh[1] = 0;
        awake = highAwake = false;
        sinceHit = holdLeft = 0;
        body = 1;
        shutting = false;
        chokeMul = 1;
    }

    static void warmUp() { ModeTables::get(); MixerSeeds::get(); }  // 表は、音のスレッドで初めて使う前に作っておく
    void setSeed (std::uint32_t s) { rng = s; handSeed = handRng = s * 2654435761u + 1; }
    void setTarget (const PadParams& p) { target = p; }
    const PadParams& params() const { return now; }
    const PadParams& goal() const { return target; }
    void snapToTarget() { now = target; dirty = true; }

    // つまみの値へなめらかに寄せる。変わったら true
    bool glide()
    {
        if (now == target && ! dirty) return false;
        const float a = 1.0f - std::exp (-(float) kChunk * dt / 0.015f);
        auto lin = [a] (float& x, float t) { x += a * (t - x); if (std::abs (t - x) < 1e-4f * (1.0f + std::abs (t))) x = t; };
        auto geo = [a] (float& x, float t) { x *= std::pow (t / x, a); if (std::abs (t - x) < 1e-4f * t) x = t; };
        geo (now.tune, target.tune); geo (now.decay, target.decay); geo (now.mass, target.mass);
        lin (now.material, target.material); lin (now.tone, target.tone); lin (now.hardness, target.hardness);
        lin (now.position, target.position); lin (now.bend, target.bend); lin (now.wires, target.wires);
        lin (now.level, target.level); lin (now.pan, target.pan); lin (now.send, target.send);
        lin (now.density, target.density); lin (now.shimmer, target.shimmer);
        lin (now.tube, target.tube); lin (now.room, target.room);
        lin (now.gate, target.gate); lin (now.cut, target.cut);
        lin (now.pedal, target.pedal);
        lin (now.air, target.air);
        now.hits = target.hits;
        now.spread = target.spread;
        now.react = target.react;
        dirty = false;
        return true;
    }

    // 形・周波数・減衰を now から決める
    void updateModes()
    {
        const float m = std::clamp (now.material, 0.0f, 1.0f);
        // これより上のモードは鳴らさない。Bend で ω が b 倍になったときも dt ω = 2 b sin(π f / fs) ≤ 1.78 (< 2) に収める。
        // 周波数を b で割るだけでは足りない (sin は直線ではないので、b が 1.6 を超えると 2 を超えて発散した)
        const double top = fs / kPi * std::asin (0.89 / std::pow (2.0, std::max (0.0f, now.bend) / 12.0));
        // 音量や送り量だけを動かしたときは、モードは前のまま使える
        const std::array<float, 8> shape { now.tune, now.material, now.decay, now.tone, now.position, now.mass, now.bend, now.density };
        if (! shaped || shape != shapedFor) shapeModes (m, top);
        shapedFor = shape;
        shaped = true;
        aheadOk = false;
        if (now.shimmer > 0 || now.pedal > 0) updateMixer();
        if (now.tube > 0) updateTube (m, top);
        const double a = (now.pan + 1) * 0.25 * kPi;
        gainL = now.level * (float) (std::cos (a) * std::sqrt (2.0));
        gainR = now.level * (float) (std::sin (a) * std::sqrt (2.0));
    }

    void shapeModes (float m, double top)
    {
        const auto& t = ModeTables::get();
        const double s = 1.0 / std::sqrt ((double) now.mass);
        const double loss = 6.0 * std::pow (0.004, (double) now.tone);
        const double count = kMinModes * std::pow ((double) kModes / kMinModes, (double) now.density);
        const int used = std::min (kModes, ((int) std::ceil (count) + 7) / 8 * 8);
        placeStrike (used);
        for (int i = used; i < modes; ++i) silence (i);
        modes = used;
        const double logTune = std::log ((double) now.tune);
        mob = 0;
        Tuned tuned;
        tuneModes (tuned, t.drumLog.data(), t.plateLog.data(), modes, m, logTune, loss, top);
        for (int i = 0; i < modes; ++i)
        {
            const double f = tuned.freq[i];
            const double fade = std::min (1.0, (count - i) / 8 + 1);  // Density を動かしたとき、端のモードをなめらかに出し入れする
            if (f > top || fade <= 0)  // 周波数は低い順に並んでいるので、ここから先は鳴らさない
            {
                for (int k = i; k < modes; ++k) silence (k);
                modes = std::max (8, (i + 7) / 8 * 8);
                break;
            }
            const float dinv = (float) tuned.inverse[i];
            omega2[i] = (float) tuned.omega2[i];
            c2[i] = omega2[i] * dt * dinv;
            c1[i] = (float) tuned.keep[i];
            auto mix = [&] (float drum, float plate) { return (float) (s * fade * ((1 - m) * drum + m * plate)); };
            hitScale[i] = s * fade;
            hitLoss[i] = dinv;
            phs[i] = hitShape (i);
            phcRaw[i] = mix (t.portDrum[i], t.portPlate[i]);
            phc[i] = phcRaw[i] * dinv;
            // 収音点。音量が重さで変わらないように、s を 2 回打ち消す (叩く側と拾う側)。
            // 薄い板は、低い揺れを音として出しにくい。Density を上げるほど、低い方の出方を弱くする
            const double radiate = 1.0 - now.density * kThin / (kThin + f);
            php[i] = (float) (mix (t.pickDrum[i], t.pickPlate[i]) * now.mass * radiate);
            mob += 0.5 * (double) phcRaw[i] * phc[i] * dt;
        }
        updateHigh (m, top, logTune, loss, s);
    }

    // hold: 打ってから、Gate Cut が余韻を切るまでのサンプル数
    // human: 叩くたびの揺らぎ (0〜1)。打点・硬さ・強さを少しずつ散らす。タイミングは変えない
    void strike (float velocity, int hold = 0, float human = 0)
    {
        sinceHit = 0;
        holdLeft = hold;
        velocity = std::clamp (velocity, 0.0f, 1.0f);
        const int count = std::clamp ((int) std::lround (target.hits), 1, kMaxHits);
        queued = nextHit = clock = 0;
        dampMul = 1;
        wild = 0;
        if (count == 1) { hit (velocity, human, true); return; }
        if (human > 0) velocity *= std::exp (human * kHumanLevel * scatter());  // Human は、まとまり全体の強さに効く
        // 4 回までは等しい間隔で、増えるほど、大勢の手のように時刻も強さもばらばらになる
        wild = std::clamp ((float) (count - 4) / 4, 0.0f, 1.0f);
        const float width = target.spread * 0.001f, step = width / (float) (count - 1);
        for (int i = 0; i < count; ++i)
        {
            const float even = i == 0 ? 0.0f : ((float) i + 0.06f * scatter()) * step;
            const float loose = i == 0 ? 0.0f : width * std::clamp (0.5f + 0.25f * scatter(), 0.0f, 1.0f);
            queueAt[(size_t) i] = std::max (0, (int) ((even + wild * (loose - even)) * fs));
        }
        std::sort (queueAt.begin(), queueAt.begin() + count);
        for (int i = 0; i < count; ++i)
        {
            const float even = i == count - 1 ? 1.0f : 0.85f, loose = std::clamp (0.75f + 0.15f * scatter(), 0.4f, 1.0f);
            queueLevel[(size_t) i] = even + wild * (loose - even);
        }
        // ばらばらの強さを引き直しても、まとまり全体の強さは毎回同じにする (音の力は、強さの 4 乗に比例する)
        float sum = 0;
        for (int i = 0; i < count; ++i) sum += std::pow (queueLevel[(size_t) i], 4.0f);
        const float same = (1 - wild) * (float) (count - 1) * std::pow (0.85f, 4.0f) + (1 - wild) + wild * (float) count * std::pow (0.79f, 4.0f);
        if (sum > 0) for (int i = 0; i < count; ++i) queueLevel[(size_t) i] *= velocity * std::pow (same / sum, 0.25f);
        queued = count;
        groupHuman = human;
        // 間隔が短いときは、途中の打を手で押さえるように短く止め、粒を立てる
        dampStrength = (1 - wild) * std::clamp ((0.020f - step) / 0.008f, 0.0f, 1.0f);
        dampAfter = (int) (0.0025 * fs);
        awake = true;
        tick();
    }

    // 1 打。last: まとまりの最後の打
    void hit (float velocity, float human, bool last)
    {
        const float even = velocity;  // 空気の雑音の強さは、まとまりの中では打ごとに揺らさない
        float harder = 0;
        if (human > 0 || shiftX != 0 || shiftY != 0)
        {
            shiftX = human * kHumanPlace * scatter();
            shiftY = human * kHumanPlace * scatter();
            harder = human * kHumanHard * scatter();
            velocity *= std::exp (human * kHumanLevel * scatter());
            placeStrike (modes);
            for (int i = 0; i < modes; ++i) if (omega2[i] > 0) phs[i] = hitShape (i);
            for (int i = kModes; i < kModes + high; ++i) if (omega2[i] > 0) phs[i] = hitShape (i);
        }
        const float hard = std::clamp (now.hardness + harder, 0.0f, 1.0f), tipHard = std::clamp (target.hardness + harder, 0.0f, 1.0f);
        const double ms = 9.0 * std::pow (0.22 / 9.0, (double) hard) * (1.45 - 0.6 * velocity);
        pulseLen = std::max (2, (int) (ms * 0.001 * fs));
        pulsePos = 0;
        const float boost = 1 + 0.5f * (float) std::min (std::max (queued, 1) - 1, 2);  // 何度も鳴らすときは、途中で止める分を補う
        pulseAmp = velocity * velocity * 2.0f / (float) (pulseLen * dt) * boost;  // 力積が強さだけで決まる
        tipLen = std::max (4, (int) (0.00022 * fs / (0.6 + 0.4 * velocity)));
        tipPos = 0;
        highAwake = true;
        tipAmp = kTip * skin (target) * tipHard * tipHard * velocity * velocity * 2.0f / (float) (tipLen * dt) * boost;
        bendEnv = velocity;
        chokeMul = dampMul = 1;
        if (target.air > 0) { const float puff = queued > 1 ? even : velocity; startPuff (puff * puff, last); }
        awake = true;
    }

    // 手で押さえたように、すばやく止める (ハイハットなど)。次に叩くまで続く
    void choke() { nextHit = queued; if (awake) chokeMul = (float) std::exp (-2.0 / (0.012 * fs)); }

    // 1 サンプルの前半: 自分の力だけで速度を進め、結合点の速度 u を出す
    void advance()
    {
        if (nextHit < queued) tick();
        float F = 0;
        if (pulsePos < pulseLen)
        {
            F = pulseAmp * 0.5f * (1.0f - std::cos ((float) (2.0 * kPi) * (pulsePos + 0.5f) / (float) pulseLen));
            ++pulsePos;
        }
        const float slow = F;  // 筒の空気には、バチ先の細かい音は伝えない
        if (tipPos < tipLen)
        {
            F += tipAmp * 0.5f * (1.0f - std::cos ((float) (2.0 * kPi) * (tipPos + 0.5f) / (float) tipLen));
            ++tipPos;
        }
        const float b = 1.0f + bendRange * bendEnv;
        bendEnv *= bendDecay;
        const float b2 = b * b, damp = chokeMul * pedalMul * dampMul, Fdt = F * dt;
        std::array<__m256, 4> turns;
        bool mix = mixing > 0 && shimmer (b2, turns);
        if (now.tube > 0)
        {
            if (mix) blend (turns);
            mix = false;
            driveTube (b2, slow * dt);
        }
        // 叩いていない間は力の項を、音程の上がりも押さえる手もない間はその掛け算を省く (1 を掛ける・0 を足すだけなので、結果は同じ)
        const bool still = b2 == 1 && damp == 1;
        if (mix) { if (F != 0) still ? step<true, true, true> (b2, damp, Fdt, turns) : step<true, true, false> (b2, damp, Fdt, turns);
                   else        still ? step<true, false, true> (b2, damp, Fdt, turns) : step<true, false, false> (b2, damp, Fdt, turns); }
        else     { if (F != 0) still ? step<false, true, true> (b2, damp, Fdt, turns) : step<false, true, false> (b2, damp, Fdt, turns);
                   else        still ? step<false, false, true> (b2, damp, Fdt, turns) : step<false, false, false> (b2, damp, Fdt, turns); }
    }

    // 1 サンプルの後半: 結合の力 Fc を足して変位を進める。戻り値は収音点の速度
    float finish (float Fc)
    {
        const __m256 fc8 = _mm256_set1_ps (Fc * dt), d = _mm256_set1_ps (dt);
        __m256 ay = _mm256_setzero_ps();
        if (mixing > 0)
        {
            // Shimmer の、次のサンプルの前半で要る和も、q と v が手元にあるうちに作っておく
            const float b = 1.0f + bendRange * bendEnv;
            Sums sums;
            const __m256 h = _mm256_set1_ps (0.5f * dt * (b * b));
            for (int i = 0; i < modes; i += 8)
            {
                const __m256 x = _mm256_fmadd_ps (_mm256_load_ps (phc + i), fc8, _mm256_load_ps (v + i));
                const __m256 y = _mm256_fmadd_ps (d, x, _mm256_load_ps (q + i));
                _mm256_store_ps (v + i, x);
                _mm256_store_ps (q + i, y);
                ay = _mm256_fmadd_ps (_mm256_load_ps (php + i), x, ay);
                addSums (sums, i, h, y, x);
            }
            keep (sums, b * b);
        }
        else
        {
            aheadOk = false;
            for (int i = 0; i < modes; i += 8)
            {
                const __m256 x = _mm256_fmadd_ps (_mm256_load_ps (phc + i), fc8, _mm256_load_ps (v + i));
                _mm256_store_ps (v + i, x);
                _mm256_store_ps (q + i, _mm256_fmadd_ps (d, x, _mm256_load_ps (q + i)));
                ay = _mm256_fmadd_ps (_mm256_load_ps (php + i), x, ay);
            }
        }
        for (int i = kModes; highAwake && i < kModes + high; i += 8)
        {
            const __m256 x = _mm256_load_ps (v + i);
            _mm256_store_ps (q + i, _mm256_fmadd_ps (d, x, _mm256_load_ps (q + i)));
            ay = _mm256_fmadd_ps (_mm256_load_ps (php + i), x, ay);
        }
        float y = hsum (ay) * (1 - kAirMask * now.tube);  // 筒のある太鼓では、皮の雑多な倍音より筒の音が前に出る
        if (now.tube > 0) for (int k = 0; k < kAir; ++k) y += airOut[k] * airV[k];
        if (now.wires > 0) y += wireNoise (y);
        if (clash > 0) y += clashNoise (y);
        if (now.air > 0) y = y * (1 - now.air) + puffNoise() * now.air;
        return y;
    }

    // closed: ハイハットのペダル (0 = 開く、1 = 閉じる)。踏むほど、2 枚のシンバルが押さえ合って余韻が縮み、
    // 半開きでは、隙間より大きく揺れたときにぶつかり合って「ジリジリ」と鳴る。鳴っている板の減衰を変えるので、鳴っている途中で踏んでも効く
    void beginChunk (float closed, float rattle)
    {
        bendRange = std::pow (2.0f, now.bend / 12.0f) - 1.0f;
        const float c = now.pedal * closed;
        pedalMul = c > 0 && now.decay > kClosedDecay ? (float) std::exp (-2 * 6.9078 / now.decay * (std::pow ((double) now.decay / kClosedDecay, (double) c) - 1) * dt) : 1.0f;
        mixing = now.shimmer * now.shimmer + kClosedMix * c;
        clash = rattle * kClash * 4 * c * (1 - c);
        gap = kGap * (1 - c);
    }

    // 鳴り終わったら眠る。結合の力で起こすのは Engine の側
    void sleepIfQuiet()
    {
        if (pulsePos < pulseLen || nextHit < queued) return;
        const float floor = 1e-5f / now.mass;
        float e = 0;
        if (highAwake)
        {
            const float h = loudest (kModes, high, floor);
            e = h;
            if (h * now.mass < 1e-5f && tipPos >= tipLen)  // 高い響きは先に消えるので、先に休ませる。起こすのは打撃だけ
            {
                std::fill (q + kModes, q + kAllModes, 0.0f);
                std::fill (v + kModes, v + kAllModes, 0.0f);
                highAwake = false;
            }
        }
        if (e * now.mass >= 1e-5f) return;
        e = std::max (e, loudest (0, modes, floor));
        if (e * now.mass >= 1e-5f) return;
        if (now.tube > 0) for (int k = 0; k < kAir; ++k) e = std::max (e, std::abs (airV[k]) + std::abs (airQ[k]) * std::sqrt (airOmega2[k]));
        if (e * now.mass < 1e-5f && wireEnv < 1e-6f && puffShort + puffTail + puffEnv < 1e-5f) reset();
    }

    // 運動と弾性のエネルギー (試験用)。半陰的オイラーで厳密に保たれる形で測る
    double energy() const
    {
        if (! awake) return 0;
        double e = 0;
        auto add = [&] (int i) { const double o = omega2[i], w = v[i] - 0.5 * dt * o * q[i]; e += 0.5 * (w * w + o * (1 - 0.25 * dt * dt * o) * q[i] * q[i]); };
        for (int i = 0; i < modes; ++i) add (i);
        for (int i = kModes; i < kModes + high; ++i) add (i);
        if (now.tube > 0)
            for (int k = 0; k < kAir; ++k)
            {
                const double o = airOmega2[k], w = airV[k] - 0.5 * dt * o * airQ[k];
                e += 0.5 * (w * w + o * (1 - 0.25 * dt * dt * o) * airQ[k] * airQ[k]);
            }
        return e;
    }

    // ゲートリバーブへ送る音の窓。Digital は、叩いた直後だけを入れないと、余韻のぶん切れ目がぼやける
    float hitWindow (bool onlyHit)
    {
        if (! onlyHit) return 1;
        const float t = (float) sinceHit++ * dt;
        return t < 0.025f ? 1.0f : t < 0.15f ? std::exp ((0.025f - t) / 0.0083f) : 0.0f;
    }
    // Gate Cut を掛けた、パッド自身の音の倍率。閉じたあとは、次に叩くか、パッドが眠るまで閉じたまま
    float bodyGain()
    {
        if (holdLeft > 0) { --holdLeft; body += (1 - body) * std::min (1.0f, dt / 0.0005f); if (holdLeft == 0) shutting = true; }
        else if (shutting) body *= 1 - dt / 0.007f;
        return 1 - now.cut * (1 - body);
    }

    float gainL = 1, gainR = 1;

private:
    static constexpr int kMix = 5;

    // 予約した打を、時刻が来たら鳴らす
    void tick()
    {
        while (nextHit < queued && queueAt[(size_t) nextHit] <= clock)
        {
            const int i = nextHit++;
            // 途中の打は、叩く場所や硬さを 1 打ずつ変える (Human 60 % と同じ幅)。主となる最後の打は Human に従う
            hit (queueLevel[(size_t) i], i == queued - 1 ? groupHuman : std::max (groupHuman, 0.6f), i == queued - 1);
        }
        if (nextHit > 0 && nextHit < queued && dampStrength > 0 && clock == queueAt[(size_t) nextHit - 1] + dampAfter)
            dampMul = (float) std::exp (-2.0 / (0.012 * fs) * dampStrength);
        ++clock;
    }

    // Air: 手の間などの空気がはじける雑音。1 打ごとの短い破裂と、Decay の長さで消える尾を、Tune の高さに山のある帯域に絞る
    void startPuff (float power, bool last)
    {
        const float spreadOut = std::exp (wild * 0.22f * scatter());  // 大勢なら、手の大きさもそれぞれ違う
        const double f = std::clamp (now.tune * (double) spreadOut, 60.0, 0.4 * fs);
        const float g = (float) std::tan (kPi * f / fs), k = 1 / kPuffQ;
        puffG = g;
        puffA1 = 1 / (1 + g * (g + k));
        puffLp = 1.0f - (float) std::exp (-2.0 * kPi * std::min (1000.0 * std::pow (16.0, (double) now.tone), 0.45 * fs) / fs);
        puffHp = 1.0f - (float) std::exp (-2.0 * kPi * f / 3 / fs);
        puffRise = 1.0f - (float) std::exp (-1.0 / (0.0003 * fs));
        const double tau = last && wild == 0 ? 0.010 : 0.0032 + 0.002 * wild;
        puffShortMul = (float) std::exp (-1.0 / (tau * fs));
        puffTailMul = (float) std::exp (-1.0 / (now.decay / 6.9078 * fs));
        puffShort = std::max (puffShort, power);
        if (last || wild > 0) puffTail = std::max (puffTail, power * kPuffTail * (1 + 0.3f * wild));
    }
    float puffNoise()
    {
        puffShort *= puffShortMul * chokeMul;
        puffTail *= puffTailMul * chokeMul;
        puffEnv += puffRise * (puffShort + puffTail - puffEnv);
        rng = rng * 1664525u + 1013904223u;
        const float x = (float) (std::int32_t) rng * (1.0f / 2147483648.0f) * puffEnv;
        const float band = puffA1 * (puffA + puffG * (x - puffB)), low = puffB + puffG * band;
        puffA = 2 * band - puffA;
        puffB = 2 * low - puffB;
        float y = band / kPuffQ + 0.22f * x;
        for (auto& s : puffLow) { s += puffLp * (y - s); y = s; }
        for (auto& s : puffHigh) { s += puffHp * (y - s); y -= s; }
        return y * kPuffLevel;
    }

    // 打点を、面の上の位置に直す。揺らぎの分だけ、縦横にずらす。太鼓は半径と角度、板は縦と横
    void placeStrike (int used)
    {
        const double x = now.position + shiftX, y = shiftY;
        hitR = 0.92 * std::min (1.0, std::sqrt (x * x + y * y));
        hitAngle = y == 0 && x >= 0 ? 0.0 : std::atan2 (y, x);
        const double px = std::clamp ((double) now.position + shiftX, 0.0, 1.0), py = std::clamp ((double) now.position + shiftY, 0.0, 1.0);
        plateX = 0.5 - 0.42 * px;
        plateY = 0.5 - 0.37 * py;
        const auto& t = ModeTables::get();
        if (now.material < 1 && hitAngle != 0)
            for (int k = 0; k < ModeTables::kTurns; ++k) turn[k] = std::cos (k * hitAngle);
        if (now.material > 0)
            for (int k = t.plateReach[(size_t) std::max (used, kMinModes + kHigh) - 1]; k > 0; --k)
            {
                waveX[k] = std::sin (k * kPi * plateX);
                waveY[k] = std::sin (k * kPi * plateY);
            }
    }
    // 打点に加えた力が、モード i をどれだけ動かすか。外から入れる力の分け方だけなので、変えても鳴っている響きや安定性には影響しない
    float hitShape (int i) const
    {
        const auto& t = ModeTables::get();
        const float m = std::clamp (now.material, 0.0f, 1.0f);
        const bool upper = i >= kModes;
        const int k = upper ? i - kModes : i;
        const float drum = m >= 1 ? 0.0f : upper ? t.high (k, hitR) * (hitAngle == 0 ? 1.0f : (float) turn[t.highM[k]]) : t.drumAt (k, hitR, hitAngle == 0 ? 1.0 : turn[t.drumM[k]]);
        const int j = upper ? kMinModes + k : k;
        const float plate = m > 0 ? 2.0f * (float) (waveX[t.plateMx[j]] * waveY[t.plateMy[j]]) : 0.0f;
        return (float) (hitScale[i] * ((1 - m) * drum + m * plate)) * hitLoss[i];
    }
    float scatter()  // 平均 0、標準偏差 1 の正規分布に近い乱数。雑音の乱数とは分ける
    {
        float s = 0;
        for (int k = 0; k < 6; ++k) { handRng = handRng * 1664525u + 1013904223u; s += (float) (std::int32_t) handRng * (1.0f / 2147483648.0f); }
        return std::clamp (s * 0.7071f, -2.0f, 2.0f);  // 極端に外れた打は出さない
    }

    void silence (int i)
    {
        omega2[i] = c1[i] = c2[i] = phs[i] = php[i] = q[i] = v[i] = 0;
        if (i >= kModes) return;
        phc[i] = phcRaw[i] = 0;
        for (auto& x : mixer) { if (x[i] != 0) mixedFor = -1; x[i] = 0; }
    }

    // 皮の高い響きを足す度合い。木や金属に近づくか、Density を上げると、なめらかに消える
    static float skin (const PadParams& p) { return std::clamp ((0.35f - p.material) / 0.15f, 0.0f, 1.0f) * std::clamp (1 - 4 * p.density, 0.0f, 1.0f); }

    // モードの周波数と、そこから決まる係数。ω は、半陰的オイラーでちょうど f で鳴る値、σ は減衰
    struct Tuned { alignas (32) double freq[kModes], omega2[kModes], inverse[kModes], keep[kModes], push[kModes]; };  // f、ω²、1 / (1 + σ dt)、(1 - σ dt) / (1 + σ dt)、ω² dt / (1 + σ dt)
    // 低い順に並んでいるので、top を超えたらやめる。count は 4 の倍数
    void tuneModes (Tuned& out, const double* drumLog, const double* plateLog, int count, float m, double logTune, double loss, double top) const
    {
        auto all = [] (double x) { return _mm256_set1_pd (x); };
        const __m256d skinPart = all (1 - m), platePart = all (m), one = all (1), step = all (dt);
        for (int i = 0; i < count; i += 4)
        {
            const __m256d lf = _mm256_add_pd (_mm256_add_pd (all (logTune), _mm256_mul_pd (skinPart, _mm256_loadu_pd (drumLog + i))),
                                              _mm256_mul_pd (platePart, _mm256_loadu_pd (plateLog + i)));
            const __m256d f = exp4 (lf);
            _mm256_store_pd (out.freq + i, f);
            if (out.freq[i] > top) break;
            const __m256d om = _mm256_mul_pd (all (2.0 * fs), sin4 (_mm256_div_pd (_mm256_mul_pd (all (kPi), f), all (fs)))), om2 = _mm256_mul_pd (om, om);
            const __m256d steep = exp4 (_mm256_mul_pd (all (1.5), _mm256_sub_pd (lf, all (6.907755))));
            const __m256d lost = _mm256_mul_pd (_mm256_mul_pd (all (6.9078 / now.decay), _mm256_add_pd (one, _mm256_mul_pd (all (loss), steep))), step);
            const __m256d below = _mm256_add_pd (one, lost);
            _mm256_store_pd (out.omega2 + i, om2);
            _mm256_store_pd (out.inverse + i, _mm256_div_pd (one, below));
            _mm256_store_pd (out.keep + i, _mm256_div_pd (_mm256_sub_pd (one, lost), below));
            _mm256_store_pd (out.push + i, _mm256_div_pd (_mm256_mul_pd (om2, step), below));
        }
    }

    // 64 個のモードは最低音の 7 倍までしか届かず、太鼓だけがこもって聞こえたので、その上を補う。ほかのパッドとの結合には加えない
    void updateHigh (float m, double top, double logTune, double loss, double s)
    {
        const auto& t = ModeTables::get();
        const float amount = skin (now);
        const int was = high;
        high = 0;
        Tuned tuned;
        if (amount > 0) tuneModes (tuned, t.highLog.data(), t.plateLog.data() + kMinModes, kHigh, m, logTune, loss, top);
        if (amount > 0)
            for (int j = 0; j < kHigh; ++j)
            {
                const int i = kModes + j;
                if (tuned.freq[j] > top) break;
                omega2[i] = (float) tuned.omega2[j];
                c1[i] = (float) tuned.keep[j];
                c2[i] = (float) tuned.push[j];
                hitScale[i] = s;
                hitLoss[i] = (float) tuned.inverse[j];
                phs[i] = hitShape (i);
                // 縁を叩くと高い響きが出すぎたので、縁ほど控えめにする
                php[i] = (float) (s * now.mass * amount * ((1 - m) * t.highPick[j] * kHighLevel * (1 - 0.6 * now.position) + m * t.pickPlate[kMinModes + j]));
                high = j + 1;
            }
        for (int j = high; j < std::max (was, (high + 7) / 8 * 8); ++j) silence (kModes + j);
        high = (high + 7) / 8 * 8;
    }

    // Tube: 上を皮でふさぎ、下が開いた筒の空気の柱。基音と、その 3・5・7… 倍で鳴る。
    // 皮が押し出す空気の速さと、皮の裏の圧力は、互いに力を及ぼし合う (ジャイロ結合)。Shimmer と同じく、w を 2 本の向きの
    // 張る面で回すので、エネルギーは皮と空気の間を移るだけ。結合は、空気の減衰より弱くして、音程が 2 つに割れないようにする。
    void updateTube (float m, double top)
    {
        const auto& t = ModeTables::get();
        double n = 1e-12;
        for (int i = 0; i < modes; ++i)
        {
            volume[i] = omega2[i] > 0 ? (1 - m) * t.volDrum[i] + m * t.volPlate[i] : 0.0f;
            n += (double) volume[i] * volume[i];
        }
        for (int i = 0; i < modes; ++i) volume[i] *= (float) (1 / std::sqrt (n));
        const double w1 = 2 * kPi * now.tune, sigma1 = w1 / (2 * kAirQ);
        const float half = (float) (0.5 * kAirGrip * sigma1 * std::min (1.0f, 4 * now.tube) * dt);
        airCos = (1 - half * half) / (1 + half * half);
        airSin = 2 * half / (1 + half * half);
        for (int k = 0; k < kAir; ++k)
        {
            const double order = 2 * k + 1, f = now.tune * order;
            if (f > top) { airOmega2[k] = airC1[k] = airC2[k] = airOut[k] = airHit[k] = airQ[k] = airV[k] = 0; continue; }
            const double om = 2.0 * fs * std::sin (kPi * f / fs), sig = sigma1 * std::pow (order, kAirLoss);  // 高い響きほど、口から逃げて早く消える
            airOmega2[k] = (float) (om * om);
            airC1[k] = (float) ((1 - sig * dt) / (1 + sig * dt));
            airC2[k] = (float) (om * om * dt / (1 + sig * dt));
            airOut[k] = (float) (now.tube * kAirLevel * std::pow (order, kAirTilt) * std::sqrt (now.mass) * (k % 2 ? -1 : 1));
            airHit[k] = (float) (now.tube * kAirHit / std::sqrt (now.mass) / (1 + sig * dt));
        }
    }

    void driveTube (float b2, float impulse)
    {
        const __m256 h = _mm256_set1_ps (0.5f * dt * b2);
        __m256 a8 = _mm256_setzero_ps();
        for (int i = 0; i < modes; i += 8)
        {
            const __m256 w = _mm256_fnmadd_ps (_mm256_mul_ps (h, _mm256_load_ps (omega2 + i)), _mm256_load_ps (q + i), _mm256_load_ps (v + i));
            a8 = _mm256_fmadd_ps (_mm256_load_ps (volume + i), w, a8);
        }
        const float before = hsum (a8);
        float head = before;
        for (int k = 0; k < kAir; ++k)
        {
            if (airOmega2[k] <= 0) continue;
            const float w = airV[k] - 0.5f * dt * airOmega2[k] * airQ[k];
            const float w2 = airCos * w + airSin * head;
            head = airCos * head - airSin * w;
            airV[k] = airC1[k] * (airV[k] + w2 - w) - airC2[k] * airQ[k] + airHit[k] * impulse;
            airQ[k] += dt * airV[k];
        }
        const __m256 d = _mm256_set1_ps (head - before);
        for (int i = 0; i < modes; i += 8) _mm256_store_ps (v + i, _mm256_fmadd_ps (_mm256_load_ps (volume + i), d, _mm256_load_ps (v + i)));
    }

    // Shimmer: 速度の空間で、向き a_k と b_k の張る面を、板の揺れ S に比例した角度だけ回す。回転なのでエネルギーは変わらず、
    // モードの間で移るだけ。大きく揺れるほど速く混ざり、低い響きから高い響きへ広がる (薄い板の非線形の振動の、ごく粗い代わり)。
    // 半陰的オイラーで保たれる量は ½w² + ½ω²(1 - dt²ω²/4)q²、w = v - ½dt ω² q。v ではなく w を回すと、これが厳密に変わらない。
    void updateMixer()
    {
        // 鳴るモードが少ないと、直交する向きを作れない (丸め誤差で直交が崩れ、エネルギーが増えて発散した)。そのときは混ぜない
        int active = 0;
        for (int i = 0; i < modes; ++i) active += omega2[i] > 0;
        if (active == mixedFor && modes == mixedModes) return;  // 鳴るモードの数だけで決まる (鳴るモードは、いつも前から詰まっている)
        mixedFor = active;
        mixedModes = modes;
        if (active < 16) { for (auto& x : mixer) std::fill (std::begin (x), std::end (x), 0.0f); return; }
        const auto& seeds = MixerSeeds::get().x;
        auto dot = [this] (const float* x, const float* y)
        {
            __m256d sum = _mm256_setzero_pd();
            for (int i = 0; i < modes; i += 4) sum = _mm256_fmadd_pd (_mm256_cvtps_pd (_mm_load_ps (x + i)), _mm256_cvtps_pd (_mm_load_ps (y + i)), sum);
            const __m128d half = _mm_add_pd (_mm256_castpd256_pd128 (sum), _mm256_extractf128_pd (sum, 1));
            return _mm_cvtsd_f64 (_mm_add_sd (half, _mm_unpackhi_pd (half, half)));
        };
        for (int k = 0; k < kMix; ++k)
        {
            float* x = mixer[k];
            std::copy_n (seeds.data() + k * modes, active, x);
            std::fill (x + active, x + modes, 0.0f);
            // 互いに直交させて、長さを 1 にする (最後の 1 本は S を測る向きなので、直交させない)
            if (k < kMix - 1)
                for (int o = 0; o < k; ++o)
                {
                    const __m256 d = _mm256_set1_ps ((float) dot (x, mixer[o]));
                    for (int i = 0; i < modes; i += 8) _mm256_store_ps (x + i, _mm256_sub_ps (_mm256_load_ps (x + i), _mm256_mul_ps (d, _mm256_load_ps (mixer[o] + i))));
                }
            const __m256 scale = _mm256_set1_ps ((float) (1 / std::sqrt (1e-12 + dot (x, x))));
            for (int i = 0; i < modes; i += 8) _mm256_store_ps (x + i, _mm256_mul_ps (_mm256_load_ps (x + i), scale));
        }
    }
    // 向きのもとになる、でたらめな値 (起動時に 1 度だけ作る)
    struct MixerSeeds
    {
        std::array<float, (size_t) kMix * kModes> x {};
        static const MixerSeeds& get() { static const MixerSeeds t; return t; }
        MixerSeeds()
        {
            std::uint32_t r = 2463534242u;
            for (float& y : x)
            {
                r ^= r << 13; r ^= r >> 17; r ^= r << 5;
                y = (r & 0x10000 ? 1.0f : -1.0f) * (0.5f + (float) (r >> 24) / 256.0f);
            }
        }
    };

    struct Sums { __m256 a0 = _mm256_setzero_ps(), b0 = a0, a1 = a0, b1 = a0, s = a0; };
    void addSums (Sums& k, int i, __m256 h, __m256 q0, __m256 v0) const
    {
        const __m256 w = _mm256_fnmadd_ps (_mm256_mul_ps (h, _mm256_load_ps (omega2 + i)), q0, v0);
        k.a0 = _mm256_fmadd_ps (_mm256_load_ps (mixer[0] + i), w, k.a0);
        k.b0 = _mm256_fmadd_ps (_mm256_load_ps (mixer[1] + i), w, k.b0);
        k.a1 = _mm256_fmadd_ps (_mm256_load_ps (mixer[2] + i), w, k.a1);
        k.b1 = _mm256_fmadd_ps (_mm256_load_ps (mixer[3] + i), w, k.b1);
        k.s = _mm256_fmadd_ps (_mm256_load_ps (mixer[4] + i), q0, k.s);
    }
    void keep (const Sums& k, float b2)
    {
        ahead = { hsum (k.a0), hsum (k.b0), hsum (k.a1), hsum (k.b1), hsum (k.s) };
        aheadFor = b2;
        aheadOk = true;
    }

    // v に足す分 (mixer の前の 4 本に掛ける値) を決める。回すほど揺れていなければ false。足すのは blend か step
    bool shimmer (float b2, std::array<__m256, 4>& turns)
    {
        if (! aheadOk || aheadFor != b2)  // 前のサンプルの後半で作っていないとき (叩いた瞬間や、つまみを動かした直後)
        {
            Sums k;
            const __m256 h = _mm256_set1_ps (0.5f * dt * b2);
            for (int i = 0; i < modes; i += 8) addSums (k, i, h, _mm256_load_ps (q + i), _mm256_load_ps (v + i));
            keep (k, b2);
        }
        aheadOk = false;
        const auto [a0, b0, a1, b1, S] = ahead;
        const float half = 0.5f * kShimmerRate * dt * mixing * S;
        if (std::abs (half) < 1e-6f) return false;
        const float k = 2 * half / (1 + half * half);
        turns = { _mm256_set1_ps (k * (b0 - half * a0)), _mm256_set1_ps (-k * (a0 + half * b0)),
                  _mm256_set1_ps (k * (b1 - half * a1)), _mm256_set1_ps (-k * (a1 + half * b1)) };
        return true;
    }
    __m256 blended (int i, __m256 x, const std::array<__m256, 4>& turns) const
    {
        x = _mm256_fmadd_ps (_mm256_load_ps (mixer[0] + i), turns[0], x);
        x = _mm256_fmadd_ps (_mm256_load_ps (mixer[1] + i), turns[1], x);
        x = _mm256_fmadd_ps (_mm256_load_ps (mixer[2] + i), turns[2], x);
        return _mm256_fmadd_ps (_mm256_load_ps (mixer[3] + i), turns[3], x);
    }
    void blend (const std::array<__m256, 4>& turns)
    {
        for (int i = 0; i < modes; i += 8) _mm256_store_ps (v + i, blended (i, _mm256_load_ps (v + i), turns));
    }

    // 速度を 1 サンプル進める。Mix: Shimmer の分を足す、Force: 叩く力がある、Still: 音程も減衰も、もとの値のまま
    template <bool Mix, bool Force, bool Still>
    void step (float b2, float damp, float Fdt, const std::array<__m256, 4>& turnsIn)
    {
        const __m256 b8 = _mm256_set1_ps (b2), f8 = _mm256_set1_ps (Fdt), ck = _mm256_set1_ps (damp);
        const auto turns = turnsIn;
        auto moved = [&] (int i, __m256 v0)
        {
            __m256 x, k = _mm256_load_ps (c2 + i);
            if constexpr (Still) x = _mm256_mul_ps (v0, _mm256_load_ps (c1 + i));
            else { x = _mm256_mul_ps (_mm256_mul_ps (v0, ck), _mm256_load_ps (c1 + i)); k = _mm256_mul_ps (k, b8); }
            x = _mm256_fnmadd_ps (k, _mm256_load_ps (q + i), x);
            if constexpr (Force) x = _mm256_fmadd_ps (_mm256_load_ps (phs + i), f8, x);
            return x;
        };
        __m256 au = _mm256_setzero_ps();
        for (int i = 0; i < modes; i += 8)
        {
            __m256 v0 = _mm256_load_ps (v + i);
            if constexpr (Mix) v0 = blended (i, v0, turns);
            const __m256 x = moved (i, v0);
            _mm256_store_ps (v + i, x);
            au = _mm256_fmadd_ps (_mm256_load_ps (phcRaw + i), _mm256_add_ps (x, v0), au);
        }
        u = 0.5f * hsum (au);
        for (int i = kModes; highAwake && i < kModes + high; i += 8) _mm256_store_ps (v + i, moved (i, _mm256_load_ps (v + i)));
    }

    // モードの揺れの大きさの、いちばん大きい値。floor をはっきり超えたものが見つかれば、そこでやめる
    float loudest (int from, int count, float floor) const
    {
        const __m256 sign = _mm256_set1_ps (-0.0f);
        alignas (32) float x[8];
        float e = 0;
        for (int i = from; i < from + count && e < 2 * floor; i += 8)
        {
            const __m256 move = _mm256_andnot_ps (sign, _mm256_load_ps (v + i)), bent = _mm256_andnot_ps (sign, _mm256_load_ps (q + i));
            _mm256_store_ps (x, _mm256_add_ps (move, _mm256_mul_ps (bent, _mm256_sqrt_ps (_mm256_load_ps (omega2 + i)))));
            for (float y : x) e = std::max (e, y);
        }
        return e;
    }

    // 響き線: 膜の揺れがしきい値を超えた分だけ、線の雑音を出す。ほかのパッドに揺らされたときも鳴る。出力に足すだけで、膜には返さない
    float wireNoise (float y)
    {
        const float over = std::max (0.0f, std::abs (y) - 0.004f);
        wireEnv = std::max (over, wireEnv * wireRelease);
        rng = rng * 1664525u + 1013904223u;
        const float n = (float) (std::int32_t) rng * (1.0f / 2147483648.0f);
        hpState = hpCoef * (hpState + n - hpPrev);
        hpPrev = n;
        lpState += lpCoef * (hpState - lpState);
        return lpState * std::min (wireEnv, 6.0f) * now.wires * 2.0f;
    }

    // 半開きのシンバルどうしがぶつかる音: 揺れが隙間を超えた瞬間だけ、高い雑音を出す。出力に足すだけで、板には返さない
    float clashNoise (float y)
    {
        clashEnv = std::max (std::max (0.0f, std::abs (y) - gap), clashEnv * clashRelease);
        rng = rng * 1664525u + 1013904223u;
        const float n = (float) (std::int32_t) rng * (1.0f / 2147483648.0f);
        clashHp = clashCoef * (clashHp + n - clashPrev);
        clashPrev = n;
        return clashHp * std::min (clashEnv, 12.0f) * clash;
    }

    alignas (32) float q[kAllModes] {}, v[kAllModes] {}, c1[kAllModes] {}, c2[kAllModes] {}, omega2[kAllModes] {};  // 前の kModes 個がふつうのモード、後ろが皮の高い響き
    alignas (32) float phs[kAllModes] {}, php[kAllModes] {}, phc[kModes] {}, phcRaw[kModes] {};
    static constexpr double kHighLevel = 0.6;   // 皮の高い響きの量と、バチ先の硬い当たりの量。どちらも耳で選んだ値 (2026-12-29)
    static constexpr float kTip = 0.06f;
    static constexpr int kAir = 8;              // 空気の柱のモードの数
    static constexpr double kAirQ = 40;         // 基音の鋭さ
    static constexpr double kAirGrip = 1;       // 皮と空気の結合の、空気の減衰に対する強さ
    static constexpr double kAirLevel = 14;
    static constexpr float kAirMask = 0.45f;    // Tube 100 % で、皮がじかに出す音を減らす割合
    static constexpr double kAirHit = 0.9;     // 叩いた衝撃が、空気をじかに鳴らす強さ
    static constexpr double kAirTilt = -0.3, kAirLoss = 0.4;  // 3・5・7… 倍の、音量と減衰の傾き
    float airQ[kAir] {}, airV[kAir] {}, airOmega2[kAir] {}, airC1[kAir] {}, airC2[kAir] {}, airOut[kAir] {}, airHit[kAir] {}, airCos = 1, airSin = 0;
    alignas (32) float volume[kModes] {};
    static constexpr double kThin = 1500;           // Hz
    static constexpr float kClosedDecay = 0.2f;     // ペダルを踏み切ったときの余韻 (秒)。Closed Hat と同じ
    static constexpr float kClosedMix = 0.3f;
    static constexpr float kGap = 0.8f, kClash = 0.5f;  // 開いたときの隙間 (板の揺れの大きさで) と、ぶつかる音の量。量は耳で選んだ値 (2026-12-30)
    static constexpr float kShimmerRate = 4.8e10f;  // Shimmer 100 % で、揺れ 1 あたりの回す速さ (ラジアン/秒)
    alignas (32) float mixer[kMix][kModes] {};
    int modes = kMinModes, high = 0;
    int mixedFor = -1, mixedModes = 0;     // mixer を作ったときの、鳴るモードの数と modes
    std::array<float, 8> shapedFor {};     // モードを決めたときのつまみの値
    bool shaped = false, aheadOk = false;  // aheadOk: ahead が、今の q・v・mixer・omega2 から作ったもの
    std::array<float, 5> ahead {};
    float aheadFor = 0;
    double turn[ModeTables::kTurns] {}, waveX[ModeTables::kWaves] {}, waveY[ModeTables::kWaves] {};  // 打点での、角度の cos と、板の縦横の sin
    PadParams now, target;
    double fs = 48000;
    float dt = 1.0f / 48000;
    bool dirty = true, highAwake = false;
    int pulsePos = 0, pulseLen = 0, tipPos = 0, tipLen = 0;
    float chokeMul = 1, pedalMul = 1, mixing = 0, clash = 0, gap = 0, clashEnv = 0, clashRelease = 0, clashCoef = 0, clashHp = 0, clashPrev = 0;  // mixing: Shimmer とペダルを合わせた、響きの混ざりやすさ
    int sinceHit = 0, holdLeft = 0;
    static constexpr int kMaxHits = 16;
    std::array<int, kMaxHits> queueAt {};          // 最初の打からのサンプル数
    std::array<float, kMaxHits> queueLevel {};
    int queued = 0, nextHit = 0, clock = 0, dampAfter = 0;
    float dampStrength = 0, dampMul = 1, wild = 0, groupHuman = 0;  // wild: 0 = 等しい間隔、1 = ばらばら
    static constexpr float kPuffQ = 1.6f, kPuffTail = 0.38f, kPuffLevel = 40.0f;
    float puffShort = 0, puffTail = 0, puffEnv = 0, puffShortMul = 0, puffTailMul = 0, puffRise = 0;
    float puffG = 0, puffA1 = 0, puffA = 0, puffB = 0, puffLp = 0, puffHp = 0, puffLow[2] {}, puffHigh[2] {};
    float body = 1;
    bool shutting = false;
    float pulseAmp = 0, tipAmp = 0, bendEnv = 0, bendRange = 0, bendDecay = 0;
    float wireEnv = 0, wireRelease = 0, hpCoef = 0, hpState = 0, hpPrev = 0, lpCoef = 0, lpState = 0;
    std::uint32_t rng = 1, handRng = 1, handSeed = 1;
    // 揺らぎ 100 % での、打点 (0〜1 の幅)・硬さ・強さの対数の標準偏差
    static constexpr float kHumanPlace = 0.10f, kHumanHard = 0.07f, kHumanLevel = 0.07f;
    float shiftX = 0, shiftY = 0, hitLoss[kAllModes] {};
    double hitScale[kAllModes] {}, hitR = 0, hitAngle = 0, plateX = 0.5, plateY = 0.5;
};

class Engine
{
public:
    explicit Engine (int numPads) : pads ((size_t) std::clamp (numPads, 1, kMaxPads)), con (pads.size()), conLink (pads.size())
    {
        for (size_t p = 0; p < pads.size(); ++p) pads[p].setSeed (12345u + 7919u * (std::uint32_t) p);
        Pad::warmUp();
    }

    int size() const { return (int) pads.size(); }
    Pad& pad (int p) { return pads[(size_t) p]; }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        rooms.prepare (fs);
        gate.prepare (fs);
        // モードの計算は重いので、演奏が始まってからではなく、ここで済ませる
        for (auto& p : pads) { p.prepare (fs); p.snapToTarget(); if (p.glide()) p.updateModes(); }
        coupling = couplingTarget;
        link = linkTarget;
        react = reactTarget;
        pedal = pedalTarget;
        openTarget = open = 0;
        chunkLeft = 0;
        stale = true;
    }
    void reset() { for (auto& p : pads) p.reset(); rooms.reset(); gate.reset(); openTarget = open = 0; busStale = true; }
    void setGate (int type, float seconds) { gateType = type; gate.set (type, seconds); }
    void setRoom (int type, float amount) { rooms.set (type, amount); }

    void setPad (int p, const PadParams& pp) { pads[(size_t) p].setTarget (pp); }
    void setCoupling (float c) { couplingTarget = std::clamp (c, 0.0f, 1.0f); }
    // 面どうしの響き合い。0 = 面ごとに独立、1 = ほかの 3 面から受ける共鳴の合計が、同じ面の中とおよそ同じ
    void setLink (float l) { linkTarget = std::clamp (l, 0.0f, 1.0f); }
    // 0 = 結合はいつも同じ強さ、1 = ふだんは閉じていて、叩いた瞬間だけ開く
    void setReact (float r) { reactTarget = std::clamp (r, 0.0f, 1.0f); }
    // ハイハットのペダル。0 = 開く、1 = 閉じる
    void setPedal (float c) { pedalTarget = std::clamp (c, 0.0f, 1.0f); }
    // 叩くたびの揺らぎ。0 = 毎回同じ
    void setHuman (float h) { human = std::clamp (h, 0.0f, 1.0f); }
    float pedalRattle = 1;  // 試験用: 半開きでぶつかる音の倍率
    void strike (int p, float velocity)
    {
        if (p < 0 || p >= size()) return;
        auto& pd = pads[(size_t) p];
        pd.strike (velocity, (int) (gate.seconds() * fs), human);
        if (const auto& t = pd.goal(); t.gate > 0 && t.level > 0) gate.strike (std::clamp (velocity, 0.0f, 1.0f), t.gate);
        busStale = true;
        openTarget = std::max (openTarget, std::clamp (velocity, 0.0f, 1.0f) * pads[(size_t) p].params().react);
    }

    void choke (int p) { if (p >= 0 && p < size()) pads[(size_t) p].choke(); }

    // 個別出力。パッドの音を、0 = いつもの出口、1〜kOuts = 別の出口へ出す。部屋とゲートリバーブの響きは、いつもの出口に集める
    static constexpr int kOuts = 8;
    using Out = std::array<float*, 2>;  // 左と右。nullptr なら、その出口はないので、いつもの出口へ出す
    void setOut (int p, int out) { outs[(size_t) p] = (std::uint8_t) std::clamp (out, 0, kOuts); }

    // 左右へ足し込む
    void render (float* L, float* R, int n) { render (L, R, n, {}); }
    void render (float* L, float* R, int n, const std::array<Out, kOuts>& extra)
    {
        for (size_t p = 0; p < pads.size(); ++p) route[p] = outs[p] > 0 && extra[outs[p] - 1u][0] != nullptr ? outs[p] : std::uint8_t {};
        for (int at = 0; at < n; at += Rooms::kBlock)
        {
            const int m = std::min (n - at, Rooms::kBlock);
            float sendL[Rooms::kBlock] {}, sendR[Rooms::kBlock] {}, gateL[Rooms::kBlock] {}, gateR[Rooms::kBlock] {};
            renderPads (L + at, R + at, sendL, sendR, gateL, gateR, m, extra, at);
            rooms.process (sendL, sendR, L + at, R + at, m);
            gate.process (gateL, gateR, L + at, R + at, m);
        }
    }

    // 叩いた瞬間の結合の強さは Resonance × reactPeak / (0.5 + Resonance)、閉じるまでの時定数は reactMs。
    // Resonance に比例させると、50 % を超えたところで飽和して、かえって効きが弱くなった
    float reactPeak = 3;
    double reactMs = 60;
    double testRateScale = 1;  // 試験用: 結合を上限より強くする

private:
    // パッドの音を L・R に足し込み、部屋へ送る分を sendL・sendR に、ゲートリバーブへ送る分を gateL・gateR に足し込む
    void renderPads (float* L, float* R, float* sendL, float* sendR, float* gateL, float* gateR, int n, const std::array<Out, kOuts>& extra, int at)
    {
        for (int i = 0; i < n; ++i)
        {
            if (chunkLeft == 0) { beginChunk(); chunkLeft = kChunk; }
            --chunkLeft;

            // 共鳴バス。眠っているパッドは動かない物として扱う
            openTarget *= openRelease;
            open += openAttack * (openTarget - open);
            // 倍率は 4 サンプルごとに変える (変えるたびに連立方程式を解き直すので)
            if ((chunkLeft & 3) == 3) gNow = 1.0f - react + react * reactPeak / (0.5f + coupling) * open;
            std::array<Vec, kBanks> force {};
            Vec linkForce {};
            if (coupled)
            {
                std::array<Vec, kBanks> sum {};
                Vec linkSum {};
                for (size_t p = 0; p < pads.size(); ++p)
                {
                    auto& pd = pads[p];
                    if (! pd.awake) continue;
                    if (! pd.advanced) pd.advance();
                    pd.advanced = false;
                    auto& bank = sum[p / kBank];
                    for (int d = 0; d < kD; ++d) { bank[d] += con[p][d] * pd.u; linkSum[d] += conLink[p][d] * pd.u; }
                }
                if (busStale || gNow != solvedFor) solveBus (gNow);
                // 結合の力を入れたあとの α・β を求め、力に直す
                const double g2 = (double) gNow * gNow;
                auto toForce = [g2] (const Vec& a) { Vec f; for (int b = 0; b < kD; b += 2) { f[b] = g2 * a[b + 1]; f[b + 1] = -g2 * a[b]; } return f; };
                Vec sl {};
                if (link > 0)
                {
                    Vec rest = linkSum;
                    for (int k = 0; k < kBanks; ++k) if (bankAwake[k]) addMul (rest, toLink[k], sum[k], -1);
                    addMul (sl, linkInverse, rest, 1);
                    linkForce = toForce (sl);
                }
                for (int k = 0; k < kBanks; ++k)
                {
                    if (! bankAwake[k]) continue;
                    Vec sb {};
                    addMul (sb, inverse[k], sum[k], 1);
                    if (link > 0) addMul (sb, fromLink[k], sl, -1);
                    force[k] = toForce (sb);
                }
            }
            // 次のサンプルの前半 (advance) は、つまみの更新も打撃も挟まらないなら、後半のすぐあとに済ませる。
            // パッドごとに見れば順番は同じで、パッドの状態を 1 サンプルに 2 回メモリから読み直さずにすむ
            const bool goOn = coupled && i + 1 < n && chunkLeft > 0;
            float l = 0, r = 0, sl = 0, sr = 0, gl = 0, gr = 0;
            for (size_t p = 0; p < pads.size(); ++p)
            {
                auto& pd = pads[p];
                double Fc = 0;
                if (coupled) for (int d = 0; d < kD; ++d) Fc += con[p][d] * force[p / kBank][d] + conLink[p][d] * linkForce[d];
                if (! pd.awake)
                {
                    if (std::abs (Fc) > 1e-3) { pd.awake = true; busStale = true; }  // 次のサンプルから動く
                    continue;
                }
                if (! coupled) pd.advance();
                float y = pd.finish ((float) Fc);
                if (goOn) { pd.advance(); pd.advanced = true; }
                if (pd.params().gate > 0)
                {
                    const float z = y * pd.params().gate * pd.hitWindow (gateType == 1);
                    gl += z * pd.gainL;
                    gr += z * pd.gainR;
                }
                if (pd.params().cut > 0) y *= pd.bodyGain();
                if (const auto o = route[p]; o == 0)
                {
                    l += y * pd.gainL;
                    r += y * pd.gainR;
                }
                else
                {
                    extra[o - 1u][0][at + i] += y * pd.gainL * kOut;
                    extra[o - 1u][1][at + i] += y * pd.gainR * kOut;
                }
                sl += y * pd.gainL * pd.params().room;
                sr += y * pd.gainR * pd.params().room;
            }
            L[i] += l * kOut;
            R[i] += r * kOut;
            sendL[i] += sl * kOut;
            sendR[i] += sr * kOut;
            gateL[i] += gl * kOut;
            gateR[i] += gr * kOut;
        }
    }

    static constexpr int kD = 2 * kBuses;
    using Vec = std::array<double, kD>;

    using Mat = std::array<Vec, kD>;

    static void addMul (Vec& y, const Mat& m, const Vec& x, double sign)
    {
        for (int a = 0; a < kD; ++a)
        {
            double t = 0;
            for (int b = 0; b < kD; ++b) t += m[a][b] * x[b];
            y[a] += sign * t;
        }
    }
    static Mat mul (const Mat& x, const Mat& y)
    {
        Mat z {};
        for (int a = 0; a < kD; ++a) for (int k = 0; k < kD; ++k) for (int b = 0; b < kD; ++b) z[a][b] += x[a][k] * y[k][b];
        return z;
    }
    static Mat invert (const Mat& x)
    {
        double m[kD][2 * kD] {};
        for (int a = 0; a < kD; ++a) { for (int b = 0; b < kD; ++b) m[a][b] = x[a][b]; m[a][kD + a] = 1; }
        for (int c = 0; c < kD; ++c)
        {
            int best = c;
            for (int r = c + 1; r < kD; ++r) if (std::abs (m[r][c]) > std::abs (m[best][c])) best = r;
            if (best != c) std::swap (m[c], m[best]);
            const double inv = 1 / m[c][c];
            for (double& v : m[c]) v *= inv;
            for (int r = 0; r < kD; ++r)
                if (r != c)
                {
                    const double f = m[r][c];
                    for (int k = c; k < 2 * kD; ++k) m[r][k] -= f * m[c][k];
                }
        }
        Mat z;
        for (int a = 0; a < kD; ++a) for (int b = 0; b < kD; ++b) z[a][b] = m[a][kD + b];
        return z;
    }

    // s = sum + g² M J s を解く準備。M = Σ 動きやすさ × c cᵀ、J は α・β を入れ替えて符号を付ける行列。
    // M は半正定値、J は反対称なので、M J の固有値は純虚数で、必ず解ける。g² は、力の側と集める側の g をまとめたもの。
    // 面ごとのバスは、面どうしのバスを通してだけつながる。そこで面を 1 つずつ消去し、最後に面どうしのバスだけの 4×4 を解く
    void solveBus (float g)
    {
        if (busStale)
        {
            mBank = {}; mCross = {}; mLink = {}; bankAwake = {};
            for (size_t p = 0; p < pads.size(); ++p)
            {
                if (! pads[p].awake) continue;
                const size_t k = p / kBank;
                bankAwake[k] = true;
                for (int a = 0; a < kD; ++a)
                    for (int b = 0; b < kD; ++b)
                    {
                        mBank[k][a][b] += pads[p].mob * con[p][a] * con[p][b];
                        mCross[k][a][b] += pads[p].mob * con[p][a] * conLink[p][b];
                        mLink[a][b] += pads[p].mob * conLink[p][a] * conLink[p][b];
                    }
            }
            busStale = false;
        }
        solvedFor = g;
        const double g2 = (double) g * g;
        // -g² M J (transposed なら M の代わりに Mᵀ)
        auto part = [g2] (const Mat& m, bool transposed, bool plusOne)
        {
            Mat z {};
            auto at = [&] (int a, int b) { return transposed ? m[b][a] : m[a][b]; };
            for (int a = 0; a < kD; ++a)
            {
                for (int b = 0; b < kD; b += 2) { z[a][b + 1] = -g2 * at (a, b); z[a][b] = g2 * at (a, b + 1); }
                if (plusOne) z[a][a] += 1;
            }
            return z;
        };
        Mat rest = part (mLink, false, true);
        for (int k = 0; k < kBanks; ++k)
        {
            if (! bankAwake[k]) continue;
            const Mat inv = invert (part (mBank[k], false, true));
            inverse[k] = (inv);
            if (link <= 0) continue;
            const Mat right = part (mCross[k], false, false), down = mul (part (mCross[k], true, false), inv), t = mul (down, right);
            for (int a = 0; a < kD; ++a) for (int b = 0; b < kD; ++b) rest[a][b] -= t[a][b];
            toLink[k] = (down);
            fromLink[k] = (mul (inv, right));
        }
        if (link > 0) linkInverse = (invert (rest));
    }

    void beginChunk()
    {
        bool changed = stale;
        react += (1.0f - std::exp (-(float) kChunk / (0.015f * (float) fs))) * (reactTarget - react);
        openRelease = (float) std::exp (-1000.0 / (reactMs * fs));
        openAttack = 1.0f - (float) std::exp (-1000.0 / (1.5 * fs));
        if (coupling != couplingTarget)
        {
            coupling += (1.0f - std::exp (-(float) kChunk / (0.015f * (float) fs))) * (couplingTarget - coupling);
            if (std::abs (couplingTarget - coupling) < 1e-4f) coupling = couplingTarget;
            changed = true;
        }
        if (link != linkTarget)
        {
            link += (1.0f - std::exp (-(float) kChunk / (0.015f * (float) fs))) * (linkTarget - link);
            if (std::abs (linkTarget - link) < 1e-4f) link = linkTarget;
            changed = true;
        }
        pedal += (1.0f - std::exp (-(float) kChunk / (0.008f * (float) fs))) * (pedalTarget - pedal);
        if (std::abs (pedalTarget - pedal) < 1e-4f) pedal = pedalTarget;
        for (auto& p : pads)
        {
            if (p.glide()) { p.updateModes(); changed = true; }
            p.beginChunk (pedal, pedalRattle);
            const bool was = p.awake;
            if (was) p.sleepIfQuiet();
            if (p.awake != was) busStale = true;
        }
        if (changed) updateBus();
        stale = false;
    }

    // パッド p のバス b での向きを θ = π w_b p とする。2 つのパッドの結びつきは r_i r_j Σ_b sin(π w_b (j - i))。
    // 面の中の w は、16 パッドでどの組も平均の 0.50 倍以上で結びつく値 (数値で探した)。1 本 (黄金角) では、最も弱い組が 0.15 倍だった。
    // 面どうしの w は 64 パッドで探した値 (0.13 倍以上)。強さは、48 パッド分の合計が、面の中の 15 パッド分とそろうように決める
    void updateBus()
    {
        static constexpr double w[] { 0.99215, 0.13360 }, wLink[] { 0.99849, 0.09525 };
        static_assert (std::size (w) == kBuses && std::size (wLink) == kBuses);
        coupled = coupling > 0;
        const double r = coupling * std::sqrt (kMaxRate * testRateScale), rl = r * std::sqrt (link * 15.0 / 48.0);  // 2 つのパッドの結びつきは rl² なので、link に比例する
        for (size_t p = 0; p < pads.size(); ++p)
            for (int b = 0; b < kBuses; ++b)
            {
                const double send = pads[p].params().send, theta = kPi * w[b] * (double) (p % kBank), thetaL = kPi * wLink[b] * (double) p;
                con[p][2 * b] = (r * send * std::cos (theta));
                con[p][2 * b + 1] = (r * send * std::sin (theta));
                conLink[p][2 * b] = (rl * send * std::cos (thetaL));
                conLink[p][2 * b + 1] = (rl * send * std::sin (thetaL));
            }
        busStale = true;
    }

    static constexpr double kMaxRate = 10;  // Coupling 100% で、重さ 1 のパッドどうしがやり取りする速さ (1/秒)
    static constexpr float kOut = 0.02f;
    std::vector<Pad> pads;
    float human = 0;
    std::array<std::uint8_t, kMaxPads> outs {}, route {};  // 選んだ出口と、実際に出す出口
    std::vector<Vec> con, conLink;  // 結合の係数 (バスごとに a, b)。面の中と、面どうし
    std::array<Mat, kBanks> mBank {}, mCross {};
    Mat mLink {};
    std::array<Mat, kBanks> inverse {}, toLink {}, fromLink {};
    Mat linkInverse {};
    std::array<bool, kBanks> bankAwake {};
    bool busStale = true;
    float solvedFor = -1;
    bool coupled = false;
    float coupling = 0, couplingTarget = 0, link = 0, linkTarget = 0, gNow = 1;
    float pedal = 0, pedalTarget = 0;
    float react = 0, reactTarget = 0, open = 0, openTarget = 0, openRelease = 0, openAttack = 0;
    double fs = 48000;
    int chunkLeft = 0;
    Rooms rooms;
    Gate gate;
    int gateType = 0;
    bool stale = true;
};

// 同梱のキット。ノートは 36〜99 で、面 A が 36〜51 (GM のドラムにだいたい合わせる)、B・C・D が 16 ずつ続く
constexpr int kKitPads = 64;
struct PadPreset { const char* name; int note; PadParams p; int choke = 0; };  // choke: 同じ番号のパッドは、叩くと互いに止め合う (0 = なし)
namespace kit { enum { Kick, Rim, Snare, Block, Snare2, FloorTom, ClosedHat, LowTom, PedalHat, MidTom, OpenHat, HighTom, Metal, Crash, Bell, Ride }; }

inline const std::array<PadPreset, kKitPads>& factoryKit()
{
    // キックは軽くしておく。重いと、ほかのパッドへの共鳴が弱くなる。音量と低音は、重さではほとんど変わらない。
    // ハイハットとシンバルは、低い音程の大きな板を 512 モードで鳴らし、Shimmer で高い響きを湧かせる。Tune は聞こえる音程ではなく、板の大きさにあたる
    static const std::array<PadPreset, kKitPads> k { {
        { "Kick",       36, { .tune = 52,   .material = 0,     .decay = 0.9f,  .tone = 0.15f, .hardness = 0.35f, .position = 0.08f, .mass = 0.15f, .bend = 9,    .wires = 0,     .level = 1.9f,  .pan = 0,      .send = 1,    .react = 1 } },
        { "Rim",        37, { .tune = 415,  .material = 0.55f, .decay = 0.09f, .tone = 0.75f, .hardness = 0.95f, .position = 0.8f,  .mass = 0.5f,  .bend = 0,    .wires = 0.1f,  .level = 2.2f,     .pan = -0.1f,  .send = 0.6f, .react = 0.4f } },
        { "Snare",      38, { .tune = 194,  .material = 0,     .decay = 0.45f, .tone = 0.45f, .hardness = 0.72f, .position = 0.28f, .mass = 0.5f,  .bend = 1.5f, .wires = 0.6f,  .level = 1,     .pan = -0.05f, .send = 1,    .react = 0.8f } },
        { "Block",      39, { .tune = 840,  .material = 0.35f, .decay = 0.12f, .tone = 0.45f, .hardness = 0.7f,  .position = 0.3f,  .mass = 0.6f,  .bend = 0,    .wires = 0,     .level = 3.6f,     .pan = 0.35f,  .send = 0.7f, .react = 0.4f } },
        { "Snare 2",    40, { .tune = 251,  .material = 0.12f, .decay = 0.3f,  .tone = 0.6f,  .hardness = 0.85f, .position = 0.4f,  .mass = 0.5f,  .bend = 0.8f, .wires = 0.9f,  .level = 1,     .pan = 0.05f,  .send = 1,    .react = 0.8f } },
        { "Floor Tom",  41, { .tune = 73,   .material = 0,     .decay = 1.3f,  .tone = 0.3f,  .hardness = 0.45f, .position = 0.22f, .mass = 0.4f,  .bend = 3,    .wires = 0,     .level = 1.2f,     .pan = 0.4f,   .send = 1,    .react = 0.8f } },
        { "Closed Hat", 42, { .tune = 130,  .material = 1,     .decay = 0.2f,  .tone = 1,     .hardness = 1,     .position = 0.75f, .mass = 0.4f,  .bend = 0,    .wires = 0,     .density = 1, .shimmer = 0.75f, .level = 0.8f,  .pan = 0.25f,  .send = 0.3f, .react = 0 }, 1 },
        { "Low Tom",    43, { .tune = 98,   .material = 0,     .decay = 1.0f,  .tone = 0.33f, .hardness = 0.48f, .position = 0.22f, .mass = 0.4f,  .bend = 3,    .wires = 0,     .level = 1.35f,     .pan = 0.2f,   .send = 1,    .react = 0.8f } },
        { "Pedal Hat",  44, { .tune = 115,  .material = 1,     .decay = 0.12f, .tone = 1,     .hardness = 0.9f,  .position = 0.6f,  .mass = 0.4f,  .bend = 0,    .wires = 0,     .density = 1, .shimmer = 0.9f,  .level = 1.25f, .pan = 0.25f,  .send = 0.3f, .react = 0 }, 1 },
        { "Mid Tom",    45, { .tune = 131,  .material = 0,     .decay = 0.85f, .tone = 0.36f, .hardness = 0.5f,  .position = 0.22f, .mass = 0.4f,  .bend = 3,    .wires = 0,     .level = 1.7f,     .pan = 0,      .send = 1,    .react = 0.8f } },
        { "Open Hat",   46, { .tune = 120,  .material = 1,     .decay = 1.3f,  .tone = 0.86f, .hardness = 1,     .position = 0.75f, .mass = 0.4f,  .bend = 0,    .wires = 0,     .density = 1, .shimmer = 0.5f,  .level = 0.6f,  .pan = 0.25f,  .send = 0.6f, .react = 0.2f, .pedal = 1 }, 1 },
        { "High Tom",   47, { .tune = 172,  .material = 0,     .decay = 0.7f,  .tone = 0.4f,  .hardness = 0.52f, .position = 0.22f, .mass = 0.4f,  .bend = 3,    .wires = 0,     .level = 2.2f,     .pan = -0.2f,  .send = 1,    .react = 0.8f } },
        { "Metal",      48, { .tune = 233,  .material = 1,     .decay = 3.2f,  .tone = 0.78f, .hardness = 0.8f,  .position = 0.55f, .mass = 0.4f,  .bend = 0,    .wires = 0,     .level = 1.4f,  .pan = 0.3f,   .send = 1,    .react = 0.6f } },
        { "Crash",      49, { .tune = 52,   .material = 1,     .decay = 5,     .tone = 0.65f, .hardness = 0.9f,  .position = 0.85f, .mass = 0.5f,  .bend = 0,    .wires = 0,     .density = 1, .shimmer = 0.32f, .level = 0.8f,  .pan = -0.45f, .send = 0.7f, .react = 0.6f } },
        { "Bell",       50, { .tune = 667,  .material = 1,     .decay = 4,     .tone = 0.7f,  .hardness = 0.75f, .position = 0.1f,  .mass = 0.5f,  .bend = 0,    .wires = 0,     .level = 2.0f,     .pan = -0.3f,  .send = 1,    .react = 0.4f } },
        { "Ride",       51, { .tune = 44,   .material = 1,     .decay = 6,     .tone = 0.68f, .hardness = 1,     .position = 0.45f, .mass = 1,     .bend = 0,    .wires = 0,     .density = 1, .shimmer = 0.12f, .level = 0.35f, .pan = 0.45f,  .send = 0.6f, .react = 0.1f } },
        // 面 B: 皮と木。胴の鳴りは Tube で少しだけ足す (量は耳での好みから。Frame Drum の 31 % が基準)
        { "Low Conga", 52, { .tune = 165, .material = 0, .decay = 0.5f, .tone = 0.35f, .hardness = 0.5f, .position = 0.3f, .mass = 0.2f, .bend = 1, .wires = 0, .density = 0, .shimmer = 0, .tube = 0.3f, .level = 0.91f, .pan = -0.2f, .send = 1, .react = 0.5f } },
        { "Conga", 53, { .tune = 220, .material = 0, .decay = 0.42f, .tone = 0.38f, .hardness = 0.55f, .position = 0.35f, .mass = 0.2f, .bend = 1, .wires = 0, .density = 0, .shimmer = 0, .tube = 0.3f, .level = 1.02f, .pan = -0.1f, .send = 1, .react = 0.5f } },
        { "Conga Slap", 54, { .tune = 245, .material = 0, .decay = 0.18f, .tone = 0.7f, .hardness = 0.95f, .position = 0.85f, .mass = 0.2f, .bend = 0, .wires = 0, .density = 0, .shimmer = 0, .tube = 0.15f, .level = 0.82f, .pan = -0.1f, .send = 1, .react = 0.5f } },
        { "Djembe", 55, { .tune = 82, .material = 0, .decay = 0.6f, .tone = 0.35f, .hardness = 0.5f, .position = 0.12f, .mass = 0.2f, .bend = 3, .wires = 0, .density = 0, .shimmer = 0, .tube = 0.4f, .level = 0.52f, .pan = 0.1f, .send = 1, .react = 0.5f } },
        { "Low Bongo", 56, { .tune = 290, .material = 0, .decay = 0.25f, .tone = 0.45f, .hardness = 0.7f, .position = 0.35f, .mass = 0.2f, .bend = 0.5f, .wires = 0, .density = 0, .shimmer = 0, .tube = 0.27f, .level = 1.04f, .pan = 0.25f, .send = 1, .react = 0.5f } },
        { "High Bongo", 57, { .tune = 390, .material = 0, .decay = 0.2f, .tone = 0.5f, .hardness = 0.75f, .position = 0.4f, .mass = 0.2f, .bend = 0.5f, .wires = 0, .density = 0, .shimmer = 0, .tube = 0.27f, .level = 1.18f, .pan = 0.35f, .send = 1, .react = 0.5f } },
        { "Low Timbale", 58, { .tune = 230, .material = 0.12f, .decay = 0.7f, .tone = 0.65f, .hardness = 0.9f, .position = 0.5f, .mass = 0.2f, .bend = 0.5f, .wires = 0, .density = 0, .shimmer = 0, .tube = 0.25f, .level = 0.38f, .pan = -0.35f, .send = 1, .react = 0.5f } },
        { "High Timbale", 59, { .tune = 320, .material = 0.12f, .decay = 0.55f, .tone = 0.68f, .hardness = 0.9f, .position = 0.5f, .mass = 0.2f, .bend = 0.5f, .wires = 0, .density = 0, .shimmer = 0, .tube = 0.25f, .level = 0.51f, .pan = -0.45f, .send = 1, .react = 0.5f } },
        { "Frame Drum", 60, { .tune = 110, .material = 0, .decay = 0.9f, .tone = 0.4f, .hardness = 0.45f, .position = 0.6f, .mass = 0.2f, .bend = 1, .wires = 0.12f, .density = 0, .shimmer = 0, .tube = 0.31f, .level = 0.54f, .pan = 0.15f, .send = 1, .react = 0.5f } },
        { "Tabla", 61, { .tune = 262, .material = 0.05f, .decay = 0.8f, .tone = 0.3f, .hardness = 0.6f, .position = 0.25f, .mass = 0.2f, .bend = 1.5f, .wires = 0, .density = 0, .shimmer = 0, .tube = 0.35f, .level = 1.00f, .pan = -0.15f, .send = 1, .react = 0.5f } },
        { "Low Log", 62, { .tune = 320, .material = 0.5f, .decay = 0.25f, .tone = 0.4f, .hardness = 0.65f, .position = 0.35f, .mass = 0.6f, .bend = 0, .wires = 0, .density = 0, .shimmer = 0, .tube = 0.22f, .level = 2.08f, .pan = 0.3f, .send = 0.8f, .react = 0.3f } },
        { "High Log", 63, { .tune = 480, .material = 0.5f, .decay = 0.2f, .tone = 0.42f, .hardness = 0.65f, .position = 0.35f, .mass = 0.6f, .bend = 0, .wires = 0, .density = 0, .shimmer = 0, .tube = 0.22f, .level = 2.65f, .pan = 0.4f, .send = 0.8f, .react = 0.3f } },
        { "Temple Block", 64, { .tune = 620, .material = 0.4f, .decay = 0.16f, .tone = 0.45f, .hardness = 0.7f, .position = 0.3f, .mass = 0.6f, .bend = 0, .wires = 0, .density = 0, .shimmer = 0, .tube = 0.2f, .level = 3.04f, .pan = -0.3f, .send = 0.8f, .react = 0.3f } },
        { "Clave", 65, { .tune = 1750, .material = 0.35f, .decay = 0.1f, .tone = 0.6f, .hardness = 0.85f, .position = 0.3f, .mass = 0.6f, .bend = 0, .wires = 0, .density = 0, .shimmer = 0, .level = 3.89f, .pan = 0.2f, .send = 0.8f, .react = 0.2f } },
        { "Shaker", 66, { .tune = 240, .material = 1, .decay = 0.07f, .tone = 1, .hardness = 0.8f, .position = 0.5f, .mass = 0.6f, .bend = 0, .wires = 0, .density = 1, .shimmer = 1, .level = 3.89f, .pan = -0.4f, .send = 0.2f, .react = 0 } },
        { "Tambourine", 67, { .tune = 300, .material = 1, .decay = 0.35f, .tone = 1, .hardness = 1, .position = 0.7f, .mass = 0.5f, .bend = 0, .wires = 0.15f, .density = 1, .shimmer = 0.8f, .level = 1.20f, .pan = 0.4f, .send = 0.3f, .react = 0 } },
        // 面 C: 金属
        { "Cowbell", 68, { .tune = 540, .material = 1, .decay = 0.35f, .tone = 0.5f, .hardness = 0.8f, .position = 0.4f, .mass = 0.6f, .bend = 0, .wires = 0, .density = 0, .shimmer = 0, .level = 2.59f, .pan = 0.1f, .send = 0.8f, .react = 0.3f } },
        { "Low Agogo", 69, { .tune = 660, .material = 1, .decay = 0.6f, .tone = 0.5f, .hardness = 0.8f, .position = 0.35f, .mass = 0.6f, .bend = 0, .wires = 0, .density = 0, .shimmer = 0, .level = 2.19f, .pan = -0.25f, .send = 0.8f, .react = 0.3f } },
        { "High Agogo", 70, { .tune = 990, .material = 1, .decay = 0.5f, .tone = 0.5f, .hardness = 0.8f, .position = 0.35f, .mass = 0.6f, .bend = 0, .wires = 0, .density = 0, .shimmer = 0, .level = 3.05f, .pan = -0.35f, .send = 0.8f, .react = 0.3f } },
        { "Triangle", 71, { .tune = 1250, .material = 1, .decay = 3.5f, .tone = 0.97f, .hardness = 0.95f, .position = 0.8f, .mass = 0.8f, .bend = 0, .wires = 0, .density = 0, .shimmer = 0, .level = 1.43f, .pan = 0.35f, .send = 0.5f, .react = 0.1f } },
        { "Splash", 72, { .tune = 92, .material = 1, .decay = 1.3f, .tone = 0.75f, .hardness = 0.95f, .position = 0.85f, .mass = 0.4f, .bend = 0, .wires = 0, .density = 1, .shimmer = 0.42f, .level = 0.93f, .pan = -0.3f, .send = 0.6f, .react = 0.4f } },
        { "China", 73, { .tune = 62, .material = 1, .decay = 2.4f, .tone = 0.8f, .hardness = 1, .position = 0.9f, .mass = 0.4f, .bend = 0, .wires = 0, .density = 1, .shimmer = 0.5f, .level = 0.47f, .pan = 0.5f, .send = 0.6f, .react = 0.5f } },
        { "Small Crash", 74, { .tune = 70, .material = 1, .decay = 3, .tone = 0.7f, .hardness = 0.95f, .position = 0.85f, .mass = 0.45f, .bend = 0, .wires = 0, .density = 1, .shimmer = 0.36f, .level = 0.54f, .pan = 0.35f, .send = 0.6f, .react = 0.5f } },
        { "Ride Cup", 75, { .tune = 505, .material = 1, .decay = 3, .tone = 0.75f, .hardness = 0.95f, .position = 0.15f, .mass = 0.8f, .bend = 0, .wires = 0, .density = 0, .shimmer = 0, .level = 0.82f, .pan = 0.45f, .send = 0.6f, .react = 0.2f } },
        { "Gong", 76, { .tune = 38, .material = 1, .decay = 8, .tone = 0.5f, .hardness = 0.4f, .position = 0.3f, .mass = 1, .bend = 0, .wires = 0, .density = 0.7f, .shimmer = 0.25f, .level = 1.38f, .pan = 0, .send = 0.8f, .react = 0.8f } },
        { "Tam-Tam", 77, { .tune = 31, .material = 1, .decay = 8, .tone = 0.6f, .hardness = 0.35f, .position = 0.45f, .mass = 0.8f, .bend = 0, .wires = 0, .density = 1, .shimmer = 0.4f, .level = 1.80f, .pan = -0.1f, .send = 0.8f, .react = 0.8f } },
        { "Anvil", 78, { .tune = 780, .material = 1, .decay = 1.1f, .tone = 0.92f, .hardness = 1, .position = 0.6f, .mass = 1.2f, .bend = 0, .wires = 0, .density = 0, .shimmer = 0, .level = 1.13f, .pan = 0.15f, .send = 0.8f, .react = 0.4f } },
        { "Pipe", 79, { .tune = 330, .material = 0.9f, .decay = 2.4f, .tone = 0.75f, .hardness = 0.85f, .position = 0.5f, .mass = 0.5f, .bend = 0, .wires = 0, .density = 0, .shimmer = 0, .level = 0.79f, .pan = -0.2f, .send = 0.8f, .react = 0.5f } },
        { "Plate", 80, { .tune = 141, .material = 1, .decay = 5, .tone = 0.65f, .hardness = 0.6f, .position = 0.4f, .mass = 0.5f, .bend = 0, .wires = 0, .density = 0, .shimmer = 0, .level = 0.59f, .pan = 0.05f, .send = 1, .react = 0.7f } },
        { "Thunder Sheet", 81, { .tune = 27, .material = 1, .decay = 4, .tone = 0.7f, .hardness = 0.5f, .position = 0.7f, .mass = 0.3f, .bend = 0, .wires = 0, .density = 1, .shimmer = 0.5f, .level = 1.58f, .pan = 0, .send = 1, .react = 0.8f } },
        { "Low Bell", 82, { .tune = 392, .material = 1, .decay = 6, .tone = 0.6f, .hardness = 0.7f, .position = 0.12f, .mass = 0.5f, .bend = 0, .wires = 0, .density = 0, .shimmer = 0, .level = 1.01f, .pan = -0.15f, .send = 1, .react = 0.5f } },
        { "Chime", 83, { .tune = 1175, .material = 1, .decay = 5, .tone = 0.8f, .hardness = 0.85f, .position = 0.2f, .mass = 0.6f, .bend = 0, .wires = 0, .density = 0, .shimmer = 0, .level = 1.17f, .pan = 0.25f, .send = 0.8f, .react = 0.2f } },
        // 面 D: ゴングバス (22 インチの皮を 20 インチの胴に張った片面の太鼓) と、細長い片面の筒の太鼓。
        // 筒の音程は、下が開いた筒の共鳴 f = c / 4(L + 0.61 r) から。Tube Tom は長さ 600〜280 mm の 8 本でほぼハ長調の 1 オクターブ、
        // Long Tube は昔の低音用の 4 本 (810・733・667・607 mm)。ゴングバスの音程と、余韻や硬さは推定
        { "Gong Bass", 84, { .tune = 50, .material = 0, .decay = 1.9f, .tone = 0.3f, .hardness = 0.5f, .position = 0.25f, .mass = 0.35f, .bend = 5, .wires = 0, .density = 0, .shimmer = 0, .level = 0.76f, .pan = 0, .send = 1, .react = 1 } },
        { "Gong Bass High", 85, { .tune = 63, .material = 0, .decay = 1.6f, .tone = 0.32f, .hardness = 0.55f, .position = 0.25f, .mass = 0.35f, .bend = 4, .wires = 0, .density = 0, .shimmer = 0, .level = 0.80f, .pan = 0.1f, .send = 1, .react = 1 } },
        { "Gong Bass Edge", 86, { .tune = 50, .material = 0, .decay = 1.7f, .tone = 0.45f, .hardness = 0.75f, .position = 0.72f, .mass = 0.35f, .bend = 3, .wires = 0, .density = 0, .shimmer = 0, .level = 0.77f, .pan = -0.1f, .send = 1, .react = 0.8f } },
        { "Gong Bass Mallet", 87, { .tune = 50, .material = 0, .decay = 2.4f, .tone = 0.2f, .hardness = 0.18f, .position = 0.18f, .mass = 0.35f, .bend = 3, .wires = 0, .density = 0, .shimmer = 0, .level = 1.54f, .pan = 0, .send = 1, .react = 1 } },
        { "Tube Tom 1", 88, { .tune = 132.6f, .material = 0, .decay = 0.85f, .tone = 0.28f, .hardness = 0.65f, .position = 0.18f, .mass = 0.45f, .bend = 1.5f, .wires = 0, .density = 0, .shimmer = 0, .tube = 0.85f, .level = 0.64f, .pan = -0.5f, .send = 1, .react = 0.6f } },
        { "Tube Tom 2", 89, { .tune = 147.2f, .material = 0, .decay = 0.8f, .tone = 0.28f, .hardness = 0.65f, .position = 0.18f, .mass = 0.45f, .bend = 1.5f, .wires = 0, .density = 0, .shimmer = 0, .tube = 0.85f, .level = 0.70f, .pan = -0.36f, .send = 1, .react = 0.6f } },
        { "Tube Tom 3", 90, { .tune = 165.4f, .material = 0, .decay = 0.76f, .tone = 0.28f, .hardness = 0.65f, .position = 0.18f, .mass = 0.45f, .bend = 1.5f, .wires = 0, .density = 0, .shimmer = 0, .tube = 0.85f, .level = 0.77f, .pan = -0.21f, .send = 1, .react = 0.6f } },
        { "Tube Tom 4", 91, { .tune = 175.2f, .material = 0, .decay = 0.71f, .tone = 0.28f, .hardness = 0.65f, .position = 0.18f, .mass = 0.45f, .bend = 1.5f, .wires = 0, .density = 0, .shimmer = 0, .tube = 0.85f, .level = 0.81f, .pan = -0.07f, .send = 1, .react = 0.6f } },
        { "Tube Tom 5", 92, { .tune = 196.5f, .material = 0, .decay = 0.67f, .tone = 0.28f, .hardness = 0.65f, .position = 0.18f, .mass = 0.45f, .bend = 1.5f, .wires = 0, .density = 0, .shimmer = 0, .tube = 0.85f, .level = 0.88f, .pan = 0.07f, .send = 1, .react = 0.6f } },
        { "Tube Tom 6", 93, { .tune = 220.2f, .material = 0, .decay = 0.62f, .tone = 0.28f, .hardness = 0.65f, .position = 0.18f, .mass = 0.45f, .bend = 1.5f, .wires = 0, .density = 0, .shimmer = 0, .tube = 0.85f, .level = 0.96f, .pan = 0.21f, .send = 1, .react = 0.6f } },
        { "Tube Tom 7", 94, { .tune = 246.8f, .material = 0, .decay = 0.58f, .tone = 0.28f, .hardness = 0.65f, .position = 0.18f, .mass = 0.45f, .bend = 1.5f, .wires = 0, .density = 0, .shimmer = 0, .tube = 0.85f, .level = 1.05f, .pan = 0.36f, .send = 1, .react = 0.6f } },
        { "Tube Tom 8", 95, { .tune = 262.6f, .material = 0, .decay = 0.53f, .tone = 0.28f, .hardness = 0.65f, .position = 0.18f, .mass = 0.45f, .bend = 1.5f, .wires = 0, .density = 0, .shimmer = 0, .tube = 0.85f, .level = 1.10f, .pan = 0.5f, .send = 1, .react = 0.6f } },
        { "Long Tube 1", 96, { .tune = 100.1f, .material = 0, .decay = 1.15f, .tone = 0.28f, .hardness = 0.65f, .position = 0.18f, .mass = 0.45f, .bend = 1.8f, .wires = 0, .density = 0, .shimmer = 0, .tube = 0.85f, .level = 0.53f, .pan = -0.3f, .send = 1, .react = 0.7f } },
        { "Long Tube 2", 97, { .tune = 110, .material = 0, .decay = 1.09f, .tone = 0.28f, .hardness = 0.65f, .position = 0.18f, .mass = 0.45f, .bend = 1.8f, .wires = 0, .density = 0, .shimmer = 0, .tube = 0.85f, .level = 0.57f, .pan = -0.1f, .send = 1, .react = 0.7f } },
        { "Long Tube 3", 98, { .tune = 120.2f, .material = 0, .decay = 1.03f, .tone = 0.28f, .hardness = 0.65f, .position = 0.18f, .mass = 0.45f, .bend = 1.8f, .wires = 0, .density = 0, .shimmer = 0, .tube = 0.85f, .level = 0.62f, .pan = 0.1f, .send = 1, .react = 0.7f } },
        { "Long Tube 4", 99, { .tune = 131.2f, .material = 0, .decay = 0.97f, .tone = 0.28f, .hardness = 0.65f, .position = 0.18f, .mass = 0.45f, .bend = 1.8f, .wires = 0, .density = 0, .shimmer = 0, .tube = 0.85f, .level = 0.66f, .pan = 0.3f, .send = 1, .react = 0.7f } },
    } };
    return k;
}

}  // namespace rn64
