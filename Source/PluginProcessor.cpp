#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

namespace
{
// ---- 内蔵プリセット（ADSR表記）→ DX7エンベロープへの変換 ----
// DX7 EG の1サンプルあたりの変化量（44.1kHz, レベル単位: 256 = 6.02dB）
double dx7Inc (int rate)
{
    const int q = (rate * 41) >> 6;
    return (4 + (q & 3)) * std::exp2 (2 + (q >> 2)) / 65536.0;
}

// 60dB下がるのにかかる時間に最も近いレート
int rateForFall (double seconds)
{
    int best = 0;
    double bestErr = 1.0e9;
    for (int r = 0; r <= 99; ++r)
    {
        const double t = 2551.0 / (dx7Inc (r) * 44100.0);
        const double err = std::abs (std::log (t / std::max (1.0e-4, seconds)));
        if (err < bestErr) { bestErr = err; best = r; }
    }
    return best;
}

// 無音から最大まで上がる時間に最も近いレート（DX7の上昇カーブ）
int rateForAttack (double seconds)
{
    int best = 0;
    double bestErr = 1.0e9;
    for (int r = 0; r <= 99; ++r)
    {
        double t = 0.0;
        for (double lv = 1716.0; lv < 3840.0;)
        {
            const double factor = std::max (1.0, std::floor (17.0 - lv / 256.0));
            const double bandEnd = std::min (3840.0, (std::floor (lv / 256.0) + 1.0) * 256.0);
            t += (bandEnd - lv) / (factor * dx7Inc (r) * 44100.0);
            lv = bandEnd;
        }
        const double err = std::abs (std::log (t / std::max (1.0e-4, seconds)));
        if (err < bestErr) { bestErr = err; best = r; }
    }
    return best;
}

// 振幅(0〜1) → EGレベル(0〜99)。1目盛り0.75dB
int levelForAmplitude (double a)
{
    if (a <= 0.001)
        return 0;
    return juce::jlimit (0, 99, juce::roundToInt (99.0 + 20.0 * std::log10 (a) / 0.75));
}
} // namespace

//==============================================================================
AnalogFMProcessor::AnalogFMProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    for (int op = 0; op < 6; ++op)
        for (int p = 0; p < OpParam::count; ++p)
            opRaw[(size_t) op][(size_t) p] = apvts.getRawParameterValue (OpParam::id (op, (OpParam::Index) p));

    algorithmRaw     = apvts.getRawParameterValue ("algorithm");
    feedbackRaw      = apvts.getRawParameterValue ("feedback");
    fmModeRaw        = apvts.getRawParameterValue ("fmMode");
    driftRaw         = apvts.getRawParameterValue ("drift");
    gainRaw          = apvts.getRawParameterValue ("masterGain");
    pitchEnvAmtRaw   = apvts.getRawParameterValue ("pitchEnvAmt");
    pitchEnvDecayRaw = apvts.getRawParameterValue ("pitchEnvDecay");
    transposeRaw     = apvts.getRawParameterValue ("transpose");
    keySyncRaw       = apvts.getRawParameterValue ("keySync");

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
    global->addChild (makeInt ("transpose", "Transpose", -24, 24, 0));
    global->addChild (std::make_unique<AudioParameterBool> (ParameterID { "keySync", 1 }, "Osc Key Sync", true));
    layout.add (std::move (global));

    for (int op = 0; op < 6; ++op)
    {
        const String prefix = "OP" + String (op + 1) + " ";
        auto g = std::make_unique<AudioProcessorParameterGroup> ("op" + String (op + 1), "Operator " + String (op + 1), "|");

        for (int p = 0; p < OpParam::count; ++p)
        {
            const auto& d = OpParam::defs[(size_t) p];
            const auto id = OpParam::id (op, (OpParam::Index) p);
            float def = d.def;
            if (p == OpParam::level && op == 0)
                def = 99.0f;

            switch (d.kind)
            {
                case OpParam::Kind::Int:
                    if (p == OpParam::breakPoint)
                    {
                        // ブレークポイントは音名で表示（0 = A-1、39 = C3）
                        g->addChild (std::make_unique<AudioParameterInt> (
                            ParameterID { id, 1 }, prefix + d.name, (int) d.min, (int) d.max, (int) def,
                            AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int)
                                { return MidiMessage::getMidiNoteName (v + 21, true, true, 3); })));
                    }
                    else
                    {
                        g->addChild (makeInt (id, prefix + d.name, (int) d.min, (int) d.max, (int) def));
                    }
                    break;
                case OpParam::Kind::Float:
                    g->addChild (makeFloat (id, prefix + d.name, { d.min, d.max, 0.001f }, def));
                    break;
                case OpParam::Kind::Choice:
                    g->addChild (std::make_unique<AudioParameterChoice> (
                        ParameterID { id, 1 }, prefix + d.name, StringArray::fromTokens (d.choices, "|", ""), (int) def));
                    break;
            }
        }
        layout.add (std::move (g));
    }
    return layout;
}

void AnalogFMProcessor::updateVoiceParams()
{
    using namespace OpParam;
    for (size_t op = 0; op < 6; ++op)
    {
        const auto& r = opRaw[op];
        auto get = [&r] (Index i) { return (int) std::lround (r[(size_t) i]->load()); };
        auto& o = voiceParams.ops[op];

        o.fixed      = get (mode) == 1;
        o.coarse     = get (coarse);
        o.fine       = get (fine);
        o.detune     = get (detune);
        o.level      = get (level);
        o.velSens    = get (velSens);
        o.rates      = { get (r1), get (r2), get (r3), get (r4) };
        o.levels     = { get (l1), get (l2), get (l3), get (l4) };
        o.rateScale  = get (rateScale);
        o.breakPoint = get (breakPoint);
        o.leftDepth  = get (leftDepth);
        o.rightDepth = get (rightDepth);
        o.leftCurve  = get (leftCurve);
        o.rightCurve = get (rightCurve);
        o.shape      = r[shape]->load();
        o.drive      = r[drive]->load();
    }
    voiceParams.algorithm     = (int) std::lround (algorithmRaw->load()) - 1;
    voiceParams.feedback      = (int) std::lround (feedbackRaw->load());
    voiceParams.mode          = (FMMode) (int) fmModeRaw->load();
    voiceParams.drift         = driftRaw->load();
    voiceParams.pitchEnvAmt   = pitchEnvAmtRaw->load();
    voiceParams.pitchEnvDecay = pitchEnvDecayRaw->load();
    voiceParams.transpose     = (int) std::lround (transposeRaw->load());
    voiceParams.keySync       = keySyncRaw->load() > 0.5f;
}

//==============================================================================
void AnalogFMProcessor::setParam (const juce::String& id, float value)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void AnalogFMProcessor::resetToDefaults()
{
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (rp->getParameterID() != "masterGain")
                rp->setValueNotifyingHost (rp->getDefaultValue());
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

    // 既定値に戻し、全オペレーターを無音にしてからプリセットの値を設定
    resetToDefaults();
    for (int op = 0; op < 6; ++op)
        setParam (OpParam::id (op, OpParam::level), 0.0f);

    // attack/decay/sustain/release はオペレーターごとに集めてDX7のEGへ変換する
    struct Adsr { double a = 0.002, d = 1.0, s = 0.5, r = 0.3; bool used = false; };
    std::array<Adsr, 6> adsr;

    for (const auto& [idRaw, value] : presets[(size_t) index].values)
    {
        const juce::String id (idRaw);
        const auto suffix = id.fromFirstOccurrenceOf ("_", false, false);
        const int op = id.startsWith ("op") ? id.substring (2, 3).getIntValue() - 1 : -1;

        if (juce::isPositiveAndBelow (op, 6) && (suffix == "attack" || suffix == "decay" || suffix == "sustain" || suffix == "release"))
        {
            auto& e = adsr[(size_t) op];
            e.used = true;
            if (suffix == "attack")  e.a = value;
            if (suffix == "decay")   e.d = value;
            if (suffix == "sustain") e.s = value;
            if (suffix == "release") e.r = value;
            continue;
        }
        setParam (id, (float) value);
    }

    using namespace OpParam;
    for (int op = 0; op < 6; ++op)
    {
        const auto& e = adsr[(size_t) op];
        if (! e.used)
            continue;
        const int sustainLevel = levelForAmplitude (e.s);
        setParam (id (op, r1), (float) rateForAttack (e.a));
        setParam (id (op, r2), (float) rateForFall (e.d));
        setParam (id (op, r3), (float) rateForFall (e.d));
        setParam (id (op, r4), (float) rateForFall (e.r));
        setParam (id (op, l1), 99.0f);
        setParam (id (op, l2), (float) sustainLevel);
        setParam (id (op, l3), (float) sustainLevel);
        setParam (id (op, l4), 0.0f);
    }
}

//==============================================================================
// DX7 .syx
bool AnalogFMProcessor::loadSyx (const juce::MemoryBlock& data, const juce::String& name, juce::String& message)
{
    auto result = DX7Sysex::parse (data);
    if (! result.error.isEmpty())
    {
        message = result.error;
        return false;
    }

    bankVoices = std::move (result.voices);
    bankData = data;
    bankName = name;
    bankVoiceIndex = -1;
    ++bankVersion;

    message = juce::String ((int) bankVoices.size()) + " 音色を読み込みました";
    if (! result.checksumOk)
        message << "（チェックサム不一致: データが壊れている可能性があります）";
    return true;
}

juce::StringArray AnalogFMProcessor::getBankVoiceNames() const
{
    juce::StringArray names;
    for (const auto& v : bankVoices)
        names.add (DX7Sysex::voiceName (v));
    return names;
}

void AnalogFMProcessor::applyBankVoice (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) bankVoices.size()))
        return;

    bankVoiceIndex = index;
    const auto& v = bankVoices[(size_t) index];
    auto at = [&v] (int i, int maxValue) { return (float) juce::jlimit (0, maxValue, (int) v[(size_t) i]); };

    using namespace DX7Sysex;
    using namespace OpParam;
    for (int op = 0; op < 6; ++op)
    {
        const int b = opBase (op);
        for (int i = 0; i < 4; ++i)
        {
            setParam (id (op, (Index) (r1 + i)), at (b + Off::r1 + i, 99));
            setParam (id (op, (Index) (l1 + i)), at (b + Off::l1 + i, 99));
        }
        setParam (id (op, breakPoint), at (b + Off::breakPoint, 99));
        setParam (id (op, leftDepth),  at (b + Off::leftDepth, 99));
        setParam (id (op, rightDepth), at (b + Off::rightDepth, 99));
        setParam (id (op, leftCurve),  at (b + Off::leftCurve, 3));
        setParam (id (op, rightCurve), at (b + Off::rightCurve, 3));
        setParam (id (op, rateScale),  at (b + Off::rateScale, 7));
        setParam (id (op, velSens),    at (b + Off::velSens, 7));
        setParam (id (op, level),      at (b + Off::level, 99));
        setParam (id (op, mode),       at (b + Off::mode, 1));
        setParam (id (op, coarse),     at (b + Off::coarse, 31));
        setParam (id (op, fine),       at (b + Off::fine, 99));
        setParam (id (op, detune),     at (b + Off::detune, 14) - 7.0f);
        // DX7には無いアナログ要素は0に（Driftは全体の好みとして残す）
        setParam (id (op, shape), 0.0f);
        setParam (id (op, drive), 0.0f);
    }
    setParam ("algorithm", at (Off::algorithm, 31) + 1.0f);
    setParam ("feedback",  at (Off::feedback, 7));
    setParam ("keySync",   at (Off::oscSync, 1));
    setParam ("transpose", juce::jlimit (-24.0f, 24.0f, at (Off::transpose, 48) - 24.0f));
    setParam ("fmMode", 0.0f);
    setParam ("pitchEnvAmt", 0.0f);
}

//==============================================================================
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
    if (! bankVoices.empty())
    {
        // 読み込んだバンクも保存（再読み込み時に音色一覧を復元するため）
        state.setProperty ("syxData", bankData.toBase64Encoding(), nullptr);
        state.setProperty ("syxName", bankName, nullptr);
        state.setProperty ("syxVoice", bankVoiceIndex, nullptr);
    }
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

            if (state.hasProperty ("syxData"))
            {
                juce::MemoryBlock mb;
                juce::String msg;
                if (mb.fromBase64Encoding (state.getProperty ("syxData").toString())
                    && loadSyx (mb, state.getProperty ("syxName").toString(), msg))
                    bankVoiceIndex = state.getProperty ("syxVoice", -1);
            }
            for (auto key : { "syxData", "syxName", "syxVoice" })
                state.removeProperty (key, nullptr);

            apvts.replaceState (state);
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AnalogFMProcessor();
}
