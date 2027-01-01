#include "AllocationWatch.h"
#if defined (_WIN32)
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dbghelp.h>
#include <cstring>
#pragma comment (lib, "dbghelp.lib")

namespace AllocationWatch
{
static thread_local Record* current = nullptr;
static decltype (&HeapAlloc) realAlloc = nullptr;
static decltype (&HeapReAlloc) realReAlloc = nullptr;
static decltype (&HeapFree) realFree = nullptr;

static void note (int Record::* counter) noexcept
{
    auto* r = current;
    if (r == nullptr)
        return;
    current = nullptr;  // 記録の途中で呼ばれても数えない
    ++(r->*counter);
    Record::Site s;
    s.depth = CaptureStackBackTrace (2, Record::kFrames, s.frames.data(), &s.hash);
    int i = 0;
    while (i < r->numSites && r->sites[(size_t) i].hash != s.hash)
        ++i;
    if (i < r->numSites)
        ++r->sites[(size_t) i].count;
    else if (i < Record::kSites)
    {
        s.count = 1;
        r->sites[(size_t) i] = s;
        ++r->numSites;
    }
    current = r;
}

static LPVOID WINAPI watchedAlloc (HANDLE heap, DWORD flags, SIZE_T size) { note (&Record::allocations); return realAlloc (heap, flags, size); }
static LPVOID WINAPI watchedReAlloc (HANDLE heap, DWORD flags, LPVOID p, SIZE_T size) { note (&Record::allocations); return realReAlloc (heap, flags, p, size); }
static BOOL WINAPI watchedFree (HANDLE heap, DWORD flags, LPVOID p) { note (&Record::frees); return realFree (heap, flags, p); }

// 実行ファイルのインポート表にある関数の行き先を書き換える
template <typename Fn>
static bool redirect (const char* name, Fn replacement, Fn& original)
{
    auto* base = reinterpret_cast<BYTE*> (GetModuleHandleW (nullptr));
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*> (base + reinterpret_cast<IMAGE_DOS_HEADER*> (base)->e_lfanew);
    const auto rva = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    if (rva == 0)
        return false;
    for (auto* dll = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*> (base + rva); dll->Name != 0; ++dll)
    {
        auto* names = reinterpret_cast<IMAGE_THUNK_DATA*> (base + dll->OriginalFirstThunk);
        auto* targets = reinterpret_cast<IMAGE_THUNK_DATA*> (base + dll->FirstThunk);
        for (; names->u1.AddressOfData != 0; ++names, ++targets)
        {
            if (IMAGE_SNAP_BY_ORDINAL (names->u1.Ordinal)
                || std::strcmp (reinterpret_cast<IMAGE_IMPORT_BY_NAME*> (base + names->u1.AddressOfData)->Name, name) != 0)
                continue;
            DWORD old = 0;
            if (! VirtualProtect (&targets->u1.Function, sizeof (void*), PAGE_READWRITE, &old))
                return false;
            original = reinterpret_cast<Fn> (targets->u1.Function);
            targets->u1.Function = reinterpret_cast<ULONG_PTR> (replacement);
            VirtualProtect (&targets->u1.Function, sizeof (void*), old, &old);
            return true;
        }
    }
    return false;
}

bool install()
{
    static const bool ok = redirect ("HeapAlloc", &watchedAlloc, realAlloc)
                        && redirect ("HeapReAlloc", &watchedReAlloc, realReAlloc)
                        && redirect ("HeapFree", &watchedFree, realFree);
    return ok;
}

Scope::Scope (Record& r) noexcept { current = &r; }
Scope::~Scope() { current = nullptr; }

std::vector<std::string> describe (const Record& r)
{
    const auto process = GetCurrentProcess();
    static const bool symbols = [process] { SymSetOptions (SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS); return SymInitialize (process, nullptr, TRUE) != FALSE; }();
    std::vector<std::string> lines;
    for (int i = 0; i < r.numSites; ++i)
    {
        const auto& site = r.sites[(size_t) i];
        std::string line = std::to_string (site.count) + "x ";
        int shown = 0;
        for (int f = 0; f < site.depth && shown < 6; ++f)
        {
            alignas (SYMBOL_INFO) char storage[sizeof (SYMBOL_INFO) + 512] {};
            auto* info = reinterpret_cast<SYMBOL_INFO*> (storage);
            info->SizeOfStruct = sizeof (SYMBOL_INFO);
            info->MaxNameLen = 511;
            DWORD64 offset = 0;
            const bool named = symbols && SymFromAddr (process, reinterpret_cast<DWORD64> (site.frames[(size_t) f]), &offset, info);
            const std::string name = named ? info->Name : "?";
            if (name.find ("malloc") != std::string::npos || name.find ("realloc") != std::string::npos
                || name.find ("free") == 0 || name.find ("_free") == 0 || name.find ("operator ") == 0)
                continue;  // 呼び出し元だけを見せる
            line += (shown++ > 0 ? " < " : "") + name;
        }
        lines.push_back (line);
    }
    return lines;
}

void pumpMessages()
{
    MSG m;
    while (PeekMessageW (&m, nullptr, 0, 0, PM_REMOVE))
    {
        TranslateMessage (&m);
        DispatchMessageW (&m);
    }
}
}

#elif defined (__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#include <cstdint>
#include <cstdlib>
#include <execinfo.h>

// macOS の malloc は、確保と解放のたびに、この関数（あれば）を呼ぶ。Apple の記録の道具（MallocStackLogging）が使う入口
extern "C" void (*malloc_logger) (uint32_t type, uintptr_t, uintptr_t, uintptr_t, uintptr_t result, uint32_t skip);

namespace AllocationWatch
{
static thread_local Record* current = nullptr;

static void logged (uint32_t type, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t)
{
    constexpr uint32_t allocated = 2, freed = 4;  // realloc は両方が立つ
    auto* r = current;
    if (r == nullptr || (type & (allocated | freed)) == 0)
        return;
    current = nullptr;  // 記録の途中で呼ばれても数えない
    ++((type & allocated) != 0 ? r->allocations : r->frees);
    Record::Site s;
    s.depth = backtrace (s.frames.data(), Record::kFrames);
    for (int f = 2; f < s.depth; ++f)
        s.hash = s.hash * 31 + (unsigned long) reinterpret_cast<uintptr_t> (s.frames[(size_t) f]);
    int i = 0;
    while (i < r->numSites && r->sites[(size_t) i].hash != s.hash)
        ++i;
    if (i < r->numSites)
        ++r->sites[(size_t) i].count;
    else if (i < Record::kSites)
    {
        s.count = 1;
        r->sites[(size_t) i] = s;
        ++r->numSites;
    }
    current = r;
}

bool install()
{
    void* warmUp[4];
    backtrace (warmUp, 4);  // 最初の 1 回だけ、中でメモリを確保することがある
    malloc_logger = logged;
    return true;            // 本当に数えられるかは、テストの「the watch itself」が確かめる
}

Scope::Scope (Record& r) noexcept { current = &r; }
Scope::~Scope() { current = nullptr; }

std::vector<std::string> describe (const Record& r)
{
    std::vector<std::string> lines;
    for (int i = 0; i < r.numSites; ++i)
    {
        const auto& site = r.sites[(size_t) i];
        std::string line = std::to_string (site.count) + "x ";
        if (char** names = backtrace_symbols (site.frames.data(), site.depth))
        {
            for (int f = 2; f < site.depth && f < 10; ++f)
                line += (f > 2 ? " < " : "") + std::string (names[f]);
            std::free (names);
        }
        lines.push_back (line);
    }
    return lines;
}

void pumpMessages()
{
    while (CFRunLoopRunInMode (kCFRunLoopDefaultMode, 0.0, true) == kCFRunLoopRunHandledSource) {}
}
}
#endif
