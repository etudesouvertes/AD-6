#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "UIComponents.h"
#include "VoiceFile.h"

// 「名前を付けて保存」の画面（エディター全体に重ねて表示）。名前・カテゴリー・タグ・メモを入力する
class VoiceSaveDialog final : public juce::Component
{
public:
    // 保存する内容と保存先。false を返したら（保存に失敗したら）開いたままにする
    std::function<bool (const VoiceFile::Info&, const juce::File&)> onSave;
    std::function<void()> onCancel;

    VoiceSaveDialog()
    {
        auto U = [] (const char* s) { return juce::String::fromUTF8 (s); };
        styleEditor (nameEditor);
        nameEditor.setTextToShowWhenEmpty (U ("音色名"), UIColours::textDim);
        nameEditor.onTextChange = [this] { confirmOverwrite = false; updateSaveButton(); };
        nameEditor.onReturnKey = [this] { save(); };
        nameEditor.onEscapeKey = [this] { cancel(); };
        addAndMakeVisible (nameEditor);

        categoryBox.addItem (U ("（なし）"), 1);
        categoryBox.addItemList (VoiceFile::categories(), 2);
        addAndMakeVisible (categoryBox);

        styleEditor (commentEditor);
        commentEditor.setMultiLine (true, true);
        commentEditor.setReturnKeyStartsNewLine (true);
        commentEditor.setTextToShowWhenEmpty (U ("メモ（任意）"), UIColours::textDim);
        commentEditor.onEscapeKey = [this] { cancel(); };
        addAndMakeVisible (commentEditor);

        for (auto* b : { &saveButton, &cancelButton })
        {
            b->setColour (juce::TextButton::buttonColourId, UIColours::background);
            b->setColour (juce::TextButton::textColourOffId, UIColours::text);
            addAndMakeVisible (*b);
        }
        saveButton.onClick = [this] { save(); };
        cancelButton.onClick = [this] { cancel(); };

        warningLabel.setColour (juce::Label::textColourId, UIColours::modulator);
        warningLabel.setFont (juce::FontOptions (11.0f));
        addAndMakeVisible (warningLabel);
        folderLabel.setColour (juce::Label::textColourId, UIColours::textDim);
        folderLabel.setFont (juce::FontOptions (11.0f));
        addAndMakeVisible (folderLabel);
    }

    // 今の音色の内容で開く
    void open (const VoiceFile::Info& info, const juce::File& file)
    {
        current = info;
        currentFile = file;
        folder = file.getParentDirectory().isDirectory() ? file.getParentDirectory() : VoiceFile::defaultFolder();

        nameEditor.setText (info.name == "Init" ? juce::String() : info.name, juce::dontSendNotification);
        const int cat = VoiceFile::categories().indexOf (info.category);
        categoryBox.setSelectedId (cat >= 0 ? cat + 2 : 1, juce::dontSendNotification);
        commentEditor.setText (info.comment, juce::dontSendNotification);

        // タグの候補（候補にないタグが音色に付いていれば、それも並べる）
        auto names = VoiceFile::defaultTags();
        for (const auto& t : info.tags)
            names.addIfNotAlreadyThere (t);
        tagButtons.clear();
        for (const auto& t : names)
        {
            auto b = std::make_unique<juce::TextButton> (t);
            b->setClickingTogglesState (true);
            b->setToggleState (info.tags.contains (t), juce::dontSendNotification);
            b->setColour (juce::TextButton::buttonColourId, UIColours::background);
            b->setColour (juce::TextButton::buttonOnColourId, UIColours::carrier.withAlpha (0.6f));
            b->setColour (juce::TextButton::textColourOffId, UIColours::textDim);
            b->setColour (juce::TextButton::textColourOnId, UIColours::text);
            b->setWantsKeyboardFocus (false);
            addAndMakeVisible (*b);
            tagButtons.push_back (std::move (b));
        }
        folderLabel.setText (juce::String::fromUTF8 ("保存先: ") + folder.getFullPathName(), juce::dontSendNotification);
        confirmOverwrite = false;
        updateSaveButton();
        setVisible (true);
        toFront (true);
        resized();
        nameEditor.grabKeyboardFocus();
        nameEditor.selectAll();
    }

    void paint (juce::Graphics& g) override
    {
        using namespace UIColours;
        g.fillAll (juce::Colours::black.withAlpha (0.55f));
        const auto box = boxBounds().toFloat();
        g.setColour (panel);
        g.fillRoundedRectangle (box, 8.0f);
        g.setColour (panelEdge);
        g.drawRoundedRectangle (box.reduced (0.5f), 8.0f, 1.0f);

        g.setColour (text);
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText (juce::String::fromUTF8 ("名前を付けて保存"), box.reduced (16.0f, 0.0f).removeFromTop (40.0f), juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (13.0f));
        g.setColour (textDim);
        for (const auto& [r, s] : labels)
            g.drawText (s, r, juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto r = boxBounds().reduced (16, 0);
        r.removeFromTop (40);
        labels.clear();
        auto field = [&] (const char* title, int h)
        {
            auto row = r.removeFromTop (h);
            labels.push_back ({ row.removeFromLeft (80), juce::String::fromUTF8 (title) });
            r.removeFromTop (8);
            return row;
        };
        nameEditor.setBounds (field ("名前", 26));
        categoryBox.setBounds (field ("カテゴリー", 26).removeFromLeft (180));

        // タグ: 折り返して並べる
        const int tagRows = juce::jmax (1, (int) std::ceil ((double) tagButtons.size() / 5.0));
        auto tags = field ("タグ", tagRows * 28 - 4);
        const int tw = (tags.getWidth() - 4 * 4) / 5;
        for (size_t i = 0; i < tagButtons.size(); ++i)
            tagButtons[i]->setBounds (tags.getX() + (int) (i % 5) * (tw + 4), tags.getY() + (int) (i / 5) * 28, tw, 24);

        commentEditor.setBounds (field ("メモ", 64));
        folderLabel.setBounds (r.removeFromTop (18));
        warningLabel.setBounds (r.removeFromTop (18));
        r.removeFromTop (6);
        auto buttons = r.removeFromTop (28);
        cancelButton.setBounds (buttons.removeFromRight (90));
        buttons.removeFromRight (8);
        saveButton.setBounds (buttons.removeFromRight (110));
    }

private:
    juce::TextEditor nameEditor, commentEditor;
    juce::ComboBox categoryBox;
    std::vector<std::unique_ptr<juce::TextButton>> tagButtons;
    juce::TextButton saveButton { juce::String::fromUTF8 ("保存") }, cancelButton { juce::String::fromUTF8 ("キャンセル") };
    juce::Label warningLabel, folderLabel;
    std::vector<std::pair<juce::Rectangle<int>, juce::String>> labels;
    VoiceFile::Info current;
    juce::File currentFile, folder;
    bool confirmOverwrite = false;

    juce::Rectangle<int> boxBounds() const
    {
        const int rows = juce::jmax (1, (int) std::ceil ((double) tagButtons.size() / 5.0));
        return getLocalBounds().withSizeKeepingCentre (620, 40 + 34 + 34 + rows * 28 + 4 + 72 + 18 + 18 + 6 + 28 + 16);
    }

    static void styleEditor (juce::TextEditor& e)
    {
        e.setColour (juce::TextEditor::backgroundColourId, UIColours::background);
        e.setColour (juce::TextEditor::textColourId, UIColours::text);
        e.setColour (juce::TextEditor::outlineColourId, UIColours::panelEdge);
        e.setFont (juce::FontOptions (14.0f));
    }

    juce::File targetFile() const { return folder.getChildFile (VoiceFile::fileNameFor (nameEditor.getText())); }

    void updateSaveButton()
    {
        const bool hasName = nameEditor.getText().trim().isNotEmpty();
        const auto file = targetFile();
        const bool clash = hasName && file.existsAsFile();  // 開いているファイル自身でも確認する
        saveButton.setEnabled (hasName);
        saveButton.setButtonText (juce::String::fromUTF8 (clash && confirmOverwrite ? "上書きする" : "保存"));
        warningLabel.setText (! clash ? juce::String()
                                      : juce::String::fromUTF8 (confirmOverwrite ? "もう一度押すと上書きします: " : "同じ名前のファイルがあります: ")
                                            + file.getFileName(),
                              juce::dontSendNotification);
    }

    void save()
    {
        if (nameEditor.getText().trim().isEmpty())
            return;
        const auto file = targetFile();
        if (file.existsAsFile() && ! confirmOverwrite)
        {
            confirmOverwrite = true;
            updateSaveButton();
            return;
        }
        auto info = current;
        info.name = nameEditor.getText().trim();
        const int cat = categoryBox.getSelectedId() - 2;
        info.category = juce::isPositiveAndBelow (cat, VoiceFile::categories().size()) ? VoiceFile::categories()[cat] : juce::String();
        info.tags.clear();
        for (const auto& b : tagButtons)
            if (b->getToggleState())
                info.tags.add (b->getButtonText());
        info.comment = commentEditor.getText();
        if (file != currentFile)
            info.created = {};  // 別のファイルとして保存するので作成日を付け直す
        if (onSave && onSave (info, file))
            setVisible (false);
    }

    void cancel()
    {
        setVisible (false);
        if (onCancel)
            onCancel();
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoiceSaveDialog)
};
