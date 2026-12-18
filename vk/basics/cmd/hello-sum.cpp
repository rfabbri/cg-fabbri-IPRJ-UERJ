#include <vulkan/vulkan.hpp>

#include <immintrin.h>
#include <array>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {

uint32_t findMemoryType(const vk::PhysicalDeviceMemoryProperties& properties,
                        uint32_t typeBits, vk::MemoryPropertyFlags required) {
    for (uint32_t i = 0; i < properties.memoryTypeCount; ++i) {
        if ((typeBits & (1u << i)) &&
            (properties.memoryTypes[i].propertyFlags & required) == required) {
            return i;
        }
    }
    throw std::runtime_error("No compatible Vulkan memory type found");
}

std::vector<uint32_t> readShader(const char* path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) throw std::runtime_error("Could not open compute shader");
    const auto size = file.tellg();
    if (size <= 0 || size % 4 != 0) throw std::runtime_error("Invalid SPIR-V shader size");
    std::vector<uint32_t> code(static_cast<size_t>(size) / 4);
    file.seekg(0);
    file.read(reinterpret_cast<char*>(code.data()), size);
    return code;
}

void printValues(const char* label, const std::array<float, 4>& values) {
    std::cout << label;
    for (float value : values) std::cout << ' ' << value;
    std::cout << '\n';
}

} // namespace

int main() {
    try {
        std::array<float, 4> values{1.0f, 2.0f, 3.0f, 4.0f};
        printValues("Initial:", values);

        vk::ApplicationInfo appInfo("hello-sum", 1, "cg", 1, VK_API_VERSION_1_0);
        vk::Instance instance = vk::createInstance(vk::InstanceCreateInfo({}, &appInfo));
        auto devices = instance.enumeratePhysicalDevices();
        if (devices.empty()) throw std::runtime_error("No Vulkan physical device found");
        vk::PhysicalDevice physicalDevice = devices.front();

        auto queueProperties = physicalDevice.getQueueFamilyProperties();
        uint32_t queueFamily = UINT32_MAX;
        for (uint32_t i = 0; i < queueProperties.size(); ++i) {
            if (queueProperties[i].queueFlags & vk::QueueFlagBits::eCompute) {
                queueFamily = i;
                break;
            }
        }
        if (queueFamily == UINT32_MAX) throw std::runtime_error("No compute queue found");

        float priority = 1.0f;
        vk::DeviceQueueCreateInfo queueInfo({}, queueFamily, 1, &priority);
        vk::Device device = physicalDevice.createDevice(vk::DeviceCreateInfo({}, queueInfo));
        vk::Queue queue = device.getQueue(queueFamily, 0);

        const vk::DeviceSize bufferSize = sizeof(values);
        vk::Buffer buffer = device.createBuffer(vk::BufferCreateInfo(
            {}, bufferSize, vk::BufferUsageFlagBits::eStorageBuffer,
            vk::SharingMode::eExclusive));
        auto requirements = device.getBufferMemoryRequirements(buffer);
        auto memoryProperties = physicalDevice.getMemoryProperties();
        vk::DeviceMemory memory = device.allocateMemory(vk::MemoryAllocateInfo(
            requirements.size, findMemoryType(memoryProperties, requirements.memoryTypeBits,
                vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent)));
        device.bindBufferMemory(buffer, memory, 0);
        void* mapped = device.mapMemory(memory, 0, bufferSize);
        std::memcpy(mapped, values.data(), sizeof(values));
        device.unmapMemory(memory);

        vk::DescriptorSetLayoutBinding binding(0, vk::DescriptorType::eStorageBuffer, 1,
                                               vk::ShaderStageFlagBits::eCompute);
        auto setLayout = device.createDescriptorSetLayout(vk::DescriptorSetLayoutCreateInfo({}, binding));
        vk::DescriptorPoolSize poolSize(vk::DescriptorType::eStorageBuffer, 1);
        auto descriptorPool = device.createDescriptorPool(vk::DescriptorPoolCreateInfo({}, 1, poolSize));
        auto descriptorSet = device.allocateDescriptorSets(vk::DescriptorSetAllocateInfo(descriptorPool, setLayout)).front();
        vk::DescriptorBufferInfo bufferInfo(buffer, 0, bufferSize);
        device.updateDescriptorSets(vk::WriteDescriptorSet(descriptorSet, 0, 0, 1,
            vk::DescriptorType::eStorageBuffer, nullptr, &bufferInfo), {});

        auto shaderCode = readShader(HELLO_SUM_SHADER_PATH);
        auto shader = device.createShaderModule(vk::ShaderModuleCreateInfo({}, shaderCode.size() * sizeof(uint32_t), shaderCode.data()));
        auto pipelineLayout = device.createPipelineLayout(vk::PipelineLayoutCreateInfo({}, setLayout));
        vk::PipelineShaderStageCreateInfo stage({}, vk::ShaderStageFlagBits::eCompute, shader, "main");
        auto pipeline = device.createComputePipeline({}, vk::ComputePipelineCreateInfo({}, stage, pipelineLayout)).value;

        auto commandPool = device.createCommandPool(vk::CommandPoolCreateInfo({}, queueFamily));
        auto commandBuffer = device.allocateCommandBuffers(vk::CommandBufferAllocateInfo(
            commandPool, vk::CommandBufferLevel::ePrimary, 1)).front();
        commandBuffer.begin(vk::CommandBufferBeginInfo(vk::CommandBufferUsageFlagBits::eOneTimeSubmit));
        commandBuffer.bindPipeline(vk::PipelineBindPoint::eCompute, pipeline);
        commandBuffer.bindDescriptorSets(vk::PipelineBindPoint::eCompute, pipelineLayout, 0, descriptorSet, {});
        commandBuffer.dispatch(1, 1, 1);
        commandBuffer.end();
        vk::Fence fence = device.createFence({});
        queue.submit(vk::SubmitInfo({}, {}, commandBuffer), fence);
        if (device.waitForFences(fence, VK_TRUE, UINT64_MAX) != vk::Result::eSuccess)
            throw std::runtime_error("Waiting for compute work failed");

        mapped = device.mapMemory(memory, 0, bufferSize);
        std::memcpy(values.data(), mapped, sizeof(values));
        device.unmapMemory(memory);
        printValues("After GPU:", values);

        __m128 vector = _mm_loadu_ps(values.data());
        vector = _mm_add_ps(vector, _mm_set1_ps(2.0f));
        _mm_storeu_ps(values.data(), vector);
        printValues("After CPU SIMD:", values);

        device.waitIdle();
        device.destroyFence(fence);
        device.destroyCommandPool(commandPool);
        device.destroyPipeline(pipeline);
        device.destroyPipelineLayout(pipelineLayout);
        device.destroyShaderModule(shader);
        device.destroyDescriptorPool(descriptorPool);
        device.destroyDescriptorSetLayout(setLayout);
        device.destroyBuffer(buffer);
        device.freeMemory(memory);
        device.destroy();
        instance.destroy();
    } catch (const std::exception& error) {
        std::cerr << "hello-sum: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
