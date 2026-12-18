#include <vulkan/vulkan.hpp>

#include <cstdint>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <unordered_set>
#include <vector>

namespace {

std::string formatVersion(uint32_t version) {
    std::ostringstream oss;
    oss << VK_API_VERSION_MAJOR(version) << '.'
        << VK_API_VERSION_MINOR(version) << '.'
        << VK_API_VERSION_PATCH(version);
    return oss.str();
}

std::string formatConformanceVersion(const vk::ConformanceVersion& v) {
    std::ostringstream oss;
    oss << static_cast<unsigned>(v.major) << '.'
        << static_cast<unsigned>(v.minor) << '.'
        << static_cast<unsigned>(v.subminor) << '.'
        << static_cast<unsigned>(v.patch);
    return oss.str();
}

std::string formatBytes(vk::DeviceSize bytes) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);
    constexpr double kKiB = 1024.0;
    constexpr double kMiB = 1024.0 * 1024.0;
    constexpr double kGiB = 1024.0 * 1024.0 * 1024.0;

    if (static_cast<double>(bytes) >= kGiB) {
        oss << (static_cast<double>(bytes) / kGiB) << " GiB";
    } else if (static_cast<double>(bytes) >= kMiB) {
        oss << (static_cast<double>(bytes) / kMiB) << " MiB";
    } else if (static_cast<double>(bytes) >= kKiB) {
        oss << (static_cast<double>(bytes) / kKiB) << " KiB";
    } else {
        oss << bytes << " B";
    }
    oss << " (" << bytes << " B)";
    return oss.str();
}

std::string formatHexId(uint32_t id) {
    std::ostringstream oss;
    oss << "0x" << std::hex << std::setw(4) << std::setfill('0') << id;
    return oss.str();
}

const char* deviceTypeToString(vk::PhysicalDeviceType type) {
    switch (type) {
        case vk::PhysicalDeviceType::eIntegratedGpu: return "GPU Integrada (INTEGRATED_GPU)";
        case vk::PhysicalDeviceType::eDiscreteGpu:   return "GPU Dedicada (DISCRETE_GPU)";
        case vk::PhysicalDeviceType::eVirtualGpu:    return "GPU Virtual (VIRTUAL_GPU)";
        case vk::PhysicalDeviceType::eCpu:           return "CPU / Software (CPU)";
        default:                                     return "Outro (OTHER)";
    }
}

std::string formatQueueFlags(vk::QueueFlags flags) {
    std::vector<std::string> parts;
    if (flags & vk::QueueFlagBits::eGraphics)      parts.emplace_back("GRAPHICS");
    if (flags & vk::QueueFlagBits::eCompute)       parts.emplace_back("COMPUTE");
    if (flags & vk::QueueFlagBits::eTransfer)      parts.emplace_back("TRANSFER");
    if (flags & vk::QueueFlagBits::eSparseBinding) parts.emplace_back("SPARSE_BINDING");
    if (flags & vk::QueueFlagBits::eProtected)     parts.emplace_back("PROTECTED");

    if (parts.empty()) return "Nenhuma";
    std::string out;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) out += " | ";
        out += parts[i];
    }
    return out;
}

std::string formatMemoryFlags(vk::MemoryPropertyFlags flags) {
    std::vector<std::string> parts;
    if (flags & vk::MemoryPropertyFlagBits::eDeviceLocal)       parts.emplace_back("DEVICE_LOCAL");
    if (flags & vk::MemoryPropertyFlagBits::eHostVisible)       parts.emplace_back("HOST_VISIBLE");
    if (flags & vk::MemoryPropertyFlagBits::eHostCoherent)      parts.emplace_back("HOST_COHERENT");
    if (flags & vk::MemoryPropertyFlagBits::eHostCached)        parts.emplace_back("HOST_CACHED");
    if (flags & vk::MemoryPropertyFlagBits::eLazilyAllocated)   parts.emplace_back("LAZILY_ALLOCATED");
    if (flags & vk::MemoryPropertyFlagBits::eProtected)         parts.emplace_back("PROTECTED");
    if (flags & vk::MemoryPropertyFlagBits::eDeviceCoherentAMD) parts.emplace_back("DEVICE_COHERENT_AMD");
    if (flags & vk::MemoryPropertyFlagBits::eDeviceUncachedAMD) parts.emplace_back("DEVICE_UNCACHED_AMD");

    if (parts.empty()) return "Nenhuma";
    std::string out;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) out += " | ";
        out += parts[i];
    }
    return out;
}

std::string formatSampleCounts(vk::SampleCountFlags counts) {
    struct Entry {
        vk::SampleCountFlagBits bit;
        const char* label;
    };
    constexpr Entry kEntries[] = {
        {vk::SampleCountFlagBits::e1,  "1x"},
        {vk::SampleCountFlagBits::e2,  "2x"},
        {vk::SampleCountFlagBits::e4,  "4x"},
        {vk::SampleCountFlagBits::e8,  "8x"},
        {vk::SampleCountFlagBits::e16, "16x"},
        {vk::SampleCountFlagBits::e32, "32x"},
        {vk::SampleCountFlagBits::e64, "64x"},
    };
    std::string out;
    for (const auto& e : kEntries) {
        if (counts & e.bit) {
            if (!out.empty()) out += ", ";
            out += e.label;
        }
    }
    return out.empty() ? "Nenhum" : out;
}

void appendPNext(void*& tailNextPtr, void* nextStruct) {
    tailNextPtr = nextStruct;
}

void printDeviceSpecs(const vk::PhysicalDevice& device, std::size_t index) {
    const auto extProps = device.enumerateDeviceExtensionProperties();
    std::unordered_set<std::string> supportedExts;
    supportedExts.reserve(extProps.size());
    for (const auto& ext : extProps) {
        supportedExts.emplace(ext.extensionName.data());
    }
    auto hasExt = [&supportedExts](const char* name) {
        return supportedExts.find(name) != supportedExts.end();
    };

    const vk::PhysicalDeviceProperties baseProps = device.getProperties();
    const uint32_t apiVer = baseProps.apiVersion;

    vk::PhysicalDeviceProperties2 props2{};
    vk::PhysicalDeviceVulkan11Properties vk11{};
    vk::PhysicalDeviceVulkan12Properties vk12{};
    vk::PhysicalDeviceVulkan13Properties vk13{};
    vk::PhysicalDevicePCIBusInfoPropertiesEXT pciInfo{};
    vk::PhysicalDeviceDrmPropertiesEXT drmInfo{};
    vk::PhysicalDeviceShaderCorePropertiesAMD amdCore1{};
    vk::PhysicalDeviceShaderCoreProperties2AMD amdCore2{};

    // Encadeia apenas structs suportadas pelo dispositivo atual via pNext
    void** tail = &props2.pNext;
    const bool hasVk11 = apiVer >= VK_API_VERSION_1_1;
    const bool hasVk12 = apiVer >= VK_API_VERSION_1_2;
    const bool hasVk13 = apiVer >= VK_API_VERSION_1_3;
    const bool hasPci = hasExt(VK_EXT_PCI_BUS_INFO_EXTENSION_NAME);
    const bool hasDrm = hasExt(VK_EXT_PHYSICAL_DEVICE_DRM_EXTENSION_NAME);
    const bool hasAmdCore1 = hasExt(VK_AMD_SHADER_CORE_PROPERTIES_EXTENSION_NAME);
    const bool hasAmdCore2 = hasExt(VK_AMD_SHADER_CORE_PROPERTIES_2_EXTENSION_NAME);
    const bool hasMemBudget = hasExt(VK_EXT_MEMORY_BUDGET_EXTENSION_NAME);

    if (hasVk11) {
        appendPNext(*tail, &vk11);
        tail = &vk11.pNext;
    }
    if (hasVk12) {
        appendPNext(*tail, &vk12);
        tail = &vk12.pNext;
    }
    if (hasVk13) {
        appendPNext(*tail, &vk13);
        tail = &vk13.pNext;
    }
    if (hasPci) {
        appendPNext(*tail, &pciInfo);
        tail = &pciInfo.pNext;
    }
    if (hasDrm) {
        appendPNext(*tail, &drmInfo);
        tail = &drmInfo.pNext;
    }
    if (hasAmdCore1) {
        appendPNext(*tail, &amdCore1);
        tail = &amdCore1.pNext;
    }
    if (hasAmdCore2) {
        appendPNext(*tail, &amdCore2);
        tail = &amdCore2.pNext;
    }

    device.getProperties2(&props2);
    const auto& p = props2.properties;
    const auto& limits = p.limits;
    const auto features = device.getFeatures();
    const auto queues = device.getQueueFamilyProperties();

    vk::PhysicalDeviceMemoryProperties2 mem2{};
    vk::PhysicalDeviceMemoryBudgetPropertiesEXT memBudget{};
    if (hasMemBudget) {
        mem2.pNext = &memBudget;
    }
    device.getMemoryProperties2(&mem2);
    const auto& mem = mem2.memoryProperties;

    std::cout << "\n============================================================\n";
    std::cout << "Dispositivo Vulkan #" << index << ": " << p.deviceName.data() << "\n";
    std::cout << "============================================================\n";

    std::cout << "[Identificacao]\n";
    std::cout << "  Tipo               : " << deviceTypeToString(p.deviceType) << "\n";
    std::cout << "  Vendor / Device ID : " << formatHexId(p.vendorID)
              << " / " << formatHexId(p.deviceID) << "\n";
    std::cout << "  API Vulkan         : " << formatVersion(p.apiVersion) << "\n";
    std::cout << "  Driver Version raw : " << p.driverVersion
              << " (decodificado: " << formatVersion(p.driverVersion) << ")\n";
    if (hasVk12) {
        std::cout << "  Driver (VK 1.2)    : " << vk12.driverName.data()
                  << " (" << vk12.driverInfo.data() << ")\n";
        std::cout << "  Conformidade       : " << formatConformanceVersion(vk12.conformanceVersion) << "\n";
    }
    std::cout << "  Extensoes          : " << extProps.size() << " suportadas\n";

    if (hasPci || hasDrm) {
        std::cout << "\n[Barramento PCI / DRM]\n";
        if (hasPci) {
            std::cout << "  PCI Bus Info       : "
                      << std::setw(4) << std::setfill('0') << std::hex << pciInfo.pciDomain << ":"
                      << std::setw(2) << std::setfill('0') << pciInfo.pciBus << ":"
                      << std::setw(2) << std::setfill('0') << pciInfo.pciDevice << "."
                      << std::dec << pciInfo.pciFunction << "\n";
        }
        if (hasDrm) {
            std::cout << "  DRM Primary / Render: "
                      << (drmInfo.hasPrimary ? (std::to_string(drmInfo.primaryMajor) + ":" + std::to_string(drmInfo.primaryMinor)) : "N/A")
                      << " / "
                      << (drmInfo.hasRender ? (std::to_string(drmInfo.renderMajor) + ":" + std::to_string(drmInfo.renderMinor)) : "N/A")
                      << "\n";
        }
    }

    if (hasVk11 || hasAmdCore1 || hasAmdCore2) {
        std::cout << "\n[Nucleos, SIMD e Execucao Paralela]\n";
        if (hasVk11) {
            std::cout << "  Subgroup Size      : " << vk11.subgroupSize << "\n";
        }
        if (hasVk13) {
            std::cout << "  Subgroup Min / Max : " << vk13.minSubgroupSize
                      << " / " << vk13.maxSubgroupSize << "\n";
        }
        if (hasAmdCore1) {
            const uint32_t cuCount = hasAmdCore2 ? amdCore2.activeComputeUnitCount
                                                 : (amdCore1.shaderEngineCount *
                                                    amdCore1.shaderArraysPerEngineCount *
                                                    amdCore1.computeUnitsPerShaderArray);
            const uint32_t totalSimds = cuCount * amdCore1.simdPerComputeUnit;
            std::cout << "  Shader Engines     : " << amdCore1.shaderEngineCount << "\n";
            std::cout << "  Arrays / Engine    : " << amdCore1.shaderArraysPerEngineCount << "\n";
            std::cout << "  CUs por Array      : " << amdCore1.computeUnitsPerShaderArray << "\n";
            if (hasAmdCore2) {
                std::cout << "  CUs Ativos (AMD)   : " << amdCore2.activeComputeUnitCount << "\n";
            }
            std::cout << "  SIMDs por CU       : " << amdCore1.simdPerComputeUnit
                      << " (Total na GPU: " << totalSimds << " unidades SIMD)\n";
            std::cout << "  Wavefront Size     : " << amdCore1.wavefrontSize
                      << " (" << amdCore1.wavefrontsPerSimd << " wavefronts/SIMD)\n";
            std::cout << "  VGPRs / SGPRs SIMD : " << amdCore1.vgprsPerSimd
                      << " / " << amdCore1.sgprsPerSimd << "\n";
            if (amdCore1.wavefrontSize == 64) {
                // Em GCN/Vega (wavefront 64), cada unidade SIMD executa 16 lanes FP32 por ciclo (4 ciclos/wavefront).
                constexpr uint32_t kGcnLanesPerSimd = 16;
                std::cout << "  ALUs FP32 (GCN/Vega): " << (totalSimds * kGcnLanesPerSimd)
                          << " (" << cuCount << " CUs x " << amdCore1.simdPerComputeUnit
                          << " SIMDs x " << kGcnLanesPerSimd << " lanes/SIMD)\n";
            }
        }
    }

    std::cout << "\n[Memoria (Heaps Vulkan)]\n";
    for (uint32_t h = 0; h < mem.memoryHeapCount; ++h) {
        const auto& heap = mem.memoryHeaps[h];
        const bool isDeviceLocal = static_cast<bool>(heap.flags & vk::MemoryHeapFlagBits::eDeviceLocal);
        std::cout << "  Heap #" << h << " [" << (isDeviceLocal ? "DEVICE_LOCAL" : "SISTEMA") << "]: "
                  << formatBytes(heap.size);
        if (hasMemBudget) {
            std::cout << " | Budget: " << formatBytes(memBudget.heapBudget[h])
                      << " | Uso: " << formatBytes(memBudget.heapUsage[h]);
        }
        std::cout << "\n";
    }
    std::cout << "  Memory Types (" << mem.memoryTypeCount << "):\n";
    for (uint32_t t = 0; t < mem.memoryTypeCount; ++t) {
        std::cout << "    Type #" << t << " (Heap " << mem.memoryTypes[t].heapIndex << "): "
                  << formatMemoryFlags(mem.memoryTypes[t].propertyFlags) << "\n";
    }

    std::cout << "\n[Filas de Comando (Queue Families)]\n";
    for (uint32_t q = 0; q < queues.size(); ++q) {
        std::cout << "  Familia #" << q << ": " << queues[q].queueCount << " fila(s) | "
                  << formatQueueFlags(queues[q].queueFlags)
                  << " | TimestampBits=" << queues[q].timestampValidBits << "\n";
    }

    std::cout << "\n[Limites e Caches de Shader]\n";
    std::cout << "  Shared/LDS (Compute): " << formatBytes(limits.maxComputeSharedMemorySize) << "\n";
    std::cout << "  WorkGroup Invocations: " << limits.maxComputeWorkGroupInvocations << "\n";
    std::cout << "  WorkGroup Size Max   : (" << limits.maxComputeWorkGroupSize[0] << ", "
              << limits.maxComputeWorkGroupSize[1] << ", "
              << limits.maxComputeWorkGroupSize[2] << ")\n";
    std::cout << "  Textura Max 1D/2D/3D : " << limits.maxImageDimension1D << " / "
              << limits.maxImageDimension2D << " / "
              << limits.maxImageDimension3D << "\n";
    std::cout << "  Framebuffer Max      : " << limits.maxFramebufferWidth << "x"
              << limits.maxFramebufferHeight
              << " (Color Attachments: " << limits.maxColorAttachments << ")\n";
    std::cout << "  MSAA (Color)         : " << formatSampleCounts(limits.framebufferColorSampleCounts) << "\n";
    std::cout << "  Push Constants Max   : " << limits.maxPushConstantsSize << " B\n";
    std::cout << "  Anisotropia Max      : " << limits.maxSamplerAnisotropy << "x\n";
    std::cout << "  Timestamp Period     : " << limits.timestampPeriod << " ns\n";

    std::cout << "\n[Recursos (Features)]\n";
    std::cout << "  geometryShader=" << (features.geometryShader ? "sim" : "nao")
              << " | tessellationShader=" << (features.tessellationShader ? "sim" : "nao")
              << " | multiDrawIndirect=" << (features.multiDrawIndirect ? "sim" : "nao") << "\n";
    std::cout << "  shaderFloat64=" << (features.shaderFloat64 ? "sim" : "nao")
              << " | shaderInt64=" << (features.shaderInt64 ? "sim" : "nao")
              << " | shaderInt16=" << (features.shaderInt16 ? "sim" : "nao") << "\n";
    std::cout << "  Compression BC=" << (features.textureCompressionBC ? "sim" : "nao")
              << " | ETC2=" << (features.textureCompressionETC2 ? "sim" : "nao")
              << " | ASTC_LDR=" << (features.textureCompressionASTC_LDR ? "sim" : "nao") << "\n";
}

} // namespace

int main() {
    try {
        uint32_t instanceVersion = VK_API_VERSION_1_0;
        if (vk::enumerateInstanceVersion(&instanceVersion) != vk::Result::eSuccess) {
            instanceVersion = VK_API_VERSION_1_0;
        }

        const auto instExts = vk::enumerateInstanceExtensionProperties();
        const auto instLayers = vk::enumerateInstanceLayerProperties();

        bool hasPortability = false;
        for (const auto& ext : instExts) {
            if (std::string(ext.extensionName.data()) == VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME) {
                hasPortability = true;
                break;
            }
        }

        std::vector<const char*> enabledExts;
        vk::InstanceCreateFlags flags{};
        if (hasPortability) {
            enabledExts.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
            flags |= vk::InstanceCreateFlagBits::eEnumeratePortabilityKHR;
        }

        const uint32_t requestedApi = (instanceVersion >= VK_API_VERSION_1_3) ? VK_API_VERSION_1_3
                                    : (instanceVersion >= VK_API_VERSION_1_2) ? VK_API_VERSION_1_2
                                    : VK_API_VERSION_1_1;

        vk::ApplicationInfo appInfo("hello-specs", 1, "cg-iprj", 1, requestedApi);
        vk::InstanceCreateInfo createInfo(
            flags,
            &appInfo,
            0, nullptr,
            static_cast<uint32_t>(enabledExts.size()), enabledExts.data()
        );

        vk::Instance instance = vk::createInstance(createInfo);

        std::cout << "=== Vulkan Specs (somente API Vulkan) ===\n";
        std::cout << "Vulkan Instance Version : " << formatVersion(instanceVersion) << "\n";
        std::cout << "Instance Extensions     : " << instExts.size() << "\n";
        std::cout << "Instance Layers         : " << instLayers.size() << "\n";

        const auto devices = instance.enumeratePhysicalDevices();
        std::cout << "Dispositivos encontrados: " << devices.size() << "\n";

        for (std::size_t i = 0; i < devices.size(); ++i) {
            printDeviceSpecs(devices[i], i);
        }

        std::cout << "\n------------------------------------------------------------\n";
        std::cout << "Nota: Dados fisicos fora da API Vulkan (clocks em GHz de CPU/GPU,\n"
                  << "caches L1/L2/L3 da CPU, velocidade DDR4-3200, temperatura e VRAM\n"
                  << "reservada pela BIOS) nao sao expostos pelo Vulkan; veja SPECS.md.\n";

        instance.destroy();
    } catch (const vk::SystemError& err) {
        std::cerr << "Erro Vulkan: " << err.what() << "\n";
        return 1;
    }

    return 0;
}
