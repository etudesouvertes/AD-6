#include "FMVoice.h"

namespace
{
// 指数FM: 変調指数(rad) 1あたりのオクターブ数
constexpr double kExpOctavesPerIndex = 0.25;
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
}

// 出力レベル＋レベルスケーリング＋ベロシティ（DX7と同じ計算）
int FMVoice::outLevelFor (size_t op) const
{
    const int lv = std::min (127, DX7::scaleOutLevel (params.ops[op].level) + levelScaling[op]);
    return std::max (0, (lv << 5) + velOffset[op]);
}

void FMVoice::updateEnvelopes()
{
    for (size_t i = 0; i < 6; ++i)
    {
        const auto& o = params.ops[i];
        envs[i].setParameters (o.rates, o.levels, outLevelFor (i), rateScaling[i]);
    }
}

void FMVoice::startNote (int midiNote, float vel, juce::SynthesiserSound*, int pitchWheel)
{
    playedNote = juce::jlimit (0, 127, midiNote + params.transpose);
    midiVelocity = juce::jlimit (0, 127, juce::roundToInt (vel * 127.0f));
    setBend (pitchWheel);
    fbHist[0] = fbHist[1] = 0.0f;
    pitchEnvState = params.pitchEnvAmt;

    for (size_t i = 0; i < 6; ++i)
    {
        const auto& o = params.ops[i];
        levelScaling[i] = DX7::scaleLevel (playedNote, o.breakPoint, o.leftDepth, o.rightDepth, o.leftCurve, o.rightCurve);
        velOffset[i]    = DX7::scaleVelocity (midiVelocity, o.velSens);
        rateScaling[i]  = DX7::scaleRate (playedNote, o.rateScale);
        ops[i].noteOn (params.drift, params.keySync);
    }
    updateEnvelopes();
    for (auto& e : envs)
        e.noteOn();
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
    const double noteHz = juce::MidiMessage::getMidiNoteInHertz (playedNote);

    // ブロック中は固定の値
    std::array<double, 6> nominalHz {};
    std::array<bool, 6> followsPitch {};
    for (size_t i = 0; i < 6; ++i)
    {
        const auto& o = p.ops[i];
        const double detune = std::exp2 (DX7::detuneCents (noteHz, o.detune) / 1200.0);
        if (o.fixed)
        {
            nominalHz[i] = DX7::fixedHz (o.coarse, o.fine) * detune;
        }
        else
        {
            const double ratio = (o.coarse == 0 ? 0.5 : (double) o.coarse) * (1.0 + o.fine / 100.0);
            nominalHz[i] = noteHz * bendRatio * ratio * detune;
        }
        followsPitch[i] = ! o.fixed;
    }
    const double fbAmount = DX7::feedbackIndex (p.feedback);
    const float outGain = 0.2f / std::sqrt ((float) alg.numCarriers);
    const double pitchEnvCoef = std::exp (-6.907755 / (std::max (0.001f, p.pitchEnvDecay) * getSampleRate()));

    for (int n = 0; n < numSamples; ++n)
    {
        std::array<double, 6> modHz {};   // 線形FM用: 周波数偏移(Hz)
        std::array<double, 6> modIdx {};  // 指数FM用: 変調指数(rad)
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
            const double hz = nominalHz[ui] * (followsPitch[ui] ? pitchRatio : 1.0) * ops[ui].nextDriftRatio (p.drift);

            // このオペレーターに入る変調の合計
            double devHz = 0.0, devIdx = 0.0;
            for (size_t src = 0; src < 6; ++src)
            {
                if ((alg.modMask[ui] >> src) & 1u)
                {
                    devHz += modHz[src];
                    devIdx += modIdx[src];
                }
            }
            if (i == alg.fbDst && fbAmount > 0.0)
            {
                const double y = 0.5 * (fbHist[0] + fbHist[1]) * fbAmount;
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
            const float amp = envs[ui].next();
            const float y = ops[ui].tick (instHz * invSr, o.shape, o.drive) * amp;

            // 変調指数 = 振幅 × 4π。モジュレーター周波数に比例した偏移にすることで位相変調(DX7)と同じ効き方になる
            modIdx[ui] = y * DX7::kMaxModIndex;
            modHz[ui] = modIdx[ui] * hz;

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
