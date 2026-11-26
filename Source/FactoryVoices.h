#pragma once

#include "VoiceFile.h"
#include "AppSettings.h"
#if DIAPASON_HAS_FACTORY_VOICES
 #include "FactoryVoicesData.h"
#endif
#include <vector>

// 同梱の音色（リポジトリの Voices/Factory/*.hfm をプラグインに埋め込んだもの）
//   起動時に Voices\Factory へ書き出す。書き出した音色の名前は settings.json の "factoryVoices" に覚えておき、
//   2 回目からは書き出さない（消した音色は戻らない、手を加えた音色は上書きしない）。
//   追加リリースで増えた音色だけを足す。同じ名前のファイルがすでにあるときは書き出さずに済んだことにする。
namespace FactoryVoices
{
inline constexpr const char* kBank = "Factory";
inline constexpr const char* kSettingsKey = "factoryVoices";

struct Item
{
    juce::String fileName;
    const char* data = nullptr;
    int size = 0;
};

inline std::vector<Item> embedded()
{
    std::vector<Item> items;
#if DIAPASON_HAS_FACTORY_VOICES
    for (int i = 0; i < FactoryVoicesData::namedResourceListSize; ++i)
    {
        const char* resource = FactoryVoicesData::namedResourceList[i];
        int size = 0;
        const char* data = FactoryVoicesData::getNamedResource (resource, size);
        const juce::String fileName = juce::String::fromUTF8 (FactoryVoicesData::getNamedResourceOriginalFilename (resource));
        if (data != nullptr && fileName.endsWithIgnoreCase (VoiceFile::kExtension))
            items.push_back ({ fileName, data, size });
    }
#endif
    return items;
}

// 書き出した数を返す（書き出せなかった音色は覚えないので、次の起動でもう一度試す）
inline int install (const std::vector<Item>& items)
{
    auto done = AppSettings::getStringArray (kSettingsKey);
    const auto dir = VoiceFile::standardFolder().getChildFile (kBank);  // 音色のフォルダーを変えても、既定の場所に
    int written = 0;
    bool changed = false;
    for (const auto& item : items)
    {
        if (done.contains (item.fileName))
            continue;
        const auto f = dir.getChildFile (item.fileName);
        if (! f.existsAsFile())
        {
            if (! dir.createDirectory() || ! f.replaceWithData (item.data, (size_t) item.size))
                continue;
            ++written;
        }
        done.add (item.fileName);
        changed = true;
    }
    if (changed)
        AppSettings::setStringArray (kSettingsKey, done);
    return written;
}

// 確認用ツールでは止める（本物の設定と Voices に書き込まないように）
inline bool& autoInstallEnabled()
{
    static bool enabled = true;
    return enabled;
}

inline int install() { return autoInstallEnabled() ? install (embedded()) : 0; }
} // namespace FactoryVoices
