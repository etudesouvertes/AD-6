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
    { "shape",      "Shape (Sin-Tri)", "Sin-Tri", Kind::Float, 0, 1, 0, nullptr },
    { "drive",      "Drive",         "Drive",   Kind::Float,  0,  1, 0, nullptr },
    { "on",         "On",            "On",      Kind::Bool,   0,  1, 1, nullptr },
    { "osc",        "Osc Type",      "Osc",     Kind::Choice, 0,  1, 0, "Analog|Digital" },
} };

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
