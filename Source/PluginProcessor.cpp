#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

namespace
{
juce::String opId (int op, const char* name) { return "op" + juce::String (op + 1) + "_" + name; }
} // namespace

AnalogFMProcessor::AnalogFMProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    auto get = [this] (const juce::String& id) { return apvts.getRawParameterValue (id); };

    for (int i = 0; i < 6; ++i)
    {
        auto& r = opRaw[(size_t) i];
        r.coarse  = get (opId (i, "coarse"));
        r.fine    = get (opId (i, "fine"));
        r.detune  = get (opId (i, "detune"));
        r.level   = get (opId (i, "level"));
        r.velSens = get (opId (i, "velSens"));
        r.attack  = get (opId (i, "attack"));
        r.decay   = get (opId (i, "decay"));
        r.sustain = get (opId (i, "sustain"));
        r.release = get (opId (i, "release"));
        r.shape   = get (opId (i, "shape"));
        r.drive   = get (opId (i, "drive"));
    }
    algorithmRaw = get ("algorithm");
    feedbackRaw  = get ("feedback");
    fmModeRaw    = get ("fmMode");
    driftRaw     = get ("drift");
    gainRaw      = get ("masterGain");
    pitchEnvAmtRaw   = get ("pitchEnvAmt");
    pitchEnvDecayRaw = get ("pitchEnvDecay");

    for (int i = 0; i < 16; ++i)
        synth.addVoice (new FMVoice (voiceParams, i));
    synth.addSound (new FMSound());
}

juce::AudioProcessorValueTreeState::ParameterLayout AnalogFMProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto makeFloat = [] (const String& id, const String& name, NormalisableRange<float> range, float def, const char* label = "")
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, range, def,
                                                      AudioParameterFloatAttributes().withLabel (label));
    };
    auto makeInt = [] (const String& id, const String& name, int lo, int hi, int def)
    {
        return std::make_unique<AudioParameterInt> (ParameterID { id, 1 }, name, lo, hi, def);
    };

    auto global = std::make_unique<AudioProcessorParameterGroup> ("global", "Global", "|");
    global->addChild (makeFloat ("masterGain", "Master Gain", { -48.0f, 6.0f, 0.1f }, 0.0f, "dB"));
    global->addChild (makeInt ("algorithm", "Algorithm", 1, 32, 1));
    global->addChild (makeInt ("feedback", "Feedback", 0, 7, 0));
    global->addChild (std::make_unique<AudioParameterChoice> (ParameterID { "fmMode", 1 }, "FM Mode",
                                                              StringArray { "Linear TZ", "Linear", "Exponential" }, 0));
    global->addChild (makeFloat ("drift", "Drift", { 0.0f, 1.0f, 0.001f }, 0.3f));
    global->addChild (makeFloat ("pitchEnvAmt", "Pitch Env Amount", { -24.0f, 24.0f, 0.01f }, 0.0f, "st"));
    global->addChild (makeFloat ("pitchEnvDecay", "Pitch Env Decay", { 0.005f, 2.0f, 0.001f, 0.4f }, 0.1f, "s"));
    layout.add (std::move (global));

    for (int i = 0; i < 6; ++i)
    {
        const String prefix = "OP" + String (i + 1) + " ";
        const int defLevel = i == 0 ? 99 : (i == 1 ? 70 : 0);

        auto g = std::make_unique<AudioProcessorParameterGroup> ("op" + String (i + 1), "Operator " + String (i + 1), "|");
        g->addChild (makeInt (opId (i, "coarse"), prefix + "Coarse", 0, 31, 1));
        g->addChild (makeInt (opId (i, "fine"), prefix + "Fine", 0, 99, 0));
        g->addChild (makeInt (opId (i, "detune"), prefix + "Detune", -7, 7, 0));
        g->addChild (makeInt (opId (i, "level"), prefix + "Level", 0, 99, defLevel));
        g->addChild (makeInt (opId (i, "velSens"), prefix + "Vel Sens", 0, 7, 2));
        g->addChild (makeFloat (opId (i, "attack"), prefix + "Attack", { 0.001f, 10.0f, 0.001f, 0.3f }, 0.002f, "s"));
        g->addChild (makeFloat (opId (i, "decay"), prefix + "Decay", { 0.005f, 20.0f, 0.001f, 0.3f }, 1.0f, "s"));
        g->addChild (makeFloat (opId (i, "sustain"), prefix + "Sustain", { 0.0f, 1.0f, 0.001f }, 0.5f));
        g->addChild (makeFloat (opId (i, "release"), prefix + "Release", { 0.005f, 20.0f, 0.001f, 0.3f }, 0.3f, "s"));
        g->addChild (makeFloat (opId (i, "shape"), prefix + "Shape (Sin-Tri)", { 0.0f, 1.0f, 0.001f }, 0.0f));
        g->addChild (makeFloat (opId (i, "drive"), prefix + "Drive", { 0.0f, 1.0f, 0.001f }, 0.0f));
        layout.add (std::move (g));
    }
    return layout;
}

void AnalogFMProcessor::updateVoiceParams()
{
    for (size_t i = 0; i < 6; ++i)
    {
        const auto& r = opRaw[i];
        auto& o = voiceParams.ops[i];
        const auto coarse = (int) r.coarse->load();
        o.ratio       = (coarse == 0 ? 0.5f : (float) coarse) * (1.0f + r.fine->load() / 100.0f);
        o.detuneCents = r.detune->load() * 1.0f; // 1目盛り = 1セント
        o.level       = r.level->load();
        o.velSens     = r.velSens->load();
        o.attack      = r.attack->load();
        o.decay       = r.decay->load();
        o.sustain     = r.sustain->load();
        o.release     = r.release->load();
        o.shape       = r.shape->load();
        o.drive       = r.drive->load();
    }
    voiceParams.algorithm = (int) algorithmRaw->load() - 1;
    voiceParams.feedback  = feedbackRaw->load();
    voiceParams.mode      = (FMMode) (int) fmModeRaw->load();
    voiceParams.drift     = driftRaw->load();
    voiceParams.pitchEnvAmt   = pitchEnvAmtRaw->load();
    voiceParams.pitchEnvDecay = pitchEnvDecayRaw->load();
}

int AnalogFMProcessor::getNumPrograms()
{
    return (int) getPresets().size();
}

const juce::String AnalogFMProcessor::getProgramName (int index)
{
    const auto& presets = getPresets();
    return juce::isPositiveAndBelow (index, (int) presets.size()) ? juce::String (presets[(size_t) index].name) : juce::String();
}

void AnalogFMProcessor::setCurrentProgram (int index)
{
    const auto& presets = getPresets();
    if (! juce::isPositiveAndBelow (index, (int) presets.size()))
        return;

    currentProgram = index;

    auto setValue = [this] (const juce::String& id, float value)
    {
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
    };

    // 既定値に戻し、全オペレーターを無音にしてからプリセットの値を設定
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (rp->getParameterID() != "masterGain")
                rp->setValueNotifyingHost (rp->getDefaultValue());

    for (int i = 0; i < 6; ++i)
        setValue (opId (i, "level"), 0.0f);

    for (const auto& [id, value] : presets[(size_t) index].values)
        setValue (id, (float) value);
}

void AnalogFMProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    maxChunk = juce::jmax (1, samplesPerBlock);
    oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
        (size_t) juce::jmax (1, getTotalNumOutputChannels()), (size_t) kOversamplingOrder,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
    oversampling->initProcessing ((size_t) maxChunk);
    setLatencySamples ((int) std::round (oversampling->getLatencyInSamples()));
    upMidi.ensureSize (4096);

    synth.setCurrentPlaybackSampleRate (sampleRate * (1 << kOversamplingOrder));
    gainSmoothed.reset (sampleRate, 0.02);
    gainSmoothed.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (gainRaw->load()));
}

bool AnalogFMProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void AnalogFMProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    keyboardState.processNextMidiBuffer (midi, 0, buffer.getNumSamples(), true);

    updateVoiceParams();

    // ホストが prepareToPlay より大きいブロックを渡してきても処理できるよう分割する
    juce::dsp::AudioBlock<float> whole (buffer);
    for (int start = 0; start < buffer.getNumSamples(); start += maxChunk)
    {
        const int len = juce::jmin (maxChunk, buffer.getNumSamples() - start);
        auto chunk = whole.getSubBlock ((size_t) start, (size_t) len);
        renderChunk (chunk, midi, start);
    }

    gainSmoothed.setTargetValue (juce::Decibels::decibelsToGain (gainRaw->load()));
    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        const auto g = gainSmoothed.getNextValue();
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            buffer.getWritePointer (ch)[i] *= g;
    }
}

// 2倍のサンプルレートでシンセを鳴らし、フィルターをかけて元のレートに戻す（FMの折り返しノイズ対策）
void AnalogFMProcessor::renderChunk (juce::dsp::AudioBlock<float>& block, const juce::MidiBuffer& midi, int startSample)
{
    constexpr int factor = 1 << kOversamplingOrder;
    const int len = (int) block.getNumSamples();

    upMidi.clear();
    for (const auto meta : midi)
        if (meta.samplePosition >= startSample && meta.samplePosition < startSample + len)
            upMidi.addEvent (meta.data, meta.numBytes, (meta.samplePosition - startSample) * factor);

    auto up = oversampling->processSamplesUp (block); // block は無音。内部バッファを取得するために呼ぶ
    up.clear();

    std::array<float*, 2> ptrs {};
    const auto numCh = juce::jmin ((int) up.getNumChannels(), 2);
    for (int ch = 0; ch < numCh; ++ch)
        ptrs[(size_t) ch] = up.getChannelPointer ((size_t) ch);

    juce::AudioBuffer<float> upBuffer (ptrs.data(), numCh, (int) up.getNumSamples());
    synth.renderNextBlock (upBuffer, upMidi, 0, upBuffer.getNumSamples());

    oversampling->processSamplesDown (block);
}

juce::AudioProcessorEditor* AnalogFMProcessor::createEditor()
{
    return new AnalogFMEditor (*this);
}

void AnalogFMProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void AnalogFMProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            currentProgram = state.getProperty ("program", 0);
            apvts.replaceState (state);
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AnalogFMProcessor();
}
