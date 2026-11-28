#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "UIComponents.h"
#include "VoiceLibrary.h"
#include "FactoryVoices.h"
#include "Lang.h"

// 「名前を付けて保存」の画面（エディター全体に重ねて表示）。名前・カテゴリー・タグ・メモを入力する
class VoiceSaveDialog final : public juce::Component
{
public:
    // 保存する内容と保存先。false を返したら（保存に失敗したら）開いたままにする
    std::function<bool (const VoiceFile::Info&, const juce::File&)> onSave;
    std::function<void()> onCancel;

    VoiceSaveDialog()
    {
        styleEditor (nameEditor);
        nameEditor.onTextChange = [this] { confirmOverwrite = false; updateSaveButton(); };
        nameEditor.onReturnKey = [this] { save(); };
        nameEditor.onEscapeKey = [this] { cancel(); };
        addAndMakeVisible (nameEditor);

        bankBox.onChange = [this] { updateFolder(); };
        addAndMakeVisible (bankBox);

        categoryBox.addItem (Lang::tr ("（なし）", "(none)"), 1);
        categoryBox.addItemList (VoiceFile::categories(), 2);
        addAndMakeVisible (categoryBox);

        styleEditor (commentEditor);
        commentEditor.setMultiLine (true, true);
        commentEditor.setReturnKeyStartsNewLine (true);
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
        applyLanguage();
    }

    void applyLanguage()
    {
        using Lang::tr;
        nameEditor.setTextToShowWhenEmpty (tr ("音色名", "Voice name"), UIColours::textDim);
        commentEditor.setTextToShowWhenEmpty (tr ("メモ（任意）", "Comment (optional)"), UIColours::textDim);
        changeComboItemText (categoryBox, 1, tr ("（なし）", "(none)"));
        cancelButton.setButtonText (tr ("キャンセル", "Cancel"));
        if (bankBox.getNumItems() > 0)
        {
            changeComboItemText (bankBox, 1, looseBankText());
            if (bankBox.indexOfItemId (kOutsideId) >= 0)
                changeComboItemText (bankBox, kOutsideId, outsideText());
        }
        updateFolder();
        resized();
        repaint();
    }

    void cancel()
    {
        setVisible (false);
        if (onCancel)
            onCancel();
    }

    // 今の音色の内容で開く
    void open (const VoiceFile::Info& info, const juce::File& file)
    {
        current = info;
        currentFile = file;
        // バンク（保存先フォルダー直下のフォルダー）。今のファイルがあるバンクを選んでおく
        const auto root = VoiceFile::defaultFolder();
        bankNames.clear();
        if (root.isDirectory())
            for (const auto& dir : root.findChildFiles (juce::File::findDirectories, false))
                if (! dir.isHidden())
                    bankNames.add (dir.getFileName());
        bankNames.sortNatural();
        bankBox.clear (juce::dontSendNotification);
        bankBox.addItem (looseBankText(), 1);
        for (int i = 0; i < bankNames.size(); ++i)
            bankBox.addItem (bankNames[i], i + 2);
        const bool outside = file.existsAsFile() && ! file.isAChildOf (root);
        if (outside)
            bankBox.addItem (outsideText(), kOutsideId);
        const int bankIndex = bankNames.indexOf (VoiceLibrary::bankOf (file, root));
        bankBox.setSelectedId (outside ? kOutsideId : (file.isAChildOf (root) && bankIndex >= 0 ? bankIndex + 2 : 1),
                               juce::dontSendNotification);
        updateFolder();

        nameEditor.setText (info.name == "Init" ? juce::String() : info.name, juce::dontSendNotification);
        const int cat = VoiceFile::categories().indexOf (info.category);
        categoryBox.setSelectedId (cat >= 0 ? cat + 2 : 1, juce::dontSendNotification);
        commentEditor.setText (info.comment, juce::dontSendNotification);

        // タグの候補（候補にないタグが音色に付いていれば、それも並べる）
        auto names = VoiceFile::tagCandidates();
        for (const auto& t : info.tags)
            names.addIfNotAlreadyThere (t);
        tagButtons.clear();
        for (const auto& t : names)
        {
            auto b = std::make_unique<juce::TextButton> (VoiceFile::tagLabel (t));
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
        g.drawText (Lang::tr ("名前を付けて保存", "Save As"), box.reduced (16.0f, 0.0f).removeFromTop (40.0f), juce::Justification::centredLeft);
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
        auto field = [&] (const juce::String& title, int h)
        {
            auto row = r.removeFromTop (h);
            labels.push_back ({ row.removeFromLeft (80), title });
            r.removeFromTop (8);
            return row;
        };
        using Lang::tr;
        nameEditor.setBounds (field (tr ("名前", "Name"), 26));
        bankBox.setBounds (field (tr ("バンク", "Bank"), 26).removeFromLeft (300));
        categoryBox.setBounds (field (tr ("カテゴリー", "Category"), 26).removeFromLeft (180));

        // タグ: 折り返して並べる
        const int tagRows = juce::jmax (1, (int) std::ceil ((double) tagButtons.size() / 5.0));
        auto tags = field (tr ("タグ", "Tags"), tagRows * 28 - 4);
        const int tw = (tags.getWidth() - 4 * 4) / 5;
        for (size_t i = 0; i < tagButtons.size(); ++i)
            tagButtons[i]->setBounds (tags.getX() + (int) (i % 5) * (tw + 4), tags.getY() + (int) (i / 5) * 28, tw, 24);

        commentEditor.setBounds (field (tr ("メモ", "Comment"), 64));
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
    juce::TextButton saveButton, cancelButton;
    juce::Label warningLabel, folderLabel;
    std::vector<std::pair<juce::Rectangle<int>, juce::String>> labels;
    VoiceFile::Info current;
    juce::File currentFile, folder;
    juce::ComboBox bankBox;
    juce::StringArray bankNames;
    static constexpr int kOutsideId = 1000;

    static juce::String looseBankText() { return Lang::tr ("未分類（保存先フォルダーの直下）", "Unsorted (top of the voice folder)"); }
    static juce::String outsideText() { return Lang::tr ("開いたファイルと同じ場所", "Same place as the opened file"); }

    // 選んだバンクから保存先のフォルダーを決める。
    // 今のファイルと同じバンクなら、そのファイルのあるフォルダー（下の階層でも）に保存する
    void updateFolder()
    {
        const auto root = VoiceFile::defaultFolder();
        const int id = bankBox.getSelectedId();
        if (id == kOutsideId)
            folder = currentFile.getParentDirectory();
        else if (id >= 2 && juce::isPositiveAndBelow (id - 2, bankNames.size()))
        {
            const auto& bank = bankNames[id - 2];
            folder = currentFile.isAChildOf (root.getChildFile (bank)) ? currentFile.getParentDirectory() : root.getChildFile (bank);
        }
        else
            folder = root;
        folderLabel.setText (Lang::tr ("保存先: ", "Save to: ") + VoiceFile::displayPath (folder), juce::dontSendNotification);
        confirmOverwrite = false;
        updateSaveButton();
    }
    bool confirmOverwrite = false;

    juce::Rectangle<int> boxBounds() const
    {
        const int rows = juce::jmax (1, (int) std::ceil ((double) tagButtons.size() / 5.0));
        return getLocalBounds().withSizeKeepingCentre (620, 40 + 34 + 34 + 34 + rows * 28 + 4 + 72 + 18 + 18 + 6 + 28 + 16);
    }

    static void styleEditor (juce::TextEditor& e)
    {
        e.setColour (juce::TextEditor::backgroundColourId, UIColours::background);
        e.setColour (juce::TextEditor::textColourId, UIColours::text);
        e.setColour (juce::TextEditor::outlineColourId, UIColours::panelEdge);
        e.setFont (juce::FontOptions (14.0f));
    }

public:
    juce::File targetFile() const { return folder.getChildFile (VoiceFile::fileNameFor (nameEditor.getText())); }
    juce::String getWarningText() const { return warningLabel.getText(); }  // 確認用ツール向け
private:

    void updateSaveButton()
    {
        const bool hasName = nameEditor.getText().trim().isNotEmpty();
        const auto file = targetFile();
        const bool clash = hasName && file.existsAsFile();  // 開いているファイル自身でも確認する
        saveButton.setEnabled (hasName);
        using Lang::tr;
        saveButton.setButtonText (clash && confirmOverwrite ? tr ("上書きする", "Overwrite") : tr ("保存", "Save"));
        // Factory は更新で上書きされるので、保存先が Factory なら知らせる
        const auto factory = FactoryVoices::contains (folder)
                                 ? tr ("Factory は更新で上書きされます。別のバンクに保存してください。",
                                       "Factory is overwritten by updates. Save to another bank. ")
                                 : juce::String();
        warningLabel.setText (factory
                                  + (! clash ? juce::String()
                                             : (confirmOverwrite ? tr ("もう一度押すと上書きします: ", "Press again to overwrite: ")
                                                                 : tr ("同じ名前のファイルがあります: ", "A file with this name exists: "))
                                                   + file.getFileName()),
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
                info.tags.add (VoiceFile::tagKey (b->getButtonText()));
        info.comment = commentEditor.getText();
        if (file != currentFile)
            info.created = {};  // 別のファイルとして保存するので作成日を付け直す
        if (onSave && onSave (info, file))
            setVisible (false);
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoiceSaveDialog)
};
