#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include "FMVoice.h"
#include "ParamDefs.h"
#include "SysexBank.h"
#include "AudioTap.h"
#include "VoiceFile.h"
#include "Effects.h"
#include "Arpeggiator.h"
#include <bitset>

class DiapasonProcessor final : public juce::AudioProcessor,
                                private juce::AudioProcessorParameter::Listener,
                                private juce::Timer
{
public:
    DiapasonProcessor();
    ~DiapasonProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { stopRequested = true; }  // ホストが処理を止めた。片付けは次に音を作るときに（どのスレッドから呼ばれてもよいように）
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override;  // EG の余韻（離鍵後）＋ディレイとリバーブの残響
    double releaseTailSeconds() const;             // EG の余韻だけ（確認用ツールからも呼ぶ）

    // DAW のプログラム一覧: 0 = Init、1〜 = 同梱の音色（埋め込んだもの。カテゴリー順・名前順）
    //   今と同じ番号を選んだときは何もしない（プロジェクトを開いたときに調整した音を上書きしない）。
    //   MIDI のプログラムチェンジも同じ番号で選ぶ
    int getNumPrograms() override { return 1 + (int) factoryPrograms.size(); }
    int getCurrentProgram() override { return currentProgram.load(); }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}
    void applyPendingProgram() { applyPending(); }  // 検査用: 後回しにした切り替え（プログラム・MCM の MPE）をすぐ行う

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;
    AudioTap scopeTap;  // Scope ページ用の出力のコピー

    // DX7 .syx バンク（メッセージスレッドから使う）
    bool loadSyx (const juce::MemoryBlock& data, const juce::String& name, juce::String& message);
    void applyBankVoice (int index);
    // .syx の音色をパラメーターの値（つまみの単位）に。DX7 にない値は含めない
    static std::vector<std::pair<juce::String, float>> syxVoiceValues (const DX7Sysex::Voice& v, bool oscDigital);
    // .syx の音色を .hfm に書き出す（今の音には触れない）。DX7 にない値は初期値
    bool writeSyxVoiceFile (const DX7Sysex::Voice& v, bool oscDigital, const VoiceFile::Info& info, const juce::File& file);
    void initVoice();  // 全パラメーターを初期値へ（サイン波1つ）
    bool isOperatorOn (int op) const { return opRaw[(size_t) op][OpParam::enabled]->load() > 0.5f; }
    bool isOperatorDigital (int op) const { return opRaw[(size_t) op][OpParam::osc]->load() > 0.5f; }
    // .syx の音色を選んだときのオシレーター（false = Analog, true = Digital）。状態に保存する。
    // 変更時、.syx の音色を選んでいれば全オペレーターをその種類にする
    bool getSyxOscDigital() const { return syxOscDigital; }
    void setSyxOscDigital (bool digital);
    void toggleOperator (int op);
    // 音律（プロジェクトに保存。音色には入れない）。読めなければ error に理由を入れ、今の音律のまま
    bool setTuning (const Tuning::Settings& settings, juce::String& error);
    const Tuning::Settings& getTuning() const { return tuningSettings; }
    const Tuning::Scale& getTuningScale() const { return tuningScale; }
    const Tuning::Table& getTuningTable() const { return tuningTables.back() != nullptr ? *tuningTables.back() : defaultTable; }
    int getTuningVersion() const { return tuningVersion.load(); }
    // 今のテンポ: DAW のもの。分からなければ（Standalone など）Arp ページの Tempo
    double getHostBpm() const { const double host = hostTempo.load(); return host > 0.0 ? host : (double) arpBpmRaw->load(); }
    bool hasHostTempo() const { return hostTempo.load() > 0.0; }
    // アルペジエーター
    std::atomic<int> arpStepShown { -1 };  // 鳴らしている拍（0〜31、止まっていれば -1）。Arp ページに出す
    void resetArpSteps();                  // 全部の拍を初期値に（元に戻すは 1 回分）
    // オペレーターのコピー＆ペースト。コピーは文字（JSON）にして、クリップボードに入れる（別の Diapason にも貼れる）
    juce::String copyOperator (int op) const;
    static bool isOperatorClipboard (const juce::String& text);
    static int operatorClipboardSource (const juce::String& text);  // コピー元の番号（0〜5、分からなければ -1）
    bool pasteOperator (int op, const juce::String& text, OpParam::Group group);  // 元に戻すは 1 回分

    // PCキーボードの Z キーに割り当てるオクターブ（MIDIノート = 12 × この値）。画面の設定、状態に保存する
    std::atomic<int> pcKeyOctave { 5 }; // 5 → Z = C3 (ノート60)
    // 画面下のミニスコープを表示するか。画面の設定、状態に保存する
    std::atomic<bool> miniScopeShown { true };
    std::atomic<bool> scope3D { false };  // Scope ページを 3D で見るか。状態に保存する
    std::atomic<float> uiScale { 0.0f };  // 画面の拡大率（0 = まだ決めていない）。状態に保存する
    std::atomic<int> editorPage { 0 };     // 表示中のページ（画面を作り直しても戻す。保存はしない）
    std::atomic<int> lastVelocity { -1 };  // 直前に弾いた音のベロシティ（0〜127、まだなら -1）。画面のベロシティの図に出す
    std::atomic<bool> miniKeyboardShown { true };  // 画面下の鍵盤（隠しても PC キーボードでは弾ける）
    bool defaultMiniKeyboardShown() const { return wrapperType != wrapperType_VST3; }  // DAW では最初は隠す
    juce::StringArray getBankVoiceNames() const;
    juce::String getBankName() const { return bankName; }
    int getBankVoiceIndex() const { return bankVoiceIndex; }
    int getBankVersion() const { return bankVersion; }

    // 今の音色（名前・カテゴリー・タグ・メモと、つながっている .hfm ファイル）。メッセージスレッドから使う
    VoiceFile::Info getVoiceInfo() const;
    juce::File getVoiceFile() const;
    int getVoiceVersion() const { return voiceVersion.load(); }  // 音色の情報が変わるたびに増える
    bool isVoiceModified() const;
    VoiceFile::OscSummary getOscSummary() const;  // 今の音色のオシレーターの内訳  // 読み込み・保存のあとに編集したか
    bool saveVoice (const juce::File& file, const VoiceFile::Info& info, juce::String& message);
    bool loadVoice (const juce::File& file, juce::String& message);
    // 整理画面でファイルが動いた・消えた（file が空）・情報欄が書き換わった。編集中かどうかはそのまま
    void relinkVoice (const juce::File& file, const VoiceFile::Info* info);

    // 元に戻す / やり直し（メッセージスレッドから使う）。
    //   画面のつまみなどの操作（ジェスチャー）1 回、音色の読み込み・Init・.syx の音色の切り替えが 1 回分。
    //   変わった値だけを覚える。音色の読み込みなどは、音色名やファイルとのつながりも戻す
    bool canUndo() const { return ! undoSteps.empty(); }
    bool canRedo() const { return ! redoSteps.empty(); }
    bool undo();
    bool redo();
    void clearHistory();
    int getHistoryVersion() const { return historyVersion.load(); }  // 履歴が変わるたびに増える

private:
    void process (juce::AudioBuffer<float>&, juce::MidiBuffer&, bool bypassed);
    void silenceAll();  // 音・余韻・押さえている鍵をなくす（音を作る側から呼ぶ）
    std::atomic<bool> stopRequested { false };
    float outGain = 1.0f, outGainStep = 0.01f;  // バイパスのフェード（0 で止まっている）
    void setParam (const juce::String& id, float value);
    void resetToDefaults();

    // アルペジエーター（オーディオスレッド）。押した鍵とペダルは、切っていても覚えておく（入れた・切ったときに引き継ぐ）
    Arpeggiator arp;
    Arpeggiator::Settings arpSettings;
    juce::MidiBuffer arpMidi;                         // 音源に渡す MIDI（鍵の代わりにアルペジオの音を入れたもの）
    bool arpWasOn = false;
    std::array<std::bitset<128>, 17> directKeys {};   // チャンネルごとの、アルペジエーターを通さずに鳴らしている鍵
    std::array<bool, 17> arpPedal {};                 // チャンネルごとのサステインペダル
    void readArpSettings();
    template <typename Emit> bool trackKeys (const juce::MidiMessageMetadata& meta, bool arpOn, Emit&& emit);
    const juce::MidiBuffer& applyArp (const juce::MidiBuffer& midi, int numSamples, bool arpOn);

    // 元に戻す / やり直し
    struct VoiceIdentity
    {
        VoiceFile::Info info;
        juce::File file;
        std::vector<float> snapshot;
        bool modifiedFlag = false;
        int bankVoiceIndex = -1, bankVersion = 0;
    };
    struct HistoryStep
    {
        struct Change { int index; float before, after; };  // getParameters() の番号と 0〜1 の値
        std::vector<Change> changes;
        bool voiceChange = false;
        VoiceIdentity before, after;
    };
    static constexpr size_t kMaxHistory = 100;
    std::vector<HistoryStep> undoSteps, redoSteps;
    std::vector<float> stepStartValues;
    VoiceIdentity stepStartIdentity;
    int stepDepth = 0;
    bool stepVoiceChange = false, applyingHistory = false;
    std::atomic<int> historyVersion { 0 };
    void beginStep (bool voiceChange);
    void endStep();
    std::vector<float> allParameterValues() const;
    VoiceIdentity currentIdentity() const;
    void restoreIdentity (const VoiceIdentity& id);
    void applyStep (const HistoryStep& step, bool backwards);
    void parameterValueChanged (int, float) override {}
    void parameterGestureChanged (int, bool gestureIsStarting) override;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void updateVoiceParams();

    std::array<std::array<std::atomic<float>*, OpParam::count>, 6> opRaw {};
    std::atomic<float>* algorithmRaw {};
    std::atomic<float>* feedbackRaw {};
    std::atomic<float>* fmModeRaw {};
    std::atomic<float>* fbModeRaw {};
    std::atomic<float>* driftRaw {};
    std::atomic<float>* gainRaw {};
    std::atomic<float>* volumeRaw {};
    std::atomic<float>* masterTuneRaw {};
    std::atomic<float>* bendRangeRaw {};
    std::atomic<float>* lfoSpeedRaw {};
    std::atomic<float>* lfoDelayRaw {};
    std::atomic<float>* lfoPmdRaw {};
    std::atomic<float>* lfoAmdRaw {};
    std::atomic<float>* lfoSyncRaw {};
    std::atomic<float>* lfoWaveRaw {};
    std::atomic<float>* lfoTempoRaw {};
    std::atomic<float>* mpeRaw {};
    std::atomic<float>* mpeBendRaw {};
    std::atomic<float>* mpeSlideRaw {};
    std::atomic<float>* pmsRaw {};
    std::atomic<float>* mwPitchRaw {};
    std::atomic<float>* mwAmpRaw {};
    std::atomic<float>* atPitchRaw {};
    std::atomic<float>* atAmpRaw {};
    std::atomic<float>* bcPitchRaw {};
    std::atomic<float>* bcAmpRaw {};
    std::array<std::atomic<float>*, 4> pegRateRaw {}, pegLevelRaw {};
    std::atomic<float>* transposeRaw {};
    std::atomic<float>* keySyncRaw {};
    std::atomic<float>* voicesRaw {};
    std::atomic<float>* unisonRaw {};
    std::atomic<float>* uniDetuneRaw {};
    std::atomic<float>* uniSpreadRaw {};
    std::atomic<float>* playModeRaw {};
    std::atomic<float>* glideTimeRaw {};
    std::atomic<float>* glideModeRaw {};

    std::vector<DX7Sysex::Voice> bankVoices;
    juce::MemoryBlock bankData;
    juce::String bankName;
    int bankVoiceIndex = -1;
    int bankVersion = 0;
    bool syxOscDigital = false;

    // 今の音色
    void setCurrentVoice (const VoiceFile::Info& info, const juce::File& file, bool modified);
    void applyParsedVoice (VoiceFile::Parsed& parsed, const juce::File& file);

    // DAW のプログラム一覧
    struct FactoryProgram
    {
        juce::String name, category, fileName;
        const char* data = nullptr;
        int size = 0;
    };
    std::vector<FactoryProgram> factoryPrograms;
    std::atomic<int> currentProgram { 0 }, pendingProgram { -1 };
    std::atomic<int> pendingMpe { -1 };  // MPE の設定のメッセージ（MCM）を受けた: 1 = On、0 = Off（メッセージスレッドで反映）
    std::array<int, 17> rpnMsb {}, rpnLsb {};  // チャンネルごとに選んでいる RPN（MCM を見分ける）
    void loadFactoryPrograms();
    void applyProgram (int index);
    // 音を作る側から頼まれた切り替えを、メッセージスレッドで行う。triggerAsyncUpdate は音を作る側でメモリを確保するので、こちらから見に行く
    void timerCallback() override { applyPending(); }
    void applyPending();
    juce::MidiBuffer& withoutLongMessages (juce::MidiBuffer& midi);
    juce::MidiBuffer shortMidi;  // 長いメッセージ（SysEx）を除いた MIDI
    std::vector<float> currentVoiceValues() const;  // 音色に含むパラメーターの 0〜1 の値
    juce::CriticalSection voiceLock;
    VoiceFile::Info voiceInfo;
    juce::File voiceFile;
    std::vector<float> voiceSnapshot;  // 読み込み・保存したときの値（編集したかの判定用）
    bool voiceModifiedFlag = false;    // 状態の復元時に「編集済み」だったもの
    std::atomic<int> voiceVersion { 0 };

    void renderChunk (juce::dsp::AudioBlock<float>& block, const juce::MidiBuffer& midi, int startSample);

    static constexpr int kOversamplingOrder = 1; // 2^1 = 2倍
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    juce::MidiBuffer upMidi;
    int maxChunk = 512;

    VoiceParams voiceParams;
    FMSynth synth { voiceParams };
    juce::SmoothedValue<float> gainSmoothed;                  // エフェクトを通さないとき: Volume と Master をまとめて
    juce::SmoothedValue<float> volumeSmoothed, masterSmoothed;  // エフェクトを通すとき: Volume → エフェクト → Master
    Fx::Chain fxChain;
    Fx::Params fxParams() const;
    std::atomic<double> hostTempo { 0.0 };  // DAW から最後に受け取ったテンポ（まだなければ 0）。画面からも読む
    // 音律: 表は作り直すたびに新しく作る。古い表は直近の数個だけ残す（音を作る側が読んでいる途中で消えないように）
    Tuning::Settings tuningSettings;
    Tuning::Scale tuningScale = Tuning::presetScale ("12tet");
    Tuning::Table defaultTable = Tuning::equalTemperament();
    std::vector<std::unique_ptr<Tuning::Table>> tuningTables { 1 };
public:
    static constexpr size_t kKeptTuningTables = 4;  // 今の表 + 古い表 3 つ
    size_t getNumTuningTablesForTest() const { return tuningTables.size(); }
private:
    std::atomic<const Tuning::Table*> activeTuning { nullptr };  // nullptr = 12 平均律
    std::atomic<int> tuningVersion { 0 };
    double hostPpq = -1.0;  // 再生中の曲の位置（拍）。止まっている・分からないときは -1
    std::atomic<float>* arpOnRaw {};
    std::atomic<float>* arpModeRaw {};
    std::atomic<float>* arpOctRaw {};
    std::atomic<float>* arpRateRaw {};
    std::atomic<float>* arpLenRaw {};
    std::atomic<float>* arpSwingRaw {};
    std::atomic<float>* arpLatchRaw {};
    std::atomic<float>* arpBpmRaw {};
    std::array<std::array<std::atomic<float>*, ArpParam::kSteps>, ArpParam::kLanes> arpStepRaw {};
    std::atomic<float>* fxEnableRaw {};
    std::atomic<float>* tremoloOnRaw {};
    std::atomic<float>* tremoloModeRaw {};
    std::atomic<float>* tremoloRateRaw {};
    std::atomic<float>* tremoloSyncRaw {};
    std::atomic<float>* tremoloDepthRaw {};
    std::atomic<float>* tremoloShapeRaw {};
    std::atomic<float>* chorusOnRaw {};
    std::atomic<float>* chorusRateRaw {};
    std::atomic<float>* chorusDepthRaw {};
    std::atomic<float>* chorusMixRaw {};
    std::atomic<float>* delayOnRaw {};
    std::atomic<float>* delayTimeRaw {};
    std::atomic<float>* delaySyncRaw {};
    std::atomic<float>* delayFeedbackRaw {};
    std::atomic<float>* delayToneRaw {};
    std::atomic<float>* delayPingPongRaw {};
    std::atomic<float>* delayMixRaw {};
    std::atomic<float>* reverbOnRaw {};
    std::atomic<float>* reverbPreDelayRaw {};
    std::atomic<float>* reverbSizeRaw {};
    std::atomic<float>* reverbDecayRaw {};
    std::atomic<float>* reverbDampingRaw {};
    std::atomic<float>* reverbLowCutRaw {};
    std::atomic<float>* reverbWidthRaw {};
    std::atomic<float>* reverbMixRaw {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DiapasonProcessor)
};
