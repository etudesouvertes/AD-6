#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include "AnalogOperator.h"
#include "Algorithms.h"
#include "Envelope.h"

enum class FMMode { LinearThroughZero = 0, LinearClipped, Exponential };

struct OpParams
{
    float ratio = 1.0f;      // coarse × (1 + fine/100)
    float detuneCents = 0.0f;
    float level = 0.0f;      // 0〜99（DX7と同じ目盛り）
    float velSens = 0.0f;    // 0〜7
    float attack = 0.001f, decay = 0.3f, sustain = 1.0f, release = 0.3f;
    float shape = 0.0f, drive = 0.0f;
};

// ブロックごとに読み出すパラメーターの値
struct VoiceParams
{
    std::array<OpParams, 6> ops {};
    int algorithm = 0;       // 0〜31
    float feedback = 0.0f;   // 0〜7
    FMMode mode = FMMode::LinearThroughZero;
    float drift = 0.3f;
    float pitchEnvAmt = 0.0f;    // 発音直後のピッチのずれ（半音）
    float pitchEnvDecay = 0.1f;  // 0に戻るまでの時間（秒）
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
    FMVoice (const VoiceParams& p, int voiceIndex) : params (p), seedBase (voiceIndex * 7919 + 1) {}

    bool canPlaySound (juce::SynthesiserSound* s) override { return dynamic_cast<FMSound*> (s) != nullptr; }
    void startNote (int midiNote, float velocity, juce::SynthesiserSound*, int pitchWheel) override;
    void stopNote (float, bool allowTailOff) override;
    void pitchWheelMoved (int value) override;
    void controllerMoved (int, int) override {}
    void renderNextBlock (juce::AudioBuffer<float>&, int startSample, int numSamples) override;
    void setCurrentPlaybackSampleRate (double sr) override;

private:
    void setBend (int wheel) { bendRatio = std::exp2 ((wheel - 8192) / 8192.0 * 2.0 / 12.0); }
    void updateEnvelopes();

    const VoiceParams& params;
    const int seedBase;

    std::array<AnalogOperator, 6> ops;
    std::array<Envelope, 6> envs;
    std::array<float, 6> ampState {};   // Levelの変化を滑らかにする
    float ampSmoothCoef = 0.0f;
    std::array<float, 6> velGain {};
    float fbHist[2] {};
    double noteHz = 440.0, bendRatio = 1.0;
    float velocity = 1.0f;
    double pitchEnvState = 0.0;  // 現在のピッチのずれ（半音）
};
