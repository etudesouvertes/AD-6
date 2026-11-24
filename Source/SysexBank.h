#pragma once

#include <juce_core/juce_core.h>
#include "Lang.h"
#include <array>
#include <cstdint>
#include <vector>

// DX7のSysExデータ。
// - 32音色バンク: F0 43 0n 09 20 00 + 4096バイト(128バイト×32, パック形式) + チェックサム + F7 = 4104バイト
// - 1音色:       F0 43 0n 00 01 1B + 155バイト(アンパック形式) + チェックサム + F7 = 163バイト
// 音色はアンパック形式(155バイト)で保持する。オペレーターはOP6から順に21バイトずつ並ぶ。
namespace DX7Sysex
{
using Voice = std::array<std::uint8_t, 155>;

// アンパック形式のオフセット
namespace Off
{
// オペレーター内（先頭 = (5 - op) * 21, opは0=OP1）
enum { r1 = 0, l1 = 4, breakPoint = 8, leftDepth, rightDepth, leftCurve, rightCurve, rateScale, ams, velSens,
       level, mode, coarse, fine, detune };
// 全体
enum { pegRate = 126, pegLevel = 130, algorithm = 134, feedback, oscSync, lfoSpeed, lfoDelay, lfoPmd, lfoAmd,
       lfoSync, lfoWave, pms, transpose, name };
} // namespace Off

inline int opBase (int op) { return (5 - op) * 21; }

inline juce::String voiceName (const Voice& v)
{
    juce::String s;
    for (int i = 0; i < 10; ++i)
    {
        const auto c = (char) (v[(size_t) (Off::name + i)] & 0x7f);
        s << juce::String::charToString (c >= 32 && c < 127 ? c : ' ');
    }
    return s.trimEnd();
}

inline Voice unpack (const std::uint8_t* b)
{
    Voice v {};
    for (int op = 0; op < 6; ++op)
    {
        const auto* p = b + op * 17;
        auto* u = v.data() + op * 21;
        for (int i = 0; i < 11; ++i)
            u[i] = (std::uint8_t) (p[i] & 0x7f);
        u[11] = p[11] & 3;
        u[12] = (p[11] >> 2) & 3;
        u[13] = p[12] & 7;
        u[20] = (p[12] >> 3) & 15;
        u[14] = p[13] & 3;
        u[15] = (p[13] >> 2) & 7;
        u[16] = p[14] & 0x7f;
        u[17] = p[15] & 1;
        u[18] = (p[15] >> 1) & 31;
        u[19] = p[16] & 0x7f;
    }
    for (int i = 0; i < 8; ++i)
        v[(size_t) (Off::pegRate + i)] = b[102 + i] & 0x7f;
    v[Off::algorithm] = b[110] & 31;
    v[Off::feedback]  = b[111] & 7;
    v[Off::oscSync]   = (b[111] >> 3) & 1;
    for (int i = 0; i < 4; ++i)
        v[(size_t) (Off::lfoSpeed + i)] = b[112 + i] & 0x7f;
    v[Off::lfoSync]   = b[116] & 1;
    v[Off::lfoWave]   = (b[116] >> 1) & 7;
    v[Off::pms]       = (b[116] >> 4) & 7;
    v[Off::transpose] = b[117] & 0x7f;
    for (int i = 0; i < 10; ++i)
        v[(size_t) (Off::name + i)] = b[118 + i] & 0x7f;
    return v;
}

inline std::uint8_t checksum (const std::uint8_t* data, size_t n)
{
    int sum = 0;
    for (size_t i = 0; i < n; ++i)
        sum += data[i];
    return (std::uint8_t) ((-sum) & 0x7f);
}

struct ParseResult
{
    std::vector<Voice> voices;
    juce::String error;      // 空なら成功
    bool checksumOk = true;  // チェックサム不一致でも読み込みは行い、警告として返す
};

inline ParseResult parse (const juce::MemoryBlock& data)
{
    ParseResult r;
    const auto* d = static_cast<const std::uint8_t*> (data.getData());
    const auto size = data.getSize();

    // ファイル内の最初の F0 43 から探す（先頭にゴミが付いたファイルもあるため）
    for (size_t pos = 0; pos + 6 <= size; ++pos)
    {
        if (d[pos] != 0xF0 || d[pos + 1] != 0x43)
            continue;

        const auto* h = d + pos;
        if (h[3] == 0x09 && pos + 4104 <= size)
        {
            r.checksumOk = checksum (h + 6, 4096) == (h[4102] & 0x7f);
            for (int i = 0; i < 32; ++i)
                r.voices.push_back (unpack (h + 6 + i * 128));
            return r;
        }
        if (h[3] == 0x00 && pos + 163 <= size)
        {
            r.checksumOk = checksum (h + 6, 155) == (h[161] & 0x7f);
            Voice v {};
            for (size_t i = 0; i < 155; ++i)
                v[i] = h[6 + i] & 0x7f;
            r.voices.push_back (v);
            return r;
        }
    }

    // ヘッダーなしの4096バイト（生データ）にも対応
    if (size == 4096)
    {
        for (int i = 0; i < 32; ++i)
            r.voices.push_back (unpack (d + i * 128));
        return r;
    }

    r.error = Lang::tr ("DX7の音色データ（32音色バンクまたは1音色）が見つかりません", "No DX7 voice data found (32-voice bank or single voice)");
    return r;
}
} // namespace DX7Sysex
