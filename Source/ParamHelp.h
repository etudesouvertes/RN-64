#pragma once
#include "Lang.h"

// マウスを重ねたときの説明（日英）。1 行目は名前、2 行目からが説明（AD-6・DF-8 と同じ形）
namespace ParamHelp
{
struct Entry { const char* id; const char* ja; const char* en; };

template <size_t N>
inline juce::String find (const Entry (&entries)[N], const juce::String& id)
{
    for (const auto& e : entries) if (id == e.id) return Lang::tr (e.ja, e.en);
    return {};
}

// パッドごとのつまみ。id は padParamDefs() のもの
inline juce::String pad (const juce::String& id)
{
    static const Entry entries[] = {
        { "tune", "Tune\nいちばん低い響きの高さ。シンバルやハイハットでは、聞こえる音程ではなく板の大きさにあたる（低いほど大きい）",
                  "Tune\nPitch of the lowest resonance. For cymbals and hi-hats it acts as the size of the plate (lower = larger) rather than a pitch you hear" },
        { "material", "Material\n叩く物の素材。0 % は太鼓の皮、中ほどは木のような音、100 % は金属の板。間は連続して変わる",
                      "Material\nWhat you are hitting. 0 % is a drum skin, the middle sounds like wood, 100 % is a metal plate, with everything in between" },
        { "decay", "Decay\n余韻の長さ。低い響きが消えるまでのおよその秒数",
                   "Decay\nLength of the ring: roughly how many seconds the low resonances take to fade out" },
        { "tone", "Tone\n高い響きの残りやすさ。上げるほど明るく、下げるほど早くこもる",
                  "Tone\nHow long the high resonances last. Higher is brighter, lower gets dull sooner" },
        { "hardness", "Hardness\n叩く物の硬さ。0 % は柔らかいマレット、100 % は硬いスティック。硬いほど高い音が出る",
                      "Hardness\nHardness of the beater. 0 % is a soft mallet, 100 % a hard stick. Harder brings out more highs" },
        { "position", "Position\n叩く場所。0 % は中心、100 % は縁",
                      "Position\nWhere you hit. 0 % is the centre, 100 % the edge" },
        { "bend", "Bend\n叩いた直後に音程が上がる幅（半音）。すぐに元の高さへ戻る。強く叩くほど大きい",
                  "Bend\nHow far the pitch jumps up right after a hit (semitones). It falls back at once. Harder hits bend more" },
        { "wires", "Wires\nスネアの響き線の量。ほかのパッドに揺らされたときにも鳴る",
                   "Wires\nAmount of snare wires. They also buzz when other pads shake this one" },
        { "density", "Density\n響きの細かさ（64〜512 個の響きを重ねる）。上げるとシンバルのような密な音になる。上げるほど CPU を使う",
                     "Density\nHow many resonances are layered (64 to 512). Higher gives a dense, cymbal-like sound and uses more CPU" },
        { "shimmer", "Shimmer\n強く叩いたときに、高い響きがあとから湧き上がる度合い。シンバルやゴング向き",
                     "Shimmer\nHow much high sound swells up after a hard hit. Made for cymbals and gongs" },
        { "tube", "Tube\n胴の筒の中の空気が鳴る度合い。オクタバンやコンガのような筒鳴り。筒の長さは Tune に合わせて変わる",
                  "Tube\nHow much the air inside the shell sounds, as in octobans and congas. The tube length follows Tune" },
        { "send", "Send\nほかのパッドとの響き合いに加わる度合い。0 % では、揺らしも揺らされもしない",
                  "Send\nHow much this pad takes part in the resonance between pads. At 0 % it neither shakes others nor is shaken" },
        { "mass", "Mass\n重さ。軽いほど、ほかのパッドに揺らされやすい。叩いたときの音量は変わらない",
                  "Mass\nWeight. Lighter pads are shaken more easily by the others. The loudness of a hit stays the same" },
        { "react", "React（パッド）\nこのパッドを叩いた瞬間に、パッドどうしの響き合いを強める度合い。右の React が 0 % のときは効かない",
                   "React (pad)\nHow much hitting this pad boosts the resonance between pads for a moment. No effect when React on the right is 0 %" },
        { "level", "Level\nこのパッドの音量。下げても、ほかのパッドを揺らす強さは変わらない",
                   "Level\nVolume of this pad. Turning it down does not change how much it shakes the others" },
        { "pan", "Pan\n左右の位置", "Pan\nPosition between left and right" },
        { "room", "Room Send\nこのパッドの音を部屋の響きへ送る量。0 % なら、部屋の響きが付かない",
                  "Room Send\nHow much of this pad goes to the room. At 0 % it gets no room sound" },
        { "gate", "Gate Send\nこのパッドの音をゲートリバーブへ送る量。0 % なら掛からない。種類と長さは右側で決める",
                  "Gate Send\nHow much of this pad goes to the gated reverb. At 0 % there is none. Choose its type and length on the right" },
        { "cut", "Gate Cut\nGate Time が過ぎたとき、このパッド自身の余韻も一緒に切る度合い。Gate Send が 0 % でも効く",
                 "Gate Cut\nHow much of this pad's own ring is cut off when Gate Time is up. Works even with Gate Send at 0 %" },
        { "pedal", "Pedal\n右下の Hat Pedal（MIDI の CC4）が、このパッドに効く度合い。踏むほど余韻が縮み、半開きではシンバルどうしがぶつかって鳴る。0 % なら効かない",
                   "Pedal\nHow much Hat Pedal at the bottom right (MIDI CC4) acts on this pad. Pressing it shortens the ring, and half-open the cymbals rattle together. At 0 % it does nothing" },
        { "hits", "Hits\n1 回叩いたときに鳴る回数。1 なら、ふつうの 1 打。2〜4 はフラムのように等しい間隔で、増やすほど大勢で叩くようにばらばらになる",
                  "Hits\nHow many times one strike sounds. 1 is a normal hit. 2 to 4 are evenly spaced like a flam, and more hits get looser, like a crowd" },
        { "spread", "Spread\n最初の打から最後の打までの時間。Hits が 1 のときは効かない。間隔が短いと、途中の打を短く止めて粒を立てる",
                    "Spread\nTime from the first hit to the last. Does nothing when Hits is 1. When the hits are close together, all but the last are cut short to keep them distinct" },
        { "air", "Air\n空気の雑音の割合。0 % は皮や板の音だけ、100 % は雑音だけで、手拍子のような音になる。雑音の高さは Tune、明るさは Tone、長さは Decay で決まる",
                 "Air\nHow much of the sound is a burst of air. 0 % is only the skin or plate, 100 % is only noise, like a hand clap. Tune sets its pitch, Tone its brightness and Decay its length" },
    };
    return find (entries, id);
}

// 全体のつまみと選択欄。id は DAW に見せるパラメーターのもの
inline juce::String global (const juce::String& id)
{
    static const Entry entries[] = {
        { "coupling", "Resonance\nパッドどうしが響き合う強さ。0 % では、パッドが互いに影響しない普通のドラムになる",
                      "Resonance\nHow strongly the pads resonate with each other. At 0 % they are independent, like an ordinary drum machine" },
        { "react", "React（全体）\n響き合いを、叩いた瞬間だけ強める度合い。0 % ではいつも同じ強さ、100 % ではふだん閉じていて、叩いた瞬間だけ開く。Resonance が 0 % のときは効かない",
                   "React (global)\nHow much the resonance opens only when you hit. At 0 % it stays constant; at 100 % it is closed until a hit opens it for a moment. No effect when Resonance is 0 %" },
        { "link", "Bank Link\nA〜D の面どうしが響き合う強さ。0 % では、面ごとに独立して響く",
                  "Bank Link\nHow strongly banks A to D resonate with each other. At 0 % each bank resonates on its own" },
        { "roomtype", "Room Type\nドラムを置く部屋。小さい部屋、大きい部屋、小さい教会、大きい教会",
                      "Room Type\nThe space the kit is in: a small or large room, or a small or large church" },
        { "roomamount", "Room\n部屋の響きの量。100 % で、響きが元の音とほぼ同じ大きさになる。パッドごとの量は Room Send",
                        "Room\nAmount of room sound. At 100 % it is about as loud as the kit itself. Use Room Send to set it per pad" },
        { "gatetype", "Gate Type\nゲートリバーブの種類。Studio は、強く圧縮した残響を突然切る。Digital は、平らに続いて突然終わる。Gate Send を上げたパッドにだけ掛かる",
                      "Gate Type\nKind of gated reverb. Studio cuts off a heavily compressed reverb; Digital stays level, then stops. Only pads with Gate Send turned up are affected" },
        { "gatetime", "Gate Time\n叩いてから、ゲートリバーブが切れるまでの長さ（秒）。Gate Cut が余韻を切るまでの長さもこれで決まる",
                      "Gate Time\nTime from the hit until the gated reverb is cut off (seconds). Gate Cut uses the same time" },
        { "human", "Human\n叩くたびに、打点・硬さ・強さを少しずつ変える度合い。0 % では毎回同じ。タイミングは変えない。書き出すたびに、揺れ方は同じとは限らない",
                   "Human\nHow much each hit varies in place, hardness and strength. At 0 % every hit is the same. Timing is never changed. The variation may differ from one render to the next" },
        { "output", "Output\n全体の音量", "Output\nOverall volume" },
    };
    return find (entries, id);
}
} // namespace ParamHelp
