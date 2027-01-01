#include "AppSettings.h"
#include "FactoryVoices.h"
#include "PluginEditor.h"

namespace
{
constexpr int kWidth = 1200;
constexpr int kTopH = 200;
constexpr int kPageBarH = 28;
constexpr int kRowH = 70;
constexpr int kKeyboardH = 64;
constexpr int kMiniScopeH = 120;
constexpr int kMargin = 10;
constexpr int kRowLabelW = 56;
constexpr int kKnobSlots = 15;     // つまみの大きさを決める数（以前の Main の 15 個。大きさを変えないため）
constexpr int kKnobSlotsSpare = 150; // つまみの大きさを決めるときに除く幅（以前の EG の図の幅）
constexpr int kOpKnobSlotW = 84;   // オペレーターの行のつまみ 1 個の幅（つまみは真ん中、残りは左右の間隔）
constexpr int kViewGap = 10;       // Main の図の左右の余白
constexpr int kOscWaveW = 128;     // Main ページの波形の図の幅
constexpr int kVelViewW = 100;     // Main ページのベロシティの図の幅

using namespace OpParam;
const std::vector<Index> kMainPage { coarse, fine, detune, level, velSens, osc, shape, drive, mode };
const std::vector<Index> kScalingPage { rateScale, breakPoint, leftDepth, rightDepth, leftCurve, rightCurve, ams };
const std::vector<Index> kEgPageKnobs { r1, r2, r3, r4, l1, l2, l3, l4 };
constexpr int kOpPageOf[] = { 0, 1, DiapasonEditor::kEgPage };  // opKnobs の並び → ページ番号

struct ModSection
{
    const char* title;
    std::vector<std::pair<const char*, const char*>> knobs; // {パラメーターID, 表示名}
};
const ModSection kModPage[] = {
    { "LFO", { { "lfoWave", "Wave" }, { "lfoSpeed", "Speed" }, { "lfoTempo", "Tempo" }, { "lfoDelay", "Delay" }, { "lfoPmd", "PMD" },
               { "lfoAmd", "AMD" }, { "lfoSync", "Sync" }, { "pms", "Pitch Sens" } } },
    { "PITCH EG", { { "peg_r1", "R1" }, { "peg_r2", "R2" }, { "peg_r3", "R3" }, { "peg_r4", "R4" },
                    { "peg_l1", "L1" }, { "peg_l2", "L2" }, { "peg_l3", "L3" }, { "peg_l4", "L4" } } },
    { "CONTROLLERS", { { "bendRange", "Bend Range" }, { "mwPitch", "MW Pitch" }, { "mwAmp", "MW Amp" },
                       { "atPitch", "AT Pitch" }, { "atAmp", "AT Amp" }, { "bcPitch", "BC Pitch" }, { "bcAmp", "BC Amp" },
                       { "mpe", "MPE" }, { "mpeBend", "MPE Bend" }, { "mpeSlide", "Slide" } } },
    { "PLAY", { { "playMode", "Mode" }, { "glideTime", "Glide Time" }, { "glideMode", "Glide Mode" }, { "masterTune", "Master Tune" } } },
};
// Effects ページ
const ModSection kFxPage[] = {
    { "TREMOLO", { { "tremoloOn", "On" }, { "tremoloMode", "Mode" }, { "tremoloRate", "Rate" }, { "tremoloSync", "Sync" },
                   { "tremoloDepth", "Depth" }, { "tremoloShape", "Shape" } } },
    { "CHORUS", { { "chorusOn", "On" }, { "chorusRate", "Rate" }, { "chorusDepth", "Depth" }, { "chorusMix", "Mix" } } },
    { "DELAY", { { "delayOn", "On" }, { "delayTime", "Time" }, { "delaySync", "Sync" }, { "delayFeedback", "Feedback" },
                 { "delayTone", "Tone" }, { "delayPingPong", "Ping-Pong" }, { "delayMix", "Mix" } } },
    { "REVERB", { { "reverbOn", "On" }, { "reverbPreDelay", "Pre-Delay" }, { "reverbSize", "Size" }, { "reverbDecay", "Decay" },
                  { "reverbDamping", "Damping" }, { "reverbLowCut", "Low Cut" }, { "reverbWidth", "Width" }, { "reverbMix", "Mix" } } },
};
} // namespace

DiapasonEditor::DiapasonEditor (DiapasonProcessor& p)
    : AudioProcessorEditor (&p), processor (p), egZoom (p.apvts), scopeView (p.scopeTap), arpView (p), miniScope (p.scopeTap, true),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.onPaint = [this] (juce::Graphics& g) { paintContent (g); };
    content.onTooltip = [this] (juce::Point<int> pos)
    {
        const int op = operatorLabelAt (pos);
        return op >= 0 ? operatorTooltip (op) : juce::String();
    };
    content.addMouseListener (this, false);  // オペレーター名のクリック・背景のクリック
    // 最初の拡大率: 確認用ツールの指定 → プロジェクト → settings.json → 100%
    if (testScale() > 0.0f)
        uiScale = testScale();
    else if (processor.uiScale.load() > 0.0f)
        uiScale = processor.uiScale.load();
    else if (const auto saved = AppSettings::read().getProperty ("uiScale", {}); saved.isDouble() || saved.isInt())
        uiScale = (float) (double) saved;
    uiScale = juce::jlimit (kMinScale, kMaxScale, uiScale);
    savedScale = uiScale;
    setResizable (true, true);  // 右下の角のドラッグ（DAW が受け付ければ、窓の縁でも）
    auto& state = p.apvts;
    FactoryVoices::install();  // 同梱の音色を Voices\Factory へ（初回と、追加リリースで増えた分だけ）

    // 初期化
    initButton.onClick = [this] { initVoiceWithConfirm(); };
    content.addAndMakeVisible (initButton);
    undoButton.onClick = [this] { undoOrRedo (false); };
    redoButton.onClick = [this] { undoOrRedo (true); };
    for (auto* b : { &undoButton, &redoButton })
    {
        b->setWantsKeyboardFocus (false);
        content.addAndMakeVisible (*b);
    }

    // 音色ファイル（.hfm）
    voiceNameLabel.setColour (juce::Label::textColourId, UIColours::text);
    voiceNameLabel.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    voiceNameLabel.getProperties().set ("ownFont", true);
    content.addAndMakeVisible (voiceNameLabel);
    openVoiceButton.onClick = [this] { openVoiceFile(); };
    saveVoiceButton.onClick = [this] { saveVoice(); };
    saveVoiceAsButton.onClick = [this] { saveVoiceAs(); };
    for (auto* b : { &openVoiceButton, &saveVoiceButton, &saveVoiceAsButton })
        content.addAndMakeVisible (*b);
    saveDialog.onSave = [this] (const VoiceFile::Info& info, const juce::File& file)
    {
        juce::String message;
        const bool ok = processor.saveVoice (file, info, message);
        statusLabel.setText (message, juce::dontSendNotification);
        if (ok && afterSave)
            std::exchange (afterSave, nullptr)();
        return ok;
    };
    saveDialog.onCancel = [this]
    {
        afterSave = nullptr;  // 確認から開いた場合は、その先もやめる
        if (auto f = std::exchange (afterSaveCancel, nullptr))
            f();
    };
    content.addChildComponent (saveDialog);

    // 編集中の音色を手放す前の確認
    confirmDialog.onDiscard = [this]
    {
        pendingCancel = nullptr;
        if (auto f = std::exchange (pendingAction, nullptr))
            f();
    };
    confirmDialog.onCancel = [this]
    {
        pendingAction = nullptr;
        if (auto f = std::exchange (pendingCancel, nullptr))
            f();
    };
    confirmDialog.onSave = [this]
    {
        auto action = std::exchange (pendingAction, nullptr);
        auto cancelled = std::exchange (pendingCancel, nullptr);
        saveThen (std::move (action), std::move (cancelled));
    };
    content.addChildComponent (confirmDialog);

    // Main の音色名をクリックすると Library ページへ
    voiceNameLabel.addMouseListener (this, false);
    voiceNameLabel.setMouseCursor (juce::MouseCursor::PointingHandCursor);

    // Library ページ
    library.getCurrentFile = [this] { return processor.getVoiceFile(); };
    library.getCurrentInfo = [this] { return processor.getVoiceInfo(); };
    library.isCurrentModified = [this] { return processor.isVoiceModified(); };
    library.getCurrentOsc = [this] { return processor.getOscSummary(); };
    library.onChoose = [this] (const juce::File& f)
    {
        chooseLibraryVoice (f);
        // Mini Keyboard が出ていれば、検索欄に残ったキー入力を鍵盤へ移して、選んだ音色をすぐ弾けるようにする
        if (processor.miniKeyboardShown.load() && isShowing() && ! saveDialog.isVisible() && ! confirmDialog.isVisible()
            && juce::ModalComponentManager::getInstance()->getNumModalComponents() == 0)
            keyboard.grabKeyboardFocus();
    };
    library.onConfirmDiscard = [this] { loadLibraryVoice (pendingLoad); };
    library.onConfirmCancel = [this]
    {
        library.hideConfirm();
        library.selectCurrent();
    };
    library.onConfirmSave = [this]
    {
        saveThen ([this] { loadLibraryVoice (pendingLoad); }, library.onConfirmCancel);
    };
    content.addChildComponent (library);
    auto& organizer = library.getOrganizer();
    organizer.getCurrentFile = [this] { return processor.getVoiceFile(); };
    organizer.onCurrentChanged = [this] (const juce::File& f, const VoiceFile::Info* info) { processor.relinkVoice (f, info); };
    organizer.onLoad = [this] (const juce::File& f) { openVoiceWithConfirm (f); };
    library.getSyxDigital = [this] { return processor.getSyxOscDigital(); };
    library.onStatus = [this] (const juce::String& s) { statusLabel.setText (s, juce::dontSendNotification); };
    auto& importer = library.getImporter();
    importer.writeVoice = [this] (const DX7Sysex::Voice& v, bool digital, const VoiceFile::Info& info, const juce::File& f)
    {
        return processor.writeSyxVoiceFile (v, digital, info, f);
    };
    importer.onFileOverwritten = [this] (const juce::File& f)
    {
        if (f == processor.getVoiceFile())
            processor.relinkVoice ({}, nullptr);  // 今の音色のファイルは別の音色になった
    };

    // DX7 .syx
    loadButton.onClick = [this] { chooseSyxFile(); };
    content.addAndMakeVisible (loadButton);
    bankBox.onChange = [this]
    {
        if (const auto id = bankBox.getSelectedId(); id > 0)
            chooseBankVoice (id - 1);
    };
    bankBox.onItemChosen = [this] (int id) { chooseBankVoice (id - 1); };
    content.addAndMakeVisible (bankBox);
    // .syx の音色を Analog / Digital のどちらで鳴らすか
    syxOscBox.addItem ("As Analog", 1);
    syxOscBox.addItem ("As Digital", 2);
    syxOscBox.setSelectedId (processor.getSyxOscDigital() ? 2 : 1, juce::dontSendNotification);
    syxOscBox.onChange = [this] { processor.setSyxOscDigital (syxOscBox.getSelectedId() == 2); };
    content.addAndMakeVisible (syxOscBox);
    statusLabel.setColour (juce::Label::textColourId, UIColours::textDim);
    statusLabel.setFont (juce::FontOptions (11.0f));
    content.addAndMakeVisible (statusLabel);

    // FMモード / キーシンク
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter ("fmMode")))
        fmModeBox.addItemList (choice->choices, 1);
    fmModeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, "fmMode", fmModeBox);
    content.addAndMakeVisible (fmModeBox);
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter ("fbMode")))
        fbModeBox.addItemList (choice->choices, 1);
    fbModeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, "fbMode", fbModeBox);
    content.addAndMakeVisible (fbModeBox);
    keySyncButton.setColour (juce::ToggleButton::textColourId, UIColours::text);
    keySyncButton.setColour (juce::ToggleButton::tickColourId, UIColours::carrier);
    keySyncAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, "keySync", keySyncButton);
    content.addAndMakeVisible (keySyncButton);

    algorithmView.onToggle = [this] (int op) { processor.toggleOperator (op); };
    content.addAndMakeVisible (algorithmView);

    // 全体のノブ
    const std::pair<const char*, const char*> globals[] = {
        { "algorithm", "Algorithm" }, { "feedback", "Feedback" }, { "transpose", "Transpose" }, { "drift", "Drift" },
        { "voices", "Voices" }, { "unison", "Unison" }, { "uniDetune", "Uni Detune" }, { "uniSpread", "Spread" },
        { "volume", "Volume" }, { "fxEnable", "FX" }, { "masterGain", "Master" },
    };
    for (const auto& [id, title] : globals)
    {
        auto k = std::make_unique<Knob> (state, id, title);
        k->setAccent (UIColours::carrier);
        content.addAndMakeVisible (*k);
        globalKnobs.push_back (std::move (k));
    }

    // オペレーターのノブ（Main・Key Scaling・EG の 3 ページ）
    const std::vector<Index>* pages[] = { &kMainPage, &kScalingPage, &kEgPageKnobs };
    for (size_t pg = 0; pg < 3; ++pg)
        for (int op = 0; op < 6; ++op)
            for (auto idx : *pages[pg])
            {
                auto k = std::make_unique<Knob> (state, OpParam::id (op, idx), defs[(size_t) idx].label);
                content.addChildComponent (*k);
                opKnobs[pg][(size_t) op].push_back (std::move (k));
            }

    for (int op = 0; op < 6; ++op)
    {
        envViews[(size_t) op].onClick = [this, op] { openEgZoom (op); };
        content.addChildComponent (envViews[(size_t) op]);
    }
    egZoom.onClose = [this] { closeEgZoom(); };
    content.addChildComponent (egZoom);

    // Key Scaling ページ: キーボードスケーリングの図
    for (auto& v : keyScaleViews)
        content.addChildComponent (v);
    for (auto& v : oscWaveViews)
        content.addChildComponent (v);
    for (auto& v : velViews)
        content.addChildComponent (v);

    // LFO / Pitch EG ページ: LFO の揺れ
    content.addChildComponent (lfoView);

    // LFO / Pitch EG ページ: ピッチ EG の形
    pitchEnvView.setPitch (true);
    pitchEnvView.setAccent (UIColours::pitchEg);
    pitchEnvView.onClick = [this] { openEgZoom (EGZoomPanel::kPitch); };
    content.addChildComponent (pitchEnvView);

    // 音律
    tuningTitle.setText ("TUNING", juce::dontSendNotification);
    tuningTitle.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    tuningTitle.setColour (juce::Label::textColourId, UIColours::text);
    tuningInfo.setFont (juce::FontOptions (12.0f));
    tuningInfo.setColour (juce::Label::textColourId, UIColours::textDim);
    tuningBox.onChange = [this]
    {
        auto s = processor.getTuning();
        const int id = tuningBox.getSelectedId();
        if (id == 1000)
            s.preset = "file";
        else if (id >= 1 && id <= (int) Tuning::presets().size())
            s.preset = Tuning::presets()[(size_t) id - 1].id;
        if (! (s == processor.getTuning()))
            applyTuning (s, {});
    };
    for (int i = 0; i < 12; ++i)
        tuningRootBox.addItem (juce::MidiMessage::getMidiNoteName (i, true, false, 3), i + 1);
    tuningRootBox.onChange = [this]
    {
        auto s = processor.getTuning();
        s.root = juce::jlimit (0, 11, tuningRootBox.getSelectedId() - 1);
        if (! (s == processor.getTuning()))
            applyTuning (s, {});
    };
    sclButton.onClick = [this] { chooseTuningFile (false); };
    kbmButton.onClick = [this] { chooseTuningFile (true); };
    kbmClearButton.onClick = [this]
    {
        auto s = processor.getTuning();
        s.kbmText = s.kbmName = {};
        applyTuning (s, {});
    };
    for (auto* c : std::initializer_list<juce::Component*> { &tuningTitle, &tuningInfo, &tuningBox, &tuningRootBox, &sclButton, &kbmButton, &kbmClearButton })
        content.addChildComponent (c);

    // LFO / Pitch EG ページのノブ
    for (size_t sec = 0; sec < kModSections; ++sec)
        for (const auto& [id, title] : kModPage[sec].knobs)
        {
            auto k = std::make_unique<Knob> (state, id, title);
            k->setAccent (UIColours::carrier);
            content.addChildComponent (*k);
            modKnobs[sec].push_back (std::move (k));
        }
    // Effects ページのノブ
    for (size_t sec = 0; sec < kFxSections; ++sec)
        for (const auto& [id, title] : kFxPage[sec].knobs)
        {
            auto k = std::make_unique<Knob> (state, id, title);
            k->setAccent (UIColours::carrier);
            content.addChildComponent (*k);
            fxKnobs[sec].push_back (std::move (k));
        }

    for (auto* b : { &mainPageButton, &egPageButton, &scalingPageButton, &modPageButton, &arpPageButton, &scopePageButton, &libraryPageButton, &fxPageButton })
    {
        b->setClickingTogglesState (false);
        b->setColour (juce::TextButton::buttonColourId, UIColours::panel);
        b->setColour (juce::TextButton::buttonOnColourId, UIColours::widgetOn);
        b->setColour (juce::TextButton::textColourOffId, UIColours::textDim);
        b->setColour (juce::TextButton::textColourOnId, UIColours::text);
        content.addAndMakeVisible (*b);
    }
    mainPageButton.onClick = [this] { setPage (0); };
    egPageButton.onClick = [this] { setPage (kEgPage); };
    scalingPageButton.onClick = [this] { setPage (1); };
    modPageButton.onClick = [this] { setPage (2); };
    arpPageButton.onClick = [this] { setPage (kArpPage); };
    scopePageButton.onClick = [this] { setPage (3); };
    libraryPageButton.onClick = [this] { setPage (4); };
    fxPageButton.onClick = [this] { setPage (5); };
    scopeView.setView3D (processor.scope3D.load());
    scopeView.onViewChanged = [this] (bool on) { processor.scope3D = on; };
    content.addChildComponent (scopeView);
    content.addChildComponent (arpView);

    keyboard.setLowestVisibleKey (36);
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, UIColours::carrier);           // 押している鍵盤
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, UIColours::carrier.withAlpha (0.3f));
    content.addAndMakeVisible (keyboard);
    uniformKeyboard = std::make_unique<UniformKeyboard> (processor.keyboardState);
    content.addChildComponent (*uniformKeyboard);  // 鍵盤の上に重ねる（PC キーボードの入力は下の鍵盤が受ける）

    pcKeyLabel.setText ("PC Key", juce::dontSendNotification);
    pcKeyLabel.setColour (juce::Label::textColourId, UIColours::textDim);
    pcKeyLabel.setFont (juce::FontOptions (11.0f));
    pcKeyLabel.setJustificationType (juce::Justification::centred);
    content.addAndMakeVisible (pcKeyLabel);
    for (int oct = 2; oct <= 8; ++oct)
        pcKeyBox.addItem ("Z = C" + juce::String (oct - 2), oct); // 中央のC(ノート60)をC3と表記
    pcKeyBox.onChange = [this] { setPcKeyOctave (pcKeyBox.getSelectedId()); };
    pcKeyBox.setWantsKeyboardFocus (false);
    content.addAndMakeVisible (pcKeyBox);
    setPcKeyOctave (processor.pcKeyOctave.load());

    // ミニスコープ（On/Off はページ切り替えの右端）
    content.addChildComponent (miniScope);
    miniScopeButton.setClickingTogglesState (false);
    miniScopeButton.setWantsKeyboardFocus (false);
    miniScopeButton.setColour (juce::TextButton::buttonColourId, UIColours::panel);
    miniScopeButton.setColour (juce::TextButton::buttonOnColourId, UIColours::widgetOn);
    miniScopeButton.setColour (juce::TextButton::textColourOffId, UIColours::textDim);
    miniScopeButton.setColour (juce::TextButton::textColourOnId, UIColours::text);
    miniScopeButton.onClick = [this] { setMiniScopeShown (! processor.miniScopeShown.load()); };
    content.addAndMakeVisible (miniScopeButton);

    // 鍵盤（On/Off は Mini Scope の左）
    miniKeyboardButton.setClickingTogglesState (false);
    miniKeyboardButton.setWantsKeyboardFocus (false);
    miniKeyboardButton.setColour (juce::TextButton::buttonColourId, UIColours::panel);
    miniKeyboardButton.setColour (juce::TextButton::buttonOnColourId, UIColours::widgetOn);
    miniKeyboardButton.setColour (juce::TextButton::textColourOffId, UIColours::textDim);
    miniKeyboardButton.setColour (juce::TextButton::textColourOnId, UIColours::text);
    miniKeyboardButton.onClick = [this] { setMiniKeyboardShown (! processor.miniKeyboardShown.load()); };
    content.addAndMakeVisible (miniKeyboardButton);

    // 表示の言語（結線図の右上）
    content.addAndMakeVisible (languageSwitch);
    // 画面の拡大率（JA/EN の左）
    for (const int pct : { 75, 100, 125, 150, 200 })
        scaleBox.addItem (juce::String (pct) + "%", pct);
    scaleBox.onChange = [this]
    {
        if (const int pct = scaleBox.getSelectedId(); pct > 0)
            setUiScale ((float) pct / 100.0f);
    };
    scaleBox.setWantsKeyboardFocus (false);
    content.addAndMakeVisible (scaleBox);
    // About（拡大率の左）
    aboutButton.setWantsKeyboardFocus (false);
    aboutButton.setColour (juce::TextButton::buttonColourId, UIColours::widget);
    aboutButton.setColour (juce::TextButton::textColourOffId, UIColours::textDim);
    aboutButton.onClick = [this] { openAbout(); };
    content.addAndMakeVisible (aboutButton);
    content.addChildComponent (aboutDialog);

    addMouseListener (&clickFocus, true);

    applyLanguage();
    setMiniKeyboardShown (processor.miniKeyboardShown.load());
    setMiniScopeShown (processor.miniScopeShown.load());
    setPage (processor.editorPage.load());  // DAW が画面を作り直しても、見ていたページのまま
    refreshScaleBox();
    timerCallback();
    startTimerHz (15);
}

DiapasonEditor::~DiapasonEditor()
{
    if (std::abs (uiScale - savedScale) > 0.0005f && testScale() <= 0.0f)  // 変えてすぐ閉じたときも覚える
        AppSettings::setValue ("uiScale", juce::roundToInt (uiScale * 1000.0f) / 1000.0);
    removeMouseListener (&clickFocus);
    setLookAndFeel (nullptr);
}

// 言語に合わせて文言を入れ直す（最初と、切り替えたとき）
void DiapasonEditor::applyLanguage()
{
    using Lang::tr;
    shownLangVersion = Lang::version();

    initButton.setTooltip (tr ("音色を初期状態に戻す", "Reset to the initial voice"));
    undoButton.setTooltip (Lang::forThisSystem (tr ("元に戻す（Ctrl+Z）。つまみの操作、音色の読み込み・Init・.syx の音色の切り替え",
                               "Undo (Ctrl+Z): knob changes, loading a voice, Init, choosing a .syx voice")));
    redoButton.setTooltip (Lang::forThisSystem (tr ("やり直し（Ctrl+Y / Ctrl+Shift+Z）", "Redo (Ctrl+Y / Ctrl+Shift+Z)")));
    openVoiceButton.setTooltip (tr ("音色ファイル（.hfm）を開く", "Open a voice file (.hfm)"));
    saveVoiceButton.setTooltip (tr ("開いている音色ファイルに上書き保存", "Overwrite the open voice file"));
    saveVoiceAsButton.setTooltip (tr ("名前・カテゴリー・タグを付けて保存", "Save with a name, category and tags"));
    loadButton.setTooltip (tr ("DX7 の .syx を開き、右の欄から音色を選ぶ", "Open a DX7 .syx and pick a voice from the list on the right"));
    bankBox.setTextWhenNothingSelected (tr ("(.syx の音色)", "(.syx voices)"));
    bankBox.setTextWhenNoChoicesAvailable (tr ("(.syx 未読込)", "(no .syx loaded)"));
    syxOscBox.setTooltip (tr (".syx の音色を選んだときのオシレーター", "Oscillator type used when a .syx voice is chosen"));
    fmModeBox.setTooltip (ParamHelp::text ("fmMode"));
    fbModeBox.setTooltip (ParamHelp::text ("fbMode"));
    keySyncButton.setTooltip (ParamHelp::text ("keySync"));
    for (auto& v : envViews)
        v.setTooltip (tr ("クリックで EG を拡大して編集", "Click to enlarge and edit the EG"));
    pitchEnvView.setTooltip (tr ("クリックでピッチ EG を拡大して編集", "Click to enlarge and edit the pitch EG"));
    sclButton.setButtonText (tr (".scl を開く", "Open .scl"));
    kbmButton.setButtonText (tr (".kbm を開く", "Open .kbm"));
    kbmClearButton.setButtonText (tr (".kbm を外す", "Remove .kbm"));
    tuningBox.setTooltip (tr ("音律。12 平均律以外を選ぶと、鍵盤ごとの高さが変わる（プロジェクトに保存、音色には入らない）",
                              "Tuning. Anything other than 12-TET changes the pitch of each key (saved with the project, not in voices)"));
    tuningRootBox.setTooltip (tr ("主音。純正律などは、この音を主音とする調で澄んで響く（12 音の音律で .kbm が無いとき）",
                                  "Root. Just intonation and similar tunings sound pure in the key of this note (12-note tunings without a .kbm)"));
    sclButton.setTooltip (tr ("Scala の音階ファイル（.scl）を読む", "Load a Scala scale file (.scl)"));
    kbmButton.setTooltip (tr ("Scala の鍵盤の割り当て（.kbm）を読む。基準の鍵盤と周波数、鳴らさない鍵盤などを決める",
                              "Load a Scala keyboard mapping (.kbm): reference key and frequency, unmapped keys and so on"));
    updateTuningControls();
    miniScopeButton.setTooltip (tr ("画面下に波形とスペクトルを常に表示", "Always show the waveform and spectrum at the bottom"));
    miniKeyboardButton.setTooltip (tr ("画面下の鍵盤を表示（隠しても PC キーボードで弾けます）",
                                       "Show the keyboard at the bottom (the PC keyboard plays even when hidden)"));
    pcKeyBox.setTooltip (tr ("PC キーボードの Z の鍵で鳴る音（← → キーでも 1 オクターブずつ変えられる）",
                             "Note played by the Z key on the PC keyboard (the Left / Right arrow keys also move it by an octave)"));
    scaleBox.setTooltip (tr ("画面の大きさ（右下の角のドラッグでも変えられます）", "Window size (you can also drag the bottom-right corner)"));
    aboutButton.setTooltip (tr ("版・ライセンス・音色のフォルダー", "Version, licence and voice folder"));

    for (auto& k : globalKnobs)
        k->updateHelp();
    for (auto& pg : opKnobs)
        for (auto& row : pg)
            for (auto& k : row)
                k->updateHelp();
    for (auto& sec : modKnobs)
        for (auto& k : sec)
            k->updateHelp();
    for (auto& sec : fxKnobs)
        for (auto& k : sec)
            k->updateHelp();

    arpPageButton.setTooltip (tr ("アルペジエーター（入れている間は文字が橙になります）", "Arpeggiator (the text is orange while it is on)"));
    scopePageButton.setTooltip (tr ("波形とスペクトルを大きく表示（2D、または過去 3 秒の 3D）", "Show the waveform and spectrum large, in 2D or 3D (the last 3 seconds)"));
    arpView.applyLanguage();
    scopeView.applyLanguage();
    library.applyLanguage();
    saveDialog.applyLanguage();
    confirmDialog.applyLanguage();
    aboutDialog.applyLanguage();
    egZoom.applyLanguage();
    updateVoiceLabel();
    repaint();
}

void DiapasonEditor::openEgZoom (int target)
{
    egZoomPage = page;
    egZoom.setTarget (target);
    egZoom.setVisible (true);
    egZoom.toFront (false);
    egZoom.refresh();
}

void DiapasonEditor::setMiniScopeShown (bool shown)
{
    processor.miniScopeShown = shown;
    miniScope.setVisible (shown && page != 3);  // Scope ページでは隠し、Scope の表示を下へ広げる
    miniScopeButton.setToggleState (shown, juce::dontSendNotification);
    updateSize();
}

// 鍵盤を隠しても、高さ 0 で残してキー入力を受け続ける（PC キーボードで弾けるように）
void DiapasonEditor::setMiniKeyboardShown (bool shown)
{
    processor.miniKeyboardShown = shown;
    pcKeyLabel.setVisible (shown);
    pcKeyBox.setVisible (shown);
    miniKeyboardButton.setToggleState (shown, juce::dontSendNotification);
    updateSize();
}

int DiapasonEditor::baseHeight() const
{
    return kTopH + kPageBarH + 6 * kRowH + kMargin * 3
         + (processor.miniKeyboardShown.load() ? kKeyboardH + kMargin : 0)
         + (processor.miniScopeShown.load() ? kMiniScopeH + kMargin : 0);
}

float& DiapasonEditor::testScale()
{
    static float s = 0.0f;
    return s;
}

bool& DiapasonEditor::ignoreScreenLimit()
{
    static bool b = false;
    return b;
}

// ウィンドウのある画面（まだ画面に出ていなければメイン画面）。2 つの画面にまたがるときは、重なりの大きい方
const juce::Displays::Display* DiapasonEditor::currentDisplay() const
{
    const auto& displays = juce::Desktop::getInstance().getDisplays();
    if (getPeer() != nullptr)
        if (const auto* d = displays.getDisplayForRect (getScreenBounds()))
            return d;
    return displays.getPrimaryDisplay();
}

float DiapasonEditor::maxScale() const
{
    float m = kMaxScale;
    if (! ignoreScreenLimit())
        if (const auto* d = currentDisplay())
            m = juce::jmin (m, d->userBounds.getWidth() / (float) kWidth, d->userBounds.getHeight() / (float) baseHeight());
    return juce::jmax (kMinScale, m);
}

void DiapasonEditor::setUiScale (float scale)
{
    uiScale = juce::jlimit (kMinScale, maxScale(), scale);
    updateSize();
    refreshScaleBox();
}

void DiapasonEditor::refreshScaleBox()
{
    const int pct = juce::roundToInt (uiScale * 100.0f);
    for (int i = 0; i < scaleBox.getNumItems(); ++i)
        scaleBox.setItemEnabled (scaleBox.getItemId (i), (float) scaleBox.getItemId (i) / 100.0f <= maxScale() + 0.001f);
    if (scaleBox.indexOfItemId (pct) >= 0)
        scaleBox.setSelectedId (pct, juce::dontSendNotification);
    else
        scaleBox.setText (juce::String (pct) + "%", juce::dontSendNotification);  // 角のドラッグで決めた半端な大きさ
}

void DiapasonEditor::updateSize()
{
    // 制限を変える途中で一時的に違う大きさになっても、拡大率は変えない
    const float target = uiScale;
    const juce::ScopedValueSetter<bool> busy (settingSize, true);
    const int h = baseHeight();
    const float maxS = juce::jmax (target, maxScale());
    setResizeLimits (juce::roundToInt (kWidth * kMinScale), juce::roundToInt (h * kMinScale),
                     juce::roundToInt (kWidth * maxS), juce::roundToInt (h * maxS));
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) kWidth / (double) h);
    uiScale = target;
    setSize (juce::roundToInt (kWidth * target), juce::roundToInt (h * target));
    resized();
}

void DiapasonEditor::closeEgZoom()
{
    egZoom.setVisible (false);
}

void DiapasonEditor::openAbout()
{
    aboutDialog.setBounds (content.getLocalBounds());
    aboutDialog.open();
}

bool DiapasonEditor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey && aboutDialog.isVisible())
    {
        aboutDialog.close();
        return true;
    }
    if (key == juce::KeyPress::escapeKey && saveDialog.isVisible())
    {
        saveDialog.cancel();
        return true;
    }
    if (key == juce::KeyPress::escapeKey && confirmDialog.isVisible())
    {
        confirmDialog.cancel();
        return true;
    }
    if (page == 4 && ! saveDialog.isVisible() && ! confirmDialog.isVisible() && (key == juce::KeyPress::upKey || key == juce::KeyPress::downKey))
    {
        library.moveSelection (key == juce::KeyPress::upKey ? -1 : 1);
        return true;
    }
    if (key == juce::KeyPress::escapeKey && egZoom.isVisible())
    {
        closeEgZoom();
        return true;
    }
    // Mini Keyboard が出ているとき: ← → で PC キーボードのオクターブを上下（文字の入力欄にいるときは、そちらが先に受け取る）
    if ((key.isKeyCode (juce::KeyPress::leftKey) || key.isKeyCode (juce::KeyPress::rightKey)) && ! key.getModifiers().isAnyModifierKeyDown()
        && processor.miniKeyboardShown.load() && ! saveDialog.isVisible() && ! confirmDialog.isVisible())
    {
        setPcKeyOctave (processor.pcKeyOctave.load() + (key.isKeyCode (juce::KeyPress::leftKey) ? -1 : 1));
        return true;
    }
    // 元に戻す / やり直し（文字の入力欄にいるときは、そちらが先に受け取る）
    const auto code = juce::CharacterFunctions::toUpperCase ((juce::juce_wchar) key.getKeyCode());
    if (key.getModifiers().isCommandDown() && ! key.getModifiers().isAltDown() && (code == 'Z' || code == 'Y'))
    {
        undoOrRedo (code == 'Y' || key.getModifiers().isShiftDown());
        return true;
    }
    return false;
}

void DiapasonEditor::undoOrRedo (bool redo)
{
    if (saveDialog.isVisible() || confirmDialog.isVisible())
        return;
    if (redo ? processor.redo() : processor.undo())
        timerCallback();  // 画面をすぐ合わせる
}

void DiapasonEditor::setPage (int newPage)
{
    page = juce::jlimit (0, kLastPage, newPage);
    processor.editorPage = page;
    if (page != egZoomPage)  // 開いたページ（EG か LFO / Pitch EG）を離れたら閉じる
        closeEgZoom();
    for (size_t pg = 0; pg < opKnobs.size(); ++pg)
        for (auto& row : opKnobs[pg])
            for (auto& k : row)
                k->setVisible (kOpPageOf[pg] == page);
    for (auto& sec : modKnobs)
        for (auto& k : sec)
            k->setVisible (page == 2);
    for (auto& sec : fxKnobs)
        for (auto& k : sec)
            k->setVisible (page == 5);
    for (auto& v : envViews)
        v.setVisible (page == kEgPage);
    pitchEnvView.setVisible (page == 2);
    for (auto* c : std::initializer_list<juce::Component*> { &tuningTitle, &tuningInfo, &tuningBox, &tuningRootBox, &sclButton, &kbmButton, &kbmClearButton })
        c->setVisible (page == 2);
    lfoView.setVisible (page == 2);
    for (auto& v : keyScaleViews)
        v.setVisible (page == 1);
    for (auto& v : oscWaveViews)
        v.setVisible (page == 0);
    for (auto& v : velViews)
        v.setVisible (page == 0);
    mainPageButton.setToggleState (page == 0, juce::dontSendNotification);
    egPageButton.setToggleState (page == kEgPage, juce::dontSendNotification);
    scalingPageButton.setToggleState (page == 1, juce::dontSendNotification);
    modPageButton.setToggleState (page == 2, juce::dontSendNotification);
    arpPageButton.setToggleState (page == kArpPage, juce::dontSendNotification);
    scopePageButton.setToggleState (page == 3, juce::dontSendNotification);
    libraryPageButton.setToggleState (page == 4, juce::dontSendNotification);
    fxPageButton.setToggleState (page == 5, juce::dontSendNotification);
    scopeView.setVisible (page == 3);
    arpView.setVisible (page == kArpPage);
    library.setVisible (page == 4);
    if (page != 4)
        library.hideConfirm();
    miniScope.setVisible (processor.miniScopeShown.load() && page != 3);
    miniScopeButton.setEnabled (page != 3);
    resized();
    repaint();
}

void DiapasonEditor::setPcKeyOctave (int octave)
{
    octave = juce::jlimit (2, 8, octave);
    processor.pcKeyOctave = octave;
    keyboard.setPcOctave (octave);
    pcKeyBox.setSelectedId (octave, juce::dontSendNotification);
}

void DiapasonEditor::updateTuningControls()
{
    using Lang::tr;
    shownTuningVersion = processor.getTuningVersion();
    const auto& s = processor.getTuning();
    const auto& scale = processor.getTuningScale();
    tuningBox.clear (juce::dontSendNotification);
    for (size_t i = 0; i < Tuning::presets().size(); ++i)
    {
        const auto& p = Tuning::presets()[i];
        tuningBox.addItem (juce::String::fromUTF8 (Lang::isJapanese() ? p.nameJa : p.nameEn), (int) i + 1);
    }
    if (s.sclText.isNotEmpty())
    {
        tuningBox.addSeparator();
        tuningBox.addItem (tr ("ファイル: ", "File: ") + s.sclName, 1000);
    }
    int id = 1;
    for (size_t i = 0; i < Tuning::presets().size(); ++i)
        if (s.preset == Tuning::presets()[i].id)
            id = (int) i + 1;
    tuningBox.setSelectedId (s.preset == "file" ? 1000 : id, juce::dontSendNotification);

    const bool twelve = scale.size() == 12 && std::abs (scale.period() - 1200.0) < 1.0e-6;
    tuningRootBox.setSelectedId (s.root + 1, juce::dontSendNotification);
    tuningRootBox.setEnabled (twelve && s.kbmText.isEmpty());
    kbmClearButton.setEnabled (s.kbmText.isNotEmpty());

    juce::String info = juce::String (scale.size()) + tr (" 音 / 1 周 ", " notes / period ") + juce::String (scale.period(), 1) + tr (" セント", " cents");
    if (s.kbmText.isNotEmpty())
        info << tr ("　鍵盤: ", "   Keys: ") << s.kbmName;
    tuningInfo.setText (info, juce::dontSendNotification);
}

void DiapasonEditor::updateKeyboardTuning()
{
    if (uniformKeyboard == nullptr)
        return;
    const float tune = processor.apvts.getRawParameterValue ("masterTune")->load();
    const int transpose = juce::roundToInt (processor.apvts.getRawParameterValue ("transpose")->load());
    const int version = processor.getTuningVersion();
    if (version == shownKeyboardTuning && tune == shownKeyboardTune && transpose == shownKeyboardTranspose)
        return;
    const bool tuningChanged = version != shownKeyboardTuning;
    shownKeyboardTuning = version;
    shownKeyboardTune = tune;
    shownKeyboardTranspose = transpose;
    TuningKeys::Info info;
    info.table = processor.getTuningTable();
    info.tuneRatio = tune / 440.0;
    info.transpose = transpose;
    keyboard.setInfo (info);
    uniformKeyboard->setInfo (info);
    const bool uniform = info.active() && ! info.table.pianoLayout;
    uniformKeyboard->setVisible (uniform && processor.miniKeyboardShown.load());
    if (uniform && tuningChanged)
        uniformKeyboard->centreOn (60);  // 音階の 0 段目（C3 = ノート 60）が真ん中あたりに
}

void DiapasonEditor::applyTuning (const Tuning::Settings& settings, const juce::String& what)
{
    juce::String error;
    if (processor.setTuning (settings, error))
    {
        if (what.isNotEmpty())
            statusLabel.setText (what + Lang::tr (": 音律を読み込みました", ": tuning loaded"), juce::dontSendNotification);
    }
    else
        statusLabel.setText ((what.isNotEmpty() ? what + ": " : juce::String()) + Lang::tr ("音律を読めませんでした（", "Could not read the tuning (")
                                 + error + Lang::tr ("）。今の音律のままです", "). The current tuning is kept"),
                             juce::dontSendNotification);
    updateTuningControls();
}

void DiapasonEditor::chooseTuningFile (bool kbm)
{
    using Lang::tr;
    fileChooser = std::make_unique<juce::FileChooser> (kbm ? tr ("鍵盤の割り当て（.kbm）を開く", "Open a keyboard mapping (.kbm)")
                                                           : tr ("音階（.scl）を開く", "Open a scale (.scl)"),
                                                       juce::File(), kbm ? "*.kbm;*.KBM" : "*.scl;*.SCL");
    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this, kbm] (const juce::FileChooser& fc)
    {
        const auto file = fc.getResult();
        if (! file.existsAsFile())
            return;
        auto s = processor.getTuning();
        if (kbm)
        {
            s.kbmText = file.loadFileAsString();
            s.kbmName = file.getFileName();
        }
        else
        {
            s.preset = "file";
            s.sclText = file.loadFileAsString();
            s.sclName = file.getFileName();
        }
        applyTuning (s, file.getFileName());
    });
}

void DiapasonEditor::chooseSyxFile()
{
    fileChooser = std::make_unique<juce::FileChooser> (Lang::tr ("DX7 SysEx (.syx) を開く", "Open DX7 SysEx (.syx)"), AppSettings::syxFolder(), "*.syx;*.SYX");
    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
    {
        const auto file = fc.getResult();
        if (! file.existsAsFile())
            return;
        AppSettings::setSyxFolder (file.getParentDirectory());

        juce::MemoryBlock mb;
        juce::String message;
        if (file.loadFileAsData (mb) && processor.loadSyx (mb, file.getFileNameWithoutExtension(), message))
        {
            refreshBankBox();
            bankBox.setSelectedId (1); // 先頭の音色を適用
        }
        statusLabel.setText (file.getFileName() + ": " + message, juce::dontSendNotification);
    });
}

void DiapasonEditor::saveVoice()
{
    const auto file = processor.getVoiceFile();
    // Factory の音色は更新で上書きされるので、そのまま上書きせず「名前を付けて保存」を開く（Factory だと知らせる）
    if (file == juce::File() || ! file.getParentDirectory().isDirectory() || FactoryVoices::contains (file))
    {
        saveVoiceAs();
        return;
    }
    juce::String message;
    processor.saveVoice (file, processor.getVoiceInfo(), message);
    statusLabel.setText (message, juce::dontSendNotification);
}

void DiapasonEditor::saveVoiceAs()
{
    closeEgZoom();
    saveDialog.setBounds (content.getLocalBounds());
    saveDialog.open (processor.getVoiceInfo(), processor.getVoiceFile());
}

void DiapasonEditor::openVoiceFile()
{
    auto dir = processor.getVoiceFile().getParentDirectory();
    if (! dir.isDirectory())
        dir = VoiceFile::defaultFolder();
    if (! dir.isDirectory())
        dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    fileChooser = std::make_unique<juce::FileChooser> (Lang::tr ("音色ファイル（.hfm）を開く", "Open a voice file (.hfm)"), dir, "*.hfm");
    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
    {
        const auto file = fc.getResult();
        if (! file.existsAsFile())
            return;
        openVoiceWithConfirm (file);
    });
}

void DiapasonEditor::initVoiceWithConfirm()
{
    confirmDiscard (Lang::tr ("保存してから初期化", "Save, then Init"), Lang::tr ("破棄して初期化", "Discard and Init"), [this]
    {
        processor.initVoice();
        bankBox.setSelectedId (0, juce::dontSendNotification);
    });
}

void DiapasonEditor::openVoiceWithConfirm (const juce::File& file)
{
    confirmDiscard (Lang::tr ("保存してから開く", "Save, then Open"), Lang::tr ("破棄して開く", "Discard and Open"), [this, file]
    {
        juce::String message;
        processor.loadVoice (file, message);
        statusLabel.setText (message, juce::dontSendNotification);
    });
}

void DiapasonEditor::chooseBankVoice (int index)
{
    confirmDiscard (Lang::tr ("保存してから切り替える", "Save, then Switch"), Lang::tr ("破棄して切り替える", "Discard and Switch"),
                    [this, index] { processor.applyBankVoice (index); },
                    [this] { bankBox.setSelectedId (processor.getBankVoiceIndex() + 1, juce::dontSendNotification); });  // 表示を元に戻す
}

void DiapasonEditor::confirmDiscard (const juce::String& saveText, const juce::String& discardText,
                                     std::function<void()> action, std::function<void()> cancelled)
{
    if (! processor.isVoiceModified())
    {
        action();
        return;
    }
    closeEgZoom();
    pendingAction = std::move (action);
    pendingCancel = std::move (cancelled);
    confirmDialog.setBounds (content.getLocalBounds());
    confirmDialog.open (processor.getVoiceInfo().name, saveText, discardText);
}

void DiapasonEditor::saveThen (std::function<void()> action, std::function<void()> cancelled)
{
    const auto file = processor.getVoiceFile();
    if (file != juce::File() && file.getParentDirectory().isDirectory() && ! FactoryVoices::contains (file))
    {
        juce::String message;
        const bool ok = processor.saveVoice (file, processor.getVoiceInfo(), message);
        statusLabel.setText (message, juce::dontSendNotification);
        if (ok && action)
            action();
        else if (! ok && cancelled)
            cancelled();
        return;
    }
    afterSave = std::move (action);
    afterSaveCancel = std::move (cancelled);
    saveVoiceAs();
}

void DiapasonEditor::chooseLibraryVoice (const juce::File& file)
{
    if (file == processor.getVoiceFile() && ! processor.isVoiceModified())
        return;
    if (processor.isVoiceModified())
    {
        pendingLoad = file;
        library.showConfirm (processor.getVoiceInfo().name);
        return;
    }
    loadLibraryVoice (file);
}

void DiapasonEditor::loadLibraryVoice (const juce::File& file)
{
    library.hideConfirm();
    juce::String message;
    processor.loadVoice (file, message);
    statusLabel.setText (message, juce::dontSendNotification);
    library.rescan();  // 保存した場合に一覧へ反映。選択は今の音色に合わせる
}

void DiapasonEditor::updateVoiceLabel()
{
    const auto info = processor.getVoiceInfo();
    shownVoiceVersion = processor.getVoiceVersion();
    shownVoiceModified = processor.isVoiceModified();
    if (library.isVisible())
        library.repaint();  // ▶ の位置
    auto text = info.name.isEmpty() ? juce::String ("Untitled") : info.name;
    if (shownVoiceModified)
        text << " *";
    if (info.category.isNotEmpty())
        text << "   [" << info.category << "]";
    voiceNameLabel.setText (text, juce::dontSendNotification);

    const auto file = processor.getVoiceFile();
    using Lang::tr;
    juce::String tip = file != juce::File() ? file.getFullPathName() : tr ("ファイルに保存していない音色", "Voice not saved to a file");
    if (info.sourceBank.isNotEmpty())
        tip << "\n" << tr ("元: ", "From: ") << info.sourceBank << " #" << info.sourceVoice;
    if (! info.tags.isEmpty())
        tip << "\n" << tr ("タグ: ", "Tags: ") << VoiceFile::tagLabels (info.tags);
    if (shownVoiceModified)
        tip << "\n" << tr ("* = 読み込み・保存のあとに編集", "* = edited since loaded or saved");
    voiceNameLabel.setTooltip (tip);
}

void DiapasonEditor::refreshBankBox()
{
    bankBox.clear (juce::dontSendNotification);
    const auto names = processor.getBankVoiceNames();
    for (int i = 0; i < names.size(); ++i)
        bankBox.addItem (juce::String (i + 1).paddedLeft ('0', 2) + "  " + names[i], i + 1);
    shownBankVersion = processor.getBankVersion();
}

// アルゴリズムやプリセットの変化を画面へ反映
void DiapasonEditor::timerCallback()
{
    // PCキーボードで弾けるよう、鍵盤にキー入力を向けておく。
    // 取り返すのはキー入力がこの画面の中にあるときだけ（DAW の部品や他のウィンドウからは奪わない）。
    // Standalone では、ウィンドウが手前にあって、キー入力がどこにもないか、ウィンドウの枠にあるときも（起動した直後はこの形）
    const auto* focused = juce::Component::getCurrentlyFocusedComponent();
    const bool focusInside = focused != nullptr && isParentOf (focused);
    const bool standaloneIdle = processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone
                                && getPeer() != nullptr && getPeer()->isFocused()
                                && (focused == nullptr || focused->isParentOf (this));
    if (focusInside || standaloneIdle)
        focusKeyboard();

    // 拡大率は、変わってから 1 秒ほど落ち着いたら settings.json に覚える（ドラッグ中に何度も書かない）
    if (std::abs (uiScale - savedScale) > 0.0005f)
    {
        if (++scaleSaveTicks >= 15)
        {
            if (testScale() <= 0.0f)
                AppSettings::setValue ("uiScale", juce::roundToInt (uiScale * 1000.0f) / 1000.0);
            savedScale = uiScale;
            scaleSaveTicks = 0;
            refreshScaleBox();
        }
    }
    else
        scaleSaveTicks = 0;

    // ウィンドウを別の画面に移したら、選べる倍率と角のドラッグの上限を、その画面に合わせる
    if (const float m = maxScale(); std::abs (m - shownMaxScale) > 0.0005f)
    {
        shownMaxScale = m;
        updateSize();
        refreshScaleBox();
    }

    if (processor.getHistoryVersion() != shownHistoryVersion)
    {
        shownHistoryVersion = processor.getHistoryVersion();
        undoButton.setEnabled (processor.canUndo());
        redoButton.setEnabled (processor.canRedo());
    }

    if (Lang::version() != shownLangVersion)  // 言語の切り替え（他のインスタンスで切り替えた場合も）
    {
        applyLanguage();
        languageSwitch.repaint();
    }

    const int alg = (int) processor.apvts.getRawParameterValue ("algorithm")->load() - 1;
    algorithmView.setAlgorithm (alg);

    const auto mask = AlgorithmTable::get()[(size_t) juce::jlimit (0, 31, alg)].carrierMask;
    std::uint8_t enabledMask = 0, digitalMask = 0;
    for (int op = 0; op < 6; ++op)
    {
        if (processor.isOperatorOn (op))
            enabledMask |= (std::uint8_t) (1u << op);
        if (processor.isOperatorDigital (op))
            digitalMask |= (std::uint8_t) (1u << op);
    }
    algorithmView.setEnabledMask (enabledMask);
    algorithmView.setDigitalMask (digitalMask);

    if (mask != shownCarrierMask || enabledMask != shownEnabledMask || digitalMask != shownDigitalMask)
    {
        shownCarrierMask = mask;
        shownEnabledMask = enabledMask;
        shownDigitalMask = digitalMask;
        updateOperatorColours();
    }

    updateEnvelopeViews();
    egZoom.refresh();
    if (processor.getTuningVersion() != shownTuningVersion)
        updateTuningControls();
    updateKeyboardTuning();
    for (int op = 0; op < 6; ++op)
        if (const auto f = operatorFreqLabel (op); f != shownFreqLabels[(size_t) op])
        {
            shownFreqLabels[(size_t) op] = f;
            content.repaint (operatorFreqArea (op));
        }

    if (processor.getBankVersion() != shownBankVersion)
    {
        refreshBankBox();
        shownBankVoice = -2;  // 一覧を作り直したので選択も付け直す
    }

    if (processor.getBankVoiceIndex() != shownBankVoice)
    {
        shownBankVoice = processor.getBankVoiceIndex();
        bankBox.setSelectedId (shownBankVoice + 1, juce::dontSendNotification); // -1 なら選択なし
        if (statusLabel.getText().isEmpty() && processor.getBankName().isNotEmpty())
            statusLabel.setText (processor.getBankName(), juce::dontSendNotification);
    }

    if (processor.getVoiceVersion() != shownVoiceVersion || processor.isVoiceModified() != shownVoiceModified)
        updateVoiceLabel();
    if (const auto osc = processor.getOscSummary(); osc != shownOsc)
    {
        shownOsc = osc;
        if (library.isVisible())
            library.repaint();  // 下の情報欄の Osc の内訳
    }

    // 状態の読み込み（ホストのプリセットなど）で変わった設定を画面に合わせる
    syxOscBox.setSelectedId (processor.getSyxOscDigital() ? 2 : 1, juce::dontSendNotification);
    if (processor.scope3D.load() != scopeView.isView3D())
        scopeView.setView3D (processor.scope3D.load());
    if (const bool on = processor.apvts.getRawParameterValue ("arpOn")->load() > 0.5f; on != shownArpOn)
    {
        shownArpOn = on;
        for (const int id : { (int) juce::TextButton::textColourOffId, (int) juce::TextButton::textColourOnId })
            arpPageButton.setColour (id, on ? UIColours::carrier : id == juce::TextButton::textColourOnId ? UIColours::text : UIColours::textDim);
    }
    if (processor.miniScopeShown.load() != miniScopeButton.getToggleState())
        setMiniScopeShown (processor.miniScopeShown.load());
    if (processor.miniKeyboardShown.load() != miniKeyboardButton.getToggleState())
        setMiniKeyboardShown (processor.miniKeyboardShown.load());
}

void DiapasonEditor::updateEnvelopeViews()
{
    using namespace OpParam;
    auto& state = processor.apvts;
    const Index rateIdx[] = { r1, r2, r3, r4 }, levelIdx[] = { l1, l2, l3, l4 };
    for (int op = 0; op < 6; ++op)
    {
        std::array<int, 4> rates {}, levels {};
        for (size_t i = 0; i < 4; ++i)
        {
            rates[i] = juce::roundToInt (state.getRawParameterValue (id (op, rateIdx[i]))->load());
            levels[i] = juce::roundToInt (state.getRawParameterValue (id (op, levelIdx[i]))->load());
        }
        envViews[(size_t) op].setEnvelope (rates, levels);
        auto get = [&] (Index i) { return juce::roundToInt (state.getRawParameterValue (id (op, i))->load()); };
        KeyScalingView::Settings ks;
        ks.level = get (level);
        ks.breakPoint = get (breakPoint);
        ks.leftDepth = get (leftDepth);
        ks.rightDepth = get (rightDepth);
        ks.leftCurve = get (leftCurve);
        ks.rightCurve = get (rightCurve);
        ks.rateScale = get (rateScale);
        keyScaleViews[(size_t) op].setSettings (ks);
        OscWaveView::Settings ow;
        ow.shape = state.getRawParameterValue (id (op, shape))->load();
        ow.drive = state.getRawParameterValue (id (op, drive))->load();
        ow.digital = get (osc) != 0;
        ow.level = get (level);
        ow.l1 = get (l1);
        oscWaveViews[(size_t) op].setSettings (ow);
        velViews[(size_t) op].setSettings ({ get (velSens), processor.lastVelocity.load (std::memory_order_relaxed) });
    }
    std::array<int, 4> pegRates {}, pegLevels {};
    for (size_t i = 0; i < 4; ++i)
    {
        pegRates[i] = juce::roundToInt (state.getRawParameterValue ("peg_r" + juce::String (i + 1))->load());
        pegLevels[i] = juce::roundToInt (state.getRawParameterValue ("peg_l" + juce::String (i + 1))->load());
    }
    pitchEnvView.setEnvelope (pegRates, pegLevels);

    auto geti = [&] (const char* pid) { return juce::roundToInt (state.getRawParameterValue (pid)->load()); };
    LfoView::Settings lfo;
    lfo.speed = geti ("lfoSpeed");
    lfo.delay = geti ("lfoDelay");
    lfo.wave = geti ("lfoWave");
    lfo.sync = geti ("lfoSync") != 0;
    lfo.tempo = geti ("lfoTempo");
    lfo.bpm = processor.getHostBpm();
    // MPE が Off の間は MPE Bend は効かないので薄く
    for (auto& k : modKnobs[2])
        if (k->getParamId() == "mpeBend")
            k->setAlpha (geti ("mpe") != 0 ? 1.0f : 0.35f);
    // Tempo を使っている間は Speed は効かないので薄く
    for (auto& k : modKnobs[0])
        if (k->getParamId() == "lfoSpeed")
            k->setAlpha (lfo.tempo > 0 ? 0.35f : 1.0f);
    lfo.active = false;
    for (auto* pid : { "lfoPmd", "lfoAmd" })
        lfo.active = lfo.active || geti (pid) > 0;
    lfoView.setSettings (lfo);
}

void DiapasonEditor::updateOperatorColours()
{
    for (size_t op = 0; op < 6; ++op)
    {
        const bool isCarrier = (shownCarrierMask >> op) & 1u;
        envViews[op].setAccent (isCarrier ? UIColours::carrier : UIColours::modulator);
        envViews[op].setAlpha (((shownEnabledMask >> op) & 1u) ? 1.0f : 0.35f);
        keyScaleViews[op].setAccent (isCarrier ? UIColours::carrier : UIColours::modulator);
        keyScaleViews[op].setAlpha (((shownEnabledMask >> op) & 1u) ? 1.0f : 0.35f);
        oscWaveViews[op].setAccent (isCarrier ? UIColours::carrier : UIColours::modulator);
        oscWaveViews[op].setAlpha (((shownEnabledMask >> op) & 1u) ? 1.0f : 0.35f);
        velViews[op].setAccent (isCarrier ? UIColours::carrier : UIColours::modulator);
        velViews[op].setAlpha (((shownEnabledMask >> op) & 1u) ? 1.0f : 0.35f);
    }
    egZoom.setOperatorState (shownCarrierMask, shownEnabledMask);

    for (size_t pg = 0; pg < opKnobs.size(); ++pg)
        for (size_t op = 0; op < 6; ++op)
        {
            const bool isCarrier = (shownCarrierMask >> op) & 1u;
            const bool on = (shownEnabledMask >> op) & 1u;
            const bool digital = (shownDigitalMask >> op) & 1u;
            for (size_t i = 0; i < opKnobs[pg][op].size(); ++i)
            {
                auto& k = opKnobs[pg][op][i];
                // Digital では Shape は波形、Drive はそのオペレーターのフィードバック（0〜7）。値の表示を変える
                if (pg == 0 && kMainPage[i] == shape)
                {
                    if (digital)
                        k->setDisplay ("Shape", [] (double v) { return OpParam::digitalShapeText ((float) v); },
                                       [] (const juce::String& t) { return (double) OpParam::digitalShapeFromText (t); });
                    else
                        k->setDisplay ({}, nullptr, nullptr);
                }
                else if (pg == 0 && kMainPage[i] == drive)
                {
                    if (digital)
                        k->setDisplay ("Drive", [] (double v) { return OpParam::digitalFbText ((float) v); },
                                       [] (const juce::String& t) { return (double) OpParam::digitalFbFromText (t); });
                    else
                        k->setDisplay ({}, nullptr, nullptr);
                }
                k->setAccent (isCarrier ? UIColours::carrier : UIColours::modulator);
                k->setAlpha (on ? 1.0f : 0.35f);
            }
        }
    repaint();
}

void DiapasonEditor::paint (juce::Graphics& g)
{
    g.fillAll (UIColours::background);  // 拡大した中身の端数の隙間
}

void DiapasonEditor::paintContent (juce::Graphics& g)
{
    using namespace UIColours;
    g.fillAll (background);

    g.setColour (panel);
    g.fillRoundedRectangle (globalPanel.toFloat(), 6.0f);
    g.fillRoundedRectangle (algPanel.toFloat(), 6.0f);

    // タイトル（Radio Gaya と同じく、色付き）
    g.setColour (carrier);
    const juce::Font titleFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.setFont (titleFont);
    const auto titleArea = globalPanel.withTrimmedLeft (14).removeFromTop (44);
    g.drawText ("AD-6", titleArea, juce::Justification::centredLeft);
    // 音源の方式の名前を小さく添える
    g.setColour (textDim);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("Bimetal", titleArea.withTrimmedLeft (juce::roundToInt (juce::GlyphArrangement::getStringWidth (titleFont, "AD-6")) + 6).withTrimmedTop (6),
                juce::Justification::centredLeft);

    // Effects ページ
    if (page == 5)
    {
        for (size_t sec = 0; sec < kFxSections; ++sec)
        {
            const auto r = fxSectionBounds[sec];
            g.setColour (panel);
            g.fillRoundedRectangle (r.toFloat(), 6.0f);
            g.setColour (text);
            g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
            g.drawText (kFxPage[sec].title, r.withTrimmedLeft (14).removeFromTop (24), juce::Justification::centredLeft);
        }
        return;
    }

    if (page == 3 || page == 4 || page == kArpPage)  // Scope / Library / Arp
        return;

    // LFO / Pitch EG ページ
    if (page == 2)
    {
        for (size_t sec = 0; sec < kModSections; ++sec)
        {
            const auto r = modSectionBounds[sec];
            g.setColour (panel);
            g.fillRoundedRectangle (r.toFloat(), 6.0f);
            g.setColour (text);
            g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
            g.drawText (kModPage[sec].title, r.withTrimmedLeft (14).removeFromTop (24), juce::Justification::centredLeft);
        }
        return;
    }

    // オペレーター行
    for (size_t op = 0; op < 6; ++op)
    {
        const auto r = opRowBounds[op];
        const bool isCarrier = (shownCarrierMask >> op) & 1u;
        const bool on = (shownEnabledMask >> op) & 1u;
        g.setColour (panel);
        g.fillRoundedRectangle (r.toFloat(), 6.0f);

        // オペレーター名（クリックで On/Off）
        auto labelArea = r.withWidth (kRowLabelW).toFloat();
        g.setColour ((isCarrier ? carrier : modulator).withAlpha (on ? 1.0f : 0.3f));
        g.fillRoundedRectangle (labelArea.removeFromLeft (4.0f).reduced (0.0f, 8.0f), 2.0f);

        g.setColour (on ? text : textDim);
        g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
        g.drawText ("OP" + juce::String ((int) op + 1), labelArea.withTrimmedTop (14.0f).removeFromTop (22.0f), juce::Justification::centred);
        g.setColour (textDim);
        g.setFont (juce::FontOptions (10.0f));
        g.drawText (on ? (isCarrier ? "CARRIER" : "MOD") : "OFF", labelArea.withTrimmedTop (36.0f).removeFromTop (14.0f), juce::Justification::centred);
        // 周波数（Ratio は倍率、Fixed は Hz）
        g.setColour (on ? text.withAlpha (0.8f) : textDim.withAlpha (0.6f));
        g.setFont (juce::FontOptions (10.0f));
        g.drawText (operatorFreqLabel ((int) op), operatorFreqArea ((int) op).toFloat(), juce::Justification::centred);
    }
}

// クリップボードの文字。ほかのアプリが開いている一瞬は空が返るので、空なら少し待って読み直す
static juce::String readClipboardText()
{
    for (int attempt = 0; attempt < 8; ++attempt)
    {
        if (auto t = juce::SystemClipboard::getTextFromClipboard(); t.isNotEmpty())
            return t;
        juce::Thread::sleep (15);
    }
    return {};
}

juce::PopupMenu DiapasonEditor::operatorMenu (int op) const
{
    using Lang::tr;
    const auto name = "OP" + juce::String (op + 1);
    const auto clip = readClipboardText();
    const bool canPaste = DiapasonProcessor::isOperatorClipboard (clip);
    const int src = DiapasonProcessor::operatorClipboardSource (clip);
    const auto from = src >= 0 ? "OP" + juce::String (src + 1) + " -> " : juce::String();
    juce::PopupMenu m;
    m.addItem (kOpMenuCopy, name + tr (" をコピー", ": Copy"));
    m.addSeparator();
    m.addItem (kOpMenuPasteAll, from + name + tr (" に貼り付け（すべて）", ": Paste (all)"), canPaste);
    m.addItem (kOpMenuPasteMain, from + name + tr (" に貼り付け（Main の分だけ）", ": Paste (Main only)"), canPaste);
    m.addItem (kOpMenuPasteEg, from + name + tr (" に貼り付け（EG だけ）", ": Paste (EG only)"), canPaste);
    m.addItem (kOpMenuPasteKeyScaling, from + name + tr (" に貼り付け（Key Scaling だけ）", ": Paste (Key Scaling only)"), canPaste);
    return m;
}

void DiapasonEditor::runOperatorMenu (int op, int itemId)
{
    using G = OpParam::Group;
    if (itemId == kOpMenuCopy)
    {
        // ほかのアプリがクリップボードを使っている瞬間は失敗することがあるので、入ったか確かめて数回やり直す
        const auto text = processor.copyOperator (op);
        for (int attempt = 0; attempt < 5; ++attempt)
        {
            juce::SystemClipboard::copyTextToClipboard (text);
            if (readClipboardText() == text)
                break;
            juce::Thread::sleep (20);
        }
        return;
    }
    const G group = itemId == kOpMenuPasteMain ? G::main
                  : itemId == kOpMenuPasteEg ? G::eg
                  : itemId == kOpMenuPasteKeyScaling ? G::keyScaling : G::all;
    processor.pasteOperator (op, readClipboardText(), group);
}

juce::Rectangle<int> DiapasonEditor::operatorFreqArea (int op) const
{
    // 帯（左の 4 px）を除いたラベルの幅、CARRIER / MOD の下
    return opRowBounds[(size_t) op].withWidth (kRowLabelW).withTrimmedLeft (4).withTrimmedTop (50).withHeight (13);
}

juce::String DiapasonEditor::operatorFreqLabel (int op) const
{
    using namespace OpParam;
    auto get = [&] (Index i) { return juce::roundToInt (processor.apvts.getRawParameterValue (id (op, i))->load()); };
    return OpFreq::label (get (mode) != 0, get (coarse), get (fine));
}

juce::String DiapasonEditor::operatorTooltip (int op) const
{
    using namespace OpParam;
    using Lang::tr;
    auto get = [&] (Index i) { return juce::roundToInt (processor.apvts.getRawParameterValue (id (op, i))->load()); };
    const double tune = processor.apvts.getRawParameterValue ("masterTune")->load();
    const bool fixed = get (mode) != 0;
    const double hz = OpFreq::hzAt (60, fixed, get (coarse), get (fine), get (detune), tune);
    const double cents = OpFreq::detuneCentsAt (60, get (detune), tune);
    const juce::String centsText = (cents > 0.0 ? "+" : "") + juce::String (cents, 1);
    auto fine = [] (double v) { return juce::String (v, 1) + " Hz"; };  // 説明文は小数 1 桁まで
    const juce::String noteHz = fine (juce::MidiMessage::getMidiNoteInHertz (60) * tune / 440.0);
    juce::String s = "OP" + juce::String (op + 1) + "\n";
    s << tr ("クリックで On / Off、右クリックでコピー / 貼り付け", "Click to turn on / off, right-click to copy / paste") << "\n";
    if (fixed)
        s << tr ("C3 で弾くと ", "Played at C3: ") << fine (hz) << tr ("（固定周波数、", " (fixed frequency, ");
    else
        s << tr ("C3 で弾くと ", "Played at C3: ") << noteHz << " -> " << fine (hz) << tr ("（", " (");
    s << "Detune " << centsText << " cents" << tr ("）", ")");
    return s;
}

int DiapasonEditor::operatorLabelAt (juce::Point<int> pos) const
{
    if (page != 0 && page != 1 && page != kEgPage)  // オペレーターの行があるページだけ
        return -1;
    for (int op = 0; op < 6; ++op)
        if (opRowBounds[(size_t) op].withWidth (kRowLabelW).contains (pos))
            return op;
    return -1;
}

// 数値の入力中・メニューやダイアログの表示中は奪わない
void DiapasonEditor::focusKeyboard()
{
    if (isShowing() && ! saveDialog.isVisible() && ! confirmDialog.isVisible() && ! keyboard.hasKeyboardFocus (false)
        && juce::ModalComponentManager::getInstance()->getNumModalComponents() == 0
        && dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent()) == nullptr)
        keyboard.grabKeyboardFocus();
}

// 画面のどこかをクリックしたら鍵盤にキー入力を向ける（DAW の中でも、クリックすれば PC キーで弾ける）
void DiapasonEditor::ClickFocus::mouseDown (const juce::MouseEvent& e)
{
    auto* c = e.eventComponent;
    if (dynamic_cast<juce::TextEditor*> (c) != nullptr || (c != nullptr && c->findParentComponentOfClass<juce::TextEditor>() != nullptr))
        return;
    editor.focusKeyboard();
}

void DiapasonEditor::mouseDown (const juce::MouseEvent& e)
{
    if (e.eventComponent == &voiceNameLabel)
    {
        setPage (4);
        return;
    }
    // 拡大パネルの外（背景）をクリックしたら閉じる
    if (egZoom.isVisible())
    {
        if (! egZoom.getBounds().contains (e.getPosition()))
            closeEgZoom();
        return;
    }
    if (const int op = operatorLabelAt (e.getPosition()); op >= 0)
    {
        if (e.mods.isPopupMenu())  // 右クリック: コピー / 貼り付け
        {
            juce::Component::SafePointer<DiapasonEditor> safe (this);
            operatorMenu (op).showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (
                                                 content.localAreaToGlobal (opRowBounds[(size_t) op].withWidth (kRowLabelW))),
                                             [safe, op] (int id)
                                             {
                                                 if (safe != nullptr && id > 0)
                                                     safe->runOperatorMenu (op, id);
                                             });
            return;
        }
        processor.toggleOperator (op);
    }
}

void DiapasonEditor::mouseMove (const juce::MouseEvent& e)
{
    if (e.eventComponent != &content)
        return;
    setMouseCursor (operatorLabelAt (e.getPosition()) >= 0 ? juce::MouseCursor::PointingHandCursor
                                                         : juce::MouseCursor::NormalCursor);
}

void DiapasonEditor::resized()
{
    // 角のドラッグや DAW が大きさを変えたときも、幅から拡大率を決め直す
    if (getWidth() > 0 && ! settingSize)
        uiScale = juce::jlimit (kMinScale, kMaxScale, (float) getWidth() / (float) kWidth);
    processor.uiScale = uiScale;
    content.setTransform (juce::AffineTransform::scale (uiScale));
    content.setBounds (0, 0, kWidth, baseHeight());
    layoutContent();
}

void DiapasonEditor::layoutContent()
{
    auto r = content.getLocalBounds().reduced (kMargin);

    // 上段: 全体設定（左）と結線図（右）
    auto top = r.removeFromTop (kTopH - kMargin);
    algPanel = top.removeFromRight (260);
    top.removeFromRight (kMargin);
    globalPanel = top;
    algorithmView.setBounds (algPanel.reduced (6));
    languageSwitch.setBounds (algPanel.getRight() - 8 - 56, algPanel.getY() + 7, 56, 18);
    scaleBox.setBounds (languageSwitch.getX() - 6 - 70, algPanel.getY() + 5, 70, 22);
    aboutButton.setBounds (scaleBox.getX() - 6 - 54, algPanel.getY() + 5, 54, 22);

    auto g = globalPanel.reduced (12, 8);
    auto header = g.removeFromTop (30);
    header.removeFromLeft (164); // タイトル（AD-6 と小さい Bimetal）
    fmModeBox.setBounds (header.removeFromLeft (120).reduced (0, 2));
    header.removeFromLeft (6);
    fbModeBox.setBounds (header.removeFromLeft (100).reduced (0, 2));
    header.removeFromLeft (10);
    keySyncButton.setBounds (header.removeFromLeft (90));
    header.removeFromLeft (10);
    loadButton.setBounds (header.removeFromLeft (84).reduced (0, 2));
    header.removeFromLeft (6);
    syxOscBox.setBounds (header.removeFromRight (112).reduced (0, 2));
    header.removeFromRight (6);
    bankBox.setBounds (header.reduced (0, 2));

    // 今の音色: 名前と .hfm の操作
    g.removeFromTop (4);
    auto voiceRow = g.removeFromTop (26);
    voiceNameLabel.setBounds (voiceRow.removeFromLeft (300));
    for (auto* b : { (juce::Button*) &initButton, (juce::Button*) &undoButton, (juce::Button*) &redoButton,
                     (juce::Button*) &openVoiceButton, (juce::Button*) &saveVoiceButton, (juce::Button*) &saveVoiceAsButton })
    {
        b->setBounds (voiceRow.removeFromLeft (b == &saveVoiceAsButton ? 72 : 56).reduced (0, 1));
        voiceRow.removeFromLeft (6);
    }
    voiceRow.removeFromLeft (6);
    statusLabel.setBounds (voiceRow);
    g.removeFromTop (6);
    const int gw = 80;
    for (auto& k : globalKnobs)
        k->setBounds (g.removeFromLeft (gw).withHeight (100));

    // ページ切り替え
    r.removeFromTop (kMargin);
    auto bar = r.removeFromTop (kPageBarH);
    mainPageButton.setBounds (bar.removeFromLeft (110));
    bar.removeFromLeft (4);
    egPageButton.setBounds (bar.removeFromLeft (70));
    bar.removeFromLeft (4);
    scalingPageButton.setBounds (bar.removeFromLeft (130));
    bar.removeFromLeft (4);
    modPageButton.setBounds (bar.removeFromLeft (130));
    bar.removeFromLeft (4);
    arpPageButton.setBounds (bar.removeFromLeft (70));
    bar.removeFromLeft (4);
    scopePageButton.setBounds (bar.removeFromLeft (80));
    bar.removeFromLeft (4);
    libraryPageButton.setBounds (bar.removeFromLeft (90));
    bar.removeFromLeft (4);
    fxPageButton.setBounds (bar.removeFromLeft (90));
    miniScopeButton.setBounds (bar.removeFromRight (100));
    bar.removeFromRight (4);
    miniKeyboardButton.setBounds (bar.removeFromRight (120));

    // オペレーター行（LFO / Pitch EG ページでは同じ場所に3区画）
    r.removeFromTop (kMargin / 2);
    {
        auto area = r.withHeight (6 * kRowH);
        const int secH = area.getHeight() / kModSections;
        for (size_t sec = 0; sec < kModSections; ++sec)
        {
            auto box = area.removeFromTop (secH).withTrimmedBottom (4);
            modSectionBounds[sec] = box;
            auto knobArea = box.withTrimmedTop (22).withTrimmedLeft (10).withSizeKeepingCentre (box.getWidth() - 10, kRowH - 4);
            knobArea.setY (box.getY() + 24);
            for (auto& k : modKnobs[sec])
                k->setBounds (knobArea.removeFromLeft (90).reduced (2, 2));
            // つまみの右の空きに LFO の揺れ・ピッチ EG の形
            const auto viewArea = knobArea.withTrimmedLeft (16).withTrimmedRight (6).withWidth (juce::jmin (420, knobArea.getWidth() - 22))
                                      .withTop (box.getY() + 8).withBottom (box.getBottom() - 8);
            if (juce::String (kModPage[sec].title) == "PITCH EG")
                pitchEnvView.setBounds (viewArea);
            else if (juce::String (kModPage[sec].title) == "LFO")
                lfoView.setBounds (viewArea);
            else if (juce::String (kModPage[sec].title) == "PLAY")  // つまみの右に音律
            {
                auto t = knobArea.withTrimmedLeft (30).withTop (box.getY() + 8).withBottom (box.getBottom() - 8);
                auto row1 = t.removeFromTop (26);
                tuningTitle.setBounds (row1.removeFromLeft (64));
                tuningBox.setBounds (row1.removeFromLeft (260));
                row1.removeFromLeft (8);
                tuningRootBox.setBounds (row1.removeFromLeft (70));
                t.removeFromTop (6);
                auto row2 = t.removeFromTop (26).withTrimmedLeft (64);
                sclButton.setBounds (row2.removeFromLeft (110));
                row2.removeFromLeft (6);
                kbmButton.setBounds (row2.removeFromLeft (110));
                row2.removeFromLeft (6);
                kbmClearButton.setBounds (row2.removeFromLeft (90));
                t.removeFromTop (4);
                tuningInfo.setBounds (t.removeFromTop (20).withTrimmedLeft (64));
            }
        }
        // LFO の図はピッチ EG の図と横の位置・幅をそろえる（つまみの多いピッチ EG に合わせる）
        lfoView.setBounds (lfoView.getBounds().withX (pitchEnvView.getX()).withWidth (pitchEnvView.getWidth()));
        // Effects ページ: LFO / Pitch EG ページと同じ高さの区画を上から
        auto fxArea = r.withHeight (6 * kRowH);
        for (size_t sec = 0; sec < kFxSections; ++sec)
        {
            auto box = fxArea.removeFromTop (secH).withTrimmedBottom (4);
            fxSectionBounds[sec] = box;
            auto knobArea = box.withTrimmedTop (22).withTrimmedLeft (10).withSizeKeepingCentre (box.getWidth() - 10, kRowH - 4);
            knobArea.setY (box.getY() + 24);
            for (auto& k : fxKnobs[sec])
                k->setBounds (knobArea.removeFromLeft (90).reduced (2, 2));
        }
    }
    const auto rowsArea = r.withHeight (6 * kRowH);
    scopeView.setBounds (rowsArea);
    arpView.setBounds (rowsArea);
    library.setBounds (rowsArea);
    egZoom.setBounds (r.withHeight (6 * kRowH - 4));
    saveDialog.setBounds (content.getLocalBounds());
    confirmDialog.setBounds (content.getLocalBounds());
    aboutDialog.setBounds (content.getLocalBounds());
    for (size_t op = 0; op < 6; ++op)
    {
        auto row = r.removeFromTop (kRowH).withTrimmedBottom (4);
        opRowBounds[op] = row;
        row.removeFromLeft (kRowLabelW);
        const int w = juce::jmin (90, (row.getWidth() - kKnobSlotsSpare) / kKnobSlots);  // つまみの大きさ
        // Main の 2 つの図は、右の空き（端の余白 10 を残す）を半分ずつ足して広げる
        const int mainSpare = juce::jmax (0, row.getWidth() - (int) kMainPage.size() * juce::jmax (w, kOpKnobSlotW)
                                                 - 4 * kViewGap - kVelViewW - kOscWaveW - 10);
        const int velW = kVelViewW + mainSpare / 2, waveW = kOscWaveW + mainSpare - mainSpare / 2;
        for (size_t pg = 0; pg < opKnobs.size(); ++pg)
        {
            auto rr = row;
            for (size_t i = 0; i < opKnobs[pg][op].size(); ++i)
            {
                // Main ページは Vel の右（R1 の前）にベロシティの図
                if (pg == 0 && i > 0 && kMainPage[i - 1] == velSens)
                {
                    rr.removeFromLeft (kViewGap);
                    velViews[op].setBounds (rr.removeFromLeft (velW).reduced (2, 3));
                    rr.removeFromLeft (kViewGap);
                }
                // Main ページは Drive の右（Mode の前）に波形の図
                if (pg == 0 && i > 0 && kMainPage[i - 1] == drive)
                {
                    rr.removeFromLeft (kViewGap);
                    oscWaveViews[op].setBounds (rr.removeFromLeft (waveW).reduced (2, 3));
                    rr.removeFromLeft (kViewGap);
                }
                const auto slot = rr.removeFromLeft (juce::jmax (w, kOpKnobSlotW));
                opKnobs[pg][op][i]->setBounds (slot.withSizeKeepingCentre (w, slot.getHeight()).reduced (2, 2));
            }
            if (pg == 2)  // EG ページは L4 の右（残り全部）にエンベロープの形
                envViews[op].setBounds (rr.withTrimmedLeft (16).withTrimmedRight (4).reduced (2, 3));
            if (pg == 1)  // Key Scaling ページは AMS の右（残り全部）にキーボードスケーリングの図
                keyScaleViews[op].setBounds (rr.withTrimmedLeft (16).withTrimmedRight (4).reduced (2, 3));
        }
    }

    r.removeFromTop (kMargin);
    if (processor.miniScopeShown.load())
    {
        const auto area = r.removeFromTop (kMiniScopeH);
        miniScope.setBounds (area);
        if (page == 3)  // Scope ページはミニスコープの場所まで使う
            scopeView.setBounds (rowsArea.getUnion (area));
        r.removeFromTop (kMargin);
    }
    if (! processor.miniKeyboardShown.load())
    {
        keyboard.setBounds (r.withHeight (0));  // 見えないが、キー入力は受ける
        if (uniformKeyboard != nullptr)
        {
            uniformKeyboard->setBounds (r.withHeight (0));
            uniformKeyboard->setVisible (false);
        }
        return;
    }
    auto keys = r.removeFromTop (kKeyboardH);
    auto pcKeyArea = keys.removeFromLeft (84).reduced (4, 8);
    pcKeyLabel.setBounds (pcKeyArea.removeFromTop (18));
    pcKeyBox.setBounds (pcKeyArea.removeFromTop (24));
    keys.removeFromLeft (6);
    keyboard.setBounds (keys);
    if (uniformKeyboard != nullptr)
        uniformKeyboard->setBounds (keys);
    shownKeyboardTuning = -1;  // 鍵盤の表示を見直す（1 列の鍵盤を出すか）
    updateKeyboardTuning();
}
