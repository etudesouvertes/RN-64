#pragma once
#include <algorithm>
#include <array>
#include <cmath>

// 音作りの補助: 選んでいるパッドを、テンポに合わせて叩く時刻を決める（JUCE を使わない）
//   DAW の再生中は曲の拍の位置に合わせ、それ以外は、入れた瞬間から自分で数える
struct RepeatClock
{
    struct Rate { const char* name; double beats; };
    static constexpr std::array<Rate, 7> kRates { { { "1 bar", 4 }, { "1/2", 2 }, { "1/4", 1 }, { "1/8", 0.5 }, { "1/8T", 1.0 / 3 }, { "1/16", 0.25 }, { "1/16T", 1.0 / 6 } } };

    void reset() { left = 0; wasSong = false; lastTick = kNone; }

    // このブロック (n サンプル) の中で叩く位置を、早い順に hit (位置) で知らせる。songBeat は、曲の位置が分からないか、止まっていれば負の無限大
    template <typename Hit>
    void run (int n, double samplesPerBeat, double beats, double songBeat, Hit&& hit)
    {
        if (! (beats * samplesPerBeat >= 1)) return;  // 間隔が 0 だと、下のくり返しが終わらない
        const double length = n / samplesPerBeat;
        if (std::isfinite (songBeat))
        {
            if (! wasSong || std::abs (songBeat - expected) > 0.001 || beats != lastBeats) lastTick = kNone;  // 頭出しやループでは、同じ拍をもう一度叩く
            for (double tick = std::ceil (songBeat / beats - 1e-6);; ++tick)
            {
                const int at = std::max (0, (int) std::floor ((tick * beats - songBeat) * samplesPerBeat + 1e-6));
                if (at >= n) break;
                if (tick != lastTick) hit (at);
                lastTick = tick;
            }
            expected = songBeat + length;
            left = beats;  // 止めた直後に、続けて 2 回鳴らないように
        }
        else
        {
            left = std::min (left, beats);
            for (;; left += beats)
            {
                const int at = std::max (0, (int) std::floor (left * samplesPerBeat + 1e-6));
                if (at >= n) break;
                hit (at);
            }
            left -= length;
        }
        wasSong = std::isfinite (songBeat);
        lastBeats = beats;
    }

private:
    static constexpr double kNone = -1e300;
    double left = 0, expected = 0, lastTick = kNone, lastBeats = 0;  // left: 次に叩くまでの拍数
    bool wasSong = false;
};
