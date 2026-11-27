#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include "DX7Tables.h"

// DX7方式の4段階エンベロープ（Rate 1〜4 / Level 1〜4）。
// レベルは対数（256 = 1オクターブ）で動くため、減衰はdBで直線＝自然な指数減衰になる。
// 上昇は「低いところほど速く上がる」DX7特有のカーブ。
// 押鍵中は段階1→2→3と進み、Level 3で保持。離鍵で段階4（Rate 4でLevel 4へ）。
class DX7Envelope
{
public:
    void setSampleRate (double sr) { srScale = 44100.0 / sr; }

    void setParameters (const std::array<int, 4>& r, const std::array<int, 4>& l, int newOutLevel, int newRateScaling)
    {
        rates = r;
        levels = l;
        rateScaling = newRateScaling;

        if (newOutLevel != outLevel)
        {
            // 出力レベルの変化は、現在値と目標値をそのままずらす（対数なので加算でよい）
            const double delta = (double) (newOutLevel - outLevel);
            outLevel = newOutLevel;
            if (stage < 4)
            {
                level = std::max (0.0, level + delta);
                target = std::max (16.0, target + delta);
            }
        }
        if (stage < 4)
            computeStage();
    }

    void noteOn()
    {
        if (stage >= 4)
            level = 0.0;
        down = true;
        stage = 0;
        computeStage();
    }

    void noteOff()
    {
        if (stage >= 4)
            return;
        down = false;
        stage = 3;
        computeStage();
    }

    void reset() { stage = 4; level = 0.0; down = false; }
    bool isActive() const { return stage < 4; }
    // 音が聞こえるか: 段階が終わっても Level 4 が 0 でなければ、その音量で鳴り続ける（DX7 と同じ）
    bool isAudible() const { return stage < 4 || level >= kSilentLevel; }
    int getStage() const { return stage; }  // 0〜2: 押鍵中の段階, 3: 保持または離鍵後, 4: 終了

    // 鍵盤を離してから聞こえなくなるまでの時間（秒）の見積もり。next() と同じ計算で、
    // 押している間に届くいちばん高いレベル（L1〜L3）から、Rate 4 で無音（約 -78 dB）まで下がる時間。
    // Level 4 が聞こえる大きさなら、離しても鳴り続けるので無限大
    static double releaseSeconds (const std::array<int, 4>& r, const std::array<int, 4>& l, int outLevel, int rateScaling)
    {
        auto actual = [&] (size_t i) { return (double) std::max (16, ((DX7::scaleOutLevel (l[i]) >> 1) << 6) + outLevel - 4256); };
        const double start = std::max ({ actual (0), actual (1), actual (2) });
        if (actual (3) >= kSilentLevel)
            return std::numeric_limits<double>::infinity();
        if (start <= kSilentLevel)
            return 0.0;
        const int q = std::min (63, ((r[3] * 41) >> 6) + rateScaling);
        const double inc = (4 + (q & 3)) * std::exp2 (2 + (q >> 2)) / 65536.0;  // 44.1 kHz の 1 サンプルあたり
        return (start - kSilentLevel) / inc / 44100.0;
    }

    // 1サンプル進め、振幅(0〜1)を返す
    float next()
    {
        if (stage < 3 || (stage == 3 && ! down))
        {
            if (rising)
            {
                if (level < kJumpTarget)
                    level = kJumpTarget;
                level += std::max (0.0, std::floor (17.0 - level / 256.0)) * inc;
                if (level >= target) { level = target; advance(); }
            }
            else
            {
                level -= inc;
                if (level <= target) { level = target; advance(); }
            }
        }
        return (float) std::exp2 ((level - kFullScale) / 256.0);
    }

private:
    static constexpr double kJumpTarget = 1716.0;
    static constexpr double kFullScale = 3840.0; // 出力レベル99・EGレベル99の値
    static constexpr double kSilentLevel = kFullScale - 13.0 * 256.0; // 約 -78dB より小さければ無音とみなす

    void advance()
    {
        ++stage;
        if (stage < 4)
            computeStage();
    }

    void computeStage()
    {
        int actual = ((DX7::scaleOutLevel (levels[(size_t) stage]) >> 1) << 6) + outLevel - 4256;
        target = (double) std::max (16, actual);
        rising = target > level;

        const int q = std::min (63, ((rates[(size_t) stage] * 41) >> 6) + rateScaling);
        inc = (4 + (q & 3)) * std::exp2 (2 + (q >> 2)) / 65536.0 * srScale;
    }

    std::array<int, 4> rates { 99, 99, 99, 99 }, levels { 99, 99, 99, 0 };
    int outLevel = 0, rateScaling = 0, stage = 4;
    bool down = false, rising = false;
    double level = 0.0, target = 0.0, inc = 0.0, srScale = 1.0;
};
