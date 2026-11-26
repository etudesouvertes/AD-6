#pragma once

#include <juce_core/juce_core.h>
#include <cmath>

// アナログVCO風のオペレーター。
// - 位相は負方向にも進める（スルーゼロFM対応）
// - 波形: サイン波 ⇔ 三角波（アナログVCOのサイン波は三角波を整形して作るため、その中間も出せる）
//         ⇔ のこぎり波（三角波の頂点を片側へずらしていく。スロープ可変の三角波）
// - ドリフト: ローパスをかけたノイズによるゆっくりしたピッチの揺らぎ＋ノートごとの固定ずれ
// - ドライブ: tanh による飽和
class AnalogOperator
{
public:
    void prepare (double sampleRate, juce::int64 seed)
    {
        rng.setSeed (seed);
        // ドリフトは kDriftInterval サンプルごとに更新（揺れの速さ 約0.7Hz）
        const double updateRate = sampleRate / kDriftInterval;
        driftCoef = std::exp (-juce::MathConstants<double>::twoPi * 0.7 / updateRate);
        driftNorm = std::sqrt ((1.0 + driftCoef) / (1.0 - driftCoef)) * std::sqrt (3.0);
        driftState = 0.0;
        driftCounter = 0;
        driftRatio = 1.0;
    }

    // 発音時に呼ぶ。keySync = true なら位相を0から、false なら前の位相のまま鳴らし続ける（フリーラン）。
    // randomPhase = true なら位相を乱数で決める（ユニゾンで重ねた音の出だしを揃えないため）
    void noteOn (float driftAmount, bool keySync, bool randomPhase = false)
    {
        if (randomPhase)
            phase = rng.nextDouble();
        else if (keySync)
            phase = 0.0;
        staticCents = (rng.nextDouble() * 2.0 - 1.0) * kStaticCents * driftAmount;
        driftCounter = 0;
    }

    // 周波数に掛ける揺らぎの倍率。1サンプルに1回呼ぶ
    double nextDriftRatio (float driftAmount)
    {
        if (driftCounter-- <= 0)
        {
            driftCounter = kDriftInterval - 1;
            const double white = rng.nextDouble() * 2.0 - 1.0;
            driftState = driftCoef * driftState + (1.0 - driftCoef) * white;
            const double cents = staticCents + driftState * driftNorm * kDriftCents * driftAmount;
            driftRatio = std::exp2 (cents / 1200.0);
        }
        return driftRatio;
    }

    // デジタル（DX7方式）: 純粋なサイン波に位相変調をかける。phaseOffset はラジアン
    float tickPM (double inc, double phaseOffset)
    {
        const double p = phase;
        phase += inc;
        phase -= std::floor (phase);
        return (float) std::sin (juce::MathConstants<double>::twoPi * p + phaseOffset);
    }

    // inc: 1サンプルあたりの位相増分（周波数 / サンプルレート）。負の値も可
    // phaseOffset: 波形の読み出し位置のずれ（ラジアン）。位相フィードバックに使う
    float tick (double inc, float shape, float drive, double phaseOffset = 0.0)
    {
        double p = phase;
        phase += inc;
        phase -= std::floor (phase);
        if (phaseOffset != 0.0)
        {
            p += phaseOffset / juce::MathConstants<double>::twoPi;
            p -= std::floor (p);
        }

        return waveAt (p, shape, drive, inc);
    }

    // 位相 p（0〜1）での波形の値。音と画面の図で同じ計算を使う
    // shape: 0 = サイン波、1 = 三角波、2 = のこぎり波
    // inc: 1 サンプルの位相の進み（図では 0）。のこぎり波寄りの急な下りを、高い音ほど少し緩めて折り返しを減らす
    static float waveAt (double p, float shape, float drive, double inc = 0.0)
    {
        float out;
        if (shape <= 1.0f)
        {
            const float s = (float) std::sin (juce::MathConstants<double>::twoPi * p);
            double tp = p + 0.75;
            tp -= std::floor (tp);
            const float t = (float) (4.0 * std::abs (tp - 0.5) - 1.0);
            out = s + (t - s) * shape;
        }
        else
        {
            // 上り（長さ r）で -1 → +1、下り（長さ fall = 1 - r）で +1 → -1。p = 0 で 0 から上る（サイン波と同じ向き）
            // shape 1 → 2 で下りを 0.5 → 0 に縮める
            const double k = std::min (1.0, (double) shape - 1.0);
            const double fall = std::min (0.5, std::max (0.5 * (1.0 - k), kMinFallSamples * std::abs (inc)));
            const double r = 1.0 - fall;
            double q = p + 0.5 * r;
            q -= std::floor (q);
            out = q < r ? (float) (2.0 * q / r - 1.0) : (float) (1.0 - 2.0 * (q - r) / fall);
        }

        if (drive > 0.0f)
        {
            const float g = 1.0f + drive * 5.0f;
            out = std::tanh (g * out) / std::tanh (g);
        }
        return out;
    }

private:
    static constexpr double kMinFallSamples = 2.0; // のこぎり波の下りは、少なくともこのサンプル数ぶんの長さにする
    static constexpr int    kDriftInterval = 32;
    static constexpr double kDriftCents    = 6.0; // 揺らぎの幅（セント, 1σ程度）
    static constexpr double kStaticCents   = 4.0; // ノートごとの固定ずれの最大幅

    double phase = 0.0;
    double driftCoef = 0.0, driftNorm = 1.0, driftState = 0.0, driftRatio = 1.0;
    double staticCents = 0.0;
    int driftCounter = 0;
    juce::Random rng;
};
