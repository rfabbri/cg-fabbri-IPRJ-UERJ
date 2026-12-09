#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

/** Reads the first line of a file, returning std::nullopt if unavailable. */
std::optional<std::string> readFirstLine(const fs::path& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        return std::nullopt;
    }
    std::string line;
    if (!std::getline(file, line)) {
        return std::nullopt;
    }
    return line;
}

/** Reads all non-empty lines of a file. */
std::vector<std::string> readLines(const fs::path& path) {
    std::vector<std::string> lines;
    std::ifstream file(path);
    if (!file.is_open()) {
        return lines;
    }
    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty()) {
            lines.push_back(line);
        }
    }
    return lines;
}

/** Trims leading and trailing whitespace from a string. */
std::string trim(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return "";
    }
    const auto last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

/** Parses an unsigned 64-bit integer from a string, returning std::nullopt on failure. */
std::optional<std::uint64_t> parseUint64(const std::string& text) {
    try {
        std::size_t pos = 0;
        const std::string cleaned = trim(text);
        const std::uint64_t value = std::stoull(cleaned, &pos, 10);
        if (pos == 0) {
            return std::nullopt;
        }
        return value;
    } catch (...) {
        return std::nullopt;
    }
}

/** Formats a byte count using binary IEC units (GiB / MiB). */
std::string formatBytes(std::uint64_t bytes) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(2);
    constexpr double kGiB = 1024.0 * 1024.0 * 1024.0;
    constexpr double kMiB = 1024.0 * 1024.0;
    if (static_cast<double>(bytes) >= kGiB) {
        out << (static_cast<double>(bytes) / kGiB) << " GiB";
    } else {
        out << (static_cast<double>(bytes) / kMiB) << " MiB";
    }
    return out.str();
}

struct CpuInfo {
    std::string modelName = "Desconhecido";
    int cores = 0;
    int threads = 0;
    std::optional<std::uint64_t> minKhz;
    std::optional<std::uint64_t> maxKhz;
};

CpuInfo readCpuInfo() {
    CpuInfo info;
    for (const auto& line : readLines("/proc/cpuinfo")) {
        const auto colon = line.find(':');
        if (colon == std::string::npos) {
            continue;
        }
        const std::string key = trim(line.substr(0, colon));
        const std::string val = trim(line.substr(colon + 1));

        if (key == "model name" && info.modelName == "Desconhecido") {
            info.modelName = val;
        } else if (key == "cpu cores" && info.cores == 0) {
            if (auto parsed = parseUint64(val)) {
                info.cores = static_cast<int>(*parsed);
            }
        } else if (key == "siblings" && info.threads == 0) {
            if (auto parsed = parseUint64(val)) {
                info.threads = static_cast<int>(*parsed);
            }
        }
    }

    if (auto line = readFirstLine("/sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_min_freq")) {
        info.minKhz = parseUint64(*line);
    }
    if (auto line = readFirstLine("/sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_max_freq")) {
        info.maxKhz = parseUint64(*line);
    }
    return info;
}

struct MemoryInfo {
    std::optional<std::uint64_t> memTotalBytes;
    std::optional<std::uint64_t> memAvailBytes;
    std::optional<std::uint64_t> swapTotalBytes;
    std::optional<std::uint64_t> swapFreeBytes;
};

MemoryInfo readMemoryInfo() {
    MemoryInfo info;
    for (const auto& line : readLines("/proc/meminfo")) {
        const auto colon = line.find(':');
        if (colon == std::string::npos) {
            continue;
        }
        const std::string key = trim(line.substr(0, colon));
        const auto kb = parseUint64(line.substr(colon + 1));
        if (!kb) {
            continue;
        }
        const std::uint64_t bytes = *kb * 1024ULL;
        if (key == "MemTotal") {
            info.memTotalBytes = bytes;
        } else if (key == "MemAvailable") {
            info.memAvailBytes = bytes;
        } else if (key == "SwapTotal") {
            info.swapTotalBytes = bytes;
        } else if (key == "SwapFree") {
            info.swapFreeBytes = bytes;
        }
    }
    return info;
}

struct DpmClockSummary {
    std::optional<std::uint64_t> minMhz;
    std::optional<std::uint64_t> maxMhz;
    std::optional<std::uint64_t> activeMhz;
};

DpmClockSummary readDpmClocks(const fs::path& path) {
    DpmClockSummary summary;
    for (const auto& line : readLines(path)) {
        const auto colon = line.find(':');
        if (colon == std::string::npos) {
            continue;
        }
        const std::string rest = line.substr(colon + 1);
        const auto mhz = parseUint64(rest);
        if (!mhz) {
            continue;
        }
        if (!summary.minMhz || *mhz < *summary.minMhz) {
            summary.minMhz = *mhz;
        }
        if (!summary.maxMhz || *mhz > *summary.maxMhz) {
            summary.maxMhz = *mhz;
        }
        if (rest.find('*') != std::string::npos) {
            summary.activeMhz = *mhz;
        }
    }
    return summary;
}

struct GpuInfo {
    std::string cardName;
    std::string driver = "desconhecido";
    std::string pciId = "desconhecido";
    std::string pciSlot = "desconhecido";
    std::optional<std::uint64_t> vramTotalBytes;
    std::optional<std::uint64_t> vramUsedBytes;
    std::optional<std::uint64_t> gttTotalBytes;
    std::optional<std::uint64_t> gttUsedBytes;
    DpmClockSummary sclk;
    DpmClockSummary mclk;
    DpmClockSummary fclk;
    std::string powerLabel;
    std::optional<std::uint64_t> powerUw;
    std::optional<std::uint64_t> powerCapMaxUw;
};

/** Maps known PCI IDs to human-readable GPU names. */
std::string describeGpuName(const std::string& pciId) {
    if (pciId == "1002:1636") {
        return "AMD/ATI Renoir - Radeon RX Vega 6 (GPU integrada)";
    }
    return "GPU PCI " + pciId;
}

std::vector<GpuInfo> readGpus() {
    std::vector<GpuInfo> gpus;
    const fs::path drmDir = "/sys/class/drm";
    if (!fs::exists(drmDir)) {
        return gpus;
    }

    for (const auto& entry : fs::directory_iterator(drmDir)) {
        const std::string name = entry.path().filename().string();
        if (name.rfind("card", 0) != 0 || name.find('-') != std::string::npos) {
            continue;
        }

        const fs::path devDir = entry.path() / "device";
        if (!fs::exists(devDir / "uevent")) {
            continue;
        }

        GpuInfo gpu;
        gpu.cardName = name;
        for (const auto& line : readLines(devDir / "uevent")) {
            const auto eq = line.find('=');
            if (eq == std::string::npos) {
                continue;
            }
            const std::string key = line.substr(0, eq);
            const std::string val = trim(line.substr(eq + 1));
            if (key == "DRIVER") {
                gpu.driver = val;
            } else if (key == "PCI_ID") {
                gpu.pciId = val;
            } else if (key == "PCI_SLOT_NAME") {
                gpu.pciSlot = val;
            }
        }

        auto readBytes = [&](const char* filename) -> std::optional<std::uint64_t> {
            if (auto line = readFirstLine(devDir / filename)) {
                return parseUint64(*line);
            }
            return std::nullopt;
        };

        gpu.vramTotalBytes = readBytes("mem_info_vram_total");
        gpu.vramUsedBytes = readBytes("mem_info_vram_used");
        gpu.gttTotalBytes = readBytes("mem_info_gtt_total");
        gpu.gttUsedBytes = readBytes("mem_info_gtt_used");

        gpu.sclk = readDpmClocks(devDir / "pp_dpm_sclk");
        gpu.mclk = readDpmClocks(devDir / "pp_dpm_mclk");
        gpu.fclk = readDpmClocks(devDir / "pp_dpm_fclk");

        const fs::path hwmonDir = devDir / "hwmon";
        if (fs::exists(hwmonDir)) {
            for (const auto& hw : fs::directory_iterator(hwmonDir)) {
                if (auto label = readFirstLine(hw.path() / "power1_label")) {
                    gpu.powerLabel = trim(*label);
                }
                if (auto pwr = readFirstLine(hw.path() / "power1_input")) {
                    gpu.powerUw = parseUint64(*pwr);
                }
                if (auto cap = readFirstLine(hw.path() / "power1_cap_max")) {
                    gpu.powerCapMaxUw = parseUint64(*cap);
                }
                if (gpu.powerUw || gpu.powerCapMaxUw) {
                    break;
                }
            }
        }

        gpus.push_back(gpu);
    }

    return gpus;
}

void printCpu(const CpuInfo& cpu) {
    std::cout << "=== CPU ===\n";
    std::cout << "Modelo:     " << cpu.modelName << "\n";
    if (cpu.cores > 0 || cpu.threads > 0) {
        std::cout << "Nucleos:    " << cpu.cores << " fisicos / " << cpu.threads << " threads\n";
    }
    if (cpu.minKhz && cpu.maxKhz) {
        std::cout << "Frequencia: " << (*cpu.minKhz / 1000) << " MHz (min) - "
                  << (*cpu.maxKhz / 1000) << " MHz (max)\n";
    }
    std::cout << "\n";
}

void printMemory(const MemoryInfo& mem) {
    std::cout << "=== RAM ===\n";
    if (mem.memTotalBytes) {
        std::cout << "RAM Total:      " << formatBytes(*mem.memTotalBytes) << "\n";
    }
    if (mem.memAvailBytes) {
        std::cout << "RAM Disponivel: " << formatBytes(*mem.memAvailBytes) << "\n";
    }
    if (mem.swapTotalBytes) {
        std::cout << "Swap Total:     " << formatBytes(*mem.swapTotalBytes) << "\n";
    }
    std::cout << "\n";
}

void printGpus(const std::vector<GpuInfo>& gpus) {
    std::cout << "=== GPU & VRAM ===\n";
    if (gpus.empty()) {
        std::cout << "Nenhuma GPU encontrada em /sys/class/drm.\n";
        return;
    }

    for (const auto& gpu : gpus) {
        std::cout << "Dispositivo (" << gpu.cardName << "): " << describeGpuName(gpu.pciId) << "\n";
        std::cout << "Driver / PCI:       " << gpu.driver << " (" << gpu.pciId << " @ " << gpu.pciSlot << ")\n";

        if (gpu.sclk.maxMhz) {
            std::cout << std::fixed << std::setprecision(2);
            std::cout << "Clock GPU (SCLK):   max "
                      << (static_cast<double>(*gpu.sclk.maxMhz) / 1000.0) << " GHz ("
                      << *gpu.sclk.maxMhz << " MHz)";
            if (gpu.sclk.minMhz) {
                std::cout << " | min " << *gpu.sclk.minMhz << " MHz";
            }
            if (gpu.sclk.activeMhz) {
                std::cout << " | atual " << *gpu.sclk.activeMhz << " MHz";
            }
            std::cout << "\n";
        }

        if (gpu.vramTotalBytes) {
            std::cout << "VRAM Dedicada:      " << formatBytes(*gpu.vramTotalBytes);
            if (gpu.vramUsedBytes) {
                std::cout << " (em uso: " << formatBytes(*gpu.vramUsedBytes) << ")";
            }
            std::cout << "\n";
        }
        if (gpu.gttTotalBytes) {
            std::cout << "VRAM Compart. GTT:  " << formatBytes(*gpu.gttTotalBytes);
            if (gpu.gttUsedBytes) {
                std::cout << " (em uso: " << formatBytes(*gpu.gttUsedBytes) << ")";
            }
            std::cout << "\n";
        }

        if (gpu.mclk.activeMhz || gpu.mclk.maxMhz) {
            const std::uint64_t mhz = gpu.mclk.activeMhz ? *gpu.mclk.activeMhz : *gpu.mclk.maxMhz;
            std::cout << "Velocidade Memoria: " << mhz << " MHz real (MCLK)";
            if (gpu.pciId == "1002:1636") {
                std::cout << " -> ~" << (mhz * 2) << " MT/s DDR4 (compartilha RAM do sistema)";
            }
            std::cout << "\n";
        }

        if (gpu.powerCapMaxUw) {
            std::cout << "Limite Maximo GPU:  " << (*gpu.powerCapMaxUw / 1000000.0) << " W\n";
        } else if (gpu.pciId == "1002:1636") {
            std::cout << "Limite Maximo GPU:  nao isolado (iGPU compartilha TDP 65 W / PPT ~88 W da APU)\n";
        }

        if (gpu.powerUw) {
            std::cout << std::fixed << std::setprecision(1);
            std::cout << "Consumo Atual (" << (gpu.powerLabel.empty() ? "Potencia" : gpu.powerLabel)
                      << "): " << (static_cast<double>(*gpu.powerUw) / 1000000.0) << " W\n";
        }
    }
}

}  // namespace

int main() {
    std::cout << "Hello Hardware Specs!\n\n";
    printCpu(readCpuInfo());
    printMemory(readMemoryInfo());
    printGpus(readGpus());
    return 0;
}
