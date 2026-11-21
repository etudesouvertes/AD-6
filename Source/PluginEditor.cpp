#include "PluginEditor.h"

namespace
{
constexpr int kWidth = 1200;
constexpr int kTopH = 200;
constexpr int kPageBarH = 28;
constexpr int kRowH = 70;
constexpr int kKeyboardH = 64;
constexpr int kMargin = 10;
constexpr int kRowLabelW = 56;
constexpr int kEnvViewW = 150;

using namespace OpParam;
const std::vector<Index> kMainPage { coarse, fine, detune, level, velSens, r1, r2, r3, r4, l1, l2, l3, l4, shape, drive };
const std::vector<Index> kScalingPage { osc, mode, rateScale, breakPoint, leftDepth, rightDepth, leftCurve, rightCurve, ams };

struct ModSection
{
    const char* title;
    std::vector<std::pair<const char*, const char*>> knobs; // {パラメーターID, 表示名}
};
const ModSection kModPage[] = {
    { "LFO", { { "lfoWave", "Wave" }, { "lfoSpeed", "Speed" }, { "lfoDelay", "Delay" }, { "lfoPmd", "PMD" },
               { "lfoAmd", "AMD" }, { "lfoSync", "Sync" }, { "pms", "Pitch Sens" } } },
    { "PITCH EG", { { "peg_r1", "R1" }, { "peg_r2", "R2" }, { "peg_r3", "R3" }, { "peg_r4", "R4" },
                    { "peg_l1", "L1" }, { "peg_l2", "L2" }, { "peg_l3", "L3" }, { "peg_l4", "L4" } } },
    { "MOD WHEEL", { { "mwPitch", "Pitch" }, { "mwAmp", "Amp" } } },
    { "PLAY", { { "playMode", "Mode" }, { "glideTime", "Glide Time" }, { "glideMode", "Glide Mode" } } },
};
} // namespace

AnalogFMEditor::AnalogFMEditor (AnalogFMProcessor& p)
    : AudioProcessorEditor (&p), processor (p), egZoom (p.apvts), scopeView (p.scopeTap),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&lnf);
    auto& state = p.apvts;

    // 初期化
    initButton.onClick = [this]
    {
        processor.initVoice();
        bankBox.setSelectedId (0, juce::dontSendNotification);
    };
    addAndMakeVisible (initButton);

    // DX7 .syx
    loadButton.onClick = [this] { chooseSyxFile(); };
    addAndMakeVisible (loadButton);
    bankBox.setTextWhenNothingSelected (juce::String::fromUTF8 ("(.syx の音色)"));
    bankBox.setTextWhenNoChoicesAvailable (juce::String::fromUTF8 ("(.syx 未読込)"));
    bankBox.onChange = [this]
    {
        if (const auto id = bankBox.getSelectedId(); id > 0)
            processor.applyBankVoice (id - 1);
    };
    addAndMakeVisible (bankBox);
    // .syx の音色を Analog / Digital のどちらで鳴らすか
    syxOscBox.addItem ("As Analog", 1);
    syxOscBox.addItem ("As Digital", 2);
    syxOscBox.setSelectedId (processor.getSyxOscDigital() ? 2 : 1, juce::dontSendNotification);
    syxOscBox.onChange = [this] { processor.setSyxOscDigital (syxOscBox.getSelectedId() == 2); };
    syxOscBox.setTooltip (juce::String::fromUTF8 (".syx の音色を選んだときのオシレーター"));
    addAndMakeVisible (syxOscBox);
    statusLabel.setColour (juce::Label::textColourId, UIColours::textDim);
    statusLabel.setFont (juce::FontOptions (11.0f));
    addAndMakeVisible (statusLabel);

    // FMモード / キーシンク
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter ("fmMode")))
        fmModeBox.addItemList (choice->choices, 1);
    fmModeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, "fmMode", fmModeBox);
    addAndMakeVisible (fmModeBox);
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter ("fbMode")))
        fbModeBox.addItemList (choice->choices, 1);
    fbModeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, "fbMode", fbModeBox);
    fbModeBox.setTooltip (juce::String::fromUTF8 ("Analog オペレーターのフィードバック\nPhase: DX7と同じ（音程が安定）\nFreq: 周波数を揺らす（音程が下がり荒れた音になる）"));
    addAndMakeVisible (fbModeBox);
    keySyncButton.setColour (juce::ToggleButton::textColourId, UIColours::text);
    keySyncButton.setColour (juce::ToggleButton::tickColourId, UIColours::carrier);
    keySyncAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, "keySync", keySyncButton);
    addAndMakeVisible (keySyncButton);

    algorithmView.onToggle = [this] (int op) { processor.toggleOperator (op); };
    addAndMakeVisible (algorithmView);

    // 全体のノブ
    const std::pair<const char*, const char*> globals[] = {
        { "algorithm", "Algorithm" }, { "feedback", "Feedback" }, { "transpose", "Transpose" }, { "drift", "Drift" },
        { "voices", "Voices" }, { "unison", "Unison" }, { "uniDetune", "Uni Detune" }, { "uniSpread", "Spread" },
        { "masterGain", "Master" },
    };
    for (const auto& [id, title] : globals)
    {
        auto k = std::make_unique<Knob> (state, id, title);
        k->setAccent (UIColours::carrier);
        addAndMakeVisible (*k);
        globalKnobs.push_back (std::move (k));
    }

    // オペレーターのノブ（2ページ）
    const std::vector<Index>* pages[] = { &kMainPage, &kScalingPage };
    for (size_t pg = 0; pg < 2; ++pg)
        for (int op = 0; op < 6; ++op)
            for (auto idx : *pages[pg])
            {
                auto k = std::make_unique<Knob> (state, OpParam::id (op, idx), defs[(size_t) idx].label);
                addChildComponent (*k);
                opKnobs[pg][(size_t) op].push_back (std::move (k));
            }

    for (int op = 0; op < 6; ++op)
    {
        envViews[(size_t) op].onClick = [this, op] { openEgZoom (op); };
        envViews[(size_t) op].setTooltip (juce::String::fromUTF8 ("クリックで EG を拡大して編集"));
        addChildComponent (envViews[(size_t) op]);
    }
    egZoom.onClose = [this] { closeEgZoom(); };
    addChildComponent (egZoom);

    // EG ページ
    for (int op = 0; op < 6; ++op)
    {
        using namespace OpParam;
        auto e = std::make_unique<EGEditor> (state, "OP" + juce::String (op + 1), EGEditor::Kind::amp,
                                             std::array<juce::String, 4> { id (op, r1), id (op, r2), id (op, r3), id (op, r4) },
                                             std::array<juce::String, 4> { id (op, l1), id (op, l2), id (op, l3), id (op, l4) });
        addChildComponent (*e);
        egEditors.push_back (std::move (e));
    }
    {
        auto e = std::make_unique<EGEditor> (state, "PITCH EG", EGEditor::Kind::pitch,
                                             std::array<juce::String, 4> { "peg_r1", "peg_r2", "peg_r3", "peg_r4" },
                                             std::array<juce::String, 4> { "peg_l1", "peg_l2", "peg_l3", "peg_l4" });
        e->setAccent (UIColours::pitchEg);
        addChildComponent (*e);
        egEditors.push_back (std::move (e));
    }

    // LFO / Pitch EG ページのノブ
    for (size_t sec = 0; sec < kModSections; ++sec)
        for (const auto& [id, title] : kModPage[sec].knobs)
        {
            auto k = std::make_unique<Knob> (state, id, title);
            k->setAccent (UIColours::carrier);
            addChildComponent (*k);
            modKnobs[sec].push_back (std::move (k));
        }

    for (auto* b : { &mainPageButton, &scalingPageButton, &modPageButton, &egPageButton, &scopePageButton })
    {
        b->setClickingTogglesState (false);
        b->setColour (juce::TextButton::buttonColourId, UIColours::panel);
        b->setColour (juce::TextButton::buttonOnColourId, UIColours::panelEdge);
        b->setColour (juce::TextButton::textColourOffId, UIColours::textDim);
        b->setColour (juce::TextButton::textColourOnId, UIColours::text);
        addAndMakeVisible (*b);
    }
    mainPageButton.onClick = [this] { setPage (0); };
    scalingPageButton.onClick = [this] { setPage (1); };
    modPageButton.onClick = [this] { setPage (2); };
    egPageButton.onClick = [this] { setPage (3); };
    scopePageButton.onClick = [this] { setPage (4); };
    addChildComponent (scopeView);

    keyboard.setLowestVisibleKey (36);
    addAndMakeVisible (keyboard);

    // PCキーボード: 下段 Z S X D C V G B H N J M , L . ; /  上段 Q 2 W 3 E R 5 T 6 Y 7 U I 9 O 0 P（1オクターブ上）
    keyboard.clearKeyMappings();
    const juce::String lowerRow = "zsxdcvgbhnjm,l.;/", upperRow = "q2w3er5t6y7ui9o0p";
    for (int i = 0; i < lowerRow.length(); ++i)
        keyboard.setKeyPressForNote (juce::KeyPress (lowerRow[i]), i);
    for (int i = 0; i < upperRow.length(); ++i)
        keyboard.setKeyPressForNote (juce::KeyPress (upperRow[i]), 12 + i);

    pcKeyLabel.setText ("PC Key", juce::dontSendNotification);
    pcKeyLabel.setColour (juce::Label::textColourId, UIColours::textDim);
    pcKeyLabel.setFont (juce::FontOptions (11.0f));
    pcKeyLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (pcKeyLabel);
    for (int oct = 2; oct <= 8; ++oct)
        pcKeyBox.addItem ("Z = C" + juce::String (oct - 2), oct); // 中央のC(ノート60)をC3と表記
    pcKeyBox.onChange = [this] { setPcKeyOctave (pcKeyBox.getSelectedId()); };
    pcKeyBox.setWantsKeyboardFocus (false);
    addAndMakeVisible (pcKeyBox);
    setPcKeyOctave (processor.pcKeyOctave.load());

    setSize (kWidth, kTopH + kPageBarH + 6 * kRowH + kKeyboardH + kMargin * 4);
    setPage (0);
    timerCallback();
    startTimerHz (15);
}

AnalogFMEditor::~AnalogFMEditor()
{
    setLookAndFeel (nullptr);
}

void AnalogFMEditor::openEgZoom (int target)
{
    egZoom.setTarget (target);
    egZoom.setVisible (true);
    egZoom.toFront (false);
    egZoom.refresh();
}

void AnalogFMEditor::closeEgZoom()
{
    egZoom.setVisible (false);
}

bool AnalogFMEditor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey && egZoom.isVisible())
    {
        closeEgZoom();
        return true;
    }
    return false;
}

void AnalogFMEditor::setPage (int newPage)
{
    page = newPage;
    if (page != 0)
        closeEgZoom();
    for (size_t pg = 0; pg < 2; ++pg)
        for (auto& row : opKnobs[pg])
            for (auto& k : row)
                k->setVisible ((int) pg == page);
    for (auto& sec : modKnobs)
        for (auto& k : sec)
            k->setVisible (page == 2);
    for (auto& v : envViews)
        v.setVisible (page == 0);
    for (auto& e : egEditors)
        e->setVisible (page == 3);
    mainPageButton.setToggleState (page == 0, juce::dontSendNotification);
    scalingPageButton.setToggleState (page == 1, juce::dontSendNotification);
    modPageButton.setToggleState (page == 2, juce::dontSendNotification);
    egPageButton.setToggleState (page == 3, juce::dontSendNotification);
    scopePageButton.setToggleState (page == 4, juce::dontSendNotification);
    scopeView.setVisible (page == 4);
    resized();
    repaint();
}

void AnalogFMEditor::setPcKeyOctave (int octave)
{
    octave = juce::jlimit (2, 8, octave);
    processor.pcKeyOctave = octave;
    keyboard.setKeyPressBaseOctave (octave);
    pcKeyBox.setSelectedId (octave, juce::dontSendNotification);
}

void AnalogFMEditor::chooseSyxFile()
{
    fileChooser = std::make_unique<juce::FileChooser> (juce::String::fromUTF8 ("DX7 SysEx (.syx) を開く"), juce::File(), "*.syx;*.SYX");
    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
    {
        const auto file = fc.getResult();
        if (! file.existsAsFile())
            return;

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

void AnalogFMEditor::refreshBankBox()
{
    bankBox.clear (juce::dontSendNotification);
    const auto names = processor.getBankVoiceNames();
    for (int i = 0; i < names.size(); ++i)
        bankBox.addItem (juce::String (i + 1).paddedLeft ('0', 2) + "  " + names[i], i + 1);
    shownBankVersion = processor.getBankVersion();
}

// アルゴリズムやプリセットの変化を画面へ反映
void AnalogFMEditor::timerCallback()
{
    // PCキーボードで弾けるよう、鍵盤にキー入力を向けておく。
    // 数値の入力中・メニューやダイアログの表示中は奪わない
    if (isShowing() && ! keyboard.hasKeyboardFocus (false)
        && juce::ModalComponentManager::getInstance()->getNumModalComponents() == 0
        && dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent()) == nullptr)
        keyboard.grabKeyboardFocus();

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
    for (auto& e : egEditors)
        e->refresh();
    egZoom.refresh();

    if (processor.getBankVersion() != shownBankVersion)
        refreshBankBox();

    if (processor.getBankVoiceIndex() != shownBankVoice)
    {
        shownBankVoice = processor.getBankVoiceIndex();
        bankBox.setSelectedId (shownBankVoice + 1, juce::dontSendNotification); // -1 なら選択なし
        if (statusLabel.getText().isEmpty() && processor.getBankName().isNotEmpty())
            statusLabel.setText (processor.getBankName(), juce::dontSendNotification);
    }
}

void AnalogFMEditor::updateEnvelopeViews()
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
    }
}

void AnalogFMEditor::updateOperatorColours()
{
    for (size_t op = 0; op < 6; ++op)
    {
        const bool isCarrier = (shownCarrierMask >> op) & 1u;
        envViews[op].setAccent (isCarrier ? UIColours::carrier : UIColours::modulator);
        egZoom.setOperatorState (shownCarrierMask, shownEnabledMask);
        envViews[op].setAlpha (((shownEnabledMask >> op) & 1u) ? 1.0f : 0.35f);

        const bool on = (shownEnabledMask >> op) & 1u;
        egEditors[op]->setAccent (isCarrier ? UIColours::carrier : UIColours::modulator);
        egEditors[op]->setAlpha (on ? 1.0f : 0.35f);
        egEditors[op]->setSubtitle (on ? (isCarrier ? "CARRIER" : "MOD") : "OFF");
    }

    for (size_t pg = 0; pg < opKnobs.size(); ++pg)
        for (size_t op = 0; op < 6; ++op)
        {
            const bool isCarrier = (shownCarrierMask >> op) & 1u;
            const bool on = (shownEnabledMask >> op) & 1u;
            const bool digital = (shownDigitalMask >> op) & 1u;
            for (size_t i = 0; i < opKnobs[pg][op].size(); ++i)
            {
                auto& k = opKnobs[pg][op][i];
                // デジタルでは Sin-Tri / Drive は効かないので薄く
                const bool analogOnly = pg == 0 && (kMainPage[i] == shape || kMainPage[i] == drive);
                k->setAccent (isCarrier ? UIColours::carrier : UIColours::modulator);
                k->setAlpha (on && ! (digital && analogOnly) ? 1.0f : 0.35f);
            }
        }
    repaint();
}

void AnalogFMEditor::paint (juce::Graphics& g)
{
    using namespace UIColours;
    g.fillAll (background);

    g.setColour (panel);
    g.fillRoundedRectangle (globalPanel.toFloat(), 6.0f);
    g.fillRoundedRectangle (algPanel.toFloat(), 6.0f);

    // タイトル
    g.setColour (text);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("AnalogFM", globalPanel.withTrimmedLeft (14).removeFromTop (44), juce::Justification::centredLeft);

    if (page == 4)
        return;

    // EG ページ: 操作の説明
    if (page == 3)
    {
        const auto r = egHelpBounds;
        g.setColour (panel);
        g.fillRoundedRectangle (r.toFloat(), 6.0f);
        auto t = r.reduced (16, 12);
        g.setColour (text);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (juce::String::fromUTF8 ("操作"), t.removeFromTop (24), juce::Justification::centredLeft);
        g.setColour (textDim);
        g.setFont (juce::FontOptions (12.0f));
        g.drawFittedText (juce::String::fromUTF8 ("点 1〜4 をドラッグして編集\n"
                                                  "　左右: Rate（右へ動かすほど遅い）\n"
                                                  "　上下: Level\n"
                                                  "　Shift + ドラッグ: 細かく\n\n"
                                                  "点線より左が押鍵中、右が離鍵後\n"
                                                  "横軸は時間の平方根\n"
                                                  "PITCH EG は Level 50 が元の音程"),
                          t, juce::Justification::topLeft, 10);
        return;
    }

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
    }
}

int AnalogFMEditor::operatorLabelAt (juce::Point<int> pos) const
{
    if (page >= 2)
        return -1;
    for (int op = 0; op < 6; ++op)
        if (opRowBounds[(size_t) op].withWidth (kRowLabelW).contains (pos))
            return op;
    return -1;
}

void AnalogFMEditor::mouseDown (const juce::MouseEvent& e)
{
    // 拡大パネルの外（背景）をクリックしたら閉じる
    if (egZoom.isVisible())
    {
        if (! egZoom.getBounds().contains (e.getPosition()))
            closeEgZoom();
        return;
    }
    if (const int op = operatorLabelAt (e.getPosition()); op >= 0)
        processor.toggleOperator (op);
}

void AnalogFMEditor::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (operatorLabelAt (e.getPosition()) >= 0 ? juce::MouseCursor::PointingHandCursor
                                                         : juce::MouseCursor::NormalCursor);
}

void AnalogFMEditor::resized()
{
    auto r = getLocalBounds().reduced (kMargin);

    // 上段: 全体設定（左）と結線図（右）
    auto top = r.removeFromTop (kTopH - kMargin);
    algPanel = top.removeFromRight (260);
    top.removeFromRight (kMargin);
    globalPanel = top;
    algorithmView.setBounds (algPanel.reduced (6));

    auto g = globalPanel.reduced (12, 8);
    auto header = g.removeFromTop (30);
    header.removeFromLeft (130); // タイトル
    fmModeBox.setBounds (header.removeFromLeft (120).reduced (0, 2));
    header.removeFromLeft (6);
    fbModeBox.setBounds (header.removeFromLeft (100).reduced (0, 2));
    header.removeFromLeft (10);
    keySyncButton.setBounds (header.removeFromLeft (90));
    header.removeFromLeft (10);
    initButton.setBounds (header.removeFromLeft (56).reduced (0, 2));
    header.removeFromLeft (6);
    loadButton.setBounds (header.removeFromLeft (84).reduced (0, 2));
    header.removeFromLeft (6);
    syxOscBox.setBounds (header.removeFromRight (112).reduced (0, 2));
    header.removeFromRight (6);
    bankBox.setBounds (header.reduced (0, 2));

    statusLabel.setBounds (g.removeFromTop (18).withTrimmedLeft (g.getWidth() - 420));
    const int gw = 86;
    for (auto& k : globalKnobs)
        k->setBounds (g.removeFromLeft (gw).withHeight (100));

    // ページ切り替え
    r.removeFromTop (kMargin);
    auto bar = r.removeFromTop (kPageBarH);
    mainPageButton.setBounds (bar.removeFromLeft (110));
    bar.removeFromLeft (4);
    scalingPageButton.setBounds (bar.removeFromLeft (130));
    bar.removeFromLeft (4);
    modPageButton.setBounds (bar.removeFromLeft (130));
    bar.removeFromLeft (4);
    egPageButton.setBounds (bar.removeFromLeft (80));
    bar.removeFromLeft (4);
    scopePageButton.setBounds (bar.removeFromLeft (80));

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
        }
    }
    scopeView.setBounds (r.withHeight (6 * kRowH));
    egZoom.setBounds (r.withHeight (6 * kRowH - 4));
    // EG ページ: 4列×2段（OP1〜4 / OP5, OP6, ピッチEG, 説明）
    {
        const auto area = r.withHeight (6 * kRowH);
        const int cw = (area.getWidth() + 6) / 4, ch = (area.getHeight() + 2) / 2;
        auto cell = [&] (int i) { return juce::Rectangle<int> (area.getX() + (i % 4) * cw, area.getY() + (i / 4) * ch, cw - 6, ch - 4); };
        for (size_t i = 0; i < egEditors.size(); ++i)
            egEditors[i]->setBounds (cell ((int) i));
        egHelpBounds = cell (7);
    }
    for (size_t op = 0; op < 6; ++op)
    {
        auto row = r.removeFromTop (kRowH).withTrimmedBottom (4);
        opRowBounds[op] = row;
        row.removeFromLeft (kRowLabelW);
        const int w = juce::jmin (90, (row.getWidth() - kEnvViewW) / (int) kMainPage.size());
        for (size_t pg = 0; pg < 2; ++pg)
        {
            auto rr = row;
            for (size_t i = 0; i < opKnobs[pg][op].size(); ++i)
            {
                // Main ページは L4 の右にエンベロープの形
                if (pg == 0 && i > 0 && kMainPage[i - 1] == l4)
                    envViews[op].setBounds (rr.removeFromLeft (kEnvViewW).reduced (2, 3));
                opKnobs[pg][op][i]->setBounds (rr.removeFromLeft (w).reduced (2, 2));
            }
        }
    }

    r.removeFromTop (kMargin);
    auto keys = r.removeFromTop (kKeyboardH);
    auto pcKeyArea = keys.removeFromLeft (84).reduced (4, 8);
    pcKeyLabel.setBounds (pcKeyArea.removeFromTop (18));
    pcKeyBox.setBounds (pcKeyArea.removeFromTop (24));
    keys.removeFromLeft (6);
    keyboard.setBounds (keys);
}
