#if !defined(NO_X11) && __has_include(<X11/Xlib.h>)
#ifndef HAS_X11
#define HAS_X11 1
#endif
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#undef None
#undef Success
#undef Status
#undef Bool
#undef Always
#define VK_USE_PLATFORM_XLIB_KHR
#endif

#include <vulkan/vulkan.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

constexpr uint32_t kDefaultWidth = 800;
constexpr uint32_t kDefaultHeight = 800;
constexpr int kMaxFramesInFlight = 2;
constexpr float kPi = 3.14159265358979323846f;

/*
 * Embedded SPIR-V vertex shader compiled with glslc from:
 *   #version 450
 *   layout(location = 0) in vec2 inPosition;
 *   layout(location = 1) in vec3 inColor;
 *   layout(push_constant) uniform PushConstants { vec2 scale; } pc;
 *   layout(location = 0) out vec3 fragColor;
 *   void main() {
 *       gl_Position = vec4(inPosition * pc.scale, 0.0, 1.0);
 *       fragColor = inColor;
 *   }
 */
static const uint32_t kVertShaderSpirv[] =
{0x07230203,0x00010000,0x000d000b,0x00000028,
0x00000000,0x00020011,0x00000001,0x0006000b,
0x00000001,0x4c534c47,0x6474732e,0x3035342e,
0x00000000,0x0003000e,0x00000000,0x00000001,
0x0009000f,0x00000000,0x00000004,0x6e69616d,
0x00000000,0x0000000d,0x00000012,0x00000024,
0x00000026,0x00030003,0x00000002,0x000001c2,
0x000a0004,0x475f4c47,0x4c474f4f,0x70635f45,
0x74735f70,0x5f656c79,0x656e696c,0x7269645f,
0x69746365,0x00006576,0x00080004,0x475f4c47,
0x4c474f4f,0x6e695f45,0x64756c63,0x69645f65,
0x74636572,0x00657669,0x00040005,0x00000004,
0x6e69616d,0x00000000,0x00060005,0x0000000b,
0x505f6c67,0x65567265,0x78657472,0x00000000,
0x00060006,0x0000000b,0x00000000,0x505f6c67,
0x7469736f,0x006e6f69,0x00070006,0x0000000b,
0x00000001,0x505f6c67,0x746e696f,0x657a6953,
0x00000000,0x00070006,0x0000000b,0x00000002,
0x435f6c67,0x4470696c,0x61747369,0x0065636e,
0x00070006,0x0000000b,0x00000003,0x435f6c67,
0x446c6c75,0x61747369,0x0065636e,0x00030005,
0x0000000d,0x00000000,0x00050005,0x00000012,
0x6f506e69,0x69746973,0x00006e6f,0x00060005,
0x00000014,0x68737550,0x736e6f43,0x746e6174,
0x00000073,0x00050006,0x00000014,0x00000000,
0x6c616373,0x00000065,0x00030005,0x00000016,
0x00006370,0x00050005,0x00000024,0x67617266,
0x6f6c6f43,0x00000072,0x00040005,0x00000026,
0x6f436e69,0x00726f6c,0x00030047,0x0000000b,
0x00000002,0x00050048,0x0000000b,0x00000000,
0x0000000b,0x00000000,0x00050048,0x0000000b,
0x00000001,0x0000000b,0x00000001,0x00050048,
0x0000000b,0x00000002,0x0000000b,0x00000003,
0x00050048,0x0000000b,0x00000003,0x0000000b,
0x00000004,0x00040047,0x00000012,0x0000001e,
0x00000000,0x00030047,0x00000014,0x00000002,
0x00050048,0x00000014,0x00000000,0x00000023,
0x00000000,0x00040047,0x00000024,0x0000001e,
0x00000000,0x00040047,0x00000026,0x0000001e,
0x00000001,0x00020013,0x00000002,0x00030021,
0x00000003,0x00000002,0x00030016,0x00000006,
0x00000020,0x00040017,0x00000007,0x00000006,
0x00000004,0x00040015,0x00000008,0x00000020,
0x00000000,0x0004002b,0x00000008,0x00000009,
0x00000001,0x0004001c,0x0000000a,0x00000006,
0x00000009,0x0006001e,0x0000000b,0x00000007,
0x00000006,0x0000000a,0x0000000a,0x00040020,
0x0000000c,0x00000003,0x0000000b,0x0004003b,
0x0000000c,0x0000000d,0x00000003,0x00040015,
0x0000000e,0x00000020,0x00000001,0x0004002b,
0x0000000e,0x0000000f,0x00000000,0x00040017,
0x00000010,0x00000006,0x00000002,0x00040020,
0x00000011,0x00000001,0x00000010,0x0004003b,
0x00000011,0x00000012,0x00000001,0x0003001e,
0x00000014,0x00000010,0x00040020,0x00000015,
0x00000009,0x00000014,0x0004003b,0x00000015,
0x00000016,0x00000009,0x00040020,0x00000017,
0x00000009,0x00000010,0x0004002b,0x00000006,
0x0000001b,0x00000000,0x0004002b,0x00000006,
0x0000001c,0x3f800000,0x00040020,0x00000020,
0x00000003,0x00000007,0x00040017,0x00000022,
0x00000006,0x00000003,0x00040020,0x00000023,
0x00000003,0x00000022,0x0004003b,0x00000023,
0x00000024,0x00000003,0x00040020,0x00000025,
0x00000001,0x00000022,0x0004003b,0x00000025,
0x00000026,0x00000001,0x00050036,0x00000002,
0x00000004,0x00000000,0x00000003,0x000200f8,
0x00000005,0x0004003d,0x00000010,0x00000013,
0x00000012,0x00050041,0x00000017,0x00000018,
0x00000016,0x0000000f,0x0004003d,0x00000010,
0x00000019,0x00000018,0x00050085,0x00000010,
0x0000001a,0x00000013,0x00000019,0x00050051,
0x00000006,0x0000001d,0x0000001a,0x00000000,
0x00050051,0x00000006,0x0000001e,0x0000001a,
0x00000001,0x00070050,0x00000007,0x0000001f,
0x0000001d,0x0000001e,0x0000001b,0x0000001c,
0x00050041,0x00000020,0x00000021,0x0000000d,
0x0000000f,0x0003003e,0x00000021,0x0000001f,
0x0004003d,0x00000022,0x00000027,0x00000026,
0x0003003e,0x00000024,0x00000027,0x000100fd,
0x00010038};

/*
 * Embedded SPIR-V fragment shader compiled with glslc from:
 *   #version 450
 *   layout(location = 0) in vec3 fragColor;
 *   layout(location = 0) out vec4 outColor;
 *   void main() {
 *       outColor = vec4(fragColor, 1.0);
 *   }
 */
static const uint32_t kFragShaderSpirv[] =
{0x07230203,0x00010000,0x000d000b,0x00000013,
0x00000000,0x00020011,0x00000001,0x0006000b,
0x00000001,0x4c534c47,0x6474732e,0x3035342e,
0x00000000,0x0003000e,0x00000000,0x00000001,
0x0007000f,0x00000004,0x00000004,0x6e69616d,
0x00000000,0x00000009,0x0000000c,0x00030010,
0x00000004,0x00000007,0x00030003,0x00000002,
0x000001c2,0x000a0004,0x475f4c47,0x4c474f4f,
0x70635f45,0x74735f70,0x5f656c79,0x656e696c,
0x7269645f,0x69746365,0x00006576,0x00080004,
0x475f4c47,0x4c474f4f,0x6e695f45,0x64756c63,
0x69645f65,0x74636572,0x00657669,0x00040005,
0x00000004,0x6e69616d,0x00000000,0x00050005,
0x00000009,0x4374756f,0x726f6c6f,0x00000000,
0x00050005,0x0000000c,0x67617266,0x6f6c6f43,
0x00000072,0x00040047,0x00000009,0x0000001e,
0x00000000,0x00040047,0x0000000c,0x0000001e,
0x00000000,0x00020013,0x00000002,0x00030021,
0x00000003,0x00000002,0x00030016,0x00000006,
0x00000020,0x00040017,0x00000007,0x00000006,
0x00000004,0x00040020,0x00000008,0x00000003,
0x00000007,0x0004003b,0x00000008,0x00000009,
0x00000003,0x00040017,0x0000000a,0x00000006,
0x00000003,0x00040020,0x0000000b,0x00000001,
0x0000000a,0x0004003b,0x0000000b,0x0000000c,
0x00000001,0x0004002b,0x00000006,0x0000000e,
0x3f800000,0x00050036,0x00000002,0x00000004,
0x00000000,0x00000003,0x000200f8,0x00000005,
0x0004003d,0x0000000a,0x0000000d,0x0000000c,
0x00050051,0x00000006,0x0000000f,0x0000000d,
0x00000000,0x00050051,0x00000006,0x00000010,
0x0000000d,0x00000001,0x00050051,0x00000006,
0x00000011,0x0000000d,0x00000002,0x00070050,
0x00000007,0x00000012,0x0000000f,0x00000010,
0x00000011,0x0000000e,0x0003003e,0x00000009,
0x00000012,0x000100fd,0x00010038};

struct Vec2 {
    float x;
    float y;
};

struct Vec3 {
    float r;
    float g;
    float b;
};

struct Vertex {
    Vec2 pos;
    Vec3 color;
};

struct PushConstants {
    Vec2 scale;
};

struct SceneGeometry {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
};

struct Options {
    uint32_t width = kDefaultWidth;
    uint32_t height = kDefaultHeight;
    bool headless = false;
    bool validate = false;
    std::string outputPath = "hello-triangle.ppm";
    bool outputExplicit = false;
};

float srgbChannelToLinear(float c) {
    if (c <= 0.04045f) {
        return c / 12.92f;
    }
    return std::pow((c + 0.055f) / 1.055f, 2.4f);
}

Vec3 makeColor(uint8_t r, uint8_t g, uint8_t b, bool linearizeForSrgb) {
    float rf = static_cast<float>(r) / 255.0f;
    float gf = static_cast<float>(g) / 255.0f;
    float bf = static_cast<float>(b) / 255.0f;
    if (linearizeForSrgb) {
        rf = srgbChannelToLinear(rf);
        gf = srgbChannelToLinear(gf);
        bf = srgbChannelToLinear(bf);
    }
    return {rf, gf, bf};
}

bool isSrgbFormat(vk::Format format) {
    switch (format) {
        case vk::Format::eR8G8B8A8Srgb:
        case vk::Format::eB8G8R8A8Srgb:
        case vk::Format::eA8B8G8R8SrgbPack32:
            return true;
        default:
            return false;
    }
}

void appendQuad(
    SceneGeometry& geo,
    Vec2 p0,
    Vec2 p1,
    Vec2 p2,
    Vec2 p3,
    Vec3 color) {
    uint32_t base = static_cast<uint32_t>(geo.vertices.size());
    geo.vertices.push_back({p0, color});
    geo.vertices.push_back({p1, color});
    geo.vertices.push_back({p2, color});
    geo.vertices.push_back({p3, color});
    geo.indices.insert(geo.indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
}

SceneGeometry buildSceneGeometry(bool linearizeForSrgb) {
    SceneGeometry geo;

    // RGB primary corner colors: Red, Green, Blue
    const Vec3 red = makeColor(0xff, 0x00, 0x00, linearizeForSrgb);
    const Vec3 green = makeColor(0x00, 0xff, 0x00, linearizeForSrgb);
    const Vec3 blue = makeColor(0x00, 0x00, 0xff, linearizeForSrgb);
    const Vec3 white = makeColor(0xff, 0xff, 0xff, linearizeForSrgb);

    // 1. Equilateral triangle (circumradius = 0.85, shifted down slightly for visual balance)
    constexpr float rTri = 0.85f;
    constexpr float triCenterY = 0.16f;
    const float halfBase = rTri * (std::sqrt(3.0f) * 0.5f);

    const uint32_t triBase = static_cast<uint32_t>(geo.vertices.size());
    geo.vertices.push_back({{0.0f, triCenterY - rTri}, red});
    geo.vertices.push_back({{halfBase, triCenterY + 0.5f * rTri}, green});
    geo.vertices.push_back({{-halfBase, triCenterY + 0.5f * rTri}, blue});
    geo.indices.insert(geo.indices.end(), {triBase, triBase + 1, triBase + 2});

    // 2. Vector-tessellated uppercase geometric sans-serif 'R' centered inside the triangle
    constexpr float rScale = 0.50f;
    constexpr float rCenterX = 0.0f;
    constexpr float rCenterY = triCenterY + 0.06f;

    auto transformR = [&](float lx, float ly) -> Vec2 {
        return {rCenterX + lx * rScale, rCenterY + ly * rScale};
    };

    // Local coordinates for 'R': x in [-0.40, 0.40], y in [-0.55, 0.55] (-y is up)
    constexpr float xLeft = -0.40f;
    constexpr float yTop = -0.55f;
    constexpr float yBot = 0.55f;
    constexpr float stroke = 0.17f;

    constexpr float xStemRight = xLeft + stroke; // -0.23
    constexpr float yBowlBot = 0.07f;
    constexpr float rOut = (yBowlBot - yTop) * 0.5f; // 0.31
    constexpr float rIn = rOut - stroke;             // 0.14
    constexpr float cyBowl = (yTop + yBowlBot) * 0.5f; // -0.24
    constexpr float xArcCenter = 0.09f;              // xArcCenter + rOut = 0.40

    // Left vertical stem
    appendQuad(
        geo,
        transformR(xLeft, yTop),
        transformR(xStemRight, yTop),
        transformR(xStemRight, yBot),
        transformR(xLeft, yBot),
        white);

    // Top horizontal bar connecting stem to bowl arc
    appendQuad(
        geo,
        transformR(xStemRight, yTop),
        transformR(xArcCenter, yTop),
        transformR(xArcCenter, yTop + stroke),
        transformR(xStemRight, yTop + stroke),
        white);

    // Middle horizontal bar connecting stem to bottom of bowl arc
    appendQuad(
        geo,
        transformR(xStemRight, yBowlBot - stroke),
        transformR(xArcCenter, yBowlBot - stroke),
        transformR(xArcCenter, yBowlBot),
        transformR(xStemRight, yBowlBot),
        white);

    // Curved bowl arc (-pi/2 to +pi/2)
    constexpr int kArcSegments = 40;
    const uint32_t arcStart = static_cast<uint32_t>(geo.vertices.size());
    for (int i = 0; i <= kArcSegments; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(kArcSegments);
        float theta = -0.5f * kPi + kPi * t;
        float cosT = std::cos(theta);
        float sinT = std::sin(theta);

        geo.vertices.push_back(
            {transformR(xArcCenter + rOut * cosT, cyBowl + rOut * sinT), white});
        geo.vertices.push_back(
            {transformR(xArcCenter + rIn * cosT, cyBowl + rIn * sinT), white});
    }
    for (int i = 0; i < kArcSegments; ++i) {
        uint32_t o0 = arcStart + static_cast<uint32_t>(2 * i);
        uint32_t i0 = o0 + 1;
        uint32_t o1 = o0 + 2;
        uint32_t i1 = o0 + 3;
        geo.indices.insert(geo.indices.end(), {o0, o1, i1, o0, i1, i0});
    }

    // Diagonal leg anchored inside the mid-bar/bowl junction down to the baseline
    constexpr float legY0 = -0.04f;
    constexpr float legY1 = yBot; // 0.55
    constexpr float legSlope = 0.25f / 0.48f;
    constexpr float legBaseLeftX = -0.05f + (legY0 - yBowlBot) * legSlope;
    constexpr float legBotLeftX = 0.20f;
    const float legHorizWidth = stroke * std::sqrt(1.0f + legSlope * legSlope);

    appendQuad(
        geo,
        transformR(legBaseLeftX, legY0),
        transformR(legBaseLeftX + legHorizWidth, legY0),
        transformR(legBotLeftX + legHorizWidth, legY1),
        transformR(legBotLeftX, legY1),
        white);

    return geo;
}

uint32_t findMemoryType(
    const vk::PhysicalDevice& physicalDevice,
    uint32_t typeFilter,
    vk::MemoryPropertyFlags properties) {
    const auto memProps = physicalDevice.getMemoryProperties();
    for (uint32_t i = 0; i < memProps.memoryTypeCount; ++i) {
        if ((typeFilter & (1u << i)) &&
            (memProps.memoryTypes[i].propertyFlags & properties) == properties) {
            return i;
        }
    }
    throw std::runtime_error("Failed to find suitable Vulkan memory type.");
}

vk::SampleCountFlagBits pickMaxUsableSampleCount(const vk::PhysicalDevice& physicalDevice) {
    const auto props = physicalDevice.getProperties();
    const auto counts = props.limits.framebufferColorSampleCounts;
    if (counts & vk::SampleCountFlagBits::e4) {
        return vk::SampleCountFlagBits::e4;
    }
    if (counts & vk::SampleCountFlagBits::e2) {
        return vk::SampleCountFlagBits::e2;
    }
    return vk::SampleCountFlagBits::e1;
}

struct ImageResource {
    vk::Image image;
    vk::DeviceMemory memory;
    vk::ImageView view;

    void destroy(vk::Device device) {
        if (view) {
            device.destroyImageView(view);
            view = nullptr;
        }
        if (image) {
            device.destroyImage(image);
            image = nullptr;
        }
        if (memory) {
            device.freeMemory(memory);
            memory = nullptr;
        }
    }
};

ImageResource createImageAndView(
    const vk::PhysicalDevice& physicalDevice,
    const vk::Device& device,
    uint32_t width,
    uint32_t height,
    vk::Format format,
    vk::SampleCountFlagBits samples,
    vk::ImageTiling tiling,
    vk::ImageUsageFlags usage,
    vk::MemoryPropertyFlags memoryProps) {
    ImageResource res;

    vk::ImageCreateInfo imageInfo(
        {},
        vk::ImageType::e2D,
        format,
        vk::Extent3D(width, height, 1),
        1,
        1,
        samples,
        tiling,
        usage,
        vk::SharingMode::eExclusive);
    res.image = device.createImage(imageInfo);

    const vk::MemoryRequirements memReqs = device.getImageMemoryRequirements(res.image);
    const uint32_t memType = findMemoryType(physicalDevice, memReqs.memoryTypeBits, memoryProps);
    res.memory = device.allocateMemory(vk::MemoryAllocateInfo(memReqs.size, memType));
    device.bindImageMemory(res.image, res.memory, 0);

    vk::ImageViewCreateInfo viewInfo(
        {},
        res.image,
        vk::ImageViewType::e2D,
        format,
        {},
        vk::ImageSubresourceRange(vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1));
    res.view = device.createImageView(viewInfo);

    return res;
}

struct BufferResource {
    vk::Buffer buffer;
    vk::DeviceMemory memory;

    void destroy(vk::Device device) {
        if (buffer) {
            device.destroyBuffer(buffer);
            buffer = nullptr;
        }
        if (memory) {
            device.freeMemory(memory);
            memory = nullptr;
        }
    }
};

BufferResource createHostBuffer(
    const vk::PhysicalDevice& physicalDevice,
    const vk::Device& device,
    vk::DeviceSize size,
    vk::BufferUsageFlags usage,
    const void* initialData) {
    BufferResource res;
    res.buffer = device.createBuffer(
        vk::BufferCreateInfo({}, size, usage, vk::SharingMode::eExclusive));

    const vk::MemoryRequirements memReqs = device.getBufferMemoryRequirements(res.buffer);
    const uint32_t memType = findMemoryType(
        physicalDevice,
        memReqs.memoryTypeBits,
        vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
    res.memory = device.allocateMemory(vk::MemoryAllocateInfo(memReqs.size, memType));
    device.bindBufferMemory(res.buffer, res.memory, 0);

    if (initialData != nullptr) {
        void* mapped = device.mapMemory(res.memory, 0, size);
        std::memcpy(mapped, initialData, static_cast<size_t>(size));
        device.unmapMemory(res.memory);
    }

    return res;
}

vk::RenderPass createRenderPass(
    const vk::Device& device,
    vk::Format colorFormat,
    vk::SampleCountFlagBits msaaSamples,
    vk::ImageLayout finalLayout) {
    std::vector<vk::AttachmentDescription> attachments;
    vk::AttachmentReference colorRef(0, vk::ImageLayout::eColorAttachmentOptimal);
    vk::AttachmentReference resolveRef(1, vk::ImageLayout::eColorAttachmentOptimal);

    if (msaaSamples != vk::SampleCountFlagBits::e1) {
        attachments.push_back(vk::AttachmentDescription(
            {},
            colorFormat,
            msaaSamples,
            vk::AttachmentLoadOp::eClear,
            vk::AttachmentStoreOp::eDontCare,
            vk::AttachmentLoadOp::eDontCare,
            vk::AttachmentStoreOp::eDontCare,
            vk::ImageLayout::eUndefined,
            vk::ImageLayout::eColorAttachmentOptimal));
        attachments.push_back(vk::AttachmentDescription(
            {},
            colorFormat,
            vk::SampleCountFlagBits::e1,
            vk::AttachmentLoadOp::eDontCare,
            vk::AttachmentStoreOp::eStore,
            vk::AttachmentLoadOp::eDontCare,
            vk::AttachmentStoreOp::eDontCare,
            vk::ImageLayout::eUndefined,
            finalLayout));
    } else {
        attachments.push_back(vk::AttachmentDescription(
            {},
            colorFormat,
            vk::SampleCountFlagBits::e1,
            vk::AttachmentLoadOp::eClear,
            vk::AttachmentStoreOp::eStore,
            vk::AttachmentLoadOp::eDontCare,
            vk::AttachmentStoreOp::eDontCare,
            vk::ImageLayout::eUndefined,
            finalLayout));
    }

    vk::SubpassDescription subpass(
        {},
        vk::PipelineBindPoint::eGraphics,
        0, nullptr,
        1, &colorRef,
        (msaaSamples != vk::SampleCountFlagBits::e1) ? &resolveRef : nullptr);

    vk::SubpassDependency dependency(
        VK_SUBPASS_EXTERNAL,
        0,
        vk::PipelineStageFlagBits::eColorAttachmentOutput,
        vk::PipelineStageFlagBits::eColorAttachmentOutput,
        {},
        vk::AccessFlagBits::eColorAttachmentWrite);

    vk::RenderPassCreateInfo rpInfo(
        {},
        static_cast<uint32_t>(attachments.size()),
        attachments.data(),
        1,
        &subpass,
        1,
        &dependency);
    return device.createRenderPass(rpInfo);
}

struct PipelineResources {
    vk::ShaderModule vertModule;
    vk::ShaderModule fragModule;
    vk::PipelineLayout layout;
    vk::Pipeline pipeline;

    void destroy(vk::Device device) {
        if (pipeline) {
            device.destroyPipeline(pipeline);
            pipeline = nullptr;
        }
        if (layout) {
            device.destroyPipelineLayout(layout);
            layout = nullptr;
        }
        if (vertModule) {
            device.destroyShaderModule(vertModule);
            vertModule = nullptr;
        }
        if (fragModule) {
            device.destroyShaderModule(fragModule);
            fragModule = nullptr;
        }
    }
};

PipelineResources createGraphicsPipeline(
    const vk::Device& device,
    vk::RenderPass renderPass,
    vk::SampleCountFlagBits msaaSamples) {
    PipelineResources res;
    res.vertModule = device.createShaderModule(
        vk::ShaderModuleCreateInfo({}, sizeof(kVertShaderSpirv), kVertShaderSpirv));
    res.fragModule = device.createShaderModule(
        vk::ShaderModuleCreateInfo({}, sizeof(kFragShaderSpirv), kFragShaderSpirv));

    std::array<vk::PipelineShaderStageCreateInfo, 2> stages = {
        vk::PipelineShaderStageCreateInfo({}, vk::ShaderStageFlagBits::eVertex, res.vertModule, "main"),
        vk::PipelineShaderStageCreateInfo({}, vk::ShaderStageFlagBits::eFragment, res.fragModule, "main")
    };

    vk::VertexInputBindingDescription bindingDesc(0, sizeof(Vertex), vk::VertexInputRate::eVertex);
    std::array<vk::VertexInputAttributeDescription, 2> attrDescs = {
        vk::VertexInputAttributeDescription(0, 0, vk::Format::eR32G32Sfloat, offsetof(Vertex, pos)),
        vk::VertexInputAttributeDescription(1, 0, vk::Format::eR32G32B32Sfloat, offsetof(Vertex, color))
    };

    vk::PipelineVertexInputStateCreateInfo vertexInput(
        {}, 1, &bindingDesc, static_cast<uint32_t>(attrDescs.size()), attrDescs.data());

    vk::PipelineInputAssemblyStateCreateInfo inputAssembly(
        {}, vk::PrimitiveTopology::eTriangleList, VK_FALSE);

    vk::PipelineViewportStateCreateInfo viewportState({}, 1, nullptr, 1, nullptr);

    vk::PipelineRasterizationStateCreateInfo rasterizer(
        {},
        VK_FALSE,
        VK_FALSE,
        vk::PolygonMode::eFill,
        vk::CullModeFlagBits::eNone,
        vk::FrontFace::eClockwise,
        VK_FALSE,
        0.0f, 0.0f, 0.0f,
        1.0f);

    vk::PipelineMultisampleStateCreateInfo multisampling({}, msaaSamples);

    vk::PipelineColorBlendAttachmentState colorBlendAttachment;
    colorBlendAttachment.colorWriteMask =
        vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG |
        vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA;
    colorBlendAttachment.blendEnable = VK_FALSE;

    vk::PipelineColorBlendStateCreateInfo colorBlending(
        {}, VK_FALSE, vk::LogicOp::eCopy, 1, &colorBlendAttachment);

    std::array<vk::DynamicState, 2> dynamicStates = {
        vk::DynamicState::eViewport,
        vk::DynamicState::eScissor
    };
    vk::PipelineDynamicStateCreateInfo dynamicState(
        {}, static_cast<uint32_t>(dynamicStates.size()), dynamicStates.data());

    vk::PushConstantRange pushRange(
        vk::ShaderStageFlagBits::eVertex, 0, sizeof(PushConstants));
    res.layout = device.createPipelineLayout(
        vk::PipelineLayoutCreateInfo({}, 0, nullptr, 1, &pushRange));

    vk::GraphicsPipelineCreateInfo pipelineInfo(
        {},
        static_cast<uint32_t>(stages.size()),
        stages.data(),
        &vertexInput,
        &inputAssembly,
        nullptr,
        &viewportState,
        &rasterizer,
        &multisampling,
        nullptr,
        &colorBlending,
        &dynamicState,
        res.layout,
        renderPass,
        0);

    auto result = device.createGraphicsPipeline(nullptr, pipelineInfo);
    if (result.result != vk::Result::eSuccess) {
        throw std::runtime_error("Failed to create Vulkan graphics pipeline.");
    }
    res.pipeline = result.value;
    return res;
}

PushConstants computeAspectScale(uint32_t width, uint32_t height) {
    float aspect = static_cast<float>(width) / static_cast<float>(std::max(1u, height));
    if (aspect >= 1.0f) {
        return {{1.0f / aspect, 1.0f}};
    }
    return {{1.0f, aspect}};
}

void recordDrawCommands(
    const vk::CommandBuffer& cmd,
    vk::RenderPass renderPass,
    vk::Framebuffer framebuffer,
    uint32_t width,
    uint32_t height,
    vk::Pipeline pipeline,
    vk::PipelineLayout pipelineLayout,
    vk::Buffer vertexBuffer,
    vk::Buffer indexBuffer,
    uint32_t indexCount,
    const Vec3& clearRgb) {
    std::array<vk::ClearValue, 1> clearValues = {
        vk::ClearColorValue(std::array<float, 4>{clearRgb.r, clearRgb.g, clearRgb.b, 1.0f})
    };

    vk::RenderPassBeginInfo rpBegin(
        renderPass,
        framebuffer,
        vk::Rect2D({0, 0}, {width, height}),
        static_cast<uint32_t>(clearValues.size()),
        clearValues.data());
    cmd.beginRenderPass(rpBegin, vk::SubpassContents::eInline);

    cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, pipeline);

    vk::Viewport viewport(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height), 0.0f, 1.0f);
    vk::Rect2D scissor({0, 0}, {width, height});
    cmd.setViewport(0, 1, &viewport);
    cmd.setScissor(0, 1, &scissor);

    PushConstants pc = computeAspectScale(width, height);
    cmd.pushConstants(pipelineLayout, vk::ShaderStageFlagBits::eVertex, 0, sizeof(PushConstants), &pc);

    vk::DeviceSize offset = 0;
    cmd.bindVertexBuffers(0, 1, &vertexBuffer, &offset);
    cmd.bindIndexBuffer(indexBuffer, 0, vk::IndexType::eUint32);
    cmd.drawIndexed(indexCount, 1, 0, 0, 0);

    cmd.endRenderPass();
}

vk::Instance createVulkanInstance(const std::vector<const char*>& extraExtensions, bool validate) {
    vk::ApplicationInfo appInfo("TealTriangleR", 1, "NoEngine", 1, VK_API_VERSION_1_0);

    std::vector<const char*> extensions = extraExtensions;
    vk::InstanceCreateFlags flags{};

    for (const auto& ext : vk::enumerateInstanceExtensionProperties()) {
        if (std::strcmp(ext.extensionName, VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME) == 0) {
            extensions.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
            flags |= vk::InstanceCreateFlagBits::eEnumeratePortabilityKHR;
            break;
        }
    }

    std::vector<const char*> layers;
    if (validate) {
        const char* validationLayer = "VK_LAYER_KHRONOS_validation";
        for (const auto& layer : vk::enumerateInstanceLayerProperties()) {
            if (std::strcmp(layer.layerName, validationLayer) == 0) {
                layers.push_back(validationLayer);
                break;
            }
        }
        if (layers.empty()) {
            std::cerr << "Warning: VK_LAYER_KHRONOS_validation requested but not found.\n";
        }
    }

    vk::InstanceCreateInfo createInfo(
        flags,
        &appInfo,
        static_cast<uint32_t>(layers.size()),
        layers.empty() ? nullptr : layers.data(),
        static_cast<uint32_t>(extensions.size()),
        extensions.empty() ? nullptr : extensions.data());
    return vk::createInstance(createInfo);
}

int scorePhysicalDevice(const vk::PhysicalDevice& dev) {
    const auto props = dev.getProperties();
    if (props.deviceType == vk::PhysicalDeviceType::eDiscreteGpu) {
        return 3;
    }
    if (props.deviceType == vk::PhysicalDeviceType::eIntegratedGpu) {
        return 2;
    }
    return 1;
}

void renderHeadlessToPpm(const Options& opts) {
    vk::Instance instance = createVulkanInstance({}, opts.validate);

    auto devices = instance.enumeratePhysicalDevices();
    if (devices.empty()) {
        instance.destroy();
        throw std::runtime_error("No Vulkan physical devices found.");
    }

    vk::PhysicalDevice physicalDevice;
    uint32_t graphicsQueueFamily = UINT32_MAX;
    int bestScore = -1;

    for (const auto& dev : devices) {
        const auto families = dev.getQueueFamilyProperties();
        for (uint32_t i = 0; i < static_cast<uint32_t>(families.size()); ++i) {
            if (families[i].queueFlags & vk::QueueFlagBits::eGraphics) {
                int score = scorePhysicalDevice(dev);
                if (score > bestScore) {
                    bestScore = score;
                    physicalDevice = dev;
                    graphicsQueueFamily = i;
                }
                break;
            }
        }
    }

    if (graphicsQueueFamily == UINT32_MAX) {
        instance.destroy();
        throw std::runtime_error("No Vulkan physical device with a graphics queue found.");
    }

    std::cout << "Headless rendering on: " << physicalDevice.getProperties().deviceName << "\n";

    float queuePriority = 1.0f;
    vk::DeviceQueueCreateInfo queueInfo({}, graphicsQueueFamily, 1, &queuePriority);
    vk::Device device = physicalDevice.createDevice(vk::DeviceCreateInfo({}, 1, &queueInfo));
    vk::Queue queue = device.getQueue(graphicsQueueFamily, 0);

    const vk::Format colorFormat = vk::Format::eR8G8B8A8Srgb;
    const bool srgb = isSrgbFormat(colorFormat);
    const vk::SampleCountFlagBits msaaSamples = pickMaxUsableSampleCount(physicalDevice);

    vk::RenderPass renderPass =
        createRenderPass(device, colorFormat, msaaSamples, vk::ImageLayout::eTransferSrcOptimal);

    ImageResource msaaColor;
    if (msaaSamples != vk::SampleCountFlagBits::e1) {
        msaaColor = createImageAndView(
            physicalDevice,
            device,
            opts.width,
            opts.height,
            colorFormat,
            msaaSamples,
            vk::ImageTiling::eOptimal,
            vk::ImageUsageFlagBits::eTransientAttachment | vk::ImageUsageFlagBits::eColorAttachment,
            vk::MemoryPropertyFlagBits::eDeviceLocal);
    }

    ImageResource resolveTarget = createImageAndView(
        physicalDevice,
        device,
        opts.width,
        opts.height,
        colorFormat,
        vk::SampleCountFlagBits::e1,
        vk::ImageTiling::eOptimal,
        vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eTransferSrc,
        vk::MemoryPropertyFlagBits::eDeviceLocal);

    std::vector<vk::ImageView> fbAttachments;
    if (msaaSamples != vk::SampleCountFlagBits::e1) {
        fbAttachments.push_back(msaaColor.view);
    }
    fbAttachments.push_back(resolveTarget.view);

    vk::Framebuffer framebuffer = device.createFramebuffer(vk::FramebufferCreateInfo(
        {},
        renderPass,
        static_cast<uint32_t>(fbAttachments.size()),
        fbAttachments.data(),
        opts.width,
        opts.height,
        1));

    PipelineResources pipeline = createGraphicsPipeline(device, renderPass, msaaSamples);
    const SceneGeometry geo = buildSceneGeometry(srgb);

    BufferResource vertexBuffer = createHostBuffer(
        physicalDevice,
        device,
        sizeof(Vertex) * geo.vertices.size(),
        vk::BufferUsageFlagBits::eVertexBuffer,
        geo.vertices.data());
    BufferResource indexBuffer = createHostBuffer(
        physicalDevice,
        device,
        sizeof(uint32_t) * geo.indices.size(),
        vk::BufferUsageFlagBits::eIndexBuffer,
        geo.indices.data());

    const vk::DeviceSize pixelBytes =
        static_cast<vk::DeviceSize>(opts.width) * opts.height * 4;
    BufferResource readbackBuffer = createHostBuffer(
        physicalDevice,
        device,
        pixelBytes,
        vk::BufferUsageFlagBits::eTransferDst,
        nullptr);

    vk::CommandPool cmdPool =
        device.createCommandPool(vk::CommandPoolCreateInfo({}, graphicsQueueFamily));
    vk::CommandBuffer cmd =
        device.allocateCommandBuffers(
            vk::CommandBufferAllocateInfo(cmdPool, vk::CommandBufferLevel::ePrimary, 1))
            .front();

    const Vec3 bg = makeColor(0x11, 0x18, 0x27, srgb);

    cmd.begin(vk::CommandBufferBeginInfo(vk::CommandBufferUsageFlagBits::eOneTimeSubmit));
    recordDrawCommands(
        cmd,
        renderPass,
        framebuffer,
        opts.width,
        opts.height,
        pipeline.pipeline,
        pipeline.layout,
        vertexBuffer.buffer,
        indexBuffer.buffer,
        static_cast<uint32_t>(geo.indices.size()),
        bg);

    vk::BufferImageCopy region(
        0,
        0,
        0,
        vk::ImageSubresourceLayers(vk::ImageAspectFlagBits::eColor, 0, 0, 1),
        vk::Offset3D(0, 0, 0),
        vk::Extent3D(opts.width, opts.height, 1));
    cmd.copyImageToBuffer(
        resolveTarget.image,
        vk::ImageLayout::eTransferSrcOptimal,
        readbackBuffer.buffer,
        1,
        &region);

    vk::BufferMemoryBarrier hostBarrier(
        vk::AccessFlagBits::eTransferWrite,
        vk::AccessFlagBits::eHostRead,
        VK_QUEUE_FAMILY_IGNORED,
        VK_QUEUE_FAMILY_IGNORED,
        readbackBuffer.buffer,
        0,
        pixelBytes);
    cmd.pipelineBarrier(
        vk::PipelineStageFlagBits::eTransfer,
        vk::PipelineStageFlagBits::eHost,
        {},
        0, nullptr,
        1, &hostBarrier,
        0, nullptr);
    cmd.end();

    vk::Fence fence = device.createFence({});
    vk::SubmitInfo submitInfo(0, nullptr, nullptr, 1, &cmd);
    if (queue.submit(1, &submitInfo, fence) != vk::Result::eSuccess) {
        throw std::runtime_error("Failed to submit headless render command buffer.");
    }
    if (device.waitForFences(1, &fence, VK_TRUE, UINT64_MAX) != vk::Result::eSuccess) {
        throw std::runtime_error("Failed waiting for headless render fence.");
    }

    const uint8_t* rgba =
        static_cast<const uint8_t*>(device.mapMemory(readbackBuffer.memory, 0, pixelBytes));
    std::ofstream out(opts.outputPath, std::ios::binary);
    if (!out) {
        device.unmapMemory(readbackBuffer.memory);
        throw std::runtime_error("Failed to open output file: " + opts.outputPath);
    }
    out << "P6\n" << opts.width << " " << opts.height << "\n255\n";
    std::vector<uint8_t> rgbRow(static_cast<size_t>(opts.width) * 3);
    for (uint32_t y = 0; y < opts.height; ++y) {
        const uint8_t* src = rgba + static_cast<size_t>(y) * opts.width * 4;
        for (uint32_t x = 0; x < opts.width; ++x) {
            rgbRow[x * 3 + 0] = src[x * 4 + 0];
            rgbRow[x * 3 + 1] = src[x * 4 + 1];
            rgbRow[x * 3 + 2] = src[x * 4 + 2];
        }
        out.write(reinterpret_cast<const char*>(rgbRow.data()), static_cast<std::streamsize>(rgbRow.size()));
    }
    out.close();
    device.unmapMemory(readbackBuffer.memory);

    std::cout << "Saved rendered image to " << opts.outputPath
              << " (" << opts.width << "x" << opts.height << ")\n";

    device.destroyFence(fence);
    device.destroyCommandPool(cmdPool);
    readbackBuffer.destroy(device);
    indexBuffer.destroy(device);
    vertexBuffer.destroy(device);
    pipeline.destroy(device);
    device.destroyFramebuffer(framebuffer);
    resolveTarget.destroy(device);
    msaaColor.destroy(device);
    device.destroyRenderPass(renderPass);
    device.destroy();
    instance.destroy();
}

#ifdef HAS_X11
void renderWindowedX11(const Options& opts) {
    Display* display = XOpenDisplay(nullptr);
    if (display == nullptr) {
        throw std::runtime_error("Failed to open X11 display (run with --headless to render to a file).");
    }

    const int screen = DefaultScreen(display);
    Window root = RootWindow(display, screen);
    Window window = XCreateSimpleWindow(
        display,
        root,
        100,
        100,
        opts.width,
        opts.height,
        1,
        BlackPixel(display, screen),
        WhitePixel(display, screen));

    XStoreName(display, window, "RGB Equilateral Triangle + R [Vulkan]");
    Atom wmDelete = XInternAtom(display, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(display, window, &wmDelete, 1);
    XSelectInput(display, window, ExposureMask | KeyPressMask | StructureNotifyMask);
    XMapWindow(display, window);
    XFlush(display);

    std::vector<const char*> instanceExts = {
        VK_KHR_SURFACE_EXTENSION_NAME,
        VK_KHR_XLIB_SURFACE_EXTENSION_NAME
    };
    vk::Instance instance = createVulkanInstance(instanceExts, opts.validate);

    VkSurfaceKHR rawSurface = VK_NULL_HANDLE;
    VkXlibSurfaceCreateInfoKHR surfInfo{};
    surfInfo.sType = VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR;
    surfInfo.dpy = display;
    surfInfo.window = window;
    if (vkCreateXlibSurfaceKHR(instance, &surfInfo, nullptr, &rawSurface) != VK_SUCCESS) {
        instance.destroy();
        XDestroyWindow(display, window);
        XCloseDisplay(display);
        throw std::runtime_error("Failed to create X11 Vulkan surface.");
    }
    vk::SurfaceKHR surface(rawSurface);

    const auto devices = instance.enumeratePhysicalDevices();
    if (devices.empty()) {
        instance.destroySurfaceKHR(surface);
        instance.destroy();
        XDestroyWindow(display, window);
        XCloseDisplay(display);
        throw std::runtime_error("No Vulkan physical devices found.");
    }

    vk::PhysicalDevice physicalDevice;
    uint32_t graphicsFamily = UINT32_MAX;
    uint32_t presentFamily = UINT32_MAX;
    int bestScore = -1;

    for (const auto& dev : devices) {
        bool hasSwapchainExt = false;
        for (const auto& ext : dev.enumerateDeviceExtensionProperties()) {
            if (std::strcmp(ext.extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME) == 0) {
                hasSwapchainExt = true;
                break;
            }
        }
        if (!hasSwapchainExt) {
            continue;
        }

        const auto families = dev.getQueueFamilyProperties();
        uint32_t gIdx = UINT32_MAX;
        uint32_t pIdx = UINT32_MAX;
        for (uint32_t i = 0; i < static_cast<uint32_t>(families.size()); ++i) {
            if ((families[i].queueFlags & vk::QueueFlagBits::eGraphics) && gIdx == UINT32_MAX) {
                gIdx = i;
            }
            if (dev.getSurfaceSupportKHR(i, surface) && pIdx == UINT32_MAX) {
                pIdx = i;
            }
            if ((families[i].queueFlags & vk::QueueFlagBits::eGraphics) &&
                dev.getSurfaceSupportKHR(i, surface)) {
                gIdx = i;
                pIdx = i;
                break;
            }
        }

        if (gIdx != UINT32_MAX && pIdx != UINT32_MAX) {
            int score = scorePhysicalDevice(dev);
            if (score > bestScore) {
                bestScore = score;
                physicalDevice = dev;
                graphicsFamily = gIdx;
                presentFamily = pIdx;
            }
        }
    }

    if (graphicsFamily == UINT32_MAX) {
        instance.destroySurfaceKHR(surface);
        instance.destroy();
        XDestroyWindow(display, window);
        XCloseDisplay(display);
        throw std::runtime_error("No Vulkan GPU supporting graphics + X11 presentation found.");
    }

    std::cout << "Windowed rendering on: " << physicalDevice.getProperties().deviceName
              << " (press Esc or Q to quit)\n";

    std::vector<uint32_t> uniqueFamilies = {graphicsFamily};
    if (presentFamily != graphicsFamily) {
        uniqueFamilies.push_back(presentFamily);
    }
    float queuePriority = 1.0f;
    std::vector<vk::DeviceQueueCreateInfo> queueInfos;
    for (uint32_t fam : uniqueFamilies) {
        queueInfos.emplace_back(vk::DeviceQueueCreateFlags{}, fam, 1, &queuePriority);
    }

    const char* deviceExt = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
    vk::Device device = physicalDevice.createDevice(vk::DeviceCreateInfo(
        {},
        static_cast<uint32_t>(queueInfos.size()),
        queueInfos.data(),
        0, nullptr,
        1, &deviceExt));
    vk::Queue graphicsQueue = device.getQueue(graphicsFamily, 0);
    vk::Queue presentQueue = device.getQueue(presentFamily, 0);

    const auto formats = physicalDevice.getSurfaceFormatsKHR(surface);
    vk::SurfaceFormatKHR chosenFormat = formats.front();
    for (const auto& f : formats) {
        if (f.format == vk::Format::eB8G8R8A8Srgb &&
            f.colorSpace == vk::ColorSpaceKHR::eSrgbNonlinear) {
            chosenFormat = f;
            break;
        }
    }

    const bool srgb = isSrgbFormat(chosenFormat.format);
    const vk::SampleCountFlagBits msaaSamples = pickMaxUsableSampleCount(physicalDevice);
    const Vec3 bg = makeColor(0x11, 0x18, 0x27, srgb);

    vk::RenderPass renderPass = createRenderPass(
        device, chosenFormat.format, msaaSamples, vk::ImageLayout::ePresentSrcKHR);
    PipelineResources pipeline = createGraphicsPipeline(device, renderPass, msaaSamples);

    const SceneGeometry geo = buildSceneGeometry(srgb);
    BufferResource vertexBuffer = createHostBuffer(
        physicalDevice,
        device,
        sizeof(Vertex) * geo.vertices.size(),
        vk::BufferUsageFlagBits::eVertexBuffer,
        geo.vertices.data());
    BufferResource indexBuffer = createHostBuffer(
        physicalDevice,
        device,
        sizeof(uint32_t) * geo.indices.size(),
        vk::BufferUsageFlagBits::eIndexBuffer,
        geo.indices.data());

    vk::CommandPool cmdPool = device.createCommandPool(vk::CommandPoolCreateInfo(
        vk::CommandPoolCreateFlagBits::eResetCommandBuffer, graphicsFamily));
    std::vector<vk::CommandBuffer> cmdBuffers = device.allocateCommandBuffers(
        vk::CommandBufferAllocateInfo(cmdPool, vk::CommandBufferLevel::ePrimary, kMaxFramesInFlight));

    struct SwapchainState {
        vk::SwapchainKHR swapchain;
        vk::Extent2D extent;
        std::vector<vk::Image> images;
        std::vector<vk::ImageView> views;
        ImageResource msaaColor;
        std::vector<vk::Framebuffer> framebuffers;
        std::vector<vk::Semaphore> renderFinishedSemaphores;

        void cleanup(vk::Device dev) {
            for (auto fb : framebuffers) {
                dev.destroyFramebuffer(fb);
            }
            framebuffers.clear();
            msaaColor.destroy(dev);
            for (auto v : views) {
                dev.destroyImageView(v);
            }
            views.clear();
            for (auto sem : renderFinishedSemaphores) {
                dev.destroySemaphore(sem);
            }
            renderFinishedSemaphores.clear();
            if (swapchain) {
                dev.destroySwapchainKHR(swapchain);
                swapchain = nullptr;
            }
        }
    } sc;

    auto createSwapchain = [&](uint32_t targetW, uint32_t targetH) {
        const auto caps = physicalDevice.getSurfaceCapabilitiesKHR(surface);
        vk::Extent2D extent;
        if (caps.currentExtent.width != std::numeric_limits<uint32_t>::max()) {
            extent = caps.currentExtent;
        } else {
            extent.width = std::clamp(targetW, caps.minImageExtent.width, caps.maxImageExtent.width);
            extent.height = std::clamp(targetH, caps.minImageExtent.height, caps.maxImageExtent.height);
        }
        extent.width = std::max(1u, extent.width);
        extent.height = std::max(1u, extent.height);

        uint32_t imageCount = caps.minImageCount + 1;
        if (caps.maxImageCount > 0 && imageCount > caps.maxImageCount) {
            imageCount = caps.maxImageCount;
        }

        vk::SharingMode sharingMode = vk::SharingMode::eExclusive;
        uint32_t queueFamilyCount = 0;
        const uint32_t* queueFamilyPtr = nullptr;
        uint32_t familyIndices[2] = {graphicsFamily, presentFamily};
        if (graphicsFamily != presentFamily) {
            sharingMode = vk::SharingMode::eConcurrent;
            queueFamilyCount = 2;
            queueFamilyPtr = familyIndices;
        }

        vk::SwapchainCreateInfoKHR scInfo(
            {},
            surface,
            imageCount,
            chosenFormat.format,
            chosenFormat.colorSpace,
            extent,
            1,
            vk::ImageUsageFlagBits::eColorAttachment,
            sharingMode,
            queueFamilyCount,
            queueFamilyPtr,
            caps.currentTransform,
            vk::CompositeAlphaFlagBitsKHR::eOpaque,
            vk::PresentModeKHR::eFifo,
            VK_TRUE);

        sc.extent = extent;
        sc.swapchain = device.createSwapchainKHR(scInfo);
        sc.images = device.getSwapchainImagesKHR(sc.swapchain);

        if (msaaSamples != vk::SampleCountFlagBits::e1) {
            sc.msaaColor = createImageAndView(
                physicalDevice,
                device,
                extent.width,
                extent.height,
                chosenFormat.format,
                msaaSamples,
                vk::ImageTiling::eOptimal,
                vk::ImageUsageFlagBits::eTransientAttachment | vk::ImageUsageFlagBits::eColorAttachment,
                vk::MemoryPropertyFlagBits::eDeviceLocal);
        }

        sc.views.reserve(sc.images.size());
        sc.framebuffers.reserve(sc.images.size());
        sc.renderFinishedSemaphores.reserve(sc.images.size());

        for (const auto& img : sc.images) {
            vk::ImageView view = device.createImageView(vk::ImageViewCreateInfo(
                {},
                img,
                vk::ImageViewType::e2D,
                chosenFormat.format,
                {},
                vk::ImageSubresourceRange(vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1)));
            sc.views.push_back(view);

            std::vector<vk::ImageView> attachments;
            if (msaaSamples != vk::SampleCountFlagBits::e1) {
                attachments.push_back(sc.msaaColor.view);
            }
            attachments.push_back(view);

            sc.framebuffers.push_back(device.createFramebuffer(vk::FramebufferCreateInfo(
                {},
                renderPass,
                static_cast<uint32_t>(attachments.size()),
                attachments.data(),
                extent.width,
                extent.height,
                1)));
            sc.renderFinishedSemaphores.push_back(device.createSemaphore({}));
        }
    };

    createSwapchain(opts.width, opts.height);

    std::array<vk::Semaphore, kMaxFramesInFlight> imageAvailableSemaphores;
    std::array<vk::Fence, kMaxFramesInFlight> inFlightFences;
    for (int i = 0; i < kMaxFramesInFlight; ++i) {
        imageAvailableSemaphores[i] = device.createSemaphore({});
        inFlightFences[i] = device.createFence(vk::FenceCreateInfo(vk::FenceCreateFlagBits::eSignaled));
    }

    uint32_t currentWidth = opts.width;
    uint32_t currentHeight = opts.height;
    bool needsRecreate = false;
    bool running = true;
    int currentFrame = 0;

    while (running) {
        while (XPending(display) > 0) {
            XEvent event;
            XNextEvent(display, &event);
            if (event.type == ClientMessage &&
                static_cast<Atom>(event.xclient.data.l[0]) == wmDelete) {
                running = false;
            } else if (event.type == KeyPress) {
                KeySym key = XLookupKeysym(&event.xkey, 0);
                if (key == XK_Escape || key == XK_q || key == XK_Q) {
                    running = false;
                }
            } else if (event.type == ConfigureNotify) {
                uint32_t nw = static_cast<uint32_t>(std::max(1, event.xconfigure.width));
                uint32_t nh = static_cast<uint32_t>(std::max(1, event.xconfigure.height));
                if (nw != currentWidth || nh != currentHeight) {
                    currentWidth = nw;
                    currentHeight = nh;
                    needsRecreate = true;
                }
            }
        }
        if (!running) {
            break;
        }

        if (needsRecreate) {
            device.waitIdle();
            sc.cleanup(device);
            createSwapchain(currentWidth, currentHeight);
            needsRecreate = false;
        }

        auto waitRes = device.waitForFences(1, &inFlightFences[currentFrame], VK_TRUE, UINT64_MAX);
        if (waitRes != vk::Result::eSuccess) {
            throw std::runtime_error("Failed waiting for frame fence.");
        }

        uint32_t imageIndex = 0;
        vk::Result acquireRes = vk::Result::eSuccess;
        try {
            auto acq = device.acquireNextImageKHR(
                sc.swapchain, UINT64_MAX, imageAvailableSemaphores[currentFrame], nullptr);
            acquireRes = acq.result;
            imageIndex = acq.value;
        } catch (const vk::OutOfDateKHRError&) {
            needsRecreate = true;
            continue;
        }
        if (acquireRes == vk::Result::eSuboptimalKHR) {
            needsRecreate = true;
        }

        if (device.resetFences(1, &inFlightFences[currentFrame]) != vk::Result::eSuccess) {
            throw std::runtime_error("Failed resetting frame fence.");
        }

        vk::CommandBuffer cmd = cmdBuffers[currentFrame];
        cmd.reset();
        cmd.begin(vk::CommandBufferBeginInfo(vk::CommandBufferUsageFlagBits::eOneTimeSubmit));
        recordDrawCommands(
            cmd,
            renderPass,
            sc.framebuffers[imageIndex],
            sc.extent.width,
            sc.extent.height,
            pipeline.pipeline,
            pipeline.layout,
            vertexBuffer.buffer,
            indexBuffer.buffer,
            static_cast<uint32_t>(geo.indices.size()),
            bg);
        cmd.end();

        vk::PipelineStageFlags waitStage = vk::PipelineStageFlagBits::eColorAttachmentOutput;
        vk::SubmitInfo submitInfo(
            1, &imageAvailableSemaphores[currentFrame],
            &waitStage,
            1, &cmd,
            1, &sc.renderFinishedSemaphores[imageIndex]);
        if (graphicsQueue.submit(1, &submitInfo, inFlightFences[currentFrame]) != vk::Result::eSuccess) {
            throw std::runtime_error("Failed to submit draw command buffer.");
        }

        vk::PresentInfoKHR presentInfo(
            1, &sc.renderFinishedSemaphores[imageIndex],
            1, &sc.swapchain,
            &imageIndex);
        try {
            vk::Result presRes = presentQueue.presentKHR(presentInfo);
            if (presRes == vk::Result::eSuboptimalKHR) {
                needsRecreate = true;
            }
        } catch (const vk::OutOfDateKHRError&) {
            needsRecreate = true;
        }

        currentFrame = (currentFrame + 1) % kMaxFramesInFlight;
    }

    device.waitIdle();

    for (int i = 0; i < kMaxFramesInFlight; ++i) {
        device.destroyFence(inFlightFences[i]);
        device.destroySemaphore(imageAvailableSemaphores[i]);
    }
    sc.cleanup(device);
    device.destroyCommandPool(cmdPool);
    indexBuffer.destroy(device);
    vertexBuffer.destroy(device);
    pipeline.destroy(device);
    device.destroyRenderPass(renderPass);
    device.destroy();
    instance.destroySurfaceKHR(surface);
    instance.destroy();
    XDestroyWindow(display, window);
    XCloseDisplay(display);
}
#endif

void printUsage(const char* prog) {
    std::cout << "Usage: " << prog << " [options]\n"
              << "Options:\n"
              << "  --headless           Render offscreen to a PPM image instead of opening a window\n"
              << "  --output <file.ppm>  Output PPM file path (implies --headless; default: triangle-r.ppm)\n"
              << "  --width <px>         Viewport width in pixels (default: " << kDefaultWidth << ")\n"
              << "  --height <px>        Viewport height in pixels (default: " << kDefaultHeight << ")\n"
              << "  --validate           Enable VK_LAYER_KHRONOS_validation if installed\n"
              << "  --help               Show this help message\n";
}

Options parseArgs(int argc, char** argv) {
    Options opts;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--headless") {
            opts.headless = true;
        } else if (arg == "--validate") {
            opts.validate = true;
        } else if (arg == "--output" && i + 1 < argc) {
            opts.outputPath = argv[++i];
            opts.outputExplicit = true;
            opts.headless = true;
        } else if (arg == "--width" && i + 1 < argc) {
            opts.width = static_cast<uint32_t>(std::max(1, std::atoi(argv[++i])));
        } else if (arg == "--height" && i + 1 < argc) {
            opts.height = static_cast<uint32_t>(std::max(1, std::atoi(argv[++i])));
        } else if (arg == "--help" || arg == "-h") {
            printUsage(argv[0]);
            std::exit(0);
        } else {
            throw std::runtime_error("Unknown or incomplete argument: " + arg);
        }
    }
    return opts;
}

} // namespace

int main(int argc, char** argv) {
    try {
        Options opts = parseArgs(argc, argv);

#ifdef HAS_X11
        if (!opts.headless && std::getenv("DISPLAY") != nullptr) {
            renderWindowedX11(opts);
        } else {
            if (!opts.headless && !opts.outputExplicit) {
                std::cout << "DISPLAY not set; falling back to headless render.\n";
            }
            renderHeadlessToPpm(opts);
        }
#else
        renderHeadlessToPpm(opts);
#endif
    } catch (const vk::SystemError& err) {
        std::cerr << "Vulkan Error: " << err.what() << "\n";
        return 1;
    } catch (const std::exception& err) {
        std::cerr << "Error: " << err.what() << "\n";
        return 1;
    }
    return 0;
}
