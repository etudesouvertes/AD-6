#pragma once

#include "PluginProcessor.h"
#include "UIComponents.h"
#include "EGEditor.h"
#include "ScopeView.h"
#include "ArpView.h"
#include "EGZoomPanel.h"
#include "VoiceSaveDialog.h"
#include "LibraryView.h"
#include "VoiceConfirmDialog.h"
#include "AboutDialog.h"
#include "TuningKeyboard.h"
#include <juce_audio_utils/juce_audio_utils.h>

class DiapasonEditor final : public juce::AudioProcessorEditor,
                             private juce::Timer
{
public:
    explicit DiapasonEditor (DiapasonProcessor&);
    ~DiapasonEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;  // 大きさから拡大率を決め、中身を配置する
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void setPage (int page);  // 0 = Main, 1 = Key Scaling, 2 = LFO / Pitch EG, 3 = Scope, 4 = Library, 5 = Effects, 6 = EG（タブは Main の右）, 7 = Arp（LFO / Pitch EG の右）
    static constexpr int kEgPage = 6, kArpPage = 7, kLastPage = kArpPage;
    ArpView& getArpView() { return arpView; }        // 確認用ツール向け
    ScopeView& getScopeView() { return scopeView; }  // 確認用ツール向け
    juce::Button& getArpPageButton() { return arpPageButton; }  // 確認用ツール向け
    LibraryView& getLibrary() { return library; }
    void setPcKeyOctave (int octave);
    void openEgZoom (int target);  // 0〜5 = OP1〜6、6 = ピッチEG
    void closeEgZoom();
    void setMiniScopeShown (bool shown);
    void setMiniKeyboardShown (bool shown);
    TunedKeyboard& getKeyboard() { return keyboard; }  // 確認用ツール向け
    TunedKeyboard& getTunedKeyboard() { return keyboard; }          // 確認用ツール向け
    UniformKeyboard& getUniformKeyboard() { return *uniformKeyboard; }  // 確認用ツール向け
    void refreshKeyboardForTest() { updateKeyboardTuning(); }
    // 編集中なら確認を出してから進める（Init / Open / .syx の音色）。テストからも呼ぶ
    void initVoiceWithConfirm();
    void openVoiceWithConfirm (const juce::File& file);
    void chooseBankVoice (int index);
    VoiceConfirmDialog& getConfirmDialog() { return confirmDialog; }
    VoiceSaveDialog& getSaveDialog() { return saveDialog; }  // 確認用ツール向け
    AboutDialog& getAboutDialog() { return aboutDialog; }    // 確認用ツール向け
    void openAbout();
    void saveVoice();     // つながっている .hfm に上書き（なければ・Factory の音色なら名前を付けて保存）
    void applyLanguage();  // 言語に合わせて文言を入れ直す（切り替えはタイマーで気付いて呼ぶ。テストからも呼ぶ）
    // 画面の拡大率（幅 1200 の配置を基準に、全体を同じ比率で拡大・縮小する）
    static constexpr float kMinScale = 0.6f, kMaxScale = 2.0f;
    float getUiScale() const { return uiScale; }
    void setUiScale (float scale);  // 範囲（と画面の大きさ）に収めて大きさを変える
    juce::Component& getContent() { return content; }  // 確認用ツール向け
    EnvelopeView& getPitchEnvView() { return pitchEnvView; }  // 確認用ツール向け
    KeyScalingView& getKeyScaleView (int op) { return keyScaleViews[(size_t) op]; }  // 確認用ツール向け
    LfoView& getLfoView() { return lfoView; }  // 確認用ツール向け
    OscWaveView& getOscWaveView (int op) { return oscWaveViews[(size_t) op]; }  // 確認用ツール向け
    EnvelopeView& getEnvView (int op) { return envViews[(size_t) op]; }         // 確認用ツール向け
    VelocityView& getVelocityView (int op) { return velViews[(size_t) op]; }    // 確認用ツール向け
    juce::String operatorFreqLabel (int op) const;    // 行の左端の周波数（×1.41 / 1000 Hz）
    juce::String operatorTooltip (int op) const;      // オペレーター名にマウスを乗せたときの説明
    // オペレーター名の右クリックのメニュー（コピー / 貼り付け）。番号は kOpMenu…
    enum { kOpMenuCopy = 1, kOpMenuPasteAll, kOpMenuPasteMain, kOpMenuPasteEg, kOpMenuPasteKeyScaling };
    juce::PopupMenu operatorMenu (int op) const;
    void runOperatorMenu (int op, int itemId);
    juce::Rectangle<int> operatorFreqArea (int op) const;  // 周波数の文字の場所（確認用ツール向け）
    void refreshForTest() { updateEnvelopeViews(); }  // 確認用ツール向け: 図をつまみの値に合わせる
    void tickForTest() { timerCallback(); }           // 確認用ツール向け: 画面の定期更新を 1 回
    EGZoomPanel& getEgZoom() { return egZoom; }               // 確認用ツール向け
    static float& testScale();               // 確認用ツール向け: 0 より大きければ最初の拡大率（settings.json を見ない）
    static bool& ignoreScreenLimit();        // 確認用ツール向け: 画面の大きさで拡大率を制限しない
    void saveVoiceAs();  // 「名前を付けて保存」の画面を開く  // 画面下のミニスコープ（ウィンドウの高さも変わる）

private:
    void timerCallback() override;
    void updateOperatorColours();
    void updateEnvelopeViews();
    void refreshBankBox();
    void chooseSyxFile();
    void openVoiceFile();
    void updateVoiceLabel();
    void chooseLibraryVoice (const juce::File& file);  // 編集中なら確認を出してから読み込む
    void loadLibraryVoice (const juce::File& file);
    // saveText / discardText = 確認のボタンの文言（「保存してから開く」など）
    void confirmDiscard (const juce::String& saveText, const juce::String& discardText,
                         std::function<void()> action, std::function<void()> cancelled = {});
    void saveThen (std::function<void()> action, std::function<void()> cancelled);  // 保存が済んだら action

    DiapasonProcessor& processor;
    DiapasonLookAndFeel lnf;

    // 画面の中身（全部の部品をここに載せ、拡大率の分だけ拡大して描く）。部品より先に作り、後で壊す
    struct Content final : public juce::Component,
                           public juce::TooltipClient
    {
        std::function<void (juce::Graphics&)> onPaint;
        std::function<juce::String (juce::Point<int>)> onTooltip;  // 部品のない場所（オペレーター名）の説明
        void paint (juce::Graphics& g) override
        {
            if (onPaint)
                onPaint (g);
        }
        juce::String getTooltip() override { return onTooltip ? onTooltip (getMouseXYRelative()) : juce::String(); }
    };
    Content content;
    float uiScale = 1.0f, savedScale = -1.0f;
    int scaleSaveTicks = 0;
    bool settingSize = false;  // updateSize の途中（大きさから拡大率を決め直さない）
    int baseHeight() const;   // 拡大前の高さ（Mini Keyboard / Mini Scope の表示で変わる）
    float maxScale() const;   // ウィンドウのある画面に収まる拡大率（2 倍まで）
    const juce::Displays::Display* currentDisplay() const;
    float shownMaxScale = -1.0f;  // 前に見た上限（画面を移ったら選べる倍率を合わせ直す）
    void paintContent (juce::Graphics&);
    void layoutContent();
    juce::ComboBox scaleBox;  // 拡大率の選択（結線図の右上、JA/EN の左）
    juce::TextButton aboutButton { "About" };  // 拡大率の左
    AboutDialog aboutDialog { processor.wrapperType };
    void refreshScaleBox();

    juce::ComboBox fmModeBox, fbModeBox, syxOscBox;
    ReselectComboBox bankBox;  // 選択中の音色をもう一度選ぶと読み込み直す
    juce::TextButton initButton { "Init" }, loadButton { "Load .syx" };
    juce::TextButton undoButton { "Undo" }, redoButton { "Redo" };
    int shownHistoryVersion = -1;
    void undoOrRedo (bool redo);
    // 今の音色と .hfm ファイルの操作
    juce::Label voiceNameLabel;
    juce::TextButton openVoiceButton { "Open" }, saveVoiceButton { "Save" }, saveVoiceAsButton { "Save As" };
    VoiceSaveDialog saveDialog;
    int shownVoiceVersion = -1;
    bool shownVoiceModified = false;
    bool shownArpOn = false;
    juce::Label statusLabel;
    juce::ToggleButton keySyncButton { "Key Sync" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> fmModeAttachment, fbModeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> keySyncAttachment;
    std::unique_ptr<juce::FileChooser> fileChooser;
    VoiceFile::OscSummary shownOsc;
    AlgorithmView algorithmView;

    juce::TextButton mainPageButton { "Main" }, egPageButton { "EG" }, scalingPageButton { "Key Scaling" }, modPageButton { "LFO / Pitch EG" }, arpPageButton { "Arp" }, scopePageButton { "Scope" },
        libraryPageButton { "Library" }, fxPageButton { "Effects" };
    LibraryView library;       // Library ページ: 音色ファイルの一覧
    juce::File pendingLoad;    // 確認待ちの音色
    std::function<void()> afterSave;        // 「名前を付けて保存」が済んだらすること
    std::function<void()> afterSaveCancel;  // 「名前を付けて保存」をやめたらすること
    VoiceConfirmDialog confirmDialog;
    std::function<void()> pendingAction, pendingCancel;  // 確認の後にすること
    int page = 0;

    std::vector<std::unique_ptr<Knob>> globalKnobs;
    // [ページ][オペレーター] のノブ
    std::array<std::array<std::vector<std::unique_ptr<Knob>>, 6>, 3> opKnobs;  // Main・Key Scaling・EG の順
    std::array<juce::Rectangle<int>, 6> opRowBounds;
    std::array<EnvelopeView, 6> envViews;  // Main ページ: R1〜L4 の形
    std::array<juce::String, 6> shownFreqLabels;  // 行の左端に出している周波数（変わったら描き直す）
    std::array<VelocityView, 6> velViews;     // Main ページ: ベロシティと音量
    std::array<OscWaveView, 6> oscWaveViews;   // Main ページ: オシレーターの波形
    std::array<KeyScalingView, 6> keyScaleViews;  // Key Scaling ページ: 鍵ごとの出力レベル
    LfoView lfoView;                        // LFO / Pitch EG ページ: LFO の揺れ
    EnvelopeView pitchEnvView;              // LFO / Pitch EG ページ: ピッチ EG の形（クリックで拡大パネル）
    int egZoomPage = 0;                     // 拡大パネルを開いたページ（ほかのページに移ったら閉じる）
    // LFO / Pitch EG ページ: [区画] のノブ
    static constexpr int kModSections = 4;
    std::array<std::vector<std::unique_ptr<Knob>>, kModSections> modKnobs;
    std::array<juce::Rectangle<int>, kModSections> modSectionBounds;
    // Effects ページ: [区画] のノブ
    static constexpr int kFxSections = 4;
    std::array<std::vector<std::unique_ptr<Knob>>, kFxSections> fxKnobs;
    std::array<juce::Rectangle<int>, kFxSections> fxSectionBounds;
    EGZoomPanel egZoom;   // Main ページ: EG の拡大パネル
    ScopeView scopeView;  // Scope ページ: 出力の波形とスペクトル
    ArpView arpView;      // Arp ページ: アルペジエーター
    ScopeView miniScope;  // 画面下に常に表示する小さいスコープ
    juce::TextButton miniScopeButton { "Mini Scope" }, miniKeyboardButton { "Mini Keyboard" };
    void updateSize();  // ミニスコープと鍵盤の表示に合わせた高さ
    void focusKeyboard();  // PC キーボードで弾けるよう、鍵盤にキー入力を向ける
    struct ClickFocus final : public juce::MouseListener
    {
        explicit ClickFocus (DiapasonEditor& e) : editor (e) {}
        void mouseDown (const juce::MouseEvent& e) override;
        DiapasonEditor& editor;
    };
    ClickFocus clickFocus { *this };
    juce::Rectangle<int> globalPanel, algPanel;
    std::uint8_t shownCarrierMask = 0, shownEnabledMask = 0x3f, shownDigitalMask = 0;
    int operatorLabelAt (juce::Point<int> pos) const;  // オペレーター名の場所なら0〜5、それ以外は-1
    int shownBankVersion = -1, shownBankVoice = -2;

    TunedKeyboard keyboard;                              // 今の鍵盤（音律のずれを色で）
    std::unique_ptr<UniformKeyboard> uniformKeyboard;   // 12 音でない音律のとき、鍵盤の上に重ねる 1 列の鍵盤
    int shownKeyboardTuning = -1, shownKeyboardTranspose = 0;
    float shownKeyboardTune = 0.0f;
    void updateKeyboardTuning();
    juce::Label pcKeyLabel;
    juce::TooltipWindow tooltipWindow { &content, 600 };
    LanguageSwitch languageSwitch;
    int shownLangVersion = -1;
    juce::ComboBox pcKeyBox;
    // 音律（LFO / Pitch EG ページの PLAY の段の右）
    juce::Label tuningTitle, tuningInfo;
    juce::ComboBox tuningBox, tuningRootBox;
    juce::TextButton sclButton, kbmButton, kbmClearButton;
    int shownTuningVersion = -1;
    void updateTuningControls();
    void applyTuning (const Tuning::Settings& settings, const juce::String& what);
    void chooseTuningFile (bool kbm);
public:
    // 確認用ツール向け
    juce::ComboBox& getTuningBox() { return tuningBox; }
    juce::ComboBox& getTuningRootBox() { return tuningRootBox; }
    juce::Label& getTuningInfo() { return tuningInfo; }
    juce::TextButton& getKbmClearButton() { return kbmClearButton; }
    juce::Rectangle<int> getPlaySectionBounds() const { return modSectionBounds[3]; }
private:

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DiapasonEditor)
};
