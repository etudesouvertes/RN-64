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

namespace rn64 {

constexpr int kMaxPads = 64;
constexpr int kModes = 64;      // 8 の倍数
constexpr int kBuses = 2;       // 共鳴バスの数。1 本では、ほとんど響き合わないパッドの組ができる（docs/development.md）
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
    float level = 1;        // 音量 (倍率)
    float pan = 0;          // -1〜1
    float send = 1;         // 共鳴への参加 (0 = 参加しない)
    float react = 1;        // 叩いたときに結合を開く度合い (全体の React にかける)

    bool operator== (const PadParams&) const = default;
};

// 膜と板のモードの表。起動時に 1 度だけ計算する
struct ModeTables
{
    static constexpr int kR = 129;
    std::array<double, kModes> drumRatio {}, plateRatio {};
    std::array<int, kModes> drumM {};
    std::array<std::array<float, kR>, kModes> drumShape {};  // 半径方向の形 (r = 0〜1)
    std::array<int, kModes> plateMx {}, plateMy {};

    static const ModeTables& get() { static const ModeTables t; return t; }

    float drum (int i, double r, double theta) const
    {
        const double x = std::clamp (r, 0.0, 1.0) * (kR - 1);
        const int k = std::min ((int) x, kR - 2);
        const float a = (float) (x - k);
        return (drumShape[i][k] * (1 - a) + drumShape[i][k + 1] * a) * (float) std::cos (drumM[i] * theta);
    }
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
        for (int m = 0; m < 24; ++m)
        {
            auto J = [m] (double x) { return std::cyl_bessel_j ((double) m, x); };
            double prev = 0.5, fp = J (prev);
            for (double x = 0.6; x < 28; x += 0.1)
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
        for (int mx = 1; mx < 24; ++mx)
            for (int my = 1; my < 24; ++my) p.push_back ({ mx * mx + my * my * aspect * aspect, mx, my });
        auto less = [] (const Mode& a, const Mode& b) { return a.z < b.z; };
        std::sort (d.begin(), d.end(), less);
        std::sort (p.begin(), p.end(), less);
        for (int i = 0; i < kModes; ++i)
        {
            drumRatio[i] = d[i].z / d[0].z;
            drumM[i] = d[i].m;
            const double norm = (d[i].m == 0 ? 1.0 : std::sqrt (2.0)) / std::abs (std::cyl_bessel_j (d[i].m + 1.0, d[i].z));
            for (int k = 0; k < kR; ++k)
                drumShape[i][k] = (float) (norm * std::cyl_bessel_j ((double) d[i].m, d[i].z * k / (kR - 1.0)));
            plateRatio[i] = p[i].z / p[0].z;
            plateMx[i] = p[i].m;
            plateMy[i] = p[i].n;
        }
    }
};

inline float hsum (__m256 x)
{
    const __m128 a = _mm_add_ps (_mm256_castps256_ps128 (x), _mm256_extractf128_ps (x, 1));
    const __m128 b = _mm_add_ps (a, _mm_movehl_ps (a, a));
    return _mm_cvtss_f32 (_mm_add_ss (b, _mm_shuffle_ps (b, b, 1)));
}

class Pad
{
public:
    // 結合の計算に使う (Engine が読む)
    float u = 0;       // 結合点の速度の、サンプルの前と後の平均 (結合の力を入れる前)
    float mob = 0;     // 結合点に力 1 を加えたときの、その平均の増え方
    bool awake = false;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        dt = (float) (1.0 / fs);
        bendDecay = (float) std::exp (-1.0 / (0.035 * fs));
        wireRelease = (float) std::exp (-1.0 / (0.030 * fs));
        hpCoef = (float) std::exp (-2.0 * kPi * 1800.0 / fs);
        lpCoef = 1.0f - (float) std::exp (-2.0 * kPi * std::min (9000.0, 0.4 * fs) / fs);
        dirty = true;
        reset();
    }

    void reset()
    {
        std::fill (std::begin (q), std::end (q), 0.0f);
        std::fill (std::begin (v), std::end (v), 0.0f);
        u = bendEnv = wireEnv = hpState = hpPrev = lpState = 0;
        pulsePos = pulseLen = 0;
        awake = false;
        chokeMul = 1;
    }

    void setSeed (std::uint32_t s) { rng = s; }
    void setTarget (const PadParams& p) { target = p; }
    const PadParams& params() const { return now; }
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
        now.react = target.react;
        dirty = false;
        return true;
    }

    // 形・周波数・減衰を now から決める
    void updateModes()
    {
        const auto& t = ModeTables::get();
        const float m = std::clamp (now.material, 0.0f, 1.0f);
        const double s = 1.0 / std::sqrt ((double) now.mass);
        // これより上のモードは鳴らさない。Bend で ω が b 倍になったときも dt ω = 2 b sin(π f / fs) ≤ 1.78 (< 2) に収める。
        // 周波数を b で割るだけでは足りない (sin は直線ではないので、b が 1.6 を超えると 2 を超えて発散した)
        const double top = fs / kPi * std::asin (0.89 / std::pow (2.0, std::max (0.0f, now.bend) / 12.0));
        const double loss = 6.0 * std::pow (0.004, (double) now.tone);
        const double strikeR = 0.92 * now.position;
        mob = 0;
        for (int i = 0; i < kModes; ++i)
        {
            const double f = now.tune * std::exp ((1 - m) * std::log (t.drumRatio[i]) + m * std::log (t.plateRatio[i]));
            if (f > top)
            {
                omega2[i] = c1[i] = c2[i] = phs[i] = phc[i] = phcRaw[i] = php[i] = q[i] = v[i] = 0;
                continue;
            }
            const double om = 2.0 * fs * std::sin (kPi * f / fs);  // 半陰的オイラーで、ちょうど f で鳴る値
            const double sig = 6.9078 / now.decay * (1.0 + loss * std::pow (f / 1000.0, 1.5));
            const float dinv = (float) (1.0 / (1.0 + sig * dt));
            omega2[i] = (float) (om * om);
            c2[i] = omega2[i] * dt * dinv;
            c1[i] = (float) ((1.0 - sig * dt) / (1.0 + sig * dt));
            auto mix = [&] (float drum, float plate) { return (float) (s * ((1 - m) * drum + m * plate)); };
            phs[i] = mix (t.drum (i, strikeR, 0.0), t.plate (i, 0.5 - 0.42 * now.position, 0.5 - 0.37 * now.position)) * dinv;
            phcRaw[i] = mix (t.drum (i, 0.80, 0.55), t.plate (i, 0.13, 0.19));
            phc[i] = phcRaw[i] * dinv;
            // 収音点。音量が重さで変わらないように、s を 2 回打ち消す (叩く側と拾う側)
            php[i] = mix (t.drum (i, 0.42, 0.9), t.plate (i, 0.37, 0.29)) * now.mass;
            mob += 0.5f * phcRaw[i] * phc[i] * dt;
        }
        const double a = (now.pan + 1) * 0.25 * kPi;
        gainL = now.level * (float) (std::cos (a) * std::sqrt (2.0));
        gainR = now.level * (float) (std::sin (a) * std::sqrt (2.0));
    }

    void strike (float velocity)
    {
        velocity = std::clamp (velocity, 0.0f, 1.0f);
        const double ms = 9.0 * std::pow (0.22 / 9.0, (double) now.hardness) * (1.45 - 0.6 * velocity);
        pulseLen = std::max (2, (int) (ms * 0.001 * fs));
        pulsePos = 0;
        pulseAmp = velocity * velocity * 2.0f / (float) (pulseLen * dt);  // 力積が強さだけで決まる
        bendEnv = velocity;
        chokeMul = 1;
        awake = true;
    }

    // 手で押さえたように、すばやく止める (ハイハットなど)。次に叩くまで続く
    void choke() { if (awake) chokeMul = (float) std::exp (-2.0 / (0.012 * fs)); }

    // 1 サンプルの前半: 自分の力だけで速度を進め、結合点の速度 u を出す
    void advance()
    {
        float F = 0;
        if (pulsePos < pulseLen)
        {
            F = pulseAmp * 0.5f * (1.0f - std::cos ((float) (2.0 * kPi) * (pulsePos + 0.5f) / (float) pulseLen));
            ++pulsePos;
        }
        const float b = 1.0f + bendRange * bendEnv;
        bendEnv *= bendDecay;
        const __m256 b2 = _mm256_set1_ps (b * b), fs8 = _mm256_set1_ps (F * dt), ck = _mm256_set1_ps (chokeMul);
        __m256 au = _mm256_setzero_ps();
        for (int i = 0; i < kModes; i += 8)
        {
            const __m256 v0 = _mm256_load_ps (v + i);
            __m256 x = _mm256_mul_ps (_mm256_mul_ps (v0, ck), _mm256_load_ps (c1 + i));
            x = _mm256_fnmadd_ps (_mm256_mul_ps (_mm256_load_ps (c2 + i), b2), _mm256_load_ps (q + i), x);
            x = _mm256_fmadd_ps (_mm256_load_ps (phs + i), fs8, x);
            _mm256_store_ps (v + i, x);
            au = _mm256_fmadd_ps (_mm256_load_ps (phcRaw + i), _mm256_add_ps (x, v0), au);
        }
        u = 0.5f * hsum (au);
    }

    // 1 サンプルの後半: 結合の力 Fc を足して変位を進める。戻り値は収音点の速度
    float finish (float Fc)
    {
        const __m256 fc8 = _mm256_set1_ps (Fc * dt), d = _mm256_set1_ps (dt);
        __m256 ay = _mm256_setzero_ps();
        for (int i = 0; i < kModes; i += 8)
        {
            const __m256 x = _mm256_fmadd_ps (_mm256_load_ps (phc + i), fc8, _mm256_load_ps (v + i));
            _mm256_store_ps (v + i, x);
            _mm256_store_ps (q + i, _mm256_fmadd_ps (d, x, _mm256_load_ps (q + i)));
            ay = _mm256_fmadd_ps (_mm256_load_ps (php + i), x, ay);
        }
        float y = hsum (ay);
        if (now.wires > 0) y += wireNoise (y);
        return y;
    }

    void beginChunk() { bendRange = std::pow (2.0f, now.bend / 12.0f) - 1.0f; }

    // 鳴り終わったら眠る。結合の力で起こすのは Engine の側
    void sleepIfQuiet()
    {
        if (pulsePos < pulseLen) return;
        float e = 0;
        for (int i = 0; i < kModes; ++i) e = std::max (e, std::abs (v[i]) + std::abs (q[i]) * std::sqrt (omega2[i]));
        if (e * now.mass < 2e-6f && wireEnv < 1e-6f) reset();
    }

    // 運動と弾性のエネルギー (試験用)
    double energy() const
    {
        double e = 0;
        for (int i = 0; i < kModes; ++i) e += 0.5 * ((double) v[i] * v[i] + (double) omega2[i] * q[i] * q[i]);
        return e;
    }

    float gainL = 1, gainR = 1;

private:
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

    alignas (32) float q[kModes] {}, v[kModes] {}, c1[kModes] {}, c2[kModes] {}, omega2[kModes] {};
    alignas (32) float phs[kModes] {}, phc[kModes] {}, phcRaw[kModes] {}, php[kModes] {};
    PadParams now, target;
    double fs = 48000;
    float dt = 1.0f / 48000;
    bool dirty = true;
    int pulsePos = 0, pulseLen = 0;
    float chokeMul = 1;
    float pulseAmp = 0, bendEnv = 0, bendRange = 0, bendDecay = 0;
    float wireEnv = 0, wireRelease = 0, hpCoef = 0, hpState = 0, hpPrev = 0, lpCoef = 0, lpState = 0;
    std::uint32_t rng = 1;
};

class Engine
{
public:
    explicit Engine (int numPads) : pads ((size_t) std::clamp (numPads, 1, kMaxPads)), con (pads.size())
    {
        for (size_t p = 0; p < pads.size(); ++p) pads[p].setSeed (12345u + 7919u * (std::uint32_t) p);
        ModeTables::get();
    }

    int size() const { return (int) pads.size(); }
    Pad& pad (int p) { return pads[(size_t) p]; }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto& p : pads) { p.prepare (fs); p.snapToTarget(); }
        coupling = couplingTarget;
        react = reactTarget;
        openTarget = open = 0;
        chunkLeft = 0;
        stale = true;
    }
    void reset() { for (auto& p : pads) p.reset(); openTarget = open = 0; busStale = true; }

    void setPad (int p, const PadParams& pp) { pads[(size_t) p].setTarget (pp); }
    void setCoupling (float c) { couplingTarget = std::clamp (c, 0.0f, 1.0f); }
    // 0 = 結合はいつも同じ強さ、1 = ふだんは閉じていて、叩いた瞬間だけ開く
    void setReact (float r) { reactTarget = std::clamp (r, 0.0f, 1.0f); }
    void strike (int p, float velocity)
    {
        if (p < 0 || p >= size()) return;
        pads[(size_t) p].strike (velocity);
        busStale = true;
        openTarget = std::max (openTarget, std::clamp (velocity, 0.0f, 1.0f) * pads[(size_t) p].params().react);
    }

    void choke (int p) { if (p >= 0 && p < size()) pads[(size_t) p].choke(); }

    // 左右へ足し込む
    void render (float* L, float* R, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            if (chunkLeft == 0) { beginChunk(); chunkLeft = kChunk; }
            --chunkLeft;

            // 共鳴バス。眠っているパッドは動かない物として扱う
            openTarget *= openRelease;
            open += openAttack * (openTarget - open);
            const float g = 1.0f - react + react * reactPeak / (0.5f + coupling) * open;
            Vec force {};
            if (coupled)
            {
                Vec sum {};
                for (size_t p = 0; p < pads.size(); ++p)
                {
                    auto& pd = pads[p];
                    if (! pd.awake) continue;
                    pd.advance();
                    for (int d = 0; d < kD; ++d) sum[d] += con[p][d] * pd.u;
                }
                if (busStale || g != solvedFor) solveBus (g);
                Vec s {};  // 結合の力を入れたあとの α・β
                for (int i2 = 0; i2 < kD; ++i2)
                    for (int d = 0; d < kD; ++d) s[i2] += inverse[i2][d] * sum[d];
                for (int b = 0; b < kD; b += 2) { force[b] = g * g * s[b + 1]; force[b + 1] = -g * g * s[b]; }
            }
            float l = 0, r = 0;
            for (size_t p = 0; p < pads.size(); ++p)
            {
                auto& pd = pads[p];
                float Fc = 0;
                if (coupled) for (int d = 0; d < kD; ++d) Fc += con[p][d] * force[d];
                if (! pd.awake)
                {
                    if (std::abs (Fc) > 1e-3f) { pd.awake = true; busStale = true; }  // 次のサンプルから動く
                    continue;
                }
                if (! coupled) pd.advance();
                const float y = pd.finish (Fc);
                l += y * pd.gainL;
                r += y * pd.gainR;
            }
            L[i] += l * kOut;
            R[i] += r * kOut;
        }
    }

    // 叩いた瞬間の結合の強さは Resonance × reactPeak / (0.5 + Resonance)、閉じるまでの時定数は reactMs。
    // Resonance に比例させると、50 % を超えたところで飽和して、かえって効きが弱くなった
    float reactPeak = 3;
    double reactMs = 60;
    double testRateScale = 1;  // 試験用: 結合を上限より強くする

private:
    static constexpr int kD = 2 * kBuses;
    using Vec = std::array<float, kD>;

    // s = sum + g² M J s を解くための逆行列 (I - g² M J)^-1。M = Σ 動きやすさ × c cᵀ、J は α・β を入れ替えて符号を付ける行列。
    // M は半正定値、J は反対称なので、M J の固有値は純虚数で、必ず解ける。g² は、力の側と集める側の g をまとめたもの
    void solveBus (float g)
    {
        if (busStale)
        {
            for (auto& row : mobility) row.fill (0);
            for (size_t p = 0; p < pads.size(); ++p)
                if (pads[p].awake)
                    for (int a = 0; a < kD; ++a)
                        for (int b = 0; b < kD; ++b) mobility[a][b] += pads[p].mob * con[p][a] * con[p][b];
            busStale = false;
        }
        solvedFor = g;
        double m[kD][2 * kD] {};
        for (int a = 0; a < kD; ++a)
        {
            for (int b = 0; b < kD; b += 2)
            {
                m[a][b + 1] = -(double) (g * g) * mobility[a][b];
                m[a][b] = (double) (g * g) * mobility[a][b + 1];
            }
            m[a][a] += 1;
            m[a][kD + a] = 1;
        }
        for (int c = 0; c < kD; ++c)
        {
            int best = c;
            for (int r = c + 1; r < kD; ++r) if (std::abs (m[r][c]) > std::abs (m[best][c])) best = r;
            if (best != c) std::swap (m[c], m[best]);
            const double inv = 1 / m[c][c];
            for (double& x : m[c]) x *= inv;
            for (int r = 0; r < kD; ++r)
                if (r != c)
                {
                    const double f = m[r][c];
                    for (int k = c; k < 2 * kD; ++k) m[r][k] -= f * m[c][k];
                }
        }
        for (int a = 0; a < kD; ++a)
            for (int b = 0; b < kD; ++b) inverse[a][b] = (float) m[a][kD + b];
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
        for (auto& p : pads)
        {
            if (p.glide()) { p.updateModes(); changed = true; }
            p.beginChunk();
            const bool was = p.awake;
            if (was) p.sleepIfQuiet();
            if (p.awake != was) busStale = true;
        }
        if (changed) updateBus();
        stale = false;
    }

    // パッド p のバス b での向きを θ = π w_b p とする。2 つのパッドの結びつきは r_i r_j Σ_b sin(π w_b (j - i))。
    // w は、16 パッドでどの組も平均の 0.50 倍以上で結びつく値 (数値で探した)。1 本 (黄金角) では、最も弱い組が 0.15 倍だった
    void updateBus()
    {
        static constexpr double w[] { 0.99215, 0.13360 };
        static_assert (std::size (w) == kBuses);
        coupled = coupling > 0;
        const double r = coupling * std::sqrt (kMaxRate * testRateScale);
        for (size_t p = 0; p < pads.size(); ++p)
            for (int b = 0; b < kBuses; ++b)
            {
                const double g = r * pads[p].params().send, theta = kPi * w[b] * (double) p;
                con[p][2 * b] = (float) (g * std::cos (theta));
                con[p][2 * b + 1] = (float) (g * std::sin (theta));
            }
        busStale = true;
    }

    static constexpr double kMaxRate = 10;  // Coupling 100% で、重さ 1 のパッドどうしがやり取りする速さ (1/秒)
    static constexpr float kOut = 0.02f;
    std::vector<Pad> pads;
    std::vector<Vec> con;  // 結合の係数 (バスごとに a, b)
    std::array<Vec, kD> mobility {}, inverse {};
    bool busStale = true;
    float solvedFor = -1;
    bool coupled = false;
    float coupling = 0, couplingTarget = 0;
    float react = 0, reactTarget = 0, open = 0, openTarget = 0, openRelease = 0, openAttack = 0;
    double fs = 48000;
    int chunkLeft = 0;
    bool stale = true;
};

// 同梱のキット。ノートは 36〜51 (4×4 のパッドの並び。GM のドラムにだいたい合わせる)
constexpr int kKitPads = 16;
struct PadPreset { const char* name; int note; PadParams p; int chokes = -1; };  // chokes: 叩いたときに止めるパッド
namespace kit { enum { Kick, Rim, Snare, Block, Snare2, FloorTom, ClosedHat, LowTom, PedalHat, MidTom, OpenHat, HighTom, Metal, Crash, Bell, Ride }; }

inline const std::array<PadPreset, kKitPads>& factoryKit()
{
    // キックは軽くしておく。重いと、ほかのパッドへの共鳴が弱くなる。音量と低音は、重さではほとんど変わらない。
    // ハイハットとシンバルは仮の音: 高い板に響き線の雑音を足して、足りないモードの密度を補っている
    static const std::array<PadPreset, kKitPads> k { {
        { "Kick",       36, { .tune = 52,   .material = 0,     .decay = 0.9f,  .tone = 0.15f, .hardness = 0.35f, .position = 0.08f, .mass = 0.15f, .bend = 9,    .wires = 0,     .level = 1.9f,  .pan = 0,      .send = 1,    .react = 1 } },
        { "Rim",        37, { .tune = 415,  .material = 0.55f, .decay = 0.09f, .tone = 0.75f, .hardness = 0.95f, .position = 0.8f,  .mass = 0.5f,  .bend = 0,    .wires = 0.1f,  .level = 2.2f,     .pan = -0.1f,  .send = 0.6f, .react = 0.4f } },
        { "Snare",      38, { .tune = 194,  .material = 0,     .decay = 0.45f, .tone = 0.45f, .hardness = 0.72f, .position = 0.28f, .mass = 0.5f,  .bend = 1.5f, .wires = 0.6f,  .level = 1,     .pan = -0.05f, .send = 1,    .react = 0.8f } },
        { "Block",      39, { .tune = 840,  .material = 0.35f, .decay = 0.12f, .tone = 0.45f, .hardness = 0.7f,  .position = 0.3f,  .mass = 0.6f,  .bend = 0,    .wires = 0,     .level = 3.6f,     .pan = 0.35f,  .send = 0.7f, .react = 0.4f } },
        { "Snare 2",    40, { .tune = 251,  .material = 0.12f, .decay = 0.3f,  .tone = 0.6f,  .hardness = 0.85f, .position = 0.4f,  .mass = 0.5f,  .bend = 0.8f, .wires = 0.9f,  .level = 1,     .pan = 0.05f,  .send = 1,    .react = 0.8f } },
        { "Floor Tom",  41, { .tune = 73,   .material = 0,     .decay = 1.3f,  .tone = 0.3f,  .hardness = 0.45f, .position = 0.22f, .mass = 0.4f,  .bend = 3,    .wires = 0,     .level = 1.2f,     .pan = 0.4f,   .send = 1,    .react = 0.8f } },
        { "Closed Hat", 42, { .tune = 1130, .material = 1,     .decay = 0.09f, .tone = 0.95f, .hardness = 1,     .position = 0.7f,  .mass = 0.8f,  .bend = 0,    .wires = 1,     .level = 0.8f,     .pan = 0.25f,  .send = 0.3f, .react = 0 }, kit::OpenHat },
        { "Low Tom",    43, { .tune = 98,   .material = 0,     .decay = 1.0f,  .tone = 0.33f, .hardness = 0.48f, .position = 0.22f, .mass = 0.4f,  .bend = 3,    .wires = 0,     .level = 1.35f,     .pan = 0.2f,   .send = 1,    .react = 0.8f } },
        { "Pedal Hat",  44, { .tune = 980,  .material = 1,     .decay = 0.06f, .tone = 0.9f,  .hardness = 0.85f, .position = 0.5f,  .mass = 0.8f,  .bend = 0,    .wires = 0.8f,  .level = 1.1f,     .pan = 0.25f,  .send = 0.3f, .react = 0 }, kit::OpenHat },
        { "Mid Tom",    45, { .tune = 131,  .material = 0,     .decay = 0.85f, .tone = 0.36f, .hardness = 0.5f,  .position = 0.22f, .mass = 0.4f,  .bend = 3,    .wires = 0,     .level = 1.7f,     .pan = 0,      .send = 1,    .react = 0.8f } },
        { "Open Hat",   46, { .tune = 1060, .material = 1,     .decay = 0.7f,  .tone = 0.95f, .hardness = 1,     .position = 0.7f,  .mass = 0.6f,  .bend = 0,    .wires = 1,     .level = 0.8f,     .pan = 0.25f,  .send = 0.6f, .react = 0.2f } },
        { "High Tom",   47, { .tune = 172,  .material = 0,     .decay = 0.7f,  .tone = 0.4f,  .hardness = 0.52f, .position = 0.22f, .mass = 0.4f,  .bend = 3,    .wires = 0,     .level = 2.2f,     .pan = -0.2f,  .send = 1,    .react = 0.8f } },
        { "Metal",      48, { .tune = 233,  .material = 1,     .decay = 3.2f,  .tone = 0.78f, .hardness = 0.8f,  .position = 0.55f, .mass = 0.4f,  .bend = 0,    .wires = 0,     .level = 1.4f,  .pan = 0.3f,   .send = 1,    .react = 0.6f } },
        { "Crash",      49, { .tune = 390,  .material = 1,     .decay = 2.6f,  .tone = 0.92f, .hardness = 0.95f, .position = 0.85f, .mass = 0.5f,  .bend = 0,    .wires = 0.8f,  .level = 1.1f,     .pan = -0.45f, .send = 0.7f, .react = 0.6f } },
        { "Bell",       50, { .tune = 667,  .material = 1,     .decay = 4,     .tone = 0.7f,  .hardness = 0.75f, .position = 0.1f,  .mass = 0.5f,  .bend = 0,    .wires = 0,     .level = 2.0f,     .pan = -0.3f,  .send = 1,    .react = 0.4f } },
        { "Ride",       51, { .tune = 545,  .material = 1,     .decay = 3,     .tone = 0.88f, .hardness = 0.9f,  .position = 0.35f, .mass = 0.8f,  .bend = 0,    .wires = 0.25f, .level = 0.9f,     .pan = 0.45f,  .send = 0.6f, .react = 0.1f } },
    } };
    return k;
}

}  // namespace rn64
