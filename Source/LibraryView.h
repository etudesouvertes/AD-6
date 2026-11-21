#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "UIComponents.h"
#include "VoiceLibrary.h"
#include "LibraryOrganizer.h"

// Library ページ: バンク（左）・音色の一覧（中央）・絞り込み（右）。
// 音色をクリック（または上下キー）で読み込む。編集中の音色があれば、上に確認を出す
class LibraryView final : public juce::Component
{
public:
    std::function<void (const juce::File&)> onChoose;  // 音色が選ばれた（読み込みは呼び出し側で）
    std::function<juce::File()> getCurrentFile;        // 今鳴っている音色のファイル
    std::function<void()> onConfirmSave, onConfirmDiscard, onConfirmCancel;

    LibraryView() : bankModel (*this), tableModel (*this)
    {
        auto U = [] (const char* s) { return juce::String::fromUTF8 (s); };

        bankList.setModel (&bankModel);
        bankList.setRowHeight (24);
        bankList.setColour (juce::ListBox::backgroundColourId, UIColours::panel);
        bankList.setWantsKeyboardFocus (false);
        addAndMakeVisible (bankList);

        auto& header = table.getHeader();
        header.addColumn (U ("名前"), (int) VoiceLibrary::SortColumn::name, 200, 80, -1, juce::TableHeaderComponent::defaultFlags);
        header.addColumn (U ("カテゴリー"), (int) VoiceLibrary::SortColumn::category, 90, 60, -1, juce::TableHeaderComponent::defaultFlags);
        header.addColumn (U ("タグ"), (int) VoiceLibrary::SortColumn::tags, 200, 60, -1, juce::TableHeaderComponent::defaultFlags);
        header.addColumn (U ("バンク"), (int) VoiceLibrary::SortColumn::bank, 100, 60, -1, juce::TableHeaderComponent::defaultFlags);
        header.addColumn (U ("更新日"), (int) VoiceLibrary::SortColumn::modified, 90, 60, -1, juce::TableHeaderComponent::defaultFlags);
        header.setSortColumnId ((int) VoiceLibrary::SortColumn::name, true);
        header.setStretchToFitActive (true);  // 列を一覧の幅に合わせる（横スクロールなし）
        header.setColour (juce::TableHeaderComponent::backgroundColourId, UIColours::background);
        header.setColour (juce::TableHeaderComponent::textColourId, UIColours::textDim);
        header.setColour (juce::TableHeaderComponent::outlineColourId, UIColours::panelEdge);
        header.setColour (juce::TableHeaderComponent::highlightColourId, UIColours::panelEdge);
        table.setModel (&tableModel);
        table.setRowHeight (22);
        table.setColour (juce::ListBox::backgroundColourId, UIColours::panel);
        table.setWantsKeyboardFocus (false);
        addAndMakeVisible (table);

        searchBox.setColour (juce::TextEditor::backgroundColourId, UIColours::background);
        searchBox.setColour (juce::TextEditor::textColourId, UIColours::text);
        searchBox.setColour (juce::TextEditor::outlineColourId, UIColours::panelEdge);
        searchBox.setFont (juce::FontOptions (13.0f));
        searchBox.setTextToShowWhenEmpty (U ("検索（名前・メモ）"), UIColours::textDim);
        searchBox.onTextChange = [this] { filter.text = searchBox.getText(); applyFilter(); };
        searchBox.onEscapeKey = [this] { searchBox.setText ({}); unfocusAllComponents(); };
        searchBox.onReturnKey = [this] { unfocusAllComponents(); };
        addAndMakeVisible (searchBox);

        for (const auto& c : VoiceFile::categories())
            categoryButtons.push_back (makeToggle (c, [this] { updateFilterFromButtons(); }));
        tagViewport.setViewedComponent (&tagHolder, false);
        tagViewport.setScrollBarsShown (true, false);
        tagViewport.setScrollBarThickness (8);
        addAndMakeVisible (tagViewport);

        for (auto* b : { &clearButton, &openFolderButton, &rescanButton, &confirmSave, &confirmDiscard, &confirmCancel })
        {
            b->setColour (juce::TextButton::buttonColourId, UIColours::background);
            b->setColour (juce::TextButton::textColourOffId, UIColours::text);
            b->setWantsKeyboardFocus (false);
        }
        for (auto* b : { &clearButton, &openFolderButton, &rescanButton, &organizeButton })
            addAndMakeVisible (*b);
        organizeButton.setColour (juce::TextButton::buttonColourId, UIColours::background);
        organizeButton.setColour (juce::TextButton::textColourOffId, UIColours::text);
        organizeButton.setWantsKeyboardFocus (false);
        organizeButton.setTooltip (U ("2 列の整理画面へ（バンク間の移動・コピー、タグの一括設定、タグ候補の管理）"));
        organizeButton.onClick = [this] { setOrganizing (true); };
        organizer.onClose = [this] { setOrganizing (false); };
        addChildComponent (organizer);
        clearButton.onClick = [this] { clearFilter(); };
        openFolderButton.onClick = []
        {
            const auto root = VoiceFile::defaultFolder();
            root.createDirectory();
            root.startAsProcess();
        };
        rescanButton.onClick = [this] { rescan(); };
        rescanButton.setTooltip (U ("フォルダーを読み直す（エクスプローラーで動かした分を反映）"));

        for (auto* b : { &confirmSave, &confirmDiscard, &confirmCancel })
            confirmBar.addAndMakeVisible (*b);
        addChildComponent (confirmBar);
        confirmSave.onClick = [this] { if (onConfirmSave) onConfirmSave(); };
        confirmDiscard.onClick = [this] { if (onConfirmDiscard) onConfirmDiscard(); };
        confirmCancel.onClick = [this] { if (onConfirmCancel) onConfirmCancel(); };
    }

    ~LibraryView() override
    {
        bankList.setModel (nullptr);
        table.setModel (nullptr);
    }

    // フォルダーを読み直す（選んでいるバンクと絞り込みは残す）
    void rescan()
    {
        contents = VoiceLibrary::scan (VoiceFile::defaultFolder());
        if (! filter.allBanks && filter.bank.isNotEmpty() && ! contents.banks.contains (filter.bank))
            filter.allBanks = true;
        rebuildTagButtons();
        bankList.updateContent();
        bankList.repaint();
        applyFilter();
        openFolderButton.setTooltip (VoiceFile::defaultFolder().getFullPathName());
    }

    // 上下キー: 前後の音色を選ぶ（読み込みは onChoose）
    void moveSelection (int delta)
    {
        if (shown.empty() || isOrganizing())
            return;
        int row = table.getSelectedRow();
        row = row < 0 ? (delta > 0 ? 0 : (int) shown.size() - 1) : juce::jlimit (0, (int) shown.size() - 1, row + delta);
        if (row != table.getSelectedRow())
        {
            table.selectRow (row);
            table.scrollToEnsureRowIsOnscreen (row);
        }
    }

    // 今鳴っている音色の行を選んだ状態にする（読み込みはしない）
    void selectCurrent()
    {
        const juce::ScopedValueSetter<bool> svs (ignoreSelection, true);
        const auto current = getCurrentFile ? getCurrentFile() : juce::File();
        for (size_t i = 0; i < shown.size(); ++i)
            if (shown[i]->file == current)
            {
                table.selectRow ((int) i);
                table.repaint();
                return;
            }
        table.deselectAllRows();
        table.repaint();
    }

    void showConfirm (const juce::String& voiceName)
    {
        confirmBar.text = juce::String::fromUTF8 ("編集中の音色「") + voiceName + juce::String::fromUTF8 ("」は保存されていません");
        confirmBar.setVisible (true);
        confirmBar.toFront (false);
        confirmBar.repaint();
    }

    void hideConfirm()
    {
        confirmBar.text.clear();
        confirmBar.setVisible (false);
    }

    bool isConfirmShowing() const { return confirmBar.isVisible(); }

    // 整理画面（一覧の上に重ねる）
    void setOrganizing (bool on)
    {
        hideConfirm();
        organizer.setBounds (getLocalBounds());
        organizer.setVisible (on);
        if (on)
            organizer.toFront (false);
        else
            rescan();
    }
    bool isOrganizing() const { return organizer.isVisible(); }
    LibraryOrganizer& getOrganizer() { return organizer; }

    // 確認用ツール向け
    const VoiceLibrary::Contents& getContents() const { return contents; }
    int getNumShown() const { return (int) shown.size(); }

    void visibilityChanged() override
    {
        if (isVisible())
        {
            rescan();
            if (isOrganizing())
                organizer.rescan();
        }
    }

    void paint (juce::Graphics& g) override
    {
        using namespace UIColours;
        for (auto r : { bankPanel, listPanel, filterPanel })
        {
            g.setColour (panel);
            g.fillRoundedRectangle (r.toFloat(), 6.0f);
        }
        g.setColour (text);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText ("BANK", bankPanel.withTrimmedLeft (12).removeFromTop (26), juce::Justification::centredLeft);
        g.drawText ("VOICES", listPanel.withTrimmedLeft (12).removeFromTop (26), juce::Justification::centredLeft);
        g.drawText ("FILTER", filterPanel.withTrimmedLeft (12).removeFromTop (26), juce::Justification::centredLeft);

        g.setFont (juce::FontOptions (11.0f));
        g.setColour (textDim);
        g.drawText (juce::String ((int) shown.size()) + " / " + juce::String ((int) contents.entries.size())
                        + (contents.unreadable > 0 ? juce::String::fromUTF8 ("（読めないファイル ") + juce::String (contents.unreadable) + juce::String::fromUTF8 (" 個）") : juce::String()),
                    listPanel.reduced (12, 0).removeFromTop (26), juce::Justification::centredRight);
        g.setFont (juce::FontOptions (12.0f));
        for (const auto& [r, s] : sectionLabels)
            g.drawText (s, r, juce::Justification::centredLeft);

        // 選択中の音色の詳しい情報
        if (const auto* e = selectedEntry())
        {
            auto r = detailBounds;
            g.setColour (text);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (e->info.name + (e->info.category.isNotEmpty() ? "   [" + e->info.category + "]" : juce::String()),
                        r.removeFromTop (18), juce::Justification::centredLeft);
            g.setFont (juce::FontOptions (11.0f));
            g.setColour (textDim);
            if (e->info.comment.isNotEmpty())
                g.drawFittedText (e->info.comment, r.removeFromTop (30), juce::Justification::topLeft, 2, 1.0f);
            if (e->info.sourceBank.isNotEmpty())
                g.drawText (juce::String::fromUTF8 ("元: ") + e->info.sourceBank + " #" + juce::String (e->info.sourceVoice),
                            r.removeFromTop (15), juce::Justification::centredLeft);
            g.drawText (e->file.getRelativePathFrom (VoiceFile::defaultFolder()), r.removeFromTop (15), juce::Justification::centredLeft);
        }

    }

    void resized() override
    {
        auto r = getLocalBounds();
        bankPanel = r.removeFromLeft (180);
        r.removeFromLeft (8);
        filterPanel = r.removeFromRight (300);
        r.removeFromRight (8);
        listPanel = r;
        sectionLabels.clear();

        auto b = bankPanel.reduced (6);
        organizeButton.setBounds (b.removeFromTop (22).removeFromRight (60).withTrimmedBottom (2));
        auto buttons = b.removeFromBottom (26);
        openFolderButton.setBounds (buttons.removeFromLeft (buttons.getWidth() / 2 + 10).reduced (1, 0));
        rescanButton.setBounds (buttons.reduced (1, 0));
        b.removeFromBottom (6);
        bankList.setBounds (b);

        auto l = listPanel.reduced (6);
        l.removeFromTop (22);
        detailBounds = l.removeFromBottom (80).reduced (6, 4);
        table.setBounds (l);
        confirmBar.setBounds (detailBounds.expanded (6, 4));  // 詳しい情報の場所に重ねる（一覧の行は隠さない）
        auto cb = confirmBar.getLocalBounds().reduced (10, 8).removeFromBottom (26);
        confirmSave.setBounds (cb.removeFromLeft (150));
        cb.removeFromLeft (6);
        confirmDiscard.setBounds (cb.removeFromLeft (150));
        cb.removeFromLeft (6);
        confirmCancel.setBounds (cb.removeFromLeft (100));

        organizer.setBounds (getLocalBounds());

        auto f = filterPanel.reduced (10, 6);
        f.removeFromTop (22);
        searchBox.setBounds (f.removeFromTop (26));
        f.removeFromTop (6);
        auto label = [&] (const char* s) { sectionLabels.push_back ({ f.removeFromTop (18), juce::String::fromUTF8 (s) }); };
        label ("カテゴリー（どれか）");
        layoutGrid (categoryButtons, f.removeFromTop (gridHeight (categoryButtons.size())), f.getWidth());
        f.removeFromTop (6);
        clearButton.setBounds (f.removeFromBottom (24).removeFromRight (120));
        f.removeFromBottom (6);
        label ("タグ（全部を含む）");
        tagViewport.setBounds (f);
        const int w = f.getWidth() - tagViewport.getScrollBarThickness();
        tagHolder.setSize (w, gridHeight (tagButtons.size()));
        layoutGrid (tagButtons, tagHolder.getLocalBounds(), w);
    }

private:
    struct BankModel final : public juce::ListBoxModel
    {
        explicit BankModel (LibraryView& v) : view (v) {}
        int getNumRows() override { return view.contents.banks.size() + 2; }
        void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
        {
            using namespace UIColours;
            if (selected)
                g.fillAll (panelEdge);
            g.setColour (selected ? text : textDim);
            g.setFont (juce::FontOptions (13.0f));
            const auto [all, bank] = view.bankForRow (row);
            int count = 0;
            for (const auto& e : view.contents.entries)
                if (all || e.bank == bank)
                    ++count;
            const auto name = all ? juce::String::fromUTF8 ("すべて") : (bank.isEmpty() ? juce::String::fromUTF8 ("未分類") : bank);
            g.drawText (name, 8, 0, w - 48, h, juce::Justification::centredLeft);
            g.drawText (juce::String (count), w - 44, 0, 38, h, juce::Justification::centredRight);
        }
        void selectedRowsChanged (int row) override
        {
            if (view.ignoreSelection || row < 0)
                return;
            const auto [all, bank] = view.bankForRow (row);
            view.filter.allBanks = all;
            view.filter.bank = bank;
            view.applyFilter();
        }
        LibraryView& view;
    };

    struct TableModel final : public juce::TableListBoxModel
    {
        explicit TableModel (LibraryView& v) : view (v) {}
        int getNumRows() override { return (int) view.shown.size(); }
        void paintRowBackground (juce::Graphics& g, int, int, int, bool selected) override
        {
            if (selected)
                g.fillAll (UIColours::panelEdge);
        }
        void paintCell (juce::Graphics& g, int row, int column, int w, int h, bool selected) override
        {
            if (! juce::isPositiveAndBelow (row, (int) view.shown.size()))
                return;
            const auto& e = *view.shown[(size_t) row];
            const bool current = view.getCurrentFile && e.file == view.getCurrentFile();
            using namespace UIColours;
            g.setColour (selected || current ? text : textDim);
            g.setFont (juce::FontOptions (13.0f, current && column == 1 ? juce::Font::bold : juce::Font::plain));
            juce::String s;
            switch ((VoiceLibrary::SortColumn) column)
            {
                case VoiceLibrary::SortColumn::name:     s = (current ? juce::String::fromUTF8 ("▶ ") : juce::String ("   ")) + e.info.name; break;
                case VoiceLibrary::SortColumn::category: s = e.info.category; break;
                case VoiceLibrary::SortColumn::tags:     s = e.info.tags.joinIntoString (", "); break;
                case VoiceLibrary::SortColumn::bank:     s = e.bank.isEmpty() ? juce::String::fromUTF8 ("未分類") : e.bank; break;
                case VoiceLibrary::SortColumn::modified: s = e.modified.formatted ("%Y-%m-%d"); break;
            }
            g.drawText (s, 6, 0, w - 8, h, juce::Justification::centredLeft, true);
        }
        void sortOrderChanged (int column, bool forwards) override
        {
            view.sortColumn = (VoiceLibrary::SortColumn) column;
            view.sortForwards = forwards;
            view.applyFilter();
        }
        void selectedRowsChanged (int row) override
        {
            view.repaint (view.detailBounds);
            if (view.ignoreSelection || ! juce::isPositiveAndBelow (row, (int) view.shown.size()))
                return;
            if (view.onChoose)
                view.onChoose (view.shown[(size_t) row]->file);
        }
        LibraryView& view;
    };

    BankModel bankModel;
    TableModel tableModel;
    juce::ListBox bankList;
    juce::TableListBox table;
    juce::TextEditor searchBox;
    std::vector<std::unique_ptr<juce::TextButton>> categoryButtons, tagButtons;
    juce::Component tagHolder;
    juce::Viewport tagViewport;
    juce::TextButton clearButton { juce::String::fromUTF8 ("条件をクリア") },
        openFolderButton { juce::String::fromUTF8 ("フォルダーを開く") }, rescanButton { juce::String::fromUTF8 ("再読込") },
        organizeButton { juce::String::fromUTF8 ("整理") };
    LibraryOrganizer organizer;
    juce::TextButton confirmSave { juce::String::fromUTF8 ("保存してから読み込む") },
        confirmDiscard { juce::String::fromUTF8 ("破棄して読み込む") }, confirmCancel { juce::String::fromUTF8 ("キャンセル") };
    // 編集中の音色を捨てるかの確認（一覧の上に重ねる）
    struct ConfirmBar final : public juce::Component
    {
        juce::String text;
        void paint (juce::Graphics& g) override
        {
            using namespace UIColours;
            g.setColour (background.withAlpha (0.97f));
            g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
            g.setColour (modulator);
            g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 6.0f, 1.0f);
            g.setColour (UIColours::text);
            g.setFont (juce::FontOptions (13.0f));
            g.drawText (text, getLocalBounds().reduced (12, 0).removeFromTop (28), juce::Justification::centredLeft);
        }
    };
    ConfirmBar confirmBar;

    VoiceLibrary::Contents contents;
    VoiceLibrary::Filter filter;
    std::vector<const VoiceLibrary::Entry*> shown;
    VoiceLibrary::SortColumn sortColumn = VoiceLibrary::SortColumn::name;
    bool sortForwards = true, ignoreSelection = false;

    juce::Rectangle<int> bankPanel, listPanel, filterPanel, detailBounds;
    std::vector<std::pair<juce::Rectangle<int>, juce::String>> sectionLabels;

    static constexpr int kGridCols = 3, kGridRowH = 26;
    static int gridHeight (size_t n) { return (int) ((n + kGridCols - 1) / kGridCols) * kGridRowH; }
    static void layoutGrid (std::vector<std::unique_ptr<juce::TextButton>>& buttons, juce::Rectangle<int> area, int width)
    {
        const int w = (width - (kGridCols - 1) * 4) / kGridCols;
        for (size_t i = 0; i < buttons.size(); ++i)
            buttons[i]->setBounds (area.getX() + (int) (i % kGridCols) * (w + 4), area.getY() + (int) (i / kGridCols) * kGridRowH, w, kGridRowH - 4);
    }

    // 行 0 = すべて、1 = 未分類、2〜 = フォルダー
    std::pair<bool, juce::String> bankForRow (int row) const
    {
        if (row <= 0)
            return { true, {} };
        if (row == 1)
            return { false, {} };
        return { false, contents.banks[row - 2] };
    }

    std::unique_ptr<juce::TextButton> makeToggle (const juce::String& name, std::function<void()> onClick, juce::Component* parent = nullptr)
    {
        auto b = std::make_unique<juce::TextButton> (name);
        b->setClickingTogglesState (true);
        b->setWantsKeyboardFocus (false);
        b->setColour (juce::TextButton::buttonColourId, UIColours::background);
        b->setColour (juce::TextButton::buttonOnColourId, UIColours::carrier.withAlpha (0.6f));
        b->setColour (juce::TextButton::textColourOffId, UIColours::textDim);
        b->setColour (juce::TextButton::textColourOnId, UIColours::text);
        b->onClick = std::move (onClick);
        (parent != nullptr ? *parent : static_cast<juce::Component&> (*this)).addAndMakeVisible (*b);
        return b;
    }

    // タグの候補 ＋ ファイルに付いているタグ
    void rebuildTagButtons()
    {
        auto names = VoiceFile::tagCandidates();
        juce::StringArray extra;
        for (const auto& e : contents.entries)
            for (const auto& t : e.info.tags)
                if (! names.contains (t))
                    extra.addIfNotAlreadyThere (t);
        extra.sortNatural();
        names.addArray (extra);
        if (tagButtons.size() == (size_t) names.size())
        {
            bool same = true;
            for (int i = 0; i < names.size() && same; ++i)
                same = tagButtons[(size_t) i]->getButtonText() == names[i];
            if (same)
                return;
        }
        tagButtons.clear();
        for (const auto& t : names)
        {
            auto b = makeToggle (t, [this] { updateFilterFromButtons(); }, &tagHolder);
            b->setToggleState (filter.tags.contains (t), juce::dontSendNotification);
            tagButtons.push_back (std::move (b));
        }
        for (int i = filter.tags.size(); --i >= 0;)
            if (! names.contains (filter.tags[i]))
                filter.tags.remove (i);
        resized();
    }

    void updateFilterFromButtons()
    {
        filter.categories.clear();
        for (const auto& b : categoryButtons)
            if (b->getToggleState())
                filter.categories.add (b->getButtonText());
        filter.tags.clear();
        for (const auto& b : tagButtons)
            if (b->getToggleState())
                filter.tags.add (b->getButtonText());
        applyFilter();
    }

    void clearFilter()
    {
        for (auto* list : { &categoryButtons, &tagButtons })
            for (auto& b : *list)
                b->setToggleState (false, juce::dontSendNotification);
        searchBox.setText ({}, juce::dontSendNotification);
        filter.text.clear();
        updateFilterFromButtons();
    }

    void applyFilter()
    {
        shown.clear();
        for (const auto& e : contents.entries)
            if (filter.matches (e))
                shown.push_back (&e);
        VoiceLibrary::sort (shown, sortColumn, sortForwards);
        {
            const juce::ScopedValueSetter<bool> svs (ignoreSelection, true);
            const int bankRow = filter.allBanks ? 0 : (filter.bank.isEmpty() ? 1 : contents.banks.indexOf (filter.bank) + 2);
            bankList.selectRow (bankRow, true, true);
            table.updateContent();
        }
        selectCurrent();
        repaint();
    }

    const VoiceLibrary::Entry* selectedEntry() const
    {
        const int row = table.getSelectedRow();
        return juce::isPositiveAndBelow (row, (int) shown.size()) ? shown[(size_t) row] : nullptr;
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LibraryView)
};
