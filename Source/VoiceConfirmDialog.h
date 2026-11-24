#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "UIComponents.h"
#include "Lang.h"

// 編集中の音色を手放す前の確認（エディター全体に重ねて表示）。保存してから進む / 破棄して進む / キャンセル
class VoiceConfirmDialog final : public juce::Component
{
public:
    std::function<void()> onSave, onDiscard, onCancel;

    VoiceConfirmDialog()
    {
        for (auto* b : { &saveButton, &discardButton, &cancelButton })
        {
            b->setColour (juce::TextButton::buttonColourId, UIColours::background);
            b->setColour (juce::TextButton::textColourOffId, UIColours::text);
            b->setWantsKeyboardFocus (false);
            addAndMakeVisible (*b);
        }
        saveButton.onClick = [this] { finish (onSave); };
        discardButton.onClick = [this] { finish (onDiscard); };
        cancelButton.onClick = [this] { cancel(); };
        applyLanguage();
    }

    void applyLanguage()
    {
        cancelButton.setButtonText (Lang::tr ("キャンセル", "Cancel"));
        text = message();
        repaint();
    }

    // saveText / discardText = ボタンの文言（「保存してから開く」など）
    void open (const juce::String& name, const juce::String& saveText, const juce::String& discardText)
    {
        voiceName = name;
        text = message();
        saveButton.setButtonText (saveText);
        discardButton.setButtonText (discardText);
        setVisible (true);
        toFront (false);
        repaint();
    }

    void cancel() { finish (onCancel); }

    // テスト用
    void pressSave()    { saveButton.onClick(); }
    void pressDiscard() { discardButton.onClick(); }

    void paint (juce::Graphics& g) override
    {
        using namespace UIColours;
        g.fillAll (juce::Colours::black.withAlpha (0.55f));
        const auto box = boxBounds().toFloat();
        g.setColour (panel);
        g.fillRoundedRectangle (box, 8.0f);
        g.setColour (panelEdge);
        g.drawRoundedRectangle (box.reduced (0.5f), 8.0f, 1.0f);
        g.setColour (UIColours::text);
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (text, box.reduced (16.0f, 0.0f).removeFromTop (52.0f), juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto r = boxBounds().reduced (16, 0);
        r.removeFromTop (52);
        auto row = r.removeFromTop (28);
        cancelButton.setBounds (row.removeFromRight (100));
        row.removeFromRight (8);
        discardButton.setBounds (row.removeFromRight (150));
        row.removeFromRight (8);
        saveButton.setBounds (row.removeFromRight (150));
    }

    void mouseDown (const juce::MouseEvent&) override {}  // 後ろの操作を止める

private:
    juce::String text, voiceName;
    juce::TextButton saveButton, discardButton, cancelButton;

    juce::String message() const
    {
        return Lang::isJapanese() ? juce::String::fromUTF8 ("編集中の音色「") + voiceName + juce::String::fromUTF8 ("」は保存されていません")
                                  : "The voice \"" + voiceName + "\" has unsaved changes";
    }

    juce::Rectangle<int> boxBounds() const
    {
        return getLocalBounds().withSizeKeepingCentre (juce::jmin (460, getWidth() - 32), 108);
    }

    void finish (const std::function<void()>& f)
    {
        setVisible (false);
        if (f)
            f();
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoiceConfirmDialog)
};
