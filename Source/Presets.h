#pragma once

#include <vector>
#include <utility>

// プリセット。値は実際の単位（Level 0〜99、時間は秒 など）。
// 適用時: 全パラメーターを既定値に戻し、全オペレーターのLevelを0にしてから、ここの値を設定する。
// Coarse 0 = 0.5倍。周波数比 = Coarse × (1 + Fine/100)。例: 3.5倍 = Coarse 3, Fine 17
struct Preset
{
    const char* name;
    std::vector<std::pair<const char*, double>> values;
};

inline const std::vector<Preset>& getPresets()
{
    static const std::vector<Preset> presets {
        { "Init", { { "op1_level", 99 } } },

        { "E.Piano", {
            { "algorithm", 5 }, { "feedback", 3 }, { "drift", 0.25f },
            { "op1_coarse", 1 }, { "op1_level", 99 }, { "op1_velSens", 2 }, { "op1_decay", 4.5f }, { "op1_sustain", 0 }, { "op1_release", 0.5f },
            { "op2_coarse", 1 }, { "op2_level", 70 }, { "op2_velSens", 6 }, { "op2_decay", 2.0f }, { "op2_sustain", 0.1f }, { "op2_release", 0.5f },
            { "op3_coarse", 1 }, { "op3_level", 92 }, { "op3_velSens", 2 }, { "op3_detune", 3 }, { "op3_decay", 3.0f }, { "op3_sustain", 0 }, { "op3_release", 0.5f },
            { "op4_coarse", 14 }, { "op4_level", 58 }, { "op4_velSens", 7 }, { "op4_decay", 0.25f }, { "op4_sustain", 0 }, { "op4_release", 0.2f },
            { "op5_coarse", 1 }, { "op5_level", 88 }, { "op5_detune", -3 }, { "op5_decay", 3.5f }, { "op5_sustain", 0 }, { "op5_release", 0.5f },
            { "op6_coarse", 1 }, { "op6_level", 64 }, { "op6_velSens", 5 }, { "op6_decay", 1.5f }, { "op6_sustain", 0.1f }, { "op6_release", 0.4f } } },

        { "Bass", {
            { "algorithm", 1 }, { "feedback", 0 }, { "drift", 0.15f },
            { "op1_coarse", 1 }, { "op1_level", 99 }, { "op1_velSens", 3 }, { "op1_decay", 1.5f }, { "op1_sustain", 0.5f }, { "op1_release", 0.08f }, { "op1_shape", 0.2f }, { "op1_drive", 0.35f },
            { "op2_coarse", 1 }, { "op2_level", 80 }, { "op2_velSens", 6 }, { "op2_decay", 0.35f }, { "op2_sustain", 0.25f }, { "op2_release", 0.08f },
            { "op3_coarse", 0 }, { "op3_level", 88 }, { "op3_velSens", 2 }, { "op3_decay", 1.5f }, { "op3_sustain", 0.7f }, { "op3_release", 0.08f },
            { "op4_coarse", 0 }, { "op4_level", 56 }, { "op4_velSens", 4 }, { "op4_decay", 0.2f }, { "op4_sustain", 0.1f }, { "op4_release", 0.08f } } },

        { "Strings", {
            { "algorithm", 5 }, { "feedback", 4 }, { "drift", 0.55f },
            { "op1_level", 92 }, { "op1_detune", -6 }, { "op1_velSens", 1 }, { "op1_attack", 0.45f }, { "op1_decay", 1.5f }, { "op1_sustain", 0.9f }, { "op1_release", 1.2f }, { "op1_shape", 0.1f },
            { "op2_level", 74 }, { "op2_velSens", 2 }, { "op2_attack", 0.7f }, { "op2_decay", 2.0f }, { "op2_sustain", 0.8f }, { "op2_release", 1.2f },
            { "op3_level", 92 }, { "op3_detune", 0 }, { "op3_velSens", 1 }, { "op3_attack", 0.45f }, { "op3_decay", 1.5f }, { "op3_sustain", 0.9f }, { "op3_release", 1.2f }, { "op3_shape", 0.1f },
            { "op4_level", 72 }, { "op4_velSens", 2 }, { "op4_attack", 0.7f }, { "op4_decay", 2.0f }, { "op4_sustain", 0.8f }, { "op4_release", 1.2f },
            { "op5_level", 92 }, { "op5_detune", 6 }, { "op5_velSens", 1 }, { "op5_attack", 0.45f }, { "op5_decay", 1.5f }, { "op5_sustain", 0.9f }, { "op5_release", 1.2f }, { "op5_shape", 0.1f },
            { "op6_level", 70 }, { "op6_velSens", 2 }, { "op6_attack", 0.7f }, { "op6_decay", 2.0f }, { "op6_sustain", 0.8f }, { "op6_release", 1.2f } } },

        { "Brass", {
            { "algorithm", 22 }, { "feedback", 5 }, { "drift", 0.3f },
            { "op1_level", 95 }, { "op1_velSens", 2 }, { "op1_attack", 0.06f }, { "op1_decay", 0.5f }, { "op1_sustain", 0.85f }, { "op1_release", 0.25f }, { "op1_drive", 0.25f },
            { "op2_level", 79 }, { "op2_velSens", 5 }, { "op2_attack", 0.09f }, { "op2_decay", 0.4f }, { "op2_sustain", 0.7f }, { "op2_release", 0.25f },
            { "op3_level", 88 }, { "op3_detune", -5 }, { "op3_velSens", 2 }, { "op3_attack", 0.06f }, { "op3_decay", 0.5f }, { "op3_sustain", 0.85f }, { "op3_release", 0.25f },
            { "op4_level", 88 }, { "op4_detune", 5 }, { "op4_velSens", 2 }, { "op4_attack", 0.06f }, { "op4_decay", 0.5f }, { "op4_sustain", 0.85f }, { "op4_release", 0.25f },
            { "op5_coarse", 0 }, { "op5_level", 80 }, { "op5_velSens", 2 }, { "op5_attack", 0.06f }, { "op5_decay", 0.5f }, { "op5_sustain", 0.85f }, { "op5_release", 0.25f },
            { "op6_level", 74 }, { "op6_velSens", 4 }, { "op6_attack", 0.12f }, { "op6_decay", 0.5f }, { "op6_sustain", 0.7f }, { "op6_release", 0.3f } } },

        // 膜の振動モード（1 : 1.5 : 1.98 : 2.44）を足し合わせ、高いモードほど早く減衰。
        // OP6(フィードバック)→OP5 で叩いた瞬間のノイズ、ピッチエンベロープで打撃直後の音程の揺れを作る。
        { "Timpani", {
            { "algorithm", 31 }, { "feedback", 7 }, { "drift", 0.05f },
            { "pitchEnvAmt", 1.5f }, { "pitchEnvDecay", 0.25f },
            { "op1_level", 99 }, { "op1_velSens", 3 }, { "op1_decay", 4.0f }, { "op1_sustain", 0 }, { "op1_release", 2.5f },
            { "op2_coarse", 1 }, { "op2_fine", 50 }, { "op2_level", 88 }, { "op2_velSens", 4 }, { "op2_decay", 2.0f }, { "op2_sustain", 0 }, { "op2_release", 1.5f },
            { "op3_coarse", 1 }, { "op3_fine", 98 }, { "op3_level", 83 }, { "op3_velSens", 5 }, { "op3_decay", 1.2f }, { "op3_sustain", 0 }, { "op3_release", 1.0f },
            { "op4_coarse", 2 }, { "op4_fine", 22 }, { "op4_level", 78 }, { "op4_velSens", 6 }, { "op4_decay", 0.7f }, { "op4_sustain", 0 }, { "op4_release", 0.6f },
            { "op5_coarse", 3 }, { "op5_level", 82 }, { "op5_velSens", 7 }, { "op5_decay", 0.09f }, { "op5_sustain", 0 }, { "op5_release", 0.08f },
            { "op6_coarse", 7 }, { "op6_fine", 4 }, { "op6_level", 91 }, { "op6_velSens", 5 }, { "op6_decay", 0.12f }, { "op6_sustain", 0 }, { "op6_release", 0.1f } } },

        { "Marimba", {
            { "algorithm", 5 }, { "feedback", 0 }, { "drift", 0.05f },
            { "op1_level", 99 }, { "op1_velSens", 3 }, { "op1_decay", 1.2f }, { "op1_sustain", 0 }, { "op1_release", 0.8f },
            { "op2_coarse", 4 }, { "op2_level", 64 }, { "op2_velSens", 6 }, { "op2_decay", 0.06f }, { "op2_sustain", 0 }, { "op2_release", 0.05f },
            { "op3_coarse", 4 }, { "op3_level", 74 }, { "op3_velSens", 5 }, { "op3_decay", 0.25f }, { "op3_sustain", 0 }, { "op3_release", 0.2f },
            { "op4_coarse", 10 }, { "op4_level", 46 }, { "op4_velSens", 6 }, { "op4_decay", 0.05f }, { "op4_sustain", 0 }, { "op4_release", 0.05f } } },

        { "Tubular Bell", {
            { "algorithm", 5 }, { "feedback", 0 }, { "drift", 0.1f },
            { "op1_level", 99 }, { "op1_velSens", 2 }, { "op1_decay", 8.0f }, { "op1_sustain", 0 }, { "op1_release", 4.0f },
            { "op2_coarse", 3 }, { "op2_fine", 17 }, { "op2_level", 72 }, { "op2_velSens", 5 }, { "op2_decay", 6.0f }, { "op2_sustain", 0 }, { "op2_release", 4.0f },
            { "op3_level", 90 }, { "op3_detune", 4 }, { "op3_velSens", 2 }, { "op3_decay", 7.0f }, { "op3_sustain", 0 }, { "op3_release", 4.0f },
            { "op4_coarse", 3 }, { "op4_fine", 17 }, { "op4_level", 66 }, { "op4_velSens", 5 }, { "op4_decay", 1.5f }, { "op4_sustain", 0 }, { "op4_release", 1.0f },
            { "op5_coarse", 2 }, { "op5_level", 80 }, { "op5_detune", -4 }, { "op5_velSens", 3 }, { "op5_decay", 2.0f }, { "op5_sustain", 0 }, { "op5_release", 2.0f },
            { "op6_coarse", 5 }, { "op6_level", 68 }, { "op6_velSens", 5 }, { "op6_decay", 0.4f }, { "op6_sustain", 0 }, { "op6_release", 0.4f } } },

        { "Organ", {
            { "algorithm", 32 }, { "feedback", 3 }, { "drift", 0.15f },
            { "op1_coarse", 0 }, { "op1_level", 90 }, { "op1_velSens", 0 }, { "op1_attack", 0.004f }, { "op1_decay", 0.1f }, { "op1_sustain", 1 }, { "op1_release", 0.06f }, { "op1_drive", 0.15f },
            { "op2_coarse", 1 }, { "op2_level", 95 }, { "op2_velSens", 0 }, { "op2_attack", 0.004f }, { "op2_decay", 0.1f }, { "op2_sustain", 1 }, { "op2_release", 0.06f }, { "op2_drive", 0.15f },
            { "op3_coarse", 1 }, { "op3_fine", 50 }, { "op3_level", 82 }, { "op3_velSens", 0 }, { "op3_attack", 0.004f }, { "op3_decay", 0.1f }, { "op3_sustain", 1 }, { "op3_release", 0.06f },
            { "op4_coarse", 2 }, { "op4_level", 86 }, { "op4_velSens", 0 }, { "op4_attack", 0.004f }, { "op4_decay", 0.1f }, { "op4_sustain", 1 }, { "op4_release", 0.06f },
            { "op5_coarse", 3 }, { "op5_level", 78 }, { "op5_velSens", 0 }, { "op5_attack", 0.004f }, { "op5_decay", 0.1f }, { "op5_sustain", 1 }, { "op5_release", 0.06f },
            { "op6_coarse", 4 }, { "op6_level", 75 }, { "op6_velSens", 0 }, { "op6_attack", 0.004f }, { "op6_decay", 0.1f }, { "op6_sustain", 1 }, { "op6_release", 0.06f } } },

        { "Expo Lead", {
            { "algorithm", 1 }, { "feedback", 0 }, { "fmMode", 2 }, { "drift", 0.4f },
            { "op1_level", 99 }, { "op1_velSens", 1 }, { "op1_attack", 0.005f }, { "op1_decay", 0.8f }, { "op1_sustain", 0.8f }, { "op1_release", 0.2f }, { "op1_shape", 0.5f }, { "op1_drive", 0.5f },
            { "op2_coarse", 2 }, { "op2_level", 82 }, { "op2_velSens", 4 }, { "op2_attack", 0.01f }, { "op2_decay", 0.6f }, { "op2_sustain", 0.6f }, { "op2_release", 0.2f },
            { "op3_level", 85 }, { "op3_detune", 6 }, { "op3_velSens", 1 }, { "op3_attack", 0.005f }, { "op3_decay", 0.8f }, { "op3_sustain", 0.8f }, { "op3_release", 0.2f }, { "op3_shape", 1.0f },
            { "op4_level", 74 }, { "op4_velSens", 3 }, { "op4_attack", 0.02f }, { "op4_decay", 0.8f }, { "op4_sustain", 0.5f }, { "op4_release", 0.2f }, { "op4_drive", 0.3f } } },
    };
    return presets;
}
