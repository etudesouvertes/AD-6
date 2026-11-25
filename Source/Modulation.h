#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

// DX7のLFO・ピッチエンベロープ・モジュレーション感度。公開されているDX7エンジン(MSFA)の解析結果に基づく。
namespace DX7Mod
{
// LFOスピード(0〜99) → 周波数(Hz)。0で約0.06Hz、99で約24Hz
inline double lfoHz (int speed)
{
    speed = std::clamp (speed, 0, 99);
    int sr = speed == 0 ? 1 : (165 * speed) >> 6;
    sr *= sr < 160 ? 11 : 11 + ((sr - 160) >> 4);
    return 25190424.0 * sr / 4294967296.0;
}

// LFOディレイ(0〜99) → 状態量(0〜1)の1秒あたりの増加量 {前半, 後半}。
// 前半(0〜0.5)は揺れなし、後半(0.5〜1)で揺れの深さが0から最大まで上がる。
inline std::pair<double, double> lfoDelayRates (int delay)
{
    int a = 99 - std::clamp (delay, 0, 99);
    if (a == 99)
        return { 1.0e9, 1.0e9 }; // ディレイなし
    a = (16 + (a & 15)) << (1 + (a >> 4));
    const int a2 = std::max (0x80, a & 0xff80);
    constexpr double k = 25190424.0 / 4294967296.0;
    return { k * a, k * a2 };
}

// PMD / AMD / モジュレーションホイールの深さ(0〜99) → 0〜255
inline int modDepth (int d) { return (std::clamp (d, 0, 99) * 165) >> 6; }

// ピッチ・モジュレーション感度(0〜7) → 0〜255
inline int pitchModSens (int pms)
{
    static constexpr std::uint8_t t[] = { 0, 10, 20, 33, 55, 92, 153, 255 };
    return t[std::clamp (pms, 0, 7)];
}

// アンプ・モジュレーション感度(0〜3) → 0〜255
inline int ampModSens (int ams)
{
    static constexpr std::uint8_t t[] = { 0, 66, 109, 255 };
    return t[std::clamp (ams, 0, 3)];
}

// 深さ255・感度255・LFO最大のときの音程の揺れ: ±(255*255*0.5/32768) ≒ ±1オクターブ
constexpr double kPitchModScale = 1.0 / 32768.0;

// 音量の揺れの最大の減衰量（オクターブ単位 = 6dB単位）。AMS 3 / AMD 99 で約60dB。
// DX7実機の値は公開資料で確定できないため近似値。
constexpr double kAmpModMaxOctaves = 10.0;
} // namespace DX7Mod

// テンポに合わせた LFO の 1 周の長さ（拍）。0 番は Off（Speed で決める）
namespace LfoTempo
{
inline const std::vector<const char*>& names()
{
    static const std::vector<const char*> n { "Off", "4/1", "2/1", "1/1", "1/2", "1/4 D", "1/4", "1/4 T",
                                              "1/8 D", "1/8", "1/8 T", "1/16 D", "1/16", "1/16 T", "1/32" };
    return n;
}
inline double beats (int index)
{
    static constexpr double b[] = { 0.0, 16.0, 8.0, 4.0, 2.0, 1.5, 1.0, 2.0 / 3.0, 0.75, 0.5, 1.0 / 3.0, 0.375, 0.25, 1.0 / 6.0, 0.125 };
    return b[std::clamp (index, 0, (int) std::size (b) - 1)];
}
} // namespace LfoTempo

// DX7のLFO（全ボイス共通で1つ）。出力は0〜1
class DX7Lfo
{
public:
    enum Wave { triangle, sawDown, sawUp, square, sine, sampleHold };

    void setSampleRate (double sr) { invSr = 1.0 / sr; }

    void setParameters (int speed, int wave, bool sync) { setRate (DX7Mod::lfoHz (speed), wave, sync); }

    // 周波数を直に決める（テンポに合わせるとき）
    void setRate (double hz, int wave, bool sync)
    {
        inc = hz * invSr;
        waveform = std::clamp (wave, 0, 5);
        syncOn = sync;
    }

    // 位相を合わせる（曲の拍の位置に合わせるとき。0.5 が押鍵したときの位置）
    void setPhase (double p) { phase = p - std::floor (p); }

    // 押鍵時。Syncオンなら位相をリセット（MSFAと同じく半周期の位置から）
    void keyDown()
    {
        if (syncOn)
            phase = 0.5 - 1.0e-9;
    }

    float next()
    {
        phase += inc;
        bool wrapped = false;
        if (phase >= 1.0)
        {
            phase -= std::floor (phase);
            wrapped = true;
        }

        switch (waveform)
        {
            case triangle:   return (float) (phase < 0.5 ? 2.0 * phase : 2.0 - 2.0 * phase);
            case sawDown:    { const double v = 1.5 - phase; return (float) (v - std::floor (v)); }
            case sawUp:      { const double v = phase + 0.5; return (float) (v - std::floor (v)); }
            case square:     return phase < 0.5 ? 1.0f : 0.0f;
            case sine:       return (float) (0.5 + 0.5 * std::sin (6.283185307179586 * phase));
            case sampleHold:
                if (wrapped)
                    randState = (randState * 179 + 17) & 0xff;
                return (float) (((randState ^ 0x80) + 1) / 256.0);
            default: break;
        }
        return 0.5f;
    }

private:
    double phase = 0.0, inc = 0.0, invSr = 1.0 / 44100.0;
    int waveform = 0, randState = 0;
    bool syncOn = true;
};

// DX7のピッチエンベロープ（Rate 1〜4 / Level 1〜4）。出力はオクターブ。
// レベル50が元の音程、0で約-4オクターブ、99で約+4オクターブ。
// 発音時はLevel 4から始まり、Level 1→2→3と進んでLevel 3で保持。離鍵でRate 4によりLevel 4へ戻る。
class DX7PitchEnvelope
{
public:
    void setSampleRate (double sr) { perSample = 1.0 / (21.3 * sr); }

    void setParameters (const std::array<int, 4>& r, const std::array<int, 4>& l)
    {
        if (r == rates && l == levels)
            return;
        rates = r;
        levels = l;
        if (stage < 4)
            computeStage();
    }

    void noteOn()
    {
        level = levelToOctaves (levels[3]);
        down = true;
        stage = 0;
        computeStage();
    }

    void noteOff()
    {
        if (! down)
            return;
        down = false;
        stage = 3;
        computeStage();
    }

    int getStage() const { return stage; }  // 0〜2: 押鍵中の段階, 3: 保持または離鍵後, 4: 終了

    double next()
    {
        if (stage < 3 || (stage == 3 && ! down))
        {
            if (rising)
            {
                level += inc;
                if (level >= target) { level = target; advance(); }
            }
            else
            {
                level -= inc;
                if (level <= target) { level = target; advance(); }
            }
        }
        return level;
    }

    static double levelToOctaves (int l)
    {
        static constexpr std::int8_t tab[] = {
            -128, -116, -104, -95, -85, -76, -68, -61, -56, -52, -49, -46, -43,
            -41, -39, -37, -35, -33, -32, -31, -30, -29, -28, -27, -26, -25, -24,
            -23, -22, -21, -20, -19, -18, -17, -16, -15, -14, -13, -12, -11, -10,
            -9, -8, -7, -6, -5, -4, -3, -2, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10,
            11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27,
            28, 29, 30, 31, 32, 33, 34, 35, 38, 40, 43, 46, 49, 53, 58, 65, 73,
            82, 92, 103, 115, 127 };
        return tab[std::clamp (l, 0, 99)] / 32.0;
    }

private:
    void advance()
    {
        ++stage;
        if (stage < 4)
            computeStage();
    }

    void computeStage()
    {
        // レート値 → 1秒あたりのオクターブ数 / 21.3
        static constexpr std::uint8_t rateTab[] = {
            1, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 8, 9, 9, 10, 10, 11, 11, 12,
            12, 13, 13, 14, 14, 15, 16, 16, 17, 18, 18, 19, 20, 21, 22, 23, 24,
            25, 26, 27, 28, 30, 31, 33, 34, 36, 37, 38, 39, 41, 42, 44, 46, 47,
            49, 51, 53, 54, 56, 58, 60, 62, 64, 66, 68, 70, 72, 74, 76, 79, 82,
            85, 88, 91, 94, 98, 102, 106, 110, 115, 120, 125, 130, 135, 141, 147,
            153, 159, 165, 171, 178, 185, 193, 202, 211, 232, 243, 254, 255 };
        target = levelToOctaves (levels[(size_t) stage]);
        rising = target > level;
        inc = rateTab[std::clamp (rates[(size_t) stage], 0, 99)] * perSample;
    }

    std::array<int, 4> rates { 99, 99, 99, 99 }, levels { 50, 50, 50, 50 };
    int stage = 4;
    bool down = false, rising = false;
    double level = 0.0, target = 0.0, inc = 0.0, perSample = 1.0 / (21.3 * 44100.0);
};

// 全ボイスで共有するモジュレーション情報（シンセ本体がブロックごとに書き込み、各ボイスが読む）
struct ModFeed
{
    DX7Lfo lfo;
    std::vector<float> lfoValues;  // このブロックのLFO値（サンプルごと）
    float modWheel = 0.0f;         // 0〜1
    float aftertouch = 0.0f;       // 0〜1（チャンネルプレッシャー）
    float breath = 0.0f;           // 0〜1（CC2）
    float slide = 0.0f;            // CC74 を −1〜+1 にしたもの（64 = 0 が中立）。MPE では全体用チャンネルの値
    // MPE: チャンネルごとの最後の値（1 音ずつ用チャンネルで次に鳴らす音の始まりに使う）
    std::array<int, 17> chWheel = makeFilled<int, 17> (8192);
    std::array<float, 17> chPressure {};
    std::array<float, 17> chSlide {};
    template <typename T, size_t N>
    static std::array<T, N> makeFilled (T v)
    {
        std::array<T, N> a;
        a.fill (v);
        return a;
    }

    // グライド: 次に発音する音の出発点（トランスポーズ後のノート番号、NaNならグライドしない）
    double glideFrom = std::numeric_limits<double>::quiet_NaN();
    // 最後に発音した音（Polyのグライドの出発点）
    double lastPitch = std::numeric_limits<double>::quiet_NaN();
};
