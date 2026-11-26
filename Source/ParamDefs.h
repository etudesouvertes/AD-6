#pragma once

#include <array>
#include <juce_core/juce_core.h>

// オペレーターごとのパラメーター定義（パラメーターID = "op<n>_<suffix>"）
namespace OpParam
{
enum Index
{
    coarse, fine, detune, level, velSens,
    r1, r2, r3, r4, l1, l2, l3, l4,
    mode, rateScale, breakPoint, leftDepth, rightDepth, leftCurve, rightCurve, ams,
    shape, drive, enabled, osc,
    count
};

enum class Kind { Int, Float, Choice, Bool };

struct Def
{
    const char* suffix;
    const char* name;   // ホストに表示する名前
    const char* label;  // 画面のノブの名前
    Kind kind;
    float min, max, def;
    const char* choices; // Choiceのみ。'|'区切り
};

inline constexpr std::array<Def, count> defs { {
    { "coarse",     "Coarse",        "Coarse",  Kind::Int,    0, 31, 1, nullptr },
    { "fine",       "Fine",          "Fine",    Kind::Int,    0, 99, 0, nullptr },
    { "detune",     "Detune",        "Detune",  Kind::Int,   -7,  7, 0, nullptr },
    { "level",      "Level",         "Level",   Kind::Int,    0, 99, 0, nullptr },
    { "velSens",    "Vel Sens",      "Vel",     Kind::Int,    0,  7, 0, nullptr },
    { "r1",         "EG Rate 1",     "R1",      Kind::Int,    0, 99, 99, nullptr },
    { "r2",         "EG Rate 2",     "R2",      Kind::Int,    0, 99, 99, nullptr },
    { "r3",         "EG Rate 3",     "R3",      Kind::Int,    0, 99, 99, nullptr },
    { "r4",         "EG Rate 4",     "R4",      Kind::Int,    0, 99, 99, nullptr },
    { "l1",         "EG Level 1",    "L1",      Kind::Int,    0, 99, 99, nullptr },
    { "l2",         "EG Level 2",    "L2",      Kind::Int,    0, 99, 99, nullptr },
    { "l3",         "EG Level 3",    "L3",      Kind::Int,    0, 99, 99, nullptr },
    { "l4",         "EG Level 4",    "L4",      Kind::Int,    0, 99, 0, nullptr },
    { "mode",       "Osc Mode",      "Mode",    Kind::Choice, 0,  1, 0, "Ratio|Fixed" },
    { "rateScale",  "Rate Scaling",  "Rate Scl", Kind::Int,   0,  7, 0, nullptr },
    { "breakPoint", "Break Point",   "Brk Pt",  Kind::Int,    0, 99, 39, nullptr },
    { "leftDepth",  "Left Depth",    "L Depth", Kind::Int,    0, 99, 0, nullptr },
    { "rightDepth", "Right Depth",   "R Depth", Kind::Int,    0, 99, 0, nullptr },
    { "leftCurve",  "Left Curve",    "L Curve", Kind::Choice, 0,  3, 0, "-LIN|-EXP|+EXP|+LIN" },
    { "rightCurve", "Right Curve",   "R Curve", Kind::Choice, 0,  3, 0, "-LIN|-EXP|+EXP|+LIN" },
    { "ams",        "Amp Mod Sens",  "AMS",     Kind::Int,    0,  3, 0, nullptr },
    { "shape",      "Shape",         "Shape",   Kind::Float,  0,  2, 0, nullptr },  // 0 = Sin, 1 = Tri, 2 = Saw
    { "drive",      "Drive",         "Drive",   Kind::Float,  0,  1, 0, nullptr },
    { "on",         "On",            "On",      Kind::Bool,   0,  1, 1, nullptr },
    { "osc",        "Osc Type",      "Osc",     Kind::Choice, 0,  1, 0, "Analog|Digital" },
} };

// Shape の表示: 0 = Sin、1 = Tri、2 = Saw。途中は次の波形へ何 % 近づいたか（"Tri 40%" = サイン波から三角波へ 40%）
inline juce::String shapeText (float v)
{
    const int pct = juce::roundToInt (juce::jlimit (0.0f, 2.0f, v) * 100.0f);
    if (pct == 0)   return "Sin";
    if (pct == 100) return "Tri";
    if (pct == 200) return "Saw";
    return (pct < 100 ? "Tri " + juce::String (pct) : "Saw " + juce::String (pct - 100)) + "%";
}

inline float shapeFromText (const juce::String& text)
{
    const auto t = text.trim().toLowerCase();
    if (t.startsWith ("sin")) return 0.0f;
    if (t == "tri") return 1.0f;
    if (t == "saw") return 2.0f;
    const float pct = t.retainCharacters ("0123456789.").getFloatValue() / 100.0f;
    if (t.startsWith ("tri")) return juce::jlimit (0.0f, 1.0f, pct);
    if (t.startsWith ("saw")) return juce::jlimit (1.0f, 2.0f, 1.0f + pct);
    return juce::jlimit (0.0f, 2.0f, t.getFloatValue());
}

// Digital のときの Shape の表示: 0 Sine、0.5 Half、1 Alt、1.5 Alt Abs、2 Quarter。途中は次の波形へ何 %
inline const juce::StringArray& digitalShapeNames()
{
    static const juce::StringArray n { "Sine", "Half", "Alt", "Alt Abs", "Quarter" };
    return n;
}

inline juce::String digitalShapeText (float v)
{
    const int step = juce::roundToInt (juce::jlimit (0.0f, 2.0f, v) * 200.0f);  // 0.5 刻みの 1 区間 = 100
    const int k = step / 100, pct = step % 100;
    return pct == 0 ? digitalShapeNames()[k] : digitalShapeNames()[k + 1] + " " + juce::String (pct) + "%";
}

inline float digitalShapeFromText (const juce::String& text)
{
    const auto t = text.trim().toLowerCase();
    for (int k = digitalShapeNames().size() - 1; k >= 0; --k)
    {
        const auto name = digitalShapeNames()[k].toLowerCase();
        if (t == name)
            return (float) k * 0.5f;
        if (k > 0 && t.startsWith (name + " "))
            return juce::jlimit (0.0f, 2.0f, ((float) (k - 1) + t.fromFirstOccurrenceOf (name, false, false).retainCharacters ("0123456789.").getFloatValue() / 100.0f) * 0.5f);
    }
    return juce::jlimit (0.0f, 2.0f, t.getFloatValue());
}

// Digital のときの Drive（そのオペレーターのフィードバック）の表示: Feedback と同じ 0〜7
inline juce::String digitalFbText (float v) { return juce::String (juce::jlimit (0.0f, 1.0f, v) * 7.0f, 1); }
inline float digitalFbFromText (const juce::String& text) { return juce::jlimit (0.0f, 1.0f, text.getFloatValue() / 7.0f); }

inline juce::String id (int op, Index p) { return "op" + juce::String (op + 1) + "_" + defs[(size_t) p].suffix; }

// コピー＆ペーストの範囲（画面のページと同じ分け方）。On / Off はどれにも入れない
enum class Group { all, main, eg, keyScaling };
inline bool inGroup (Index i, Group g)
{
    switch (g)
    {
        case Group::main:       return i == coarse || i == fine || i == detune || i == level || i == velSens
                                    || i == osc || i == shape || i == drive || i == mode;
        case Group::eg:         return i >= r1 && i <= l4;
        case Group::keyScaling: return i >= rateScale && i <= ams;
        case Group::all:        return i != enabled && i != count;
    }
    return false;
}
} // namespace OpParam
