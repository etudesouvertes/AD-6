#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <bitset>
#include "Lang.h"
#include "Tuning.h"
#include "UIComponents.h"

// 画面下の鍵盤に音律を見せる部品。
//   TunedKeyboard: 今の鍵盤（白鍵・黒鍵）。12 平均律からのずれを色で（高い = 赤み、低い = 青み）
//   UniformKeyboard: 12 音でない音律のとき、今の鍵盤の上に重ねる「同じ形の鍵が 1 列」の鍵盤。音階の 1 周ごとに区切る
//   どちらも、マウスを乗せた鍵・押している鍵の高さを鍵盤の隅に出す
namespace TuningKeys
{
// 鍵盤に見せる音律の情報（画面がプロセッサーから写す）
struct Info
{
    Tuning::Table table = Tuning::equalTemperament();
    double tuneRatio = 1.0;  // Master Tune / 440
    int transpose = 0;
    bool active() const { return ! table.equal12; }
    int soundingKey (int note) const { return juce::jlimit (0, 127, note + transpose); }
    double hz (int note) const { return table.hz[(size_t) soundingKey (note)] * tuneRatio; }
    // 12 平均律（同じ鍵）からのずれ（セント）
    double deviation (int note) const
    {
        const int k = soundingKey (note);
        return 1200.0 * std::log2 (table.hz[(size_t) k] / juce::MidiMessage::getMidiNoteInHertz (k));
    }
    bool mapped (int note) const { return table.mapped[(size_t) soundingKey (note)]; }
    int degree (int note) const { return table.degree[(size_t) soundingKey (note)]; }
    int period (int note) const { return (int) std::floor ((double) degree (note) / juce::jmax (1, table.steps)); }
    int step (int note) const { return degree (note) - period (note) * juce::jmax (1, table.steps); }
};

// 鍵の色: 12 平均律より高いと赤み、低いと青み。50 セントで最も濃い
inline juce::Colour deviationTint (double cents)
{
    const float a = (float) juce::jlimit (0.0, 1.0, std::abs (cents) / 50.0) * 0.55f;
    return (cents > 0.0 ? juce::Colour (0xffe0503c) : juce::Colour (0xff3c78e0)).withAlpha (a);
}

// 鍵の高さの文字。12 音: 「E3: 327.03 Hz（−13.7 セント）」、1 列: 「ノート 70: 10 段目（周 0）456.35 Hz」
inline juce::String describe (const Info& info, int note)
{
    using Lang::tr;
    if (! info.mapped (note))
        return juce::MidiMessage::getMidiNoteName (note, true, true, 3) + tr (": 鳴らさない鍵盤", ": unmapped key");
    const auto hz = juce::String (info.hz (note), 2) + " Hz";
    if (info.table.pianoLayout)
    {
        const double c = info.deviation (note);
        return juce::MidiMessage::getMidiNoteName (note, true, true, 3) + ": " + hz + tr ("（", " (") + (c >= 0.0 ? "+" : "")
               + juce::String (c, 1) + tr (" セント）", " cents)");
    }
    return tr ("ノート ", "Note ") + juce::String (note) + ": " + juce::String (info.step (note)) + tr (" 段目（周 ", " step (period ")
           + juce::String (info.period (note)) + tr ("）", ") ") + hz;
}

// 鍵盤の隅に文字を出す（マウスの反対側）
inline void drawReadout (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& text, bool mouseOnRight)
{
    if (text.isEmpty())
        return;
    const juce::Font f { juce::FontOptions (12.0f) };
    const int w = juce::roundToInt (juce::GlyphArrangement::getStringWidth (f, text)) + 14;
    auto box = area.reduced (4).withHeight (18);
    box = mouseOnRight ? box.withWidth (w) : box.withLeft (box.getRight() - w);
    g.setColour (UIColours::background.withAlpha (0.88f));
    g.fillRoundedRectangle (box.toFloat(), 4.0f);
    g.setColour (UIColours::text);
    g.setFont (f);
    g.drawText (text, box, juce::Justification::centred);
}
} // namespace TuningKeys

// 今の鍵盤に、12 平均律からのずれの色と、鍵の高さの文字を足したもの。PC キーボードでも弾ける:
//   下の段 Z S X D C V G B H N J M , L . ; /  上の段 Q 2 W 3 E R 5 T 6 Y 7 U I 9 O 0 P（1 オクターブ上）
// 2 つの段は C〜E の 5 つが同じ音になる。JUCE の割り当ては 1 つの音に 1 つのキーしか持てない
// （下の段の , L . ; / が消える）ので、キーの読み取りは自分で行う（DF-8 の PlayKeyboard と同じ）
class TunedKeyboard final : public juce::MidiKeyboardComponent
{
public:
    TunedKeyboard (juce::MidiKeyboardState& s, Orientation o) : juce::MidiKeyboardComponent (s, o), state (s) { clearKeyMappings(); }

    std::function<bool (juce::juce_wchar)> isKeyDown = [] (juce::juce_wchar c) { return juce::KeyPress ((int) c).isCurrentlyDown(); };  // テストで差し替える

    // Z のキーで鳴る音のオクターブ（ノート = 12 × この値）。鳴らしている音は先に止める
    void setPcOctave (int octave)
    {
        if (octave != pcOctave)
            releaseAllKeys();
        pcOctave = octave;
    }

    bool keyStateChanged (bool) override
    {
        juce::BigInteger wanted;
        for (const auto* row : { &lowerRow(), &upperRow() })
            for (int i = 0; i < row->length(); ++i)
                if (const int note = 12 * pcOctave + i + (row == &upperRow() ? 12 : 0); note < 128 && isKeyDown ((*row)[i]))
                    wanted.setBit (note);
        if (wanted == pcHeld)
            return false;
        const auto before = pcHeld;
        pcHeld = wanted;
        for (int n = 0; n < 128; ++n)
        {
            if (before[n] && ! wanted[n]) state.noteOff (getMidiChannel(), n, 0.0f);
            if (wanted[n] && ! before[n]) state.noteOn (getMidiChannel(), n, 1.0f);
        }
        return true;
    }
    // 弾くキーは受け取ったことにする（DAW のショートカットへ渡さない）
    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key.getModifiers().isAnyModifierKeyDown())
            return false;
        const auto c = juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) key.getKeyCode());
        return lowerRow().containsChar (c) || upperRow().containsChar (c);
    }
    void focusLost (FocusChangeType type) override
    {
        releasePcKeys();
        juce::MidiKeyboardComponent::focusLost (type);
    }

    void setInfo (const TuningKeys::Info& i)
    {
        info = i;
        repaint();
    }
    const TuningKeys::Info& getInfo() const { return info; }

    // PC キーボードとマウスで押している音をすべて離す（オクターブを変える前に。離したときに古い高さの音が残らないように）
    void releaseAllKeys() { focusLost (focusChangedDirectly); }

    // 隅に出す文字（音律が 12 平均律のときは出さない）。マウスを乗せた鍵、なければ押している鍵
    juce::String readoutText() const
    {
        if (! info.active())
            return {};
        if (hoverNote >= 0)
            return TuningKeys::describe (info, hoverNote);
        for (int n = 0; n < 128; ++n)
            if (state.isNoteOnForChannels (0xffff, n))
                return TuningKeys::describe (info, n);
        return {};
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        juce::MidiKeyboardComponent::mouseMove (e);
        updateHover (e.position);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        juce::MidiKeyboardComponent::mouseDrag (e);
        updateHover (e.position);
    }
    void mouseExit (const juce::MouseEvent& e) override
    {
        juce::MidiKeyboardComponent::mouseExit (e);
        hoverNote = -1;
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        juce::MidiKeyboardComponent::paint (g);
        TuningKeys::drawReadout (g, getLocalBounds(), readoutText(), getMouseXYRelative().x > getWidth() / 2);
    }

protected:
    void drawWhiteNote (int note, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour line, juce::Colour text) override
    {
        juce::MidiKeyboardComponent::drawWhiteNote (note, g, area, isDown, isOver, line, text);
        tint (note, g, area);
    }
    void drawBlackNote (int note, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour fill) override
    {
        juce::MidiKeyboardComponent::drawBlackNote (note, g, area, isDown, isOver, fill);
        tint (note, g, area);
    }

private:
    static const juce::String& lowerRow() { static const juce::String s ("zsxdcvgbhnjm,l.;/"); return s; }
    static const juce::String& upperRow() { static const juce::String s ("q2w3er5t6y7ui9o0p"); return s; }
    void releasePcKeys()
    {
        const auto before = pcHeld;
        pcHeld.clear();
        for (int n = 0; n < 128; ++n)
            if (before[n])
                state.noteOff (getMidiChannel(), n, 0.0f);
    }

    void tint (int note, juce::Graphics& g, juce::Rectangle<float> area) const
    {
        if (! info.active())
            return;
        if (! info.mapped (note))
        {
            g.setColour (juce::Colours::black.withAlpha (0.55f));  // 鳴らさない鍵盤は暗く
            g.fillRect (area);
            return;
        }
        g.setColour (TuningKeys::deviationTint (info.deviation (note)));
        g.fillRect (area.withTrimmedTop (area.getHeight() * 0.45f));  // 鍵の下半分
    }
    void updateHover (juce::Point<float> pos)
    {
        const int n = getNoteAndVelocityAtPosition (pos).note;
        if (n != hoverNote)
        {
            hoverNote = n;
            repaint();
        }
    }

    juce::MidiKeyboardState& state;
    juce::BigInteger pcHeld;  // PC キーボードで押している音
    int pcOctave = 5;
    TuningKeys::Info info;
    int hoverNote = -1;
};

// 12 音でない音律の鍵盤: 同じ形の鍵を 1 列に並べ、音階の 1 周の始まりの鍵に色と区切り線。左右はホイールか端の矢印で動かす
class UniformKeyboard final : public juce::Component,
                              private juce::Timer
{
public:
    explicit UniformKeyboard (juce::MidiKeyboardState& s) : state (s) { startTimerHz (30); }

    static constexpr float kKeyW = 14.0f, kArrowW = 14.0f;

    void setInfo (const TuningKeys::Info& i)
    {
        info = i;
        repaint();
    }
    void setLowestKey (int k)
    {
        lowest = juce::jlimit (0, juce::jmax (0, 128 - visibleKeys()), k);
        repaint();
    }
    int getLowestKey() const { return lowest; }
    // 基準の鍵盤（音階の 0 段目）が真ん中あたりに来るようにする
    void centreOn (int note) { setLowestKey (note - visibleKeys() / 2); }
    int visibleKeys() const { return juce::jmax (1, (int) ((getWidth() - 2.0f * kArrowW) / kKeyW)); }

    juce::Rectangle<float> keyArea (int note) const
    {
        return { kArrowW + (float) (note - lowest) * kKeyW, 0.0f, kKeyW, (float) getHeight() };
    }
    int noteAt (juce::Point<float> p) const
    {
        if (p.x < kArrowW || p.x >= (float) getWidth() - kArrowW)
            return -1;
        const int n = lowest + (int) ((p.x - kArrowW) / kKeyW);
        return n >= 0 && n < 128 && n < lowest + visibleKeys() ? n : -1;
    }
    juce::String readoutText() const
    {
        if (hoverNote >= 0)
            return TuningKeys::describe (info, hoverNote);
        for (int n = 0; n < 128; ++n)
            if (state.isNoteOnForChannels (0xffff, n))
                return TuningKeys::describe (info, n);
        return {};
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (UIColours::background);
        const int last = juce::jmin (127, lowest + visibleKeys() - 1);
        for (int n = lowest; n <= last; ++n)
        {
            const auto r = keyArea (n).reduced (0.5f, 0.0f);
            const bool start = info.mapped (n) && info.step (n) == 0;
            juce::Colour c = ! info.mapped (n) ? juce::Colour (0xff3a3d44) : start ? UIColours::carrier.interpolatedWith (juce::Colours::white, 0.55f)
                                                                                    : juce::Colour (0xffe9e9ec);
            if (state.isNoteOnForChannels (0xffff, n))
                c = UIColours::carrier;
            else if (n == hoverNote)
                c = c.interpolatedWith (UIColours::carrier, 0.3f);
            g.setColour (c);
            g.fillRect (r);
            g.setColour (juce::Colour (0xff70737a));
            g.drawVerticalLine ((int) r.getX(), r.getY(), r.getBottom());
            if (start)  // 1 周の始まり: 太い区切りと周の番号
            {
                g.setColour (UIColours::background);
                g.fillRect (r.withWidth (2.0f));
                g.setColour (UIColours::background.withAlpha (0.8f));
                g.setFont (juce::FontOptions (10.0f));
                g.drawText (juce::String (info.period (n)), r.withTrimmedTop (r.getHeight() - 14.0f), juce::Justification::centred);
            }
        }
        // 端の矢印
        g.setColour (UIColours::panel);
        g.fillRect (0.0f, 0.0f, kArrowW, (float) getHeight());
        g.fillRect ((float) getWidth() - kArrowW, 0.0f, kArrowW, (float) getHeight());
        g.setColour (UIColours::textDim);
        juce::Path left, right;
        const float cy = (float) getHeight() * 0.5f;
        left.addTriangle (kArrowW - 4.0f, cy - 6.0f, kArrowW - 4.0f, cy + 6.0f, 4.0f, cy);
        right.addTriangle ((float) getWidth() - kArrowW + 4.0f, cy - 6.0f, (float) getWidth() - kArrowW + 4.0f, cy + 6.0f, (float) getWidth() - 4.0f, cy);
        g.fillPath (left);
        g.fillPath (right);
        TuningKeys::drawReadout (g, getLocalBounds().withTrimmedLeft ((int) kArrowW).withTrimmedRight ((int) kArrowW), readoutText(),
                                 getMouseXYRelative().x > getWidth() / 2);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.position.x < kArrowW)
            return setLowestKey (lowest - juce::jmax (1, info.table.steps));
        if (e.position.x >= (float) getWidth() - kArrowW)
            return setLowestKey (lowest + juce::jmax (1, info.table.steps));
        press (noteAt (e.position), e.position.y);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const int n = noteAt (e.position);
        if (n != downNote)
        {
            release();
            press (n, e.position.y);
        }
        hover (n);
    }
    void mouseUp (const juce::MouseEvent&) override { release(); }
    void mouseMove (const juce::MouseEvent& e) override { hover (noteAt (e.position)); }
    void mouseExit (const juce::MouseEvent&) override { hover (-1); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        const float d = std::abs (w.deltaX) > std::abs (w.deltaY) ? -w.deltaX : w.deltaY;
        setLowestKey (lowest + (d > 0.0f ? -2 : 2));
    }

    int getDownNote() const { return downNote; }

    // 鍵を押す・離す（マウスの処理と確認用ツールから）
    void press (int n, float y)
    {
        if (n < 0)
            return;
        downNote = n;
        // 鍵の上の方ほど弱く（今の鍵盤と同じ考え方）
        state.noteOn (1, n, juce::jlimit (0.1f, 1.0f, y / juce::jmax (1.0f, (float) getHeight())));
        repaint();
    }
    void release()
    {
        if (downNote >= 0)
            state.noteOff (1, downNote, 0.0f);
        downNote = -1;
        repaint();
    }

private:
    void hover (int n)
    {
        if (n != hoverNote)
        {
            hoverNote = n;
            repaint();
        }
    }
    void timerCallback() override
    {
        // 押している鍵（PC キーボード・MIDI）の表示を追う
        std::bitset<128> now;
        for (int n = 0; n < 128; ++n)
            now[(size_t) n] = state.isNoteOnForChannels (0xffff, n);
        if (now != shownDown)
        {
            shownDown = now;
            repaint();
        }
    }

    juce::MidiKeyboardState& state;
    TuningKeys::Info info;
    int lowest = 36, hoverNote = -1, downNote = -1;
    std::bitset<128> shownDown;
};
