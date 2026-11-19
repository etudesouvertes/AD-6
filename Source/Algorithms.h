#pragma once

#include <array>
#include <cstdint>

// DX7の32アルゴリズム。オペレーター番号はDX7と同じ1〜6（内部では0〜5）。
// 書式: "変調元>変調先 ...|キャリア ...|フィードバック元>フィードバック先"
// 例: アルゴリズム4・6のフィードバックは複数オペレーターをまたぐループ。
// 全ての変調は番号の大きい→小さいオペレーターへ流れるので、6→1の順に計算すればよい。
struct Algorithm
{
    std::array<std::uint8_t, 6> modMask {}; // modMask[dst] のビットi = オペレーターiがdstを変調
    std::uint8_t carrierMask = 0;
    int fbSrc = 5, fbDst = 5;
    int numCarriers = 1;
};

namespace AlgorithmTable
{
inline constexpr const char* kSpecs[32] = {
    "2>1 6>5 5>4 4>3|1 3|6>6",          //  1
    "2>1 6>5 5>4 4>3|1 3|2>2",          //  2
    "3>2 2>1 6>5 5>4|1 4|6>6",          //  3
    "3>2 2>1 6>5 5>4|1 4|4>6",          //  4
    "2>1 4>3 6>5|1 3 5|6>6",            //  5
    "2>1 4>3 6>5|1 3 5|5>6",            //  6
    "2>1 4>3 5>3 6>5|1 3|6>6",          //  7
    "2>1 4>3 5>3 6>5|1 3|4>4",          //  8
    "2>1 4>3 5>3 6>5|1 3|2>2",          //  9
    "3>2 2>1 5>4 6>4|1 4|3>3",          // 10
    "3>2 2>1 5>4 6>4|1 4|6>6",          // 11
    "2>1 4>3 5>3 6>3|1 3|2>2",          // 12
    "2>1 4>3 5>3 6>3|1 3|6>6",          // 13
    "2>1 4>3 5>4 6>4|1 3|6>6",          // 14
    "2>1 4>3 5>4 6>4|1 3|2>2",          // 15
    "2>1 3>1 4>3 5>1 6>5|1|6>6",        // 16
    "2>1 3>1 4>3 5>1 6>5|1|2>2",        // 17
    "2>1 3>1 4>1 5>4 6>5|1|3>3",        // 18
    "3>2 2>1 6>4 6>5|1 4 5|6>6",        // 19
    "3>1 3>2 5>4 6>4|1 2 4|3>3",        // 20
    "3>1 3>2 6>4 6>5|1 2 4 5|3>3",      // 21
    "2>1 6>3 6>4 6>5|1 3 4 5|6>6",      // 22
    "3>2 6>4 6>5|1 2 4 5|6>6",          // 23
    "6>3 6>4 6>5|1 2 3 4 5|6>6",        // 24
    "6>4 6>5|1 2 3 4 5|6>6",            // 25
    "3>2 5>4 6>4|1 2 4|6>6",            // 26
    "3>2 5>4 6>4|1 2 4|3>3",            // 27
    "2>1 4>3 5>4|1 3 6|5>5",            // 28
    "4>3 6>5|1 2 3 5|6>6",              // 29
    "4>3 5>4|1 2 3 6|5>5",              // 30
    "6>5|1 2 3 4 5|6>6",                // 31
    "|1 2 3 4 5 6|6>6",                 // 32
};

inline Algorithm parse (const char* s)
{
    Algorithm a;
    a.numCarriers = 0;
    int section = 0, pending = -1;
    bool arrow = false;

    for (; *s != '\0'; ++s)
    {
        const char c = *s;
        if (c == '|') { ++section; pending = -1; arrow = false; continue; }
        if (c == '>') { arrow = true; continue; }
        if (c < '1' || c > '6') continue;

        const int op = c - '1';
        if (section == 1)
        {
            a.carrierMask |= (std::uint8_t) (1u << op);
            ++a.numCarriers;
        }
        else if (! arrow)
        {
            pending = op;
        }
        else
        {
            if (section == 0) a.modMask[(size_t) op] |= (std::uint8_t) (1u << pending);
            else              { a.fbSrc = pending; a.fbDst = op; }
            arrow = false;
        }
    }
    return a;
}

inline const std::array<Algorithm, 32>& get()
{
    static const std::array<Algorithm, 32> table = []
    {
        std::array<Algorithm, 32> t {};
        for (size_t i = 0; i < 32; ++i)
            t[i] = parse (kSpecs[i]);
        return t;
    }();
    return table;
}
} // namespace AlgorithmTable
