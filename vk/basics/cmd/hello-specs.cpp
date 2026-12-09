#include <vulkan/vulkan.h>

#include <cstdint>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace {

std::string formatVersion(uint32_t version) {
    return std::to_string(VK_VERSION_MAJOR(version)) + "." +
           std::to_string(VK_VERSION_MINOR(version)) + "." +
           std::to_string(VK_VERSION_PATCH(version));
}

const char* deviceTypeToString(VkPhysicalDeviceType type) {
    switch (type) {
        case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:
            return "GPU Integrada (iGPU)";
        case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:
            return "GPU Dedicada (dGPU)";
        case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:
            return "GPU Virtual";
        case VK_PHYSICAL_DEVICE_TYPE_CPU:
            return "CPU (implementacao Vulkan em software)";
        default:
            return "Outro";
    }
}

const char* vendorName(uint32_t vendorId) {
    switch (vendorId) {
        case 0x1002:
            return "AMD";
        case 0x10DE:
            return "NVIDIA";
        case 0x8086:
            return "Intel";
        case 0x13B5:
            return "ARM";
        case 0x5143:
            return "Qualcomm";
        case 0x106B:
            return "Apple";
        case 0x10005:
            return "Mesa (Software / llvmpipe)";
        default:
            return "Desconhecido";
    }
}

std::string formatBytes(VkDeviceSize bytes) {
    const double mib = static_cast<double>(bytes) / (1024.0 * 1024.0);
    const double gib = mib / 1024.0;
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);
    if (gib >= 1.0) {
        oss << gib << " GiB (" << std::setprecision(1) << mib << " MiB)";
    } else {
        oss << mib << " MiB";
    }
    return oss.str();
}

std::string formatMemoryPropertyFlags(VkMemoryPropertyFlags flags) {
    std::vector<std::string> parts;
    if (flags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) parts.push_back("DEVICE_LOCAL");
    if (flags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) parts.push_back("HOST_VISIBLE");
    if (flags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) parts.push_back("HOST_COHERENT");
    if (flags & VK_MEMORY_PROPERTY_HOST_CACHED_BIT) parts.push_back("HOST_CACHED");
    if (flags & VK_MEMORY_PROPERTY_LAZILY_ALLOCATED_BIT) parts.push_back("LAZILY_ALLOCATED");
    if (parts.empty()) return "Nenhuma";

    std::string out;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) out += " | ";
        out += parts[i];
    }
    return out;
}

std::string formatSubgroupOps(VkSubgroupFeatureFlags flags) {
    std::vector<std::string> parts;
    if (flags & VK_SUBGROUP_FEATURE_BASIC_BIT) parts.push_back("Basic");
    if (flags & VK_SUBGROUP_FEATURE_VOTE_BIT) parts.push_back("Vote");
    if (flags & VK_SUBGROUP_FEATURE_ARITHMETIC_BIT) parts.push_back("Arithmetic");
    if (flags & VK_SUBGROUP_FEATURE_BALLOT_BIT) parts.push_back("Ballot");
    if (flags & VK_SUBGROUP_FEATURE_SHUFFLE_BIT) parts.push_back("Shuffle");
    if (flags & VK_SUBGROUP_FEATURE_SHUFFLE_RELATIVE_BIT) parts.push_back("ShuffleRelative");
    if (flags & VK_SUBGROUP_FEATURE_CLUSTERED_BIT) parts.push_back("Clustered");
    if (flags & VK_SUBGROUP_FEATURE_QUAD_BIT) parts.push_back("Quad");
    if (parts.empty()) return "Nenhuma";

    std::string out;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) out += ", ";
        out += parts[i];
    }
    return out;
}

std::set<std::string> getDeviceExtensions(VkPhysicalDevice device) {
    uint32_t count = 0;
    vkEnumerateDeviceExtensionProperties(device, nullptr, &count, nullptr);
    std::vector<VkExtensionProperties> props(count);
    if (count > 0) {
        vkEnumerateDeviceExtensionProperties(device, nullptr, &count, props.data());
    }
    std::set<std::string> names;
    for (const auto& ext : props) {
        names.insert(ext.extensionName);
    }
    return names;
}

uint32_t queryLoaderApiVersion() {
    auto fn = reinterpret_cast<PFN_vkEnumerateInstanceVersion>(
        vkGetInstanceProcAddr(nullptr, "vkEnumerateInstanceVersion"));
    if (!fn) {
        return VK_API_VERSION_1_0;
    }
    uint32_t version = VK_API_VERSION_1_0;
    if (fn(&version) != VK_SUCCESS) {
        return VK_API_VERSION_1_0;
    }
    return version;
}

bool hasInstanceExtension(const char* name) {
    uint32_t count = 0;
    if (vkEnumerateInstanceExtensionProperties(nullptr, &count, nullptr) != VK_SUCCESS) {
        return false;
    }
    std::vector<VkExtensionProperties> exts(count);
    if (count > 0) {
        vkEnumerateInstanceExtensionProperties(nullptr, &count, exts.data());
    }
    for (const auto& ext : exts) {
        if (std::strcmp(ext.extensionName, name) == 0) {
            return true;
        }
    }
    return false;
}

void printDeviceSpecs(VkPhysicalDevice device, uint32_t index, uint32_t instanceApiVersion) {
    VkPhysicalDeviceProperties baseProps{};
    vkGetPhysicalDeviceProperties(device, &baseProps);

    const std::set<std::string> extensions = getDeviceExtensions(device);
    const auto hasExt = [&extensions](const char* name) {
        return extensions.find(name) != extensions.end();
    };

    const bool canUseProps2 =
        (instanceApiVersion >= VK_API_VERSION_1_1) &&
        (baseProps.apiVersion >= VK_API_VERSION_1_1);

    VkPhysicalDeviceProperties2 props2{};
    props2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
    void** pNextTail = &props2.pNext;

    VkPhysicalDeviceSubgroupProperties subgroupProps{};
    subgroupProps.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_PROPERTIES;
    if (canUseProps2) {
        *pNextTail = &subgroupProps;
        pNextTail = &subgroupProps.pNext;
    }

#ifdef VK_VERSION_1_2
    const bool queryDriverProps =
        canUseProps2 &&
        (baseProps.apiVersion >= VK_API_VERSION_1_2 ||
         hasExt(VK_KHR_DRIVER_PROPERTIES_EXTENSION_NAME));
    VkPhysicalDeviceDriverProperties driverProps{};
    driverProps.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES;
    if (queryDriverProps) {
        *pNextTail = &driverProps;
        pNextTail = &driverProps.pNext;
    }
#endif

#ifdef VK_VERSION_1_3
    const bool querySubgroupSizeControl =
        canUseProps2 &&
        (baseProps.apiVersion >= VK_API_VERSION_1_3 ||
         hasExt(VK_EXT_SUBGROUP_SIZE_CONTROL_EXTENSION_NAME));
    VkPhysicalDeviceSubgroupSizeControlProperties subgroupCtrlProps{};
    subgroupCtrlProps.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_SIZE_CONTROL_PROPERTIES;
    if (querySubgroupSizeControl) {
        *pNextTail = &subgroupCtrlProps;
        pNextTail = &subgroupCtrlProps.pNext;
    }
#endif

#ifdef VK_EXT_PCI_BUS_INFO_EXTENSION_NAME
    const bool queryPciBus = canUseProps2 && hasExt(VK_EXT_PCI_BUS_INFO_EXTENSION_NAME);
    VkPhysicalDevicePCIBusInfoPropertiesEXT pciProps{};
    pciProps.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PCI_BUS_INFO_PROPERTIES_EXT;
    if (queryPciBus) {
        *pNextTail = &pciProps;
        pNextTail = &pciProps.pNext;
    }
#endif

#ifdef VK_AMD_SHADER_CORE_PROPERTIES_EXTENSION_NAME
    const bool queryAmdCore1 = canUseProps2 && hasExt(VK_AMD_SHADER_CORE_PROPERTIES_EXTENSION_NAME);
    VkPhysicalDeviceShaderCorePropertiesAMD amdCore1{};
    amdCore1.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_CORE_PROPERTIES_AMD;
    if (queryAmdCore1) {
        *pNextTail = &amdCore1;
        pNextTail = &amdCore1.pNext;
    }
#endif

#ifdef VK_AMD_SHADER_CORE_PROPERTIES_2_EXTENSION_NAME
    const bool queryAmdCore2 =
        canUseProps2 && hasExt(VK_AMD_SHADER_CORE_PROPERTIES_2_EXTENSION_NAME);
    VkPhysicalDeviceShaderCoreProperties2AMD amdCore2{};
    amdCore2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_CORE_PROPERTIES_2_AMD;
    if (queryAmdCore2) {
        *pNextTail = &amdCore2;
        pNextTail = &amdCore2.pNext;
    }
#endif

#ifdef VK_NV_SHADER_SM_BUILTINS_EXTENSION_NAME
    const bool queryNvSm = canUseProps2 && hasExt(VK_NV_SHADER_SM_BUILTINS_EXTENSION_NAME);
    VkPhysicalDeviceShaderSMBuiltinsPropertiesNV nvSmProps{};
    nvSmProps.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_SM_BUILTINS_PROPERTIES_NV;
    if (queryNvSm) {
        *pNextTail = &nvSmProps;
        pNextTail = &nvSmProps.pNext;
    }
#endif

    if (canUseProps2) {
        vkGetPhysicalDeviceProperties2(device, &props2);
    } else {
        props2.properties = baseProps;
    }

    // Features (FP64 / FP16)
    VkPhysicalDeviceFeatures baseFeatures{};
    bool hasShaderFloat16 = false;
    if (canUseProps2) {
        VkPhysicalDeviceFeatures2 features2{};
        features2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
#ifdef VK_VERSION_1_2
        const bool queryFp16 =
            (baseProps.apiVersion >= VK_API_VERSION_1_2) ||
            hasExt(VK_KHR_SHADER_FLOAT16_INT8_EXTENSION_NAME);
        VkPhysicalDeviceShaderFloat16Int8Features fp16Features{};
        fp16Features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_FLOAT16_INT8_FEATURES;
        if (queryFp16) {
            features2.pNext = &fp16Features;
        }
#endif
        vkGetPhysicalDeviceFeatures2(device, &features2);
        baseFeatures = features2.features;
#ifdef VK_VERSION_1_2
        if (queryFp16) {
            hasShaderFloat16 = (fp16Features.shaderFloat16 == VK_TRUE);
        }
#endif
    } else {
        vkGetPhysicalDeviceFeatures(device, &baseFeatures);
    }

    // Memory Properties (+ Budget se suportado)
    VkPhysicalDeviceMemoryProperties2 memProps2{};
    memProps2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2;
#ifdef VK_EXT_MEMORY_BUDGET_EXTENSION_NAME
    bool hasMemBudget = false;
    VkPhysicalDeviceMemoryBudgetPropertiesEXT memBudget{};
    memBudget.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_BUDGET_PROPERTIES_EXT;
    if (canUseProps2 && hasExt(VK_EXT_MEMORY_BUDGET_EXTENSION_NAME)) {
        memProps2.pNext = &memBudget;
        hasMemBudget = true;
    }
#endif
    if (canUseProps2) {
        vkGetPhysicalDeviceMemoryProperties2(device, &memProps2);
    } else {
        vkGetPhysicalDeviceMemoryProperties(device, &memProps2.memoryProperties);
    }

    const VkPhysicalDeviceProperties& p = props2.properties;

    std::cout << "================================================================\n";
    std::cout << "Dispositivo #" << index << ": " << p.deviceName << "\n";
    std::cout << "================================================================\n";

    std::cout << "\n[1] Identificacao / Modelo\n";
    std::cout << "  Modelo (deviceName) : " << p.deviceName << "\n";
    std::cout << "  Tipo                : " << deviceTypeToString(p.deviceType) << "\n";
    std::cout << "  Fabricante          : " << vendorName(p.vendorID)
              << " (vendorID = 0x" << std::hex << std::uppercase << std::setw(4)
              << std::setfill('0') << p.vendorID << ", deviceID = 0x" << std::setw(4)
              << p.deviceID << std::dec << std::setfill(' ') << ")\n";
    std::cout << "  Vulkan API          : " << formatVersion(p.apiVersion) << "\n";
    std::cout << "  Driver Version (raw): 0x" << std::hex << p.driverVersion << std::dec << "\n";
#ifdef VK_VERSION_1_2
    if (queryDriverProps) {
        std::cout << "  Driver              : " << driverProps.driverName
                  << " (" << driverProps.driverInfo << ")\n";
    }
#endif
#ifdef VK_EXT_PCI_BUS_INFO_EXTENSION_NAME
    if (queryPciBus) {
        std::cout << "  Barramento PCI      : "
                  << std::hex << std::setfill('0')
                  << std::setw(4) << pciProps.pciDomain << ":"
                  << std::setw(2) << pciProps.pciBus << ":"
                  << std::setw(2) << pciProps.pciDevice << "."
                  << pciProps.pciFunction
                  << std::dec << std::setfill(' ') << "\n";
    }
#endif

    // Memoria (VRAM / Host)
    std::cout << "\n[2] Memoria (VRAM / Heaps visiveis ao Vulkan)\n";
    const VkPhysicalDeviceMemoryProperties& mp = memProps2.memoryProperties;
    VkDeviceSize totalDeviceLocal = 0;
    VkDeviceSize totalHostOnly = 0;

    for (uint32_t h = 0; h < mp.memoryHeapCount; ++h) {
        const bool isDeviceLocal =
            (mp.memoryHeaps[h].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) != 0;
        if (isDeviceLocal) {
            totalDeviceLocal += mp.memoryHeaps[h].size;
        } else {
            totalHostOnly += mp.memoryHeaps[h].size;
        }
        std::cout << "  Heap " << h << " ["
                  << (isDeviceLocal ? "DEVICE_LOCAL / VRAM" : "HOST / RAM compartilhada")
                  << "]: " << formatBytes(mp.memoryHeaps[h].size);
#ifdef VK_EXT_MEMORY_BUDGET_EXTENSION_NAME
        if (hasMemBudget) {
            std::cout << " | budget: " << formatBytes(memBudget.heapBudget[h])
                      << " | uso: " << formatBytes(memBudget.heapUsage[h]);
        }
#endif
        std::cout << "\n";
    }
    std::cout << "  Total DEVICE_LOCAL (VRAM) : " << formatBytes(totalDeviceLocal) << "\n";
    std::cout << "  Total HOST (RAM visivel)  : " << formatBytes(totalHostOnly) << "\n";
    std::cout << "  Total combinada (GPU)     : "
              << formatBytes(totalDeviceLocal + totalHostOnly) << "\n";
    std::cout << "  Tipos de memoria (" << mp.memoryTypeCount << "):\n";
    for (uint32_t t = 0; t < mp.memoryTypeCount; ++t) {
        std::cout << "    Tipo " << std::setw(2) << t << " -> Heap "
                  << mp.memoryTypes[t].heapIndex << " | "
                  << formatMemoryPropertyFlags(mp.memoryTypes[t].propertyFlags) << "\n";
    }
    std::cout << "  Velocidade RAM/VRAM (MT/s, MHz, banda): Nao disponivel via Vulkan\n";

    // Unidades SIMD, Cores e ALUs FP
    std::cout << "\n[3] Unidades SIMD, Cores (CUs/SMs) e Ponto Flutuante\n";
    std::cout << "  Precisao FP suportada : FP32 (padrao)"
              << (hasShaderFloat16 ? ", FP16" : "")
              << (baseFeatures.shaderFloat64 ? ", FP64" : "") << "\n";

    if (canUseProps2) {
        std::cout << "  Subgroup Size (Wavefront/Warp): " << subgroupProps.subgroupSize
                  << " threads/pistas logicas (" << (subgroupProps.subgroupSize * 32)
                  << " bits logicos em FP32)\n";
        std::cout << "  Operacoes Subgroup            : "
                  << formatSubgroupOps(subgroupProps.supportedOperations) << "\n";
    }
#ifdef VK_VERSION_1_3
    if (querySubgroupSizeControl) {
        std::cout << "  Subgroup Size Control         : min=" << subgroupCtrlProps.minSubgroupSize
                  << ", max=" << subgroupCtrlProps.maxSubgroupSize
                  << ", maxComputeWorkgroupSubgroups="
                  << subgroupCtrlProps.maxComputeWorkgroupSubgroups << "\n";
    }
#endif

    std::cout << "  Compute Shared Memory (LDS)   : "
              << (p.limits.maxComputeSharedMemorySize / 1024.0) << " KiB ("
              << p.limits.maxComputeSharedMemorySize << " bytes)\n";
    std::cout << "  Max Workgroup Invocations     : " << p.limits.maxComputeWorkGroupInvocations
              << " (max size: " << p.limits.maxComputeWorkGroupSize[0] << " x "
              << p.limits.maxComputeWorkGroupSize[1] << " x "
              << p.limits.maxComputeWorkGroupSize[2] << ")\n";

    bool printedVendorCores = false;

#ifdef VK_AMD_SHADER_CORE_PROPERTIES_EXTENSION_NAME
    if (queryAmdCore1) {
        printedVendorCores = true;
        uint32_t totalCUs =
            amdCore1.shaderEngineCount *
            amdCore1.shaderArraysPerEngineCount *
            amdCore1.computeUnitsPerShaderArray;
#ifdef VK_AMD_SHADER_CORE_PROPERTIES_2_EXTENSION_NAME
        if (queryAmdCore2 && amdCore2.activeComputeUnitCount > 0) {
            totalCUs = amdCore2.activeComputeUnitCount;
        }
#endif
        const uint32_t totalSimds = totalCUs * amdCore1.simdPerComputeUnit;

        std::cout << "\n  --- Extensao AMD (VK_AMD_shader_core_properties"
#ifdef VK_AMD_SHADER_CORE_PROPERTIES_2_EXTENSION_NAME
                  << (queryAmdCore2 ? " + properties2" : "")
#endif
                  << ") ---\n";
        std::cout << "  Shader Engines                : " << amdCore1.shaderEngineCount << "\n";
        std::cout << "  Shader Arrays / Engine        : " << amdCore1.shaderArraysPerEngineCount
                  << "\n";
        std::cout << "  Compute Units / Shader Array  : " << amdCore1.computeUnitsPerShaderArray
                  << "\n";
#ifdef VK_AMD_SHADER_CORE_PROPERTIES_2_EXTENSION_NAME
        if (queryAmdCore2) {
            std::cout << "  Compute Units (CUs) ativos    : " << amdCore2.activeComputeUnitCount
                      << "\n";
        }
#endif
        std::cout << "  Unidades SIMD / CU            : " << amdCore1.simdPerComputeUnit << "\n";
        std::cout << "  QUANTIDADE DE UNIDADES SIMD   : " << totalSimds
                  << " (" << totalCUs << " CUs x " << amdCore1.simdPerComputeUnit
                  << " SIMDs/CU)\n";
        std::cout << "  Wavefront Size                : " << amdCore1.wavefrontSize
                  << " threads\n";
        std::cout << "  Wavefronts maximos / SIMD     : " << amdCore1.wavefrontsPerSimd << "\n";
        std::cout << "  VGPRs / SIMD                  : " << amdCore1.vgprsPerSimd
                  << " | SGPRs / SIMD: " << amdCore1.sgprsPerSimd << "\n";

        // Em AMD GCN/Vega (4 SIMDs/CU, Wave64): cada SIMD executa 16 pistas FP32/ciclo (Wave64 em 4 ciclos).
        // Em AMD RDNA (2 SIMDs/CU, Wave32): cada SIMD executa 32 pistas FP32/ciclo (64 ALUs/CU).
        if (amdCore1.simdPerComputeUnit == 4 && amdCore1.wavefrontSize == 64) {
            const uint32_t alusPerSimd = amdCore1.wavefrontSize / 4; // 16
            const uint32_t totalAlus = totalSimds * alusPerSimd;
            std::cout << "  Tamanho fisico SIMD (GCN/Vega): " << alusPerSimd
                      << " ALUs FP32/ciclo (" << (alusPerSimd * 32)
                      << " bits; Wave64 em 4 ciclos)\n";
            std::cout << "  TOTAL DE ALUs FP32 (estimado) : " << totalAlus
                      << " (" << totalSimds << " SIMDs x " << alusPerSimd
                      << " ALUs/SIMD; derivacao arquitetural GCN/Vega)\n";
        } else if (amdCore1.simdPerComputeUnit == 2 && amdCore1.wavefrontSize == 32) {
            const uint32_t alusPerSimd = 32;
            const uint32_t totalAlus = totalSimds * alusPerSimd;
            std::cout << "  Tamanho fisico SIMD (RDNA)    : " << alusPerSimd
                      << " ALUs FP32/ciclo (" << (alusPerSimd * 32) << " bits)\n";
            std::cout << "  TOTAL DE ALUs FP32 (estimado) : " << totalAlus
                      << " (" << totalSimds << " SIMDs x " << alusPerSimd
                      << " ALUs/SIMD; derivacao arquitetural RDNA)\n";
        } else {
            std::cout << "  TOTAL DE ALUs FP32            : Nao informado diretamente pela extensao\n";
        }
    }
#endif

#ifdef VK_NV_SHADER_SM_BUILTINS_EXTENSION_NAME
    if (queryNvSm) {
        printedVendorCores = true;
        std::cout << "\n  --- Extensao NVIDIA (VK_NV_shader_sm_builtins) ---\n";
        std::cout << "  Streaming Multiprocessors (SM): " << nvSmProps.shaderSMCount << "\n";
        std::cout << "  Warps maximos / SM            : " << nvSmProps.shaderWarpsPerSM << "\n";
        std::cout << "  TOTAL DE ALUs FP32 (CUDA)     : Nao informado diretamente pelo Vulkan\n";
    }
#endif

    if (!printedVendorCores) {
        std::cout << "  Cores (CUs/SMs), SIMDs e ALUs : Nao exposto pelo Vulkan Core neste dispositivo\n";
    }

    // Clock, Potencia e Limitacoes do Vulkan
    std::cout << "\n[4] Clock (GHz), Potencia (Watts) e CPU\n";
    std::cout << "  Periodo de Timestamp (limits) : " << p.limits.timestampPeriod
              << " ns/tick (resolucao de timer, NAO e o clock de shader)\n";
    std::cout << "  Clock da GPU (GHz)            : Nao disponivel via Vulkan\n";
    std::cout << "  Potencia maxima (Watts/TDP)   : Nao disponivel via Vulkan\n";
    std::cout << "  CPU (modelo, cores, AVX/SIMD) : Nao disponivel via Vulkan\n\n";
}

} // namespace

int main() {
    const uint32_t loaderVersion = queryLoaderApiVersion();
    uint32_t requestedApi = VK_API_VERSION_1_0;
#ifdef VK_API_VERSION_1_1
    if (loaderVersion >= VK_API_VERSION_1_1) requestedApi = VK_API_VERSION_1_1;
#endif
#ifdef VK_API_VERSION_1_2
    if (loaderVersion >= VK_API_VERSION_1_2) requestedApi = VK_API_VERSION_1_2;
#endif
#ifdef VK_API_VERSION_1_3
    if (loaderVersion >= VK_API_VERSION_1_3) requestedApi = VK_API_VERSION_1_3;
#endif

    VkApplicationInfo appInfo{};
    appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    appInfo.pApplicationName = "hello-specs";
    appInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
    appInfo.pEngineName = "NoEngine";
    appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
    appInfo.apiVersion = requestedApi;

    std::vector<const char*> instanceExtensions;
    VkInstanceCreateFlags instanceFlags = 0;

#ifdef VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME
    if (hasInstanceExtension(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME)) {
        instanceExtensions.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
        instanceFlags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
    }
#endif

    VkInstanceCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    createInfo.flags = instanceFlags;
    createInfo.pApplicationInfo = &appInfo;
    createInfo.enabledExtensionCount = static_cast<uint32_t>(instanceExtensions.size());
    createInfo.ppEnabledExtensionNames =
        instanceExtensions.empty() ? nullptr : instanceExtensions.data();

    VkInstance instance = VK_NULL_HANDLE;
    VkResult res = vkCreateInstance(&createInfo, nullptr, &instance);
    if (res != VK_SUCCESS) {
        std::cerr << "Erro ao criar VkInstance (VkResult = " << res << ").\n";
        return 1;
    }

    uint32_t deviceCount = 0;
    res = vkEnumeratePhysicalDevices(instance, &deviceCount, nullptr);
    if (res != VK_SUCCESS || deviceCount == 0) {
        std::cerr << "Nenhum dispositivo fisico Vulkan encontrado (VkResult = " << res << ").\n";
        vkDestroyInstance(instance, nullptr);
        return 1;
    }

    std::vector<VkPhysicalDevice> devices(deviceCount);
    vkEnumeratePhysicalDevices(instance, &deviceCount, devices.data());

    std::cout << "Vulkan Loader API: " << formatVersion(loaderVersion)
              << " | Solicitada: " << formatVersion(requestedApi) << "\n";
    std::cout << "Dispositivos fisicos encontrados: " << deviceCount << "\n\n";

    for (uint32_t i = 0; i < deviceCount; ++i) {
        printDeviceSpecs(devices[i], i, requestedApi);
    }

    vkDestroyInstance(instance, nullptr);
    return 0;
}
