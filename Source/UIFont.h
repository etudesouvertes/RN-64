#pragma once
#include <juce_graphics/juce_graphics.h>

// 画面の書体。Windows と Mac に入っているものから選ぶ。ない環境では既定の書体になる
namespace UIFont
{
inline juce::Font make (const char* name, float h, int style)
{
    juce::Font font (juce::FontOptions (name, h, style));
   #if JUCE_MAC
    // Mac の英字の書体には日本語の字がない。OS に任せると漢字とかなが別の書体・別の大きさになるので、ヒラギノに決め、
    // 大きさも英字にそろえる (JUCE の文字の高さは上下の幅の合計なので、英字の書体の上下の幅に固定する)。AD-6 と同じ
    font.setPreferredFallbackFamilies ({ "Hiragino Kaku Gothic ProN", "Hiragino Sans" });
    const float points = font.getHeightInPoints();
    if (points > 0)
    {
        const float ascent = font.getAscentInPoints() / points, descent = font.getDescentInPoints() / points;
        font.setAscentOverride (ascent);
        font.setDescentOverride (descent);
    }
   #endif
    return font;
}

// つまみ・パッドの名前
inline juce::Font text (float h, bool bold = true)
{
   #if JUCE_MAC
    return bold ? make ("DIN Alternate", h, juce::Font::bold) : make ("Helvetica Neue", h, juce::Font::plain);
   #else
    return make ("Bahnschrift", h, bold ? juce::Font::bold : juce::Font::plain);
   #endif
}

// 題
inline juce::Font title (float h) { return make ("Arial Black", h, juce::Font::plain).withHorizontalScale (1.12f); }

// 説明文
inline juce::Font sentence (float h, int style = juce::Font::plain)
{
   #if JUCE_MAC
    return make ("Helvetica Neue", h, style);
   #else
    return make ("Yu Gothic UI", h, style);
   #endif
}
} // namespace UIFont
