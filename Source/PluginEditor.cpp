#include "PluginEditor.h"

namespace
{
constexpr int kWidth = 1000;
constexpr int kTopH = 190;
constexpr int kRowH = 70;
constexpr int kKeyboardH = 64;
constexpr int kMargin = 10;
constexpr int kRowLabelW = 56;

struct KnobDef { const char* suffix; const char* title; };
constexpr KnobDef kOpKnobs[] = {
    { "coarse", "Coarse" }, { "fine", "Fine" }, { "detune", "Detune" }, { "level", "Level" }, { "velSens", "Vel" },
    { "attack", "Attack" }, { "decay", "Decay" }, { "sustain", "Sustain" }, { "release", "Release" },
    { "shape", "Sin-Tri" }, { "drive", "Drive" },
};
} // namespace

AnalogFMEditor::AnalogFMEditor (AnalogFMProcessor& p)
    : AudioProcessorEditor (&p), processor (p),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&lnf);
    auto& state = p.apvts;

    // プリセット
    for (int i = 0; i < p.getNumPrograms(); ++i)
        presetBox.addItem (p.getProgramName (i), i + 1);
    presetBox.onChange = [this]
    {
        if (const auto id = presetBox.getSelectedId(); id > 0 && id - 1 != processor.getCurrentProgram())
            processor.setCurrentProgram (id - 1);
    };
    addAndMakeVisible (presetBox);

    // FMモード
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter ("fmMode")))
        fmModeBox.addItemList (choice->choices, 1);
    fmModeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, "fmMode", fmModeBox);
    addAndMakeVisible (fmModeBox);

    addAndMakeVisible (algorithmView);

    // 全体のノブ
    const std::pair<const char*, const char*> globals[] = {
        { "algorithm", "Algorithm" }, { "feedback", "Feedback" }, { "drift", "Drift" },
        { "pitchEnvAmt", "Pitch Env" }, { "pitchEnvDecay", "P.Env Time" }, { "masterGain", "Master" },
    };
    for (const auto& [id, title] : globals)
    {
        auto k = std::make_unique<Knob> (state, id, title);
        k->setAccent (UIColours::carrier);
        addAndMakeVisible (*k);
        globalKnobs.push_back (std::move (k));
    }

    // オペレーターのノブ
    for (int op = 0; op < 6; ++op)
        for (const auto& def : kOpKnobs)
        {
            auto k = std::make_unique<Knob> (state, "op" + juce::String (op + 1) + "_" + def.suffix, def.title);
            addAndMakeVisible (*k);
            opKnobs[(size_t) op].push_back (std::move (k));
        }

    keyboard.setLowestVisibleKey (36);
    addAndMakeVisible (keyboard);

    setSize (kWidth, kTopH + 6 * kRowH + kKeyboardH + kMargin * 3);
    timerCallback();
    startTimerHz (15);
}

AnalogFMEditor::~AnalogFMEditor()
{
    setLookAndFeel (nullptr);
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

    if (processor.getCurrentProgram() != shownProgram)
    {
        shownProgram = processor.getCurrentProgram();
        presetBox.setSelectedId (shownProgram + 1, juce::dontSendNotification);
    }
}

void AnalogFMEditor::updateOperatorColours()
{
    for (size_t op = 0; op < 6; ++op)
    {
        const bool isCarrier = (shownCarrierMask >> op) & 1u;
        for (auto& k : opKnobs[op])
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
    g.drawText ("AnalogFM", globalPanel.withTrimmedLeft (14).removeFromTop (40), juce::Justification::centredLeft);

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
    auto header = g.removeFromTop (32);
    header.removeFromLeft (130); // タイトル
    presetBox.setBounds (header.removeFromLeft (220).reduced (0, 3));
    header.removeFromLeft (16);
    fmModeBox.setBounds (header.removeFromLeft (140).reduced (0, 3));

    g.removeFromTop (8);
    const int gw = 86;
    for (auto& k : globalKnobs)
        k->setBounds (g.removeFromLeft (gw).withHeight (96));

    // オペレーター行
    r.removeFromTop (kMargin);
    for (size_t op = 0; op < 6; ++op)
    {
        auto row = r.removeFromTop (kRowH).withTrimmedBottom (4);
        opRowBounds[op] = row;
        row.removeFromLeft (kRowLabelW);
        const int w = row.getWidth() / (int) opKnobs[op].size();
        for (auto& k : opKnobs[op])
            k->setBounds (row.removeFromLeft (w).reduced (2, 2));
    }

    r.removeFromTop (kMargin);
    keyboard.setBounds (r.removeFromTop (kKeyboardH));
}
