#pragma once

#include <juce_core/juce_core.h>
#include <algorithm>
#include <cmath>
#include <vector>

// 出口のエフェクト（Tremolo → Chorus → Delay）。1 サンプルずつ左右を処理する。
//   各エフェクトは On / Off を短いフェードでつなぐ。Off でフェードが終わっていれば処理を飛ばす（音は素通し）
namespace Fx
{
// 遅延線（長さは 2 のべき乗）。Hermite 補間で読む
class DelayLine
{
public:
    void prepare (int maxDelaySamples)
    {
        int n = 1;
        while (n < maxDelaySamples + 4)
            n <<= 1;
        buf.assign ((size_t) n, 0.0f);
        mask = n - 1;
        pos = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); }
    void push (float x)
    {
        buf[(size_t) pos] = x;
        pos = (pos + 1) & mask;
    }
    // d サンプル前の値（push の前に読む。d は 2 以上）
    float read (double d) const
    {
        d = juce::jlimit (2.0, (double) (mask - 3), d);
        const int i = (int) d;
        const float f = (float) (d - i);
        const float xm1 = at (i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }

private:
    float at (int k) const { return buf[(size_t) ((pos - k) & mask)]; }
    std::vector<float> buf { 0.0f, 0.0f, 0.0f, 0.0f };
    int mask = 3, pos = 0;
};

// On / Off のフェード（0〜1）
struct Fade
{
    float cur = 0.0f, target = 0.0f, step = 0.001f;
    bool idle() const { return cur == 0.0f && target == 0.0f; }
    float next()
    {
        if (cur < target)
            cur = std::min (target, cur + step);
        else if (cur > target)
            cur = std::max (target, cur - step);
        return cur;
    }
};

// トレモロ / オートパン。揺れはふだん回り続け、テンポに合わせるときは曲の拍の位置に合わせる
class Tremolo
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        phase = 0.0;
    }
    void set (double rateHz, bool autoPanIn, float depth01, float shape01)
    {
        inc = rateHz / fs;
        autoPan = autoPanIn;
        depth = depth01;
        k = 0.01f + shape01 * 12.0f;  // 大きいほど矩形に近い
        norm = 1.0f / std::tanh (k);
        soft = shape01 < 0.001f;
    }
    void setPhase (double p) { phase = p - std::floor (p); }
    void process (float& L, float& R)
    {
        const float s = (float) std::sin (juce::MathConstants<double>::twoPi * phase);
        phase += inc;
        if (phase >= 1.0)
            phase -= 1.0;
        const float w = soft ? s : std::tanh (k * s) * norm;  // -1〜1
        if (autoPan)
        {
            // 等パワーで左右に振る（中央で左右とも 1）
            const float angle = (depth * w + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
            L *= juce::MathConstants<float>::sqrt2 * std::cos (angle);
            R *= juce::MathConstants<float>::sqrt2 * std::sin (angle);
        }
        else
        {
            const float g = 1.0f - depth * 0.5f * (1.0f - w);  // 1 − Depth 〜 1
            L *= g;
            R *= g;
        }
    }

private:
    double fs = 44100.0, phase = 0.0, inc = 0.0;
    float depth = 0.5f, k = 0.01f, norm = 1.0f;
    bool autoPan = true, soft = true;
};

// ステレオコーラス: 左右の遅延線を逆の位相で揺らす
class Chorus
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        l.prepare ((int) (0.02 * fs));
        r.prepare ((int) (0.02 * fs));
        phase = 0.0;
    }
    void clear()
    {
        l.clear();
        r.clear();
    }
    void set (float rateHz, float depth01, float mix01)
    {
        inc = rateHz / fs;
        depth = depth01 * 0.005 * fs;  // 最大 ±5 ms
        mix = mix01;
    }
    void process (float& L, float& R)
    {
        phase += inc;
        if (phase >= 1.0)
            phase -= 1.0;
        const double s = std::sin (juce::MathConstants<double>::twoPi * phase);
        const double base = 0.007 * fs;  // 7 ms
        const float wl = l.read (base + depth * s), wr = r.read (base - depth * s);
        l.push (L);
        r.push (R);
        L += (wl - L) * mix;
        R += (wr - R) * mix;
    }

private:
    DelayLine l, r;
    double fs = 44100.0, phase = 0.0, inc = 0.0, depth = 0.0;
    float mix = 0.5f;
};

// ステレオディレイ: 返りの高音を削る（Tone）。Ping-Pong では左右に交互に返る
class Delay
{
public:
    static constexpr double kMaxSeconds = 2.0;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        l.prepare ((int) (kMaxSeconds * fs) + 8);
        r.prepare ((int) (kMaxSeconds * fs) + 8);
        glide = 1.0 - std::exp (-1.0 / (0.05 * fs));
        current = -1.0;
    }
    void clear()
    {
        l.clear();
        r.clear();
        lpL = lpR = 0.0f;
    }
    void set (double seconds, float feedback01, float toneHz, bool pingPongIn, float mix01)
    {
        target = juce::jlimit (2.0, kMaxSeconds * fs, seconds * fs);
        if (current < 0.0)
            current = target;
        fb = feedback01;
        tone = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * toneHz / fs));
        pingPong = pingPongIn;
        mix = mix01;
    }
    void process (float& L, float& R)
    {
        current += (target - current) * glide;  // 時間を変えたときにプツッと鳴らない
        const float yl = l.read (current), yr = r.read (current);
        lpL += (yl - lpL) * tone;
        lpR += (yr - lpR) * tone;
        if (pingPong)
        {
            l.push (0.5f * (L + R) + fb * lpR);
            r.push (fb * lpL);
        }
        else
        {
            l.push (L + fb * lpL);
            r.push (R + fb * lpR);
        }
        L += (lpL - L) * mix;
        R += (lpR - R) * mix;
    }

private:
    DelayLine l, r;
    double fs = 44100.0, target = 2.0, current = -1.0, glide = 0.001;
    float fb = 0.0f, tone = 1.0f, mix = 0.0f, lpL = 0.0f, lpR = 0.0f;
    bool pingPong = false;
};

// テンポに合わせたディレイの長さ（拍）。0 番は Off
inline const juce::StringArray& delaySyncNames()
{
    static const juce::StringArray n { "Off", "1/2", "1/4 D", "1/4", "1/4 T", "1/8 D", "1/8", "1/8 T", "1/16 D", "1/16", "1/16 T" };
    return n;
}
inline double delaySyncBeats (int index)
{
    static constexpr double b[] = { 0.0, 2.0, 1.5, 1.0, 2.0 / 3.0, 0.75, 0.5, 1.0 / 3.0, 0.375, 0.25, 1.0 / 6.0 };
    return b[juce::jlimit (0, (int) std::size (b) - 1, index)];
}

// トレモロの速さ（1 周の拍数）。0 番は Off
inline const juce::StringArray& tremoloSyncNames()
{
    static const juce::StringArray n { "Off", "1/1", "1/2", "1/4 D", "1/4", "1/4 T", "1/8 D", "1/8", "1/8 T", "1/16 D", "1/16", "1/16 T" };
    return n;
}
inline double tremoloSyncBeats (int index)
{
    static constexpr double b[] = { 0.0, 4.0, 2.0, 1.5, 1.0, 2.0 / 3.0, 0.75, 0.5, 1.0 / 3.0, 0.375, 0.25, 1.0 / 6.0 };
    return b[juce::jlimit (0, (int) std::size (b) - 1, index)];
}

struct Params
{
    bool enabled = true;  // 全体のスイッチ
    bool tremoloOn = false, tremoloAutoPan = true;
    double tremoloRate = 4.0;
    double tremoloPhase = -1.0;  // 0 以上なら、このブロックの頭で揺れの位置を合わせる（曲の拍に合わせるとき）
    float tremoloDepth = 0.5f, tremoloShape = 0.0f;
    bool chorusOn = false;
    float chorusRate = 0.6f, chorusDepth = 0.5f, chorusMix = 0.5f;
    bool delayOn = false;
    double delaySeconds = 0.35;
    float delayFeedback = 0.35f, delayTone = 8000.0f, delayMix = 0.3f;
    bool delayPingPong = false;
};

class Chain
{
public:
    void prepare (double sampleRate)
    {
        tremolo.prepare (sampleRate);
        chorus.prepare (sampleRate);
        delay.prepare (sampleRate);
        for (auto* f : { &tremoloFade, &chorusFade, &delayFade })
        {
            f->step = (float) (1.0 / (0.02 * sampleRate));  // 20 ms
            f->cur = f->target;  // 準備し直したときはフェードしない
        }
    }
    void set (const Params& p)
    {
        tremolo.set (p.tremoloRate, p.tremoloAutoPan, p.tremoloDepth, p.tremoloShape);
        if (p.tremoloPhase >= 0.0)
            tremolo.setPhase (p.tremoloPhase);
        chorus.set (p.chorusRate, p.chorusDepth, p.chorusMix);
        delay.set (p.delaySeconds, p.delayFeedback, p.delayTone, p.delayPingPong, p.delayMix);
        setTarget (tremoloFade, p.enabled && p.tremoloOn, [] {});
        setTarget (chorusFade, p.enabled && p.chorusOn, [this] { chorus.clear(); });
        setTarget (delayFade, p.enabled && p.delayOn, [this] { delay.clear(); });
    }
    bool idle() const { return tremoloFade.idle() && chorusFade.idle() && delayFade.idle(); }
    void process (float& L, float& R)
    {
        run (tremolo, tremoloFade, L, R);
        run (chorus, chorusFade, L, R);
        run (delay, delayFade, L, R);
    }

private:
    template <typename Effect>
    static void run (Effect& e, Fade& fade, float& L, float& R)
    {
        if (fade.idle())
            return;
        float l = L, r = R;
        e.process (l, r);
        const float g = fade.next();
        L += (l - L) * g;
        R += (r - R) * g;
    }
    template <typename Clear>
    static void setTarget (Fade& f, bool on, Clear&& clear)
    {
        if (on && f.idle())
            clear();  // 前に鳴っていた残りを出さない
        f.target = on ? 1.0f : 0.0f;
    }

    Tremolo tremolo;
    Chorus chorus;
    Delay delay;
    Fade tremoloFade, chorusFade, delayFade;
};
} // namespace Fx
