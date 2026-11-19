#include "FMVoice.h"

namespace
{
// DX7の出力レベル(0〜99)を振幅へ。1目盛り約0.75dB、0は無音
float levelToAmp (float level)
{
    if (level <= 0.0f)
        return 0.0f;
    return std::pow (10.0f, -(99.0f - level) * 0.75f / 20.0f);
}

// レベル99のモジュレーターが与える変調指数（DX7のおよその最大値）
constexpr float kMaxIndex = 8.0f;
// フィードバック7のときの変調指数
constexpr float kMaxFeedback = 1.2f;
// 指数FM: 変調指数1あたりのオクターブ数
constexpr float kExpOctavesPerIndex = 0.25f;
} // namespace

void FMVoice::setCurrentPlaybackSampleRate (double sr)
{
    SynthesiserVoice::setCurrentPlaybackSampleRate (sr);
    if (sr <= 0.0)
        return;

    for (size_t i = 0; i < 6; ++i)
    {
        ops[i].prepare (sr, seedBase * 8 + (int) i);
        envs[i].setSampleRate (sr);
    }
    ampSmoothCoef = 1.0f - (float) std::exp (-1.0 / (0.005 * sr)); // 約5ms
}

void FMVoice::updateEnvelopes()
{
    for (size_t i = 0; i < 6; ++i)
    {
        const auto& o = params.ops[i];
        envs[i].setParameters (o.attack, o.decay, o.sustain, o.release);
    }
}

void FMVoice::startNote (int midiNote, float vel, juce::SynthesiserSound*, int pitchWheel)
{
    noteHz = juce::MidiMessage::getMidiNoteInHertz (midiNote);
    setBend (pitchWheel);
    velocity = vel;
    fbHist[0] = fbHist[1] = 0.0f;
    pitchEnvState = params.pitchEnvAmt;

    updateEnvelopes();
    for (size_t i = 0; i < 6; ++i)
    {
        const auto sens = params.ops[i].velSens / 7.0f;
        velGain[i] = 1.0f - sens * (1.0f - velocity);
        ampState[i] = levelToAmp (params.ops[i].level) * velGain[i];
        ops[i].noteOn (params.drift);
        envs[i].reset();
        envs[i].noteOn();
    }
}

void FMVoice::stopNote (float, bool allowTailOff)
{
    for (auto& e : envs)
        e.noteOff();

    if (! allowTailOff)
    {
        for (auto& e : envs)
            e.reset();
        clearCurrentNote();
    }
}

void FMVoice::pitchWheelMoved (int value)
{
    setBend (value);
}

void FMVoice::renderNextBlock (juce::AudioBuffer<float>& out, int startSample, int numSamples)
{
    if (! isVoiceActive())
        return;

    updateEnvelopes();

    const auto& p = params;
    const auto& alg = AlgorithmTable::get()[(size_t) juce::jlimit (0, 31, p.algorithm)];
    const double invSr = 1.0 / getSampleRate();
    const double f0 = noteHz * bendRatio;

    // ブロック中は固定の値
    std::array<double, 6> nominalHz {};
    std::array<float, 6> amp {};
    for (size_t i = 0; i < 6; ++i)
    {
        const auto& o = p.ops[i];
        nominalHz[i] = f0 * o.ratio * std::exp2 (o.detuneCents / 1200.0);
        amp[i] = levelToAmp (o.level) * velGain[i];
    }
    const float fbAmount = p.feedback / 7.0f * kMaxFeedback;
    const float outGain = 0.3f / std::sqrt ((float) alg.numCarriers);
    const double pitchEnvCoef = std::exp (-6.907755 / (std::max (0.001f, p.pitchEnvDecay) * getSampleRate()));

    for (int n = 0; n < numSamples; ++n)
    {
        std::array<double, 6> modHz {};   // 線形FM用: 周波数偏移(Hz)
        std::array<float, 6> modIdx {};   // 指数FM用: 変調指数
        float mix = 0.0f;

        // ピッチエンベロープ（指数的に0へ戻る）
        double pitchRatio = 1.0;
        if (pitchEnvState != 0.0)
        {
            pitchRatio = std::exp2 (pitchEnvState / 12.0);
            pitchEnvState *= pitchEnvCoef;
            if (std::abs (pitchEnvState) < 1.0e-4)
                pitchEnvState = 0.0;
        }

        for (int i = 5; i >= 0; --i)
        {
            const auto ui = (size_t) i;
            const double hz = nominalHz[ui] * pitchRatio * ops[ui].nextDriftRatio (p.drift);

            // このオペレーターに入る変調の合計
            double devHz = 0.0;
            float devIdx = 0.0f;
            for (size_t src = 0; src < 6; ++src)
            {
                if ((alg.modMask[ui] >> src) & 1u)
                {
                    devHz += modHz[src];
                    devIdx += modIdx[src];
                }
            }
            if (i == alg.fbDst && fbAmount > 0.0f)
            {
                const float y = 0.5f * (fbHist[0] + fbHist[1]) * fbAmount;
                devHz += y * hz;
                devIdx += y;
            }

            double instHz = 0.0;
            switch (p.mode)
            {
                case FMMode::LinearThroughZero: instHz = hz + devHz; break;
                case FMMode::LinearClipped:     instHz = std::max (0.0, hz + devHz); break;
                case FMMode::Exponential:       instHz = hz * std::exp2 (kExpOctavesPerIndex * devIdx); break;
            }

            const auto& o = p.ops[ui];
            const float env = envs[ui].next();
            ampState[ui] += (amp[ui] - ampState[ui]) * ampSmoothCoef;
            const float raw = ops[ui].tick (instHz * invSr, o.shape, o.drive);
            const float y = raw * env * ampState[ui];

            // モジュレーターの周波数に比例した偏移にすることで、DX7と同じ感覚の変調量になる
            modIdx[ui] = y * kMaxIndex;
            modHz[ui] = (double) modIdx[ui] * hz;

            if (i == alg.fbSrc)
            {
                fbHist[1] = fbHist[0];
                fbHist[0] = y;
            }
            if ((alg.carrierMask >> ui) & 1u)
                mix += y;
        }

        const float s = mix * outGain;
        for (int ch = 0; ch < out.getNumChannels(); ++ch)
            out.addSample (ch, startSample + n, s);

        // キャリアのエンベロープがすべて終わったら発音終了
        bool anyCarrierActive = false;
        for (size_t i = 0; i < 6; ++i)
            if (((alg.carrierMask >> i) & 1u) && envs[i].isActive())
                anyCarrierActive = true;

        if (! anyCarrierActive)
        {
            for (auto& e : envs)
                e.reset();
            clearCurrentNote();
            break;
        }
    }
}
