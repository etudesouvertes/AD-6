#pragma once

#include <juce_core/juce_core.h>

// アプリの設定（音色とは別。UTF-8 の JSON）
//   Windows: %APPDATA%\Etudes ouvertes\AD-6\settings.json
//   Mac:     ~/Library/Application Support/Etudes ouvertes/AD-6/settings.json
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
    auto root = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    root = root.getChildFile ("Application Support");  // JUCE は ~/Library を返す
   #endif
    return root.getChildFile ("Etudes ouvertes").getChildFile ("AD-6").getChildFile ("settings.json");
}

inline juce::var read()
{
    juce::var v;
    const auto f = file();
    if (f.existsAsFile() && juce::JSON::parse (f.loadFileAsString(), v).wasOk() && v.getDynamicObject() != nullptr)
        return v;
    auto* o = new juce::DynamicObject();
    o->setProperty ("format", "Diapason Settings");
    o->setProperty ("version", 1);
    return juce::var (o);
}

inline juce::String getString (const juce::Identifier& key)
{
    return read().getProperty (key, {}).toString();
}

inline bool setValue (const juce::Identifier& key, const juce::var& value)
{
    auto v = read();
    const auto old = v.getProperty (key, {});
    if (old.isVoid() == value.isVoid() && juce::JSON::toString (old) == juce::JSON::toString (value))  // 配列も中身で比べる
        return true;
    v.getDynamicObject()->setProperty (key, value);
    const auto f = file();
    return f.getParentDirectory().createDirectory()
        && f.replaceWithText (juce::JSON::toString (v, juce::JSON::FormatOptions().withSpacing (juce::JSON::Spacing::multiLine)),
                              false, false, "\n");
}

inline bool setString (const juce::Identifier& key, const juce::String& value)
{
    return setValue (key, value);
}

inline juce::StringArray getStringArray (const juce::Identifier& key)
{
    juce::StringArray s;
    const auto value = read().getProperty (key, {});  // getArray() の指す先を生かしておく
    if (const auto* a = value.getArray())
        for (const auto& x : *a)
            s.add (x.toString());
    return s;
}

inline bool setStringArray (const juce::Identifier& key, const juce::StringArray& values)
{
    juce::Array<juce::var> a;
    for (const auto& s : values)
        a.add (s);
    return setValue (key, a);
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

// 音色のフォルダー（空 = 既定の場所）。よく呼ばれるので、設定ファイルが変わったときだけ読み直す
//   （ほかのプロセス、たとえば Standalone で変えた分も、ファイルの更新時刻で拾う）
inline juce::String voiceFolderPath()
{
    static juce::CriticalSection lock;
    static juce::File cachedFile;
    static juce::Time cachedTime;
    static juce::String cached;
    static bool loaded = false;
    const juce::ScopedLock sl (lock);
    const auto f = file();
    const auto t = f.getLastModificationTime();
    if (! loaded || f != cachedFile || t != cachedTime)
    {
        cached = getString ("voiceFolder");
        cachedFile = f;
        cachedTime = t;
        loaded = true;
    }
    return cached;
}

// 空のファイルで既定に戻す
inline bool setVoiceFolder (const juce::File& dir)
{
    return setString ("voiceFolder", dir == juce::File() ? juce::String() : dir.getFullPathName());
}
} // namespace AppSettings
