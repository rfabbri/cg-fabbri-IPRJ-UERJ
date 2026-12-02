#include <vulkan/vulkan.hpp>

#include <algorithm>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

std::string formatApiVersion(uint32_t version) {
    std::ostringstream oss;
    oss << VK_API_VERSION_MAJOR(version) << "."
        << VK_API_VERSION_MINOR(version) << "."
        << VK_API_VERSION_PATCH(version);
    return oss.str();
}

std::string formatBytesGiB(vk::DeviceSize bytes) {
    const double mib = static_cast<double>(bytes) / (1024.0 * 1024.0);
    const double gib = mib / 1024.0;
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);
    if (gib >= 1.0) {
        oss << gib << " GiB (" << static_cast<uint64_t>(mib) << " MiB)";
    } else {
        oss << mib << " MiB";
    }
    return oss.str();
}

const char* deviceTypeToString(vk::PhysicalDeviceType type) {
    switch (type) {
        case vk::PhysicalDeviceType::eIntegratedGpu: return "GPU Integrada (IntegratedGpu)";
        case vk::PhysicalDeviceType::eDiscreteGpu:   return "GPU Dedicada (DiscreteGpu)";
        case vk::PhysicalDeviceType::eVirtualGpu:    return "GPU Virtual (VirtualGpu)";
        case vk::PhysicalDeviceType::eCpu:           return "CPU / Rasterizador por Software (Cpu)";
        default:                                     return "Outro (Other)";
    }
}

bool hasExtension(const std::vector<vk::ExtensionProperties>& exts, const char* name) {
    return std::any_of(exts.begin(), exts.end(), [name](const vk::ExtensionProperties& ext) {
        return std::string(ext.extensionName.data()) == name;
    });
}

void printDeviceSpecs(const vk::PhysicalDevice& device, std::size_t index, uint32_t instanceApiVersion) {
    // Etapa 3: Consultar propriedades básicas do dispositivo físico (Vulkan 1.0).
    const vk::PhysicalDeviceProperties baseProps = device.getProperties();
    const vk::PhysicalDeviceFeatures features = device.getFeatures();
    const std::vector<vk::ExtensionProperties> deviceExts = device.enumerateDeviceExtensionProperties();

    const bool canUseProps2 =
        instanceApiVersion >= VK_API_VERSION_1_1 &&
        baseProps.apiVersion >= VK_API_VERSION_1_1;

    const bool hasDriverProps =
        baseProps.apiVersion >= VK_API_VERSION_1_2 ||
        hasExtension(deviceExts, VK_KHR_DRIVER_PROPERTIES_EXTENSION_NAME);
    const bool hasMemoryBudget = hasExtension(deviceExts, VK_EXT_MEMORY_BUDGET_EXTENSION_NAME);
    const bool hasAmdShaderCore = hasExtension(deviceExts, VK_AMD_SHADER_CORE_PROPERTIES_EXTENSION_NAME);
    const bool hasAmdShaderCore2 = hasExtension(deviceExts, VK_AMD_SHADER_CORE_PROPERTIES_2_EXTENSION_NAME);

    std::cout << "============================================================\n";
    std::cout << "Dispositivo #" << index << "\n";
    std::cout << "============================================================\n";

    // 1. Modelo da GPU
    std::cout << "[1] Modelo da GPU:\n";
    std::cout << "    Nome (deviceName)   : " << baseProps.deviceName << "\n";
    std::cout << "    Tipo (deviceType)   : " << deviceTypeToString(baseProps.deviceType) << "\n";
    std::cout << "    Vendor / Device ID  : 0x" << std::hex << std::setw(4) << std::setfill('0')
              << baseProps.vendorID << " / 0x" << std::setw(4) << baseProps.deviceID
              << std::dec << std::setfill(' ') << "\n";
    std::cout << "    API Vulkan suportada: " << formatApiVersion(baseProps.apiVersion) << "\n";

    if (canUseProps2 && hasDriverProps) {
        vk::PhysicalDeviceDriverProperties driverProps{};
        vk::PhysicalDeviceProperties2 props2{};
        props2.pNext = &driverProps;
        device.getProperties2(&props2);
        std::cout << "    Driver              : " << driverProps.driverName
                  << " (" << driverProps.driverInfo << ")\n";
    }

    // 2. Quantidade e velocidade da VRAM
    std::cout << "\n[2] VRAM (Memoria Local do Dispositivo):\n";
    vk::PhysicalDeviceMemoryProperties memProps{};
    vk::PhysicalDeviceMemoryBudgetPropertiesEXT budgetProps{};
    bool gotBudget = false;

    if (canUseProps2 && hasMemoryBudget) {
        vk::PhysicalDeviceMemoryProperties2 memProps2{};
        memProps2.pNext = &budgetProps;
        device.getMemoryProperties2(&memProps2);
        memProps = memProps2.memoryProperties;
        gotBudget = true;
    } else {
        memProps = device.getMemoryProperties();
    }

    vk::DeviceSize totalDeviceLocal = 0;
    for (uint32_t i = 0; i < memProps.memoryHeapCount; ++i) {
        const auto& heap = memProps.memoryHeaps[i];
        if (heap.flags & vk::MemoryHeapFlagBits::eDeviceLocal) {
            totalDeviceLocal += heap.size;
            std::cout << "    Heap DEVICE_LOCAL #" << i << ": " << formatBytesGiB(heap.size);
            if (gotBudget) {
                std::cout << " | Orcamento disponivel: " << formatBytesGiB(budgetProps.heapBudget[i])
                          << " | Em uso: " << formatBytesGiB(budgetProps.heapUsage[i]);
            }
            std::cout << "\n";
        }
    }
    std::cout << "    Total em heaps DEVICE_LOCAL: " << formatBytesGiB(totalDeviceLocal) << "\n";
    if (baseProps.deviceType == vk::PhysicalDeviceType::eIntegratedGpu) {
        std::cout << "    Obs. (GPU integrada): parte ou totalidade dos heaps DEVICE_LOCAL pode refletir RAM compartilhada.\n";
    }
    std::cout << "    Velocidade da VRAM (MHz / GB/s): Indisponivel diretamente pela API Vulkan.\n";
    std::cout << "      -> Alternativa de alto nivel: verificar propriedades dos memoryTypes (DEVICE_LOCAL / HOST_VISIBLE)\n"
              << "         ou medir largura de banda real copiando buffers com timestamps Vulkan.\n";

    // 3 e 4. Unidades SIMD, ALUs de ponto flutuante e metricas de paralelismo
    vk::PhysicalDeviceSubgroupProperties subgroupProps{};
    vk::PhysicalDeviceShaderCorePropertiesAMD amdCoreProps{};
    vk::PhysicalDeviceShaderCoreProperties2AMD amdCoreProps2{};

    if (canUseProps2) {
        vk::PhysicalDeviceProperties2 props2{};
        void** tail = &props2.pNext;

        *tail = &subgroupProps;
        tail = &subgroupProps.pNext;

        if (hasAmdShaderCore) {
            *tail = &amdCoreProps;
            tail = &amdCoreProps.pNext;
        }
        if (hasAmdShaderCore2) {
            *tail = &amdCoreProps2;
            tail = &amdCoreProps2.pNext;
        }
        device.getProperties2(&props2);
    }

    std::cout << "\n[3] Unidades SIMD:\n";
    if (canUseProps2 && hasAmdShaderCore) {
        const uint32_t configuredCUs =
            amdCoreProps.shaderEngineCount *
            amdCoreProps.shaderArraysPerEngineCount *
            amdCoreProps.computeUnitsPerShaderArray;
        const uint32_t activeCUs =
            (hasAmdShaderCore2 && amdCoreProps2.activeComputeUnitCount > 0)
                ? amdCoreProps2.activeComputeUnitCount
                : configuredCUs;
        const uint32_t totalSimds = activeCUs * amdCoreProps.simdPerComputeUnit;

        std::cout << "    Via extensao VK_AMD_shader_core_properties:\n";
        std::cout << "      Shader Engines               : " << amdCoreProps.shaderEngineCount << "\n";
        std::cout << "      Shader Arrays / Engine       : " << amdCoreProps.shaderArraysPerEngineCount << "\n";
        std::cout << "      Compute Units / Shader Array : " << amdCoreProps.computeUnitsPerShaderArray << "\n";
        std::cout << "      Compute Units ativos         : " << activeCUs << "\n";
        std::cout << "      Unidades SIMD / Compute Unit : " << amdCoreProps.simdPerComputeUnit << "\n";
        std::cout << "      Total de unidades SIMD       : " << totalSimds << "\n";
        std::cout << "      Wavefronts / SIMD            : " << amdCoreProps.wavefrontsPerSimd
                  << " (Wavefront size: " << amdCoreProps.wavefrontSize << ")\n";
    } else {
        std::cout << "    Contagem de unidades SIMD: Indisponivel (nao ha campo no Vulkan Core e extensao de vendor ausente).\n";
    }
    if (canUseProps2) {
        std::cout << "    Metrica portatil (Vulkan 1.1+ subgroupSize): " << subgroupProps.subgroupSize
                  << " threads por subgrupo (largura SIMD logica).\n";
    }
    std::cout << "    Metrica portatil (maxComputeWorkGroupInvocations): "
              << baseProps.limits.maxComputeWorkGroupInvocations << " invocacoes por workgroup.\n";

    std::cout << "\n[4] Quantidade total de ALUs de ponto flutuante:\n";
    std::cout << "    Total fisico de ALUs FP: Indisponivel diretamente pela API Vulkan.\n";
    std::cout << "      (A largura fisica das ALUs por unidade SIMD depende da microarquitetura e nao e exposta pelo Vulkan.)\n";
    std::cout << "    Alternativa de alto nivel (capacidade/paralelismo exposto aos shaders):\n";
    std::cout << "      - Suporte a FP64 (shaderFloat64): " << (features.shaderFloat64 ? "Sim" : "Nao") << "\n";
    std::cout << "      - Max workgroup size (X, Y, Z)  : ("
              << baseProps.limits.maxComputeWorkGroupSize[0] << ", "
              << baseProps.limits.maxComputeWorkGroupSize[1] << ", "
              << baseProps.limits.maxComputeWorkGroupSize[2] << ")\n";
    std::cout << "      - Memoria compartilhada/workgroup : "
              << baseProps.limits.maxComputeSharedMemorySize << " bytes\n";
    if (canUseProps2 && hasAmdShaderCore) {
        const uint32_t configuredCUs =
            amdCoreProps.shaderEngineCount *
            amdCoreProps.shaderArraysPerEngineCount *
            amdCoreProps.computeUnitsPerShaderArray;
        const uint32_t activeCUs =
            (hasAmdShaderCore2 && amdCoreProps2.activeComputeUnitCount > 0)
                ? amdCoreProps2.activeComputeUnitCount
                : configuredCUs;
        const uint32_t maxConcurrentThreads =
            activeCUs * amdCoreProps.simdPerComputeUnit *
            amdCoreProps.wavefrontsPerSimd * amdCoreProps.wavefrontSize;
        std::cout << "      - Threads/invocacoes residentes teoricas (AMD): " << maxConcurrentThreads << "\n";
    }

    // 5. Clock da GPU (GHz)
    std::cout << "\n[5] Clock da GPU (GHz):\n";
    std::cout << "    Frequencia de clock (GHz): Indisponivel diretamente pela API Vulkan.\n";
    std::cout << "    Alternativa de alto nivel (resolucao de timestamps de GPU):\n";
    std::cout << "      - timestampPeriod = " << baseProps.limits.timestampPeriod
              << " ns por tick (usado para medir tempo real de execucao na GPU em ms/GFLOPS).\n";

    // 6. Potencia maxima (Watts)
    std::cout << "\n[6] Potencia maxima (Watts):\n";
    std::cout << "    TDP / Watts: Indisponivel diretamente pela API Vulkan (nao ha telemetria de energia na API).\n";
    std::cout << "    Alternativa de alto nivel: classificacao do dispositivo -> "
              << deviceTypeToString(baseProps.deviceType) << "\n\n";
}

} // namespace

int main() {
    try {
        // Etapa 1: Consultar a versao da API Vulkan suportada pelo loader (1.1+ permite getProperties2).
        uint32_t instanceApiVersion = VK_API_VERSION_1_0;
        if (vk::enumerateInstanceVersion(&instanceApiVersion) != vk::Result::eSuccess) {
            instanceApiVersion = VK_API_VERSION_1_0;
        }
        const uint32_t requestedApi =
            (instanceApiVersion >= VK_API_VERSION_1_2) ? VK_API_VERSION_1_2 :
            (instanceApiVersion >= VK_API_VERSION_1_1) ? VK_API_VERSION_1_1 :
                                                         VK_API_VERSION_1_0;

        vk::ApplicationInfo appInfo("HelloSpecs", 1, "CG-IPRJ", 1, requestedApi);

        // Habilita VK_KHR_portability_enumeration apenas se o loader suportar (ex.: MoltenVK no macOS).
        std::vector<const char*> instanceExtensions;
        vk::InstanceCreateFlags instanceFlags{};
        const auto availableInstanceExts = vk::enumerateInstanceExtensionProperties();
        if (hasExtension(availableInstanceExts, VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME)) {
            instanceExtensions.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
            instanceFlags |= vk::InstanceCreateFlagBits::eEnumeratePortabilityKHR;
        }

        vk::InstanceCreateInfo createInfo(
            instanceFlags,
            &appInfo,
            0, nullptr,
            static_cast<uint32_t>(instanceExtensions.size()),
            instanceExtensions.data()
        );

        vk::Instance instance = vk::createInstance(createInfo);

        // Etapa 2: Enumerar todos os dispositivos fisicos (GPUs) reconhecidos pelo Vulkan.
        const std::vector<vk::PhysicalDevice> devices = instance.enumeratePhysicalDevices();
        std::cout << "Loader Vulkan API: " << formatApiVersion(instanceApiVersion)
                  << " | Dispositivos encontrados: " << devices.size() << "\n\n";

        if (devices.empty()) {
            std::cerr << "Nenhuma GPU compativel com Vulkan foi encontrada.\n";
            instance.destroy();
            return 1;
        }

        for (std::size_t i = 0; i < devices.size(); ++i) {
            printDeviceSpecs(devices[i], i, requestedApi);
        }

        // Etapa 4: Liberar a instancia Vulkan.
        instance.destroy();
    } catch (const vk::SystemError& err) {
        std::cerr << "Erro Vulkan: " << err.what() << "\n";
        return 1;
    }

    return 0;
}
