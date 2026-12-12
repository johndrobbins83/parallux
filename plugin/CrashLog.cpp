#include "CrashLog.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <mutex>

#include <algorithm>
#include <iterator>

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <dbghelp.h>
#endif

#ifndef PX_RELEASE_LABEL
 #define PX_RELEASE_LABEL ""
#endif
#ifndef JucePlugin_VersionString
 #define JucePlugin_VersionString "0.0.0"
#endif

namespace px::crashlog
{
namespace
{
constexpr int kLines = 32, kWidth = 192;
char lines[kLines][kWidth] {};
int nextLine = 0;
std::mutex linesLock, attachLock;
int attached = 0;
std::atomic<int> reports { 0 };
juce::File testFolder;

#if JUCE_WINDOWS
// Everything the handler needs is made ready beforehand, in fixed buffers: a fault is no time to
// allocate, and a stack overflow leaves almost no stack to do it with.
PVOID handler = nullptr;
HMODULE dbghelp = nullptr;
using DumpFn = BOOL (WINAPI*) (HANDLE, DWORD, HANDLE, MINIDUMP_TYPE, PMINIDUMP_EXCEPTION_INFORMATION,
                               PMINIDUMP_USER_STREAM_INFORMATION, PMINIDUMP_CALLBACK_INFORMATION);
DumpFn writeDump = nullptr;
wchar_t dir[MAX_PATH] {};
char host[128] {}, version[96] {}, built[32] {};
std::uintptr_t selfBase = 0, selfEnd = 0;
std::atomic<bool> busy { false };
char text[24576];
size_t used = 0;
wchar_t path[MAX_PATH + 64];
std::uintptr_t pcs[40];

void put (const char* format, ...)
{
    if (used >= sizeof text - 1) return;
    va_list a;
    va_start (a, format);
    const int n = std::vsnprintf (text + used, sizeof text - used, format, a);
    va_end (a);
    if (n > 0) used = std::min (sizeof text - 1, used + size_t (n));
}

bool fatal (DWORD code)
{
    switch (code)
    {
        case EXCEPTION_ACCESS_VIOLATION: case EXCEPTION_ILLEGAL_INSTRUCTION: case EXCEPTION_PRIV_INSTRUCTION:
        case EXCEPTION_INT_DIVIDE_BY_ZERO: case EXCEPTION_STACK_OVERFLOW: case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:
        case EXCEPTION_IN_PAGE_ERROR: case EXCEPTION_DATATYPE_MISALIGNMENT: case 0xC0000374 /* heap corrupted */:
            return true;
        default:
            return false;
    }
}

const char* nameOf (DWORD code)
{
    switch (code)
    {
        case EXCEPTION_ACCESS_VIOLATION:      return "access violation";
        case EXCEPTION_ILLEGAL_INSTRUCTION:   return "illegal instruction";
        case EXCEPTION_PRIV_INSTRUCTION:      return "privileged instruction";
        case EXCEPTION_INT_DIVIDE_BY_ZERO:    return "integer divide by zero";
        case EXCEPTION_STACK_OVERFLOW:        return "stack overflow";
        case EXCEPTION_ARRAY_BOUNDS_EXCEEDED: return "array bounds exceeded";
        case EXCEPTION_IN_PAGE_ERROR:         return "in-page error";
        case EXCEPTION_DATATYPE_MISALIGNMENT: return "misaligned data";
        default:                              return "heap corrupted";
    }
}

bool ours (std::uintptr_t pc) { return pc >= selfBase && pc < selfEnd; }

// "Parallux.vst3+0x1a2b3c": an address as module and offset, which the build's .pdb turns into a
// file and line.
void putWhere (std::uintptr_t pc)
{
    HMODULE m = nullptr;
    char name[MAX_PATH];
    if (GetModuleHandleExA (GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCSTR> (pc), &m) && m != nullptr
        && GetModuleFileNameA (m, name, MAX_PATH) > 0)
    {
        const char* leaf = name;
        for (const char* c = name; *c != 0; ++c) if (*c == '\\' || *c == '/') leaf = c + 1;
        put ("%s+0x%llx", leaf, (unsigned long long) (pc - reinterpret_cast<std::uintptr_t> (m)));
    }
    else put ("0x%llx", (unsigned long long) pc);
}

// The frames from where it faulted outwards, from the faulting thread's own registers. Guarded:
// a stack damaged enough to fault the walk ends the walk, not the report.
int walk (const CONTEXT* from)
{
    int n = 0;
   #if defined (_M_X64)
    static CONTEXT c;
    c = *from;
    __try
    {
        while (n < int (std::size (pcs)) && c.Rip != 0)
        {
            pcs[n++] = std::uintptr_t (c.Rip);
            DWORD64 base = 0;
            if (auto* fn = RtlLookupFunctionEntry (c.Rip, &base, nullptr))
            {
                PVOID data = nullptr;
                DWORD64 frame = 0;
                RtlVirtualUnwind (UNW_FLAG_NHANDLER, base, c.Rip, fn, &c, &data, &frame, nullptr);
            }
            else
            {
                // A leaf function: the return address is on top of the stack.
                c.Rip = *reinterpret_cast<DWORD64*> (c.Rsp);
                c.Rsp += 8;
            }
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {}
   #else
    pcs[n++] = 0;
    (void) from;
   #endif
    return n;
}

void writeReport (EXCEPTION_POINTERS* e, DWORD code, std::uintptr_t pc, int frames)
{
    SYSTEMTIME t;
    GetLocalTime (&t);
    used = 0;
    put ("Parallux %s (built %s) stopped with a fault in its own code.\r\n\r\n", version, built);
    put ("When:   %04d-%02d-%02d %02d:%02d:%02d\r\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    put ("Host:   %s\r\n", host);
    put ("What:   %s (0x%08lX) at ", nameOf (code), (unsigned long) code);
    putWhere (pc);
    put ("\r\n");
    if (code == EXCEPTION_ACCESS_VIOLATION && e->ExceptionRecord->NumberParameters >= 2)
    {
        const auto kind = e->ExceptionRecord->ExceptionInformation[0];
        put ("        %s address 0x%llx\r\n", kind == 0 ? "reading" : kind == 1 ? "writing" : "running code at",
             (unsigned long long) e->ExceptionRecord->ExceptionInformation[1]);
    }
    put ("Thread: %lu\r\n\r\nWhere it was, innermost first:\r\n", GetCurrentThreadId());
    for (int i = 0; i < frames; ++i) { put ("  "); putWhere (pcs[i]); put ("\r\n"); }
    put ("\r\nThe last things Parallux did, oldest first:\r\n");
    for (int i = 0; i < kLines; ++i)
    {
        const char* line = lines[(nextLine + i) % kLines];
        if (line[0] != 0) put ("  %s\r\n", line);
    }
    put ("\r\nThis report was written on this computer and sent nowhere. If you would like to\r\n"
         "report it, attach this file and the .dmp beside it to your feedback.\r\n");

    const int stem = _snwprintf_s (path, MAX_PATH + 64, _TRUNCATE, L"%s\\Crash %04d-%02d-%02d %02d.%02d.%02d.%03d",
                                   dir, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    if (stem <= 0) return;
    wcscpy_s (path + stem, MAX_PATH + 64 - size_t (stem), L".txt");
    HANDLE f = CreateFileW (path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    DWORD wrote = 0;
    WriteFile (f, text, DWORD (used), &wrote, nullptr);
    CloseHandle (f);
    ++reports;

    // The minidump: the threads' stacks and registers, small (MiniDumpNormal). Not after a stack
    // overflow, which leaves too little stack to write one.
    if (writeDump == nullptr || code == EXCEPTION_STACK_OVERFLOW) return;
    wcscpy_s (path + stem, MAX_PATH + 64 - size_t (stem), L".dmp");
    f = CreateFileW (path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    MINIDUMP_EXCEPTION_INFORMATION info { GetCurrentThreadId(), e, FALSE };
    writeDump (GetCurrentProcess(), GetCurrentProcessId(), f, MINIDUMP_TYPE (MiniDumpNormal | MiniDumpWithThreadInfo), &info, nullptr, nullptr);
    CloseHandle (f);
}

LONG CALLBACK onFault (EXCEPTION_POINTERS* e)
{
    const DWORD code = e->ExceptionRecord->ExceptionCode;
    if (! fatal (code) || busy.exchange (true)) return EXCEPTION_CONTINUE_SEARCH;
    const auto pc = reinterpret_cast<std::uintptr_t> (e->ExceptionRecord->ExceptionAddress);
    // After a stack overflow there is no stack to walk with: only the address it stopped at.
    const int frames = code == EXCEPTION_STACK_OVERFLOW ? 0 : walk (e->ContextRecord);
    bool mine = ours (pc);
    for (int i = 0; i < frames && ! mine; ++i) mine = ours (pcs[i]);
    if (mine) writeReport (e, code, pc, frames);
    busy = false;
    // The host carries on with it as it would have: FL shows its own message, another host may close.
    return EXCEPTION_CONTINUE_SEARCH;
}

void copyWide (const juce::File& f)
{
    const auto s = f.getFullPathName();
    wcsncpy_s (dir, MAX_PATH, s.toWideCharPointer(), _TRUNCATE);
}
#endif

juce::File reportsFolder()
{
    return testFolder != juce::File() ? testFolder
                                      : juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                                            .getChildFile ("Parallux").getChildFile ("Crash Reports");
}

// The newest twenty reports are kept, with their dumps; older ones go.
void prune (const juce::File& in)
{
    auto files = in.findChildFiles (juce::File::findFiles, false, "Crash *.txt");
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b) { return a.getFileName() > b.getFileName(); });
    for (int i = 20; i < files.size(); ++i)
    {
        files[i].withFileExtension ("dmp").deleteFile();
        files[i].deleteFile();
    }
}
}

juce::File folder() { return reportsFolder(); }

juce::String label()
{
    const juce::String extra (PX_RELEASE_LABEL);
    return juce::String (JucePlugin_VersionString) + (extra.isNotEmpty() ? " " + extra : juce::String());
}

void note (const juce::String& line)
{
    const std::lock_guard<std::mutex> l (linesLock);
    (juce::Time::getCurrentTime().formatted ("%H:%M:%S  ") + line).copyToUTF8 (lines[nextLine % kLines], kWidth);
    nextLine = (nextLine + 1) % kLines;
}

void attach()
{
    const std::lock_guard<std::mutex> l (attachLock);
    if (attached++ > 0) return;
   #if JUCE_WINDOWS
    const auto in = reportsFolder();
    in.createDirectory();
    prune (in);
    copyWide (in);
    juce::String (juce::PluginHostType().getHostDescription()).copyToUTF8 (host, sizeof host);
    label().copyToUTF8 (version, sizeof version);
    // Where Parallux lies in memory, and when it was linked (the date its .pdb carries too).
    HMODULE self = nullptr;
    if (GetModuleHandleExA (GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCSTR> (&onFault), &self) && self != nullptr)
    {
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*> (self);
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*> (reinterpret_cast<const char*> (self) + dos->e_lfanew);
        selfBase = reinterpret_cast<std::uintptr_t> (self);
        selfEnd = selfBase + nt->OptionalHeader.SizeOfImage;
        juce::Time (juce::int64 (nt->FileHeader.TimeDateStamp) * 1000).formatted ("%Y-%m-%d %H:%M").copyToUTF8 (built, sizeof built);
    }
    dbghelp = LoadLibraryW (L"dbghelp.dll");
    writeDump = dbghelp != nullptr ? reinterpret_cast<DumpFn> (reinterpret_cast<void*> (GetProcAddress (dbghelp, "MiniDumpWriteDump"))) : nullptr;
    // Called after any vectored handler the host put first, and before the host's own handling.
    handler = AddVectoredExceptionHandler (0, onFault);
    note ("opened: Parallux " + label() + " in " + juce::String (host));
   #endif
}

void detach()
{
    const std::lock_guard<std::mutex> l (attachLock);
    if (attached == 0 || --attached > 0) return;
   #if JUCE_WINDOWS
    if (handler != nullptr) RemoveVectoredExceptionHandler (handler);
    handler = nullptr;
    writeDump = nullptr;
    if (dbghelp != nullptr) FreeLibrary (dbghelp);
    dbghelp = nullptr;
   #endif
}

void useFolderForTests (const juce::File& f)
{
    testFolder = f;
   #if JUCE_WINDOWS
    copyWide (reportsFolder());
   #endif
}

int written() { return reports.load(); }
}
