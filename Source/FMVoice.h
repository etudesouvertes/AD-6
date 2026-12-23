#pragma once

#include "Tuning.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include "AnalogOperator.h"
#include "Algorithms.h"
#include "DX7Envelope.h"
#include "Modulation.h"

enum class FMMode { LinearThroughZero = 0, LinearClipped, Exponential };

struct OpParams
{
    bool fixed = false;
    int coarse = 1, fine = 0, detune = 0;
    int level = 0, velSens = 0, ams = 0;
    std::array<int, 4> rates { 99, 99, 99, 99 }, levels { 99, 99, 99, 0 };
    int rateScale = 0, breakPoint = 39, leftDepth = 0, rightDepth = 0, leftCurve = 0, rightCurve = 0;
    float shape = 0.0f, drive = 0.0f;
    bool enabled = true;  // Off なら出力0（キャリアは無音、モジュレーターは変調なし）
    bool digital = false; // true: DX7方式（位相変調、Drift なし。Shape は波形、Drive はそのオペレーターのフィードバック）
};

// ブロックごとに読み出すパラメーターの値
struct VoiceParams
{
    const Tuning::Table* tuning = nullptr;  // 音律の表（nullptr = 12 平均律、今までと同じ計算）
    std::array<OpParams, 6> ops {};
    int algorithm = 0;       // 0〜31
    int feedback = 0;        // 0〜7
    FMMode mode = FMMode::LinearThroughZero;
    // Analog オペレーターのフィードバック。false: 位相（DX7と同じ、音程が安定）
    // true: 周波数（出力が偏って直流が乗り、音程が下がる。荒れた音向け）
    bool fbFreq = false;
    float drift = 0.3f;
    int transpose = 0;           // 半音
    bool keySync = true;         // 発音ごとにオシレーターの位相を0に戻す
    int numVoices = 16;          // 同時発音数（1〜kMaxVoices）
    int unison = 1;              // 1つの鍵盤で重ねるボイス数（1〜kMaxUnison）
    float uniDetune = 0.0f;      // 重ねたボイスの音程の広がり（セント、両端の差の半分）
    float uniSpread = 0.0f;      // 重ねたボイスの左右の広がり（0〜1）

    // 演奏モードとポルタメント
    enum class PlayMode { Poly = 0, Mono, Legato };
    PlayMode playMode = PlayMode::Poly;
    float glideTime = 0.0f;      // 秒（0でオフ）。音程の差に関係なく同じ時間で移動
    bool glideFingered = false;  // true: レガートで弾いたときだけグライド

    // LFO
    int lfoSpeed = 35, lfoDelay = 0, lfoPmd = 0, lfoAmd = 0, lfoWave = 0, pms = 3;
    double lfoHz = 0.0;  // 0 より大きければ Speed の代わりにこの周波数（テンポに合わせるとき）

    // MPE: チャンネル 1 = 全体用、2〜16 = 1 音ずつ用（ピッチベンド・プレッシャー・スライド）
    bool mpe = false;
    int mpeBend = 48;   // 1 音ずつのピッチベンドの幅（半音）
    int mpeSlide = 0;   // スライド（CC74）でモジュレーターの音量を上げ下げする深さ（0〜99）。MPE Off でも CC74 で効く
    bool lfoSync = true;

    // ピッチエンベロープ
    std::array<int, 4> pegRates { 99, 99, 99, 99 }, pegLevels { 50, 50, 50, 50 };

    // モジュレーションホイールの深さ（0〜99）
    int mwPitch = 50, mwAmp = 0;
    // アフタータッチ・ブレスコントローラーの深さ（0〜99）
    int atPitch = 0, atAmp = 0, bcPitch = 0, bcAmp = 0;

    int bendRange = 2;           // ピッチベンドの幅（半音）
    float masterTune = 440.0f;   // A4 の高さ（Hz）
};

constexpr int kMaxVoices = 32;
constexpr int kMaxUnison = 8;

class FMSound final : public juce::SynthesiserSound
{
public:
    bool appliesToNote (int) override { return true; }
    bool appliesToChannel (int) override { return true; }
};

// 1音分の音作りの状態（オシレーター・エンベロープなど）。
// 音を差し替えるときはこれをコピーし、古い音を短くフェードアウトさせる。
struct VoiceState
{
    std::array<AnalogOperator, 6> ops;
    std::array<DX7Envelope, 6> envs;
    DX7PitchEnvelope pitchEnv;
    std::array<int, 6> levelScaling {}, velOffset {}, rateScaling {};
    float fbHist[2] {};
    float selfFb[6][2] {};  // Digital オペレーター専用のフィードバック（直前 2 サンプル）
    int playedNote = 60;   // トランスポーズ後のノート番号
    int pitchWheel = 8192;  // 0〜16383（中央 8192）。幅は描くときに掛ける
    double lfoDelayState = 0.0;  // LFOディレイの進み（0〜1、発音ごとにリセット）
    double glideOct = 0.0, glideStep = 0.0;  // グライド: 目標の音程からのずれ（オクターブ）と1サンプルの変化量
    int unisonIndex = 0, unisonCount = 1;    // ユニゾン: 何番目か / 何個重ねたか（発音時に決まる）
    // MPE: 1 音ずつ用のチャンネルで鳴らした音の表情
    bool member = false;      // MPE の 1 音ずつ用チャンネル（2〜16）で鳴らしている
    int noteWheel = 8192;     // その音だけのピッチベンド
    float notePressure = 0.0f, noteSlide = 0.0f;  // スライドは −1〜+1（0 が中立）
};

// 6オペレーターのFMボイス
class FMVoice final : public juce::SynthesiserVoice
{
public:
    FMVoice (const VoiceParams& p, ModFeed& f, int voiceIndex) : params (p), feed (f), seedBase (voiceIndex * 7919 + 1) {}

    bool canPlaySound (juce::SynthesiserSound* s) override { return dynamic_cast<FMSound*> (s) != nullptr; }
    void startNote (int midiNote, float velocity, juce::SynthesiserSound*, int pitchWheel) override;
    void stopNote (float, bool allowTailOff) override;
    void pitchWheelMoved (int value) override;
    void controllerMoved (int, int) override {}
    void renderNextBlock (juce::AudioBuffer<float>&, int startSample, int numSamples) override;
    void setCurrentPlaybackSampleRate (double sr) override;

    // 次の発音・レガートで移る先のチャンネル（startVoice / legatoTo の直前に呼ぶ）
    void setNoteChannel (int ch) { nextChannel = ch; }
    int getNoteChannel() const { return noteChannel; }
    // MPE: チャンネルのピッチベンド・プレッシャー・スライドが動いた
    void channelWheel (int ch, int value);
    void channelPressure (int ch, float value);
    void channelSlide (int ch, float value);

    // フェードも待たずに空にする（出力を絞りきったバイパスや、鳴らし直しの準備のとき）
    void silence()
    {
        for (auto& e : state.envs)
            e.reset();
        for (auto& f : fades)
            f.remaining = 0;
        clearCurrentNote();
    }

    // 次の発音をユニゾンの何番目として鳴らすか（startVoice の直前に呼ぶ）
    void setUnison (int index, int count) { nextUnisonIndex = index; nextUnisonCount = count; }

    // レガート: エンベロープを続けたまま音程だけ変える
    void legatoTo (int midiNote, bool glide);
    // 鳴らしている鍵盤（レガートで移った先。JUCE の getCurrentlyPlayingNote は最初の鍵盤のまま）
    int getSoundingNote() const { return soundingNote; }
    // 今の音程（トランスポーズ後のノート番号、グライド中の位置を含む）
    double currentPitch() const { return pitchOf (state.playedNote) + state.glideOct * 12.0; }
    // 鍵盤の高さ（ノート番号と同じ尺度。音律があれば表の周波数から）
    double pitchOf (int note) const { return params.tuning != nullptr ? params.tuning->pitch (note) : (double) note; }

private:
    void startGlide (VoiceState& s, double fromPitch) const;
    void setNoteScaling (VoiceState& s, int playedNote) const;
    static double bendFromWheel (int wheel, int semitones) { return std::exp2 ((wheel - 8192) / 8192.0 * semitones / 12.0); }
    int outLevelFor (const VoiceState& s, size_t op) const;
    void updateEnvelopes (VoiceState& s) const;
    void startFadeOut();

    // s を鳴らして out に加える。gain は開始時の音量、gainStep は1サンプルごとの変化。
    // 鳴り終わったら false を返す
    bool render (VoiceState& s, juce::AudioBuffer<float>& out, int startSample, int numSamples, float gain, float gainStep);

    const VoiceParams& params;
    ModFeed& feed;
    const int seedBase;

    VoiceState state;
    int nextUnisonIndex = 0, nextUnisonCount = 1;
    int soundingNote = -1;
    int nextChannel = 1, noteChannel = 1;
    void startExpression (VoiceState& s, int wheel);  // MPE: 鳴らし始めにチャンネルの表情を写す

    // 差し替え・強制停止された音のフェードアウト（続けて止めても切れないよう2つ）
    struct Fade { VoiceState state; int remaining = 0; };
    std::array<Fade, 2> fades;
    int fadeLength = 1;
};

// LFOとモジュレーションホイールを全ボイスへ配り、同時発音数を制限するシンセ本体
class FMSynth final : public juce::Synthesiser
{
public:
    explicit FMSynth (const VoiceParams& p) : params (p) {}
    void setLfoPhase (double p) { feed.lfo.setPhase (p); }  // 曲の拍の位置に合わせる

    ModFeed& getFeed() { return feed; }

    void prepareModulation (double newSampleRate, int maxSamples)
    {
        heldNotes.reserve (128);  // 演奏中にメモリを確保しないように
        feed.lfo.setSampleRate (newSampleRate);
        feed.lfoValues.assign ((size_t) juce::jmax (1, maxSamples), 0.5f);
    }

    // 鳴っている音・押さえている鍵・ペダルをすべて忘れる
    void silence()
    {
        const juce::ScopedLock sl (lock);
        allNotesOff (0, false);
        forEachVoice ([] (FMVoice& v) { v.silence(); });
    }

    // CC 120（All Sound Off）は余韻も残さず止める（JUCE の標準は CC 123 と同じ扱い）。CC 121 はコントローラーを戻す
    void handleMidiEvent (const juce::MidiMessage& m) override
    {
        if (m.isAllSoundOff())
            allNotesOff (m.getChannel(), false);
        else if (m.isResetAllControllers())
            resetControllers (m.getChannel());
        else
            juce::Synthesiser::handleMidiEvent (m);
    }

    void handleController (int channel, int controller, int value) override
    {
        if (controller == 1)
            feed.modWheel = (float) value / 127.0f;
        else if (controller == 2)
            feed.breath = (float) value / 127.0f;
        else if (controller == 74)  // スライド（MPE の Timbre）
        {
            // 64 を中立（0）に −1〜+1
            const float v = value >= 64 ? (float) (value - 64) / 63.0f : (float) (value - 64) / 64.0f;
            if (params.mpe && channel != 1 && juce::isPositiveAndBelow (channel, 17))
            {
                feed.chSlide[(size_t) channel] = v;
                forEachVoice ([&] (FMVoice& fv) { fv.channelSlide (channel, v); });
            }
            else
                feed.slide = v;
        }
        juce::Synthesiser::handleController (channel, controller, value);
    }

    void handleChannelPressure (int channel, int value) override
    {
        const float v = (float) value / 127.0f;
        if (params.mpe && channel != 1 && juce::isPositiveAndBelow (channel, 17))
        {
            feed.chPressure[(size_t) channel] = v;
            forEachVoice ([&] (FMVoice& fv) { fv.channelPressure (channel, v); });
        }
        else
            feed.aftertouch = v;
        juce::Synthesiser::handleChannelPressure (channel, value);
    }

    void handlePitchWheel (int channel, int value) override
    {
        if (juce::isPositiveAndBelow (channel, 17))
            feed.chWheel[(size_t) channel] = value;
        if (! params.mpe)
        {
            juce::Synthesiser::handlePitchWheel (channel, value);
            return;
        }
        // MPE: 全体用（1）は全部の音、1 音ずつ用（2〜16）はそのチャンネルの音だけ
        const juce::ScopedLock sl (lock);
        if (juce::isPositiveAndNotGreaterThan (channel, 16) && channel > 0)
            lastPitchWheelValues[channel - 1] = value;
        forEachVoice ([&] (FMVoice& fv) { fv.channelWheel (channel, value); });
    }

protected:
    void renderVoices (juce::AudioBuffer<float>& buffer, int startSample, int numSamples) override;

    // 先頭の numVoices 個のボイスだけを使う
    juce::SynthesiserVoice* findFreeVoice (juce::SynthesiserSound*, int midiChannel, int midiNoteNumber,
                                           bool stealIfNoneAvailable) const override;
    juce::SynthesiserVoice* findVoiceToSteal (juce::SynthesiserSound*, int midiChannel, int midiNoteNumber) const override;

public:
    void noteOn (int midiChannel, int midiNoteNumber, float velocity) override;
    void noteOff (int midiChannel, int midiNoteNumber, float velocity, bool allowTailOff) override;
    void allNotesOff (int midiChannel, bool allowTailOff) override;
    // MPE では、全体用チャンネル（1）のペダルを 1 音ずつのチャンネル（2〜16）の音にも効かせる（MPE の鍵盤はペダルを 1 で送る）
    void handleSustainPedal (int midiChannel, bool isDown) override
    {
        const bool all = params.mpe && midiChannel == 1;
        for (int ch = all ? 1 : midiChannel; ch <= (all ? 16 : midiChannel); ++ch)
        {
            if (juce::isPositiveAndBelow (ch, (int) pedalDown.size()))
                pedalDown[(size_t) ch] = isDown;
            juce::Synthesiser::handleSustainPedal (ch, isDown);
        }
    }
    void handleSostenutoPedal (int midiChannel, bool isDown) override
    {
        const bool all = params.mpe && midiChannel == 1;
        for (int ch = all ? 1 : midiChannel; ch <= (all ? 16 : midiChannel); ++ch)
            juce::Synthesiser::handleSostenutoPedal (ch, isDown);
    }

private:
    // ホイール・ブレス・アフタータッチ・ベンド・ペダルを初めの位置へ（CC 74 は、決まりにより戻さない）
    void resetControllers (int channel)
    {
        handleController (channel, 1, 0);
        handleController (channel, 2, 0);
        handleChannelPressure (channel, 0);
        handlePitchWheel (channel, 8192);
        if (channel > 0 && channel <= 16)
            lastPitchWheelValues[channel - 1] = 8192;
        handleSustainPedal (channel, false);
        handleSostenutoPedal (channel, false);
    }

    template <typename F>
    void forEachVoice (F&& f)
    {
        for (int i = 0; i < getNumVoices(); ++i)
            if (auto* v = dynamic_cast<FMVoice*> (getVoice (i)))
                f (*v);
    }
    bool isMono() const { return params.playMode != VoiceParams::PlayMode::Poly; }
    int activeVoiceCount() const
    {
        const int available = juce::jmin (kMaxVoices, getNumVoices());
        return isMono() ? juce::jlimit (1, available, params.unison) : juce::jlimit (1, available, params.numVoices);
    }
    // 1つの鍵盤で重ねるボイス数（使えるボイス数を超えない）
    int unisonCount() const { return juce::jlimit (1, juce::jmin (kMaxUnison, activeVoiceCount()), params.unison); }
    FMVoice* monoVoice (int i) const { return dynamic_cast<FMVoice*> (getVoice (i)); }
    bool shouldGlide (bool playedLegato) const { return params.glideTime > 0.0f && (! params.glideFingered || playedLegato); }
    // Mono/Legato: 1つのボイスで note を鳴らし直す（グライドの出発点を決めてから発音）
    void monoRetrigger (int midiChannel, int note, float velocity, bool playedLegato);

    std::vector<int> heldNotes;  // 押さえている鍵盤（押した順）
    std::array<bool, 17> pedalDown {};  // チャンネルごとのサスティンペダル
    float lastVelocity = 0.8f;

    const VoiceParams& params;
    ModFeed feed;
};
