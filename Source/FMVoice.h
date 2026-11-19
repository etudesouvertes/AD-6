#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include "AnalogOperator.h"
#include "Algorithms.h"
#include "DX7Envelope.h"
#include "Modulation.h"

enum class FMMode { LinearThroughZero = 0, LinearClipped, Exponential };

struct OpParams
{
    bool fixed = false;
    int coarse = 1, fine = 0, detune = 0;
    int level = 0, velSens = 0, ams = 0;
    std::array<int, 4> rates { 99, 99, 99, 99 }, levels { 99, 99, 99, 0 };
    int rateScale = 0, breakPoint = 39, leftDepth = 0, rightDepth = 0, leftCurve = 0, rightCurve = 0;
    float shape = 0.0f, drive = 0.0f;
};

// ブロックごとに読み出すパラメーターの値
struct VoiceParams
{
    std::array<OpParams, 6> ops {};
    int algorithm = 0;       // 0〜31
    int feedback = 0;        // 0〜7
    FMMode mode = FMMode::LinearThroughZero;
    float drift = 0.3f;
    int transpose = 0;           // 半音
    bool keySync = true;         // 発音ごとにオシレーターの位相を0に戻す

    // LFO
    int lfoSpeed = 35, lfoDelay = 0, lfoPmd = 0, lfoAmd = 0, lfoWave = 0, pms = 3;
    bool lfoSync = true;

    // ピッチエンベロープ
    std::array<int, 4> pegRates { 99, 99, 99, 99 }, pegLevels { 50, 50, 50, 50 };

    // モジュレーションホイールの深さ（0〜99）
    int mwPitch = 50, mwAmp = 0;
};

class FMSound final : public juce::SynthesiserSound
{
public:
    bool appliesToNote (int) override { return true; }
    bool appliesToChannel (int) override { return true; }
};

// 6オペレーターのFMボイス
class FMVoice final : public juce::SynthesiserVoice
{
public:
    FMVoice (const VoiceParams& p, ModFeed& f, int voiceIndex) : params (p), feed (f), seedBase (voiceIndex * 7919 + 1) {}

    bool canPlaySound (juce::SynthesiserSound* s) override { return dynamic_cast<FMSound*> (s) != nullptr; }
    void startNote (int midiNote, float velocity, juce::SynthesiserSound*, int pitchWheel) override;
    void stopNote (float, bool allowTailOff) override;
    void pitchWheelMoved (int value) override;
    void controllerMoved (int, int) override {}
    void renderNextBlock (juce::AudioBuffer<float>&, int startSample, int numSamples) override;
    void setCurrentPlaybackSampleRate (double sr) override;

private:
    void setBend (int wheel) { bendRatio = std::exp2 ((wheel - 8192) / 8192.0 * 2.0 / 12.0); }
    int outLevelFor (size_t op) const;
    void updateEnvelopes();

    const VoiceParams& params;
    ModFeed& feed;
    const int seedBase;

    std::array<AnalogOperator, 6> ops;
    std::array<DX7Envelope, 6> envs;
    DX7PitchEnvelope pitchEnv;
    std::array<int, 6> levelScaling {}, velOffset {}, rateScaling {};
    float fbHist[2] {};
    int playedNote = 60;   // トランスポーズ後のノート番号
    int midiVelocity = 100;
    double bendRatio = 1.0;
    double lfoDelayState = 0.0;  // LFOディレイの進み（0〜1、発音ごとにリセット）
};

// LFOとモジュレーションホイールを全ボイスへ配るシンセ本体
class FMSynth final : public juce::Synthesiser
{
public:
    explicit FMSynth (const VoiceParams& p) : params (p) {}

    ModFeed& getFeed() { return feed; }

    void prepareModulation (double newSampleRate, int maxSamples)
    {
        feed.lfo.setSampleRate (newSampleRate);
        feed.lfoValues.assign ((size_t) juce::jmax (1, maxSamples), 0.5f);
    }

    void handleController (int channel, int controller, int value) override
    {
        if (controller == 1)
            feed.modWheel = (float) value / 127.0f;
        juce::Synthesiser::handleController (channel, controller, value);
    }

protected:
    void renderVoices (juce::AudioBuffer<float>& buffer, int startSample, int numSamples) override
    {
        if ((int) feed.lfoValues.size() < numSamples)
            feed.lfoValues.resize ((size_t) numSamples); // 通常は起きない（prepareModulationで確保済み）

        feed.lfo.setParameters (params.lfoSpeed, params.lfoWave, params.lfoSync);
        for (int i = 0; i < numSamples; ++i)
            feed.lfoValues[(size_t) i] = feed.lfo.next();

        juce::Synthesiser::renderVoices (buffer, startSample, numSamples);
    }

private:
    const VoiceParams& params;
    ModFeed feed;
};
