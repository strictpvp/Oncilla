#pragma once

#include <libmem/libmem.h>

#include <cstdint>
#include <optional>
#include <string>
#include <type_traits>
#include <vector>

using Address = std::uintptr_t;

#ifdef _WIN32
constexpr const char* JVM_LIBRARY = "jvm.dll";
constexpr const char* LWJGL_LIBRARIES[] = {"lwjgl64.dll", "lwjgl.dll"};
#else
constexpr const char* JVM_LIBRARY = "libjvm.so";
constexpr const char* LWJGL_LIBRARIES[] = {"liblwjgl64.so", "liblwjgl.so"};
#endif

class Process {
public:
    static bool accessAllowed();
    static bool denied(int pid);
    static std::vector<int> findJava();
    static std::optional<Process> open(int pid);

    int pid() const {
        return static_cast<int>(handle.pid);
    }

    std::uint64_t startTime() const {
        return handle.start_time;
    }

    bool alive() const;
    bool readable() const;
    std::optional<lm_module_t> module(const char* name) const;
    Address symbol(const lm_module_t& module, const char* name) const;
    std::string directory() const;

    bool read(Address address, void* out, std::size_t size) const;
    bool write(Address address, const void* data, std::size_t size) const;
    std::string readString(Address address, std::size_t limit = 256) const;

    template <typename T>
    std::optional<T> read(Address address) const {
        static_assert(std::is_trivially_copyable_v<T>);
        T value;
        if (!read(address, &value, sizeof(T))) return std::nullopt;
        return value;
    }

    Address pointer(Address address) const {
        return read<Address>(address).value_or(0);
    }

private:
    lm_process_t handle{};
};

class ProcessFreeze {
public:
    explicit ProcessFreeze(const Process& process);
    ~ProcessFreeze();
    ProcessFreeze(const ProcessFreeze&) = delete;
    ProcessFreeze& operator=(const ProcessFreeze&) = delete;

    bool frozen() const {
        return stopped;
    }

private:
    int pid;
    bool signalled = false;
    [[maybe_unused]] int lock = -1;
    bool stopped = false;
};
