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

    AnalogFMProcessor& processor;
    AnalogFMLookAndFeel lnf;

    juce::ComboBox presetBox;
    juce::ComboBox fmModeBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> fmModeAttachment;
    AlgorithmView algorithmView;

    std::vector<std::unique_ptr<Knob>> globalKnobs;
    std::array<std::vector<std::unique_ptr<Knob>>, 6> opKnobs;
    std::array<juce::Rectangle<int>, 6> opRowBounds;
    juce::Rectangle<int> globalPanel, algPanel;
    std::uint8_t shownCarrierMask = 0;
    int shownProgram = -1;

    juce::MidiKeyboardComponent keyboard;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AnalogFMEditor)
};
