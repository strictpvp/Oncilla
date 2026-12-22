#include "core/process.hpp"

#include <filesystem>
#include <fstream>
#include <linux/capability.h>
#include <string_view>
#include <sys/stat.h>
#include <unistd.h>

namespace {
char taskState(const std::filesystem::path& stat) {
    std::ifstream input(stat);
    std::string line;
    std::getline(input, line);
    auto end = line.rfind(')');
    return end == std::string::npos || end + 2 >= line.size() ? 0 : line[end + 2];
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
