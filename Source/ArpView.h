#pragma once

#include "PluginProcessor.h"
#include "UIComponents.h"
#include <set>

// Arp ページ: 上の欄に全体の設定（つまみ）、下の欄に 32 拍の並び（VEL・GATE・OCT・STEP の 4 段）。DF-8 の Arp ページを AD-6 の画面に合わせたもの。
//   並びはマウスでなぞって描く（1 回のドラッグが元に戻す 1 回分）。ダブルクリックで初期値。番号をクリックで、そこまでの長さに
class ArpStepGrid final : public juce::Component
{
public:
    explicit ArpStepGrid (DiapasonProcessor& p) : processor (p)
    {
        for (int lane = 0; lane < ArpParam::kLanes; ++lane)
            for (int k = 0; k < ArpParam::kSteps; ++k)
                params[lane][k] = processor.apvts.getParameter (ArpParam::stepId (lane, k));
        lengthParam = processor.apvts.getParameter ("arpLen");
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
    }

    static constexpr int kLabelW = 52, kNumH = 20;

    // 段の場所（この部品の中の座標）
    juce::Rectangle<int> laneArea (int lane) const
    {
        const int x = kLabelW, w = getWidth() - kLabelW;
        switch (lane)
        {
            case ArpParam::velocity: return { x, kNumH + 2, w, 102 };
            case ArpParam::gate:     return { x, kNumH + 111, w, 74 };
            case ArpParam::octave:   return { x, kNumH + 192, w, 50 };
            default:                 return { x, kNumH + 249, w, 26 };
        }
    }
    float stepWidth() const { return (float) (getWidth() - kLabelW) / (float) ArpParam::kSteps; }
    int stepAt (int x) const { return juce::jlimit (0, ArpParam::kSteps - 1, (int) std::floor ((float) (x - kLabelW) / stepWidth())); }
    juce::Rectangle<float> cell (int lane, int k) const
    {
        const auto a = laneArea (lane).toFloat();
        const float w = stepWidth();
        return { a.getX() + w * (float) k, a.getY(), w, a.getHeight() };
    }

    int length() const { return juce::roundToInt (lengthParam->convertFrom0to1 (lengthParam->getValue())); }
    float value (int lane, int k) const { return params[lane][k]->getValue(); }  // 0〜1

    void paint (juce::Graphics& g) override
    {
        using namespace UIColours;
        const int len = length();
        const int playing = processor.arpStepShown.load (std::memory_order_relaxed);
        const float w = stepWidth();
        const float bottom = (float) laneArea (ArpParam::play).getBottom();
        static const char* names[] { "VEL", "GATE", "OCT", "STEP" };

        // 段の地と名前。長さより後ろの拍は暗く
        for (int lane = 0; lane < ArpParam::kLanes; ++lane)
        {
            const auto a = laneArea (lane);
            g.setColour (background);
            g.fillRect (a);
            g.setColour (textDim);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (names[lane], 0, a.getY(), kLabelW - 8, a.getHeight(), juce::Justification::centredRight);
        }
        // 今の拍
        if (juce::isPositiveAndBelow (playing, ArpParam::kSteps))
        {
            g.setColour (carrier.withAlpha (0.16f));
            g.fillRect (juce::Rectangle<float> ((float) kLabelW + w * (float) playing, (float) kNumH, w, bottom - (float) kNumH));
        }

        // 拍の番号
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        for (int k = 0; k < ArpParam::kSteps; ++k)
        {
            g.setColour (k == playing ? carrier : k < len ? text : textDim.withAlpha (0.5f));
            g.drawText (juce::String (k + 1), juce::Rectangle<float> ((float) kLabelW + w * (float) k, 0.0f, w, (float) kNumH), juce::Justification::centred);
        }

        for (int k = 0; k < ArpParam::kSteps; ++k)
        {
            const bool play = value (ArpParam::play, k) > 0.5f;
            const float alpha = k < len ? 1.0f : 0.25f;
            const auto ink = (play ? modulator : textDim.withAlpha (0.45f)).withMultipliedAlpha (alpha);

            // VEL: 下からの棒
            {
                const auto c = cell (ArpParam::velocity, k).reduced (4.0f, 3.0f);
                g.setColour (ink);
                g.fillRect (c.withTop (c.getBottom() - juce::jmax (1.5f, c.getHeight() * value (ArpParam::velocity, k))));
            }
            // GATE: 下からの棒。いちばん上（Tie）は橙で、次の拍までつなぐ
            {
                const auto c = cell (ArpParam::gate, k).reduced (4.0f, 3.0f);
                const bool tie = isTie (k);
                g.setColour (tie && play ? carrier.withMultipliedAlpha (alpha) : ink);
                auto bar = c.withTop (c.getBottom() - juce::jmax (1.5f, c.getHeight() * value (ArpParam::gate, k)));
                if (tie && k + 1 < ArpParam::kSteps)
                    bar = bar.withRight (bar.getRight() + 8.0f);  // 次の拍へ伸ばす
                g.fillRect (bar);
            }
            // OCT: 真ん中（0）から上下に
            {
                const auto c = cell (ArpParam::octave, k).reduced (4.0f, 3.0f);
                const int oct = juce::roundToInt (params[ArpParam::octave][k]->convertFrom0to1 (value (ArpParam::octave, k)));
                const float mid = c.getCentreY(), unit = c.getHeight() / 4.0f;
                g.setColour (track);
                g.fillRect (c.getX(), mid - 0.5f, c.getWidth(), 1.0f);
                if (oct != 0)
                {
                    g.setColour (ink);
                    const float y = mid - unit * (float) oct;
                    g.fillRect (juce::Rectangle<float> (c.getX(), juce::jmin (y, mid), c.getWidth(), std::abs (y - mid)));
                }
            }
            // STEP: 鳴らす = 塗った四角、休み = 枠だけ
            {
                const auto c = cell (ArpParam::play, k).reduced (6.0f, 5.0f);
                g.setColour ((play ? modulator : textDim).withMultipliedAlpha (alpha));
                if (play)
                    g.fillRoundedRectangle (c, 2.5f);
                else
                    g.drawRoundedRectangle (c.reduced (0.5f), 2.5f, 1.0f);
            }
        }

        // 4 拍ごとの区切りと段の枠
        for (int lane = 0; lane < ArpParam::kLanes; ++lane)
        {
            const auto a = laneArea (lane).toFloat();
            for (int k = 4; k < ArpParam::kSteps; k += 4)
            {
                g.setColour (k % 16 == 0 ? textDim.withAlpha (0.7f) : track);
                g.fillRect ((float) kLabelW + w * (float) k - 0.5f, a.getY(), 1.0f, a.getHeight());
            }
            g.setColour (panelEdge);
            g.drawRect (a, 1.0f);
        }
        // 長さの終わり
        g.setColour (carrier);
        g.fillRect (juce::jmin ((float) getWidth() - 2.0f, (float) kLabelW + w * (float) len - 1.0f), (float) kNumH, 2.0f, bottom - (float) kNumH);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto p = e.getPosition();
        dragLane = -1;
        lastStep = -1;
        if (p.x < kLabelW)
            return;
        if (p.y < kNumH)  // 番号: そこまでの長さに
        {
            set (lengthParam, lengthParam->convertTo0to1 ((float) (stepAt (p.x) + 1)));
            return;
        }
        for (int lane = 0; lane < ArpParam::kLanes; ++lane)
            if (laneArea (lane).expanded (0, 3).contains (p))
                dragLane = lane;
        if (dragLane == ArpParam::play)
            paintValue = value (ArpParam::play, stepAt (p.x)) > 0.5f ? 0.0f : 1.0f;  // 最初の拍を反転し、なぞった拍も同じに
        drawAt (p);
    }

    void mouseDrag (const juce::MouseEvent& e) override { drawAt (e.getPosition()); }

    void mouseUp (const juce::MouseEvent&) override
    {
        for (auto* prm : touched)
            prm->endChangeGesture();
        touched.clear();
        dragLane = -1;
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const auto p = e.getPosition();
        if (p.x < kLabelW)
            return;
        for (int lane = 0; lane < ArpParam::kLanes; ++lane)
            if (lane != ArpParam::play && laneArea (lane).expanded (0, 3).contains (p))
                set (params[lane][stepAt (p.x)], params[lane][stepAt (p.x)]->getDefaultValue());
    }

    ~ArpStepGrid() override
    {
        for (auto* prm : touched)  // なぞっている途中で画面が閉じた
            prm->endChangeGesture();
    }

private:
    DiapasonProcessor& processor;
    juce::RangedAudioParameter* params[ArpParam::kLanes][ArpParam::kSteps] {};
    juce::RangedAudioParameter* lengthParam = nullptr;
    std::set<juce::RangedAudioParameter*> touched;  // このドラッグで触った値（離したときにまとめて終える）
    int dragLane = -1, lastStep = -1;
    float lastNorm = 0.0f, paintValue = 1.0f;

    bool isTie (int k) const { return params[ArpParam::gate][k]->convertFrom0to1 (value (ArpParam::gate, k)) * 0.01f >= Arpeggiator::kTie; }

    void set (juce::RangedAudioParameter* prm, float norm)
    {
        norm = prm->convertTo0to1 (prm->convertFrom0to1 (norm));  // 刻みに合わせる
        if (touched.insert (prm).second)
            prm->beginChangeGesture();
        if (std::abs (prm->getValue() - norm) > 1.0e-6f)
            prm->setValueNotifyingHost (norm);
    }

    // 段の中の高さを 0〜1 の値に
    float normAt (int lane, int y) const
    {
        const auto a = laneArea (lane).reduced (0, 3);
        const float n = juce::jlimit (0.0f, 1.0f, 1.0f - (float) (y - a.getY()) / (float) juce::jmax (1, a.getHeight()));
        return lane == ArpParam::gate && n > 0.96f ? 1.0f : n;  // いちばん上は Tie にしやすく
    }

    void drawAt (juce::Point<int> p)
    {
        if (dragLane < 0)
            return;
        const int k = stepAt (p.x);
        const float n = dragLane == ArpParam::play ? paintValue : normAt (dragLane, p.y);
        // 速く動かして飛ばした拍も、間を埋める
        const int from = lastStep < 0 ? k : lastStep;
        const int dir = k >= from ? 1 : -1;
        for (int j = from;; j += dir)
        {
            const float t = k == from ? 1.0f : (float) (j - from) / (float) (k - from);
            set (params[dragLane][j], dragLane == ArpParam::play || lastStep < 0 ? n : lastNorm + (n - lastNorm) * t);
            if (j == k)
                break;
        }
        lastStep = k;
        lastNorm = n;
    }
};

class ArpView final : public juce::Component, private juce::Timer
{
public:
    explicit ArpView (DiapasonProcessor& p) : processor (p), grid (p)
    {
        const std::pair<const char*, const char*> items[] = {
            { "arpOn", "On" }, { "arpMode", "Mode" }, { "arpOct", "Range" }, { "arpRate", "Rate" }, { "arpLatch", "Latch" },
            { "arpLen", "Length" }, { "arpSwing", "Swing" }, { "arpBpm", "Tempo" },
        };
        for (const auto& [id, title] : items)
        {
            auto k = std::make_unique<Knob> (processor.apvts, id, title);
            k->setAccent (UIColours::carrier);
            addAndMakeVisible (*k);
            knobs.push_back (std::move (k));
        }
        resetButton.setWantsKeyboardFocus (false);
        resetButton.onClick = [this] { processor.resetArpSteps(); };
        addAndMakeVisible (resetButton);
        addAndMakeVisible (grid);
        applyLanguage();
    }

    // 説明を今の言語に入れ直す（最初と、切り替えたとき）
    void applyLanguage()
    {
        for (auto& k : knobs)
            k->updateHelp();
        resetButton.setTooltip (Lang::tr ("全部のステップを初期値に戻す（鳴らす、強さは最大、長さは半分、オクターブの上げ下げなし）",
                                          "Set every step back to play, full velocity, half gate, no octave shift"));
        repaint();
    }

    ArpStepGrid& getGrid() { return grid; }              // 確認用ツール向け
    juce::Button& getResetButton() { return resetButton; }  // 確認用ツール向け
    Knob& getTempoKnob() { return *knobs.back(); }       // 確認用ツール向け
    void refreshForTest() { timerCallback(); }

    void visibilityChanged() override
    {
        if (isVisible())
        {
            timerCallback();
            startTimerHz (30);
        }
        else
            stopTimer();
    }

    void paint (juce::Graphics& g) override
    {
        using namespace UIColours;
        g.setColour (panel);
        for (const auto& r : { settingsPanel, stepsPanel })
            g.fillRoundedRectangle (r.toFloat(), 6.0f);
        g.setColour (text);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText ("ARPEGGIATOR", settingsPanel.withTrimmedLeft (14).withHeight (24), juce::Justification::centredLeft);
        g.setColour (textDim);
        g.setFont (juce::FontOptions (12.0f));
        g.drawFittedText (Lang::tr ("段の中をなぞって描く。ダブルクリックで初期値に。\nGATE のいちばん上は Tie（次のステップへつながる）。\n番号をクリックすると、そこまでの長さに。",
                                    "Drag in the lanes to draw; double-click resets a step.\nTop of GATE = Tie (joined to the next step).\nClick a step number to set the length."),
                          hintArea, juce::Justification::centredLeft, 3);
    }

    void resized() override
    {
        auto r = getLocalBounds().withTrimmedBottom (4);
        settingsPanel = r.removeFromTop (101);
        r.removeFromTop (4);
        stepsPanel = r;
        auto row = settingsPanel.withTrimmedTop (24).withTrimmedLeft (10).withHeight (66);
        for (auto& k : knobs)
            k->setBounds (row.removeFromLeft (90).reduced (2, 2));
        resetButton.setBounds (row.removeFromRight (110).withTrimmedRight (10).withSizeKeepingCentre (100, 26));
        hintArea = row.withTrimmedLeft (16).withTrimmedRight (8);
        grid.setBounds (stepsPanel.reduced (12, 6));
    }

private:
    DiapasonProcessor& processor;
    ArpStepGrid grid;
    std::vector<std::unique_ptr<Knob>> knobs;
    juce::TextButton resetButton { "Reset Steps" };
    juce::Rectangle<int> settingsPanel, stepsPanel, hintArea;
    std::vector<float> shown;  // 前に描いたときの値（変わったときだけ描き直す）
    int shownHostTempo = -1;

    void timerCallback() override
    {
        std::vector<float> now;
        now.reserve (ArpParam::kLanes * ArpParam::kSteps + 2);
        for (int lane = 0; lane < ArpParam::kLanes; ++lane)
            for (int k = 0; k < ArpParam::kSteps; ++k)
                now.push_back (grid.value (lane, k));
        now.push_back ((float) grid.length());
        now.push_back ((float) processor.arpStepShown.load (std::memory_order_relaxed));
        if (now != shown)
        {
            shown = std::move (now);
            grid.repaint();
        }
        // DAW のテンポがあるときは、Tempo のつまみは使わない（DAW に合わせる）
        if (const int host = processor.hasHostTempo() ? 1 : 0; host != shownHostTempo)
        {
            shownHostTempo = host;
            auto& tempo = *knobs.back();
            tempo.setDisplay (host != 0 ? "Tempo (DAW)" : "", nullptr, nullptr);
            tempo.setEnabled (host == 0);
            tempo.setAlpha (host != 0 ? 0.35f : 1.0f);
        }
    }
};
