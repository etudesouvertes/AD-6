#pragma once

#include <juce_graphics/juce_graphics.h>

// 画面の文字。文字を描くときは、juce::FontOptions を直接使わず uiFont (高さ, 太さ) を使う。
//   Mac では、英字の書体（Lucida Grande）に日本語の字がなく、OS に任せると漢字とかなが別の書体・別の大きさになる
//   （日本語以外の表示の Mac では漢字が中国語の字形にもなる）。日本語はヒラギノに決め、大きさも英字にそろえる。
//   Windows は今まで通り（何も変えない）。
inline juce::Font withJapanese (juce::Font font)
{
   #if JUCE_MAC
    font.setPreferredFallbackFamilies ({ "Hiragino Kaku Gothic ProN", "Hiragino Sans" });
    // JUCE の文字の高さは「上下の幅の合計」なので、書体ごとに字の大きさが変わる。英字の書体の上下の幅に固定する
    const float points = font.getHeightInPoints();
    if (points > 0.0f)
    {
        const float ascent = font.getAscentInPoints() / points, descent = font.getDescentInPoints() / points;
        font.setAscentOverride (ascent);
        font.setDescentOverride (descent);
    }
   #endif
    return font;
}

inline juce::Font uiFont (float height, int style = juce::Font::plain)
{
    return withJapanese (juce::Font (juce::FontOptions (height, style)));
}

inline bool hasJapanese (const juce::String& s)
{
    for (const auto c : s)
        if (c >= 0x3000)
            return true;
    return false;
}

// 一覧の 1 行の文字。Mac のかなは幅が広いので、入りきらないときは「…」にする前に少し詰める
inline void drawRowText (juce::Graphics& g, const juce::String& s, juce::Rectangle<int> area)
{
   #if JUCE_MAC
    // drawFittedText は行頭の空白を捨てるので、その幅だけ右へずらす（一覧の音色名は空白で字下げしている）
    const auto indent = s.substring (0, s.length() - s.trimStart().length());
    area.removeFromLeft (juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), indent));
    g.drawFittedText (s, area, juce::Justification::centredLeft, 1, 0.75f);
   #else
    g.drawText (s, area, juce::Justification::centredLeft, true);
   #endif
}
