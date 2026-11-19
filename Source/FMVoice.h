#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include "AnalogOperator.h"
#include "Algorithms.h"
#include "DX7Envelope.h"

enum class FMMode { LinearThroughZero = 0, LinearClipped, Exponential };

struct OpParams
{
    bool fixed = false;
    int coarse = 1, fine = 0, detune = 0;
    int level = 0, velSens = 0;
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
    float pitchEnvAmt = 0.0f;    // 発音直後のピッチのずれ（半音）
    float pitchEnvDecay = 0.1f;  // 0に戻るまでの時間（秒）
    int transpose = 0;           // 半音
    bool keySync = true;         // 発音ごとにオシレーターの位相を0に戻す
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
    int outLevelFor (size_t op) const;
    void updateEnvelopes();

    const VoiceParams& params;
    const int seedBase;

    std::array<AnalogOperator, 6> ops;
    std::array<DX7Envelope, 6> envs;
    std::array<int, 6> levelScaling {}, velOffset {}, rateScaling {};
    float fbHist[2] {};
    int playedNote = 60;   // トランスポーズ後のノート番号
    int midiVelocity = 100;
    double bendRatio = 1.0;
    double pitchEnvState = 0.0;  // 現在のピッチのずれ（半音）
};
