#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "UIComponents.h"
#include "SysexBank.h"
#include "VoiceLibrary.h"
#include "LibraryOrganizer.h"

// .syx の取り込み（Library ページに重ねる）。選んだ音色を 1 音色 1 ファイルの .hfm にしてバンクへ入れる。
// タグ = .syx のファイル名（元のバンク名）。カテゴリーは空（整理画面でまとめて設定する）
class SyxImportDialog final : public juce::Component
{
public:
    // .hfm を書く（今の音には触れない）
    std::function<bool (const DX7Sysex::Voice&, bool digital, const VoiceFile::Info&, const juce::File&)> writeVoice;
    std::function<void (const juce::File&)> onFileOverwritten;  // 上書きしたファイル（今の音色のつながりを外す用）
    std::function<void (const juce::String& bank, int count, int failed)> onDone;

    SyxImportDialog()
    {
        setOpaque (true);
        bankBox.onChange = [this] { nameEditor.setVisible (bankBox.getSelectedId() == kNewBankId); };
        addAndMakeVisible (bankBox);
        nameEditor.setColour (juce::TextEditor::backgroundColourId, UIColours::background);
        nameEditor.setColour (juce::TextEditor::textColourId, UIColours::text);
        nameEditor.setColour (juce::TextEditor::outlineColourId, UIColours::panelEdge);
        nameEditor.setFont (juce::FontOptions (13.0f));
        nameEditor.onReturnKey = [this] { unfocusAllComponents(); };
        addChildComponent (nameEditor);
        oscBox.addItem ("As Analog", 1);
        oscBox.addItem ("As Digital", 2);
        addAndMakeVisible (oscBox);
        for (auto* b : { &allButton, &noneButton, &importButton, &cancelButton })
        {
            b->setColour (juce::TextButton::buttonColourId, UIColours::background);
            b->setColour (juce::TextButton::textColourOffId, UIColours::text);
            b->setWantsKeyboardFocus (false);
            addAndMakeVisible (*b);
        }
        allButton.onClick = [this] { setAll (true); };
        noneButton.onClick = [this] { setAll (false); };
        importButton.onClick = [this] { startImport(); };
        cancelButton.onClick = [this] { cancel(); };
        addChildComponent (prompt);
        applyLanguage();
    }

    void applyLanguage()
    {
        using Lang::tr;
        nameEditor.setTextToShowWhenEmpty (tr ("新しいバンクの名前", "Name of the new bank"), UIColours::textDim);
        allButton.setButtonText (tr ("全部選ぶ", "Select All"));
        noneButton.setButtonText (tr ("全部外す", "Select None"));
        importButton.setButtonText (tr ("取り込む", "Import"));
        cancelButton.setButtonText (tr ("キャンセル", "Cancel"));
        if (bankBox.getNumItems() > 0)
        {
            changeComboItemText (bankBox, kNewBankId, tr ("新しいバンク", "New bank"));
            changeComboItemText (bankBox, kLooseId, tr ("未分類", "Unsorted"));
        }
        resized();
        repaint();
    }

    // .syx を読んで開く。読めなければ false
    bool open (const juce::File& syx, bool digital, juce::String& error)
    {
        juce::MemoryBlock mb;
        if (! syx.loadFileAsData (mb))
        {
            error = Lang::tr ("読み込めませんでした: ", "Could not read: ") + syx.getFullPathName();
            return false;
        }
        auto result = DX7Sysex::parse (mb);
        if (result.error.isNotEmpty() || result.voices.empty())
        {
            error = syx.getFileName() + ": " + (result.error.isNotEmpty() ? result.error : Lang::tr ("音色がありません", "No voices found"));
            return false;
        }
        voices = std::move (result.voices);
        sourceName = syx.getFileNameWithoutExtension().trim();
        checksumOk = result.checksumOk;

        voiceButtons.clear();
        for (size_t i = 0; i < voices.size(); ++i)
        {
            auto b = std::make_unique<juce::TextButton> (juce::String ((int) i + 1).paddedLeft ('0', 2) + "  " + nameOf (i));
            b->setClickingTogglesState (true);
            b->setToggleState (true, juce::dontSendNotification);
            b->setWantsKeyboardFocus (false);
            b->setColour (juce::TextButton::buttonColourId, UIColours::background);
            b->setColour (juce::TextButton::buttonOnColourId, UIColours::carrier.withAlpha (0.45f));
            b->setColour (juce::TextButton::textColourOffId, UIColours::textDim);
            b->setColour (juce::TextButton::textColourOnId, UIColours::text);
            b->onClick = [this] { updateImportButton(); };
            addAndMakeVisible (*b);
            voiceButtons.push_back (std::move (b));
        }

        // 取り込み先: 最初は .syx のファイル名のバンク（既にあればそのバンク）
        const auto banks = VoiceLibrary::scan (VoiceFile::defaultFolder()).banks;
        bankNames = banks;
        bankBox.clear (juce::dontSendNotification);
        bankBox.addItem (Lang::tr ("新しいバンク", "New bank"), kNewBankId);
        bankBox.addItem (Lang::tr ("未分類", "Unsorted"), kLooseId);
        for (int i = 0; i < banks.size(); ++i)
            bankBox.addItem (banks[i], kFirstBankId + i);
        nameEditor.setText (juce::File::createLegalFileName (sourceName), juce::dontSendNotification);
        if (const int idx = banks.indexOf (sourceName); idx >= 0)
            bankBox.setSelectedId (kFirstBankId + idx, juce::dontSendNotification);
        else
            bankBox.setSelectedId (kNewBankId, juce::dontSendNotification);
        nameEditor.setVisible (bankBox.getSelectedId() == kNewBankId);
        oscBox.setSelectedId (digital ? 2 : 1, juce::dontSendNotification);

        prompt.setVisible (false);
        setVisible (true);
        toFront (false);
        updateImportButton();
        resized();
        repaint();
        return true;
    }

    void cancel()
    {
        prompt.setVisible (false);
        setVisible (false);
    }

    // 操作（テストからも使う）
    void setAll (bool on)
    {
        for (auto& b : voiceButtons)
            b->setToggleState (on, juce::dontSendNotification);
        updateImportButton();
    }
    void setChecked (int index, bool on)
    {
        if (juce::isPositiveAndBelow (index, (int) voiceButtons.size()))
            voiceButtons[(size_t) index]->setToggleState (on, juce::dontSendNotification);
        updateImportButton();
    }
    void setNewBank (const juce::String& name)
    {
        bankBox.setSelectedId (kNewBankId, juce::dontSendNotification);
        nameEditor.setText (name, juce::dontSendNotification);
        nameEditor.setVisible (true);
    }
    void setBank (const juce::String& bank)  // 空文字 = 未分類
    {
        const int idx = bankNames.indexOf (bank);
        bankBox.setSelectedId (bank.isEmpty() ? kLooseId : (idx >= 0 ? kFirstBankId + idx : kNewBankId), juce::dontSendNotification);
        nameEditor.setVisible (bankBox.getSelectedId() == kNewBankId);
    }
    void setDigital (bool digital) { oscBox.setSelectedId (digital ? 2 : 1, juce::dontSendNotification); }
    LibraryOrganizer::Prompt& getPrompt() { return prompt; }
    juce::String getSourceName() const { return sourceName; }

    void startImport()
    {
        juce::String bank;
        if (! destinationBank (bank))
            return;
        const auto dir = VoiceLibrary::bankFolder (bank);
        // 取り込み先に既にある同じ名前（.syx の中での重なりは数えない。そちらは常に番号を付ける）
        juce::StringArray targets;
        int collisions = 0;
        for (auto i : checkedIndices())
        {
            const auto fileName = VoiceFile::fileNameFor (nameOf ((size_t) i));
            if (targets.contains (fileName, true))
                continue;
            targets.add (fileName);
            if (dir.getChildFile (fileName).exists())
                ++collisions;
        }
        if (collisions == 0)
        {
            runImport (bank, true);
            return;
        }
        prompt.open (Lang::isJapanese() ? juce::String::fromUTF8 ("取り込み先のバンクに同じ名前の音色が ") + juce::String (collisions) + juce::String::fromUTF8 (" 個あります")
                                        : juce::String (collisions) + " voice(s) with the same name already in the destination bank",
                     { Lang::tr ("番号を付ける", "Add Number"), Lang::tr ("上書きする", "Overwrite"), Lang::tr ("やめる", "Cancel") },
                     [this, bank] (int i, const juce::String&)
                     {
                         if (i == 0)
                             runImport (bank, true);
                         else if (i == 1)
                             runImport (bank, false);
                     });
    }

    void paint (juce::Graphics& g) override
    {
        using namespace UIColours;
        g.fillAll (background);
        g.setColour (panel);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
        g.setColour (text);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (Lang::tr ("取り込み: ", "Import: ") + sourceName + ".syx", titleBounds, juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (11.0f));
        g.setColour (textDim);
        g.drawText (juce::String (checkedIndices().size()) + " / " + juce::String ((int) voices.size()) + Lang::tr (" 音色", " voices")
                        + (checksumOk ? juce::String() : Lang::tr ("（チェックサム不一致: データが壊れている可能性があります）",
                                                                   "  (checksum mismatch: the data may be damaged)")),
                    titleBounds, juce::Justification::centredRight);
        g.setFont (juce::FontOptions (12.0f));
        for (const auto& [r, s] : labels)
            g.drawText (s, r, juce::Justification::centredLeft);
        g.setColour (textDim);
        g.setFont (juce::FontOptions (11.0f));
        g.drawFittedText (Lang::isJapanese() ? juce::String::fromUTF8 ("タグに「") + sourceName + juce::String::fromUTF8 ("」を付けます。カテゴリーは空のままです（整理画面でまとめて設定できます）")
                                             : "Voices get the tag \"" + sourceName + "\". Category is left empty (you can set it in bulk in the organizer)",
                          noteBounds, juce::Justification::topLeft, 3, 1.0f);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (12, 8);
        titleBounds = r.removeFromTop (24).withTrimmedRight (330);
        auto side = r.removeFromRight (300);
        r.removeFromRight (16);
        r.removeFromTop (4);
        // 音色: 4 列 × 8 行
        const int cols = 4, rows = juce::jmax (1, ((int) voiceButtons.size() + cols - 1) / cols);
        const int w = (r.getWidth() - (cols - 1) * 4) / cols, h = juce::jmin (26, r.getHeight() / rows);
        for (size_t i = 0; i < voiceButtons.size(); ++i)
            voiceButtons[i]->setBounds (r.getX() + (int) (i / (size_t) rows) * (w + 4), r.getY() + (int) (i % (size_t) rows) * h, w, h - 3);

        labels.clear();
        auto row = [&] (const juce::String& label, int height = 26)
        {
            auto rr = side.removeFromTop (height);
            labels.push_back ({ rr.removeFromLeft (80), label });
            side.removeFromTop (6);
            return rr;
        };
        side.removeFromTop (4);
        using Lang::tr;
        bankBox.setBounds (row (tr ("取り込み先", "Destination")));
        nameEditor.setBounds (row ({}));
        oscBox.setBounds (row (tr ("オシレーター", "Oscillator")));
        auto sel = row (tr ("選択", "Select"));
        allButton.setBounds (sel.removeFromLeft (sel.getWidth() / 2 - 2));
        sel.removeFromLeft (4);
        noneButton.setBounds (sel);
        auto buttons = side.removeFromBottom (28);
        cancelButton.setBounds (buttons.removeFromRight (100));
        buttons.removeFromRight (8);
        importButton.setBounds (buttons.removeFromRight (120));
        side.removeFromBottom (8);
        noteBounds = side.removeFromBottom (48);

        prompt.setBounds (getLocalBounds());
    }

    void mouseDown (const juce::MouseEvent&) override {}

private:
    static constexpr int kNewBankId = 1, kLooseId = 2, kFirstBankId = 3;
    std::vector<DX7Sysex::Voice> voices;
    juce::String sourceName;
    bool checksumOk = true;
    juce::StringArray bankNames;
    std::vector<std::unique_ptr<juce::TextButton>> voiceButtons;
    juce::ComboBox bankBox, oscBox;
    juce::TextEditor nameEditor;
    juce::TextButton allButton, noneButton, importButton, cancelButton;  // 文言は applyLanguage
    LibraryOrganizer::Prompt prompt;
    juce::Rectangle<int> titleBounds, noteBounds;
    std::vector<std::pair<juce::Rectangle<int>, juce::String>> labels;

    juce::String nameOf (size_t i) const
    {
        const auto n = DX7Sysex::voiceName (voices[i]).trim();
        return n.isEmpty() ? juce::String ("Untitled") : n;
    }

    juce::Array<int> checkedIndices() const
    {
        juce::Array<int> idx;
        for (size_t i = 0; i < voiceButtons.size(); ++i)
            if (voiceButtons[i]->getToggleState())
                idx.add ((int) i);
        return idx;
    }

    void updateImportButton()
    {
        importButton.setEnabled (! checkedIndices().isEmpty());
        repaint();
    }

    bool destinationBank (juce::String& bank)
    {
        const int id = bankBox.getSelectedId();
        if (id == kLooseId)
            bank = {};
        else if (id >= kFirstBankId)
            bank = bankNames[id - kFirstBankId];
        else
        {
            bank = nameEditor.getText().trim();
            if (! VoiceLibrary::isLegalBankName (bank))
            {
                prompt.open (Lang::tr ("バンクの名前に使えない文字があります: ", "The bank name contains characters that cannot be used: ") + bank, { "OK", {}, {} }, nullptr);
                return false;
            }
        }
        return true;
    }

    void runImport (const juce::String& bank, bool number)
    {
        const auto dir = VoiceLibrary::bankFolder (bank);
        const bool digital = oscBox.getSelectedId() == 2;
        juce::Array<juce::File> written;
        int failed = 0;
        for (auto i : checkedIndices())
        {
            VoiceFile::Info info;
            info.name = nameOf ((size_t) i);
            info.tags.add (sourceName);
            info.sourceBank = sourceName;
            info.sourceVoice = i + 1;
            auto target = dir.getChildFile (VoiceFile::fileNameFor (info.name));
            // 今回書いたファイルと重なる（.syx の中で同じ名前）か、番号を付ける指定で既にあるなら番号を付ける
            if (written.contains (target) || (number && target.exists()))
            {
                juce::String newName;
                target = VoiceLibrary::numberedTarget (dir, info.name, newName);
                info.name = newName;
            }
            const bool overwrote = target.exists();
            if (writeVoice && writeVoice (voices[(size_t) i], digital, info, target))
            {
                written.add (target);
                if (overwrote && onFileOverwritten)
                    onFileOverwritten (target);
            }
            else
                ++failed;
        }
        setVisible (false);
        if (onDone)
            onDone (bank, written.size(), failed);
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SyxImportDialog)
};
