#include "core/process.hpp"

#include <windows.h>
#include <winternl.h>

#include <algorithm>
#include <cctype>
#include <memory>
#include <string_view>

namespace {
struct Close {
    void operator()(HANDLE handle) const {
        CloseHandle(handle);
    }
};

using Handle = std::unique_ptr<void, Close>;

template <typename Function>
Function native(const char* name) {
    return reinterpret_cast<Function>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), name)));
}

// Threads can still run for a moment after the suspend call. Reading their registers waits until they have stopped
bool allThreadsStopped(HANDLE process) {
    using NextThread = NTSTATUS(NTAPI*)(HANDLE, HANDLE, ACCESS_MASK, ULONG, ULONG, HANDLE*);
    static const auto nextThread = native<NextThread>("NtGetNextThread");
    if (!nextThread) return false;
    Handle thread;
    for (HANDLE next = nullptr; NT_SUCCESS(nextThread(process, thread.get(), THREAD_GET_CONTEXT, 0, 0, &next));) {
        thread.reset(next);
        CONTEXT context{};
        context.ContextFlags = CONTEXT_CONTROL;
        // Fails for threads that are just exiting, which do not touch Java objects any more
        GetThreadContext(next, &context);
    }
    return true;
}
}

bool Process::accessAllowed() {
    return true;
}

// A game started as administrator can only be opened by another administrator process
bool Process::denied(int pid) {
    Handle process(OpenProcess(PROCESS_VM_READ, FALSE, static_cast<DWORD>(pid)));
    return !process && GetLastError() == ERROR_ACCESS_DENIED;
}

std::vector<int> Process::findJava() {
    std::vector<int> found;
    LM_EnumProcesses([](lm_process_t* process, lm_void_t* arg) -> lm_bool_t {
        std::string name = process->name;
        std::ranges::transform(name, name.begin(), [](unsigned char letter) {
            return static_cast<char>(std::tolower(letter));
        });
        if (name == "java.exe" || name == "javaw.exe") static_cast<std::vector<int>*>(arg)->push_back(static_cast<int>(process->pid));
        return LM_TRUE;
    }, &found);
    return found;
}

bool Process::alive() const {
    Handle process(OpenProcess(SYNCHRONIZE, FALSE, handle.pid));
    return process && WaitForSingleObject(process.get(), 0) == WAIT_TIMEOUT;
}

bool Process::readable() const {
    auto jvm = module(JVM_LIBRARY);
    return jvm && read<std::uint16_t>(jvm->base) == IMAGE_DOS_SIGNATURE;
}

// libmem would load the DLL into this process for this, so read the export table of the game instead
Address Process::symbol(const lm_module_t& module, const char* name) const {
    auto dos = read<IMAGE_DOS_HEADER>(module.base);
    auto headers = dos ? read<IMAGE_NT_HEADERS64>(module.base + dos->e_lfanew) : std::nullopt;
    if (!headers) return 0;
    auto exports = read<IMAGE_EXPORT_DIRECTORY>(module.base + headers->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT].VirtualAddress);
    if (!exports) return 0;

    // The names are sorted
    DWORD low = 0;
    DWORD high = exports->NumberOfNames;
    while (low < high) {
        DWORD middle = low + (high - low) / 2;
        auto text = read<DWORD>(module.base + exports->AddressOfNames + middle * sizeof(DWORD));
        if (!text) return 0;
        int order = readString(module.base + *text).compare(name);
        if (order == 0) {
            auto ordinal = read<WORD>(module.base + exports->AddressOfNameOrdinals + middle * sizeof(WORD));
            auto function = ordinal ? read<DWORD>(module.base + exports->AddressOfFunctions + *ordinal * sizeof(DWORD)) : std::nullopt;
            return function ? module.base + *function : 0;
        }
        if (order < 0) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    return 0;
}

std::string Process::directory() const {
    // Offsets in the 64-bit PEB and RTL_USER_PROCESS_PARAMETERS
    constexpr Address PARAMETERS = 0x20;
    constexpr Address CURRENT_DIRECTORY = 0x38;
    using Query = NTSTATUS(NTAPI*)(HANDLE, PROCESSINFOCLASS, void*, ULONG, ULONG*);
    static const auto query = native<Query>("NtQueryInformationProcess");
    Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, handle.pid));
    PROCESS_BASIC_INFORMATION info{};
    if (!process || !query || !NT_SUCCESS(query(process.get(), ProcessBasicInformation, &info, sizeof(info), nullptr))) return {};
    auto path = read<UNICODE_STRING>(pointer(reinterpret_cast<Address>(info.PebBaseAddress) + PARAMETERS) + CURRENT_DIRECTORY);
    if (!path || path->Length == 0) return {};
    std::wstring wide(path->Length / sizeof(wchar_t), 0);
    if (!read(reinterpret_cast<Address>(path->Buffer), wide.data(), wide.size() * sizeof(wchar_t))) return {};
    while (wide.ends_with(L'\\')) {
        wide.pop_back();
    }
    std::string text(WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr), 0);
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), text.data(), static_cast<int>(text.size()), nullptr, nullptr);
    return text;
}

ProcessFreeze::ProcessFreeze(const Process& process) : pid(process.pid()) {
    using Suspend = NTSTATUS(NTAPI*)(HANDLE);
    static const auto suspend = native<Suspend>("NtSuspendProcess");
    Handle target(OpenProcess(PROCESS_SUSPEND_RESUME | PROCESS_QUERY_INFORMATION, FALSE, static_cast<DWORD>(pid)));
    if (!target || !suspend) return;
    signalled = NT_SUCCESS(suspend(target.get()));
    stopped = signalled && allThreadsStopped(target.get());
}

ProcessFreeze::~ProcessFreeze() {
    using Resume = NTSTATUS(NTAPI*)(HANDLE);
    static const auto resume = native<Resume>("NtResumeProcess");
    if (!signalled) return;
    Handle target(OpenProcess(PROCESS_SUSPEND_RESUME, FALSE, static_cast<DWORD>(pid)));
    if (target) resume(target.get());
}
