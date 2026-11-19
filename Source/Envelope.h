#pragma once

#include <cmath>
#include <algorithm>

// ADSRエンベロープ。アタックは直線、ディケイ/リリースは指数カーブ（DX7やアナログEGに近い減衰）。
// 時間は「約-60dBまで下がる時間」。
class Envelope
{
public:
    void setSampleRate (double s) { sr = s; }

    void setParameters (float attack, float decay, float sustainLevel, float release)
    {
        attackInc   = 1.0 / (std::max (attack, 1.0e-4f) * sr);
        decayCoef   = std::exp (-kT60 / (std::max (decay, 1.0e-3f) * sr));
        releaseCoef = std::exp (-kT60 / (std::max (release, 1.0e-3f) * sr));
        sustain     = sustainLevel;
    }

    void noteOn()  { stage = Stage::Attack; }  // 現在値から立ち上げる（再トリガー時のクリック防止）
    void noteOff() { if (stage != Stage::Idle) stage = Stage::Release; }
    void reset()   { stage = Stage::Idle; value = 0.0; }
    bool isActive() const { return stage != Stage::Idle; }

    float next()
    {
        switch (stage)
        {
            case Stage::Attack:
                value += attackInc;
                if (value >= 1.0) { value = 1.0; stage = Stage::Decay; }
                break;
            case Stage::Decay:
                value = sustain + (value - sustain) * decayCoef;
                if (sustain <= 0.0 && value < kSilence) reset();
                break;
            case Stage::Release:
                value *= releaseCoef;
                if (value < kSilence) reset();
                break;
            case Stage::Idle:
                break;
        }
        return (float) value;
    }

private:
    enum class Stage { Idle, Attack, Decay, Release };
    static constexpr double kT60 = 6.907755; // ln(1000)
    static constexpr double kSilence = 1.0e-4;

    Stage stage = Stage::Idle;
    double sr = 44100.0, value = 0.0;
    double attackInc = 0.0, decayCoef = 0.0, releaseCoef = 0.0, sustain = 1.0;
};
