#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "Algorithms.h"
#include "AnalogOperator.h"
#include "DX7Envelope.h"
#include "Modulation.h"
#include "ParamHelp.h"
#include "UIFont.h"

namespace UIColours
{
inline const juce::Colour background { 0xff1b1d23 };
inline const juce::Colour panel      { 0xff24272e };
inline const juce::Colour panelEdge  { 0xff33373f };
inline const juce::Colour text       { 0xffd8dade };
inline const juce::Colour textDim    { 0xff8a8f99 };
inline const juce::Colour carrier    { 0xffff7a59 }; // キャリア（音が出るオペレーター）。Radio Gaya の色
inline const juce::Colour modulator  { 0xff7ec8e3 }; // モジュレーター。Radio Gaya の話し声の色
inline const juce::Colour track      { 0xff3a3e47 };
inline const juce::Colour pitchEg    { 0xffb48ead }; // ピッチエンベロープ
// ボタンとドロップダウンリスト（Radio Gaya と同じ、JUCE の暗い配色の部品の色）
inline const juce::Colour widget     { 0xff263238 };
inline const juce::Colour widgetEdge { 0xff8e989b };
inline const juce::Colour widgetOn   { 0xff3e525c }; // 今のページ、オンの切り替えボタン
} // namespace UIColours

//==============================================================================
class DiapasonLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    DiapasonLookAndFeel()
    {
        using namespace UIColours;
        setColour (juce::Slider::textBoxTextColourId, text);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::rotarySliderFillColourId, modulator);
        setColour (juce::Label::textColourId, text);
        setColour (juce::ComboBox::backgroundColourId, widget);
        setColour (juce::ComboBox::outlineColourId, widgetEdge);
        setColour (juce::ComboBox::textColourId, text);
        setColour (juce::ComboBox::arrowColourId, text);
        setColour (juce::PopupMenu::backgroundColourId, panel);
        setColour (juce::PopupMenu::textColourId, text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, panelEdge);
        setColour (juce::TextEditor::backgroundColourId, panelEdge);
        setColour (juce::TextEditor::textColourId, text);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (3.0f);
        const auto radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();
        const auto lineW = juce::jmax (2.0f, radius * 0.18f);
        const auto arcR = radius - lineW * 0.5f;
        const auto angle = startAngle + pos * (endAngle - startAngle);

        juce::Path bg;
        bg.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
        g.setColour (UIColours::track);
        g.strokePath (bg, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // 範囲が0をまたぐ（Detuneなど）場合は中央から描く
        const auto& range = s.getRange();
        float fromAngle = startAngle;
        if (range.getStart() < 0.0 && range.getEnd() > 0.0)
            fromAngle = startAngle + (float) s.valueToProportionOfLength (0.0) * (endAngle - startAngle);

        if (std::abs (angle - fromAngle) > 0.001f)  // 長さ 0 の弧は描かない（Mac では丸い点が残る）
        {
            juce::Path arc;
            arc.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, juce::jmin (fromAngle, angle), juce::jmax (fromAngle, angle), true);
            g.setColour (s.findColour (juce::Slider::rotarySliderFillColourId));
            g.strokePath (arc, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        const auto tip = centre.getPointOnCircumference (arcR - lineW * 1.2f, angle);
        g.setColour (UIColours::text);
        g.drawLine ({ centre.getPointOnCircumference (arcR * 0.25f, angle), tip }, 2.0f);
    }

    // ボタン: 暗い地に明るい枠（Radio Gaya と同じ形）。オンのときは各ボタンの「オン」の色で塗る
    // パラメーターのスイッチ（SlideSwitch）は自分で描くので、ここは通らない
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& backgroundColour,
                               bool highlighted, bool down) override
    {
        const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        const float corner = juce::jmin (6.0f, r.getHeight() * 0.3f);
        auto fill = b.getToggleState() ? backgroundColour : UIColours::widget;
        if (down)
            fill = fill.brighter (0.15f);
        else if (highlighted)
            fill = fill.brighter (0.08f);
        const float alpha = b.isEnabled() ? 1.0f : 0.5f;
        g.setColour (fill.withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (r, corner);
        // オンのときは枠も明るく（今いるページが分かるように）
        g.setColour ((b.getToggleState() ? UIColours::text : UIColours::widgetEdge.withAlpha (0.7f)).withMultipliedAlpha (alpha));
        g.drawRoundedRectangle (r, corner, 1.0f);
    }

    // ノブの数値の欄: 角をほんの少し丸める（ほかのラベルは今まで通り）
    static constexpr float kValueBoxCorner = 3.0f;
    static bool isSliderValueBox (const juce::Component& c) { return dynamic_cast<juce::Slider*> (c.getParentComponent()) != nullptr; }

    void drawLabel (juce::Graphics& g, juce::Label& label) override
    {
        if (! isSliderValueBox (label))
        {
            LookAndFeel_V4::drawLabel (g, label);
            return;
        }
        const auto r = label.getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (label.findColour (juce::Label::backgroundColourId));
        g.fillRoundedRectangle (r, kValueBoxCorner);
        const float alpha = label.isEnabled() ? 1.0f : 0.5f;
        if (! label.isBeingEdited())
        {
            const juce::Font font (getLabelFont (label));
            g.setColour (label.findColour (juce::Label::textColourId).withMultipliedAlpha (alpha));
            g.setFont (font);
            const auto textArea = getLabelBorderSize (label).subtractedFrom (label.getLocalBounds());
            g.drawFittedText (label.getText(), textArea, label.getJustificationType(),
                              juce::jmax (1, (int) ((float) textArea.getHeight() / font.getHeight())), label.getMinimumHorizontalScale());
        }
        g.setColour (label.findColour (juce::Label::outlineColourId).withMultipliedAlpha (alpha));
        g.drawRoundedRectangle (r, kValueBoxCorner, 1.0f);
    }

    // 数値の入力中の欄も同じ角に
    void fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor& e) override
    {
        if (e.getParentComponent() == nullptr || ! isSliderValueBox (*e.getParentComponent()))
        {
            LookAndFeel_V4::fillTextEditorBackground (g, w, h, e);
            return;
        }
        g.setColour (e.findColour (juce::TextEditor::backgroundColourId));
        g.fillRoundedRectangle (juce::Rectangle<int> (w, h).toFloat().reduced (0.5f), kValueBoxCorner);
    }

    void drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& e) override
    {
        if (e.getParentComponent() == nullptr || ! isSliderValueBox (*e.getParentComponent()))
        {
            LookAndFeel_V4::drawTextEditorOutline (g, w, h, e);
            return;
        }
        if (! e.isEnabled())
            return;
        const bool focused = e.hasKeyboardFocus (true) && ! e.isReadOnly();
        g.setColour (e.findColour (focused ? juce::TextEditor::focusedOutlineColourId : juce::TextEditor::outlineColourId));
        g.drawRoundedRectangle (juce::Rectangle<int> (w, h).toFloat().reduced (0.5f), kValueBoxCorner, focused ? 1.5f : 1.0f);
    }

    // 既定は 12px。プロパティ "ownFont" を付けたラベルは setFont の大きさを使う
    juce::Font getLabelFont (juce::Label& label) override
    {
        return label.getProperties().getWithDefault ("ownFont", false) ? label.getFont() : uiFont (12.0f);
    }

    // JUCE の標準の部品の文字も、日本語の書体をそろえる（大きさは標準のまま）
    juce::Font getTextButtonFont (juce::TextButton& b, int buttonHeight) override
    {
        auto font = withJapanese (LookAndFeel_V4::getTextButtonFont (b, buttonHeight));
       #if JUCE_MAC
        if (hasJapanese (b.getButtonText()))
            font.setHeight (font.getHeight() * 0.88f);  // Mac のかなは幅が広いので、ボタンに収まる大きさに
       #endif
        return font;
    }
    juce::Font getComboBoxFont (juce::ComboBox& box) override { return withJapanese (LookAndFeel_V4::getComboBoxFont (box)); }
    juce::Font getPopupMenuFont() override { return withJapanese (LookAndFeel_V4::getPopupMenuFont()); }

   #if JUCE_MAC
    // 一覧の見出しと説明（ツールチップ）は、標準の部品が書体を直接決めているので、同じ形で描き直す
    void drawTableHeaderColumn (juce::Graphics& g, juce::TableHeaderComponent& header, const juce::String& columnName, int columnId,
                                int width, int height, bool isMouseOver, bool isMouseDown, int columnFlags) override
    {
        LookAndFeel_V4::drawTableHeaderColumn (g, header, {}, columnId, width, height, isMouseOver, isMouseDown, columnFlags);
        juce::Rectangle<int> area (width, height);
        area.reduce (4, 0);
        if ((columnFlags & (juce::TableHeaderComponent::sortedForwards | juce::TableHeaderComponent::sortedBackwards)) != 0)
            area.removeFromRight (height / 2);
        g.setColour (header.findColour (juce::TableHeaderComponent::textColourId));
        g.setFont (uiFont ((float) height * 0.5f, juce::Font::bold));
        g.drawFittedText (columnName, area, juce::Justification::centredLeft, 1);
    }

    juce::Rectangle<int> getTooltipBounds (const juce::String& tip, juce::Point<int> pos, juce::Rectangle<int> parent) override
    {
        const auto layout = tooltipLayout (tip);
        const int w = (int) (layout.getWidth() + 14.0f), h = (int) (layout.getHeight() + 6.0f);
        return juce::Rectangle<int> (pos.x > parent.getCentreX() ? pos.x - (w + 12) : pos.x + 24,
                                     pos.y > parent.getCentreY() ? pos.y - (h + 6) : pos.y + 6, w, h).constrainedWithin (parent);
    }

    void drawTooltip (juce::Graphics& g, const juce::String& tip, int width, int height) override
    {
        const auto r = juce::Rectangle<int> (width, height).toFloat();
        g.setColour (findColour (juce::TooltipWindow::backgroundColourId));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (findColour (juce::TooltipWindow::outlineColourId));
        g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
        tooltipLayout (tip).draw (g, r);
    }

private:
    juce::TextLayout tooltipLayout (const juce::String& tip)
    {
        juce::AttributedString s;
        s.setWordWrap (juce::AttributedString::byChar);
        s.setJustification (juce::Justification::centred);
        s.append (tip, uiFont (13.0f, juce::Font::bold), findColour (juce::TooltipWindow::textColourId));
        juce::TextLayout layout;
        layout.createLayoutWithBalancedLineLengths (s, 400.0f);
        return layout;
    }
   #endif
};

//==============================================================================
// 2択のスライドスイッチ（左 = 1つ目の値、右 = 2つ目の値）。クリックで切り替え、下に今の値を表示する
class SlideSwitch final : public juce::Button
{
public:
    SlideSwitch (const juce::String& leftName, const juce::String& rightName)
        : juce::Button (leftName + "/" + rightName), left (leftName), right (rightName)
    {
        setClickingTogglesState (true);
        setWantsKeyboardFocus (false);  // PCキーボードでの演奏を妨げない
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void setAccent (juce::Colour c) { accent = c; repaint(); }

    void paintButton (juce::Graphics& g, bool highlighted, bool) override
    {
        // juce::Button にも text という名前があるので色は明示する
        const auto textCol = UIColours::text, textDim = UIColours::textDim;
        const bool on = getToggleState();
        auto b = getLocalBounds().toFloat();

        constexpr float w = 30.0f, h = 15.0f;
        const auto track = juce::Rectangle<float> (w, h).withCentre ({ b.getCentreX(), b.getY() + 6.0f + h * 0.5f });
        g.setColour (on ? accent.withAlpha (highlighted ? 0.8f : 0.65f) : UIColours::track.brighter (highlighted ? 0.2f : 0.0f));
        g.fillRoundedRectangle (track, h * 0.5f);
        const float d = h - 4.0f;
        const auto thumb = juce::Rectangle<float> (d, d).withCentre ({ on ? track.getRight() - 2.0f - d * 0.5f : track.getX() + 2.0f + d * 0.5f,
                                                                       track.getCentreY() });
        g.setColour (on ? textCol : textDim.brighter (0.3f));
        g.fillEllipse (thumb);

        // 今の値（ノブの値表示と同じ位置）
        g.setColour (textCol);
        g.setFont (uiFont (12.0f));
        g.drawText (on ? right : left, b.withTop (track.getBottom() + 4.0f).withHeight (16.0f), juce::Justification::centred);
    }

private:
    juce::String left, right;
    juce::Colour accent { UIColours::modulator };
};

//==============================================================================
// 選択中の項目をもう一度選んでも onItemChosen を呼ぶコンボボックス（音色の読み込み直し用）
class ReselectComboBox final : public juce::ComboBox
{
public:
    std::function<void (int)> onItemChosen;

    void showPopup() override
    {
        if (getNumItems() == 0 || ! isEnabled())
        {
            juce::ComboBox::showPopup();  // 項目がないときの表示は標準のまま
            return;
        }
        juce::PopupMenu menu;
        const int current = getSelectedId();
        for (juce::PopupMenu::MenuItemIterator it (*getRootMenu()); it.next();)
        {
            auto item = it.getItem();
            item.isTicked = item.itemID != 0 && item.itemID == current;
            menu.addItem (item);
        }
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withItemThatMustBeVisible (current)
                                                      .withMinimumWidth (getWidth()).withMaximumNumColumns (1),
                            [safe = juce::Component::SafePointer<ReselectComboBox> (this)] (int result)
                            {
                                if (safe == nullptr)
                                    return;
                                safe->hidePopup();  // 「メニューを開いている」状態を解除（しないと次から開かない）
                                if (result == 0)
                                    return;
                                safe->setSelectedId (result, juce::dontSendNotification);
                                if (safe->onItemChosen)
                                    safe->onItemChosen (result);
                            });
    }
};

//==============================================================================
// 名前ラベル＋ノブ＋値表示。値が2つだけのパラメーターはスライドスイッチになる
// オペレーターの周波数の文字（行の左端の 3 行目と、そこにマウスを乗せたときの説明）。音と同じ式で計算する
namespace OpFreq
{
inline juce::String hzText (double hz)
{
    if (hz >= 100.0)  // juce::String (x, 0) は丸めないので整数にしてから
        return juce::String (juce::roundToInt (hz)) + " Hz";
    return juce::String (hz, hz < 10.0 ? 2 : 1) + " Hz";
}
// Ratio は「×1.41」、Fixed は「1000 Hz」
inline juce::String label (bool fixed, int coarse, int fine)
{
    return fixed ? hzText (DX7::fixedHz (coarse, fine)) : juce::String (juce::CharPointer_UTF8 ("\xc3\x97")) + juce::String (DX7::ratioOf (coarse, fine), 2);
}
// note を弾いたときの周波数（Master Tune・Detune を含む。ピッチベンド・EG・LFO は含まない）
inline double hzAt (int note, bool fixed, int coarse, int fine, int detune, double masterTune)
{
    const double tuneRatio = masterTune / 440.0;
    const double noteHz = juce::MidiMessage::getMidiNoteInHertz (note) * tuneRatio;
    const double det = std::exp2 (DX7::detuneCents (noteHz, detune) / 1200.0);
    return (fixed ? DX7::fixedHz (coarse, fine) * tuneRatio : noteHz * DX7::ratioOf (coarse, fine)) * det;
}
inline double detuneCentsAt (int note, int detune, double masterTune)
{
    return DX7::detuneCents (juce::MidiMessage::getMidiNoteInHertz (note) * masterTune / 440.0, detune);
}
} // namespace OpFreq

class Knob final : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& state, const juce::String& paramIdIn, const juce::String& title)
        : paramId (paramIdIn)
    {
        juce::StringArray names;
        auto* param = state.getParameter (paramId);
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (param); c != nullptr && c->choices.size() == 2)
            names = c->choices;
        else if (dynamic_cast<juce::AudioParameterBool*> (param) != nullptr)
            names = { "Off", "On" };

        if (names.size() == 2)
        {
            toggle = std::make_unique<SlideSwitch> (names[0], names[1]);
            buttonAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, paramId, *toggle);
            addAndMakeVisible (*toggle);
        }
        else
        {
            slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
            slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 14);
            slider.setPopupDisplayEnabled (false, false, nullptr);
            attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, paramId, slider);
            defaultTextFromValue = slider.textFromValueFunction;
            defaultValueFromText = slider.valueFromTextFunction;
            addAndMakeVisible (slider);
        }
        defaultTitle = title;

        label.setText (title, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setColour (juce::Label::textColourId, UIColours::textDim);
        label.setFont (uiFont (11.0f));
        addAndMakeVisible (label);
        updateHelp();
    }

    // マウスを重ねたときの説明（言語を切り替えたら呼び直す）
    void updateHelp()
    {
        const auto help = ParamHelp::text (paramId);
        label.setTooltip (help);
        slider.setTooltip (help);
        if (toggle != nullptr)
            toggle->setTooltip (help);
    }

    // 名前と値の表示を差し替える（Digital の Shape / FB など）。関数が空ならパラメーターの表示に戻す
    void setDisplay (const juce::String& title, std::function<juce::String (double)> toText, std::function<double (const juce::String&)> fromText)
    {
        label.setText (title.isEmpty() ? defaultTitle : title, juce::dontSendNotification);
        slider.textFromValueFunction = toText != nullptr ? std::move (toText) : defaultTextFromValue;
        slider.valueFromTextFunction = fromText != nullptr ? std::move (fromText) : defaultValueFromText;
        slider.updateText();
    }
    juce::String getTitle() const { return label.getText(); }

    void setAccent (juce::Colour c)
    {
        slider.setColour (juce::Slider::rotarySliderFillColourId, c);
        if (toggle != nullptr)
            toggle->setAccent (c);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        label.setBounds (r.removeFromTop (14));
        if (toggle != nullptr)
            toggle->setBounds (r);
        else
            slider.setBounds (r);
    }

    juce::Slider slider;
    const juce::String& getParamId() const { return paramId; }

private:
    juce::String paramId, defaultTitle;
    juce::Label label;
    std::function<juce::String (double)> defaultTextFromValue;
    std::function<double (const juce::String&)> defaultValueFromText;
    std::unique_ptr<SlideSwitch> toggle;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> buttonAttachment;
};

// コンボボックスの項目の文言を変える（選択中の項目なら表示も変える。changeItemText だけでは表示が残る）
inline void changeComboItemText (juce::ComboBox& box, int itemId, const juce::String& text)
{
    if (box.indexOfItemId (itemId) < 0)
        return;
    const bool selected = box.getSelectedId() == itemId;  // getSelectedId は表示の文字と比べるので、変える前に読む
    box.changeItemText (itemId, text);
    if (selected)
    {
        box.setSelectedId (0, juce::dontSendNotification);
        box.setSelectedId (itemId, juce::dontSendNotification);
    }
}

//==============================================================================
// 画面の言語の切り替え（JA / EN）。押した側の言語にする
class LanguageSwitch final : public juce::Component,
                             public juce::SettableTooltipClient
{
public:
    LanguageSwitch()
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setWantsKeyboardFocus (false);
        setTooltip ("Language / " + juce::String::fromUTF8 ("表示の言語"));
    }

    void paint (juce::Graphics& g) override
    {
        const bool ja = Lang::isJapanese();
        auto b = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (UIColours::panelEdge);
        g.drawRoundedRectangle (b, 4.0f, 1.0f);
        const auto left = b.withWidth (b.getWidth() * 0.5f), right = b.withTrimmedLeft (b.getWidth() * 0.5f);
        g.setColour (UIColours::widgetOn);
        g.fillRoundedRectangle ((ja ? left : right).reduced (1.5f), 3.0f);
        g.setFont (uiFont (11.0f, juce::Font::bold));
        g.setColour (ja ? UIColours::text : UIColours::textDim);
        g.drawText ("JA", left, juce::Justification::centred);
        g.setColour (ja ? UIColours::textDim : UIColours::text);
        g.drawText ("EN", right, juce::Justification::centred);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        Lang::set (e.position.x < (float) getWidth() * 0.5f ? Lang::Id::ja : Lang::Id::en);
        repaint();
    }
};

//==============================================================================
// 選択中のアルゴリズムの結線図
// オペレーターの箱をクリックすると onToggle(オペレーター番号0〜5) を呼ぶ
class AlgorithmView final : public juce::Component
{
public:
    std::function<void (int)> onToggle;

    void setAlgorithm (int index)
    {
        if (index != algorithm)
        {
            algorithm = index;
            repaint();
        }
    }

    void setEnabledMask (std::uint8_t mask)
    {
        if (mask != enabledMask)
        {
            enabledMask = mask;
            repaint();
        }
    }

    void setDigitalMask (std::uint8_t mask)
    {
        if (mask != digitalMask)
        {
            digitalMask = mask;
            repaint();
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        for (int i = 0; i < 6; ++i)
            if (rects[(size_t) i].expanded (2.0f).contains (e.position) && onToggle)
                onToggle (i);
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        bool over = false;
        for (auto& r : rects)
            over |= r.expanded (2.0f).contains (e.position);
        setMouseCursor (over ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& alg = AlgorithmTable::get()[(size_t) juce::jlimit (0, 31, algorithm)];
        auto area = getLocalBounds().toFloat().reduced (6.0f);

        g.setColour (UIColours::textDim);
        g.setFont (uiFont (11.0f));
        g.drawText ("ALG " + juce::String (algorithm + 1), area.removeFromTop (14.0f), juce::Justification::centredLeft);

        // 段（キャリア = 0、その変調元 = 1、…）を求める
        std::array<int, 6> depth {};
        for (int i = 0; i < 6; ++i) // 変調は常に番号の大きい→小さいなので、小さい順に決まる
            for (int dst = 0; dst < i; ++dst)
                if ((alg.modMask[(size_t) dst] >> i) & 1u)
                    depth[(size_t) i] = juce::jmax (depth[(size_t) i], depth[(size_t) dst] + 1);
        const int maxDepth = *std::max_element (depth.begin(), depth.end());

        // 横位置（樹形図の配置）:
        // - 変調先が1つのモジュレーターは、その変調先の「子」として上に並べる
        // - 子を持つオペレーターは、子の列の中央に置く（例: ALG 12 の 3 は 4・5・6 の中央の下）
        // - 子を持たないものは左から1列ずつ
        // - 複数を変調するモジュレーターは、変調先の列の中央の上（例: ALG 22 の 6 は 3・4・5 の中央の上）
        std::array<int, 6> numTargets {};
        for (int dst = 0; dst < 6; ++dst)
            for (int src = 0; src < 6; ++src)
                if ((alg.modMask[(size_t) dst] >> src) & 1u)
                    ++numTargets[(size_t) src];

        std::array<float, 6> col {};
        float nextLeaf = 0.0f;
        std::function<void (int)> place = [&] (int op)
        {
            float lo = 1.0e9f, hi = -1.0e9f;
            for (int src = op + 1; src < 6; ++src) // 変調は番号の大きい→小さい
                if (((alg.modMask[(size_t) op] >> src) & 1u) && numTargets[(size_t) src] == 1)
                {
                    place (src);
                    lo = juce::jmin (lo, col[(size_t) src]);
                    hi = juce::jmax (hi, col[(size_t) src]);
                }
            col[(size_t) op] = lo <= hi ? 0.5f * (lo + hi) : nextLeaf++;
        };
        for (int i = 0; i < 6; ++i)
            if ((alg.carrierMask >> i) & 1u)
                place (i);
        for (int src = 0; src < 6; ++src) // 複数を変調するもの（変調先はすべて自分より番号が小さいので配置済み）
            if (numTargets[(size_t) src] > 1)
            {
                float lo = 1.0e9f, hi = -1.0e9f;
                for (int dst = 0; dst < src; ++dst)
                    if ((alg.modMask[(size_t) dst] >> src) & 1u)
                    {
                        lo = juce::jmin (lo, col[(size_t) dst]);
                        hi = juce::jmax (hi, col[(size_t) dst]);
                    }
                col[(size_t) src] = 0.5f * (lo + hi);
            }
        const float minCol = *std::min_element (col.begin(), col.end());
        const float maxCol = *std::max_element (col.begin(), col.end()) - minCol;

        // 縦位置: 段の間隔は全アルゴリズム共通（最大4段が収まる）。図全体を上下中央に置く
        constexpr int kMaxRows = 4;
        const float box = juce::jmin (23.0f, area.getHeight() / 6.0f);
        const float busGap = box * 0.6f, fbMargin = box * 0.35f;  // 下の出力ライン / 上のフィードバックの線の余白
        const float rowH = (area.getHeight() - 2.0f - busGap - fbMargin - box) / (float) (kMaxRows - 1);
        const float contentH = fbMargin + box + (float) maxDepth * rowH + busGap;
        const float carrierY = area.getCentreY() + contentH * 0.5f - busGap - box * 0.5f;
        // 右端のフィードバックの線の分だけ左右に余白を取る
        const float colW = juce::jmin (box * 2.0f, (area.getWidth() - box * 2.2f) / juce::jmax (1.0f, maxCol));
        const float originX = area.getCentreX() - colW * maxCol * 0.5f;

        for (size_t i = 0; i < 6; ++i)
        {
            const float cx = originX + (col[i] - minCol) * colW;
            const float cy = carrierY - (float) depth[i] * rowH;
            rects[i] = juce::Rectangle<float> (box, box).withCentre ({ cx, cy });
        }

        // 結線
        g.setColour (UIColours::textDim);
        for (size_t dst = 0; dst < 6; ++dst)
            for (size_t src = 0; src < 6; ++src)
                if ((alg.modMask[dst] >> src) & 1u)
                    g.drawLine ({ rects[src].getCentreX(), rects[src].getBottom(), rects[dst].getCentreX(), rects[dst].getY() }, 1.5f);

        // 出力ライン
        const float outY = carrierY + box * 0.5f + busGap;
        float minX = 1.0e9f, maxX = -1.0e9f;
        for (size_t i = 0; i < 6; ++i)
            if ((alg.carrierMask >> i) & 1u)
            {
                g.drawLine (rects[i].getCentreX(), rects[i].getBottom(), rects[i].getCentreX(), outY, 1.5f);
                minX = juce::jmin (minX, rects[i].getCentreX());
                maxX = juce::jmax (maxX, rects[i].getCentreX());
            }
        g.drawLine (minX, outY, maxX, outY, 1.5f);

        // フィードバック（元の右側から先の上へ戻る線）
        {
            const auto& s = rects[(size_t) alg.fbSrc];
            const auto& d = rects[(size_t) alg.fbDst];
            const float rx = juce::jmax (s.getRight(), d.getRight()) + box * 0.3f;
            juce::Path p;
            p.startNewSubPath (s.getRight(), s.getCentreY() + box * 0.25f);
            p.lineTo (rx, s.getCentreY() + box * 0.25f);
            p.lineTo (rx, d.getY() - box * 0.25f);
            p.lineTo (d.getCentreX(), d.getY() - box * 0.25f);
            p.lineTo (d.getCentreX(), d.getY());
            g.setColour (UIColours::carrier.withAlpha (0.7f));
            g.strokePath (p, juce::PathStrokeType (1.5f));
        }

        // オペレーターの箱（Off は枠線だけ）
        for (size_t i = 0; i < 6; ++i)
        {
            const bool isCarrier = (alg.carrierMask >> i) & 1u;
            const bool on = (enabledMask >> i) & 1u;
            const auto colour = isCarrier ? UIColours::carrier : UIColours::modulator;
            g.setFont (uiFont (box * 0.55f, juce::Font::bold));
            if (on)
            {
                g.setColour (colour);
                g.fillRoundedRectangle (rects[i], 4.0f);
                g.setColour (UIColours::background);
            }
            else
            {
                g.setColour (UIColours::panel);
                g.fillRoundedRectangle (rects[i], 4.0f);
                g.setColour (colour.withAlpha (0.6f));
                g.drawRoundedRectangle (rects[i].reduced (0.75f), 4.0f, 1.5f);
                g.setColour (UIColours::textDim);
            }
            g.drawText (juce::String ((int) i + 1), rects[i], juce::Justification::centred);

            // デジタルのオペレーターは右上に小さく「D」
            if ((digitalMask >> i) & 1u)
            {
                g.setFont (uiFont (box * 0.32f, juce::Font::bold));
                g.drawText ("D", rects[i].withTrimmedLeft (rects[i].getWidth() * 0.55f).withTrimmedBottom (rects[i].getHeight() * 0.5f),
                            juce::Justification::centred);
            }
        }
    }

private:
    int algorithm = -1;
    std::uint8_t enabledMask = 0x3f, digitalMask = 0;
    std::array<juce::Rectangle<float>, 6> rects;  // クリック判定にも使う
};

//==============================================================================
// エンベロープ（R1〜R4 / L1〜L4）の形。実際の音と同じ DX7Envelope を動かして描く。
// 縦軸は dB（0〜-75dB。DX7のレベルとほぼ比例）、横軸は時間の平方根（短いアタックも長い減衰も見えるように）。
// 左が押鍵中（Level 3 に着くまで）、短い保持の区間をはさんで右が離鍵後。
// キーボードスケーリングの図: 鍵ごとの出力レベル（Level とスケーリングを合わせた実際の大きさ）。
//   ブレークポイントに縦線、Rate Scaling は点線（高い鍵ほど EG が速い度合い）。マウスを乗せた鍵の大きさを出す
class KeyScalingView final : public juce::Component
{
public:
    struct Settings
    {
        int level = 99, breakPoint = 39, leftDepth = 0, rightDepth = 0, leftCurve = 0, rightCurve = 0, rateScale = 0;
        bool operator== (const Settings& o) const
        {
            return level == o.level && breakPoint == o.breakPoint && leftDepth == o.leftDepth && rightDepth == o.rightDepth
                && leftCurve == o.leftCurve && rightCurve == o.rightCurve && rateScale == o.rateScale;
        }
        bool operator!= (const Settings& o) const { return ! (*this == o); }
    };
    static constexpr int kLowNote = 21, kHighNote = 108;  // A0〜C8
    static constexpr float kFloorDb = -60.0f;

    // 鍵ごとの出力レベル（dB、最大が 0）。音を出すときと同じ計算（1 目盛り 0.75 dB）
    static float levelDb (const Settings& s, int note)
    {
        const int lv = std::min (127, DX7::scaleOutLevel (s.level)
                                          + DX7::scaleLevel (note, s.breakPoint, s.leftDepth, s.rightDepth, s.leftCurve, s.rightCurve));
        if (lv <= 0)
            return kFloorDb;
        return juce::jmax (kFloorDb, (float) (lv - 127) * 0.752575f);
    }
    // Break Point の線は DX7 の表記の位置（0 = A-1、39 = C3。つまみの表示と同じ）。
    //   音を出す計算（DX7 と同じ式）では、線はこれより 4 半音低いところから折れ曲がる
    static int breakPointNote (int breakPoint) { return breakPoint + 21; }
    static juce::String noteName (int note) { return juce::MidiMessage::getMidiNoteName (note, true, true, 3); }

    KeyScalingView() { setRepaintsOnMouseActivity (true); }
    void mouseMove (const juce::MouseEvent&) override { repaint(); }

    void setSettings (const Settings& s)
    {
        if (s != settings)
        {
            settings = s;
            repaint();
        }
    }
    const Settings& getSettings() const { return settings; }
    void setAccent (juce::Colour c)
    {
        if (c != accent)
        {
            accent = c;
            repaint();
        }
    }

    juce::Rectangle<float> plotArea() const
    {
        auto area = getLocalBounds().toFloat().reduced (2.0f, 1.0f);
        area.removeFromBottom (11.0f);  // 音名
        area.removeFromTop (12.0f);     // マウスを乗せた鍵の大きさ
        return area.reduced (4.0f, 2.0f);
    }
    float xOf (float note) const
    {
        const auto r = plotArea();
        return r.getX() + (note - (float) kLowNote) / (float) (kHighNote - kLowNote) * r.getWidth();
    }
    float yOf (float db) const
    {
        const auto r = plotArea();
        return r.getY() + juce::jlimit (0.0f, 1.0f, db / kFloorDb) * r.getHeight();
    }

    void paint (juce::Graphics& g) override
    {
        const auto box = getLocalBounds().toFloat().reduced (2.0f, 1.0f);
        g.setColour (UIColours::background);
        g.fillRoundedRectangle (box, 4.0f);
        const auto r = plotArea();

        // 目盛り: −20 / −40 dB と C1〜C7
        g.setColour (UIColours::track.withAlpha (0.5f));
        for (const float db : { -20.0f, -40.0f })
            g.drawHorizontalLine ((int) std::round (yOf (db)), r.getX(), r.getRight());
        g.setFont (uiFont (9.0f));
        for (int c = 24; c <= 96; c += 12)
        {
            const float x = xOf ((float) c);
            g.setColour (UIColours::track.withAlpha (0.5f));
            g.drawVerticalLine ((int) std::round (x), r.getY(), r.getBottom());
            g.setColour (UIColours::textDim);
            g.drawText (noteName (c), juce::Rectangle<float> (x - 14.0f, r.getBottom() + 1.0f, 28.0f, 10.0f), juce::Justification::centred);
        }

        // ブレークポイント
        const int bp = breakPointNote (settings.breakPoint);
        const float xBp = xOf ((float) bp);
        g.setColour (accent.withAlpha (0.6f));
        g.drawVerticalLine ((int) std::round (xBp), r.getY(), r.getBottom());
        g.setColour (UIColours::textDim);
        g.drawText (noteName (bp), juce::Rectangle<float> (xBp + 3.0f, box.getY(), 40.0f, 12.0f), juce::Justification::centredLeft);

        // Rate Scaling（0 なら描かない）。上端 = いちばん速くなる量
        if (settings.rateScale > 0)
        {
            juce::Path rate;
            for (int n = kLowNote; n <= kHighNote; ++n)
            {
                const float y = r.getBottom() - (float) DX7::scaleRate (n, settings.rateScale) / 27.0f * r.getHeight();
                n == kLowNote ? rate.startNewSubPath (xOf ((float) n), y) : rate.lineTo (xOf ((float) n), y);
            }
            juce::Path dashed;
            const float dashes[] = { 3.0f, 3.0f };
            juce::PathStrokeType (1.0f).createDashedStroke (dashed, rate, dashes, 2);
            g.setColour (UIColours::textDim);
            g.fillPath (dashed);
        }

        // 出力レベル
        juce::Path curve;
        for (int n = kLowNote; n <= kHighNote; ++n)
        {
            const float x = xOf ((float) n), y = yOf (levelDb (settings, n));
            n == kLowNote ? curve.startNewSubPath (x, y) : curve.lineTo (x, y);
        }
        juce::Path fill (curve);
        fill.lineTo (xOf ((float) kHighNote), r.getBottom());
        fill.lineTo (xOf ((float) kLowNote), r.getBottom());
        fill.closeSubPath();
        g.setColour (accent.withAlpha (0.15f));
        g.fillPath (fill);
        g.setColour (accent);
        g.strokePath (curve, juce::PathStrokeType (1.5f));

        // マウスを乗せた鍵
        if (isMouseOverOrDragging())
        {
            const auto pos = getMouseXYRelative().toFloat();
            const int note = juce::jlimit (kLowNote, kHighNote,
                                           juce::roundToInt ((float) kLowNote + (pos.x - r.getX()) / r.getWidth() * (float) (kHighNote - kLowNote)));
            const float x = xOf ((float) note);
            g.setColour (UIColours::text.withAlpha (0.5f));
            g.drawVerticalLine ((int) std::round (x), r.getY(), r.getBottom());
            const float db = levelDb (settings, note);
            juce::String txt = noteName (note) + ": " + (db <= kFloorDb ? juce::String ("-inf") : juce::String (db, 1)) + " dB";
            if (settings.rateScale > 0)
                txt << "  Rate +" << DX7::scaleRate (note, settings.rateScale);
            g.setColour (UIColours::text);
            g.drawText (txt, juce::Rectangle<float> (box.getRight() - 150.0f, box.getY(), 146.0f, 12.0f), juce::Justification::centredRight);
        }
    }

private:
    Settings settings;
    juce::Colour accent { UIColours::modulator };
};

// LFO の揺れ（押鍵からの時間）。線は音を出すときと同じ DX7Lfo で作り、Delay の深さの変化をかける
class LfoView final : public juce::Component
{
public:
    struct Settings
    {
        int speed = 35, delay = 0, wave = 0, tempo = 0;  // tempo: LfoTempo の番号（0 = Off）
        double bpm = 120.0;
        bool sync = true, active = false;  // active: PMD か AMD があって、ホイールなどを使わなくても LFO が効いている
        bool operator== (const Settings& o) const
        {
            return speed == o.speed && delay == o.delay && wave == o.wave && tempo == o.tempo && bpm == o.bpm && sync == o.sync
                && active == o.active;
        }
        bool operator!= (const Settings& o) const { return ! (*this == o); }
    };
    static constexpr int kPoints = 2400;

    // Delay: 揺れ始め（前半の終わり）と、深さが最大になる時刻（秒）
    static std::pair<double, double> delayTimes (int delay)
    {
        const auto [r1, r2] = DX7Mod::lfoDelayRates (delay);
        const double t1 = 0.5 / r1;
        return { t1, t1 + 0.5 / r2 };
    }
    // LFO の周波数（Tempo が Off なら Speed から、そうでなければテンポから。音と同じ）
    static double hzOf (const Settings& s)
    {
        return s.tempo > 0 ? s.bpm / 60.0 / LfoTempo::beats (s.tempo) : DX7Mod::lfoHz (s.speed);
    }
    // 図に入れる時間: Delay が終わってから 2 周期ぶん、少なくとも 3 周期。0.5〜10 秒
    static double spanSeconds (const Settings& s)
    {
        const double period = 1.0 / hzOf (s);
        return juce::jlimit (0.5, 10.0, juce::jmax (delayTimes (s.delay).second + 2.0 * period, 3.0 * period));
    }
    // Delay の深さ（0〜1）。音を出すときと同じ進め方
    static double delayAmount (int delay, double t)
    {
        const auto [t1, t2] = delayTimes (delay);
        if (t <= t1)
            return 0.0;
        return t >= t2 ? 1.0 : (t - t1) / (t2 - t1);
    }
    // LFO の値（0〜1、0.5 が中央）を kPoints 個。最後の要素が span 秒
    static std::vector<float> simulate (const Settings& s, double span)
    {
        DX7Lfo lfo;
        lfo.setSampleRate ((double) kPoints / span);
        lfo.setRate (hzOf (s), s.wave, true);
        if (s.sync)
            lfo.keyDown();
        std::vector<float> v ((size_t) kPoints + 1);
        for (size_t i = 1; i < v.size(); ++i)
            v[i] = lfo.next();
        v[0] = v[1];
        return v;
    }

    void setSettings (const Settings& s)
    {
        if (s != settings || values.empty())
        {
            settings = s;
            span = spanSeconds (s);
            values = simulate (s, span);
            repaint();
        }
    }
    const Settings& getSettings() const { return settings; }
    double getSpan() const { return span; }

    juce::Rectangle<float> plotArea() const
    {
        auto area = getLocalBounds().toFloat().reduced (2.0f, 1.0f);
        area.removeFromBottom (11.0f);  // 秒
        area.removeFromTop (12.0f);     // 周波数と Delay
        return area.reduced (4.0f, 2.0f);
    }
    float xOf (double t) const
    {
        const auto r = plotArea();
        return r.getX() + (float) (t / span) * r.getWidth();
    }

    void paint (juce::Graphics& g) override
    {
        if (values.empty())
            return;
        const auto box = getLocalBounds().toFloat().reduced (2.0f, 1.0f);
        g.setColour (UIColours::background);
        g.fillRoundedRectangle (box, 4.0f);
        const auto r = plotArea();
        const float mid = r.getCentreY(), half = r.getHeight() * 0.5f;
        const float alpha = settings.active ? 1.0f : 0.4f;

        // 目盛り: 中央の線と秒
        g.setColour (UIColours::track.withAlpha (0.5f));
        g.drawHorizontalLine ((int) std::round (mid), r.getX(), r.getRight());
        double step = 0.05;
        for (const double s : { 0.05, 0.1, 0.2, 0.5, 1.0, 2.0 })
            if (span / s <= 8.0)
            {
                step = s;
                break;
            }
        g.setFont (uiFont (9.0f));
        for (int i = 1; i * step <= span + 1.0e-9; ++i)
        {
            const double t = i * step;
            const float x = xOf (t);
            g.setColour (UIColours::track.withAlpha (0.5f));
            g.drawVerticalLine ((int) std::round (x), r.getY(), r.getBottom());
            g.setColour (UIColours::textDim);
            g.drawText (juce::String (t, step < 0.1 ? 2 : (step < 1.0 ? 1 : 0)) + " s",
                        juce::Rectangle<float> (x - 18.0f, r.getBottom() + 1.0f, 36.0f, 10.0f), juce::Justification::centred);
        }

        // Delay の深さ（上下の薄い線）
        const auto [t1, t2] = delayTimes (settings.delay);
        if (t2 > 0.001)
        {
            g.setColour (UIColours::textDim.withAlpha (alpha));
            for (const float sign : { -1.0f, 1.0f })  // 上下は別々に点線にする（1 本の Path だと両端がつながる）
            {
                juce::Path env;
                env.startNewSubPath (r.getX(), mid);
                env.lineTo (xOf (juce::jmin (t1, span)), mid);
                const double tEnd = juce::jmin (t2, span);
                env.lineTo (xOf (tEnd), mid - sign * half * (float) delayAmount (settings.delay, tEnd));
                if (t2 < span)
                    env.lineTo (r.getRight(), mid - sign * half);
                juce::Path dashed;
                const float dashes[] = { 3.0f, 3.0f };
                juce::PathStrokeType (1.0f).createDashedStroke (dashed, env, dashes, 2);
                g.fillPath (dashed);
            }
        }

        // 揺れ
        juce::Path wave;
        for (size_t i = 0; i < values.size(); ++i)
        {
            const double t = span * (double) i / (double) kPoints;
            const float y = mid - ((float) values[i] - 0.5f) * 2.0f * half * (float) delayAmount (settings.delay, t);
            i == 0 ? wave.startNewSubPath (xOf (t), y) : wave.lineTo (xOf (t), y);
        }
        g.setColour (accent.withAlpha (alpha));
        g.strokePath (wave, juce::PathStrokeType (1.5f));

        // 周波数と Delay の長さ
        const double hz = hzOf (settings);
        juce::String txt = settings.tempo > 0 ? juce::String (LfoTempo::names()[(size_t) settings.tempo]) + "  " + juce::String (hz, 2) + " Hz ("
                                                    + juce::String (juce::roundToInt (settings.bpm)) + " BPM)"
                                              : juce::String (hz, hz < 1.0 ? 2 : 1) + " Hz";
        if (t2 > 0.001)
            txt << "  Delay " << juce::String (t2, 2) << " s";
        if (! settings.sync)
            txt << "  Free";
        g.setColour (UIColours::text.withAlpha (alpha));
        g.drawText (txt, juce::Rectangle<float> (box.getRight() - 300.0f, box.getY(), 296.0f, 12.0f), juce::Justification::centredRight);
    }

    void setAccent (juce::Colour c)
    {
        accent = c;
        repaint();
    }

private:
    Settings settings;
    std::vector<float> values;
    double span = 1.0;
    juce::Colour accent { UIColours::carrier };
};

// オシレーターの波形（1 周期）と第 1〜8 倍音の大きさ。AnalogOperator と同じ計算で描く
//   Analog: Shape・Drive / Digital: Shape の波形と、そのオペレーターのフィードバック（Output Level と EG L1 での大きさ）
class OscWaveView final : public juce::Component
{
public:
    struct Settings
    {
        float shape = 0.0f, drive = 0.0f;
        bool digital = false;
        int level = 99, l1 = 99;  // Digital のフィードバックの強さ（出力の大きさで効き方が変わる）
        bool operator== (const Settings& o) const
        {
            return shape == o.shape && drive == o.drive && digital == o.digital && level == o.level && l1 == o.l1;
        }
        bool operator!= (const Settings& o) const { return ! (*this == o); }
    };
    static constexpr int kSamples = 256, kHarmonics = 8;
    static constexpr float kFloorDb = -60.0f;

    // 位相 p での値（フィードバックなし）
    static float valueAt (const Settings& s, double p)
    {
        return s.digital ? AnalogOperator::digitalWaveAt (p, s.shape) : AnalogOperator::waveAt (p, s.shape, s.drive);
    }

    // Digital のフィードバックをかけたときの出力の大きさ（Output Level と EG L1。キースケーリング・ベロシティは入れない）
    static double digitalAmp (const Settings& s)
    {
        const int outLevel = DX7::scaleOutLevel (s.level) << 5;
        const int actual = ((DX7::scaleOutLevel (s.l1) >> 1) << 6) + outLevel - 4256;
        return std::exp2 ((std::max (16, actual) - 3840.0) / 256.0);
    }

    // 1 周期を kSamples 点で。Digital のフィードバックは、1 周期 kSamples サンプルとして数周期回して落ち着いた形
    static std::array<float, kSamples> cycle (const Settings& s)
    {
        std::array<float, kSamples> out {};
        if (! (s.digital && s.drive > 0.0f))
        {
            for (int i = 0; i < kSamples; ++i)
                out[(size_t) i] = valueAt (s, (double) i / kSamples);
            return out;
        }
        const double amp = digitalAmp (s), fbIdx = DX7::selfFeedbackIndex (s.drive);
        float h0 = 0.0f, h1 = 0.0f;
        for (int c = 0; c < 8; ++c)
            for (int i = 0; i < kSamples; ++i)
            {
                double p = (double) i / kSamples + 0.5 * (h0 + h1) * fbIdx / juce::MathConstants<double>::twoPi;
                p -= std::floor (p);
                const float y = (float) (AnalogOperator::digitalWaveAt (p, s.shape) * amp);
                h1 = h0;
                h0 = y;
                out[(size_t) i] = (float) (y / amp);
            }
        return out;
    }

    // 第 n 倍音の大きさ（基音との比、dB）。1 周期を kSamples 点で DFT
    static std::array<float, kHarmonics> harmonicsDb (const Settings& s)
    {
        const auto wave = cycle (s);
        std::array<double, kHarmonics> mag {};
        for (int h = 1; h <= kHarmonics; ++h)
        {
            double re = 0.0, im = 0.0;
            for (int i = 0; i < kSamples; ++i)
            {
                const double p = (double) i / kSamples, v = wave[(size_t) i];
                re += v * std::cos (juce::MathConstants<double>::twoPi * h * p);
                im += v * std::sin (juce::MathConstants<double>::twoPi * h * p);
            }
            mag[(size_t) h - 1] = std::sqrt (re * re + im * im);
        }
        std::array<float, kHarmonics> db {};
        for (size_t i = 0; i < db.size(); ++i)
            db[i] = mag[0] > 0.0 ? juce::jmax (kFloorDb, (float) juce::Decibels::gainToDecibels (mag[i] / mag[0], -200.0)) : kFloorDb;
        return db;
    }

    void setSettings (const Settings& s)
    {
        if (s != settings || ! ready)
        {
            settings = s;
            shown = cycle (s);
            harmonics = harmonicsDb (s);
            ready = true;
            repaint();
        }
    }
    const Settings& getSettings() const { return settings; }
    void setAccent (juce::Colour c)
    {
        if (c != accent)
        {
            accent = c;
            repaint();
        }
    }

    juce::Rectangle<float> waveArea() const
    {
        auto r = getLocalBounds().toFloat().reduced (2.0f, 1.0f).reduced (5.0f, 3.0f);
        r.removeFromBottom (16.0f);  // 倍音
        return r;
    }

    void paint (juce::Graphics& g) override
    {
        const auto box = getLocalBounds().toFloat().reduced (2.0f, 1.0f);
        g.setColour (UIColours::background);
        g.fillRoundedRectangle (box, 4.0f);
        const float alpha = 1.0f;

        // 波形（Digital の波形は実効値をそろえてあるので、山が 1 を超えることがある → 一番高い山に合わせる）
        float peak = 1.0f;
        for (float v : shown)
            peak = std::max (peak, std::abs (v));
        const auto w = waveArea();
        g.setColour (UIColours::track.withAlpha (0.5f));
        g.drawHorizontalLine ((int) std::round (w.getCentreY()), w.getX(), w.getRight());
        juce::Path wave;
        for (int i = 0; i <= kSamples; ++i)
        {
            const float x = w.getX() + w.getWidth() * (float) i / kSamples;
            const float y = w.getCentreY() - shown[(size_t) (i % kSamples)] / peak * w.getHeight() * 0.5f;
            i == 0 ? wave.startNewSubPath (x, y) : wave.lineTo (x, y);
        }
        g.setColour (accent.withAlpha (alpha));
        g.strokePath (wave, juce::PathStrokeType (1.5f));

        // 倍音（下の帯、上端 = 基音と同じ大きさ、下端 = −60 dB）
        auto bars = box.reduced (5.0f, 3.0f).removeFromBottom (13.0f);
        const float bw = bars.getWidth() / kHarmonics;
        for (size_t i = 0; i < harmonics.size(); ++i)
        {
            const float h = (harmonics[i] - kFloorDb) / -kFloorDb * bars.getHeight();
            const auto bar = juce::Rectangle<float> (bars.getX() + bw * (float) i + 1.0f, bars.getBottom() - h, bw - 2.0f, h);
            g.setColour (UIColours::track.withAlpha (0.5f));
            g.fillRect (bar.withY (bars.getY()).withHeight (bars.getHeight()));
            g.setColour (accent.withAlpha (alpha * (i == 0 ? 1.0f : 0.8f)));
            g.fillRect (bar);
        }

        if (settings.digital)
        {
            g.setColour (UIColours::textDim);
            g.setFont (uiFont (9.0f));
            g.drawText ("Digital", box.reduced (5.0f, 2.0f).removeFromTop (11.0f), juce::Justification::topRight);
        }
    }

private:
    Settings settings;
    std::array<float, kSamples> shown {};  // 描く 1 周期
    std::array<float, kHarmonics> harmonics {};
    bool ready = false;
    juce::Colour accent { UIColours::modulator };
};

// ベロシティと音量の関係（オペレーターごとの Vel 0〜7）。音と同じ DX7::scaleVelocity で描き、直前に弾いたベロシティに縦線
class VelocityView final : public juce::Component
{
public:
    struct Settings
    {
        int sens = 0, lastVelocity = -1;
        bool operator== (const Settings& o) const { return sens == o.sens && lastVelocity == o.lastVelocity; }
        bool operator!= (const Settings& o) const { return ! (*this == o); }
    };
    static constexpr float kTopDb = 6.0f, kFloorDb = -60.0f;

    // ベロシティ v での音量の差（dB）。1 レベル = 0.75 dB、加算値はレベルの 32 倍の単位
    static float levelDb (int sens, int velocity)
    {
        return (float) DX7::scaleVelocity (velocity, sens) / 32.0f * 0.752575f;
    }

    VelocityView() { setRepaintsOnMouseActivity (true); }
    void mouseMove (const juce::MouseEvent&) override { repaint(); }

    void setSettings (const Settings& s)
    {
        if (s != settings)
        {
            settings = s;
            repaint();
        }
    }
    const Settings& getSettings() const { return settings; }
    void setAccent (juce::Colour c)
    {
        if (c != accent)
        {
            accent = c;
            repaint();
        }
    }

    juce::Rectangle<float> plotArea() const
    {
        auto area = getLocalBounds().toFloat().reduced (2.0f, 1.0f);
        area.removeFromTop (12.0f);  // 値
        return area.reduced (4.0f, 3.0f);
    }
    float xOf (float v) const
    {
        const auto r = plotArea();
        return r.getX() + v / 127.0f * r.getWidth();
    }
    float yOf (float db) const
    {
        const auto r = plotArea();
        return r.getY() + juce::jlimit (0.0f, 1.0f, (kTopDb - db) / (kTopDb - kFloorDb)) * r.getHeight();
    }

    void paint (juce::Graphics& g) override
    {
        const auto box = getLocalBounds().toFloat().reduced (2.0f, 1.0f);
        g.setColour (UIColours::background);
        g.fillRoundedRectangle (box, 4.0f);
        const auto r = plotArea();
        const float alpha = settings.sens > 0 ? 1.0f : 0.4f;

        // 目盛り: 0 dB（濃く）と −20 / −40 dB
        g.setColour (UIColours::track.withAlpha (0.5f));
        for (const float db : { -20.0f, -40.0f })
            g.drawHorizontalLine ((int) std::round (yOf (db)), r.getX(), r.getRight());
        g.setColour (UIColours::track);
        g.drawHorizontalLine ((int) std::round (yOf (0.0f)), r.getX(), r.getRight());

        // 直前に弾いたベロシティ
        if (settings.lastVelocity >= 0)
        {
            g.setColour (UIColours::text.withAlpha (0.35f));
            g.drawVerticalLine ((int) std::round (xOf ((float) settings.lastVelocity)), r.getY(), r.getBottom());
        }

        juce::Path curve;
        for (int v = 0; v <= 127; ++v)
        {
            const float x = xOf ((float) v), y = yOf (levelDb (settings.sens, v));
            v == 0 ? curve.startNewSubPath (x, y) : curve.lineTo (x, y);
        }
        g.setColour (accent.withAlpha (alpha));
        g.strokePath (curve, juce::PathStrokeType (1.5f));

        // 値: マウスの位置、なければ直前のベロシティ
        int v = settings.lastVelocity;
        if (isMouseOverOrDragging())
            v = juce::jlimit (0, 127, juce::roundToInt ((getMouseXYRelative().toFloat().x - r.getX()) / r.getWidth() * 127.0f));
        if (v >= 0)
        {
            if (isMouseOverOrDragging())
            {
                g.setColour (UIColours::text.withAlpha (0.5f));
                g.drawVerticalLine ((int) std::round (xOf ((float) v)), r.getY(), r.getBottom());
            }
            const float db = levelDb (settings.sens, v);
            g.setColour (UIColours::textDim);
            g.setFont (uiFont (9.0f));
            g.drawText ("v" + juce::String (v) + ": " + (db > 0.0f ? "+" : "") + juce::String (db, 1) + " dB",
                        box.reduced (4.0f, 0.0f).removeFromTop (12.0f), juce::Justification::centredLeft);
        }
    }

private:
    Settings settings;
    juce::Colour accent { UIColours::modulator };
};

class EnvelopeView final : public juce::Component,
                           public juce::SettableTooltipClient
{
public:
    std::function<void()> onClick;  // クリックで拡大パネルを開く

    EnvelopeView() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }

    void mouseDown (const juce::MouseEvent&) override
    {
        if (onClick)
            onClick();
    }

    void setEnvelope (const std::array<int, 4>& r, const std::array<int, 4>& l)
    {
        if (r == rates && l == levels && ! onPts.empty())
            return;
        rates = r;
        levels = l;
        simulate();
        repaint();
    }

    void setAccent (juce::Colour c)
    {
        if (c != accent)
        {
            accent = c;
            repaint();
        }
    }

    // ピッチ EG の形にする（Level 50 = 元の音程を中央に、上下に振れる。縦の幅は拡大パネルと同じ ±4 オクターブ）
    void setPitch (bool isPitch)
    {
        pitch = isPitch;
        onPts.clear();
    }

    void paint (juce::Graphics& g) override
    {
        if (onPts.empty())
            return;
        auto area = getLocalBounds().toFloat().reduced (2.0f, 1.0f);
        g.setColour (UIColours::background);
        g.fillRoundedRectangle (area, 4.0f);

        auto labels = area.removeFromTop (12.0f);
        auto r = area.reduced (4.0f, 3.0f);

        constexpr float holdW = 10.0f;
        const double total = std::max (1.0, std::sqrt (onTime) + std::sqrt (offTime)); // 最低でも1秒相当の幅
        const double scale = (r.getWidth() - holdW) / total;
        const float xHold = r.getX() + (float) (std::sqrt (onTime) * scale);
        const float xOff = xHold + holdW;
        auto y = [&] (float v)
        {
            const float norm = pitch ? (v + kPitchRangeOct) / (2.0f * kPitchRangeOct) : (v - kFloorDb) / -kFloorDb;
            return r.getBottom() - juce::jlimit (0.0f, 1.0f, norm) * r.getHeight();
        };
        const float base = pitch ? y (0.0f) : r.getBottom();  // 塗りの基準（ピッチは元の音程の線）

        juce::Path curve;
        curve.startNewSubPath (r.getX(), y (onPts.front().y));
        for (const auto& p : onPts)
            curve.lineTo (r.getX() + (float) (std::sqrt (p.t) * scale), y (p.y));
        for (const auto& p : offPts)
            curve.lineTo (xOff + (float) (std::sqrt (p.t) * scale), y (p.y));
        const float xEnd = xOff + (float) (std::sqrt (offTime) * scale);

        if (pitch)
        {
            g.setColour (UIColours::track);
            g.drawHorizontalLine ((int) std::round (base), r.getX(), r.getRight());
        }
        juce::Path fill (curve);
        fill.lineTo (xEnd, base);
        fill.lineTo (r.getX(), base);
        fill.closeSubPath();
        g.setColour (accent.withAlpha (0.15f));
        g.fillPath (fill);

        // 離鍵の位置
        g.setColour (UIColours::track);
        g.drawVerticalLine ((int) std::round (xOff), r.getY(), r.getBottom());

        g.setColour (accent);
        g.strokePath (curve, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // 押鍵中・離鍵後の長さ
        g.setColour (UIColours::textDim);
        g.setFont (uiFont (9.0f));
        g.drawText (formatTime (onTime, onCapped), labels.withRight (xOff).withTrimmedLeft (4.0f), juce::Justification::centredLeft);
        g.drawText (formatTime (offTime, offCapped), labels.withLeft (xOff + 2.0f).withTrimmedRight (2.0f), juce::Justification::centredLeft);
    }

private:
    static constexpr float kFloorDb = -75.0f, kPitchRangeOct = 4.0f;
    static constexpr double kSimRate = 1000.0, kMaxSeconds = 30.0;
    struct Point { double t; float y; };  // y = dB（音量）か オクターブ（ピッチ）

    static juce::String formatTime (double sec, bool capped)
    {
        if (capped)
            return ">" + juce::String ((int) kMaxSeconds) + "s";
        return sec < 1.0 ? juce::String (juce::roundToInt (sec * 1000.0)) + "ms" : juce::String (sec, 1) + "s";
    }

    static float toDb (float amp) { return amp > 0.0f ? juce::jmax (kFloorDb, 20.0f * std::log10 (amp)) : kFloorDb; }

    // 区間を進め、形が変わるところだけ点を残す。経過秒数を返す
    template <typename Env, typename ToY>
    static double run (Env& env, ToY toY, float step, std::vector<Point>& pts, bool untilHold, bool& capped)
    {
        const int maxSteps = (int) (kMaxSeconds * kSimRate);
        int n = 0, lastStage = env.getStage();
        float lastY = pts.back().y;
        auto running = [&] { return untilHold ? env.getStage() < 3 : env.getStage() < 4; };
        while (running() && n < maxSteps)
        {
            const float y = toY (env.next());
            ++n;
            if (std::abs (y - lastY) > step || env.getStage() != lastStage || ! running())
            {
                pts.push_back ({ n / kSimRate, y });
                lastY = y;
                lastStage = env.getStage();
            }
        }
        capped = running();
        if (capped)
            pts.push_back ({ n / kSimRate, lastY });
        return n / kSimRate;
    }

    template <typename Env, typename ToY>
    void simulateWith (Env& env, ToY toY, float step, float startY)
    {
        onPts.assign (1, { 0.0, startY });
        env.noteOn();
        onTime = run (env, toY, step, onPts, true, onCapped);
        offPts.assign (1, { 0.0, onPts.back().y });
        env.noteOff();
        offTime = run (env, toY, step, offPts, false, offCapped);
    }

    void simulate()
    {
        if (pitch)
        {
            // 拡大パネルのピッチ EG と同じ計算
            DX7PitchEnvelope env;
            env.setSampleRate (kSimRate);
            env.setParameters (rates, levels);
            simulateWith (env, [] (double oct) { return (float) oct; }, 0.005f, (float) DX7PitchEnvelope::levelToOctaves (levels[3]));
        }
        else
        {
            DX7Envelope env;
            env.setSampleRate (kSimRate);
            env.setParameters (rates, levels, 127 << 5, 0); // 出力レベル99（Level 99 = 0dB）
            simulateWith (env, [] (float amp) { return toDb (amp); }, 0.25f, kFloorDb);
        }
    }

    std::array<int, 4> rates {}, levels {};
    std::vector<Point> onPts, offPts;
    double onTime = 0.0, offTime = 0.0;
    bool onCapped = false, offCapped = false, pitch = false;
    juce::Colour accent { UIColours::modulator };
};
