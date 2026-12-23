#include "FMVoice.h"

namespace
{
// 指数FM: 変調指数(rad) 1あたりのオクターブ数
constexpr double kExpOctavesPerIndex = 0.25;
// 差し替え・強制停止時のフェードアウト時間
constexpr double kFadeSeconds = 0.005;
} // namespace

void FMVoice::setCurrentPlaybackSampleRate (double sr)
{
    SynthesiserVoice::setCurrentPlaybackSampleRate (sr);
    if (sr <= 0.0)
        return;

    for (size_t i = 0; i < 6; ++i)
    {
        state.ops[i].prepare (sr, seedBase * 8 + (int) i);
        state.envs[i].setSampleRate (sr);
    }
    state.pitchEnv.setSampleRate (sr);
    fadeLength = juce::jmax (1, (int) (kFadeSeconds * sr));
    for (auto& f : fades)
        f.remaining = 0;
}

// 出力レベル＋レベルスケーリング＋ベロシティ（DX7と同じ計算）
int FMVoice::outLevelFor (const VoiceState& s, size_t op) const
{
    const int lv = std::min (127, DX7::scaleOutLevel (params.ops[op].level) + s.levelScaling[op]);
    return std::max (0, (lv << 5) + s.velOffset[op]);
}

void FMVoice::updateEnvelopes (VoiceState& s) const
{
    for (size_t i = 0; i < 6; ++i)
    {
        const auto& o = params.ops[i];
        s.envs[i].setParameters (o.rates, o.levels, outLevelFor (s, i), s.rateScaling[i]);
    }
}

// 今鳴っている音をフェードアウト用にコピーする
void FMVoice::startFadeOut()
{
    if (! isVoiceActive())
        return;
    auto* slot = &fades[0];
    for (auto& f : fades)
        if (f.remaining < slot->remaining)
            slot = &f;
    slot->state = state;
    slot->remaining = fadeLength;
}

// ノート番号に応じたキーボード・スケーリング（レベル・レート）
void FMVoice::setNoteScaling (VoiceState& s, int playedNote) const
{
    s.playedNote = playedNote;
    for (size_t i = 0; i < 6; ++i)
    {
        const auto& o = params.ops[i];
        s.levelScaling[i] = DX7::scaleLevel (playedNote, o.breakPoint, o.leftDepth, o.rightDepth, o.leftCurve, o.rightCurve);
        s.rateScaling[i]  = DX7::scaleRate (playedNote, o.rateScale);
    }
}

void FMVoice::startGlide (VoiceState& s, double fromPitch) const
{
    s.glideOct = s.glideStep = 0.0;
    if (params.glideTime <= 0.0f || std::isnan (fromPitch) || getSampleRate() <= 0.0)
        return;
    s.glideOct = (fromPitch - pitchOf (s.playedNote)) / 12.0;
    s.glideStep = s.glideOct / (params.glideTime * getSampleRate());
}

void FMVoice::startExpression (VoiceState& s, int wheel)
{
    noteChannel = nextChannel;
    s.member = params.mpe && noteChannel != 1;
    const auto ch = (size_t) juce::jlimit (0, 16, noteChannel);
    if (s.member)
    {
        s.noteWheel = wheel;
        s.pitchWheel = feed.chWheel[1];  // 全体用チャンネルのベンド
        s.notePressure = feed.chPressure[ch];
        s.noteSlide = feed.chSlide[ch];
    }
    else
    {
        s.pitchWheel = wheel;
        s.noteWheel = 8192;
        s.notePressure = 0.0f;
        s.noteSlide = 0.0f;
    }
}

void FMVoice::channelWheel (int ch, int value)
{
    if (! isVoiceActive())
        return;
    if (state.member)
    {
        if (ch == 1)
            state.pitchWheel = value;
        else if (ch == noteChannel)
            state.noteWheel = value;
    }
    else if (ch == noteChannel)
        state.pitchWheel = value;
}

void FMVoice::channelPressure (int ch, float value)
{
    if (isVoiceActive() && state.member && ch == noteChannel)
        state.notePressure = value;
}

void FMVoice::channelSlide (int ch, float value)
{
    if (isVoiceActive() && state.member && ch == noteChannel)
        state.noteSlide = value;
}

void FMVoice::legatoTo (int midiNote, bool glide)
{
    const double from = currentPitch();
    if (params.mpe && nextChannel != noteChannel)  // MPE: 移った先の音のチャンネルの表情に
        startExpression (state, feed.chWheel[(size_t) juce::jlimit (0, 16, nextChannel)]);
    soundingNote = midiNote;
    setNoteScaling (state, juce::jlimit (0, 127, midiNote + params.transpose));
    startGlide (state, glide ? from : std::numeric_limits<double>::quiet_NaN());
    feed.lastPitch = pitchOf (state.playedNote);
}

void FMVoice::startNote (int midiNote, float vel, juce::SynthesiserSound*, int pitchWheel)
{
    auto& s = state;
    s.unisonIndex = nextUnisonIndex;
    s.unisonCount = nextUnisonCount;
    nextUnisonIndex = 0;
    nextUnisonCount = 1;
    soundingNote = midiNote;
    setNoteScaling (s, juce::jlimit (0, 127, midiNote + params.transpose));
    startGlide (s, feed.glideFrom);
    feed.glideFrom = std::numeric_limits<double>::quiet_NaN();
    feed.lastPitch = pitchOf (s.playedNote);
    const int midiVelocity = juce::jlimit (0, 127, juce::roundToInt (vel * 127.0f));
    startExpression (s, pitchWheel);
    s.fbHist[0] = s.fbHist[1] = 0.0f;
    for (auto& h : s.selfFb)
        h[0] = h[1] = 0.0f;
    s.lfoDelayState = 0.0;
    feed.lfo.keyDown();
    s.pitchEnv.setParameters (params.pegRates, params.pegLevels);
    s.pitchEnv.noteOn();

    for (size_t i = 0; i < 6; ++i)
    {
        s.velOffset[i] = DX7::scaleVelocity (midiVelocity, params.ops[i].velSens);
        s.ops[i].noteOn (params.drift, params.keySync, s.unisonCount > 1);
    }
    updateEnvelopes (s);
    for (auto& e : s.envs)
        e.noteOn();
}

void FMVoice::stopNote (float, bool allowTailOff)
{
    // 離鍵後の余韻がすでに終わり、Level 4 の音量で鳴り続けている音（All Notes Off など）は短いフェードで止める
    bool holdingL4 = true;
    for (const auto& e : state.envs)
        holdingL4 &= ! e.isActive();
    if (! allowTailOff || holdingL4)
    {
        // 即停止（音の差し替え・All Notes Off など）: ブツッと切らずに短くフェードアウト
        startFadeOut();
        for (auto& e : state.envs)
            e.reset();
        clearCurrentNote();
        return;
    }

    for (auto& e : state.envs)
        e.noteOff();
    state.pitchEnv.noteOff();
}

void FMVoice::pitchWheelMoved (int value)
{
    if (! state.member)  // MPE の 1 音ずつ用チャンネルの音は channelWheel で受ける
        state.pitchWheel = value;
}

void FMVoice::renderNextBlock (juce::AudioBuffer<float>& out, int startSample, int numSamples)
{
    for (auto& f : fades)
    {
        if (f.remaining <= 0)
            continue;
        const int n = juce::jmin (numSamples, f.remaining);
        const float step = 1.0f / (float) fadeLength;
        render (f.state, out, startSample, n, (float) f.remaining * step, -step);
        f.remaining -= n;
    }

    if (isVoiceActive() && ! render (state, out, startSample, numSamples, 1.0f, 0.0f))
    {
        for (auto& e : state.envs)
            e.reset();
        clearCurrentNote();
    }
}

bool FMVoice::render (VoiceState& st, juce::AudioBuffer<float>& out, int startSample, int numSamples, float gain, float gainStep)
{
    updateEnvelopes (st);
    st.pitchEnv.setParameters (params.pegRates, params.pegLevels);

    const auto& p = params;
    const auto& alg = AlgorithmTable::get()[(size_t) juce::jlimit (0, 31, p.algorithm)];
    const double invSr = 1.0 / getSampleRate();
    const double tuneRatio = p.masterTune / 440.0;  // 固定周波数のオペレーターも一緒にずらす
    const double noteHz = (p.tuning != nullptr ? p.tuning->hz[(size_t) juce::jlimit (0, 127, st.playedNote)]
                                               : juce::MidiMessage::getMidiNoteInHertz (st.playedNote)) * tuneRatio;
    double bendRatio = bendFromWheel (st.pitchWheel, juce::jlimit (0, 12, p.bendRange));
    if (st.member)  // MPE: その音だけのベンド
        bendRatio *= bendFromWheel (st.noteWheel, juce::jlimit (1, 96, p.mpeBend));

    // ブロック中は固定の値
    std::array<double, 6> nominalHz {};
    std::array<bool, 6> followsPitch {};
    for (size_t i = 0; i < 6; ++i)
    {
        const auto& o = p.ops[i];
        const double detune = std::exp2 (DX7::detuneCents (noteHz, o.detune) / 1200.0);
        if (o.fixed)
        {
            nominalHz[i] = DX7::fixedHz (o.coarse, o.fine) * tuneRatio * detune;
        }
        else
        {
            const double ratio = DX7::ratioOf (o.coarse, o.fine);
            nominalHz[i] = noteHz * bendRatio * ratio * detune;
        }
        followsPitch[i] = ! o.fixed;
    }
    const double fbAmount = DX7::feedbackIndex (p.feedback);
    float outGain = 0.2f / std::sqrt ((float) alg.numCarriers);

    // ユニゾン: 重ねたボイスを音程は -Detune〜+Detune、定位は左〜右に均等に並べる
    std::array<float, 2> chGain { 1.0f, 1.0f };
    if (st.unisonCount > 1)
    {
        const double pos = 2.0 * st.unisonIndex / (st.unisonCount - 1) - 1.0; // -1〜+1
        const double ratio = std::exp2 (pos * p.uniDetune / 1200.0);
        for (size_t i = 0; i < 6; ++i)
            if (followsPitch[i])
                nominalHz[i] *= ratio;
        // 等パワーの定位（中央で左右とも1）
        const double angle = (pos * p.uniSpread + 1.0) * juce::MathConstants<double>::pi * 0.25;
        chGain = { (float) (std::sqrt (2.0) * std::cos (angle)), (float) (std::sqrt (2.0) * std::sin (angle)) };
        outGain /= std::sqrt ((float) st.unisonCount);
    }

    // LFO・コントローラー（ホイール・アフタータッチ・ブレス）の深さ（ブロック中は固定）
    const auto [delayRate1, delayRate2] = DX7Mod::lfoDelayRates (p.lfoDelay);
    const double delayInc1 = delayRate1 * invSr, delayInc2 = delayRate2 * invSr;
    const double pitchSens = DX7Mod::pitchModSens (p.pms) * DX7Mod::kPitchModScale;
    // コントローラーの深さは DX7 と同じく足し合わせ、99 相当で頭打ち
    const double pressure = st.member ? std::max ((double) feed.aftertouch, (double) st.notePressure) : (double) feed.aftertouch;
    const auto ctrlDepth = [&] (int mw, int at, int bc)
    {
        const double sum = DX7Mod::modDepth (mw) * (double) feed.modWheel
                         + DX7Mod::modDepth (at) * pressure
                         + DX7Mod::modDepth (bc) * (double) feed.breath;
        return std::min (sum, (double) DX7Mod::modDepth (99));
    };
    const double pmd = DX7Mod::modDepth (p.lfoPmd), mwPitch = ctrlDepth (p.mwPitch, p.atPitch, p.bcPitch);
    const double amd = DX7Mod::modDepth (p.lfoAmd) / 255.0, mwAmp = ctrlDepth (p.mwAmp, p.atAmp, p.bcAmp) / 255.0;
    std::array<double, 6> ampSens {};
    for (size_t i = 0; i < 6; ++i)
        ampSens[i] = DX7Mod::ampModSens (p.ops[i].ams) / 255.0 * DX7Mod::kAmpModMaxOctaves;
    // スライド（CC74）: モジュレーターの音量を、64 を中立に ±24 段（±18 dB）まで上げ下げして明るさを変える
    float slideGain = 1.0f;
    {
        const float sl = st.member ? st.noteSlide : feed.slide;
        if (p.mpeSlide > 0 && sl != 0.0f)
            slideGain = (float) std::pow (10.0, sl * p.mpeSlide / 99.0 * 24.0 * 0.752575 / 20.0);
    }

    for (int n = 0; n < numSamples; ++n)
    {
        std::array<double, 6> modHz {};   // 線形FM用: 周波数偏移(Hz)
        std::array<double, 6> modIdx {};  // 指数FM用: 変調指数(rad)
        float mix = 0.0f;

        // LFOディレイ: 前半は揺れなし、後半で深さが0→最大
        double delayAmt = 1.0;
        if (st.lfoDelayState < 1.0)
        {
            st.lfoDelayState += st.lfoDelayState < 0.5 ? delayInc1 : delayInc2;
            delayAmt = st.lfoDelayState < 0.5 ? 0.0 : std::min (1.0, (st.lfoDelayState - 0.5) * 2.0);
        }

        // 音程: ピッチエンベロープ + LFO（PMDとホイールの大きい方）
        const double lfo = n < (int) feed.lfoValues.size() ? feed.lfoValues[(size_t) n] : 0.5;
        const double lfoPm1 = pmd * delayAmt * pitchSens * (lfo - 0.5);
        const double lfoPm2 = mwPitch * pitchSens * (lfo - 0.5);
        const double lfoOct = std::abs (lfoPm1) >= std::abs (lfoPm2) ? lfoPm1 : lfoPm2;
        // グライド: 目標の音程からのずれを一定の速さで0へ
        if (st.glideOct != 0.0)
        {
            const double next = st.glideOct - st.glideStep;
            st.glideOct = (next > 0.0) == (st.glideOct > 0.0) ? next : 0.0;
        }
        const double pitchRatio = std::exp2 (st.pitchEnv.next() + lfoOct + st.glideOct);

        // 音量の揺れ（0〜1）。オペレーターごとの感度を掛けて減衰量にする
        const double ampMod = std::max (amd * delayAmt, mwAmp) * lfo;

        for (int i = 5; i >= 0; --i)
        {
            const auto ui = (size_t) i;
            const auto& o = p.ops[ui];
            const double hz = nominalHz[ui] * (followsPitch[ui] ? pitchRatio : 1.0)
                            * (o.digital ? 1.0 : st.ops[ui].nextDriftRatio (p.drift));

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
            const double fb = (i == alg.fbDst && fbAmount > 0.0) ? 0.5 * (st.fbHist[0] + st.fbHist[1]) * fbAmount : 0.0;

            float amp = st.envs[ui].next();
            if (ampSens[ui] > 0.0 && ampMod > 0.0)
                amp *= (float) std::exp2 (-ampMod * ampSens[ui]);
            if (slideGain != 1.0f && ((alg.carrierMask >> ui) & 1u) == 0)
                amp *= slideGain;

            // Off のオペレーターはオシレーターを回さない（エンベロープは進めておく）
            float y = 0.0f;
            if (o.enabled)
            {
                if (o.digital)
                {
                    // デジタル: 変調指数(rad)をそのまま位相に足す（DX7と同じ位相変調）
                    double pm = devIdx + fb;
                    if (o.drive > 0.0f)  // このオペレーター専用のフィードバック（全体の Feedback と同じ計算）
                        pm += 0.5 * (st.selfFb[ui][0] + st.selfFb[ui][1]) * DX7::selfFeedbackIndex (o.drive);
                    y = (o.shape > 0.0f ? st.ops[ui].tickPMShaped (hz * invSr, pm, o.shape)
                                        : st.ops[ui].tickPM (hz * invSr, pm)) * amp;
                    if (o.drive > 0.0f)
                    {
                        st.selfFb[ui][1] = st.selfFb[ui][0];
                        st.selfFb[ui][0] = y;
                    }
                }
                else
                {
                    double fbPhase = 0.0;
                    if (p.fbFreq)
                    {
                        devHz += fb * hz;
                        devIdx += fb;
                    }
                    else
                        fbPhase = fb;

                    double instHz = 0.0;
                    switch (p.mode)
                    {
                        case FMMode::LinearThroughZero: instHz = hz + devHz; break;
                        case FMMode::LinearClipped:     instHz = std::max (0.0, hz + devHz); break;
                        case FMMode::Exponential:       instHz = hz * std::exp2 (kExpOctavesPerIndex * devIdx); break;
                    }
                    y = st.ops[ui].tick (instHz * invSr, o.shape, o.drive, fbPhase) * amp;
                }
            }

            // 変調指数 = 振幅 × 4π。モジュレーター周波数に比例した偏移にすることで位相変調(DX7)と同じ効き方になる
            modIdx[ui] = y * DX7::kMaxModIndex;
            modHz[ui] = modIdx[ui] * hz;

            if (i == alg.fbSrc)
            {
                st.fbHist[1] = st.fbHist[0];
                st.fbHist[0] = y;
            }
            if ((alg.carrierMask >> ui) & 1u)
                mix += y;
        }

        const float s = mix * outGain * gain;
        gain += gainStep;
        if (out.getNumChannels() == 1)
            out.addSample (0, startSample + n, s);
        else
            for (int ch = 0; ch < out.getNumChannels(); ++ch)
                out.addSample (ch, startSample + n, s * chGain[(size_t) juce::jmin (ch, 1)]);

        // キャリアのエンベロープがすべて終わったら発音終了
        bool anyCarrierActive = false;
        for (size_t i = 0; i < 6; ++i)
            if (((alg.carrierMask >> i) & 1u) && st.envs[i].isAudible())
                anyCarrierActive = true;

        if (! anyCarrierActive)
            return false;
    }
    return true;
}

//==============================================================================
void FMSynth::renderVoices (juce::AudioBuffer<float>& buffer, int startSample, int numSamples)
{
    if ((int) feed.lfoValues.size() < numSamples)
        feed.lfoValues.resize ((size_t) numSamples); // 通常は起きない（prepareModulationで確保済み）

    if (params.lfoHz > 0.0)
        feed.lfo.setRate (params.lfoHz, params.lfoWave, params.lfoSync);
    else
        feed.lfo.setParameters (params.lfoSpeed, params.lfoWave, params.lfoSync);
    for (int i = 0; i < numSamples; ++i)
        feed.lfoValues[(size_t) i] = feed.lfo.next();

    // 同時発音数を減らしたとき、範囲外で鳴っている音を止める（フェードアウト付き）
    for (int i = activeVoiceCount(); i < getNumVoices(); ++i)
        if (auto* v = getVoice (i); v != nullptr && v->isVoiceActive())
            v->stopNote (0.0f, false);

    juce::Synthesiser::renderVoices (buffer, startSample, numSamples);
}

juce::SynthesiserVoice* FMSynth::findFreeVoice (juce::SynthesiserSound* sound, int midiChannel, int midiNoteNumber,
                                                bool stealIfNoneAvailable) const
{
    const juce::ScopedLock sl (lock);
    for (int i = 0; i < activeVoiceCount(); ++i)
        if (auto* v = getVoice (i); ! v->isVoiceActive() && v->canPlaySound (sound))
            return v;

    return stealIfNoneAvailable ? findVoiceToSteal (sound, midiChannel, midiNoteNumber) : nullptr;
}

// 奪う音の優先順位: 離鍵済み（余韻）の古い音 → 押されている古い音
juce::SynthesiserVoice* FMSynth::findVoiceToSteal (juce::SynthesiserSound* sound, int, int) const
{
    juce::SynthesiserVoice* oldestReleased = nullptr;
    juce::SynthesiserVoice* oldestHeld = nullptr;
    for (int i = 0; i < activeVoiceCount(); ++i)
    {
        auto* v = getVoice (i);
        if (! v->canPlaySound (sound))
            continue;
        auto& slot = v->isPlayingButReleased() ? oldestReleased : oldestHeld;
        if (slot == nullptr || v->wasStartedBefore (*slot))
            slot = v;
    }
    return oldestReleased != nullptr ? oldestReleased : oldestHeld;
}

//==============================================================================
// 演奏モード（Poly / Mono / Legato）とグライド
void FMSynth::noteOn (int midiChannel, int midiNoteNumber, float velocity)
{
    const juce::ScopedLock sl (lock);
    // 音律の割り当てで「鳴らさない」鍵盤
    if (params.tuning != nullptr && ! params.tuning->mapped[(size_t) juce::jlimit (0, 127, midiNoteNumber + params.transpose)])
        return;
    const bool playedLegato = ! heldNotes.empty();  // 他の鍵盤を押さえたまま弾いた
    heldNotes.erase (std::remove (heldNotes.begin(), heldNotes.end(), midiNoteNumber), heldNotes.end());
    heldNotes.push_back (midiNoteNumber);
    lastVelocity = velocity;

    if (! isMono())
    {
        const double glideFrom = shouldGlide (playedLegato) ? feed.lastPitch : std::numeric_limits<double>::quiet_NaN();
        auto* sound = getSound (0).get();
        if (sound == nullptr)
            return;

        // 同じ鍵盤がまだ鳴っていれば離鍵扱いにしてから鳴らし直す（JUCE標準と同じ）
        for (int i = 0; i < getNumVoices(); ++i)
            if (auto* v = dynamic_cast<FMVoice*> (getVoice (i));
                v != nullptr && v->isVoiceActive() && v->getSoundingNote() == midiNoteNumber && v->isPlayingChannel (midiChannel))
                stopVoice (v, 1.0f, true);

        const int count = unisonCount();
        for (int u = 0; u < count; ++u)
            if (auto* v = dynamic_cast<FMVoice*> (findFreeVoice (sound, midiChannel, midiNoteNumber, isNoteStealingEnabled())))
            {
                v->setUnison (u, count);
                v->setNoteChannel (midiChannel);
                feed.glideFrom = glideFrom;
                startVoice (v, sound, midiChannel, midiNoteNumber, velocity);
            }
        feed.glideFrom = std::numeric_limits<double>::quiet_NaN();
        return;
    }

    auto* v = monoVoice (0);
    if (v == nullptr)
        return;

    if (params.playMode == VoiceParams::PlayMode::Legato && playedLegato && v->isVoiceActive() && v->isKeyDown())
    {
        for (int u = 0; u < activeVoiceCount(); ++u)
            if (auto* uv = monoVoice (u); uv != nullptr && uv->isVoiceActive())
            {
                uv->setNoteChannel (midiChannel);
                uv->legatoTo (midiNoteNumber, shouldGlide (true));
            }
    }
    else
    {
        monoRetrigger (midiChannel, midiNoteNumber, velocity, playedLegato);
    }
}

void FMSynth::monoRetrigger (int midiChannel, int note, float velocity, bool playedLegato)
{
    auto* v = monoVoice (0);
    auto* sound = getSound (0).get();
    if (v == nullptr || sound == nullptr)
        return;

    const double glideFrom = shouldGlide (playedLegato) ? (v->isVoiceActive() ? v->currentPitch() : feed.lastPitch)
                                                        : std::numeric_limits<double>::quiet_NaN();
    // 先頭からユニゾンの数だけのボイスで鳴らす（鳴っている音は短いフェードで止まる）
    const int count = activeVoiceCount();
    for (int u = 0; u < count; ++u)
        if (auto* uv = monoVoice (u))
        {
            uv->setUnison (u, count);
            uv->setNoteChannel (midiChannel);
            feed.glideFrom = glideFrom;
            startVoice (uv, sound, midiChannel, note, velocity);
        }
    feed.glideFrom = std::numeric_limits<double>::quiet_NaN();
}

void FMSynth::noteOff (int midiChannel, int midiNoteNumber, float velocity, bool allowTailOff)
{
    const juce::ScopedLock sl (lock);
    const bool wasSounding = ! heldNotes.empty() && heldNotes.back() == midiNoteNumber;
    heldNotes.erase (std::remove (heldNotes.begin(), heldNotes.end(), midiNoteNumber), heldNotes.end());

    if (! isMono())
    {
        juce::Synthesiser::noteOff (midiChannel, midiNoteNumber, velocity, allowTailOff);
        // レガートで移った音（JUCE は最初の鍵盤として覚えている）も、実際に鳴らしている鍵盤で止める
        for (int i = 0; i < getNumVoices(); ++i)
        {
            auto* v = dynamic_cast<FMVoice*> (getVoice (i));
            if (v == nullptr || ! v->isVoiceActive() || ! v->isKeyDown() || ! v->isPlayingChannel (midiChannel)
                || v->getSoundingNote() != midiNoteNumber || v->getCurrentlyPlayingNote() == midiNoteNumber)
                continue;
            v->setKeyDown (false);
            if (! (v->isSustainPedalDown() || v->isSostenutoPedalDown()))
                stopVoice (v, velocity, allowTailOff);
        }
        return;
    }

    if (! wasSounding)
        return; // 鳴っていない（後から押した音に隠れている）鍵盤を離しただけ

    auto* v = monoVoice (0);
    if (v == nullptr || ! v->isVoiceActive())
        return;

    if (! heldNotes.empty())
    {
        // まだ押さえている前の音に戻る
        const int prev = heldNotes.back();
        if (params.playMode == VoiceParams::PlayMode::Legato)
        {
            for (int u = 0; u < activeVoiceCount(); ++u)
                if (auto* uv = monoVoice (u); uv != nullptr && uv->isVoiceActive())
                    uv->legatoTo (prev, shouldGlide (true));
        }
        else
        {
            monoRetrigger (midiChannel, prev, lastVelocity, true);
        }
        return;
    }

    const bool pedal = juce::isPositiveAndBelow (midiChannel, (int) pedalDown.size()) && pedalDown[(size_t) midiChannel];
    for (int u = 0; u < activeVoiceCount(); ++u)
    {
        auto* uv = monoVoice (u);
        if (uv == nullptr || ! uv->isVoiceActive())
            continue;
        if (pedal)
        {
            uv->setKeyDown (false);
            uv->setSustainPedalDown (true); // ペダルを離したときに止まる
        }
        else
        {
            stopVoice (uv, velocity, allowTailOff);
        }
    }
}

void FMSynth::allNotesOff (int midiChannel, bool allowTailOff)
{
    {
        const juce::ScopedLock sl (lock);
        heldNotes.clear();
        pedalDown.fill (false);
    }
    // MPE では、全体用チャンネル（1）で送られたら 1 音ずつのチャンネルの音も止める
    juce::Synthesiser::allNotesOff (params.mpe && midiChannel == 1 ? 0 : midiChannel, allowTailOff);
}
