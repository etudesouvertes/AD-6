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

using namespace OpParam;
const std::vector<Index> kMainPage { coarse, fine, detune, level, velSens, r1, r2, r3, r4, l1, l2, l3, l4, shape, drive };
const std::vector<Index> kScalingPage { mode, rateScale, breakPoint, leftDepth, rightDepth, leftCurve, rightCurve };
} // namespace

AnalogFMEditor::AnalogFMEditor (AnalogFMProcessor& p)
    : AudioProcessorEditor (&p), processor (p),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&lnf);
    auto& state = p.apvts;

    // 内蔵プリセット
    presetBox.setTextWhenNothingSelected ("Preset");
    for (int i = 0; i < p.getNumPrograms(); ++i)
        presetBox.addItem (p.getProgramName (i), i + 1);
    presetBox.onChange = [this]
    {
        if (const auto id = presetBox.getSelectedId(); id > 0)
        {
            processor.setCurrentProgram (id - 1);
            bankBox.setSelectedId (0, juce::dontSendNotification);
        }
    };
    addAndMakeVisible (presetBox);

    // DX7 .syx
    loadButton.onClick = [this] { chooseSyxFile(); };
    addAndMakeVisible (loadButton);
    bankBox.setTextWhenNothingSelected ("(.syx の音色)");
    bankBox.setTextWhenNoChoicesAvailable ("(.syx 未読込)");
    bankBox.onChange = [this]
    {
        if (const auto id = bankBox.getSelectedId(); id > 0)
        {
            processor.applyBankVoice (id - 1);
            presetBox.setSelectedId (0, juce::dontSendNotification);
        }
    };
    addAndMakeVisible (bankBox);
    statusLabel.setColour (juce::Label::textColourId, UIColours::textDim);
    statusLabel.setFont (juce::FontOptions (11.0f));
    addAndMakeVisible (statusLabel);

    // FMモード / キーシンク
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter ("fmMode")))
        fmModeBox.addItemList (choice->choices, 1);
    fmModeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, "fmMode", fmModeBox);
    addAndMakeVisible (fmModeBox);
    keySyncButton.setColour (juce::ToggleButton::textColourId, UIColours::text);
    keySyncButton.setColour (juce::ToggleButton::tickColourId, UIColours::carrier);
    keySyncAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, "keySync", keySyncButton);
    addAndMakeVisible (keySyncButton);

    addAndMakeVisible (algorithmView);

    // 全体のノブ
    const std::pair<const char*, const char*> globals[] = {
        { "algorithm", "Algorithm" }, { "feedback", "Feedback" }, { "transpose", "Transpose" }, { "drift", "Drift" },
        { "pitchEnvAmt", "Pitch Env" }, { "pitchEnvDecay", "P.Env Time" }, { "masterGain", "Master" },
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

    for (auto* b : { &mainPageButton, &scalingPageButton })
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

    keyboard.setLowestVisibleKey (36);
    addAndMakeVisible (keyboard);

    setSize (kWidth, kTopH + kPageBarH + 6 * kRowH + kKeyboardH + kMargin * 4);
    setPage (0);
    timerCallback();
    startTimerHz (15);
}

AnalogFMEditor::~AnalogFMEditor()
{
    setLookAndFeel (nullptr);
}

void AnalogFMEditor::setPage (int newPage)
{
    page = newPage;
    for (size_t pg = 0; pg < 2; ++pg)
        for (auto& row : opKnobs[pg])
            for (auto& k : row)
                k->setVisible ((int) pg == page);
    mainPageButton.setToggleState (page == 0, juce::dontSendNotification);
    scalingPageButton.setToggleState (page == 1, juce::dontSendNotification);
    resized();
}

void AnalogFMEditor::chooseSyxFile()
{
    fileChooser = std::make_unique<juce::FileChooser> ("DX7 SysEx (.syx) を開く", juce::File(), "*.syx;*.SYX");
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
    const int alg = (int) processor.apvts.getRawParameterValue ("algorithm")->load() - 1;
    algorithmView.setAlgorithm (alg);

    const auto mask = AlgorithmTable::get()[(size_t) juce::jlimit (0, 31, alg)].carrierMask;
    if (mask != shownCarrierMask)
    {
        shownCarrierMask = mask;
        updateOperatorColours();
    }

    if (processor.getBankVersion() != shownBankVersion)
        refreshBankBox();

    if (processor.getBankVoiceIndex() != shownBankVoice)
    {
        shownBankVoice = processor.getBankVoiceIndex();
        if (shownBankVoice >= 0)
            bankBox.setSelectedId (shownBankVoice + 1, juce::dontSendNotification);
        if (statusLabel.getText().isEmpty() && processor.getBankName().isNotEmpty())
            statusLabel.setText (processor.getBankName(), juce::dontSendNotification);
    }

    if (processor.getCurrentProgram() != shownProgram)
    {
        shownProgram = processor.getCurrentProgram();
        if (shownBankVoice < 0)
            presetBox.setSelectedId (shownProgram + 1, juce::dontSendNotification);
    }
}

void AnalogFMEditor::updateOperatorColours()
{
    for (auto& pg : opKnobs)
        for (size_t op = 0; op < 6; ++op)
        {
            const bool isCarrier = (shownCarrierMask >> op) & 1u;
            for (auto& k : pg[op])
                k->setAccent (isCarrier ? UIColours::carrier : UIColours::modulator);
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

    // オペレーター行
    for (size_t op = 0; op < 6; ++op)
    {
        const auto r = opRowBounds[op];
        const bool isCarrier = (shownCarrierMask >> op) & 1u;
        g.setColour (panel);
        g.fillRoundedRectangle (r.toFloat(), 6.0f);

        auto labelArea = r.withWidth (kRowLabelW).toFloat();
        g.setColour (isCarrier ? carrier : modulator);
        g.fillRoundedRectangle (labelArea.removeFromLeft (4.0f).reduced (0.0f, 8.0f), 2.0f);

        g.setColour (text);
        g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
        g.drawText ("OP" + juce::String ((int) op + 1), labelArea.withTrimmedTop (14.0f).removeFromTop (22.0f), juce::Justification::centred);
        g.setColour (textDim);
        g.setFont (juce::FontOptions (10.0f));
        g.drawText (isCarrier ? "CARRIER" : "MOD", labelArea.withTrimmedTop (36.0f).removeFromTop (14.0f), juce::Justification::centred);
    }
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
    presetBox.setBounds (header.removeFromLeft (170).reduced (0, 2));
    header.removeFromLeft (10);
    fmModeBox.setBounds (header.removeFromLeft (120).reduced (0, 2));
    header.removeFromLeft (10);
    keySyncButton.setBounds (header.removeFromLeft (90));
    header.removeFromLeft (10);
    loadButton.setBounds (header.removeFromLeft (84).reduced (0, 2));
    header.removeFromLeft (6);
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

    // オペレーター行
    r.removeFromTop (kMargin / 2);
    for (size_t op = 0; op < 6; ++op)
    {
        auto row = r.removeFromTop (kRowH).withTrimmedBottom (4);
        opRowBounds[op] = row;
        row.removeFromLeft (kRowLabelW);
        for (size_t pg = 0; pg < 2; ++pg)
        {
            auto rr = row;
            const int w = juce::jmin (90, rr.getWidth() / (int) kMainPage.size());
            for (auto& k : opKnobs[pg][op])
                k->setBounds (rr.removeFromLeft (w).reduced (2, 2));
        }
    }

    r.removeFromTop (kMargin);
    keyboard.setBounds (r.removeFromTop (kKeyboardH));
}
