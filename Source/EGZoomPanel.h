#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "ParamDefs.h"
#include "UIComponents.h"
#include "EGEditor.h"
#include "EGOverlayView.h"

// Main ページの EG のグラフをクリックすると開く拡大パネル。
// OP1〜6 とピッチEG を切り替えて、大きなグラフ（ドラッグ編集）とつまみで編集する。EG のコピー＆ペーストつき。
// ALL では OP1〜6 の EG を同じ時間軸に重ねて比べる
class EGZoomPanel final : public juce::Component
{
public:
    static constexpr int kPitch = 6;  // 対象の番号: 0〜5 = OP1〜6、6 = ピッチEG、7 = ALL（重ね表示）
    static constexpr int kAll = 7;

    std::function<void()> onClose;

    explicit EGZoomPanel (juce::AudioProcessorValueTreeState& s) : state (s), overlay (s)
    {
        using namespace OpParam;
        for (int t = 0; t <= kPitch; ++t)
        {
            auto& tg = targets[(size_t) t];
            tg.rateIds = rateIdsFor (t);
            tg.levelIds = levelIdsFor (t);
            tg.editor = std::make_unique<EGEditor> (state, t == kPitch ? juce::String ("PITCH EG") : "OP" + juce::String (t + 1),
                                                    t == kPitch ? EGEditor::Kind::pitch : EGEditor::Kind::amp,
                                                    tg.rateIds, tg.levelIds);
            if (t == kPitch)
                tg.editor->setAccent (UIColours::pitchEg);
            addChildComponent (*tg.editor);

            const char* names[] = { "R1", "R2", "R3", "R4", "L1", "L2", "L3", "L4" };
            for (size_t i = 0; i < 8; ++i)
                addKnob (tg, i < 4 ? tg.rateIds[i] : tg.levelIds[i - 4], names[i]);
            if (t < kPitch)
            {
                addKnob (tg, id (t, level), "Level");
                addKnob (tg, id (t, velSens), "Vel Sens");
                addKnob (tg, id (t, rateScale), "Rate Scl");
            }
            if (t == kPitch)
                for (auto& k : tg.knobs)
                    k->setAccent (UIColours::pitchEg);

            auto& b = selectButtons[(size_t) t];
            b.setButtonText (t == kPitch ? juce::String ("PITCH") : "OP" + juce::String (t + 1));
            styleButton (b);
            b.onClick = [this, t] { setTarget (t); };
            addAndMakeVisible (b);
        }

        {
            auto& b = selectButtons[(size_t) kAll];
            b.setButtonText ("ALL");
            styleButton (b);
            b.onClick = [this] { setTarget (kAll); };
            addAndMakeVisible (b);
        }
        overlay.onSelect = [this] (int op) { setTarget (op); };
        addChildComponent (overlay);

        for (auto* b : { &copyButton, &pasteButton, &closeButton })
        {
            styleButton (*b);
            addAndMakeVisible (*b);
        }
        copyButton.onClick = [this] { copyEnvelope(); };
        pasteButton.onClick = [this] { pasteEnvelope(); };
        closeButton.onClick = [this] { if (onClose) onClose(); };

        applyLanguage();
        setTarget (0);
    }

    void applyLanguage()
    {
        using Lang::tr;
        selectButtons[(size_t) kAll].setTooltip (tr ("OP1〜6 の EG を同じ時間軸に重ねて表示", "Overlay the EGs of OP1–6 on one time axis"));
        copyButton.setTooltip (tr ("表示中の EG（R1〜R4, L1〜L4）をコピー", "Copy the shown EG (R1–R4, L1–L4)"));
        pasteButton.setTooltip (tr ("コピーした EG を表示中の対象に貼り付け（OP どうし、ピッチEG どうしのみ）",
                                    "Paste the copied EG here (operator to operator, pitch EG to pitch EG only)"));
        closeButton.setTooltip (tr ("閉じる（Esc）", "Close (Esc)"));
        for (auto& tg : targets)
            for (auto& k : tg.knobs)
                k->updateHelp();
        repaint();
    }

    int getTarget() const { return target; }

    void setTarget (int t)
    {
        target = juce::jlimit (0, kAll, t);
        for (int i = 0; i <= kPitch; ++i)
        {
            const bool on = i == target;
            auto& tg = targets[(size_t) i];
            tg.editor->setVisible (on);
            for (auto& k : tg.knobs)
                k->setVisible (on);
        }
        for (int i = 0; i <= kAll; ++i)
            selectButtons[(size_t) i].setToggleState (i == target, juce::dontSendNotification);
        overlay.setVisible (target == kAll);
        copyButton.setEnabled (target != kAll);
        refresh();
        updatePasteButton();
        resized();
        repaint();
    }

    // オペレーターの役割（キャリア/モジュレーター）と On/Off を色に反映
    void setOperatorState (std::uint8_t carrierMask, std::uint8_t enabledMask)
    {
        overlay.setOperatorState (carrierMask, enabledMask);
        for (size_t op = 0; op < 6; ++op)
        {
            const bool isCarrier = (carrierMask >> op) & 1u;
            const bool on = (enabledMask >> op) & 1u;
            const auto c = isCarrier ? UIColours::carrier : UIColours::modulator;
            auto& tg = targets[op];
            tg.editor->setAccent (c);
            tg.editor->setAlpha (on ? 1.0f : 0.5f);
            tg.editor->setSubtitle (on ? (isCarrier ? "CARRIER" : "MOD") : "OFF");
            for (auto& k : tg.knobs)
                k->setAccent (c);
        }
    }

    void refresh()
    {
        if (! isVisible())
            return;
        if (target == kAll)
            overlay.refresh();
        else
            targets[(size_t) target].editor->refresh();
    }

    void paint (juce::Graphics& g) override
    {
        using namespace UIColours;
        g.setColour (background);
        g.fillRect (getLocalBounds());
        g.setColour (panel);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
        g.setColour (panelEdge);
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 6.0f, 1.0f);

        g.setColour (text);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText ("EG EDIT", getLocalBounds().reduced (14, 0).removeFromTop (kHeaderH), juce::Justification::centredLeft);

        // つまみの区切りの見出し
        g.setFont (juce::FontOptions (11.0f));
        g.setColour (textDim);
        for (const auto& [r, s] : sectionLabels)
            g.drawText (s, r, juce::Justification::centredLeft);

        // 操作の説明
        if (target != kAll && ! helpBounds.isEmpty())
        {
            using Lang::tr;
            juce::StringArray lines { tr ("グラフの点をドラッグして編集", "Drag the points on the graph to edit"),
                                      tr ("　左右 = Rate（右ほど遅い）、上下 = Level", "  Left/right = Rate (right is slower), up/down = Level"),
                                      tr ("　Shift + ドラッグで細かく", "  Shift + drag for fine control"),
                                      tr ("横軸は時間の平方根、点線より右が離鍵後", "Time axis is square-root; right of the dotted line = after release") };
            if (target == kPitch)
                lines.add (tr ("Level 50 が元の音程", "Level 50 = original pitch"));
            g.setFont (juce::FontOptions (11.0f));
            auto hb = helpBounds;
            for (const auto& line : lines)
                g.drawText (line, hb.removeFromTop (15), juce::Justification::centredLeft);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (10, 0);
        auto header = r.removeFromTop (kHeaderH).reduced (0, 5);
        header.removeFromLeft (80);  // タイトル
        for (auto& b : selectButtons)
        {
            b.setBounds (header.removeFromLeft (58));
            header.removeFromLeft (4);
        }
        closeButton.setBounds (header.removeFromRight (32));
        header.removeFromRight (16);
        pasteButton.setBounds (header.removeFromRight (64));
        header.removeFromRight (4);
        copyButton.setBounds (header.removeFromRight (64));

        r.removeFromBottom (10);
        sectionLabels.clear();
        helpBounds = {};
        if (target == kAll)
        {
            overlay.setBounds (r);
            return;
        }
        auto& tg = targets[(size_t) target];
        auto knobArea = r.removeFromRight (kKnobW * 4 + 16);
        r.removeFromRight (10);
        tg.editor->setBounds (r);

        knobArea.removeFromLeft (16);
        auto row = [&] (const juce::String& title, int first, int count)
        {
            sectionLabels.push_back ({ knobArea.removeFromTop (16).withTrimmedLeft (4), title });
            auto line = knobArea.removeFromTop (kKnobH);
            for (int i = first; i < first + count && i < (int) tg.knobs.size(); ++i)
                tg.knobs[(size_t) i]->setBounds (line.removeFromLeft (kKnobW).reduced (2));
            knobArea.removeFromTop (8);
        };
        row ("RATE", 0, 4);
        row ("LEVEL", 4, 4);
        if (target < kPitch)
            row ("OUTPUT / SCALING", 8, 3);
        helpBounds = knobArea.withTrimmedLeft (4);
    }

private:
    static constexpr int kHeaderH = 36;
    static constexpr int kKnobW = 82, kKnobH = 78;

    struct Target
    {
        std::array<juce::String, 4> rateIds, levelIds;
        std::unique_ptr<EGEditor> editor;
        std::vector<std::unique_ptr<Knob>> knobs;
    };

    // EG のコピー内容（パネルを開き直しても残す）
    struct Clip
    {
        bool valid, pitch;
        std::array<float, 4> rates, levels;
    };
    inline static Clip clip {};  // 全部 0（メンバーごとの初期値を書くと、Mac の Clang が受け付けない）

    juce::AudioProcessorValueTreeState& state;
    std::array<Target, kPitch + 1> targets;
    std::array<juce::TextButton, kAll + 1> selectButtons;
    EGOverlayView overlay;
    juce::Rectangle<int> helpBounds;
    juce::TextButton copyButton { "Copy" }, pasteButton { "Paste" }, closeButton { juce::String::fromUTF8 ("×") };
    std::vector<std::pair<juce::Rectangle<int>, juce::String>> sectionLabels;
    int target = 0;

    static std::array<juce::String, 4> rateIdsFor (int t)
    {
        using namespace OpParam;
        if (t == kPitch)
            return { "peg_r1", "peg_r2", "peg_r3", "peg_r4" };
        return { id (t, r1), id (t, r2), id (t, r3), id (t, r4) };
    }

    static std::array<juce::String, 4> levelIdsFor (int t)
    {
        using namespace OpParam;
        if (t == kPitch)
            return { "peg_l1", "peg_l2", "peg_l3", "peg_l4" };
        return { id (t, l1), id (t, l2), id (t, l3), id (t, l4) };
    }

    void addKnob (Target& tg, const juce::String& paramId, const juce::String& title)
    {
        auto k = std::make_unique<Knob> (state, paramId, title);
        addChildComponent (*k);
        tg.knobs.push_back (std::move (k));
    }

    static void styleButton (juce::TextButton& b)
    {
        b.setClickingTogglesState (false);
        b.setColour (juce::TextButton::buttonColourId, UIColours::background);
        b.setColour (juce::TextButton::buttonOnColourId, UIColours::widgetOn);
        b.setColour (juce::TextButton::textColourOffId, UIColours::textDim);
        b.setColour (juce::TextButton::textColourOnId, UIColours::text);
    }

    void copyEnvelope()
    {
        if (target == kAll)
            return;
        const auto& tg = targets[(size_t) target];
        clip.valid = true;
        clip.pitch = target == kPitch;
        for (size_t i = 0; i < 4; ++i)
        {
            clip.rates[i] = state.getRawParameterValue (tg.rateIds[i])->load();
            clip.levels[i] = state.getRawParameterValue (tg.levelIds[i])->load();
        }
        updatePasteButton();
    }

    void pasteEnvelope()
    {
        if (! canPaste())
            return;
        const auto& tg = targets[(size_t) target];
        auto set = [this] (const juce::String& paramId, float v)
        {
            if (auto* p = state.getParameter (paramId))
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost (p->convertTo0to1 (v));
                p->endChangeGesture();
            }
        };
        for (size_t i = 0; i < 4; ++i)
        {
            set (tg.rateIds[i], clip.rates[i]);
            set (tg.levelIds[i], clip.levels[i]);
        }
        tg.editor->refresh();
    }

    bool canPaste() const { return target != kAll && clip.valid && clip.pitch == (target == kPitch); }

    void updatePasteButton()
    {
        pasteButton.setEnabled (canPaste());
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EGZoomPanel)
};
