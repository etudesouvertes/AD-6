#pragma once

#include <juce_core/juce_core.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

// 出口のエフェクト（Tremolo → Chorus → Delay → Reverb）。1 サンプルずつ左右を処理する。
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

// つまみの値を、一定の時間で直線的に移す（ブロックごとの段でプチプチ鳴らないように）。着いたら設定した値そのもの
class Glide
{
public:
    void prepare (double sampleRate, double seconds) { length = juce::jmax (1, (int) (seconds * sampleRate)); }
    void set (double v)
    {
        if (v == target)
            return;
        target = v;
        left = length;
        step = (target - cur) / left;
    }
    void snap()  // 音が出ていない間は、すぐに着く
    {
        cur = target;
        left = 0;
    }
    double next()
    {
        if (left > 0)
            cur = --left == 0 ? target : cur + step;
        return cur;
    }

private:
    double cur = 0.0, target = 0.0, step = 0.0;
    int left = 0, length = 1;
};
constexpr double kGlideSeconds = 0.02;

// トレモロ / オートパン。揺れはふだん回り続け、テンポに合わせるときは曲の拍の位置に合わせる
class Tremolo
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        phase = 0.0;
        depth.prepare (fs, kGlideSeconds);
        pan.prepare (fs, kGlideSeconds);
    }
    void snap()
    {
        depth.snap();
        pan.snap();
    }
    void set (double rateHz, bool autoPanIn, float depth01, float shape01)
    {
        inc = rateHz / fs;
        pan.set (autoPanIn ? 1.0 : 0.0);
        depth.set (depth01);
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
        const float d = (float) depth.next(), p = (float) pan.next();
        float gl = 1.0f, gr = 1.0f;
        if (p > 0.0f)
        {
            // 等パワーで左右に振る（中央で左右とも 1）
            const float angle = (d * w + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
            gl = juce::MathConstants<float>::sqrt2 * std::cos (angle);
            gr = juce::MathConstants<float>::sqrt2 * std::sin (angle);
        }
        if (p < 1.0f)
        {
            const float g = 1.0f - d * 0.5f * (1.0f - w);  // 1 − Depth 〜 1
            gl = p > 0.0f ? g + (gl - g) * p : g;  // Mode を変えた直後だけ、2 つの間を移る
            gr = p > 0.0f ? g + (gr - g) * p : g;
        }
        L *= gl;
        R *= gr;
    }

private:
    double fs = 44100.0, phase = 0.0, inc = 0.0;
    Glide depth, pan;
    float k = 0.01f, norm = 1.0f;
    bool soft = true;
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
        depth.prepare (fs, 0.1);  // 音程が動くつまみなので、ゆっくり
        mix.prepare (fs, kGlideSeconds);
    }
    void snap()
    {
        depth.snap();
        mix.snap();
    }
    void clear()
    {
        l.clear();
        r.clear();
    }
    void set (float rateHz, float depth01, float mix01)
    {
        inc = rateHz / fs;
        depth.set (depth01 * 0.005 * fs);  // 最大 ±5 ms
        mix.set (mix01);
    }
    void process (float& L, float& R)
    {
        phase += inc;
        if (phase >= 1.0)
            phase -= 1.0;
        const double s = std::sin (juce::MathConstants<double>::twoPi * phase);
        const double base = 0.007 * fs;  // 7 ms
        const double d = depth.next();
        const float m = (float) mix.next();
        const float wl = l.read (base + d * s), wr = r.read (base - d * s);
        l.push (L);
        r.push (R);
        L += (wl - L) * m;
        R += (wr - R) * m;
    }

private:
    DelayLine l, r;
    double fs = 44100.0, phase = 0.0, inc = 0.0;
    Glide depth, mix;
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
        for (auto* g : { &fb, &mix, &cross })
            g->prepare (fs, kGlideSeconds);
    }
    void snap()
    {
        for (auto* g : { &fb, &mix, &cross })
            g->snap();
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
        fb.set (feedback01);
        tone = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * toneHz / fs));
        cross.set (pingPongIn ? 1.0 : 0.0);
        mix.set (mix01);
    }
    void process (float& L, float& R)
    {
        current += (target - current) * glide;  // 時間を変えたときにプツッと鳴らない
        const float yl = l.read (current), yr = r.read (current);
        lpL += (yl - lpL) * tone;
        lpR += (yr - lpR) * tone;
        const float f = (float) fb.next(), m = (float) mix.next(), c = (float) cross.next();
        const float straightL = L + f * lpL, straightR = R + f * lpR;
        const float crossL = 0.5f * (L + R) + f * lpR, crossR = f * lpL;
        l.push (c >= 1.0f ? crossL : c <= 0.0f ? straightL : straightL + (crossL - straightL) * c);
        r.push (c >= 1.0f ? crossR : c <= 0.0f ? straightR : straightR + (crossR - straightR) * c);
        L += (lpL - L) * m;
        R += (lpR - R) * m;
    }

private:
    DelayLine l, r;
    double fs = 44100.0, target = 2.0, current = -1.0, glide = 0.001;
    Glide fb, mix, cross;  // cross: 0 = 左右そのまま、1 = Ping-Pong
    float tone = 1.0f, lpL = 0.0f, lpR = 0.0f;
};

// オールパス（拡散用、長さは整数サンプル）
class Allpass
{
public:
    void prepare (int length)
    {
        buf.assign ((size_t) juce::jmax (1, length), 0.0f);
        idx = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); }
    float process (float x)
    {
        const float d = buf[(size_t) idx];
        const float y = d - g * x;
        buf[(size_t) idx] = x + g * y;
        if (++idx >= (int) buf.size())
            idx = 0;
        return y;
    }

private:
    std::vector<float> buf { 0.0f };
    int idx = 0;
    float g = 0.6f;
};

// リバーブ（FDN）: Pre-Delay → Low Cut → 拡散 4 段 → 8 本の遅延線をアダマール行列で混ぜる。
//   線ごとに Decay どおりに減る量と Damping の高音の減りをかけ、長さをごくわずかに揺らして金属的な響きを防ぐ
class Reverb
{
public:
    static constexpr int N = 8;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        preL.prepare ((int) (0.21 * fs));
        preR.prepare ((int) (0.21 * fs));
        for (auto& l : lines)
            l.prepare ((int) (0.16 * fs));
        static constexpr double apMsL[] = { 4.77, 3.59, 12.73, 9.31 }, apMsR[] = { 4.99, 3.73, 12.31, 9.69 };
        for (size_t i = 0; i < 4; ++i)
        {
            apL[i].prepare ((int) (apMsL[i] * 0.001 * fs));
            apR[i].prepare ((int) (apMsR[i] * 0.001 * fs));
        }
        modDepth = 0.00025 * fs;  // ±0.25 ms
        for (size_t i = 0; i < (size_t) N; ++i)
        {
            const double rate = 0.11 + 0.093 * (double) i;  // 線ごとに違う速さ
            const double w = juce::MathConstants<double>::twoPi * rate / fs;
            rotC[i] = std::cos (w);
            rotS[i] = std::sin (w);
            const double start = juce::MathConstants<double>::twoPi * (double) i / N;
            modC[i] = std::cos (start);
            modS[i] = std::sin (start);
        }
        for (auto* g : { &width, &mix })
            g->prepare (fs, kGlideSeconds);
        preDelay.prepare (fs, 0.3);  // 長さは、音程が大きく揺れないようにゆっくり
        size.prepare (fs, 0.3);
        for (auto& g : gain)
            g.prepare (fs, 0.3);
        clear();
    }
    void snap()
    {
        for (auto* g : { &width, &mix, &preDelay, &size })
            g->snap();
        for (auto& g : gain)
            g.snap();
    }
    void clear()
    {
        preL.clear();
        preR.clear();
        for (auto& l : lines)
            l.clear();
        for (auto& a : apL)
            a.clear();
        for (auto& a : apR)
            a.clear();
        lp.fill (0.0f);
        hpL = hpR = prevL = prevR = 0.0f;
    }
    void set (float preDelaySec, float size01, float decaySec, float dampHz, float lowCutHz, float width01, float mix01)
    {
        static constexpr double baseMs[N] = { 29.7, 37.1, 41.1, 43.7, 53.3, 59.9, 67.7, 73.1 };
        preDelay.set (juce::jlimit (2.0, 0.2 * fs + 2.0, (double) preDelaySec * fs + 2.0));
        const double scale = 0.4 + 1.2 * (double) size01;
        size.set (scale);
        const double decay = juce::jmax (0.05, (double) decaySec);
        for (size_t i = 0; i < (size_t) N; ++i)
        {
            const double len = baseMs[i] * 0.001 * fs * scale;
            baseLen[i] = baseMs[i] * 0.001 * fs;
            gain[i].set (std::pow (10.0, -3.0 * (len + modDepth) / (decay * fs)));  // 1 周ごとの減り（−60 dB / Decay）
        }
        damp = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * juce::jmin ((double) dampHz, 0.45 * fs) / fs));
        hpA = (float) std::exp (-juce::MathConstants<double>::twoPi * lowCutHz / fs);
        width.set (width01);
        mix.set (mix01);
    }
    void process (float& L, float& R)
    {
        // Pre-Delay と Low Cut
        const double pre = preDelay.next(), scale = size.next();
        float il = preL.read (pre), ir = preR.read (pre);
        preL.push (L);
        preR.push (R);
        hpL = hpA * (hpL + il - prevL);
        prevL = il;
        hpR = hpA * (hpR + ir - prevR);
        prevR = ir;
        float dl = hpL, dr = hpR;
        for (size_t i = 0; i < 4; ++i)
        {
            dl = apL[i].process (dl);
            dr = apR[i].process (dr);
        }

        // 8 本の遅延線
        std::array<float, N> s {}, v {};
        for (size_t i = 0; i < (size_t) N; ++i)
        {
            // 揺れ（回転で sin を進める。大きさのずれは少しずつ戻す）
            const double c = modC[i] * rotC[i] - modS[i] * rotS[i];
            const double sn = modS[i] * rotC[i] + modC[i] * rotS[i];
            const double k = 1.5 - 0.5 * (c * c + sn * sn);
            modC[i] = c * k;
            modS[i] = sn * k;
            s[i] = lines[i].read (baseLen[i] * scale + modDepth * (1.0 + modS[i]));
            lp[i] += (s[i] - lp[i]) * damp;
            v[i] = lp[i] * (float) gain[i].next();
        }
        // アダマール行列（8×8、大きさを保つ）
        for (int h = 1; h < N; h <<= 1)
            for (int i = 0; i < N; i += h << 1)
                for (int j = i; j < i + h; ++j)
                {
                    const float a = v[(size_t) j], b = v[(size_t) (j + h)];
                    v[(size_t) j] = a + b;
                    v[(size_t) (j + h)] = a - b;
                }
        constexpr float norm = 0.35355339f;  // 1/√8
        for (size_t i = 0; i < (size_t) N; ++i)
            lines[i].push (v[i] * norm + ((i & 1) ? dr : dl));

        // 左右は別の組み合わせで取り出す
        const float outL = (s[0] - s[1] + s[2] - s[3] + s[4] - s[5] + s[6] - s[7]) * kOut;
        const float outR = (s[0] + s[1] - s[2] - s[3] + s[4] + s[5] - s[6] - s[7]) * kOut;
        const float mid = 0.5f * (outL + outR), side = 0.5f * (outL - outR) * (float) width.next();
        const float m = (float) mix.next();
        L += (mid + side - L) * m;
        R += (mid - side - R) * m;
    }

private:
    static constexpr float kOut = 0.25f;
    DelayLine preL, preR;
    std::array<DelayLine, N> lines;
    std::array<Allpass, 4> apL, apR;
    Glide preDelay, size, width, mix;
    std::array<double, N> baseLen {}, rotC {}, rotS {}, modC {}, modS {};
    std::array<Glide, N> gain;
    std::array<float, N> lp {};
    double fs = 44100.0, modDepth = 10.0;
    float damp = 1.0f, hpA = 0.99f;
    float hpL = 0.0f, hpR = 0.0f, prevL = 0.0f, prevR = 0.0f;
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
    bool reverbOn = false;
    float reverbPreDelay = 0.02f, reverbSize = 0.5f, reverbDecay = 2.5f, reverbDamping = 6000.0f, reverbLowCut = 150.0f,
          reverbWidth = 1.0f, reverbMix = 0.25f;
};

class Chain
{
public:
    void prepare (double sampleRate)
    {
        tremolo.prepare (sampleRate);
        chorus.prepare (sampleRate);
        delay.prepare (sampleRate);
        reverb.prepare (sampleRate);
        for (auto* f : { &tremoloFade, &chorusFade, &delayFade, &reverbFade })
        {
            f->step = (float) (1.0 / (0.02 * sampleRate));  // 20 ms
            f->cur = f->target;  // 準備し直したときはフェードしない
        }
        clear();
        prepared = true;
    }
    // 残っている音を空にする（出力が止まっているとき）
    void clear()
    {
        chorus.clear();
        delay.clear();
        reverb.clear();
        flushing = false;
    }
    // 余韻を止める: 短いフェードで原音だけにし、空にしてから戻す
    void flush() { flushing = ! idle(); }

    void set (const Params& p)
    {
        if (idle())
            flushing = false;
        tremolo.set (p.tremoloRate, p.tremoloAutoPan, p.tremoloDepth, p.tremoloShape);
        if (p.tremoloPhase >= 0.0)
            tremolo.setPhase (p.tremoloPhase);
        chorus.set (p.chorusRate, p.chorusDepth, p.chorusMix);
        delay.set (p.delaySeconds, p.delayFeedback, p.delayTone, p.delayPingPong, p.delayMix);
        reverb.set (p.reverbPreDelay, p.reverbSize, p.reverbDecay, p.reverbDamping, p.reverbLowCut, p.reverbWidth, p.reverbMix);
        // 鳴っていないエフェクトと、準備した直後は、つまみの値にすぐ合わせる
        if (prepared || tremoloFade.idle()) tremolo.snap();
        if (prepared || chorusFade.idle())  chorus.snap();
        if (prepared || delayFade.idle())   delay.snap();
        if (prepared || reverbFade.idle())  reverb.snap();
        prepared = false;
        const bool on = p.enabled && ! flushing;
        setTarget (tremoloFade, on && p.tremoloOn, [] {});
        setTarget (chorusFade, on && p.chorusOn, [this] { chorus.clear(); });
        setTarget (delayFade, on && p.delayOn, [this] { delay.clear(); });
        setTarget (reverbFade, on && p.reverbOn, [this] { reverb.clear(); });
    }
    bool idle() const { return tremoloFade.idle() && chorusFade.idle() && delayFade.idle() && reverbFade.idle(); }
    void process (float& L, float& R)
    {
        run (tremolo, tremoloFade, L, R);
        run (chorus, chorusFade, L, R);
        run (delay, delayFade, L, R);
        run (reverb, reverbFade, L, R);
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
    Reverb reverb;
    Fade tremoloFade, chorusFade, delayFade, reverbFade;
    bool flushing = false, prepared = false;
};
} // namespace Fx
