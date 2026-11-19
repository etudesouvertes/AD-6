#pragma once

#include "PluginProcessor.h"
#include "UIComponents.h"
#include <juce_audio_utils/juce_audio_utils.h>

class AnalogFMEditor final : public juce::AudioProcessorEditor,
                             private juce::Timer
{
public:
    explicit AnalogFMEditor (AnalogFMProcessor&);
    ~AnalogFMEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void updateOperatorColours();
    void refreshBankBox();
    void chooseSyxFile();
    void setPage (int page);

    AnalogFMProcessor& processor;
    AnalogFMLookAndFeel lnf;

    juce::ComboBox presetBox, fmModeBox, bankBox;
    juce::TextButton loadButton { "Load .syx" };
    juce::Label statusLabel;
    juce::ToggleButton keySyncButton { "Key Sync" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> fmModeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> keySyncAttachment;
    std::unique_ptr<juce::FileChooser> fileChooser;
    AlgorithmView algorithmView;

    juce::TextButton mainPageButton { "Main" }, scalingPageButton { "Keyboard / Osc" };
    int page = 0;

    std::vector<std::unique_ptr<Knob>> globalKnobs;
    // [ページ][オペレーター] のノブ
    std::array<std::array<std::vector<std::unique_ptr<Knob>>, 6>, 2> opKnobs;
    std::array<juce::Rectangle<int>, 6> opRowBounds;
    juce::Rectangle<int> globalPanel, algPanel;
    std::uint8_t shownCarrierMask = 0;
    int shownProgram = -1, shownBankVersion = -1, shownBankVoice = -2;

    juce::MidiKeyboardComponent keyboard;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AnalogFMEditor)
};
