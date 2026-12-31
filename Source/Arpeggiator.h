#pragma once

// アルペジエーター（JUCE を使わない）。押さえた鍵を拍に分けて鳴らす。最大 32 拍の並びで、拍ごとに
// 鳴らす / 休み・ベロシティ・音の長さ（いちばん長くすると次の拍とつなぐ = Tie）・オクターブを持つ。
//   拍の刻み: DAW が再生中なら DAW の拍（ppq）に合わせる。止まっているとき・Standalone では、押した瞬間から数える
//   鍵の出入り（keyDown / keyUp / setPedal）は、advance の合間に、そのときの時刻で呼ぶ
//   advance は鳴らす・止める音を emit (位置, オンか, ノート番号, ベロシティ, チャンネル) で渡す（位置は advance の頭からのサンプル数）。
//   チャンネルは元の鍵のもの（MPE の 1 音ずつの表情や、チャンネルごとのベンドが、その鍵から作った音に掛かるように）
// DF-8 から移したもの。違うところ: チャンネル、オクターブの鍵の数（12 音でない音律）、
// Chord の最初の拍に、少し遅れて押した鍵も加える（joinFirstChord）
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

class Arpeggiator
{
public:
    static constexpr int kSteps = 32;
    enum Mode { Up, Down, UpDown, Played, Random, Chord };

    struct Step
    {
        bool play = true;
        float vel = 1.0f;   // 押したベロシティにかける
        float gate = 0.5f;  // 拍の長さに対する割合。kTie 以上なら次の拍とつなぐ
        int oct = 0;        // -2〜+2
    };
    static constexpr float kTie = 0.995f;

    struct Settings
    {
        int mode = Up;
        int octaves = 1;          // 1〜4
        double stepBeats = 0.25;  // 1 拍の長さ（四分音符 = 1）
        int length = 16;          // 1〜32
        float swing = 0.0f;       // 0〜1。裏の拍を拍の半分まで遅らせる
        bool latch = false;
        double bpm = 120.0;
        int octaveKeys = 12;      // 1 オクターブ（音階の 1 周）の鍵の数。19 平均律なら 19
        Step steps[kSteps];
    };

    void prepare (double sampleRate)
    {
        sr = sampleRate > 0.0 ? sampleRate : 48000.0;
        reset();
    }

    // 何も鳴らさずに、押さえている鍵も Latch の和音も全部忘れる（鳴っている音は呼ぶ側で止める。Panic など）
    void reset()
    {
        std::fill (std::begin (phys), std::end (phys), false);
        numHeld = numSounding = 0;
        pedal = running = firstChord.active = false;
        grid = 0.0;
        currentStep = -1;
    }

    // 鍵とペダルを全部離したことにする（Latch の和音は残る）
    void releaseKeys()
    {
        std::fill (std::begin (phys), std::end (phys), false);
        pedal = false;
        dropReleased();
    }

    // --- 鍵の出入り（アルペジエーターが切れていても呼んで、押さえている鍵を覚えておく）
    void keyDown (int n, float vel, int channel)
    {
        if (n < 0 || n > 127)
            return;
        // Latch: 全部離したあとに押したら、新しい和音に入れ替える
        if (settings.latch && ! pedal && countPhysical() == 0)
            numHeld = 0;
        phys[n] = true;
        physVel[n] = vel;
        physChannel[n] = channel;
        removeHeld (n);
        if (numHeld < 128)
            held[numHeld++] = { n, vel, channel };
    }

    void keyUp (int n, int channel)
    {
        // 同じ高さの鍵を別のチャンネルで押し直していたら、あとから押した方が離れるまで残す
        if (n < 0 || n > 127 || ! phys[n] || physChannel[n] != channel)
            return;
        phys[n] = false;
        if (! settings.latch && ! pedal)
            removeHeld (n);
    }

    // サステインペダル: 踏んでいる間は、離した鍵も並びに残す
    void setPedal (bool on)
    {
        pedal = on;
        if (! on)
            dropReleased();
    }
    bool isPedalDown() const { return pedal; }
    bool isDown (int n) const { return n >= 0 && n < 128 && phys[n]; }
    float downVelocity (int n) const { return physVel[n]; }
    int downChannel (int n) const { return physChannel[n]; }
    bool isAnyDown() const { return std::find (std::begin (phys), std::end (phys), true) != std::end (phys); }

    // 並びを押さえている鍵だけにする（アルペジエーターを入れたとき。切っていた間の Latch の和音は使わない）
    void holdPhysicalOnly()
    {
        int k = 0;
        for (int i = 0; i < numHeld; ++i)
            if (phys[held[i].note])
                held[k++] = held[i];
        numHeld = k;
    }

    // --- 時刻
    // ブロックの頭で呼ぶ。hostPpq は DAW が再生中のときの位置（四分音符単位）、止まっているときは NaN
    void beginBlock (const Settings& s, double hostPpq)
    {
        const bool wasLatched = settings.latch;
        const double oldBeats = settings.stepBeats;
        settings = s;
        settings.octaves = std::clamp (settings.octaves, 1, 4);
        settings.length = std::clamp (settings.length, 1, kSteps);
        settings.stepBeats = std::max (1.0 / 64.0, settings.stepBeats);
        settings.bpm = std::clamp (settings.bpm, 10.0, 999.0);
        settings.swing = std::clamp (settings.swing, 0.0f, 1.0f);
        settings.octaveKeys = std::clamp (settings.octaveKeys, 1, 127);
        if (wasLatched && ! settings.latch)
            dropReleased();
        stepsPerSample = settings.bpm / 60.0 / settings.stepBeats / sr;

        const bool sync = std::isfinite (hostPpq);
        if (sync)
        {
            const double target = hostPpq / settings.stepBeats;
            // 再生を始めた・位置が飛んだ（ループ）・刻みが変わった → 拍の数え方を合わせ直す。わずかなずれは吸収する
            if (! synced || std::abs (target - grid) > 0.25 || oldBeats != settings.stepBeats)
                moveGrid (target, true);
            else
                grid = target;
        }
        else if (synced || oldBeats != settings.stepBeats)
        {
            // 再生を止めた・刻みが変わった: 今の位置から自分で数え続ける。次の拍はそこからの続き
            moveGrid (grid, true);
        }
        synced = sync;
    }

    template <class Emit>
    void advance (int len, Emit&& emit)
    {
        if (len <= 0)
            return;
        const double g0 = grid, end = g0 + len * stepsPerSample;
        // 時刻をいちばん近いサンプルに。どのブロックで鳴らすかも、丸めたサンプルで決める（境目で 1 サンプルずれないように）
        auto sampleOf = [&] (double t) { return (int64_t) std::floor ((t - g0) / stepsPerSample + 0.5); };

        if (! running && numHeld > 0)
        {
            running = true;
            stepCounter = 0;
            seqCounter = 0;
            if (synced)
                nextIndex = (int64_t) std::ceil (g0 - 0.003 * stepsPerSample * sr);  // 拍のすぐ後ろ（3 ms 以内）に押したら、その拍から
            else
            {
                shiftSounding (-g0);  // 押した瞬間を 0 拍目に（2 回目以降も、前に止まった位置から数え直さない）
                grid = 0.0;
                nextIndex = 0;
                advance (len, emit);
                return;
            }
        }
        else if (running && numHeld == 0)
        {
            running = false;
            currentStep = -1;
            releaseTies (0, emit);  // つないでいる音だけすぐ止める。ほかは決めた長さで止まる
        }
        joinFirstChord (emit);

        for (;;)
        {
            double tOff = std::numeric_limits<double>::infinity();
            int offIdx = -1;
            for (int i = 0; i < numSounding; ++i)
                if (! sounding[i].tie && sounding[i].offAt < tOff)
                {
                    tOff = sounding[i].offAt;
                    offIdx = i;
                }
            const double tOn = running ? triggerTime (nextIndex) : std::numeric_limits<double>::infinity();
            const double t = std::min (tOff, tOn);
            if (t >= end + stepsPerSample)
                break;
            const int64_t at = sampleOf (t);
            if (at >= len)
                break;
            const int offset = (int) std::max<int64_t> (0, at);
            if (tOff <= tOn)
            {
                emit (offset, false, sounding[offIdx].note, 0.0f, sounding[offIdx].channel);
                sounding[offIdx] = sounding[--numSounding];
            }
            else
            {
                trigger (offset, tOn, emit);
            }
        }
        grid = end;
    }

    // 鳴っている音を全部すぐ止める（切ったとき・バイパスしたとき）
    template <class Emit>
    void releaseAll (Emit&& emit)
    {
        for (int i = 0; i < numSounding; ++i)
            emit (0, false, sounding[i].note, 0.0f, sounding[i].channel);
        numSounding = 0;
        running = false;
        currentStep = -1;
    }

    int getCurrentStep() const { return currentStep; }  // 今の拍（0〜31）。止まっていれば -1
    bool isRunning() const { return running; }
    int getNumHeld() const { return numHeld; }

private:
    struct Held { int note; float vel; int channel; };
    struct Sounding { int note; double offAt; bool tie; int channel; };

    double sr = 48000.0, stepsPerSample = 0.0, grid = 0.0;
    Settings settings;
    bool phys[128] {};
    float physVel[128] {};
    int physChannel[128] {};
    Held held[128] {};
    int numHeld = 0;
    Sounding sounding[128] {};
    int numSounding = 0;
    bool pedal = false, running = false, synced = false;
    int64_t nextIndex = 0;
    int stepCounter = 0, seqCounter = 0, currentStep = -1;
    uint32_t rng = 0x9e3779b9u;
    int lastRandom = -1;

    // 弾き始めの和音（Chord の最初の拍）。手で弾いた和音の鍵は同時には押されないので、しばらくは遅れた鍵も受け付ける
    struct FirstChord { bool active = false, tie = false; double at = 0.0, offAt = 0.0; int shift = 0; float vel = 1.0f; };
    FirstChord firstChord;
    static constexpr double kJoinSeconds = 0.05;

    template <class Emit>
    void joinFirstChord (Emit& emit)
    {
        if (! firstChord.active)
            return;
        if (! running || (grid - firstChord.at) / stepsPerSample > kJoinSeconds * sr || (! firstChord.tie && grid >= firstChord.offAt))
        {
            firstChord.active = false;
            return;
        }
        for (int k = 0; k < numHeld; ++k)
        {
            const int n = fold (held[k].note + firstChord.shift);
            const bool already = std::any_of (sounding, sounding + numSounding, [n] (const Sounding& s) { return s.note == n; });
            if (already || numSounding >= 128)
                continue;
            emit (0, true, n, std::clamp (held[k].vel * firstChord.vel, 0.02f, 1.0f), held[k].channel);
            sounding[numSounding++] = { n, firstChord.offAt, firstChord.tie, held[k].channel };
        }
    }

    int countPhysical() const
    {
        int c = 0;
        for (bool b : phys) c += b ? 1 : 0;
        return c;
    }

    void removeHeld (int n)
    {
        for (int i = 0; i < numHeld; ++i)
            if (held[i].note == n)
            {
                std::copy (held + i + 1, held + numHeld, held + i);
                --numHeld;
                return;
            }
    }

    void dropReleased()
    {
        if (settings.latch || pedal)
            return;
        int k = 0;
        for (int i = 0; i < numHeld; ++i)
            if (phys[held[i].note])
                held[k++] = held[i];
        numHeld = k;
    }

    double triggerTime (int64_t index) const
    {
        return (double) index + ((index & 1) != 0 ? settings.swing * 0.5 : 0.0);
    }

    // 拍の数え方を target に移す。鳴っている音の止める時刻も一緒にずらす
    void moveGrid (double target, bool resync)
    {
        shiftSounding (target - grid);
        grid = target;
        if (resync && running)
            nextIndex = (int64_t) std::ceil (grid - 1.0e-6);
    }

    void shiftSounding (double delta)
    {
        for (int i = 0; i < numSounding; ++i)
            sounding[i].offAt += delta;
        firstChord.at += delta;
        firstChord.offAt += delta;
    }

    template <class Emit>
    void releaseTies (int offset, Emit& emit)
    {
        for (int i = 0; i < numSounding;)
            if (sounding[i].tie)
            {
                emit (offset, false, sounding[i].note, 0.0f, sounding[i].channel);
                sounding[i] = sounding[--numSounding];
            }
            else
                ++i;
    }

    int fold (int n) const
    {
        while (n > 127) n -= settings.octaveKeys;
        while (n < 0) n += settings.octaveKeys;
        return n;
    }

    uint32_t nextRandom()
    {
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        return rng;
    }

    // seqCounter 番目に鳴らす音を notes に入れて、数を返す
    int chooseNotes (Held* notes)
    {
        const int h = numHeld, o = settings.octaves;
        Held sorted[128];
        std::copy (held, held + h, sorted);
        std::sort (sorted, sorted + h, [] (const Held& a, const Held& b) { return a.note < b.note; });
        const int m = h * o;
        auto upAt = [&] (const Held* list, int i) { return Held { list[i % h].note + settings.octaveKeys * (i / h), list[i % h].vel, list[i % h].channel }; };

        switch (settings.mode)
        {
            case Chord:
            {
                const int oct = seqCounter % o;
                for (int i = 0; i < h; ++i)
                    notes[i] = { sorted[i].note + settings.octaveKeys * oct, sorted[i].vel, sorted[i].channel };
                return h;
            }
            case Down:   notes[0] = upAt (sorted, m - 1 - seqCounter % m); return 1;
            case Played: notes[0] = upAt (held, seqCounter % m); return 1;
            case UpDown:
            {
                const int cycle = m > 1 ? 2 * m - 2 : 1;
                const int i = seqCounter % cycle;
                notes[0] = upAt (sorted, i < m ? i : 2 * m - 2 - i);
                return 1;
            }
            case Random:
            {
                int i = (int) (nextRandom() % (uint32_t) m);
                if (m > 1 && i == lastRandom)
                    i = (i + 1 + (int) (nextRandom() % (uint32_t) (m - 1))) % m;  // 同じ音を続けない
                lastRandom = i;
                notes[0] = upAt (sorted, i);
                return 1;
            }
            default:     notes[0] = upAt (sorted, seqCounter % m); return 1;
        }
    }

    template <class Emit>
    void trigger (int offset, double t, Emit& emit)
    {
        const int index = stepCounter % settings.length;
        const Step& st = settings.steps[index];
        currentStep = index;
        const bool first = stepCounter == 0;
        ++stepCounter;
        firstChord.active = false;
        const double next = triggerTime (nextIndex + 1);
        ++nextIndex;

        if (! st.play || numHeld == 0)
        {
            releaseTies (offset, emit);  // 休みの拍は、つないだ音も切る
            return;
        }
        Held notes[128];
        const int count = chooseNotes (notes);
        ++seqCounter;

        const bool tie = st.gate >= kTie;
        const double offAt = t + std::clamp ((double) st.gate, 0.01, 1.0) * (next - t);
        if (first && settings.mode == Chord)
            firstChord = { true, tie, t, offAt, settings.octaveKeys * st.oct, st.vel };
        bool keep[128] {};  // つないでいて、同じ音がまた鳴る（鳴らし直さずに伸ばす）
        for (int k = 0; k < count; ++k)
        {
            const int n = fold (notes[k].note + settings.octaveKeys * st.oct);
            const float vel = std::clamp (notes[k].vel * st.vel, 0.02f, 1.0f);
            int found = -1;
            for (int i = 0; i < numSounding; ++i)
                if (sounding[i].note == n) { found = i; break; }
            if (found >= 0 && sounding[found].tie)
            {
                sounding[found] = { n, offAt, tie, sounding[found].channel };  // 止めるときは、鳴らしたチャンネルで
                keep[found] = true;
                continue;
            }
            if (found >= 0)
            {
                emit (offset, false, n, 0.0f, sounding[found].channel);
                sounding[found] = sounding[--numSounding];
                keep[found] = keep[numSounding];
                keep[numSounding] = false;
            }
            emit (offset, true, n, vel, notes[k].channel);  // 次の音を先に鳴らしてから、つないだ音を止める（Mono でレガートになる）
            if (numSounding < 128)
            {
                keep[numSounding] = true;
                sounding[numSounding++] = { n, offAt, tie, notes[k].channel };
            }
        }
        for (int i = 0; i < numSounding;)
            if (sounding[i].tie && ! keep[i])
            {
                emit (offset, false, sounding[i].note, 0.0f, sounding[i].channel);
                sounding[i] = sounding[--numSounding];
                keep[i] = keep[numSounding];
                keep[numSounding] = false;
            }
            else
                ++i;
    }
};
