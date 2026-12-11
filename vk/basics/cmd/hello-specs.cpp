#include <vulkan/vulkan.hpp>

#include <iomanip>
#include <cstdint>
#include <iostream>

namespace {
const char* deviceTypeName(vk::PhysicalDeviceType type) {
    switch (type) {
    case vk::PhysicalDeviceType::eIntegratedGpu: return "Integrated GPU";
    case vk::PhysicalDeviceType::eDiscreteGpu: return "Discrete GPU";
    case vk::PhysicalDeviceType::eVirtualGpu: return "Virtual GPU";
    case vk::PhysicalDeviceType::eCpu: return "CPU / software device";
    default: return "Other";
    }
}

void printDevice(vk::PhysicalDevice device, std::size_t index) {
    const auto properties = device.getProperties();
    const auto memory = device.getMemoryProperties();
    const auto queues = device.getQueueFamilyProperties();

    std::cout << "Device " << index << ": " << properties.deviceName << '\n'
              << "  Type: " << deviceTypeName(properties.deviceType) << '\n'
              << "  Vendor ID: 0x" << std::hex << properties.vendorID
              << "  Device ID: 0x" << properties.deviceID << std::dec << '\n'
              << "  Vulkan API: " << VK_VERSION_MAJOR(properties.apiVersion) << '.'
              << VK_VERSION_MINOR(properties.apiVersion) << '.'
              << VK_VERSION_PATCH(properties.apiVersion) << '\n'
              << "  Driver version (raw): " << properties.driverVersion << '\n'
              << "  Max compute workgroup invocations: "
              << properties.limits.maxComputeWorkGroupInvocations << '\n'
              << "  Max compute workgroup size: "
              << properties.limits.maxComputeWorkGroupSize[0] << " x "
              << properties.limits.maxComputeWorkGroupSize[1] << " x "
              << properties.limits.maxComputeWorkGroupSize[2] << '\n'
              << "  Queue families: " << queues.size() << '\n';

    const auto extensions = device.enumerateDeviceExtensionProperties();
    bool intelDeviceInfo = false;
    for (const auto& extension : extensions) {
        if (std::string(extension.extensionName) == VK_INTEL_DEVICE_INFO_EXTENSION_NAME)
            intelDeviceInfo = true;
    }
    if (intelDeviceInfo) {
        VkPhysicalDeviceInfoPropertiesINTEL intelInfo{};
        intelInfo.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_INFO_PROPERTIES_INTEL;
        VkPhysicalDeviceProperties2 properties2{};
        properties2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
        properties2.pNext = &intelInfo;
        vkGetPhysicalDeviceProperties2(static_cast<VkPhysicalDevice>(device), &properties2);
        std::cout << "  Intel IP version: " << intelInfo.deviceIpVersionArch << '.'
                  << intelInfo.deviceIpVersionRelease << '.'
                  << intelInfo.deviceIpVersionRevision << '\n';
    }
    std::cout << "  Execution-unit count: unavailable through standard Vulkan properties\n"
              << "  GPU clock: unavailable through standard Vulkan properties\n";

    for (std::uint32_t i = 0; i < memory.memoryHeapCount; ++i) {
        const auto& heap = memory.memoryHeaps[i];
        std::cout << "  Memory heap " << i << ": " << std::fixed
                  << std::setprecision(2)
                  << static_cast<double>(heap.size) / (1024.0 * 1024.0 * 1024.0)
                  << " GiB"
                  << ((heap.flags & vk::MemoryHeapFlagBits::eDeviceLocal)
                          ? " (device local; integrated GPU may share system RAM)"
                          : " (not device local)") << '\n';
    }
    if (memory.memoryHeapCount == 0) std::cout << "  Memory heaps: unavailable\n";
}
} // namespace

int main() {
    try {
        vk::ApplicationInfo app("hello-specs", 1, "cg", 1, VK_API_VERSION_1_0);
        auto instance = vk::createInstance(vk::InstanceCreateInfo({}, &app));
        const auto devices = instance.enumeratePhysicalDevices();
        if (devices.empty()) {
            std::cerr << "No Vulkan physical devices found. Check that a Vulkan driver is installed.\n";
            instance.destroy();
            return 1;
        }

        bool foundIntegrated = false;
        for (std::size_t i = 0; i < devices.size(); ++i) {
            printDevice(devices[i], i);
            if (devices[i].getProperties().deviceType == vk::PhysicalDeviceType::eIntegratedGpu)
                foundIntegrated = true;
        }
        if (!foundIntegrated)
            std::cout << "No device was reported as an integrated GPU by the Vulkan driver.\n";
        std::cout << "\nVulkan does not provide CPU cache/clock/thread/SIMD details, GPU shader-core count, "
                     "memory type (e.g. DDR3), or reliable clock/bandwidth data.\n";
        instance.destroy();
    } catch (const std::exception& error) {
        std::cerr << "hello-specs: " << error.what() << '\n';
        return 1;
    }
}
