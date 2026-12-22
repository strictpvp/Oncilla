#include "core/process.hpp"

#include <chrono>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <linux/capability.h>
#include <string_view>
#include <sys/file.h>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>

namespace {
char taskState(const std::filesystem::path& stat) {
    std::ifstream input(stat);
    std::string line;
    std::getline(input, line);
    auto end = line.rfind(')');
    return end == std::string::npos || end + 2 >= line.size() ? 0 : line[end + 2];
}

bool allThreadsStopped(int pid) {
    std::error_code error;
    std::filesystem::directory_iterator tasks("/proc/" + std::to_string(pid) + "/task", error);
    if (error) return false;
    for (; tasks != std::filesystem::directory_iterator(); tasks.increment(error)) {
        if (error) return false;
        char state = taskState(tasks->path() / "stat");
        if (state != 0 && !std::strchr("TtZX", state)) return false;
    }
    return !error;
}
}

bool Process::accessAllowed() {
    int scope = 0;
    std::ifstream("/proc/sys/kernel/yama/ptrace_scope") >> scope;
    if (scope == 0) return true;
    std::ifstream status("/proc/self/status");
    for (std::string line; std::getline(status, line);) {
        if (line.starts_with("CapEff:")) return std::stoull(line.substr(7), nullptr, 16) >> CAP_SYS_PTRACE & 1;
    }
    return false;
}

std::vector<int> Process::findJava() {
    std::vector<int> found;
    LM_EnumProcesses([](lm_process_t* process, lm_void_t* arg) -> lm_bool_t {
        struct stat info{};
        std::string directory = "/proc/" + std::to_string(process->pid);
        if (std::string_view(process->name).starts_with("java") && stat(directory.c_str(), &info) == 0 && info.st_uid == getuid()) {
            static_cast<std::vector<int>*>(arg)->push_back(static_cast<int>(process->pid));
        }
        return LM_TRUE;
    }, &found);
    return found;
}

bool Process::denied(int) {
    // Decided for the whole system by accessAllowed
    return false;
}

bool Process::alive() const {
    if (!LM_IsProcessAlive(&handle)) return false;
    char state = taskState("/proc/" + std::to_string(pid()) + "/stat");
    return state != 0 && state != 'Z' && state != 'X';
}

bool Process::readable() const {
    auto jvm = module(JVM_LIBRARY);
    auto magic = jvm ? read<std::uint32_t>(jvm->base) : std::nullopt;
    return magic == 0x464c457fU;
}

Address Process::symbol(const lm_module_t& module, const char* name) const {
    return LM_FindSymbolAddress(&module, name);
}

std::string Process::directory() const {
    std::error_code error;
    return std::filesystem::read_symlink("/proc/" + std::to_string(pid()) + "/cwd", error).string();
}

ProcessFreeze::ProcessFreeze(const Process& process) : pid(process.pid()) {
    auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(50);
    // Another Oncilla on the same game must not resume it while this one writes. The Java program is a file both can lock
    lock = open(("/proc/" + std::to_string(pid) + "/exe").c_str(), O_RDONLY | O_CLOEXEC);
    while (lock >= 0 && flock(lock, LOCK_EX | LOCK_NB) != 0) {
        if (std::chrono::steady_clock::now() >= deadline) return;
        std::this_thread::sleep_for(std::chrono::microseconds(100));
    }
    // Do not resume a game that was already stopped for another reason
    char state = taskState("/proc/" + std::to_string(pid) + "/stat");
    if (state == 0 || std::strchr("TtZX", state)) return;
    signalled = kill(pid, SIGSTOP) == 0;
    while (signalled && !stopped && std::chrono::steady_clock::now() < deadline) {
        stopped = allThreadsStopped(pid);
        if (!stopped) std::this_thread::sleep_for(std::chrono::microseconds(50));
    }
}

ProcessFreeze::~ProcessFreeze() {
    if (signalled) kill(pid, SIGCONT);
    if (lock >= 0) close(lock);
}
