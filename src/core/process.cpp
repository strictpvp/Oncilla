#include "core/process.hpp"

#include <algorithm>
#include <cstring>

std::optional<Process> Process::open(int pid) {
    Process process;
    if (!LM_GetProcessEx(static_cast<lm_pid_t>(pid), &process.handle) || process.handle.bits != 64) return std::nullopt;
    return process;
}

std::optional<lm_module_t> Process::module(const char* name) const {
    lm_module_t module{};
    if (!LM_FindModuleEx(&handle, name, &module)) return std::nullopt;
    return module;
}

bool Process::read(Address address, void* out, std::size_t size) const {
    return address >= 0x1000 && LM_ReadMemoryEx(&handle, address, static_cast<lm_byte_t*>(out), size) == size;
}

bool Process::write(Address address, const void* data, std::size_t size) const {
    return address >= 0x1000 && LM_WriteMemoryEx(&handle, address, static_cast<lm_bytearray_t>(data), size) == size;
}

std::string Process::readString(Address address, std::size_t limit) const {
    std::string text;
    while (text.size() < limit) {
        char buffer[64];
        std::size_t size = std::min(sizeof(buffer), 4096 - (address + text.size()) % 4096);
        if (!read(address + text.size(), buffer, size)) return {};
        std::size_t length = strnlen(buffer, size);
        text.append(buffer, length);
        if (length < size) break;
    }
    return text;
}
