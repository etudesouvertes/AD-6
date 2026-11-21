#pragma once

#include "VoiceFile.h"

// 音色フォルダーの中身（ライブラリーのページ用）。
// 保存先フォルダー直下のフォルダー 1 つ = バンク 1 つ。その下の階層の音色も、そのバンクに含める。
// 保存先フォルダーに直接置いた音色は「未分類」（bank = 空文字）
namespace VoiceLibrary
{
struct Entry
{
    juce::File file;
    juce::String bank;  // 空文字 = 未分類
    VoiceFile::Info info;
    juce::Time modified;
};

struct Contents
{
    std::vector<Entry> entries;
    juce::StringArray banks;  // 直下のフォルダー（音色がなくても並べる）
    int unreadable = 0;       // 読めなかった .afm の数
};

// root からの相対位置で、一番上のフォルダー名（直下なら空文字）
inline juce::String bankOf (const juce::File& file, const juce::File& root)
{
    if (! file.isAChildOf (root))
        return {};
    const auto rel = file.getRelativePathFrom (root).replaceCharacter ('\\', '/');
    return rel.containsChar ('/') ? rel.upToFirstOccurrenceOf ("/", false, false) : juce::String();
}

inline Contents scan (const juce::File& root)
{
    Contents c;
    if (! root.isDirectory())
        return c;
    for (const auto& dir : root.findChildFiles (juce::File::findDirectories, false))
        if (! dir.isHidden())
            c.banks.add (dir.getFileName());
    c.banks.sortNatural();

    for (const auto& f : root.findChildFiles (juce::File::findFiles, true, juce::String ("*") + VoiceFile::kExtension))
    {
        Entry e;
        if (! VoiceFile::readInfo (f, e.info))
        {
            ++c.unreadable;
            continue;
        }
        e.file = f;
        e.bank = bankOf (f, root);
        e.modified = f.getLastModificationTime();
        c.entries.push_back (std::move (e));
    }
    return c;
}

// 絞り込みの条件
struct Filter
{
    bool allBanks = true;
    juce::String bank;            // allBanks = false のとき（空文字 = 未分類）
    juce::String text;            // 名前・メモに含む文字（大文字小文字を区別しない）
    juce::StringArray categories; // どれかに当てはまる
    juce::StringArray tags;       // 全部を含む

    bool matches (const Entry& e) const
    {
        if (! allBanks && e.bank != bank)
            return false;
        if (text.trim().isNotEmpty() && ! e.info.name.containsIgnoreCase (text.trim())
            && ! e.info.comment.containsIgnoreCase (text.trim()))
            return false;
        if (! categories.isEmpty() && ! categories.contains (e.info.category))
            return false;
        for (const auto& t : tags)
            if (! e.info.tags.contains (t))
                return false;
        return true;
    }
};

enum class SortColumn { name = 1, category, tags, bank, modified };

inline void sort (std::vector<const Entry*>& list, SortColumn column, bool forwards)
{
    auto key = [column] (const Entry& e) -> juce::String
    {
        switch (column)
        {
            case SortColumn::category: return e.info.category;
            case SortColumn::tags:     return e.info.tags.joinIntoString (",");
            case SortColumn::bank:     return e.bank;
            default:                   return e.info.name;
        }
    };
    std::stable_sort (list.begin(), list.end(), [&] (const Entry* a, const Entry* b)
    {
        int c = 0;
        if (column == SortColumn::modified)
            c = a->modified < b->modified ? -1 : (b->modified < a->modified ? 1 : 0);
        else
            c = key (*a).compareNatural (key (*b), false);
        if (c != 0)
            return forwards ? c < 0 : c > 0;
        return a->info.name.compareNatural (b->info.name, false) < 0;  // 同じなら名前順（常に昇順）
    });
}
} // namespace VoiceLibrary
