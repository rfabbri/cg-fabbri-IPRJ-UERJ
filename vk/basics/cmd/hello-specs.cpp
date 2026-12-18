#include <vulkan/vulkan.hpp>

#include <cstdint>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <unordered_set>
#include <vector>

namespace {

std::string formatBytes(vk::DeviceSize bytes) {
    constexpr double kMiB = 1024.0 * 1024.0;
    constexpr double kGiB = 1024.0 * 1024.0 * 1024.0;
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2)
        << (static_cast<double>(bytes) / kGiB) << " GiB ("
        << std::setprecision(0) << (static_cast<double>(bytes) / kMiB) << " MiB)";
    return oss.str();
}

std::string formatVersion(uint32_t version) {
    std::ostringstream oss;
    oss << VK_API_VERSION_MAJOR(version) << "."
        << VK_API_VERSION_MINOR(version) << "."
        << VK_API_VERSION_PATCH(version);
    return oss.str();
}

std::string formatHex32(uint32_t value) {
    std::ostringstream oss;
    oss << "0x" << std::hex << std::setw(4) << std::setfill('0') << value;
    return oss.str();
}

const char* deviceTypeToString(vk::PhysicalDeviceType type) {
    switch (type) {
        case vk::PhysicalDeviceType::eIntegratedGpu: return "GPU Integrada (Integrated GPU)";
        case vk::PhysicalDeviceType::eDiscreteGpu:   return "GPU Dedicada (Discrete GPU)";
        case vk::PhysicalDeviceType::eVirtualGpu:    return "GPU Virtual (Virtual GPU)";
        case vk::PhysicalDeviceType::eCpu:           return "Software / CPU (Rasterizador)";
        default:                                     return "Outro";
    }
}

void chainStruct(vk::BaseOutStructure& head, vk::BaseOutStructure& node) {
    node.pNext = head.pNext;
    head.pNext = &node;
}

template <typename T>
vk::BaseOutStructure& asBaseOut(T& s) {
    return *reinterpret_cast<vk::BaseOutStructure*>(&s);
}

std::unordered_set<std::string> getSupportedExtensions(const vk::PhysicalDevice& device) {
    std::unordered_set<std::string> supported;
    for (const auto& ext : device.enumerateDeviceExtensionProperties()) {
        supported.emplace(ext.extensionName.data());
    }
    return supported;
}

void printDeviceSpecs(size_t index, const vk::PhysicalDevice& physDevice) {
    const auto exts = getSupportedExtensions(physDevice);
    const auto basicProps = physDevice.getProperties();
    const bool supportsProps2 = (basicProps.apiVersion >= VK_API_VERSION_1_1);

    vk::PhysicalDeviceProperties2 props2;
    vk::PhysicalDeviceDriverProperties driverProps;
    vk::PhysicalDevicePCIBusInfoPropertiesEXT pciProps;
    vk::PhysicalDeviceShaderCorePropertiesAMD amdCoreProps;
    vk::PhysicalDeviceShaderCoreProperties2AMD amdCoreProps2;
    vk::PhysicalDeviceShaderSMBuiltinsPropertiesNV nvSmProps;
    vk::PhysicalDeviceShaderCorePropertiesARM armCoreProps;

    const bool hasDriverProps =
        supportsProps2 &&
        (basicProps.apiVersion >= VK_API_VERSION_1_2 ||
         exts.count(VK_KHR_DRIVER_PROPERTIES_EXTENSION_NAME) > 0);
    const bool hasPciBusInfo =
        supportsProps2 && exts.count(VK_EXT_PCI_BUS_INFO_EXTENSION_NAME) > 0;
    const bool hasAmdCore =
        supportsProps2 && exts.count(VK_AMD_SHADER_CORE_PROPERTIES_EXTENSION_NAME) > 0;
    const bool hasAmdCore2 =
        supportsProps2 && exts.count(VK_AMD_SHADER_CORE_PROPERTIES_2_EXTENSION_NAME) > 0;
    const bool hasNvSm =
        supportsProps2 && exts.count(VK_NV_SHADER_SM_BUILTINS_EXTENSION_NAME) > 0;
    const bool hasArmCore =
        supportsProps2 && exts.count(VK_ARM_SHADER_CORE_PROPERTIES_EXTENSION_NAME) > 0;

    if (supportsProps2) {
        if (hasDriverProps) chainStruct(asBaseOut(props2), asBaseOut(driverProps));
        if (hasPciBusInfo)  chainStruct(asBaseOut(props2), asBaseOut(pciProps));
        if (hasAmdCore)     chainStruct(asBaseOut(props2), asBaseOut(amdCoreProps));
        if (hasAmdCore2)    chainStruct(asBaseOut(props2), asBaseOut(amdCoreProps2));
        if (hasNvSm)        chainStruct(asBaseOut(props2), asBaseOut(nvSmProps));
        if (hasArmCore)     chainStruct(asBaseOut(props2), asBaseOut(armCoreProps));
        physDevice.getProperties2(&props2);
    } else {
        props2.properties = basicProps;
    }

    const auto& props = props2.properties;

    vk::PhysicalDeviceMemoryProperties2 memProps2;
    vk::PhysicalDeviceMemoryBudgetPropertiesEXT budgetProps;
    const bool hasMemBudget =
        supportsProps2 && exts.count(VK_EXT_MEMORY_BUDGET_EXTENSION_NAME) > 0;

    if (supportsProps2) {
        if (hasMemBudget) {
            chainStruct(asBaseOut(memProps2), asBaseOut(budgetProps));
        }
        physDevice.getMemoryProperties2(&memProps2);
    } else {
        memProps2.memoryProperties = physDevice.getMemoryProperties();
    }

    const auto& memProps = memProps2.memoryProperties;
    vk::DeviceSize deviceLocalBytes = 0;
    vk::DeviceSize deviceLocalBudgetBytes = 0;
    vk::DeviceSize hostOnlyBytes = 0;

    for (uint32_t i = 0; i < memProps.memoryHeapCount; ++i) {
        const auto& heap = memProps.memoryHeaps[i];
        if (heap.flags & vk::MemoryHeapFlagBits::eDeviceLocal) {
            deviceLocalBytes += heap.size;
            if (hasMemBudget) {
                deviceLocalBudgetBytes += budgetProps.heapBudget[i];
            }
        } else {
            hostOnlyBytes += heap.size;
        }
    }

    std::cout << "\n=== Dispositivo Vulkan #" << index << " ===\n";
    std::cout << "  Modelo da GPU:                " << props.deviceName.data() << "\n";
    std::cout << "  Tipo:                         " << deviceTypeToString(props.deviceType) << "\n";
    std::cout << "  Vendor / Device ID:           " << formatHex32(props.vendorID)
              << " / " << formatHex32(props.deviceID) << "\n";
    std::cout << "  Versao API Vulkan:            " << formatVersion(props.apiVersion) << "\n";

    if (hasDriverProps) {
        std::cout << "  Driver Vulkan:                " << driverProps.driverName.data()
                  << " (" << driverProps.driverInfo.data() << ")\n";
    }
    if (hasPciBusInfo) {
        std::cout << "  Barramento PCI:               "
                  << std::hex << std::setw(4) << std::setfill('0') << pciProps.pciDomain << ":"
                  << std::setw(2) << pciProps.pciBus << ":"
                  << std::setw(2) << pciProps.pciDevice << "."
                  << std::dec << pciProps.pciFunction << "\n";
    }

    // VRAM / Memoria
    std::cout << "  Quantidade de VRAM (Vulkan):  ";
    if (deviceLocalBytes > 0) {
        std::cout << formatBytes(deviceLocalBytes) << " [heaps DEVICE_LOCAL]";
        if (props.deviceType == vk::PhysicalDeviceType::eIntegratedGpu) {
            std::cout << " (nota: em iGPU/APU inclui memoria compartilhada, nao apenas VRAM dedicada)";
        } else if (props.deviceType == vk::PhysicalDeviceType::eCpu) {
            std::cout << " (nota: driver de software usa RAM do host como DEVICE_LOCAL)";
        }
        std::cout << "\n";
        if (hasMemBudget) {
            std::cout << "  Orcamento VRAM (MemoryBudget): " << formatBytes(deviceLocalBudgetBytes) << "\n";
        }
    } else {
        std::cout << "Nenhum heap DEVICE_LOCAL reportado\n";
    }

    std::cout << "  Heaps nao-DEVICE_LOCAL:       ";
    if (hostOnlyBytes > 0) {
        std::cout << formatBytes(hostOnlyBytes)
                  << " (memoria do host visivel ao dispositivo; nao equivale a RAM total instalada)\n";
    } else {
        std::cout << "0 B (todos os heaps estao marcados como DEVICE_LOCAL)\n";
    }

    std::cout << "  Velocidade da VRAM:           Indisponivel via Vulkan"
              << " (sem extensao Vulkan para clock/largura de banda de VRAM)\n";

    // Cores, SIMD, ALUs FP32
    if (hasAmdCore || hasAmdCore2) {
        uint32_t totalCUs = 0;
        uint32_t activeCUs = 0;
        if (hasAmdCore) {
            totalCUs = amdCoreProps.shaderEngineCount *
                       amdCoreProps.shaderArraysPerEngineCount *
                       amdCoreProps.computeUnitsPerShaderArray;
        }
        if (hasAmdCore2) {
            activeCUs = amdCoreProps2.activeComputeUnitCount;
        }
        const uint32_t cuCount = (activeCUs > 0) ? activeCUs : totalCUs;

        std::cout << "  Numero de cores (CUs AMD):    " << cuCount;
        if (hasAmdCore && hasAmdCore2 && totalCUs != activeCUs) {
            std::cout << " ativos (" << totalCUs << " totais)";
        }
        if (hasAmdCore) {
            std::cout << " [" << amdCoreProps.shaderEngineCount << " SE x "
                      << amdCoreProps.shaderArraysPerEngineCount << " SA/SE x "
                      << amdCoreProps.computeUnitsPerShaderArray << " CU/SA"
                      << ", wavefront=" << amdCoreProps.wavefrontSize << "]";
        }
        std::cout << "\n";

        if (hasAmdCore && cuCount > 0) {
            const uint32_t totalSimds = cuCount * amdCoreProps.simdPerComputeUnit;
            std::cout << "  Unidades SIMD:                " << totalSimds
                      << " (" << cuCount << " CUs x "
                      << amdCoreProps.simdPerComputeUnit << " SIMDs/CU)\n";
        } else {
            std::cout << "  Unidades SIMD:                Indisponivel (requer VK_AMD_shader_core_properties)\n";
        }

        std::cout << "  ALUs ponto flutuante (FP32):  Indisponivel diretamente via Vulkan"
                  << " (VK_AMD_shader_core_properties expoe CUs, SIMDs/CU e wavefrontSize, "
                  << "mas nao informa ALUs fisicas por SIMD)\n";
    } else if (hasNvSm) {
        std::cout << "  Numero de cores (SMs NVIDIA): " << nvSmProps.shaderSMCount
                  << " SMs (" << nvSmProps.shaderWarpsPerSM << " warps/SM)\n";
        std::cout << "  Unidades SIMD:                Indisponivel via Vulkan"
                  << " (VK_NV_shader_sm_builtins expoe apenas SMs e warps/SM)\n";
        std::cout << "  ALUs ponto flutuante (FP32):  Indisponivel diretamente via Vulkan"
                  << " (VK_NV_shader_sm_builtins nao expoe CUDA cores/ALUs por SM)\n";
    } else if (hasArmCore) {
        std::cout << "  Numero de cores (GPU):        Indisponivel diretamente via Vulkan"
                  << " (VK_ARM_shader_core_properties expoe apenas taxas por ciclo: "
                  << "pixelRate=" << armCoreProps.pixelRate
                  << ", texelRate=" << armCoreProps.texelRate
                  << ", fmaRate=" << armCoreProps.fmaRate << ")\n";
        std::cout << "  Unidades SIMD:                Indisponivel via Vulkan\n";
        std::cout << "  ALUs ponto flutuante (FP32):  Indisponivel diretamente via Vulkan\n";
    } else {
        std::cout << "  Numero de cores (GPU):        Indisponivel via Vulkan"
                  << " (nenhuma extensao de topologia de cores suportada por este dispositivo)\n";
        std::cout << "  Unidades SIMD:                Indisponivel via Vulkan\n";
        std::cout << "  ALUs ponto flutuante (FP32):  Indisponivel via Vulkan\n";
    }

    // Clock e Watts
    std::cout << "  Clock da GPU (GHz):           Indisponivel via Vulkan"
              << " (timestampPeriod=" << std::fixed << std::setprecision(2)
              << props.limits.timestampPeriod
              << " ns refere-se ao timer de timestamps, nao ao clock dos shaders)\n";
    std::cout << "  Watts maximos:                Indisponivel via Vulkan"
              << " (a API Vulkan nao expoe TDP ou limites de energia)\n";
}

} // namespace

int main() {
    try {
        std::unordered_set<std::string> supportedInstanceExts;
        for (const auto& ext : vk::enumerateInstanceExtensionProperties()) {
            supportedInstanceExts.emplace(ext.extensionName.data());
        }

        std::vector<const char*> instanceExtensions;
        vk::InstanceCreateFlags instanceFlags{};
        if (supportedInstanceExts.count(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME) > 0) {
            instanceExtensions.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
            instanceFlags |= vk::InstanceCreateFlagBits::eEnumeratePortabilityKHR;
        }

        const uint32_t loaderVersion = vk::enumerateInstanceVersion();
        const uint32_t requestedApi =
            (loaderVersion >= VK_API_VERSION_1_2) ? VK_API_VERSION_1_2 : loaderVersion;

        vk::ApplicationInfo appInfo(
            "hello-specs", 1,
            "NoEngine", 1,
            requestedApi
        );

        vk::InstanceCreateInfo createInfo(
            instanceFlags,
            &appInfo,
            0, nullptr,
            static_cast<uint32_t>(instanceExtensions.size()),
            instanceExtensions.empty() ? nullptr : instanceExtensions.data()
        );

        vk::Instance instance = vk::createInstance(createInfo);

        const std::vector<vk::PhysicalDevice> devices = instance.enumeratePhysicalDevices();

        std::cout << "=== Sistema (consultado apenas via Vulkan) ===\n";
        std::cout << "  Versao do Loader Vulkan:      " << formatVersion(loaderVersion) << "\n";
        std::cout << "  Modelo da CPU:                Indisponivel via Vulkan"
                  << " (Vulkan nao expoe identificacao da CPU fisica)\n";
        std::cout << "  Numero de cores da CPU:       Indisponivel via Vulkan\n";
        std::cout << "  Memoria RAM total:            Indisponivel via Vulkan"
                  << " (Vulkan expoe apenas heaps mapeaveis por dispositivo, nao a RAM fisica total)\n";
        std::cout << "  Velocidade da RAM:            Indisponivel via Vulkan\n";
        std::cout << "  Dispositivos encontrados:     " << devices.size() << "\n";

        for (size_t i = 0; i < devices.size(); ++i) {
            printDeviceSpecs(i, devices[i]);
        }

        instance.destroy();
    } catch (const vk::SystemError& err) {
        std::cerr << "Vulkan Error: " << err.what() << "\n";
        return 1;
    }

    return 0;
}
