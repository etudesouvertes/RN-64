#pragma once
#include <juce_core/juce_core.h>

// アプリの設定（キットとは別。%APPDATA%\Etudes ouvertes\RN-64\settings.json、UTF-8 の JSON）。AD-6・DF-8・BZ-16 と同じ形
//   知らないキーは残したまま書き換える
namespace AppSettings
{
// 試験で別のファイルを使うとき
inline juce::File& fileOverride()
{
    static juce::File f;
    return f;
}

inline juce::File file()
{
    if (fileOverride() != juce::File()) return fileOverride();
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("Etudes ouvertes").getChildFile ("RN-64").getChildFile ("settings.json");
}

inline juce::var read()
{
    juce::var v;
    const auto f = file();
    if (f.existsAsFile() && juce::JSON::parse (f.loadFileAsString(), v).wasOk() && v.getDynamicObject() != nullptr) return v;
    auto* o = new juce::DynamicObject();
    o->setProperty ("format", "RN-64 Settings");
    o->setProperty ("version", 1);
    return juce::var (o);
}

inline juce::String getString (const juce::Identifier& key) { return read().getProperty (key, {}).toString(); }

inline bool setString (const juce::Identifier& key, const juce::String& value)
{
    auto v = read();
    if (v.getProperty (key, {}).toString() == value) return true;
    v.getDynamicObject()->setProperty (key, value);
    const auto f = file();
    return f.getParentDirectory().createDirectory()
        && f.replaceWithText (juce::JSON::toString (v, juce::JSON::FormatOptions().withSpacing (juce::JSON::Spacing::multiLine)), false, false, "\n");
}
} // namespace AppSettings
