#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "ParamDefs.h"
#include "Lang.h"
#include "AppSettings.h"
#include <utility>
#include <vector>

// Diapason の音色ファイル（.hfm）。中身は UTF-8 の JSON。
// パラメーターは ID 名と値（つまみに出る単位）の組で書くので、パラメーターが増えても古いファイルを読める。
//   足りない値 → 初期値、知らない ID → 無視、範囲外 → 範囲内に収める
namespace VoiceFile
{
inline constexpr const char* kFormat = "Diapason Voice";
inline constexpr int kVersion = 1;
inline constexpr const char* kExtension = ".hfm";

// カテゴリーの候補（1 つだけ選ぶ）
inline const juce::StringArray& categories()
{
    static const juce::StringArray c { "Brass", "Strings", "Woodwind", "Pad", "Keys", "E.Piano", "Organ", "Bass",
                                       "Lead", "Bell", "Mallet", "Pluck", "Percussion", "FX", "Other" };
    return c;
}

// 標準のタグ（英語の名前と日本語の対訳）。ファイル・tags.json・内部では英語の名前で持ち、画面には今の言語で出す。
// 日本語で書かれた古いファイルも、読んだときに英語の名前にそろえる。標準以外のタグは書かれたまま
inline const std::vector<std::pair<const char*, const char*>>& standardTags()
{
    static const std::vector<std::pair<const char*, const char*>> t {
        { "Bright", "明るい" }, { "Dark", "暗い" }, { "Soft", "柔らかい" }, { "Hard", "硬い" },
        { "Fat", "太い" }, { "Thin", "細い" }, { "Metallic", "金属的" }, { "Warm", "温かい" },
        { "Punchy", "アタック強め" }, { "Slow Attack", "ゆっくり立ち上がる" }, { "Long Tail", "余韻長め" },
        { "Evolving", "変化する" }, { "Mono", "モノ" }, { "Unison", "ユニゾン" }, { "Arp", "アルペジオ" }, { "WIP", "作りかけ" },
    };
    return t;
}

// 画面の文字やファイルの文字 → 内部の名前（標準のタグなら英語、大文字小文字の違いも吸収）
inline juce::String tagKey (const juce::String& s)
{
    const auto t = s.trim();
    for (const auto& [en, ja] : standardTags())
        if (t.equalsIgnoreCase (en) || t == juce::String::fromUTF8 (ja))
            return en;
    return t;
}

// 内部の名前 → 画面に出す名前
inline juce::String tagLabel (const juce::String& key)
{
    for (const auto& [en, ja] : standardTags())
        if (key == en)
            return Lang::isJapanese() ? juce::String::fromUTF8 (ja) : juce::String (en);
    return key;
}

inline juce::String tagLabels (const juce::StringArray& keys, const juce::String& separator = ", ")
{
    juce::StringArray out;
    for (const auto& k : keys)
        out.add (tagLabel (k));
    return out.joinIntoString (separator);
}

// タグの候補の初期値（tags.json がないとき）
inline juce::StringArray defaultTags()
{
    juce::StringArray t;
    for (const auto& p : standardTags())
        t.add (p.first);
    return t;
}

// 音色に含めない、演奏環境の設定
inline bool isVoiceParameter (const juce::String& paramId)
{
    return paramId != "masterGain" && paramId != "masterTune" && paramId != "voices" && paramId != "fxEnable"
        && paramId != "mpe" && paramId != "mpeBend";  // MPE は演奏の環境（プロジェクトに保存）
}

// あとから足した音色の値。古いファイルに無いのは当たり前なので、足りない値として数えない（初期値で読む）
inline bool isAddedLater (const juce::String& paramId)
{
    return paramId == "volume" || paramId == "bendRange"
        || paramId == "atPitch" || paramId == "atAmp" || paramId == "bcPitch" || paramId == "bcAmp"
        || paramId.startsWith ("tremolo") || paramId.startsWith ("chorus") || paramId.startsWith ("delay")
        || paramId.startsWith ("reverb") || paramId == "lfoTempo" || paramId == "mpeSlide"
        || paramId.startsWith ("arp");
}

// 確認用ツールで別のフォルダーを使うとき
inline juce::File& folderOverride()
{
    static juce::File f;
    return f;
}

// 既定の場所（同梱の音色 Factory はいつもここに書き出す）
inline juce::File standardFolder()
{
    if (folderOverride() != juce::File())
        return folderOverride();
    // ドキュメントが OneDrive に移されていても、ホームフォルダー直下の Documents に置く
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Documents")
        .getChildFile ("Etudes ouvertes").getChildFile ("AD-6").getChildFile ("Voices");
}

// Library で選んだフォルダー（選んでいなければ空）
inline juce::File chosenFolder()
{
    const auto path = AppSettings::voiceFolderPath();
    return juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File();
}

// 今使う音色のフォルダー。選んだフォルダーが見つからない（外付けのドライブを外したなど）ときは既定の場所
inline juce::File defaultFolder()
{
    if (folderOverride() != juce::File())
        return folderOverride();
    const auto chosen = chosenFolder();
    return chosen != juce::File() && chosen.isDirectory() ? chosen : standardFolder();
}

// 画面に出すパス。マニュアルの図を撮るときは、仮のフォルダー（folderOverride）の代わりに displayRootOverride の文字を見せる
//   （撮った人のユーザー名やフォルダーが図に写らないように）
inline juce::String& displayRootOverride()
{
    static juce::String s;
    return s;
}
inline juce::String displayPath (const juce::File& f)
{
    const auto root = folderOverride();
    if (displayRootOverride().isNotEmpty() && root != juce::File() && (f == root || f.isAChildOf (root)))
        return displayRootOverride() + (f == root ? juce::String() : juce::File::getSeparatorString() + f.getRelativePathFrom (root));
    return f.getFullPathName();
}

inline juce::String toText (const juce::var& v)
{
    return juce::JSON::toString (v, juce::JSON::FormatOptions().withSpacing (juce::JSON::Spacing::multiLine).withMaxDecimalPlaces (6));
}

// タグの候補（保存先フォルダーの tags.json。ライブラリーと一緒に持ち運べるように）
inline juce::File tagFile() { return defaultFolder().getChildFile ("tags.json"); }

inline juce::StringArray tagCandidates()
{
    juce::var v;
    const auto f = tagFile();
    if (f.existsAsFile() && juce::JSON::parse (f.loadFileAsString(), v).wasOk())
        if (const auto* a = v.getProperty ("tags", {}).getArray())
        {
            juce::StringArray t;
            for (const auto& s : *a)
                if (s.toString().trim().isNotEmpty())
                    t.addIfNotAlreadyThere (tagKey (s.toString()));
            return t;
        }
    return defaultTags();
}

inline bool saveTagCandidates (const juce::StringArray& tags)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("format", "Diapason Tags");
    o->setProperty ("version", 1);
    juce::Array<juce::var> a;
    for (const auto& t : tags)
        a.add (t);
    o->setProperty ("tags", a);
    return defaultFolder().createDirectory() && tagFile().replaceWithText (toText (juce::var (o)), false, false, "\n");
}

// 音色名からファイル名を作る（使えない文字は置き換え）
inline juce::String fileNameFor (const juce::String& voiceName)
{
    auto n = juce::File::createLegalFileName (voiceName.trim()).trim();
    return (n.isEmpty() ? juce::String ("Untitled") : n) + kExtension;
}

struct Info
{
    juce::String name { "Init" }, category, comment;
    juce::StringArray tags;
    juce::String created, modified;  // ISO 8601
    juce::String sourceBank;         // .syx から来た音色なら、元のバンク名と音色番号（1〜32）
    int sourceVoice = 0;
};

inline juce::var infoToVar (const Info& info)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("name", info.name);
    o->setProperty ("category", info.category);
    juce::Array<juce::var> tags;
    for (const auto& t : info.tags)
        tags.add (t);
    o->setProperty ("tags", tags);
    o->setProperty ("comment", info.comment);
    if (info.created.isNotEmpty())
        o->setProperty ("created", info.created);
    if (info.modified.isNotEmpty())
        o->setProperty ("modified", info.modified);
    if (info.sourceBank.isNotEmpty())
    {
        auto* src = new juce::DynamicObject();
        src->setProperty ("bank", info.sourceBank);
        src->setProperty ("voice", info.sourceVoice);
        o->setProperty ("source", juce::var (src));
    }
    return juce::var (o);
}

inline Info infoFromVar (const juce::var& v)
{
    Info info;
    info.name = v.getProperty ("name", "").toString();
    info.category = v.getProperty ("category", "").toString();
    if (! categories().contains (info.category))
        info.category = {};
    if (const auto* tags = v.getProperty ("tags", {}).getArray())
        for (const auto& t : *tags)
            if (t.toString().trim().isNotEmpty())
                info.tags.addIfNotAlreadyThere (tagKey (t.toString()));
    info.comment = v.getProperty ("comment", "").toString();
    info.created = v.getProperty ("created", "").toString();
    info.modified = v.getProperty ("modified", "").toString();
    const auto src = v.getProperty ("source", {});
    info.sourceBank = src.getProperty ("bank", "").toString();
    info.sourceVoice = (int) src.getProperty ("voice", 0);
    return info;
}

// オシレーターの内訳（ライブラリーの Osc 列）。OFF のオペレーターは A / D の判定に含めない
struct OscSummary
{
    int analog = 0, digital = 0, off = 0;

    // A = 全部 Analog、D = 全部 Digital、H = 混在、- = 全部 OFF
    juce::String letter() const
    {
        if (analog + digital == 0)
            return "-";
        return digital == 0 ? "A" : (analog == 0 ? "D" : "H");
    }

    juce::String describe() const
    {
        juce::StringArray parts;
        if (analog > 0)
            parts.add ("Analog " + juce::String (analog));
        if (digital > 0)
            parts.add ("Digital " + juce::String (digital));
        auto s = "Osc: " + (parts.isEmpty() ? Lang::tr ("全部 OFF", "all OFF") : parts.joinIntoString (" / "));
        if (off > 0 && ! parts.isEmpty())
            s << Lang::tr ("（OFF ", " (OFF ") << off << Lang::tr ("）", ")");
        return s;
    }

    bool operator== (const OscSummary& o) const { return analog == o.analog && digital == o.digital && off == o.off; }
    bool operator!= (const OscSummary& o) const { return ! operator== (o); }
};

// opState (op) → { ON か, Digital か }
template <typename Fn>
OscSummary summariseOsc (Fn&& opState)
{
    OscSummary s;
    for (int op = 0; op < 6; ++op)
    {
        const auto [on, digital] = opState (op);
        if (! on)
            ++s.off;
        else if (digital)
            ++s.digital;
        else
            ++s.analog;
    }
    return s;
}

// .hfm の params から。値がなければ初期値（ON・Analog）
inline OscSummary oscSummaryFromParams (const juce::var& params)
{
    return summariseOsc ([&params] (int op) -> std::pair<bool, bool>
    {
        const auto on = params.getProperty (juce::Identifier (OpParam::id (op, OpParam::enabled)), {});
        const auto osc = params.getProperty (juce::Identifier (OpParam::id (op, OpParam::osc)), {});
        const bool isOn = on.isVoid() || (bool) on;
        const bool isDigital = osc.isString() ? osc.toString() == "Digital" : (! osc.isVoid() && (int) osc == 1);
        return { isOn, isDigital };
    });
}

// ファイルの情報欄だけを読む（ライブラリーの一覧用）。osc を渡せばオシレーターの内訳も
inline bool readInfo (const juce::File& file, Info& info, OscSummary* osc = nullptr)
{
    juce::var root;
    if (juce::JSON::parse (file.loadFileAsString(), root).failed() || root.getProperty ("format", "").toString() != kFormat)
        return false;
    info = infoFromVar (root);
    if (info.name.isEmpty())
        info.name = file.getFileNameWithoutExtension();
    if (osc != nullptr)
        *osc = oscSummaryFromParams (root.getProperty ("params", {}));
    return true;
}

// パラメーター 1 つの値を JSON の値に（選択式は表示名、オン/オフは true/false、整数は整数）
// normalised = 0〜1 の値（今の値でなくてもよい）
inline juce::var paramValueToVar (juce::RangedAudioParameter& p, float normalised)
{
    const float v = p.convertFrom0to1 (normalised);
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (&p))
        return c->choices[juce::jlimit (0, c->choices.size() - 1, juce::roundToInt (v))];
    if (dynamic_cast<juce::AudioParameterBool*> (&p) != nullptr)
        return normalised >= 0.5f;
    if (dynamic_cast<juce::AudioParameterInt*> (&p) != nullptr)
        return juce::roundToInt (v);
    // つまみの刻み（0.001 など）の桁で書く（34.29999923… ではなく 34.3）
    const auto& range = p.getNormalisableRange();
    const int decimals = range.interval > 0.0f ? juce::jlimit (0, 6, (int) std::ceil (-std::log10 (range.interval) - 1.0e-6)) : 6;
    return juce::String (v, decimals).getDoubleValue();
}

inline juce::var paramToVar (juce::RangedAudioParameter& p) { return paramValueToVar (p, p.getValue()); }

// JSON の値をパラメーターの 0〜1 の値に。読めなければ false
inline bool varToNormalised (juce::RangedAudioParameter& p, const juce::var& v, float& normalised)
{
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (&p))
    {
        int index = -1;
        if (v.isString())
            index = c->choices.indexOf (v.toString(), true);
        else if (v.isInt() || v.isInt64() || v.isDouble())
            index = (int) v;
        if (! juce::isPositiveAndBelow (index, c->choices.size()))
            return false;
        normalised = c->convertTo0to1 ((float) index);
        return true;
    }
    if (dynamic_cast<juce::AudioParameterBool*> (&p) != nullptr)
    {
        if (! (v.isBool() || v.isInt() || v.isInt64() || v.isDouble()))
            return false;
        normalised = (bool) v ? 1.0f : 0.0f;
        return true;
    }
    if (! (v.isInt() || v.isInt64() || v.isDouble()))
        return false;
    const auto& range = p.getNormalisableRange();
    normalised = p.convertTo0to1 (juce::jlimit (range.start, range.end, (float) (double) v));
    return true;
}

// normalisedOf: 各パラメーターの 0〜1 の値（省略すると今の値）
inline juce::String toJson (juce::AudioProcessor& proc, const Info& info, const juce::String& appVersion,
                            const std::function<float (juce::RangedAudioParameter&)>& normalisedOf = {})
{
    auto* root = new juce::DynamicObject();
    root->setProperty ("format", kFormat);
    root->setProperty ("version", kVersion);
    root->setProperty ("app", "AD-6 " + appVersion);
    const auto infoVar = infoToVar (info);
    if (auto* infoObj = infoVar.getDynamicObject())
        for (const auto& prop : infoObj->getProperties())
            root->setProperty (prop.name, prop.value);

    auto* params = new juce::DynamicObject();
    for (auto* p : proc.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p); rp != nullptr && isVoiceParameter (rp->getParameterID()))
            params->setProperty (rp->getParameterID(), normalisedOf ? paramValueToVar (*rp, normalisedOf (*rp)) : paramToVar (*rp));
    root->setProperty ("params", juce::var (params));

    return toText (juce::var (root));
}

// 読み込んだ値（すぐには反映しない。全部読めてから反映する）
struct Parsed
{
    Info info;
    std::vector<std::pair<juce::RangedAudioParameter*, float>> values;  // 0〜1 の値
    int missing = 0, unknown = 0, invalid = 0;
    bool newerVersion = false;
};

inline bool parse (const juce::String& text, juce::AudioProcessor& proc, Parsed& out, juce::String& error)
{
    juce::var root;
    if (const auto r = juce::JSON::parse (text, root); r.failed() || ! root.isObject())
    {
        error = Lang::tr ("JSON として読めません", "Not readable as JSON");
        return false;
    }
    if (root.getProperty ("format", "").toString() != kFormat)
    {
        error = Lang::tr ("AD-6 の音色ファイルではありません", "Not an AD-6 voice file");
        return false;
    }
    out.newerVersion = (int) root.getProperty ("version", 0) > kVersion;
    out.info = infoFromVar (root);

    const auto params = root.getProperty ("params", {});
    auto* obj = params.getDynamicObject();
    if (obj == nullptr)
    {
        error = Lang::tr ("パラメーターがありません", "No parameters");
        return false;
    }

    juce::StringArray known;
    for (auto* p : proc.getParameters())
    {
        auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p);
        if (rp == nullptr || ! isVoiceParameter (rp->getParameterID()))
            continue;
        const auto& paramId = rp->getParameterID();
        known.add (paramId);
        float v = rp->getDefaultValue();
        if (! obj->hasProperty (paramId))
        {
            if (! isAddedLater (paramId))  // あとから足した値は、無くても知らせない
                ++out.missing;
        }
        else if (! varToNormalised (*rp, obj->getProperty (paramId), v))
        {
            ++out.invalid;
            v = rp->getDefaultValue();
        }
        out.values.push_back ({ rp, v });
    }
    for (const auto& prop : obj->getProperties())
        if (! known.contains (prop.name.toString()))
            ++out.unknown;
    return true;
}
} // namespace VoiceFile
