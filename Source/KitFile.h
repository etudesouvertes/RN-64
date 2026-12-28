#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

// キット (.rn64kit) とパッド (.rn64pad) のファイル。中身は UTF-8 の JSON (AD-6・DF-8・BZ-16 と同じ考え方)。
// 値は、つまみの ID と、つまみに出る単位の数の組で書く。つまみやパッドが増えても、古いファイルを読める。
//   足りない値 → 初期値、知らない ID・多すぎるパッド → 無視、範囲外 → 範囲内に収める
namespace KitFile
{
inline constexpr const char* kKitFormat = "RN-64 Kit";
inline constexpr const char* kPadFormat = "RN-64 Pad";
inline constexpr const char* kKitExt = ".rn64kit";
inline constexpr const char* kPadExt = ".rn64pad";
inline constexpr int kVersion = 1;
inline constexpr int kMaxBytes = 4 * 1024 * 1024;

// ドキュメントが OneDrive に移されていても、ホームフォルダー直下の Documents に置く (AD-6・DF-8 と同じ)
inline juce::File folder (bool kit)
{
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Documents")
        .getChildFile ("Etudes ouvertes").getChildFile ("RN-64").getChildFile (kit ? "Kits" : "Pads");
}

inline juce::String cleanName (const juce::String& s, const juce::String& fallback)
{
    const auto t = s.replaceCharacters ("\r\n\t", "   ").trim().substring (0, 60);
    return t.isEmpty() ? fallback : t;
}

inline juce::var toVar (const juce::RangedAudioParameter& p)
{
    return juce::String (p.convertFrom0to1 (p.getValue()), 9).getDoubleValue();
}

inline juce::DynamicObject* newRoot (const char* format, const juce::String& name)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("format", format);
    o->setProperty ("version", kVersion);
    o->setProperty ("app", juce::String ("RN-64 ") + JucePlugin_VersionString);
    o->setProperty ("name", name);
    return o;
}

// 途中で失敗しても、元のファイルは壊れない (別名で書いてから入れ替える)。戻り値は、うまくいけば空
inline juce::String write (const juce::File& f, const juce::var& root)
{
    const auto text = juce::JSON::toString (root, juce::JSON::FormatOptions().withSpacing (juce::JSON::Spacing::multiLine).withMaxDecimalPlaces (9));
    if (! f.getParentDirectory().createDirectory() || ! f.replaceWithText (text, false, false, "\n"))
        return "Could not write the file:\n" + f.getFullPathName();
    return {};
}

inline juce::String read (const juce::File& f, const char* format, juce::var& root)
{
    const auto what = juce::String (juce::String (format) == kKitFormat ? "an RN-64 kit" : "an RN-64 pad");
    if (! f.existsAsFile()) return "The file was not found:\n" + f.getFullPathName();
    if (f.getSize() > kMaxBytes || juce::JSON::parse (f.loadFileAsString(), root).failed() || ! root.isObject()
        || root.getProperty ("format", {}).toString() != format)
        return "This is not " + what + " file:\n" + f.getFullPathName();
    return {};
}

// 読んだ値はいったんためて、全部読めてから反映する
struct Values
{
    std::vector<std::pair<juce::RangedAudioParameter*, float>> list;  // 0〜1 の値
    int invalid = 0;

    void add (juce::RangedAudioParameter* p, const juce::var& v, float fallback01)
    {
        float x = fallback01;
        const bool number = v.isInt() || v.isInt64() || v.isDouble() || v.isBool();
        const double d = number ? (double) v : 0.0;
        if (number && std::isfinite (d))
        {
            const auto& r = p->getNormalisableRange();
            x = p->convertTo0to1 ((float) juce::jlimit ((double) r.start, (double) r.end, d));
        }
        else if (! v.isVoid()) ++invalid;
        list.push_back ({ p, x });
    }
    void apply() const { for (auto& [p, v] : list) if (p->getValue() != v) p->setValueNotifyingHost (v); }

    juce::String notice (const juce::var& root) const
    {
        juce::String s;
        if ((int) root.getProperty ("version", 0) > kVersion) s << "This file was made by a newer version of RN-64. Some settings may be missing.\n";
        if (invalid > 0) s << juce::String (invalid) << " unreadable value(s) were set to their defaults.\n";
        return s.trim();
    }
};
}  // namespace KitFile
