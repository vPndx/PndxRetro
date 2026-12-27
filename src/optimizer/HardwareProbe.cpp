#include "optimizer/HardwareProbe.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <thread>

#if defined(__APPLE__)
#include <mach/mach.h>
#include <mach/mach_host.h>
#include <sys/sysctl.h>
#elif defined(_WIN32)
#include <windows.h>
#endif

namespace pndx::optimizer {

namespace {

std::string toLowerAscii(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

bool containsAnyLowPowerHint(const std::string& cpuLower) {
    return cpuLower.find("a9-") != std::string::npos ||
           cpuLower.find("a6-") != std::string::npos ||
           cpuLower.find("a4-") != std::string::npos ||
           cpuLower.find("celeron") != std::string::npos ||
           cpuLower.find("pentium") != std::string::npos ||
           cpuLower.find("atom") != std::string::npos;
}

#if defined(__APPLE__)
std::string sysctlString(const char* name) {
    size_t len = 0;
    if (sysctlbyname(name, nullptr, &len, nullptr, 0) != 0 || len == 0) {
        return {};
    }
    std::string buf(len, '\0');
    if (sysctlbyname(name, buf.data(), &len, nullptr, 0) != 0) {
        return {};
    }
    while (!buf.empty() && buf.back() == '\0') {
        buf.pop_back();
    }
    return buf;
}

uint64_t sysctlUInt64(const char* name) {
    uint64_t val = 0;
    size_t len = sizeof(val);
    if (sysctlbyname(name, &val, &len, nullptr, 0) != 0) {
        return 0;
    }
    return val;
}
#endif

#if defined(__linux__)
std::string readLinuxCpuBrand() {
    std::ifstream in("/proc/cpuinfo");
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("model name", 0) == 0 || line.rfind("Model", 0) == 0) {
            const auto pos = line.find(':');
            if (pos != std::string::npos) {
                std::string val = line.substr(pos + 1);
                while (!val.empty() && (val.front() == ' ' || val.front() == '\t')) {
                    val.erase(val.begin());
                }
                if (!val.empty()) return val;
            }
        }
    }
    return "Linux CPU";
}

void readLinuxMemMb(uint64_t& totalMb, uint64_t& availMb) {
    std::ifstream in("/proc/meminfo");
    std::string key;
    uint64_t valKb = 0;
    std::string unit;
    while (in >> key >> valKb >> unit) {
        if (key == "MemTotal:") {
            totalMb = valKb / 1024;
        } else if (key == "MemAvailable:") {
            availMb = valKb / 1024;
        }
    }
}

std::optional<double> readLinuxTempCelsius() {
    std::error_code ec;
    const std::filesystem::path thermalDir("/sys/class/thermal");
    if (!std::filesystem::exists(thermalDir, ec)) {
        return std::nullopt;
    }
    for (const auto& entry : std::filesystem::directory_iterator(thermalDir, ec)) {
        const auto name = entry.path().filename().string();
        if (name.rfind("thermal_zone", 0) != 0) continue;
        std::ifstream tempIn(entry.path() / "temp");
        long milliC = 0;
        if (tempIn >> milliC) {
            if (milliC > 1000 && milliC < 130000) {
                return static_cast<double>(milliC) / 1000.0;
            }
        }
    }
    return std::nullopt;
}
#endif

} // namespace

HardwareInfo HardwareProbe::detect(const std::string& rendererName, bool rendererAccelerated) {
    HardwareInfo info;

#if defined(__APPLE__)
    info.osName = "macOS";
#if defined(__aarch64__) || defined(__arm64__)
    info.architecture = "arm64";
#else
    info.architecture = "x86_64";
#endif
    info.cpuBrand = sysctlString("machdep.cpu.brand_string");
    if (info.cpuBrand.empty()) {
        info.cpuBrand = "Apple Silicon";
    }
    const uint64_t ncpu = sysctlUInt64("hw.ncpu");
    info.cpuLogicalCores = ncpu > 0 ? static_cast<int>(ncpu)
                                    : static_cast<int>(std::max(1u, std::thread::hardware_concurrency()));
    info.totalRamMb = sysctlUInt64("hw.memsize") / (1024ULL * 1024ULL);

#elif defined(__linux__)
    info.osName = "Linux";
#if defined(__x86_64__) || defined(_M_X64)
    info.architecture = "x86_64";
#elif defined(__aarch64__)
    info.architecture = "arm64";
#else
    info.architecture = "unknown";
#endif
    info.cpuBrand = readLinuxCpuBrand();
    info.cpuLogicalCores = static_cast<int>(std::max(1u, std::thread::hardware_concurrency()));
    readLinuxMemMb(info.totalRamMb, info.availableRamMb);

#elif defined(_WIN32)
    info.osName = "Windows";
    info.architecture = "x86_64";
    info.cpuBrand = "Windows x86_64 CPU";
    info.cpuLogicalCores = static_cast<int>(std::max(1u, std::thread::hardware_concurrency()));
#else
    info.osName = "Unknown OS";
    info.architecture = "unknown";
    info.cpuBrand = "Unknown CPU";
    info.cpuLogicalCores = static_cast<int>(std::max(1u, std::thread::hardware_concurrency()));
#endif

    const std::string lowerBrand = toLowerAscii(info.cpuBrand);
    info.isAppleSilicon = (info.osName == "macOS" && info.architecture == "arm64") ||
                          (lowerBrand.find("apple m") != std::string::npos);
    info.isLowPowerCpu = !info.isAppleSilicon &&
                         (info.cpuLogicalCores <= 2 || containsAnyLowPowerHint(lowerBrand));

    if (!rendererName.empty()) {
        info.gpuRendererName = rendererName;
        info.gpuHardwareAccelerated = rendererAccelerated;
    } else if (info.isAppleSilicon) {
        info.gpuRendererName = "Apple GPU (Metal)";
        info.gpuHardwareAccelerated = true;
    }

    refreshDynamicMetrics(info);
    return info;
}

void HardwareProbe::refreshDynamicMetrics(HardwareInfo& info) {
#if defined(__APPLE__)
    vm_statistics64_data_t vmStats{};
    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    vm_size_t pageSize = 4096;
    host_page_size(mach_host_self(), &pageSize);
    if (host_statistics64(mach_host_self(), HOST_VM_INFO64,
                          reinterpret_cast<host_info64_t>(&vmStats), &count) == KERN_SUCCESS) {
        const uint64_t freePages = static_cast<uint64_t>(vmStats.free_count) +
                                   static_cast<uint64_t>(vmStats.inactive_count);
        info.availableRamMb = (freePages * static_cast<uint64_t>(pageSize)) / (1024ULL * 1024ULL);
        if (info.totalRamMb > 0 && info.availableRamMb > info.totalRamMb) {
            info.availableRamMb = info.totalRamMb;
        }
    }
    info.cpuTemperatureCelsius = std::nullopt; // Non expose sans privilege root sur Apple Silicon
#elif defined(__linux__)
    uint64_t total = 0;
    uint64_t avail = 0;
    readLinuxMemMb(total, avail);
    if (total > 0) info.totalRamMb = total;
    if (avail > 0) info.availableRamMb = avail;
    info.cpuTemperatureCelsius = readLinuxTempCelsius();
#elif defined(_WIN32)
    MEMORYSTATUSEX mem{};
    mem.dwLength = sizeof(mem);
    if (GlobalMemoryStatusEx(&mem)) {
        info.totalRamMb = mem.ullTotalPhys / (1024ULL * 1024ULL);
        info.availableRamMb = mem.ullAvailPhys / (1024ULL * 1024ULL);
    }
#else
    (void)info;
#endif
}

} // namespace pndx::optimizer
