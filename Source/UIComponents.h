#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "Algorithms.h"
#include "DX7Envelope.h"

namespace UIColours
{
inline const juce::Colour background { 0xff1b1d22 };
inline const juce::Colour panel      { 0xff24272e };
inline const juce::Colour panelEdge  { 0xff33373f };
inline const juce::Colour text       { 0xffd8dade };
inline const juce::Colour textDim    { 0xff8a8f99 };
inline const juce::Colour carrier    { 0xffe8a33c }; // キャリア（音が出るオペレーター）
inline const juce::Colour modulator  { 0xff4fb3bf }; // モジュレーター
inline const juce::Colour track      { 0xff3a3e47 };
inline const juce::Colour pitchEg    { 0xffb48ead }; // ピッチエンベロープ
} // namespace UIColours

//==============================================================================
class AnalogFMLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    AnalogFMLookAndFeel()
    {
        using namespace UIColours;
        setColour (juce::Slider::textBoxTextColourId, text);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::rotarySliderFillColourId, modulator);
        setColour (juce::Label::textColourId, text);
        setColour (juce::ComboBox::backgroundColourId, panelEdge);
        setColour (juce::ComboBox::outlineColourId, panelEdge);
        setColour (juce::ComboBox::textColourId, text);
        setColour (juce::ComboBox::arrowColourId, textDim);
        setColour (juce::PopupMenu::backgroundColourId, panel);
        setColour (juce::PopupMenu::textColourId, text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, panelEdge);
        setColour (juce::TextEditor::backgroundColourId, panelEdge);
        setColour (juce::TextEditor::textColourId, text);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (3.0f);
        const auto radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();
        const auto lineW = juce::jmax (2.0f, radius * 0.18f);
        const auto arcR = radius - lineW * 0.5f;
        const auto angle = startAngle + pos * (endAngle - startAngle);

        juce::Path bg;
        bg.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
        g.setColour (UIColours::track);
        g.strokePath (bg, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // 範囲が0をまたぐ（Detuneなど）場合は中央から描く
        const auto& range = s.getRange();
        float fromAngle = startAngle;
        if (range.getStart() < 0.0 && range.getEnd() > 0.0)
            fromAngle = startAngle + (float) s.valueToProportionOfLength (0.0) * (endAngle - startAngle);

        juce::Path arc;
        arc.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, juce::jmin (fromAngle, angle), juce::jmax (fromAngle, angle), true);
        g.setColour (s.findColour (juce::Slider::rotarySliderFillColourId));
        g.strokePath (arc, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const auto tip = centre.getPointOnCircumference (arcR - lineW * 1.2f, angle);
        g.setColour (UIColours::text);
        g.drawLine ({ centre.getPointOnCircumference (arcR * 0.25f, angle), tip }, 2.0f);
    }

    juce::Font getLabelFont (juce::Label&) override { return juce::FontOptions (12.0f); }
};

//==============================================================================
// 名前ラベル＋ノブ＋値表示
class Knob final : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& title)
    {
        slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 14);
        slider.setPopupDisplayEnabled (false, false, nullptr);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, paramId, slider);

        label.setText (title, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setColour (juce::Label::textColourId, UIColours::textDim);
        label.setFont (juce::FontOptions (11.0f));

        addAndMakeVisible (slider);
        addAndMakeVisible (label);
    }

    void setAccent (juce::Colour c) { slider.setColour (juce::Slider::rotarySliderFillColourId, c); }

    void resized() override
    {
        auto r = getLocalBounds();
        label.setBounds (r.removeFromTop (14));
        slider.setBounds (r);
    }

    juce::Slider slider;

private:
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

//==============================================================================
// 選択中のアルゴリズムの結線図
// オペレーターの箱をクリックすると onToggle(オペレーター番号0〜5) を呼ぶ
class AlgorithmView final : public juce::Component
{
public:
    std::function<void (int)> onToggle;

    void setAlgorithm (int index)
    {
        if (index != algorithm)
        {
            algorithm = index;
            repaint();
        }
    }

    void setEnabledMask (std::uint8_t mask)
    {
        if (mask != enabledMask)
        {
            enabledMask = mask;
            repaint();
        }
    }

    void setDigitalMask (std::uint8_t mask)
    {
        if (mask != digitalMask)
        {
            digitalMask = mask;
            repaint();
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        for (int i = 0; i < 6; ++i)
            if (rects[(size_t) i].expanded (2.0f).contains (e.position) && onToggle)
                onToggle (i);
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        bool over = false;
        for (auto& r : rects)
            over |= r.expanded (2.0f).contains (e.position);
        setMouseCursor (over ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& alg = AlgorithmTable::get()[(size_t) juce::jlimit (0, 31, algorithm)];
        auto area = getLocalBounds().toFloat().reduced (6.0f);

        g.setColour (UIColours::textDim);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText ("ALG " + juce::String (algorithm + 1), area.removeFromTop (14.0f), juce::Justification::centredLeft);

        // 段（キャリア = 0、その変調元 = 1、…）を求める
        std::array<int, 6> depth {};
        for (int i = 0; i < 6; ++i) // 変調は常に番号の大きい→小さいなので、小さい順に決まる
            for (int dst = 0; dst < i; ++dst)
                if ((alg.modMask[(size_t) dst] >> i) & 1u)
                    depth[(size_t) i] = juce::jmax (depth[(size_t) i], depth[(size_t) dst] + 1);
        const int maxDepth = *std::max_element (depth.begin(), depth.end());

        // 横位置: キャリアは左から順、モジュレーターは最初の変調先の上（重なれば右へずらす）
        std::array<float, 6> col {};
        float nextCarrierCol = 0.0f;
        for (int i = 0; i < 6; ++i)
            if ((alg.carrierMask >> i) & 1u)
                col[(size_t) i] = nextCarrierCol++;
        for (int d = 1; d <= maxDepth; ++d)
        {
            std::vector<int> row;
            for (int i = 0; i < 6; ++i)
                if (depth[(size_t) i] == d)
                {
                    for (int dst = 0; dst < i; ++dst)
                        if ((alg.modMask[(size_t) dst] >> i) & 1u) { col[(size_t) i] = col[(size_t) dst]; break; }
                    row.push_back (i);
                }
            std::sort (row.begin(), row.end(), [&] (int a, int b) { return col[(size_t) a] < col[(size_t) b] || (col[(size_t) a] == col[(size_t) b] && a < b); });
            for (size_t k = 1; k < row.size(); ++k)
                col[(size_t) row[k]] = juce::jmax (col[(size_t) row[k]], col[(size_t) row[k - 1]] + 1.0f);
        }
        const float maxCol = *std::max_element (col.begin(), col.end());

        const float box = juce::jmin (26.0f, area.getHeight() / (float) (maxDepth + 2) - 6.0f);
        const float colW = juce::jmin (box * 1.9f, area.getWidth() / (maxCol + 1.0f));
        const float rowH = (area.getHeight() - box) / (float) (maxDepth + 1);
        const float originX = area.getCentreX() - colW * maxCol * 0.5f;

        for (size_t i = 0; i < 6; ++i)
        {
            const float cx = originX + col[i] * colW;
            const float cy = area.getY() + (float) (maxDepth - depth[i]) * rowH + box * 0.5f;
            rects[i] = juce::Rectangle<float> (box, box).withCentre ({ cx, cy });
        }

        // 結線
        g.setColour (UIColours::textDim);
        for (size_t dst = 0; dst < 6; ++dst)
            for (size_t src = 0; src < 6; ++src)
                if ((alg.modMask[dst] >> src) & 1u)
                    g.drawLine ({ rects[src].getCentreX(), rects[src].getBottom(), rects[dst].getCentreX(), rects[dst].getY() }, 1.5f);

        // 出力ライン
        const float outY = area.getBottom() - 2.0f;
        float minX = 1.0e9f, maxX = -1.0e9f;
        for (size_t i = 0; i < 6; ++i)
            if ((alg.carrierMask >> i) & 1u)
            {
                g.drawLine (rects[i].getCentreX(), rects[i].getBottom(), rects[i].getCentreX(), outY, 1.5f);
                minX = juce::jmin (minX, rects[i].getCentreX());
                maxX = juce::jmax (maxX, rects[i].getCentreX());
            }
        g.drawLine (minX, outY, maxX, outY, 1.5f);

        // フィードバック（元の右側から先の上へ戻る線）
        {
            const auto& s = rects[(size_t) alg.fbSrc];
            const auto& d = rects[(size_t) alg.fbDst];
            const float rx = juce::jmax (s.getRight(), d.getRight()) + box * 0.3f;
            juce::Path p;
            p.startNewSubPath (s.getRight(), s.getCentreY() + box * 0.25f);
            p.lineTo (rx, s.getCentreY() + box * 0.25f);
            p.lineTo (rx, d.getY() - box * 0.25f);
            p.lineTo (d.getCentreX(), d.getY() - box * 0.25f);
            p.lineTo (d.getCentreX(), d.getY());
            g.setColour (UIColours::carrier.withAlpha (0.7f));
            g.strokePath (p, juce::PathStrokeType (1.5f));
        }

        // オペレーターの箱（Off は枠線だけ）
        for (size_t i = 0; i < 6; ++i)
        {
            const bool isCarrier = (alg.carrierMask >> i) & 1u;
            const bool on = (enabledMask >> i) & 1u;
            const auto colour = isCarrier ? UIColours::carrier : UIColours::modulator;
            g.setFont (juce::FontOptions (box * 0.55f, juce::Font::bold));
            if (on)
            {
                g.setColour (colour);
                g.fillRoundedRectangle (rects[i], 4.0f);
                g.setColour (UIColours::background);
            }
            else
            {
                g.setColour (UIColours::panel);
                g.fillRoundedRectangle (rects[i], 4.0f);
                g.setColour (colour.withAlpha (0.6f));
                g.drawRoundedRectangle (rects[i].reduced (0.75f), 4.0f, 1.5f);
                g.setColour (UIColours::textDim);
            }
            g.drawText (juce::String ((int) i + 1), rects[i], juce::Justification::centred);

            // デジタルのオペレーターは右上に小さく「D」
            if ((digitalMask >> i) & 1u)
            {
                g.setFont (juce::FontOptions (box * 0.32f, juce::Font::bold));
                g.drawText ("D", rects[i].withTrimmedLeft (rects[i].getWidth() * 0.55f).withTrimmedBottom (rects[i].getHeight() * 0.5f),
                            juce::Justification::centred);
            }
        }
    }

private:
    int algorithm = -1;
    std::uint8_t enabledMask = 0x3f, digitalMask = 0;
    std::array<juce::Rectangle<float>, 6> rects;  // クリック判定にも使う
};

//==============================================================================
// エンベロープ（R1〜R4 / L1〜L4）の形。実際の音と同じ DX7Envelope を動かして描く。
// 縦軸は dB（0〜-75dB。DX7のレベルとほぼ比例）、横軸は時間の平方根（短いアタックも長い減衰も見えるように）。
// 左が押鍵中（Level 3 に着くまで）、短い保持の区間をはさんで右が離鍵後。
class EnvelopeView final : public juce::Component
{
public:
    EnvelopeView() { setInterceptsMouseClicks (false, false); }

    void setEnvelope (const std::array<int, 4>& r, const std::array<int, 4>& l)
    {
        if (r == rates && l == levels && ! onPts.empty())
            return;
        rates = r;
        levels = l;
        simulate();
        repaint();
    }

    void setAccent (juce::Colour c)
    {
        if (c != accent)
        {
            accent = c;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto area = getLocalBounds().toFloat().reduced (2.0f, 1.0f);
        g.setColour (UIColours::background);
        g.fillRoundedRectangle (area, 4.0f);

        auto labels = area.removeFromTop (12.0f);
        auto r = area.reduced (4.0f, 3.0f);

        constexpr float holdW = 10.0f;
        const double total = std::max (1.0, std::sqrt (onTime) + std::sqrt (offTime)); // 最低でも1秒相当の幅
        const double scale = (r.getWidth() - holdW) / total;
        const float xHold = r.getX() + (float) (std::sqrt (onTime) * scale);
        const float xOff = xHold + holdW;
        auto y = [&] (float db) { return r.getBottom() - (db - kFloorDb) / -kFloorDb * r.getHeight(); };

        juce::Path curve;
        curve.startNewSubPath (r.getX(), y (onPts.front().db));
        for (const auto& p : onPts)
            curve.lineTo (r.getX() + (float) (std::sqrt (p.t) * scale), y (p.db));
        for (const auto& p : offPts)
            curve.lineTo (xOff + (float) (std::sqrt (p.t) * scale), y (p.db));
        const float xEnd = xOff + (float) (std::sqrt (offTime) * scale);

        juce::Path fill (curve);
        fill.lineTo (xEnd, r.getBottom());
        fill.lineTo (r.getX(), r.getBottom());
        fill.closeSubPath();
        g.setColour (accent.withAlpha (0.15f));
        g.fillPath (fill);

        // 離鍵の位置
        g.setColour (UIColours::track);
        g.drawVerticalLine ((int) std::round (xOff), r.getY(), r.getBottom());

        g.setColour (accent);
        g.strokePath (curve, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // 押鍵中・離鍵後の長さ
        g.setColour (UIColours::textDim);
        g.setFont (juce::FontOptions (9.0f));
        g.drawText (formatTime (onTime, onCapped), labels.withRight (xOff).withTrimmedLeft (4.0f), juce::Justification::centredLeft);
        g.drawText (formatTime (offTime, offCapped), labels.withLeft (xOff + 2.0f).withTrimmedRight (2.0f), juce::Justification::centredLeft);
    }

private:
    static constexpr float kFloorDb = -75.0f;
    static constexpr double kSimRate = 1000.0, kMaxSeconds = 30.0;
    struct Point { double t; float db; };

    static juce::String formatTime (double sec, bool capped)
    {
        if (capped)
            return ">" + juce::String ((int) kMaxSeconds) + "s";
        return sec < 1.0 ? juce::String (juce::roundToInt (sec * 1000.0)) + "ms" : juce::String (sec, 1) + "s";
    }

    static float toDb (float amp) { return amp > 0.0f ? juce::jmax (kFloorDb, 20.0f * std::log10 (amp)) : kFloorDb; }

    // 区間を進め、形が変わるところだけ点を残す。経過秒数を返す
    static double run (DX7Envelope& env, std::vector<Point>& pts, bool untilHold, bool& capped)
    {
        const int maxSteps = (int) (kMaxSeconds * kSimRate);
        int n = 0, lastStage = env.getStage();
        float lastDb = pts.back().db;
        auto running = [&] { return untilHold ? env.getStage() < 3 : env.getStage() < 4; };
        while (running() && n < maxSteps)
        {
            const float db = toDb (env.next());
            ++n;
            if (std::abs (db - lastDb) > 0.25f || env.getStage() != lastStage || ! running())
            {
                pts.push_back ({ n / kSimRate, db });
                lastDb = db;
                lastStage = env.getStage();
            }
        }
        capped = running();
        if (capped)
            pts.push_back ({ n / kSimRate, lastDb });
        return n / kSimRate;
    }

    void simulate()
    {
        DX7Envelope env;
        env.setSampleRate (kSimRate);
        env.setParameters (rates, levels, 127 << 5, 0); // 出力レベル99（Level 99 = 0dB）
        onPts.assign (1, { 0.0, kFloorDb });
        env.noteOn();
        onTime = run (env, onPts, true, onCapped);
        offPts.assign (1, { 0.0, onPts.back().db });
        env.noteOff();
        offTime = run (env, offPts, false, offCapped);
    }

    std::array<int, 4> rates {}, levels {};
    std::vector<Point> onPts, offPts;
    double onTime = 0.0, offTime = 0.0;
    bool onCapped = false, offCapped = false;
    juce::Colour accent { UIColours::modulator };
};
