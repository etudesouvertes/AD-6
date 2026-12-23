#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include <vector>

// 音律（マイクロチューニング）。Scala の .scl（音階）と .kbm（鍵盤の割り当て）、それに最初から選べる音律。
//   鍵盤ごとの周波数の表を作り、音を作るときはその表を見る。12 平均律は今までと同じ計算（表を使わない）
namespace Tuning
{
// 音階: 1 周（ふつうはオクターブ）を何音に分けて、それぞれ何セントか。cents の最後が 1 周の幅
struct Scale
{
    juce::String description;
    std::vector<double> cents;  // 1 番目〜N 番目（0 番 = 0 セントは含まない）
    int size() const { return (int) cents.size(); }
    double period() const { return cents.empty() ? 1200.0 : cents.back(); }
};

// 鍵盤の割り当て（.kbm）。size 0 は「鍵盤を 1 つずつ順に音階へ」
struct KeyMap
{
    int size = 0, first = 0, last = 127, middle = 60, referenceNote = 69;
    double referenceHz = 440.0;
    int formalOctave = 0;      // 割り当ての 1 周で進む音階の段数（0 なら音階の音数）
    std::vector<int> mapping;  // -1 = 鳴らさない
};

// 鍵盤ごとの周波数（Master Tune 440 Hz のとき）
struct Table
{
    std::array<double, 128> hz {};
    std::array<bool, 128> mapped {};
    std::array<int, 128> degree {};  // 音階の何段目か（基準の鍵盤 = 0。周をまたぐと音数ずつ増える）
    int steps = 12;                  // 音階の 1 周の音数
    bool equal12 = true;  // 12 平均律（今までと同じ計算を使う）
    bool pianoLayout = true;         // 鍵盤の並び（白鍵・黒鍵）のままで弾く音律か。違えば同じ形の鍵を 1 列に並べて見せる
    // ノート番号と同じ尺度の高さ（12 平均律の 69 = 440 Hz を基準に、半音 = 1）。グライドに使う
    double pitch (int note) const
    {
        note = juce::jlimit (0, 127, note);
        return equal12 ? (double) note : 69.0 + 12.0 * std::log2 (hz[(size_t) note] / 440.0);
    }
    // 音階の 1 周（ふつうは 1 オクターブ）が鍵盤いくつ分か。アルペジエーターのオクターブに使う
    int keysPerPeriod() const
    {
        if (equal12)
            return 12;
        for (int base = 60; base < 128; ++base)
            if (mapped[(size_t) base])
                for (int k = 1; base + k < 128; ++k)
                    if (mapped[(size_t) (base + k)] && degree[(size_t) (base + k)] - degree[(size_t) base] == steps)
                        return k;
        return 12;
    }
};

// 鍵盤の周波数の範囲。極端な音律でも無限大や 0 にならないように（出力が壊れた値にならないように）
constexpr double kMinHz = 1.0, kMaxHz = 20000.0;
inline double clampHz (double hz)
{
    return std::isfinite (hz) ? juce::jlimit (kMinHz, kMaxHz, hz) : (hz > 0.0 ? kMaxHz : kMinHz);
}

// 1 行を読む。比（3/2、2）か、小数点のあるセント
inline bool parsePitch (const juce::String& line, double& cents)
{
    const auto t = line.trim().upToFirstOccurrenceOf (" ", false, false).upToFirstOccurrenceOf ("\t", false, false);
    if (t.isEmpty())
        return false;
    if (t.containsChar ('.'))
    {
        if (! t.containsOnly ("0123456789.-+"))
            return false;
        cents = t.getDoubleValue();
        return std::isfinite (cents);
    }
    const auto num = t.upToFirstOccurrenceOf ("/", false, false), den = t.fromFirstOccurrenceOf ("/", false, false);
    if (! num.containsOnly ("0123456789") || num.isEmpty() || (t.containsChar ('/') && (den.isEmpty() || ! den.containsOnly ("0123456789"))))
        return false;
    const double n = num.getDoubleValue(), d = t.containsChar ('/') ? den.getDoubleValue() : 1.0;
    if (n <= 0.0 || d <= 0.0)
        return false;
    cents = 1200.0 * std::log2 (n / d);
    return std::isfinite (cents);
}

// 「!」で始まる行は注釈
inline juce::StringArray contentLines (const juce::String& text)
{
    juce::StringArray lines, out;
    lines.addLines (text);
    for (auto& l : lines)
        if (! l.trimStart().startsWith ("!"))
            out.add (l);
    return out;
}

inline bool parseScl (const juce::String& text, Scale& scale, juce::String& error)
{
    const auto lines = contentLines (text);
    if (lines.size() < 2)
    {
        error = "too short";
        return false;
    }
    Scale s;
    s.description = lines[0].trim();
    const int count = lines[1].trim().getIntValue();
    if (count <= 0 || count > 1024 || ! lines[1].trim().upToFirstOccurrenceOf (" ", false, false).containsOnly ("0123456789"))
    {
        error = "bad note count";
        return false;
    }
    for (int i = 2; i < lines.size() && (int) s.cents.size() < count; ++i)
    {
        if (lines[i].trim().isEmpty())
            continue;
        double c = 0.0;
        if (! parsePitch (lines[i], c))
        {
            error = "bad pitch: " + lines[i].trim();
            return false;
        }
        s.cents.push_back (c);
    }
    if ((int) s.cents.size() != count)
    {
        error = "missing pitches";
        return false;
    }
    if (s.period() <= 0.0)
    {
        error = "period must be above 0 cents";
        return false;
    }
    scale = s;
    return true;
}

inline bool parseKbm (const juce::String& text, KeyMap& map, juce::String& error)
{
    juce::StringArray v;
    for (auto& l : contentLines (text))
        if (l.trim().isNotEmpty())
            v.add (l.trim().upToFirstOccurrenceOf (" ", false, false).upToFirstOccurrenceOf ("\t", false, false));
    if (v.size() < 7)
    {
        error = "too short";
        return false;
    }
    auto isInt = [] (const juce::String& s) { return s.isNotEmpty() && s.trimCharactersAtStart ("-").containsOnly ("0123456789"); };
    for (int i = 0; i < 7; ++i)
        if (i != 5 && ! isInt (v[i]))
        {
            error = "bad header line " + juce::String (i + 1);
            return false;
        }
    KeyMap m;
    m.size = v[0].getIntValue();
    m.first = juce::jlimit (0, 127, v[1].getIntValue());
    m.last = juce::jlimit (0, 127, v[2].getIntValue());
    m.middle = v[3].getIntValue();
    m.referenceNote = v[4].getIntValue();
    m.referenceHz = v[5].getDoubleValue();
    m.formalOctave = v[6].getIntValue();
    if (m.size < 0 || m.size > 1024 || m.referenceNote < 0 || m.referenceNote > 127)
    {
        error = "bad values";
        return false;
    }
    if (! (m.referenceHz >= kMinHz && m.referenceHz <= kMaxHz))
    {
        error = "reference frequency must be 1-20000 Hz";
        return false;
    }
    for (int i = 0; i < m.size; ++i)
    {
        const auto e = 7 + i < v.size() ? v[7 + i] : juce::String ("x");  // 書いていない分は鳴らさない
        if (e.equalsIgnoreCase ("x"))
            m.mapping.push_back (-1);
        else if (isInt (e))
            m.mapping.push_back (e.getIntValue());
        else
        {
            error = "bad mapping: " + e;
            return false;
        }
    }
    map = m;
    return true;
}

inline int floorDiv (int a, int b) { return (int) std::floor ((double) a / (double) b); }

// 音階の d 段目（負もあり）のセント
inline double degreeCents (const Scale& s, int d)
{
    const int n = s.size();
    const int periods = floorDiv (d, n), r = d - periods * n;
    return periods * s.period() + (r > 0 ? s.cents[(size_t) r - 1] : 0.0);
}

// 鍵盤 → 音階の段（鳴らさない鍵盤は false）
inline bool keyDegree (const Scale& s, const KeyMap& m, int key, int& degree)
{
    if (key < m.first || key > m.last)
        return false;
    if (m.size == 0)
    {
        degree = key - m.middle;
        return true;
    }
    const int offset = key - m.middle;
    const int periods = floorDiv (offset, m.size), idx = offset - periods * m.size;
    const int deg = m.mapping[(size_t) idx];
    if (deg < 0)
        return false;
    degree = periods * (m.formalOctave > 0 ? m.formalOctave : s.size()) + deg;
    return true;
}

inline bool buildTable (const Scale& s, const KeyMap& m, Table& table, juce::String& error)
{
    int refDegree = 0;
    if (s.size() == 0 || ! keyDegree (s, m, m.referenceNote, refDegree))
    {
        error = "reference key is not mapped";
        return false;
    }
    const double refCents = degreeCents (s, refDegree);
    Table t;
    t.equal12 = false;
    t.steps = s.size();
    // 12 鍵ごとの割り当て（.kbm）か、.kbm 無しの 12 音・1 周 1200 セントなら鍵盤の並びのまま
    t.pianoLayout = m.size == 12 || (m.size == 0 && s.size() == 12 && std::abs (s.period() - 1200.0) < 1.0e-6);
    int middleDegree = 0;
    keyDegree (s, m, m.middle, middleDegree);
    for (int k = 0; k < 128; ++k)
    {
        int d = 0;
        t.mapped[(size_t) k] = keyDegree (s, m, k, d);
        t.degree[(size_t) k] = d - middleDegree;
        t.hz[(size_t) k] = t.mapped[(size_t) k] ? clampHz (m.referenceHz * std::exp2 ((degreeCents (s, d) - refCents) / 1200.0))
                                                : juce::MidiMessage::getMidiNoteInHertz (k);
    }
    table = t;
    return true;
}

inline Table equalTemperament()
{
    Table t;
    for (int k = 0; k < 128; ++k)
    {
        t.hz[(size_t) k] = juce::MidiMessage::getMidiNoteInHertz (k);
        t.mapped[(size_t) k] = true;
        t.degree[(size_t) k] = k - 60;
    }
    t.equal12 = true;
    return t;
}

// 最初から選べる音律。12 音のものは C からのセント（1 周 1200）
struct Preset
{
    const char* id;
    const char* nameJa;
    const char* nameEn;
};
inline const std::vector<Preset>& presets()
{
    static const std::vector<Preset> p {
        { "12tet",        "12 平均律",               "12-tone equal temperament" },
        { "just",         "純正律（5 限界）",        "Just intonation (5-limit)" },
        { "meantone",     "ミーントーン（1/4 コンマ）", "Meantone (1/4 comma)" },
        { "pythagorean",  "ピタゴラス音律",          "Pythagorean" },
        { "werckmeister3", "ヴェルクマイスター III", "Werckmeister III" },
        { "kirnberger3",  "キルンベルガー III",      "Kirnberger III" },
        { "24edo",        "24 平均律（四分音）",     "24-EDO (quarter tones)" },
        { "19edo",        "19 平均律",               "19-EDO" },
        { "31edo",        "31 平均律",               "31-EDO" },
    };
    return p;
}

inline Scale presetScale (const juce::String& id)
{
    auto fromCents = [] (std::initializer_list<double> c)
    {
        Scale s;
        s.cents.assign (c.begin(), c.end());
        s.cents.push_back (1200.0);
        return s;
    };
    auto ratios = [] (std::initializer_list<std::pair<int, int>> r)
    {
        Scale s;
        for (auto [n, d] : r)
            s.cents.push_back (1200.0 * std::log2 ((double) n / d));
        s.cents.push_back (1200.0);
        return s;
    };
    auto edo = [] (int n)
    {
        Scale s;
        for (int i = 1; i <= n; ++i)
            s.cents.push_back (1200.0 * i / n);
        return s;
    };
    Scale s;
    if (id == "just")
        s = ratios ({ { 16, 15 }, { 9, 8 }, { 6, 5 }, { 5, 4 }, { 4, 3 }, { 45, 32 }, { 3, 2 }, { 8, 5 }, { 5, 3 }, { 9, 5 }, { 15, 8 } });
    else if (id == "meantone")
    {
        // 純正の長 3 度（5/4）を 4 つの 5 度で作る。5 度 = 696.578 セント。E♭〜G♯ の並び
        const double f = 1200.0 * std::log2 (5.0) / 4.0;
        auto pos = [f] (int fifths) { const double c = std::fmod (fifths * f, 1200.0); return c < 0.0 ? c + 1200.0 : c; };
        s = fromCents ({ pos (7), pos (2), pos (-3), pos (4), pos (-1), pos (6), pos (1), pos (8), pos (3), pos (-2), pos (5) });
    }
    else if (id == "pythagorean")
    {
        const double f = 1200.0 * std::log2 (1.5);
        auto pos = [f] (int fifths) { const double c = std::fmod (fifths * f, 1200.0); return c < 0.0 ? c + 1200.0 : c; };
        s = fromCents ({ pos (7), pos (2), pos (-3), pos (4), pos (-1), pos (6), pos (1), pos (8), pos (3), pos (-2), pos (5) });
    }
    else if (id == "werckmeister3")
        s = fromCents ({ 90.225, 192.180, 294.135, 390.225, 498.045, 588.270, 696.090, 792.180, 888.270, 996.090, 1092.180 });
    else if (id == "kirnberger3")
        s = fromCents ({ 90.225, 193.157, 294.135, 386.314, 498.045, 590.224, 696.578, 792.180, 889.735, 996.090, 1088.269 });
    else if (id == "24edo")
        s = edo (24);
    else if (id == "19edo")
        s = edo (19);
    else if (id == "31edo")
        s = edo (31);
    else
        s = edo (12);
    for (auto& p : presets())
        if (id == p.id)
            s.description = p.nameEn;
    return s;
}

// 画面と保存で使う設定
struct Settings
{
    juce::String preset = "12tet";  // 最初から選べる音律の ID、"file" なら sclText
    int root = 0;                   // 主音（0 = C 〜 11 = B）。12 音の音階で .kbm が無いときだけ使う
    juce::String sclText, sclName, kbmText, kbmName;

    bool isDefault() const { return preset == "12tet" && kbmText.isEmpty(); }
    bool operator== (const Settings& o) const
    {
        return preset == o.preset && root == o.root && sclText == o.sclText && sclName == o.sclName && kbmText == o.kbmText && kbmName == o.kbmName;
    }

    juce::var toVar() const
    {
        auto o = std::make_unique<juce::DynamicObject>();
        o->setProperty ("preset", preset);
        o->setProperty ("root", root);
        if (sclText.isNotEmpty())
        {
            o->setProperty ("scl", sclText);
            o->setProperty ("sclName", sclName);
        }
        if (kbmText.isNotEmpty())
        {
            o->setProperty ("kbm", kbmText);
            o->setProperty ("kbmName", kbmName);
        }
        return juce::var (o.release());
    }
    static Settings fromVar (const juce::var& v)
    {
        Settings s;
        s.preset = v.getProperty ("preset", "12tet").toString();
        s.root = juce::jlimit (0, 11, (int) v.getProperty ("root", 0));
        s.sclText = v.getProperty ("scl", {}).toString();
        s.sclName = v.getProperty ("sclName", {}).toString();
        s.kbmText = v.getProperty ("kbm", {}).toString();
        s.kbmName = v.getProperty ("kbmName", {}).toString();
        return s;
    }
};

// 設定 → 音階と割り当て → 表。12 平均律（.kbm なし）は今までと同じ計算の表
inline bool build (const Settings& st, Scale& scale, KeyMap& map, Table& table, juce::String& error)
{
    if (st.preset == "file")
    {
        if (! parseScl (st.sclText, scale, error))
            return false;
    }
    else
        scale = presetScale (st.preset);
    if (st.kbmText.isNotEmpty())
    {
        if (! parseKbm (st.kbmText, map, error))
            return false;
    }
    else
    {
        map = KeyMap();
        // 12 音で 1 周 1200 セントなら、主音を 0 段目に（A4 = 440 Hz はそのまま）
        if (scale.size() == 12 && std::abs (scale.period() - 1200.0) < 1.0e-6)
            map.middle = 60 + st.root;
    }
    if (st.isDefault())
    {
        table = equalTemperament();
        return true;
    }
    return buildTable (scale, map, table, error);
}
} // namespace Tuning
