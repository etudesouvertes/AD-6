#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

// DX7の各種スケーリング。公開されているDX7エンジン(MSFA)の解析結果に基づく。
// 「レベル単位」: 256 = 1オクターブ(約6.02dB)の対数単位。出力レベル1目盛り = 32単位 = 0.75dB。
namespace DX7
{
// 出力レベル(0〜99) → 内部レベル(0〜127)
inline int scaleOutLevel (int level)
{
    static constexpr std::uint8_t lut[] = { 0, 5, 9, 13, 17, 20, 23, 25, 27, 29, 31, 33, 35, 37, 39, 41, 42, 43, 45, 46 };
    level = std::clamp (level, 0, 99);
    return level >= 20 ? 28 + level : lut[level];
}

// ベロシティ感度(0〜7) → レベル単位の加算値
inline int scaleVelocity (int velocity, int sensitivity)
{
    static constexpr std::uint8_t data[64] = {
        0, 70, 86, 97, 106, 114, 121, 126, 132, 138, 142, 148, 152, 156, 160, 163,
        166, 170, 173, 174, 178, 181, 184, 186, 189, 190, 194, 196, 198, 200, 202, 205,
        206, 209, 211, 214, 216, 218, 220, 222, 224, 225, 227, 229, 230, 232, 233, 235,
        237, 238, 240, 241, 242, 243, 244, 246, 246, 248, 249, 250, 251, 252, 253, 254 };
    const int v = data[std::clamp (velocity, 0, 127) >> 1] - 239;
    return ((sensitivity * v + 7) >> 3) << 4;
}

// キーボード・レートスケーリング(0〜7) → レート加算値
inline int scaleRate (int midiNote, int sensitivity)
{
    const int x = std::clamp (midiNote / 3 - 7, 0, 31);
    return (sensitivity * x) >> 3;
}

// キーボード・レベルスケーリング → 内部レベル(0〜127の目盛り)の加算値
// curve: 0=-LIN, 1=-EXP, 2=+EXP, 3=+LIN
inline int scaleCurve (int group, int depth, int curve)
{
    static constexpr std::uint8_t expData[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 14, 16, 19, 23, 27, 33,
                                                39, 47, 56, 66, 80, 94, 110, 126, 142, 158, 174, 190, 206, 222, 238, 250 };
    int scale;
    if (curve == 0 || curve == 3)
        scale = (group * depth * 329) >> 12;
    else
        scale = (expData[std::min (group, (int) sizeof (expData) - 1)] * depth * 329) >> 15;
    return curve < 2 ? -scale : scale;
}

inline int scaleLevel (int midiNote, int breakPoint, int leftDepth, int rightDepth, int leftCurve, int rightCurve)
{
    const int offset = midiNote - breakPoint - 17;
    if (offset >= 0)
        return scaleCurve ((offset + 1) / 3, rightDepth, rightCurve);
    return scaleCurve (-(offset - 1) / 3, leftDepth, leftCurve);
}

// Detune(-7〜+7) → セント。低い音ほど効きが大きい（DX7の特性）
inline double detuneCents (double noteHz, int detune)
{
    const double lf = std::log2 (std::max (1.0, noteHz));
    return 1200.0 * 0.0209 * std::exp (-0.396 * lf) / 7.0 * lf * detune;
}

// 比率モードの倍率: Coarse（0 は 0.5）×（1 + Fine/100）
inline double ratioOf (int coarse, int fine)
{
    return (coarse == 0 ? 0.5 : (double) coarse) * (1.0 + fine / 100.0);
}

// 固定周波数モードの周波数: 10^(coarse%4 + fine/100) Hz
inline double fixedHz (int coarse, int fine)
{
    return std::pow (10.0, (coarse & 3) + fine * 0.01);
}

// 変調指数: 出力が最大(振幅1)のモジュレーターで ±4π rad
constexpr double kMaxModIndex = 4.0 * 3.14159265358979323846;

// フィードバック(0〜7) → 変調指数の係数
inline double feedbackIndex (int fb)
{
    return fb <= 0 ? 0.0 : kMaxModIndex * std::exp2 (fb - 8);
}

// Digital オペレーター専用のフィードバック（つまみ 0〜1 = Feedback 0〜7 と同じ尺度、途中も連続）
inline double selfFeedbackIndex (float amount)
{
    return amount <= 0.0f ? 0.0 : kMaxModIndex * std::exp2 (amount * 7.0 - 8.0);
}
} // namespace DX7
