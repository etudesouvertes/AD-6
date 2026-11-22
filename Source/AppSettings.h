#pragma once

#include <juce_core/juce_core.h>

// アプリの設定（音色とは別。%APPDATA%\Etudes ouvertes\AnalogFM\settings.json、UTF-8 の JSON）
//   知らないキーは残したまま書き換える
namespace AppSettings
{
// 確認用ツールで別のファイルを使うとき
inline juce::File& fileOverride()
{
    static juce::File f;
    return f;
}

inline juce::File file()
{
    if (fileOverride() != juce::File())
        return fileOverride();
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("Etudes ouvertes").getChildFile ("AnalogFM").getChildFile ("settings.json");
}

inline juce::var read()
{
    juce::var v;
    const auto f = file();
    if (f.existsAsFile() && juce::JSON::parse (f.loadFileAsString(), v).wasOk() && v.getDynamicObject() != nullptr)
        return v;
    auto* o = new juce::DynamicObject();
    o->setProperty ("format", "AnalogFM Settings");
    o->setProperty ("version", 1);
    return juce::var (o);
}

inline juce::String getString (const juce::Identifier& key)
{
    return read().getProperty (key, {}).toString();
}

inline bool setString (const juce::Identifier& key, const juce::String& value)
{
    auto v = read();
    if (v.getProperty (key, {}).toString() == value)
        return true;
    v.getDynamicObject()->setProperty (key, value);
    const auto f = file();
    return f.getParentDirectory().createDirectory()
        && f.replaceWithText (juce::JSON::toString (v, juce::JSON::FormatOptions().withSpacing (juce::JSON::Spacing::multiLine)),
                              false, false, "\n");
}

// .syx を選ぶときのフォルダー（上部の「.syx を開く」と Library の「取り込み」で共通）
inline juce::File syxFolder()
{
    const auto path = getString ("syxFolder");
    const juce::File dir = juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File();
    return dir.isDirectory() ? dir : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
}

inline void setSyxFolder (const juce::File& dir)
{
    if (dir.isDirectory())
        setString ("syxFolder", dir.getFullPathName());
}
} // namespace AppSettings
