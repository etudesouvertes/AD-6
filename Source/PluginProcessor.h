#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include "FMVoice.h"

class AnalogFMProcessor final : public juce::AudioProcessor
{
public:
    AnalogFMProcessor();
    ~AnalogFMProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void updateVoiceParams();

    struct OpRaw
    {
        std::atomic<float>* coarse {}; std::atomic<float>* fine {}; std::atomic<float>* detune {};
        std::atomic<float>* level {}; std::atomic<float>* velSens {};
        std::atomic<float>* attack {}; std::atomic<float>* decay {}; std::atomic<float>* sustain {}; std::atomic<float>* release {};
        std::atomic<float>* shape {}; std::atomic<float>* drive {};
    };
    std::array<OpRaw, 6> opRaw {};
    std::atomic<float>* algorithmRaw {};
    std::atomic<float>* feedbackRaw {};
    std::atomic<float>* fmModeRaw {};
    std::atomic<float>* driftRaw {};
    std::atomic<float>* gainRaw {};
    std::atomic<float>* pitchEnvAmtRaw {};
    std::atomic<float>* pitchEnvDecayRaw {};

    void renderChunk (juce::dsp::AudioBlock<float>& block, const juce::MidiBuffer& midi, int startSample);

    static constexpr int kOversamplingOrder = 1; // 2^1 = 2倍
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    juce::MidiBuffer upMidi;
    int maxChunk = 512;
    int currentProgram = 0;

    juce::Synthesiser synth;
    VoiceParams voiceParams;
    juce::SmoothedValue<float> gainSmoothed;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AnalogFMProcessor)
};
