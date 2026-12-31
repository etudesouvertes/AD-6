#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "FactoryVoices.h"

//==============================================================================
DiapasonProcessor::DiapasonProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    for (int op = 0; op < 6; ++op)
        for (int p = 0; p < OpParam::count; ++p)
            opRaw[(size_t) op][(size_t) p] = apvts.getRawParameterValue (OpParam::id (op, (OpParam::Index) p));

    miniKeyboardShown = defaultMiniKeyboardShown();
    for (auto* p : getParameters())
        p->addListener (this);  // 画面の操作（ジェスチャー）を元に戻す履歴に
    loadFactoryPrograms();

    algorithmRaw     = apvts.getRawParameterValue ("algorithm");
    feedbackRaw      = apvts.getRawParameterValue ("feedback");
    fmModeRaw        = apvts.getRawParameterValue ("fmMode");
    fbModeRaw        = apvts.getRawParameterValue ("fbMode");
    driftRaw         = apvts.getRawParameterValue ("drift");
    gainRaw          = apvts.getRawParameterValue ("masterGain");
    volumeRaw        = apvts.getRawParameterValue ("volume");
    masterTuneRaw    = apvts.getRawParameterValue ("masterTune");
    bendRangeRaw     = apvts.getRawParameterValue ("bendRange");
    lfoSpeedRaw      = apvts.getRawParameterValue ("lfoSpeed");
    lfoDelayRaw      = apvts.getRawParameterValue ("lfoDelay");
    lfoPmdRaw        = apvts.getRawParameterValue ("lfoPmd");
    lfoAmdRaw        = apvts.getRawParameterValue ("lfoAmd");
    lfoSyncRaw       = apvts.getRawParameterValue ("lfoSync");
    lfoWaveRaw       = apvts.getRawParameterValue ("lfoWave");
    lfoTempoRaw      = apvts.getRawParameterValue ("lfoTempo");
    mpeRaw           = apvts.getRawParameterValue ("mpe");
    mpeBendRaw       = apvts.getRawParameterValue ("mpeBend");
    mpeSlideRaw      = apvts.getRawParameterValue ("mpeSlide");
    pmsRaw           = apvts.getRawParameterValue ("pms");
    mwPitchRaw       = apvts.getRawParameterValue ("mwPitch");
    mwAmpRaw         = apvts.getRawParameterValue ("mwAmp");
    fxEnableRaw      = apvts.getRawParameterValue ("fxEnable");
    tremoloOnRaw     = apvts.getRawParameterValue ("tremoloOn");
    tremoloModeRaw   = apvts.getRawParameterValue ("tremoloMode");
    tremoloRateRaw   = apvts.getRawParameterValue ("tremoloRate");
    tremoloSyncRaw   = apvts.getRawParameterValue ("tremoloSync");
    tremoloDepthRaw  = apvts.getRawParameterValue ("tremoloDepth");
    tremoloShapeRaw  = apvts.getRawParameterValue ("tremoloShape");
    chorusOnRaw      = apvts.getRawParameterValue ("chorusOn");
    chorusRateRaw    = apvts.getRawParameterValue ("chorusRate");
    chorusDepthRaw   = apvts.getRawParameterValue ("chorusDepth");
    chorusMixRaw     = apvts.getRawParameterValue ("chorusMix");
    delayOnRaw       = apvts.getRawParameterValue ("delayOn");
    delayTimeRaw     = apvts.getRawParameterValue ("delayTime");
    delaySyncRaw     = apvts.getRawParameterValue ("delaySync");
    delayFeedbackRaw = apvts.getRawParameterValue ("delayFeedback");
    delayToneRaw     = apvts.getRawParameterValue ("delayTone");
    delayPingPongRaw = apvts.getRawParameterValue ("delayPingPong");
    delayMixRaw      = apvts.getRawParameterValue ("delayMix");
    reverbOnRaw = apvts.getRawParameterValue ("reverbOn");
    reverbPreDelayRaw = apvts.getRawParameterValue ("reverbPreDelay");
    reverbSizeRaw = apvts.getRawParameterValue ("reverbSize");
    reverbDecayRaw = apvts.getRawParameterValue ("reverbDecay");
    reverbDampingRaw = apvts.getRawParameterValue ("reverbDamping");
    reverbLowCutRaw = apvts.getRawParameterValue ("reverbLowCut");
    reverbWidthRaw = apvts.getRawParameterValue ("reverbWidth");
    reverbMixRaw = apvts.getRawParameterValue ("reverbMix");
    arpOnRaw    = apvts.getRawParameterValue ("arpOn");
    arpModeRaw  = apvts.getRawParameterValue ("arpMode");
    arpOctRaw   = apvts.getRawParameterValue ("arpOct");
    arpRateRaw  = apvts.getRawParameterValue ("arpRate");
    arpLenRaw   = apvts.getRawParameterValue ("arpLen");
    arpSwingRaw = apvts.getRawParameterValue ("arpSwing");
    arpLatchRaw = apvts.getRawParameterValue ("arpLatch");
    arpBpmRaw   = apvts.getRawParameterValue ("arpBpm");
    for (int lane = 0; lane < ArpParam::kLanes; ++lane)
        for (int k = 0; k < ArpParam::kSteps; ++k)
            arpStepRaw[(size_t) lane][(size_t) k] = apvts.getRawParameterValue (ArpParam::stepId (lane, k));
    atPitchRaw       = apvts.getRawParameterValue ("atPitch");
    atAmpRaw         = apvts.getRawParameterValue ("atAmp");
    bcPitchRaw       = apvts.getRawParameterValue ("bcPitch");
    bcAmpRaw         = apvts.getRawParameterValue ("bcAmp");
    for (int i = 0; i < 4; ++i)
    {
        pegRateRaw[(size_t) i]  = apvts.getRawParameterValue ("peg_r" + juce::String (i + 1));
        pegLevelRaw[(size_t) i] = apvts.getRawParameterValue ("peg_l" + juce::String (i + 1));
    }
    transposeRaw     = apvts.getRawParameterValue ("transpose");
    keySyncRaw       = apvts.getRawParameterValue ("keySync");
    voicesRaw        = apvts.getRawParameterValue ("voices");
    unisonRaw        = apvts.getRawParameterValue ("unison");
    uniDetuneRaw     = apvts.getRawParameterValue ("uniDetune");
    uniSpreadRaw     = apvts.getRawParameterValue ("uniSpread");
    playModeRaw      = apvts.getRawParameterValue ("playMode");
    glideTimeRaw     = apvts.getRawParameterValue ("glideTime");
    glideModeRaw     = apvts.getRawParameterValue ("glideMode");

    for (int i = 0; i < kMaxVoices; ++i)
        synth.addVoice (new FMVoice (voiceParams, synth.getFeed(), i));
    synth.addSound (new FMSound());
    setCurrentVoice ({}, {}, false);

    // 画面の鍵盤への最初の知らせで、JUCE がメモリを確保する。音を作る側で起きないよう、ここで済ませておく
    struct : juce::MidiKeyboardState::Listener
    {
        void handleNoteOn (juce::MidiKeyboardState*, int, int, float) override {}
        void handleNoteOff (juce::MidiKeyboardState*, int, int, float) override {}
    } listener;
    keyboardState.addListener (&listener);
    keyboardState.processNextMidiEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 1));
    keyboardState.processNextMidiEvent (juce::MidiMessage::noteOff (1, 60));
    keyboardState.removeListener (&listener);

    startTimer (20);
}

juce::AudioProcessorValueTreeState::ParameterLayout DiapasonProcessor::createLayout()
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
    global->addChild (makeFloat ("volume", "Voice Volume", { -24.0f, 12.0f, 0.1f }, 0.0f, "dB"));  // 音色ごとの音量（音色に保存）
    global->addChild (makeFloat ("masterTune", "Master Tune", { 415.3f, 466.2f, 0.1f }, 440.0f, "Hz"));  // A4 の高さ（音色には保存しない）
    global->addChild (makeInt ("algorithm", "Algorithm", 1, 32, 1));
    global->addChild (makeInt ("feedback", "Feedback", 0, 7, 0));
    global->addChild (std::make_unique<AudioParameterChoice> (ParameterID { "fmMode", 1 }, "FM Mode",
                                                              StringArray { "Linear TZ", "Linear", "Exponential" }, 0));
    global->addChild (std::make_unique<AudioParameterChoice> (ParameterID { "fbMode", 1 }, "Analog FB Mode",
                                                              StringArray { "FB Phase", "FB Freq" }, 0));
    global->addChild (makeFloat ("drift", "Drift", { 0.0f, 1.0f, 0.001f }, 0.3f));
    global->addChild (makeInt ("transpose", "Transpose", -24, 24, 0));
    global->addChild (std::make_unique<AudioParameterBool> (ParameterID { "keySync", 1 }, "Osc Key Sync", true));
    global->addChild (makeInt ("voices", "Voices", 1, kMaxVoices, 16));
    global->addChild (makeInt ("unison", "Unison", 1, kMaxUnison, 1));
    global->addChild (makeFloat ("uniDetune", "Unison Detune", { 0.0f, 50.0f, 0.1f }, 10.0f, "ct"));
    global->addChild (makeFloat ("uniSpread", "Unison Spread", { 0.0f, 100.0f, 1.0f }, 50.0f, "%"));
    global->addChild (std::make_unique<AudioParameterChoice> (ParameterID { "playMode", 1 }, "Play Mode",
                                                              StringArray { "Poly", "Mono", "Legato" }, 0));
    global->addChild (makeFloat ("glideTime", "Glide Time", { 0.0f, 2.0f, 0.001f, 0.4f }, 0.0f, "s"));
    global->addChild (std::make_unique<AudioParameterChoice> (ParameterID { "glideMode", 1 }, "Glide Mode",
                                                              StringArray { "Always", "Fingered" }, 0));
    global->addChild (makeInt ("bendRange", "Pitch Bend Range", 0, 12, 2));  // 半音（音色に保存）
    global->addChild (makeInt ("mwPitch", "Mod Wheel Pitch", 0, 99, 50));
    global->addChild (makeInt ("mwAmp", "Mod Wheel Amp", 0, 99, 0));
    global->addChild (std::make_unique<AudioParameterChoice> (ParameterID { "mpe", 1 }, "MPE", StringArray { "Off", "On" }, 0));  // プロジェクトに保存（音色には入れない）
    global->addChild (makeInt ("mpeBend", "MPE Bend Range", 1, 96, 48));    // 1 音ずつのベンドの幅（半音）。プロジェクトに保存
    global->addChild (makeInt ("mpeSlide", "Slide Depth", 0, 99, 0));       // CC74 で明るさを変える深さ（音色に保存）
    global->addChild (makeInt ("atPitch", "Aftertouch Pitch", 0, 99, 0));
    global->addChild (makeInt ("atAmp", "Aftertouch Amp", 0, 99, 0));
    global->addChild (makeInt ("bcPitch", "Breath Pitch", 0, 99, 0));
    global->addChild (makeInt ("bcAmp", "Breath Amp", 0, 99, 0));
    layout.add (std::move (global));

    auto lfo = std::make_unique<AudioProcessorParameterGroup> ("lfo", "LFO", "|");
    lfo->addChild (std::make_unique<AudioParameterChoice> (ParameterID { "lfoWave", 1 }, "LFO Wave",
                                                           StringArray { "Triangle", "Saw Down", "Saw Up", "Square", "Sine", "S&H" }, 0));
    lfo->addChild (makeInt ("lfoSpeed", "LFO Speed", 0, 99, 35));
    {
        juce::StringArray tempoNames;
        for (auto* n : LfoTempo::names())
            tempoNames.add (n);
        lfo->addChild (std::make_unique<AudioParameterChoice> (ParameterID { "lfoTempo", 1 }, "LFO Tempo", tempoNames, 0));
    }
    lfo->addChild (makeInt ("lfoDelay", "LFO Delay", 0, 99, 0));
    lfo->addChild (makeInt ("lfoPmd", "LFO Pitch Mod Depth", 0, 99, 0));
    lfo->addChild (makeInt ("lfoAmd", "LFO Amp Mod Depth", 0, 99, 0));
    lfo->addChild (std::make_unique<AudioParameterBool> (ParameterID { "lfoSync", 1 }, "LFO Key Sync", true));
    lfo->addChild (makeInt ("pms", "Pitch Mod Sens", 0, 7, 3));
    layout.add (std::move (lfo));

    // エフェクト（fxEnable は全体のスイッチで音色には保存しない。ほかは音色に保存）
    const StringArray offOn { "Off", "On" };
    auto makeSwitch = [&offOn] (const String& id, const String& name, int def)
    {
        return std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, offOn, def);
    };
    auto fx = std::make_unique<AudioProcessorParameterGroup> ("fx", "Effects", "|");
    fx->addChild (makeSwitch ("fxEnable", "FX", 1));
    fx->addChild (makeSwitch ("tremoloOn", "Tremolo On", 0));
    fx->addChild (std::make_unique<AudioParameterChoice> (ParameterID { "tremoloMode", 1 }, "Tremolo Mode",
                                                          StringArray { "Tremolo", "Auto-Pan" }, 1));
    fx->addChild (makeFloat ("tremoloRate", "Tremolo Rate", { 0.1f, 10.0f, 0.01f, 0.5f }, 4.0f, "Hz"));
    fx->addChild (std::make_unique<AudioParameterChoice> (ParameterID { "tremoloSync", 1 }, "Tremolo Sync", Fx::tremoloSyncNames(), 0));
    fx->addChild (makeFloat ("tremoloDepth", "Tremolo Depth", { 0.0f, 100.0f, 0.1f }, 50.0f, "%"));
    fx->addChild (makeFloat ("tremoloShape", "Tremolo Shape", { 0.0f, 100.0f, 0.1f }, 0.0f, "%"));
    fx->addChild (makeSwitch ("chorusOn", "Chorus On", 0));
    fx->addChild (makeFloat ("chorusRate", "Chorus Rate", { 0.05f, 5.0f, 0.01f, 0.5f }, 0.6f, "Hz"));
    fx->addChild (makeFloat ("chorusDepth", "Chorus Depth", { 0.0f, 100.0f, 0.1f }, 50.0f, "%"));
    fx->addChild (makeFloat ("chorusMix", "Chorus Mix", { 0.0f, 100.0f, 0.1f }, 50.0f, "%"));
    fx->addChild (makeSwitch ("delayOn", "Delay On", 0));
    fx->addChild (makeFloat ("delayTime", "Delay Time", { 1.0f, 2000.0f, 1.0f, 0.4f }, 350.0f, "ms"));
    fx->addChild (std::make_unique<AudioParameterChoice> (ParameterID { "delaySync", 1 }, "Delay Sync", Fx::delaySyncNames(), 0));
    fx->addChild (makeFloat ("delayFeedback", "Delay Feedback", { 0.0f, 95.0f, 0.1f }, 35.0f, "%"));
    fx->addChild (makeFloat ("delayTone", "Delay Tone", { 500.0f, 20000.0f, 1.0f, 0.3f }, 8000.0f, "Hz"));
    fx->addChild (makeSwitch ("delayPingPong", "Delay Ping-Pong", 0));
    fx->addChild (makeFloat ("delayMix", "Delay Mix", { 0.0f, 100.0f, 0.1f }, 30.0f, "%"));
    fx->addChild (makeSwitch ("reverbOn", "Reverb On", 0));
    fx->addChild (makeFloat ("reverbPreDelay", "Reverb Pre-Delay", { 0.0f, 200.0f, 0.1f }, 20.0f, "ms"));
    fx->addChild (makeFloat ("reverbSize", "Reverb Size", { 0.0f, 100.0f, 0.1f }, 50.0f, "%"));
    fx->addChild (makeFloat ("reverbDecay", "Reverb Decay", { 0.2f, 20.0f, 0.01f, 0.4f }, 2.5f, "s"));
    fx->addChild (makeFloat ("reverbDamping", "Reverb Damping", { 1000.0f, 20000.0f, 1.0f, 0.3f }, 6000.0f, "Hz"));
    fx->addChild (makeFloat ("reverbLowCut", "Reverb Low Cut", { 20.0f, 1000.0f, 1.0f, 0.4f }, 150.0f, "Hz"));
    fx->addChild (makeFloat ("reverbWidth", "Reverb Width", { 0.0f, 100.0f, 0.1f }, 100.0f, "%"));
    fx->addChild (makeFloat ("reverbMix", "Reverb Mix", { 0.0f, 100.0f, 0.1f }, 25.0f, "%"));
    layout.add (std::move (fx));

    auto peg = std::make_unique<AudioProcessorParameterGroup> ("peg", "Pitch EG", "|");
    for (int i = 1; i <= 4; ++i)
        peg->addChild (makeInt ("peg_r" + String (i), "Pitch EG Rate " + String (i), 0, 99, 99));
    for (int i = 1; i <= 4; ++i)
        peg->addChild (makeInt ("peg_l" + String (i), "Pitch EG Level " + String (i), 0, 99, 50));
    layout.add (std::move (peg));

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
                                { return OpParam::breakPointText (v); })
                                .withValueFromStringFunction ([] (const String& t) { return OpParam::breakPointFromText (t); })));
                    }
                    else
                    {
                        g->addChild (makeInt (id, prefix + d.name, (int) d.min, (int) d.max, (int) def));
                    }
                    break;
                case OpParam::Kind::Float:
                    if (p == OpParam::shape)
                        g->addChild (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, prefix + d.name, NormalisableRange<float> { d.min, d.max, 0.001f }, def,
                                         AudioParameterFloatAttributes()
                                             .withStringFromValueFunction ([] (float v, int) { return OpParam::shapeText (v); })
                                             .withValueFromStringFunction ([] (const String& t) { return OpParam::shapeFromText (t); })));
                    else
                        g->addChild (makeFloat (id, prefix + d.name, { d.min, d.max, 0.001f }, def));
                    break;
                case OpParam::Kind::Bool:
                    g->addChild (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, prefix + d.name, def > 0.5f));
                    break;
                case OpParam::Kind::Choice:
                    g->addChild (std::make_unique<AudioParameterChoice> (
                        ParameterID { id, 1 }, prefix + d.name, StringArray::fromTokens (d.choices, "|", ""), (int) def));
                    break;
            }
        }
        layout.add (std::move (g));
    }

    // アルペジエーター（音色に保存）
    auto arpGroup = std::make_unique<AudioProcessorParameterGroup> ("arp", "Arpeggiator", "|");
    arpGroup->addChild (makeSwitch ("arpOn", "Arp On", 0));
    arpGroup->addChild (std::make_unique<AudioParameterChoice> (ParameterID { "arpMode", 1 }, "Arp Mode",
                                                                StringArray { "Up", "Down", "Up/Down", "Played", "Random", "Chord" }, 0));
    arpGroup->addChild (std::make_unique<AudioParameterChoice> (ParameterID { "arpOct", 1 }, "Arp Range",
                                                                StringArray { "1 Oct", "2 Oct", "3 Oct", "4 Oct" }, 0));
    arpGroup->addChild (std::make_unique<AudioParameterChoice> (ParameterID { "arpRate", 1 }, "Arp Rate", ArpParam::rateNames(), 3));
    arpGroup->addChild (makeSwitch ("arpLatch", "Arp Latch", 0));
    arpGroup->addChild (makeInt ("arpLen", "Arp Length", 1, ArpParam::kSteps, 16));
    arpGroup->addChild (makeFloat ("arpSwing", "Arp Swing", { 0.0f, 100.0f, 1.0f }, 0.0f, "%"));
    arpGroup->addChild (makeInt ("arpBpm", "Tempo", 40, 240, 120));  // DAW のテンポが分からないとき（Standalone など）
    for (int k = 0; k < ArpParam::kSteps; ++k)
    {
        const String prefix = "Arp Step " + String (k + 1);
        arpGroup->addChild (makeFloat (ArpParam::stepId (ArpParam::velocity, k), prefix + " Velocity", { 0.0f, 100.0f, 1.0f }, 100.0f, "%"));
        arpGroup->addChild (std::make_unique<AudioParameterFloat> (ParameterID { ArpParam::stepId (ArpParam::gate, k), 1 }, prefix + " Gate",
                                NormalisableRange<float> { 5.0f, 100.0f, 1.0f }, 50.0f,
                                AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return ArpParam::gateText (v); })
                                    .withValueFromStringFunction ([] (const String& t) { return ArpParam::gateFromText (t); })));
        arpGroup->addChild (makeInt (ArpParam::stepId (ArpParam::octave, k), prefix + " Octave", -2, 2, 0));
        arpGroup->addChild (std::make_unique<AudioParameterChoice> (ParameterID { ArpParam::stepId (ArpParam::play, k), 1 }, prefix,
                                                                    StringArray { "Rest", "Play" }, 1));
    }
    layout.add (std::move (arpGroup));
    return layout;
}

void DiapasonProcessor::updateVoiceParams()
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
        o.ams        = get (ams);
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
        o.enabled    = r[enabled]->load() > 0.5f;
        o.digital    = r[osc]->load() > 0.5f;
    }
    voiceParams.tuning        = activeTuning.load();
    voiceParams.algorithm     = (int) std::lround (algorithmRaw->load()) - 1;
    voiceParams.feedback      = (int) std::lround (feedbackRaw->load());
    voiceParams.mode          = (FMMode) (int) fmModeRaw->load();
    voiceParams.fbFreq        = fbModeRaw->load() > 0.5f;
    voiceParams.drift         = driftRaw->load();
    auto geti = [] (std::atomic<float>* a) { return (int) std::lround (a->load()); };
    voiceParams.lfoSpeed      = geti (lfoSpeedRaw);
    voiceParams.lfoDelay      = geti (lfoDelayRaw);
    voiceParams.lfoPmd        = geti (lfoPmdRaw);
    voiceParams.lfoAmd        = geti (lfoAmdRaw);
    voiceParams.lfoWave       = geti (lfoWaveRaw);
    voiceParams.lfoSync       = lfoSyncRaw->load() > 0.5f;
    voiceParams.mpe           = mpeRaw->load() > 0.5f;
    voiceParams.mpeBend       = geti (mpeBendRaw);
    voiceParams.mpeSlide      = geti (mpeSlideRaw);
    {
        const int tempo = geti (lfoTempoRaw);
        voiceParams.lfoHz = tempo > 0 ? getHostBpm() / 60.0 / LfoTempo::beats (tempo) : 0.0;
    }
    voiceParams.pms           = geti (pmsRaw);
    voiceParams.mwPitch       = geti (mwPitchRaw);
    voiceParams.mwAmp         = geti (mwAmpRaw);
    voiceParams.atPitch       = geti (atPitchRaw);
    voiceParams.atAmp         = geti (atAmpRaw);
    voiceParams.bcPitch       = geti (bcPitchRaw);
    voiceParams.bcAmp         = geti (bcAmpRaw);
    voiceParams.bendRange     = geti (bendRangeRaw);
    voiceParams.masterTune    = masterTuneRaw->load();
    for (size_t i = 0; i < 4; ++i)
    {
        voiceParams.pegRates[i]  = geti (pegRateRaw[i]);
        voiceParams.pegLevels[i] = geti (pegLevelRaw[i]);
    }
    voiceParams.transpose     = (int) std::lround (transposeRaw->load());
    voiceParams.keySync       = keySyncRaw->load() > 0.5f;
    voiceParams.numVoices     = (int) std::lround (voicesRaw->load());
    voiceParams.unison        = (int) std::lround (unisonRaw->load());
    voiceParams.uniDetune     = uniDetuneRaw->load();
    voiceParams.uniSpread     = uniSpreadRaw->load() * 0.01f;
    voiceParams.playMode      = (VoiceParams::PlayMode) juce::jlimit (0, 2, (int) std::lround (playModeRaw->load()));
    voiceParams.glideTime     = glideTimeRaw->load();
    voiceParams.glideFingered = glideModeRaw->load() > 0.5f;
}

//==============================================================================
void DiapasonProcessor::setParam (const juce::String& id, float value)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void DiapasonProcessor::resetToDefaults()
{
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (! juce::StringArray { "masterGain", "masterTune", "fxEnable", "voices", "playMode", "glideTime", "glideMode", "mpe", "mpeBend" }
                      .contains (rp->getParameterID())) // 演奏環境の設定は残す
                rp->setValueNotifyingHost (rp->getDefaultValue());
}

bool DiapasonProcessor::setTuning (const Tuning::Settings& settings, juce::String& error)
{
    Tuning::Scale scale;
    Tuning::KeyMap map;
    auto table = std::make_unique<Tuning::Table>();
    if (! Tuning::build (settings, scale, map, *table, error))
        return false;
    tuningSettings = settings;
    tuningScale = scale;
    activeTuning = table->equal12 ? nullptr : table.get();
    tuningTables.push_back (std::move (table));
    // 古い表は直近 3 つまで残す（音の処理が切り替わる直前の表をまだ使っているかもしれないので、すぐには消さない）
    while (tuningTables.size() > kKeptTuningTables)
        tuningTables.erase (tuningTables.begin());
    ++tuningVersion;
    return true;
}

juce::String DiapasonProcessor::copyOperator (int op) const
{
    auto params = std::make_unique<juce::DynamicObject>();
    for (int i = 0; i < OpParam::count; ++i)
    {
        const auto idx = (OpParam::Index) i;
        if (! OpParam::inGroup (idx, OpParam::Group::all))
            continue;
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (apvts.getParameter (OpParam::id (op, idx))))
            params->setProperty (OpParam::defs[(size_t) i].suffix, p->convertFrom0to1 (p->getValue()));
    }
    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty ("diapasonOperator", 1);
    root->setProperty ("source", op + 1);
    root->setProperty ("params", juce::var (params.release()));
    return juce::JSON::toString (juce::var (root.release()), true);
}

bool DiapasonProcessor::isOperatorClipboard (const juce::String& text)
{
    if (! text.trimStart().startsWith ("{"))
        return false;
    const auto v = juce::JSON::parse (text);
    return (int) v.getProperty ("diapasonOperator", 0) == 1 && v.getProperty ("params", {}).getDynamicObject() != nullptr;
}

int DiapasonProcessor::operatorClipboardSource (const juce::String& text)
{
    if (! isOperatorClipboard (text))
        return -1;
    const int n = (int) juce::JSON::parse (text).getProperty ("source", 0);
    return n >= 1 && n <= 6 ? n - 1 : -1;
}

bool DiapasonProcessor::pasteOperator (int op, const juce::String& text, OpParam::Group group)
{
    if (! isOperatorClipboard (text) || op < 0 || op >= 6)
        return false;
    const auto params = juce::JSON::parse (text).getProperty ("params", {});
    beginStep (false);
    for (int i = 0; i < OpParam::count; ++i)
    {
        const auto idx = (OpParam::Index) i;
        const juce::Identifier key (OpParam::defs[(size_t) i].suffix);
        if (OpParam::inGroup (idx, group) && params.hasProperty (key))
            setParam (OpParam::id (op, idx), (float) params.getProperty (key, 0.0));
    }
    endStep();
    return true;
}

void DiapasonProcessor::toggleOperator (int op)
{
    if (auto* p = apvts.getParameter (OpParam::id (op, OpParam::enabled)))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (isOperatorOn (op) ? 0.0f : 1.0f);
        p->endChangeGesture();
    }
}

void DiapasonProcessor::setSyxOscDigital (bool digital)
{
    syxOscDigital = digital;
    if (bankVoiceIndex >= 0)
    {
        const bool wasModified = isVoiceModified();
        for (int op = 0; op < 6; ++op)
            setParam (OpParam::id (op, OpParam::osc), digital ? 1.0f : 0.0f);
        if (! wasModified)  // 鳴らし方の切り替えなので、編集とはみなさない
            setCurrentVoice (getVoiceInfo(), getVoiceFile(), false);
    }
}

void DiapasonProcessor::initVoice()
{
    beginStep (true);
    resetToDefaults();
    bankVoiceIndex = -1;
    setCurrentVoice ({}, {}, false);
    endStep();
}

//==============================================================================
// 今の音色・.hfm ファイル
std::vector<float> DiapasonProcessor::currentVoiceValues() const
{
    std::vector<float> values;
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p); rp != nullptr && VoiceFile::isVoiceParameter (rp->getParameterID()))
            values.push_back (rp->getValue());
    return values;
}

void DiapasonProcessor::setCurrentVoice (const VoiceFile::Info& info, const juce::File& file, bool modified)
{
    auto values = currentVoiceValues();
    {
        const juce::ScopedLock sl (voiceLock);
        voiceInfo = info;
        voiceFile = file;
        voiceSnapshot = std::move (values);
        voiceModifiedFlag = modified;
    }
    ++voiceVersion;
}

VoiceFile::Info DiapasonProcessor::getVoiceInfo() const
{
    const juce::ScopedLock sl (voiceLock);
    return voiceInfo;
}

VoiceFile::OscSummary DiapasonProcessor::getOscSummary() const
{
    return VoiceFile::summariseOsc ([this] (int op) -> std::pair<bool, bool>
    {
        return { apvts.getRawParameterValue (OpParam::id (op, OpParam::enabled))->load() > 0.5f,
                 apvts.getRawParameterValue (OpParam::id (op, OpParam::osc))->load() > 0.5f };
    });
}

juce::File DiapasonProcessor::getVoiceFile() const
{
    const juce::ScopedLock sl (voiceLock);
    return voiceFile;
}

bool DiapasonProcessor::isVoiceModified() const
{
    const auto values = currentVoiceValues();
    const juce::ScopedLock sl (voiceLock);
    if (voiceModifiedFlag || values.size() != voiceSnapshot.size())
        return true;
    for (size_t i = 0; i < values.size(); ++i)
        if (std::abs (values[i] - voiceSnapshot[i]) > 1.0e-6f)
            return true;
    return false;
}

bool DiapasonProcessor::saveVoice (const juce::File& file, const VoiceFile::Info& infoIn, juce::String& message)
{
    auto info = infoIn;
    const auto now = juce::Time::getCurrentTime().toISO8601 (true);
    if (info.created.isEmpty() || file != getVoiceFile())
        info.created = now;
    info.modified = now;

    if (! file.getParentDirectory().createDirectory()
        || ! file.replaceWithText (VoiceFile::toJson (*this, info, JucePlugin_VersionString), false, false, "\n"))
    {
        message = Lang::tr ("保存できませんでした: ", "Could not save: ") + file.getFullPathName();
        return false;
    }
    setCurrentVoice (info, file, false);
    message = Lang::tr ("保存しました: ", "Saved: ") + file.getFileName();
    return true;
}

bool DiapasonProcessor::writeSyxVoiceFile (const DX7Sysex::Voice& v, bool oscDigital, const VoiceFile::Info& infoIn, const juce::File& file)
{
    std::map<juce::String, float> normalised;
    for (const auto& [paramId, value] : syxVoiceValues (v, oscDigital))
        if (auto* p = apvts.getParameter (paramId))
            normalised[paramId] = p->convertTo0to1 (value);
    auto info = infoIn;
    const auto now = juce::Time::getCurrentTime().toISO8601 (true);
    info.created = info.modified = now;
    const auto text = VoiceFile::toJson (*this, info, JucePlugin_VersionString, [&normalised] (juce::RangedAudioParameter& p)
    {
        const auto it = normalised.find (p.getParameterID());
        return it != normalised.end() ? it->second : p.getDefaultValue();
    });
    return file.getParentDirectory().createDirectory() && file.replaceWithText (text, false, false, "\n");
}

void DiapasonProcessor::relinkVoice (const juce::File& file, const VoiceFile::Info* info)
{
    {
        const juce::ScopedLock sl (voiceLock);
        voiceFile = file;
        if (info != nullptr)
        {
            voiceInfo.name = info->name;
            voiceInfo.category = info->category;
            voiceInfo.tags = info->tags;
        }
    }
    ++voiceVersion;
}

bool DiapasonProcessor::loadVoice (const juce::File& file, juce::String& message)
{
    VoiceFile::Parsed parsed;
    juce::String error;
    if (! file.existsAsFile() || ! VoiceFile::parse (file.loadFileAsString(), *this, parsed, error))
    {
        message = file.getFileName() + ": " + (error.isEmpty() ? Lang::tr ("読み込めませんでした", "Could not read") : error);
        return false;
    }
    if (parsed.info.name.isEmpty())
        parsed.info.name = file.getFileNameWithoutExtension();
    applyParsedVoice (parsed, file);

    using Lang::tr;
    const bool ja = Lang::isJapanese();
    auto U = [] (const char* s) { return juce::String::fromUTF8 (s); };
    message = tr ("読み込みました: ", "Loaded: ") + file.getFileName();
    juce::StringArray notes;
    if (parsed.newerVersion)
        notes.add (tr ("新しい版の形式", "newer file format"));
    if (parsed.missing > 0)
        notes.add (ja ? U ("足りない値 ") + juce::String (parsed.missing) + U (" 個は初期値") : juce::String (parsed.missing) + " missing value(s) set to default");
    if (parsed.invalid > 0)
        notes.add (ja ? U ("読めない値 ") + juce::String (parsed.invalid) + U (" 個は初期値") : juce::String (parsed.invalid) + " unreadable value(s) set to default");
    if (parsed.unknown > 0)
        notes.add (ja ? U ("知らない値 ") + juce::String (parsed.unknown) + U (" 個は無視") : juce::String (parsed.unknown) + " unknown value(s) ignored");
    if (! notes.isEmpty())
        message << tr ("（", " (") << notes.joinIntoString (tr ("、", ", ")) << tr ("）", ")");
    return true;
}

void DiapasonProcessor::applyParsedVoice (VoiceFile::Parsed& parsed, const juce::File& file)
{
    beginStep (true);
    for (const auto& [p, v] : parsed.values)
        p->setValueNotifyingHost (v);
    bankVoiceIndex = -1;  // .syx の音色の選択は外す
    setCurrentVoice (parsed.info, file, false);
    endStep();
}

//==============================================================================
// DAW のプログラム一覧
void DiapasonProcessor::loadFactoryPrograms()
{
    for (const auto& item : FactoryVoices::embedded())
    {
        const auto info = VoiceFile::infoFromVar (juce::JSON::parse (juce::String::fromUTF8 (item.data, item.size)));
        factoryPrograms.push_back ({ info.name.isNotEmpty() ? info.name : item.fileName.upToLastOccurrenceOf (".", false, false),
                                     info.category, item.fileName, item.data, item.size });
    }
    const auto& cats = VoiceFile::categories();
    const auto rank = [&cats] (const juce::String& c)
    {
        const int i = cats.indexOf (c);
        return i < 0 ? cats.size() : i;
    };
    std::stable_sort (factoryPrograms.begin(), factoryPrograms.end(), [&rank] (const FactoryProgram& a, const FactoryProgram& b)
    {
        if (rank (a.category) != rank (b.category))
            return rank (a.category) < rank (b.category);
        return a.name.compareNatural (b.name) < 0;
    });
}

const juce::String DiapasonProcessor::getProgramName (int index)
{
    if (index == 0)
        return "Init";
    if (! juce::isPositiveAndBelow (index - 1, (int) factoryPrograms.size()))
        return {};
    const auto& fp = factoryPrograms[(size_t) (index - 1)];
    return fp.category.isNotEmpty() ? fp.category + ": " + fp.name : fp.name;
}

void DiapasonProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms()) || index == currentProgram.load())
        return;
    if (juce::MessageManager::existsAndIsCurrentThread())
        applyProgram (index);
    else
    {
        pendingProgram = index;  // 音を出す処理などから呼ばれたときは、メッセージスレッドで読み込む（timerCallback）
    }
}

void DiapasonProcessor::applyPending()
{
    if (const int mpe = pendingMpe.exchange (-1); mpe >= 0)
        setParam ("mpe", (float) mpe);
    const int index = pendingProgram.exchange (-1);
    if (juce::isPositiveAndBelow (index, getNumPrograms()) && index != currentProgram.load())
        applyProgram (index);
}

void DiapasonProcessor::applyProgram (int index)
{
    if (index == 0)
    {
        currentProgram = 0;
        initVoice();
    }
    else
    {
        const auto& fp = factoryPrograms[(size_t) (index - 1)];
        VoiceFile::Parsed parsed;
        juce::String error;
        if (! VoiceFile::parse (juce::String::fromUTF8 (fp.data, fp.size), *this, parsed, error))
            return;
        currentProgram = index;
        if (parsed.info.name.isEmpty())
            parsed.info.name = fp.name;
        // Documents の Factory に同じファイルがあれば、そのファイルとつなぐ（Library から開いたときと同じ）
        const auto file = VoiceFile::standardFolder().getChildFile (FactoryVoices::kBank).getChildFile (fp.fileName);
        applyParsedVoice (parsed, file.existsAsFile() ? file : juce::File());
    }
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

//==============================================================================
// DX7 .syx
bool DiapasonProcessor::loadSyx (const juce::MemoryBlock& data, const juce::String& name, juce::String& message)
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

    message = Lang::isJapanese() ? juce::String ((int) bankVoices.size()) + juce::String::fromUTF8 (" 音色を読み込みました")
                                 : "Loaded " + juce::String ((int) bankVoices.size()) + " voices";
    if (! result.checksumOk)
        message << Lang::tr ("（チェックサム不一致: データが壊れている可能性があります）", " (checksum mismatch: the data may be damaged)");
    return true;
}

juce::StringArray DiapasonProcessor::getBankVoiceNames() const
{
    juce::StringArray names;
    for (const auto& v : bankVoices)
        names.add (DX7Sysex::voiceName (v));
    return names;
}

std::vector<std::pair<juce::String, float>> DiapasonProcessor::syxVoiceValues (const DX7Sysex::Voice& v, bool oscDigital)
{
    std::vector<std::pair<juce::String, float>> values;
    auto setParam = [&values] (const juce::String& paramId, float value) { values.push_back ({ paramId, value }); };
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
        setParam (id (op, ams),        at (b + Off::ams, 3));
        setParam (id (op, level),      at (b + Off::level, 99));
        setParam (id (op, mode),       at (b + Off::mode, 1));
        setParam (id (op, coarse),     at (b + Off::coarse, 31));
        setParam (id (op, fine),       at (b + Off::fine, 99));
        setParam (id (op, detune),     at (b + Off::detune, 14) - 7.0f);
        // DX7には無いアナログ要素は0に（Driftは全体の好みとして残す）
        setParam (id (op, shape), 0.0f);
        setParam (id (op, drive), 0.0f);
        setParam (id (op, enabled), 1.0f); // DX7と同じく音色を選ぶと全オペレーターOn
        setParam (id (op, osc), oscDigital ? 1.0f : 0.0f);
    }
    setParam ("algorithm", at (Off::algorithm, 31) + 1.0f);
    setParam ("feedback",  at (Off::feedback, 7));
    setParam ("keySync",   at (Off::oscSync, 1));
    setParam ("transpose", juce::jlimit (-24.0f, 24.0f, at (Off::transpose, 48) - 24.0f));
    setParam ("fmMode", 0.0f);
    setParam ("fbMode", 0.0f);
    setParam ("volume", 0.0f);  // DX7 には無い。前の音色の音量を残さない
    setParam ("bendRange", 2.0f);
    for (auto* c : { "atPitch", "atAmp", "bcPitch", "bcAmp", "tremoloOn", "chorusOn", "delayOn", "reverbOn", "lfoTempo", "mpeSlide", "arpOn" })  // DX7 の音色データには無い
        setParam (c, 0.0f);

    setParam ("lfoSpeed", at (Off::lfoSpeed, 99));
    setParam ("lfoDelay", at (Off::lfoDelay, 99));
    setParam ("lfoPmd",   at (Off::lfoPmd, 99));
    setParam ("lfoAmd",   at (Off::lfoAmd, 99));
    setParam ("lfoSync",  at (Off::lfoSync, 1));
    setParam ("lfoWave",  at (Off::lfoWave, 5));
    setParam ("pms",      at (Off::pms, 7));
    for (int i = 0; i < 4; ++i)
    {
        setParam ("peg_r" + juce::String (i + 1), at (Off::pegRate + i, 99));
        setParam ("peg_l" + juce::String (i + 1), at (Off::pegLevel + i, 99));
    }

    return values;
}

void DiapasonProcessor::applyBankVoice (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) bankVoices.size()))
        return;

    beginStep (true);
    bankVoiceIndex = index;
    const auto& v = bankVoices[(size_t) index];
    for (const auto& [paramId, value] : syxVoiceValues (v, syxOscDigital))
        setParam (paramId, value);

    VoiceFile::Info info;
    info.name = DX7Sysex::voiceName (v).trim();
    info.sourceBank = bankName;
    info.sourceVoice = index + 1;
    setCurrentVoice (info, {}, false);
    endStep();
}

//==============================================================================
void DiapasonProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    maxChunk = juce::jmax (1, samplesPerBlock);
    scopeTap.sampleRate.store (sampleRate);
    oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
        (size_t) juce::jmax (1, getTotalNumOutputChannels()), (size_t) kOversamplingOrder,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
    oversampling->initProcessing ((size_t) maxChunk);
    setLatencySamples ((int) std::round (oversampling->getLatencyInSamples()));
    upMidi.ensureSize (4096);

    synth.setCurrentPlaybackSampleRate (sampleRate * (1 << kOversamplingOrder));
    synth.prepareModulation (sampleRate * (1 << kOversamplingOrder), maxChunk * (1 << kOversamplingOrder));
    gainSmoothed.reset (sampleRate, 0.02);
    gainSmoothed.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (gainRaw->load() + volumeRaw->load()));
    volumeSmoothed.reset (sampleRate, 0.02);
    volumeSmoothed.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (volumeRaw->load()));
    masterSmoothed.reset (sampleRate, 0.02);
    masterSmoothed.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (gainRaw->load()));
    fxChain.prepare (sampleRate);
    fxChain.set (fxParams());
    // 止める前に押さえていた鍵やペダルを持ち越さない（離した知らせが届かず、鳴り続けるため）
    synth.silence();
    keyboardState.reset();
    arp.prepare (sampleRate);
    arpWasOn = false;
    arpPedal.fill (false);
    for (auto& keys : directKeys)
        keys.reset();
    arpStepShown = -1;
    arpMidi.ensureSize (8192);
    shortMidi.ensureSize (8192);
    outGainStep = (float) (1.0 / (0.01 * sampleRate));  // 10 ms
}

Fx::Params DiapasonProcessor::fxParams() const
{
    Fx::Params p;
    p.enabled = fxEnableRaw->load() > 0.5f;
    p.tremoloOn = tremoloOnRaw->load() > 0.5f;
    p.tremoloAutoPan = tremoloModeRaw->load() > 0.5f;
    if (const int tsync = (int) std::lround (tremoloSyncRaw->load()); tsync > 0)
    {
        const double beats = Fx::tremoloSyncBeats (tsync);
        p.tremoloRate = getHostBpm() / 60.0 / beats;
        if (hostPpq >= 0.0)
            p.tremoloPhase = hostPpq / beats;  // 曲の拍の位置に合わせる
    }
    else
        p.tremoloRate = tremoloRateRaw->load();
    p.tremoloDepth = tremoloDepthRaw->load() * 0.01f;
    p.tremoloShape = tremoloShapeRaw->load() * 0.01f;
    p.chorusOn = chorusOnRaw->load() > 0.5f;
    p.chorusRate = chorusRateRaw->load();
    p.chorusDepth = chorusDepthRaw->load() * 0.01f;
    p.chorusMix = chorusMixRaw->load() * 0.01f;
    p.delayOn = delayOnRaw->load() > 0.5f;
    const int sync = (int) std::lround (delaySyncRaw->load());
    p.delaySeconds = sync > 0 ? Fx::delaySyncBeats (sync) * 60.0 / getHostBpm() : delayTimeRaw->load() * 0.001;
    while (sync > 0 && p.delaySeconds > Fx::Delay::kMaxSeconds)
        p.delaySeconds *= 0.5;  // 遅いテンポで長さが足りないときは、半分にして拍に合わせる
    p.delayFeedback = delayFeedbackRaw->load() * 0.01f;
    p.delayTone = delayToneRaw->load();
    p.delayPingPong = delayPingPongRaw->load() > 0.5f;
    p.delayMix = delayMixRaw->load() * 0.01f;
    p.reverbOn = reverbOnRaw->load() > 0.5f;
    p.reverbPreDelay = reverbPreDelayRaw->load() * 0.001f;
    p.reverbSize = reverbSizeRaw->load() * 0.01f;
    p.reverbDecay = reverbDecayRaw->load();
    p.reverbDamping = reverbDampingRaw->load();
    p.reverbLowCut = reverbLowCutRaw->load();
    p.reverbWidth = reverbWidthRaw->load() * 0.01f;
    p.reverbMix = reverbMixRaw->load() * 0.01f;
    return p;
}

// 鍵盤を離してから音が消えるまでの時間（秒）。ON のキャリアの EG のうち、いちばん長いもの。
// いちばん長くなる条件（低い鍵 = Rate Scaling なし、最大のベロシティ、Level Scaling でいちばん大きくなる鍵）で見積もる
double DiapasonProcessor::releaseTailSeconds() const
{
    using namespace OpParam;
    const int alg = juce::jlimit (0, 31, (int) std::lround (algorithmRaw->load()) - 1);
    const auto carriers = AlgorithmTable::get()[(size_t) alg].carrierMask;
    double tail = 0.0;
    for (size_t op = 0; op < 6; ++op)
    {
        const auto& r = opRaw[op];
        if ((carriers & (1u << op)) == 0 || r[enabled]->load() <= 0.5f)
            continue;
        auto get = [&r] (Index i) { return (int) std::lround (r[(size_t) i]->load()); };
        int scaling = 0;
        for (int note = 0; note < 128; ++note)
            scaling = std::max (scaling, DX7::scaleLevel (note, get (breakPoint), get (leftDepth), get (rightDepth), get (leftCurve), get (rightCurve)));
        const int lv = std::min (127, DX7::scaleOutLevel (get (level)) + scaling);
        const int out = std::max (0, (lv << 5) + DX7::scaleVelocity (127, get (velSens)));
        tail = std::max (tail, DX7Envelope::releaseSeconds ({ get (r1), get (r2), get (r3), get (r4) }, { get (l1), get (l2), get (l3), get (l4) }, out, 0));
    }
    return tail;
}

// DAW に伝える余韻の長さ: EG の余韻（離鍵後）＋ディレイとリバーブの残響。上限 40 秒
double DiapasonProcessor::getTailLengthSeconds() const
{
    double tail = releaseTailSeconds();
    const auto p = fxParams();
    if (! p.enabled)
        return juce::jmin (40.0, tail);
    if (p.delayOn && p.delayMix > 0.0f)
    {
        // 返りが -60 dB になるまで
        const double fb = juce::jlimit (0.001, 0.95, (double) p.delayFeedback);
        tail += p.delaySeconds * (1.0 + std::log (0.001) / std::log (fb));
    }
    if (p.reverbOn && p.reverbMix > 0.0f)
        tail += p.reverbPreDelay + p.reverbDecay;
    return juce::jmin (40.0, tail);
}

bool DiapasonProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void DiapasonProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) { process (buffer, midi, false); }
void DiapasonProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) { process (buffer, midi, true); }

// 3 バイトより長いメッセージ（SysEx）を除く。AD-6 は使わないが、JUCE が読むたびにメモリを確保して複製してしまう
juce::MidiBuffer& DiapasonProcessor::withoutLongMessages (juce::MidiBuffer& midi)
{
    if (std::none_of (midi.begin(), midi.end(), [] (const auto& meta) { return meta.numBytes > 3; }))
        return midi;
    shortMidi.clear();
    for (const auto meta : midi)
        if (meta.numBytes <= 3)
            shortMidi.addEvent (meta.data, meta.numBytes, meta.samplePosition);
    return shortMidi;
}

void DiapasonProcessor::silenceAll()
{
    synth.silence();
    arp.releaseAll ([] (int, bool, int, float, int) {});
    for (auto& keys : directKeys)
        keys.reset();
    fxChain.clear();
    oversampling->reset();
}

void DiapasonProcessor::process (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& hostMidi, bool bypassed)
{
    juce::ScopedNoDenormals noDenormals;
    // ホストが処理を止めた（REAPER で FX のチェックを外したときなど）。止まっている間に離した鍵は知らされず、鳴り続けてしまうので、
    // 鍵とペダルを離したことにする。Latch の和音は残す（REAPER は再生を始めるときにも呼ぶので、並びが止まらないように）
    if (stopRequested.exchange (false))
    {
        silenceAll();
        keyboardState.reset();
        arp.releaseKeys();
        arpPedal.fill (false);
    }
    auto& midi = withoutLongMessages (hostMidi);
    buffer.clear();
    // MIDI のプログラムチェンジ: 読み込みはメッセージスレッドで
    for (const auto meta : midi)
    {
        if (meta.numBytes >= 2 && (meta.data[0] & 0xf0) == 0xc0 && (int) meta.data[1] < getNumPrograms())
        {
            pendingProgram = (int) meta.data[1];
        }
        // MPE の設定のメッセージ（MCM）: チャンネル 1 の RPN 6 のデータ。1 音ずつ用チャンネルの数が 0 なら Off、それ以外は On
        if (meta.numBytes >= 3 && (meta.data[0] & 0xf0) == 0xb0)
        {
            const auto ch = (size_t) (meta.data[0] & 0x0f) + 1;
            const int cc = meta.data[1], value = meta.data[2];
            if (cc == 101)
                rpnMsb[ch] = value;
            else if (cc == 100)
                rpnLsb[ch] = value;
            else if (cc == 6 && ch == 1 && rpnMsb[ch] == 0 && rpnLsb[ch] == 6)
                pendingMpe = value > 0 ? 1 : 0;
        }
    }
    keyboardState.processNextMidiBuffer (midi, 0, buffer.getNumSamples(), true);
    // DAW のテンポと再生位置（LFO・エフェクトのテンポ合わせ）。音を作る前に読む
    hostPpq = -1.0;
    double arpPpq = std::numeric_limits<double>::quiet_NaN();
    if (auto* ph = getPlayHead())
        if (const auto pos = ph->getPosition())
        {
            if (const auto bpm = pos->getBpm(); bpm.hasValue() && *bpm > 0.0)
                hostTempo = *bpm;
            if (const auto ppq = pos->getPpqPosition(); ppq.hasValue() && pos->getIsPlaying())
            {
                if (*ppq >= 0.0)
                    hostPpq = *ppq;
                if (hasHostTempo())
                    arpPpq = *ppq;  // アルペジエーターは、曲の頭より前（カウントイン）でも拍に合わせる
            }
        }
    for (const auto meta : midi)  // 画面の鍵盤・PC キーボードの音も含めて、直前のベロシティを覚える
        if (meta.numBytes >= 3 && (meta.data[0] & 0xf0) == 0x90 && meta.data[2] > 0)
            lastVelocity.store ((int) meta.data[2], std::memory_order_relaxed);

    updateVoiceParams();
    const bool arpOn = arpOnRaw->load() > 0.5f;
    readArpSettings();
    arp.beginBlock (arpSettings, arpPpq);
    if (bypassed && outGain <= 0.0f)
    {
        // バイパスで止まっている: ベンド・ホイール・ペダルだけ追う。弾いた鍵は鳴らさない（アルペジエーターだけが覚えておく）
        for (const auto meta : midi)
            if (trackKeys (meta, arpOn, [] (int, bool, int, float, int) {}))
                if (const auto m = meta.getMessage(); ! m.isNoteOn())
                    synth.handleMidiEvent (m);
        arpStepShown.store (-1, std::memory_order_relaxed);
        scopeTap.push (buffer.getReadPointer (0), buffer.getNumChannels() > 1 ? buffer.getReadPointer (1) : nullptr, buffer.getNumSamples());
        return;
    }
    for (const auto meta : midi)
        if (meta.numBytes >= 3 && (meta.data[0] & 0xf0) == 0xb0 && meta.data[1] == 120)
            fxChain.flush();  // All Sound Off: ディレイとリバーブの余韻も止める
    // テンポに合わせた LFO: Key Sync が Off なら、再生中は曲の拍の位置に揺れを合わせる（小節の頭 = 押鍵したときの位置）
    if (const int tempo = (int) std::lround (lfoTempoRaw->load()); tempo > 0 && ! voiceParams.lfoSync && hostPpq >= 0.0)
        synth.setLfoPhase (hostPpq / LfoTempo::beats (tempo) + 0.5);

    const auto& synthMidi = applyArp (midi, buffer.getNumSamples(), arpOn);

    // ホストが prepareToPlay より大きいブロックを渡してきても処理できるよう分割する
    juce::dsp::AudioBlock<float> whole (buffer);
    for (int start = 0; start < buffer.getNumSamples(); start += maxChunk)
    {
        const int len = juce::jmin (maxChunk, buffer.getNumSamples() - start);
        auto chunk = whole.getSubBlock ((size_t) start, (size_t) len);
        renderChunk (chunk, synthMidi, start);
    }

    const int n = buffer.getNumSamples();
    gainSmoothed.setTargetValue (juce::Decibels::decibelsToGain (gainRaw->load() + volumeRaw->load()));
    volumeSmoothed.setTargetValue (juce::Decibels::decibelsToGain (volumeRaw->load()));
    masterSmoothed.setTargetValue (juce::Decibels::decibelsToGain (gainRaw->load()));
    fxChain.set (fxParams());

    if (fxChain.idle())
    {
        // エフェクトを通さない（今までと同じ計算）
        for (int i = 0; i < n; ++i)
        {
            const auto g = gainSmoothed.getNextValue();
            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                buffer.getWritePointer (ch)[i] *= g;
        }
        volumeSmoothed.skip (n);
        masterSmoothed.skip (n);
    }
    else
    {
        // Volume → エフェクト → Master（モノラル出力のときは左右を混ぜる）
        float* L = buffer.getNumChannels() > 0 ? buffer.getWritePointer (0) : nullptr;
        float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
        for (int i = 0; L != nullptr && i < n; ++i)
        {
            const float v = volumeSmoothed.getNextValue(), m = masterSmoothed.getNextValue();
            float l = L[i] * v, r = (R != nullptr ? R[i] : L[i]) * v;
            fxChain.process (l, r);
            if (R != nullptr)
            {
                L[i] = l * m;
                R[i] = r * m;
            }
            else
                L[i] = 0.5f * (l + r) * m;
        }
        gainSmoothed.skip (n);
    }

    // バイパス: 短くフェードして止め、余韻も空にする。戻すときもフェードで入る
    if (const float target = bypassed ? 0.0f : 1.0f; outGain != target)
    {
        for (int i = 0; i < n; ++i)
        {
            outGain = target > outGain ? juce::jmin (target, outGain + outGainStep) : juce::jmax (target, outGain - outGainStep);
            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                buffer.getWritePointer (ch)[i] *= outGain;
        }
        if (outGain <= 0.0f)
            silenceAll();
    }

    if (buffer.getNumChannels() > 0)
        scopeTap.push (buffer.getReadPointer (0), buffer.getNumChannels() > 1 ? buffer.getReadPointer (1) : nullptr, buffer.getNumSamples());
}

//==============================================================================
// アルペジエーター
void DiapasonProcessor::readArpSettings()
{
    auto geti = [] (const std::atomic<float>* a) { return (int) std::lround (a->load()); };
    auto& s = arpSettings;
    s.mode = geti (arpModeRaw);
    s.octaves = 1 + geti (arpOctRaw);
    s.stepBeats = ArpParam::rateBeats (geti (arpRateRaw));
    s.length = geti (arpLenRaw);
    s.swing = arpSwingRaw->load() * 0.01f;
    s.latch = arpLatchRaw->load() > 0.5f;
    s.bpm = getHostBpm();
    s.octaveKeys = voiceParams.tuning != nullptr ? voiceParams.tuning->keysPerPeriod() : 12;
    for (size_t k = 0; k < (size_t) ArpParam::kSteps; ++k)
    {
        auto& st = s.steps[k];
        st.vel = arpStepRaw[ArpParam::velocity][k]->load() * 0.01f;
        st.gate = arpStepRaw[ArpParam::gate][k]->load() * 0.01f;
        st.oct = geti (arpStepRaw[ArpParam::octave][k]);
        st.play = arpStepRaw[ArpParam::play][k]->load() > 0.5f;
    }
}

// 鍵とペダルをアルペジエーターに知らせる。戻り値: そのまま音源にも渡すか。emit はアルペジオの音をすぐ止めるとき
template <typename Emit>
bool DiapasonProcessor::trackKeys (const juce::MidiMessageMetadata& meta, bool arpOn, Emit&& emit)
{
    if (meta.numBytes < 3)
        return true;
    const int status = meta.data[0] & 0xf0, ch = (meta.data[0] & 0x0f) + 1, d1 = meta.data[1] & 0x7f, d2 = meta.data[2] & 0x7f;
    auto updatePedal = [this] { arp.setPedal (std::find (arpPedal.begin(), arpPedal.end(), true) != arpPedal.end()); };

    if (status == 0x90 && d2 > 0)
    {
        arp.keyDown (d1, (float) d2 / 127.0f, ch);
        directKeys[(size_t) ch].set ((size_t) d1, ! arpOn);
        return ! arpOn;
    }
    if (status == 0x80 || status == 0x90)
    {
        arp.keyUp (d1, ch);
        directKeys[(size_t) ch].reset ((size_t) d1);
        return ! arpOn;
    }
    if (status != 0xb0)
        return true;
    if (d1 == 64)
    {
        // アルペジエーターを入れているときは、ペダルで離した鍵も並びに残す（音を伸ばすのではなく）
        arpPedal[(size_t) ch] = d2 >= 64;
        updatePedal();
        return ! arpOn;
    }
    if (d1 == 120 || d1 == 123)  // 全部止める。押さえている鍵もペダルも忘れる（音源と同じ）
    {
        arp.releaseAll (emit);
        arp.reset();
        arpPedal.fill (false);
        for (auto& keys : directKeys)
            keys.reset();
    }
    else if (d1 == 121)
    {
        if (voiceParams.mpe && ch == 1)
            arpPedal.fill (false);
        else
            arpPedal[(size_t) ch] = false;
        updatePedal();
    }
    return true;
}

// 音源に渡す MIDI を作る。アルペジエーターを切っていれば、受け取ったものをそのまま返す
const juce::MidiBuffer& DiapasonProcessor::applyArp (const juce::MidiBuffer& midi, int numSamples, bool arpOn)
{
    if (numSamples <= 0)
        return midi;
    if (! arpOn && ! arpWasOn)
    {
        for (const auto meta : midi)
            trackKeys (meta, false, [] (int, bool, int, float, int) {});
        return midi;
    }

    arpMidi.clear();
    auto play = [this] (int at, bool on, int note, float velocity, int channel)
    {
        const auto status = (juce::uint8) ((on ? 0x90 : 0x80) | (channel - 1));
        const juce::uint8 bytes[] { status, (juce::uint8) note, (juce::uint8) (on ? juce::jlimit (1, 127, juce::roundToInt (velocity * 127.0f)) : 64) };
        arpMidi.addEvent (bytes, 3, at);
    };
    auto pedal = [this] (int channel, bool down)
    {
        const juce::uint8 bytes[] { (juce::uint8) (0xb0 | (channel - 1)), 64, (juce::uint8) (down ? 127 : 0) };
        arpMidi.addEvent (bytes, 3, 0);
    };

    if (arpOn != arpWasOn)
    {
        arpWasOn = arpOn;
        if (arpOn)
        {
            // 入れた: じかに鳴らしていた音を止めて、押さえている鍵からアルペジオを始める
            for (int ch = 1; ch <= 16; ++ch)
            {
                auto& keys = directKeys[(size_t) ch];
                for (int n = 0; keys.any() && n < 128; ++n)
                    if (keys[(size_t) n])
                    {
                        play (0, false, n, 0.0f, ch);
                        keys.reset ((size_t) n);
                    }
                if (arpPedal[(size_t) ch])
                    pedal (ch, false);
            }
            arp.holdPhysicalOnly();
        }
        else
        {
            // 切った: アルペジオの音を止めて、押さえている鍵をじかに鳴らす
            arp.releaseAll (play);
            for (int n = 0; n < 128; ++n)
                if (arp.isDown (n))
                {
                    play (0, true, n, arp.downVelocity (n), arp.downChannel (n));
                    directKeys[(size_t) arp.downChannel (n)].set ((size_t) n);
                }
            for (int ch = 1; ch <= 16; ++ch)
                if (arpPedal[(size_t) ch])
                    pedal (ch, true);
        }
    }

    int pos = 0;
    auto runTo = [&] (int t)
    {
        if (arpOn && t > pos)
        {
            const int base = pos;
            arp.advance (t - pos, [&] (int offset, bool on, int note, float velocity, int channel) { play (base + offset, on, note, velocity, channel); });
        }
        pos = juce::jmax (pos, t);
    };
    for (const auto meta : midi)
    {
        const int t = juce::jlimit (0, numSamples - 1, meta.samplePosition);
        runTo (t);
        if (trackKeys (meta, arpOn, [&] (int, bool on, int note, float velocity, int channel) { play (t, on, note, velocity, channel); }))
            arpMidi.addEvent (meta.data, meta.numBytes, t);
    }
    runTo (numSamples);
    arpStepShown.store (arpOn ? arp.getCurrentStep() : -1, std::memory_order_relaxed);
    return arpMidi;
}

void DiapasonProcessor::resetArpSteps()
{
    beginStep (false);
    for (int lane = 0; lane < ArpParam::kLanes; ++lane)
        for (int k = 0; k < ArpParam::kSteps; ++k)
            if (auto* p = apvts.getParameter (ArpParam::stepId (lane, k)))
                p->setValueNotifyingHost (p->getDefaultValue());
    endStep();
}

// 2倍のサンプルレートでシンセを鳴らし、フィルターをかけて元のレートに戻す（FMの折り返しノイズ対策）
void DiapasonProcessor::renderChunk (juce::dsp::AudioBlock<float>& block, const juce::MidiBuffer& midi, int startSample)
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

juce::AudioProcessorEditor* DiapasonProcessor::createEditor()
{
    return new DiapasonEditor (*this);
}

void DiapasonProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("pcKeyOctave", pcKeyOctave.load(), nullptr);
    state.setProperty ("syxOscDigital", syxOscDigital, nullptr);
    state.setProperty ("miniScope", miniScopeShown.load(), nullptr);
    state.setProperty ("scope3D", scope3D.load(), nullptr);
    state.setProperty ("miniKeyboard", miniKeyboardShown.load(), nullptr);
    if (uiScale.load() > 0.0f)
        state.setProperty ("uiScale", uiScale.load(), nullptr);
    state.setProperty ("voiceInfo", juce::JSON::toString (VoiceFile::infoToVar (getVoiceInfo()), true), nullptr);
    state.setProperty ("voiceFile", getVoiceFile().getFullPathName(), nullptr);
    state.setProperty ("voiceModified", isVoiceModified(), nullptr);
    state.setProperty ("factoryProgram", currentProgram.load(), nullptr);
    if (! tuningSettings.isDefault() || tuningSettings.root != 0)
        state.setProperty ("tuning", juce::JSON::toString (tuningSettings.toVar(), true), nullptr);
    else
        state.removeProperty ("tuning", nullptr);  // 前に読んだ状態に残っている分を消す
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

void DiapasonProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            pcKeyOctave = juce::jlimit (0, 9, (int) state.getProperty ("pcKeyOctave", 5));
            syxOscDigital = (bool) state.getProperty ("syxOscDigital", false);
            miniScopeShown = (bool) state.getProperty ("miniScope", true);
            scope3D = (bool) state.getProperty ("scope3D", false);
            miniKeyboardShown = (bool) state.getProperty ("miniKeyboard", defaultMiniKeyboardShown());
            if (state.hasProperty ("uiScale"))
                uiScale = (float) state.getProperty ("uiScale");
            // 番号だけ戻す（音は保存した値のまま）。後回しの切り替えは取り消す
            pendingProgram = -1;
            pendingMpe = -1;
            currentProgram = juce::jlimit (0, getNumPrograms() - 1, (int) state.getProperty ("factoryProgram", 0));
            {
                juce::String tuningError;
                if (! setTuning (Tuning::Settings::fromVar (juce::JSON::parse (state.getProperty ("tuning", {}).toString())), tuningError))
                    setTuning (Tuning::Settings(), tuningError);
            }

            if (state.hasProperty ("syxData"))
            {
                juce::MemoryBlock mb;
                juce::String msg;
                if (mb.fromBase64Encoding (state.getProperty ("syxData").toString())
                    && loadSyx (mb, state.getProperty ("syxName").toString(), msg))
                    bankVoiceIndex = state.getProperty ("syxVoice", -1);
            }
            else if (! bankVoices.empty())
            {
                bankVoices.clear();
                bankData.reset();
                bankName.clear();
                bankVoiceIndex = -1;
                ++bankVersion;
            }
            // 今の音色の情報（古い状態にはないので、.syx の音色名か Init にする）
            VoiceFile::Info info;
            juce::File file;
            bool modified = false;
            if (state.hasProperty ("voiceInfo"))
            {
                info = VoiceFile::infoFromVar (juce::JSON::parse (state.getProperty ("voiceInfo").toString()));
                if (const auto path = state.getProperty ("voiceFile").toString(); juce::File::isAbsolutePath (path))
                    file = juce::File (path);
                modified = (bool) state.getProperty ("voiceModified", false);
            }
            else if (juce::isPositiveAndBelow (bankVoiceIndex, (int) bankVoices.size()))
            {
                info.name = DX7Sysex::voiceName (bankVoices[(size_t) bankVoiceIndex]).trim();
                info.sourceBank = bankName;
                info.sourceVoice = bankVoiceIndex + 1;
            }

            for (auto key : { "program", "pcKeyOctave", "syxOscDigital", "miniScope", "syxData", "syxName", "syxVoice",
                              "voiceInfo", "voiceFile", "voiceModified", "factoryProgram", "uiScale", "scope3D" })
                state.removeProperty (key, nullptr);

            apvts.replaceState (state);
            // 値を段階にきっちり合わせ直す。replaceState は「段階に丸めると同じ値」なら書き戻さないので、
            // On / Off に 0.885 のような値が入っていると、そのまま残ってしまう（音は同じでも、DAW が読む値が保存時と違う）
            for (auto* p : getParameters())
                if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
                {
                    const float v = rp->getValue();
                    const float snapped = rp->convertTo0to1 (rp->convertFrom0to1 (v));
                    if (v != snapped)
                        rp->setValueNotifyingHost (snapped);
                }
            setCurrentVoice (info, file, modified);
        }
    clearHistory();  // 別のプロジェクト・状態の履歴は持ち越さない
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DiapasonProcessor();
}

//==============================================================================
// 元に戻す / やり直し
DiapasonProcessor::~DiapasonProcessor()
{
    stopTimer();
    for (auto* p : getParameters())
        p->removeListener (this);
}

std::vector<float> DiapasonProcessor::allParameterValues() const
{
    std::vector<float> v;
    for (auto* p : getParameters())
        v.push_back (p->getValue());
    return v;
}

DiapasonProcessor::VoiceIdentity DiapasonProcessor::currentIdentity() const
{
    const juce::ScopedLock sl (voiceLock);
    return { voiceInfo, voiceFile, voiceSnapshot, voiceModifiedFlag, bankVoiceIndex, bankVersion };
}

void DiapasonProcessor::restoreIdentity (const VoiceIdentity& id)
{
    {
        const juce::ScopedLock sl (voiceLock);
        voiceInfo = id.info;
        voiceFile = id.file;
        voiceSnapshot = id.snapshot;
        voiceModifiedFlag = id.modifiedFlag;
    }
    bankVoiceIndex = id.bankVersion == bankVersion ? id.bankVoiceIndex : -1;  // 別の .syx を読んだ後なら選択は外す
    ++voiceVersion;
}

void DiapasonProcessor::beginStep (bool voiceChange)
{
    if (applyingHistory)
        return;
    if (stepDepth++ == 0)
    {
        stepStartValues = allParameterValues();
        stepStartIdentity = currentIdentity();
        stepVoiceChange = false;
    }
    stepVoiceChange = stepVoiceChange || voiceChange;
}

void DiapasonProcessor::endStep()
{
    if (applyingHistory || stepDepth == 0 || --stepDepth > 0)
        return;
    HistoryStep step;
    const auto values = allParameterValues();
    for (size_t i = 0; i < values.size() && i < stepStartValues.size(); ++i)
        if (std::abs (values[i] - stepStartValues[i]) > 1.0e-6f)
            step.changes.push_back ({ (int) i, stepStartValues[i], values[i] });
    step.voiceChange = stepVoiceChange;
    if (step.voiceChange)
    {
        step.before = std::move (stepStartIdentity);
        step.after = currentIdentity();
    }
    else if (step.changes.empty())
    {
        return;  // 触っただけで値が変わらなかった
    }
    undoSteps.push_back (std::move (step));
    if (undoSteps.size() > kMaxHistory)
        undoSteps.erase (undoSteps.begin());
    redoSteps.clear();
    ++historyVersion;
}

void DiapasonProcessor::parameterGestureChanged (int, bool gestureIsStarting)
{
    // 画面の操作だけを記録する（DAW のオートメーションなど、別のスレッドからのものは除く）
    if (! juce::MessageManager::existsAndIsCurrentThread())
        return;
    if (gestureIsStarting)
        beginStep (false);
    else
        endStep();
}

void DiapasonProcessor::applyStep (const HistoryStep& step, bool backwards)
{
    const juce::ScopedValueSetter<bool> guard (applyingHistory, true);
    const auto& params = getParameters();
    for (const auto& c : step.changes)
        if (auto* p = params[c.index])
        {
            p->beginChangeGesture();  // DAW のオートメーションの記録にも残す
            p->setValueNotifyingHost (backwards ? c.before : c.after);
            p->endChangeGesture();
        }
    if (step.voiceChange)
        restoreIdentity (backwards ? step.before : step.after);
}

bool DiapasonProcessor::undo()
{
    if (undoSteps.empty() || stepDepth > 0)
        return false;
    auto step = std::move (undoSteps.back());
    undoSteps.pop_back();
    applyStep (step, true);
    redoSteps.push_back (std::move (step));
    ++historyVersion;
    return true;
}

bool DiapasonProcessor::redo()
{
    if (redoSteps.empty() || stepDepth > 0)
        return false;
    auto step = std::move (redoSteps.back());
    redoSteps.pop_back();
    applyStep (step, false);
    undoSteps.push_back (std::move (step));
    ++historyVersion;
    return true;
}

void DiapasonProcessor::clearHistory()
{
    undoSteps.clear();
    redoSteps.clear();
    stepDepth = 0;
    ++historyVersion;
}
