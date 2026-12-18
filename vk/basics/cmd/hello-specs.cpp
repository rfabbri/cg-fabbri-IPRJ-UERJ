#include <vulkan/vulkan.hpp>
#include <iostream>
#include <iomanip>
#include <vector>
#include <string>

static std::string decodeVersion(uint32_t version) {
    return std::to_string(VK_API_VERSION_MAJOR(version)) + "." +
           std::to_string(VK_API_VERSION_MINOR(version)) + "." +
           std::to_string(VK_API_VERSION_PATCH(version));
}

static std::string deviceTypeToString(vk::PhysicalDeviceType type) {
    switch (type) {
        case vk::PhysicalDeviceType::eIntegratedGpu: return "Integrated GPU";
        case vk::PhysicalDeviceType::eDiscreteGpu:   return "Discrete GPU";
        case vk::PhysicalDeviceType::eVirtualGpu:    return "Virtual GPU";
        case vk::PhysicalDeviceType::eCpu:           return "CPU";
        default:                                     return "Other";
    }
}

int main() {
    try {
        uint32_t instanceApiVersion = vk::enumerateInstanceVersion();
        std::cout << "Vulkan Instance API Version: " << decodeVersion(instanceApiVersion) << "\n";

        auto instanceLayers = vk::enumerateInstanceLayerProperties();
        std::cout << "Instance Layers (" << instanceLayers.size() << "):\n";
        for (const auto& layer : instanceLayers) {
            std::cout << "  - " << layer.layerName
                      << " (spec " << decodeVersion(layer.specVersion)
                      << ", impl " << layer.implementationVersion << ")\n";
        }

        auto instanceExtensions = vk::enumerateInstanceExtensionProperties();
        std::cout << "Instance Extensions (" << instanceExtensions.size() << ")\n";

        vk::ApplicationInfo appInfo("HelloSpecs", 1, "NoEngine", 1, instanceApiVersion);

        std::vector<const char*> extensions;
        for (const auto& ext : instanceExtensions) {
            if (std::string(ext.extensionName.data()) == VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME) {
                extensions.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
                break;
            }
        }

        vk::InstanceCreateFlags flags = extensions.empty()
            ? vk::InstanceCreateFlags{}
            : vk::InstanceCreateFlagBits::eEnumeratePortabilityKHR;

        vk::InstanceCreateInfo createInfo(
            flags,
            &appInfo,
            0, nullptr,
            static_cast<uint32_t>(extensions.size()),
            extensions.empty() ? nullptr : extensions.data()
        );

        vk::Instance instance = vk::createInstance(createInfo);

        std::vector<vk::PhysicalDevice> devices = instance.enumeratePhysicalDevices();
        std::cout << "\nPhysical Devices Found: " << devices.size() << "\n";

        for (size_t i = 0; i < devices.size(); ++i) {
            const auto& device = devices[i];
            auto props = device.getProperties();
            auto features = device.getFeatures();
            auto memProps = device.getMemoryProperties();
            auto queueFamilies = device.getQueueFamilyProperties();
            auto devExtensions = device.enumerateDeviceExtensionProperties();

            std::cout << "\n=== Device [" << i << "]: " << props.deviceName << " ===\n";
            std::cout << "  Type:           " << deviceTypeToString(props.deviceType) << "\n";
            std::cout << "  API Version:    " << decodeVersion(props.apiVersion) << "\n";
            std::cout << "  Driver Version: " << decodeVersion(props.driverVersion)
                      << " (raw: 0x" << std::hex << props.driverVersion << std::dec << ")\n";
            std::cout << "  Vendor ID:      0x" << std::hex << props.vendorID << std::dec << "\n";
            std::cout << "  Device ID:      0x" << std::hex << props.deviceID << std::dec << "\n";

            std::cout << "  Memory Heaps (" << memProps.memoryHeapCount << "):\n";
            for (uint32_t h = 0; h < memProps.memoryHeapCount; ++h) {
                double sizeMB = static_cast<double>(memProps.memoryHeaps[h].size) / (1024.0 * 1024.0);
                bool deviceLocal = (memProps.memoryHeaps[h].flags & vk::MemoryHeapFlagBits::eDeviceLocal) != vk::MemoryHeapFlags{};
                std::cout << "    - Heap " << h << ": " << std::fixed << std::setprecision(1)
                          << sizeMB << " MB" << (deviceLocal ? " [Device Local]" : " [Host]") << "\n";
            }

            std::cout << "  Queue Families (" << queueFamilies.size() << "):\n";
            for (uint32_t q = 0; q < queueFamilies.size(); ++q) {
                const auto& qf = queueFamilies[q];
                std::cout << "    - Family " << q << " (count=" << qf.queueCount << "): ";
                if (qf.queueFlags & vk::QueueFlagBits::eGraphics)      std::cout << "Graphics ";
                if (qf.queueFlags & vk::QueueFlagBits::eCompute)       std::cout << "Compute ";
                if (qf.queueFlags & vk::QueueFlagBits::eTransfer)      std::cout << "Transfer ";
                if (qf.queueFlags & vk::QueueFlagBits::eSparseBinding) std::cout << "SparseBinding ";
                std::cout << "\n";
            }

            const auto& limits = props.limits;
            std::cout << "  Key Limits:\n";
            std::cout << "    - maxImageDimension2D:          " << limits.maxImageDimension2D << "\n";
            std::cout << "    - maxImageDimension3D:          " << limits.maxImageDimension3D << "\n";
            std::cout << "    - maxComputeWorkGroupCount:     ["
                      << limits.maxComputeWorkGroupCount[0] << ", "
                      << limits.maxComputeWorkGroupCount[1] << ", "
                      << limits.maxComputeWorkGroupCount[2] << "]\n";
            std::cout << "    - maxComputeWorkGroupSize:      ["
                      << limits.maxComputeWorkGroupSize[0] << ", "
                      << limits.maxComputeWorkGroupSize[1] << ", "
                      << limits.maxComputeWorkGroupSize[2] << "]\n";
            std::cout << "    - maxComputeWorkGroupInvocations: " << limits.maxComputeWorkGroupInvocations << "\n";
            std::cout << "    - maxPushConstantsSize:         " << limits.maxPushConstantsSize << " bytes\n";
            std::cout << "    - maxBoundDescriptorSets:       " << limits.maxBoundDescriptorSets << "\n";
            std::cout << "    - maxSamplerAnisotropy:         " << limits.maxSamplerAnisotropy << "\n";

            std::cout << "  Key Features:\n";
            std::cout << "    - geometryShader:               " << (features.geometryShader ? "Yes" : "No") << "\n";
            std::cout << "    - tessellationShader:           " << (features.tessellationShader ? "Yes" : "No") << "\n";
            std::cout << "    - multiDrawIndirect:            " << (features.multiDrawIndirect ? "Yes" : "No") << "\n";
            std::cout << "    - samplerAnisotropy:            " << (features.samplerAnisotropy ? "Yes" : "No") << "\n";
            std::cout << "    - shaderFloat64:                " << (features.shaderFloat64 ? "Yes" : "No") << "\n";
            std::cout << "    - shaderInt64:                  " << (features.shaderInt64 ? "Yes" : "No") << "\n";

            std::cout << "  Device Extensions: " << devExtensions.size() << " supported\n";
        }

        instance.destroy();
    } catch (const vk::SystemError& err) {
        std::cerr << "Vulkan Error: " << err.what() << "\n";
        return 1;
    }

    return 0;
}
