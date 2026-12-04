#define VK_USE_PLATFORM_XLIB_KHR
#include <vulkan/vulkan.hpp>

#include <X11/Xutil.h>
#include <X11/keysym.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <limits>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

constexpr uint32_t kWindowWidth = 720;
constexpr uint32_t kWindowHeight = 720;
constexpr int kMaxFramesInFlight = 2;

// GLSL Vertex Shader compilado para SPIR-V com glslc:
//
//   #version 450
//   layout(location = 0) in vec3 inPosition;
//   layout(location = 1) in vec4 inColor;
//   layout(location = 0) out vec4 fragColor;
//   void main() {
//       gl_Position = vec4(inPosition, 1.0);
//       fragColor = inColor;
//   }
constexpr uint32_t kVertexShaderSpirv[] = {
    0x07230203, 0x00010000, 0x000d000b, 0x0000001f, 0x00000000, 0x00020011,
    0x00000001, 0x0006000b, 0x00000001, 0x4c534c47, 0x6474732e, 0x3035342e,
    0x00000000, 0x0003000e, 0x00000000, 0x00000001, 0x0009000f, 0x00000000,
    0x00000004, 0x6e69616d, 0x00000000, 0x0000000d, 0x00000012, 0x0000001b,
    0x0000001d, 0x00030003, 0x00000002, 0x000001c2, 0x000a0004, 0x475f4c47,
    0x4c474f4f, 0x70635f45, 0x74735f70, 0x5f656c79, 0x656e696c, 0x7269645f,
    0x69746365, 0x00006576, 0x00080004, 0x475f4c47, 0x4c474f4f, 0x6e695f45,
    0x64756c63, 0x69645f65, 0x74636572, 0x00657669, 0x00040005, 0x00000004,
    0x6e69616d, 0x00000000, 0x00060005, 0x0000000b, 0x505f6c67, 0x65567265,
    0x78657472, 0x00000000, 0x00060006, 0x0000000b, 0x00000000, 0x505f6c67,
    0x7469736f, 0x006e6f69, 0x00070006, 0x0000000b, 0x00000001, 0x505f6c67,
    0x746e696f, 0x657a6953, 0x00000000, 0x00070006, 0x0000000b, 0x00000002,
    0x435f6c67, 0x4470696c, 0x61747369, 0x0065636e, 0x00070006, 0x0000000b,
    0x00000003, 0x435f6c67, 0x446c6c75, 0x61747369, 0x0065636e, 0x00030005,
    0x0000000d, 0x00000000, 0x00050005, 0x00000012, 0x6f506e69, 0x69746973,
    0x00006e6f, 0x00050005, 0x0000001b, 0x67617266, 0x6f6c6f43, 0x00000072,
    0x00040005, 0x0000001d, 0x6f436e69, 0x00726f6c, 0x00030047, 0x0000000b,
    0x00000002, 0x00050048, 0x0000000b, 0x00000000, 0x0000000b, 0x00000000,
    0x00050048, 0x0000000b, 0x00000001, 0x0000000b, 0x00000001, 0x00050048,
    0x0000000b, 0x00000002, 0x0000000b, 0x00000003, 0x00050048, 0x0000000b,
    0x00000003, 0x0000000b, 0x00000004, 0x00040047, 0x00000012, 0x0000001e,
    0x00000000, 0x00040047, 0x0000001b, 0x0000001e, 0x00000000, 0x00040047,
    0x0000001d, 0x0000001e, 0x00000001, 0x00020013, 0x00000002, 0x00030021,
    0x00000003, 0x00000002, 0x00030016, 0x00000006, 0x00000020, 0x00040017,
    0x00000007, 0x00000006, 0x00000004, 0x00040015, 0x00000008, 0x00000020,
    0x00000000, 0x0004002b, 0x00000008, 0x00000009, 0x00000001, 0x0004001c,
    0x0000000a, 0x00000006, 0x00000009, 0x0006001e, 0x0000000b, 0x00000007,
    0x00000006, 0x0000000a, 0x0000000a, 0x00040020, 0x0000000c, 0x00000003,
    0x0000000b, 0x0004003b, 0x0000000c, 0x0000000d, 0x00000003, 0x00040015,
    0x0000000e, 0x00000020, 0x00000001, 0x0004002b, 0x0000000e, 0x0000000f,
    0x00000000, 0x00040017, 0x00000010, 0x00000006, 0x00000003, 0x00040020,
    0x00000011, 0x00000001, 0x00000010, 0x0004003b, 0x00000011, 0x00000012,
    0x00000001, 0x0004002b, 0x00000006, 0x00000014, 0x3f800000, 0x00040020,
    0x00000019, 0x00000003, 0x00000007, 0x0004003b, 0x00000019, 0x0000001b,
    0x00000003, 0x00040020, 0x0000001c, 0x00000001, 0x00000007, 0x0004003b,
    0x0000001c, 0x0000001d, 0x00000001, 0x00050036, 0x00000002, 0x00000004,
    0x00000000, 0x00000003, 0x000200f8, 0x00000005, 0x0004003d, 0x00000010,
    0x00000013, 0x00000012, 0x00050051, 0x00000006, 0x00000015, 0x00000013,
    0x00000000, 0x00050051, 0x00000006, 0x00000016, 0x00000013, 0x00000001,
    0x00050051, 0x00000006, 0x00000017, 0x00000013, 0x00000002, 0x00070050,
    0x00000007, 0x00000018, 0x00000015, 0x00000016, 0x00000017, 0x00000014,
    0x00050041, 0x00000019, 0x0000001a, 0x0000000d, 0x0000000f, 0x0003003e,
    0x0000001a, 0x00000018, 0x0004003d, 0x00000007, 0x0000001e, 0x0000001d,
    0x0003003e, 0x0000001b, 0x0000001e, 0x000100fd, 0x00010038
};

// GLSL Fragment Shader compilado para SPIR-V com glslc:
//
//   #version 450
//   layout(push_constant) uniform PushConstants {
//       float alphaScale;
//   } pc;
//   layout(location = 0) in vec4 fragColor;
//   layout(location = 0) out vec4 outColor;
//   void main() {
//       outColor = vec4(fragColor.rgb, fragColor.a * pc.alphaScale);
//   }
constexpr uint32_t kFragmentShaderSpirv[] = {
    0x07230203, 0x00010000, 0x000d000b, 0x00000021, 0x00000000, 0x00020011,
    0x00000001, 0x0006000b, 0x00000001, 0x4c534c47, 0x6474732e, 0x3035342e,
    0x00000000, 0x0003000e, 0x00000000, 0x00000001, 0x0007000f, 0x00000004,
    0x00000004, 0x6e69616d, 0x00000000, 0x00000009, 0x0000000b, 0x00030010,
    0x00000004, 0x00000007, 0x00030003, 0x00000002, 0x000001c2, 0x000a0004,
    0x475f4c47, 0x4c474f4f, 0x70635f45, 0x74735f70, 0x5f656c79, 0x656e696c,
    0x7269645f, 0x69746365, 0x00006576, 0x00080004, 0x475f4c47, 0x4c474f4f,
    0x6e695f45, 0x64756c63, 0x69645f65, 0x74636572, 0x00657669, 0x00040005,
    0x00000004, 0x6e69616d, 0x00000000, 0x00050005, 0x00000009, 0x4374756f,
    0x726f6c6f, 0x00000000, 0x00050005, 0x0000000b, 0x67617266, 0x6f6c6f43,
    0x00000072, 0x00060005, 0x00000014, 0x68737550, 0x736e6f43, 0x746e6174,
    0x00000073, 0x00060006, 0x00000014, 0x00000000, 0x68706c61, 0x61635361,
    0x0000656c, 0x00030005, 0x00000016, 0x00006370, 0x00040047, 0x00000009,
    0x0000001e, 0x00000000, 0x00040047, 0x0000000b, 0x0000001e, 0x00000000,
    0x00030047, 0x00000014, 0x00000002, 0x00050048, 0x00000014, 0x00000000,
    0x00000023, 0x00000000, 0x00020013, 0x00000002, 0x00030021, 0x00000003,
    0x00000002, 0x00030016, 0x00000006, 0x00000020, 0x00040017, 0x00000007,
    0x00000006, 0x00000004, 0x00040020, 0x00000008, 0x00000003, 0x00000007,
    0x0004003b, 0x00000008, 0x00000009, 0x00000003, 0x00040020, 0x0000000a,
    0x00000001, 0x00000007, 0x0004003b, 0x0000000a, 0x0000000b, 0x00000001,
    0x00040017, 0x0000000c, 0x00000006, 0x00000003, 0x00040015, 0x0000000f,
    0x00000020, 0x00000000, 0x0004002b, 0x0000000f, 0x00000010, 0x00000003,
    0x00040020, 0x00000011, 0x00000001, 0x00000006, 0x0003001e, 0x00000014,
    0x00000006, 0x00040020, 0x00000015, 0x00000009, 0x00000014, 0x0004003b,
    0x00000015, 0x00000016, 0x00000009, 0x00040015, 0x00000017, 0x00000020,
    0x00000001, 0x0004002b, 0x00000017, 0x00000018, 0x00000000, 0x00040020,
    0x00000019, 0x00000009, 0x00000006, 0x00050036, 0x00000002, 0x00000004,
    0x00000000, 0x00000003, 0x000200f8, 0x00000005, 0x0004003d, 0x00000007,
    0x0000000d, 0x0000000b, 0x0008004f, 0x0000000c, 0x0000000e, 0x0000000d,
    0x0000000d, 0x00000000, 0x00000001, 0x00000002, 0x00050041, 0x00000011,
    0x00000012, 0x0000000b, 0x00000010, 0x0004003d, 0x00000006, 0x00000013,
    0x00000012, 0x00050041, 0x00000019, 0x0000001a, 0x00000016, 0x00000018,
    0x0004003d, 0x00000006, 0x0000001b, 0x0000001a, 0x00050085, 0x00000006,
    0x0000001c, 0x00000013, 0x0000001b, 0x00050051, 0x00000006, 0x0000001d,
    0x0000000e, 0x00000000, 0x00050051, 0x00000006, 0x0000001e, 0x0000000e,
    0x00000001, 0x00050051, 0x00000006, 0x0000001f, 0x0000000e, 0x00000002,
    0x00070050, 0x00000007, 0x00000020, 0x0000001d, 0x0000001e, 0x0000001f,
    0x0000001c, 0x0003003e, 0x00000009, 0x00000020, 0x000100fd, 0x00010038
};

struct Vertex {
    std::array<float, 3> pos;
    std::array<float, 4> color;

    static vk::VertexInputBindingDescription bindingDescription() {
        return vk::VertexInputBindingDescription(0, sizeof(Vertex), vk::VertexInputRate::eVertex);
    }

    static std::array<vk::VertexInputAttributeDescription, 2> attributeDescriptions() {
        return {
            vk::VertexInputAttributeDescription(0, 0, vk::Format::eR32G32B32Sfloat, offsetof(Vertex, pos)),
            vk::VertexInputAttributeDescription(1, 0, vk::Format::eR32G32B32A32Sfloat, offsetof(Vertex, color))
        };
    }
};

void appendWireframeLoop(std::vector<Vertex>& out,
                         const std::vector<std::array<float, 2>>& points,
                         float z,
                         const std::array<float, 4>& color) {
    for (std::size_t i = 0; i < points.size(); ++i) {
        const auto& a = points[i];
        const auto& b = points[(i + 1) % points.size()];
        out.push_back({{a[0], a[1], z}, color});
        out.push_back({{b[0], b[1], z}, color});
    }
}

struct SceneGeometry {
    std::vector<Vertex> vertices;
    uint32_t letterEOffset = 0;
    uint32_t letterECount = 0;
    uint32_t triangleOffset = 0;
    uint32_t triangleCount = 0;
};

SceneGeometry buildSceneGeometry() {
    SceneGeometry scene;

    // 2.2: Contorno da letra "E" em estilo wireframe (sem area/preenchimento),
    // posicionado ao lado direito e parcialmente atras (z = 0.7) do triangulo.
    constexpr float zLetter = 0.7f;
    constexpr std::array<float, 4> kColorE = {1.0f, 0.85f, 0.15f, 1.0f};
    const std::vector<std::array<float, 2>> letterEOutline = {
        {-0.18f, -0.45f},
        { 0.48f, -0.45f},
        { 0.48f, -0.31f},
        {-0.04f, -0.31f},
        {-0.04f, -0.07f},
        { 0.36f, -0.07f},
        { 0.36f,  0.07f},
        {-0.04f,  0.07f},
        {-0.04f,  0.31f},
        { 0.48f,  0.31f},
        { 0.48f,  0.45f},
        {-0.18f,  0.45f}
    };

    scene.letterEOffset = static_cast<uint32_t>(scene.vertices.size());
    appendWireframeLoop(scene.vertices, letterEOutline, zLetter, kColorE);
    scene.letterECount = static_cast<uint32_t>(scene.vertices.size()) - scene.letterEOffset;

    // 2.1 e 2.3: Triangulo preenchido na frente (z = 0.2), com alpha controlado via push constant
    // (padrao 0.95 = 95% opaco, ou ajustavel via --alpha e teclas 1/2/3/Up/Down).
    constexpr float zTriangle = 0.2f;

    scene.triangleOffset = static_cast<uint32_t>(scene.vertices.size());
    scene.vertices.push_back({{-0.20f, -0.58f, zTriangle}, {1.00f, 0.22f, 0.25f, 1.0f}});
    scene.vertices.push_back({{ 0.34f,  0.58f, zTriangle}, {0.15f, 0.55f, 1.00f, 1.0f}});
    scene.vertices.push_back({{-0.74f,  0.58f, zTriangle}, {0.18f, 0.90f, 0.42f, 1.0f}});
    scene.triangleCount = static_cast<uint32_t>(scene.vertices.size()) - scene.triangleOffset;

    return scene;
}

struct X11Window {
    Display* display = nullptr;
    Window window = 0;
    Atom wmDeleteMessage = 0;
    uint32_t width = kWindowWidth;
    uint32_t height = kWindowHeight;
    bool shouldClose = false;
    bool resized = false;

    X11Window(uint32_t w, uint32_t h, const char* title) : width(w), height(h) {
        display = XOpenDisplay(nullptr);
        if (!display) {
            throw std::runtime_error(
                "Falha ao abrir conexao com servidor X11 (verifique DISPLAY / XWayland).");
        }

        const int screen = DefaultScreen(display);
        const Window root = RootWindow(display, screen);

        window = XCreateSimpleWindow(
            display, root, 100, 100, width, height, 1,
            BlackPixel(display, screen), WhitePixel(display, screen));

        XStoreName(display, window, title);
        XSelectInput(display, window, ExposureMask | KeyPressMask | StructureNotifyMask);

        wmDeleteMessage = XInternAtom(display, "WM_DELETE_WINDOW", False);
        XSetWMProtocols(display, window, &wmDeleteMessage, 1);

        XMapWindow(display, window);
        XFlush(display);
    }

    ~X11Window() {
        if (display) {
            if (window) {
                XDestroyWindow(display, window);
            }
            XCloseDisplay(display);
        }
    }

    X11Window(const X11Window&) = delete;
    X11Window& operator=(const X11Window&) = delete;

    void setTitle(const std::string& title) {
        XStoreName(display, window, title.c_str());
        XFlush(display);
    }

    void pollEvents(float& triangleAlpha) {
        while (XPending(display) > 0) {
            XEvent event{};
            XNextEvent(display, &event);
            switch (event.type) {
                case ClientMessage:
                    if (static_cast<Atom>(event.xclient.data.l[0]) == wmDeleteMessage) {
                        shouldClose = true;
                    }
                    break;
                case ConfigureNotify: {
                    const uint32_t newW = static_cast<uint32_t>(event.xconfigure.width);
                    const uint32_t newH = static_cast<uint32_t>(event.xconfigure.height);
                    if (newW != width || newH != height) {
                        width = newW;
                        height = newH;
                        resized = true;
                    }
                    break;
                }
                case KeyPress: {
                    const KeySym key = XLookupKeysym(&event.xkey, 0);
                    if (key == XK_Escape || key == XK_q) {
                        shouldClose = true;
                    } else if (key == XK_1 || key == XK_t) {
                        triangleAlpha = 0.25f;
                    } else if (key == XK_2 || key == XK_m) {
                        triangleAlpha = 0.55f;
                    } else if (key == XK_3 || key == XK_o) {
                        triangleAlpha = 0.95f;
                    } else if (key == XK_Up || key == XK_plus || key == XK_equal) {
                        triangleAlpha = std::clamp(triangleAlpha + 0.05f, 0.0f, 1.0f);
                    } else if (key == XK_Down || key == XK_minus) {
                        triangleAlpha = std::clamp(triangleAlpha - 0.05f, 0.0f, 1.0f);
                    }
                    break;
                }
                default:
                    break;
            }
        }
    }
};

struct QueueFamilyIndices {
    std::optional<uint32_t> graphicsFamily;
    std::optional<uint32_t> presentFamily;

    bool isComplete() const {
        return graphicsFamily.has_value() && presentFamily.has_value();
    }
};

int deviceTypePriority(vk::PhysicalDeviceType type) {
    switch (type) {
        case vk::PhysicalDeviceType::eDiscreteGpu:   return 4;
        case vk::PhysicalDeviceType::eIntegratedGpu: return 3;
        case vk::PhysicalDeviceType::eVirtualGpu:    return 2;
        case vk::PhysicalDeviceType::eCpu:           return 1;
        default:                                     return 0;
    }
}

bool hasInstanceExtension(const char* name) {
    for (const auto& ext : vk::enumerateInstanceExtensionProperties()) {
        if (std::strcmp(ext.extensionName.data(), name) == 0) {
            return true;
        }
    }
    return false;
}

bool hasDeviceExtension(vk::PhysicalDevice device, const char* name) {
    for (const auto& ext : device.enumerateDeviceExtensionProperties()) {
        if (std::strcmp(ext.extensionName.data(), name) == 0) {
            return true;
        }
    }
    return false;
}

QueueFamilyIndices findQueueFamilies(vk::PhysicalDevice device, vk::SurfaceKHR surface) {
    QueueFamilyIndices indices;
    const auto families = device.getQueueFamilyProperties();
    for (uint32_t i = 0; i < static_cast<uint32_t>(families.size()); ++i) {
        if (families[i].queueFlags & vk::QueueFlagBits::eGraphics) {
            indices.graphicsFamily = i;
        }
        if (device.getSurfaceSupportKHR(i, surface)) {
            indices.presentFamily = i;
        }
        if (indices.isComplete()) {
            break;
        }
    }
    return indices;
}

struct SelectedDevice {
    vk::PhysicalDevice physicalDevice;
    QueueFamilyIndices queues;
};

SelectedDevice pickPhysicalDevice(vk::Instance instance, vk::SurfaceKHR surface) {
    const auto devices = instance.enumeratePhysicalDevices();
    if (devices.empty()) {
        throw std::runtime_error("Nenhuma GPU com suporte a Vulkan encontrada.");
    }

    std::optional<SelectedDevice> best;
    int bestScore = -1;

    for (const auto& phys : devices) {
        if (!hasDeviceExtension(phys, VK_KHR_SWAPCHAIN_EXTENSION_NAME)) {
            continue;
        }
        const QueueFamilyIndices queues = findQueueFamilies(phys, surface);
        if (!queues.isComplete()) {
            continue;
        }
        const auto formats = phys.getSurfaceFormatsKHR(surface);
        const auto presentModes = phys.getSurfacePresentModesKHR(surface);
        if (formats.empty() || presentModes.empty()) {
            continue;
        }
        const int score = deviceTypePriority(phys.getProperties().deviceType);
        if (score > bestScore) {
            bestScore = score;
            best = SelectedDevice{phys, queues};
        }
    }

    if (!best.has_value()) {
        throw std::runtime_error("Nenhuma GPU compativel com swapchain e apresentacao X11 encontrada.");
    }
    return *best;
}

uint32_t findMemoryType(vk::PhysicalDevice physicalDevice,
                        uint32_t typeFilter,
                        vk::MemoryPropertyFlags properties) {
    const auto memProps = physicalDevice.getMemoryProperties();
    for (uint32_t i = 0; i < memProps.memoryTypeCount; ++i) {
        const bool typeMatches = (typeFilter & (1u << i)) != 0;
        const bool propsMatch = (memProps.memoryTypes[i].propertyFlags & properties) == properties;
        if (typeMatches && propsMatch) {
            return i;
        }
    }
    throw std::runtime_error("Tipo de memoria Vulkan compativel nao encontrado.");
}

vk::Format findDepthFormat(vk::PhysicalDevice physicalDevice) {
    const std::array<vk::Format, 3> candidates = {
        vk::Format::eD32Sfloat,
        vk::Format::eD32SfloatS8Uint,
        vk::Format::eD24UnormS8Uint
    };
    for (vk::Format format : candidates) {
        const auto props = physicalDevice.getFormatProperties(format);
        if (props.optimalTilingFeatures & vk::FormatFeatureFlagBits::eDepthStencilAttachment) {
            return format;
        }
    }
    throw std::runtime_error("Formato de depth buffer compativel nao encontrado.");
}

vk::SurfaceFormatKHR chooseSurfaceFormat(const std::vector<vk::SurfaceFormatKHR>& formats) {
    for (const auto& fmt : formats) {
        if (fmt.format == vk::Format::eB8G8R8A8Srgb &&
            fmt.colorSpace == vk::ColorSpaceKHR::eSrgbNonlinear) {
            return fmt;
        }
    }
    return formats.front();
}

vk::PresentModeKHR choosePresentMode(const std::vector<vk::PresentModeKHR>& modes) {
    for (const auto& mode : modes) {
        if (mode == vk::PresentModeKHR::eMailbox) {
            return mode;
        }
    }
    return vk::PresentModeKHR::eFifo;
}

vk::Extent2D chooseExtent(const vk::SurfaceCapabilitiesKHR& caps, uint32_t winW, uint32_t winH) {
    if (caps.currentExtent.width != std::numeric_limits<uint32_t>::max()) {
        return caps.currentExtent;
    }
    vk::Extent2D extent{winW, winH};
    extent.width = std::clamp(extent.width, caps.minImageExtent.width, caps.maxImageExtent.width);
    extent.height = std::clamp(extent.height, caps.minImageExtent.height, caps.maxImageExtent.height);
    return extent;
}

struct SwapchainResources {
    vk::UniqueSwapchainKHR swapchain;
    vk::Format imageFormat{};
    vk::Extent2D extent{};
    std::vector<vk::Image> images;
    std::vector<vk::UniqueImageView> imageViews;

    vk::UniqueImage depthImage;
    vk::UniqueDeviceMemory depthMemory;
    vk::UniqueImageView depthImageView;

    std::vector<vk::UniqueFramebuffer> framebuffers;
    std::vector<vk::UniqueSemaphore> renderFinishedSemaphores;
};

SwapchainResources createSwapchainResources(vk::PhysicalDevice physDevice,
                                            vk::Device device,
                                            vk::SurfaceKHR surface,
                                            vk::RenderPass renderPass,
                                            vk::Format depthFormat,
                                            const QueueFamilyIndices& queues,
                                            uint32_t winW,
                                            uint32_t winH) {
    SwapchainResources res;
    const auto caps = physDevice.getSurfaceCapabilitiesKHR(surface);
    const auto surfaceFormat = chooseSurfaceFormat(physDevice.getSurfaceFormatsKHR(surface));
    const auto presentMode = choosePresentMode(physDevice.getSurfacePresentModesKHR(surface));
    res.extent = chooseExtent(caps, winW, winH);
    res.imageFormat = surfaceFormat.format;

    uint32_t imageCount = caps.minImageCount + 1;
    if (caps.maxImageCount > 0 && imageCount > caps.maxImageCount) {
        imageCount = caps.maxImageCount;
    }

    const std::array<uint32_t, 2> queueIndices = {
        *queues.graphicsFamily,
        *queues.presentFamily
    };
    const bool separateQueues = (*queues.graphicsFamily != *queues.presentFamily);

    vk::SwapchainCreateInfoKHR swapInfo(
        {},
        surface,
        imageCount,
        surfaceFormat.format,
        surfaceFormat.colorSpace,
        res.extent,
        1,
        vk::ImageUsageFlagBits::eColorAttachment,
        separateQueues ? vk::SharingMode::eConcurrent : vk::SharingMode::eExclusive,
        separateQueues ? 2u : 0u,
        separateQueues ? queueIndices.data() : nullptr,
        caps.currentTransform,
        vk::CompositeAlphaFlagBitsKHR::eOpaque,
        presentMode,
        VK_TRUE,
        nullptr
    );

    res.swapchain = device.createSwapchainKHRUnique(swapInfo);
    res.images = device.getSwapchainImagesKHR(*res.swapchain);

    res.imageViews.reserve(res.images.size());
    for (vk::Image img : res.images) {
        vk::ImageViewCreateInfo viewInfo(
            {},
            img,
            vk::ImageViewType::e2D,
            res.imageFormat,
            {},
            vk::ImageSubresourceRange(vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1)
        );
        res.imageViews.push_back(device.createImageViewUnique(viewInfo));
    }

    // Depth image para provar a ordem em profundidade (E em z = 0.7 atras do triangulo em z = 0.2)
    vk::ImageCreateInfo depthImgInfo(
        {},
        vk::ImageType::e2D,
        depthFormat,
        vk::Extent3D(res.extent.width, res.extent.height, 1),
        1,
        1,
        vk::SampleCountFlagBits::e1,
        vk::ImageTiling::eOptimal,
        vk::ImageUsageFlagBits::eDepthStencilAttachment,
        vk::SharingMode::eExclusive
    );
    res.depthImage = device.createImageUnique(depthImgInfo);

    const auto memReqs = device.getImageMemoryRequirements(*res.depthImage);
    const uint32_t memType = findMemoryType(
        physDevice, memReqs.memoryTypeBits, vk::MemoryPropertyFlagBits::eDeviceLocal);
    res.depthMemory = device.allocateMemoryUnique(vk::MemoryAllocateInfo(memReqs.size, memType));
    device.bindImageMemory(*res.depthImage, *res.depthMemory, 0);

    vk::ImageViewCreateInfo depthViewInfo(
        {},
        *res.depthImage,
        vk::ImageViewType::e2D,
        depthFormat,
        {},
        vk::ImageSubresourceRange(vk::ImageAspectFlagBits::eDepth, 0, 1, 0, 1)
    );
    res.depthImageView = device.createImageViewUnique(depthViewInfo);

    res.framebuffers.reserve(res.imageViews.size());
    res.renderFinishedSemaphores.reserve(res.imageViews.size());
    for (const auto& colorView : res.imageViews) {
        const std::array<vk::ImageView, 2> attachments = {*colorView, *res.depthImageView};
        vk::FramebufferCreateInfo fbInfo(
            {},
            renderPass,
            static_cast<uint32_t>(attachments.size()),
            attachments.data(),
            res.extent.width,
            res.extent.height,
            1
        );
        res.framebuffers.push_back(device.createFramebufferUnique(fbInfo));
        res.renderFinishedSemaphores.push_back(device.createSemaphoreUnique({}));
    }

    return res;
}

vk::UniqueRenderPass createRenderPass(vk::Device device,
                                      vk::Format colorFormat,
                                      vk::Format depthFormat) {
    const vk::AttachmentDescription colorAttachment(
        {},
        colorFormat,
        vk::SampleCountFlagBits::e1,
        vk::AttachmentLoadOp::eClear,
        vk::AttachmentStoreOp::eStore,
        vk::AttachmentLoadOp::eDontCare,
        vk::AttachmentStoreOp::eDontCare,
        vk::ImageLayout::eUndefined,
        vk::ImageLayout::ePresentSrcKHR
    );

    const vk::AttachmentDescription depthAttachment(
        {},
        depthFormat,
        vk::SampleCountFlagBits::e1,
        vk::AttachmentLoadOp::eClear,
        vk::AttachmentStoreOp::eDontCare,
        vk::AttachmentLoadOp::eDontCare,
        vk::AttachmentStoreOp::eDontCare,
        vk::ImageLayout::eUndefined,
        vk::ImageLayout::eDepthStencilAttachmentOptimal
    );

    const std::array<vk::AttachmentDescription, 2> attachments = {colorAttachment, depthAttachment};

    const vk::AttachmentReference colorRef(0, vk::ImageLayout::eColorAttachmentOptimal);
    const vk::AttachmentReference depthRef(1, vk::ImageLayout::eDepthStencilAttachmentOptimal);

    const vk::SubpassDescription subpass(
        {},
        vk::PipelineBindPoint::eGraphics,
        0, nullptr,
        1, &colorRef,
        nullptr,
        &depthRef
    );

    const vk::SubpassDependency dependency(
        VK_SUBPASS_EXTERNAL,
        0,
        vk::PipelineStageFlagBits::eColorAttachmentOutput | vk::PipelineStageFlagBits::eEarlyFragmentTests,
        vk::PipelineStageFlagBits::eColorAttachmentOutput | vk::PipelineStageFlagBits::eEarlyFragmentTests,
        {},
        vk::AccessFlagBits::eColorAttachmentWrite | vk::AccessFlagBits::eDepthStencilAttachmentWrite
    );

    const vk::RenderPassCreateInfo rpInfo(
        {},
        static_cast<uint32_t>(attachments.size()),
        attachments.data(),
        1, &subpass,
        1, &dependency
    );

    return device.createRenderPassUnique(rpInfo);
}

vk::UniquePipeline createGraphicsPipeline(vk::Device device,
                                          vk::PipelineLayout layout,
                                          vk::RenderPass renderPass,
                                          vk::ShaderModule vertModule,
                                          vk::ShaderModule fragModule,
                                          vk::PrimitiveTopology topology,
                                          float lineWidth,
                                          bool enableTransparency) {
    const std::array<vk::PipelineShaderStageCreateInfo, 2> stages = {
        vk::PipelineShaderStageCreateInfo({}, vk::ShaderStageFlagBits::eVertex, vertModule, "main"),
        vk::PipelineShaderStageCreateInfo({}, vk::ShaderStageFlagBits::eFragment, fragModule, "main")
    };

    const auto bindingDesc = Vertex::bindingDescription();
    const auto attrDescs = Vertex::attributeDescriptions();
    const vk::PipelineVertexInputStateCreateInfo vertexInput(
        {},
        1, &bindingDesc,
        static_cast<uint32_t>(attrDescs.size()), attrDescs.data()
    );

    const vk::PipelineInputAssemblyStateCreateInfo inputAssembly(
        {}, topology, VK_FALSE
    );

    const vk::PipelineViewportStateCreateInfo viewportState({}, 1, nullptr, 1, nullptr);

    const vk::PipelineRasterizationStateCreateInfo rasterizer(
        {},
        VK_FALSE,
        VK_FALSE,
        vk::PolygonMode::eFill,
        vk::CullModeFlagBits::eNone,
        vk::FrontFace::eClockwise,
        VK_FALSE,
        0.0f, 0.0f, 0.0f,
        lineWidth
    );

    const vk::PipelineMultisampleStateCreateInfo multisampling(
        {}, vk::SampleCountFlagBits::e1, VK_FALSE
    );

    // Objetos transparentes testam profundidade (z=0.2 < z=0.7), mas nao escrevem no depth buffer.
    const vk::PipelineDepthStencilStateCreateInfo depthStencil(
        {},
        VK_TRUE,
        enableTransparency ? VK_FALSE : VK_TRUE,
        vk::CompareOp::eLess,
        VK_FALSE,
        VK_FALSE
    );

    vk::PipelineColorBlendAttachmentState colorBlendAttachment{};
    colorBlendAttachment.colorWriteMask =
        vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG |
        vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA;

    if (enableTransparency) {
        colorBlendAttachment.blendEnable = VK_TRUE;
        colorBlendAttachment.srcColorBlendFactor = vk::BlendFactor::eSrcAlpha;
        colorBlendAttachment.dstColorBlendFactor = vk::BlendFactor::eOneMinusSrcAlpha;
        colorBlendAttachment.colorBlendOp = vk::BlendOp::eAdd;
        colorBlendAttachment.srcAlphaBlendFactor = vk::BlendFactor::eOne;
        colorBlendAttachment.dstAlphaBlendFactor = vk::BlendFactor::eZero;
        colorBlendAttachment.alphaBlendOp = vk::BlendOp::eAdd;
    } else {
        colorBlendAttachment.blendEnable = VK_FALSE;
    }

    const vk::PipelineColorBlendStateCreateInfo colorBlending(
        {}, VK_FALSE, vk::LogicOp::eCopy, 1, &colorBlendAttachment
    );

    const std::array<vk::DynamicState, 2> dynamicStates = {
        vk::DynamicState::eViewport,
        vk::DynamicState::eScissor
    };
    const vk::PipelineDynamicStateCreateInfo dynamicState(
        {}, static_cast<uint32_t>(dynamicStates.size()), dynamicStates.data()
    );

    const vk::GraphicsPipelineCreateInfo pipelineInfo(
        {},
        static_cast<uint32_t>(stages.size()), stages.data(),
        &vertexInput,
        &inputAssembly,
        nullptr,
        &viewportState,
        &rasterizer,
        &multisampling,
        &depthStencil,
        &colorBlending,
        &dynamicState,
        layout,
        renderPass,
        0
    );

    auto result = device.createGraphicsPipelineUnique(nullptr, pipelineInfo);
    if (result.result != vk::Result::eSuccess) {
        throw std::runtime_error("Falha ao criar pipeline grafico Vulkan.");
    }
    return std::move(result.value);
}

std::optional<uint64_t> parseMaxFramesArg(int argc, char** argv) {
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::strcmp(argv[i], "--frames") == 0) {
            return std::stoull(argv[i + 1]);
        }
    }
    return std::nullopt;
}

float parseAlphaArg(int argc, char** argv) {
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::strcmp(argv[i], "--alpha") == 0) {
            return std::clamp(std::stof(argv[i + 1]), 0.0f, 1.0f);
        }
    }
    return 0.95f;
}

std::string makeWindowTitle(float triangleAlpha) {
    const int pct = static_cast<int>(triangleAlpha * 100.0f + 0.5f);
    return "Vulkan: Triangulo (" + std::to_string(pct) + "% opaco) + Letra E wireframe";
}

} // namespace

int main(int argc, char** argv) {
    try {
        const std::optional<uint64_t> maxFrames = parseMaxFramesArg(argc, argv);
        float triangleAlpha = parseAlphaArg(argc, argv);
        float lastTitleAlpha = triangleAlpha;

        // 1. Criar janela X11
        X11Window window(kWindowWidth, kWindowHeight, makeWindowTitle(triangleAlpha).c_str());

        // 2. Criar instancia Vulkan com extensoes de superficie X11
        vk::ApplicationInfo appInfo("HelloTriangle", 1, "CG-IPRJ", 1, VK_API_VERSION_1_1);
        std::vector<const char*> instanceExtensions = {
            VK_KHR_SURFACE_EXTENSION_NAME,
            VK_KHR_XLIB_SURFACE_EXTENSION_NAME
        };
        vk::InstanceCreateFlags instanceFlags{};
        if (hasInstanceExtension(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME)) {
            instanceExtensions.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
            instanceFlags |= vk::InstanceCreateFlagBits::eEnumeratePortabilityKHR;
        }

        vk::UniqueInstance instance = vk::createInstanceUnique(vk::InstanceCreateInfo(
            instanceFlags,
            &appInfo,
            0, nullptr,
            static_cast<uint32_t>(instanceExtensions.size()),
            instanceExtensions.data()
        ));

        // 3. Criar superficie Vulkan ligada a janela X11
        vk::UniqueSurfaceKHR surface = instance->createXlibSurfaceKHRUnique(
            vk::XlibSurfaceCreateInfoKHR({}, window.display, window.window));

        // 4. Selecionar GPU e filas de graficos/apresentacao
        const SelectedDevice selected = pickPhysicalDevice(*instance, *surface);
        std::cout << "GPU selecionada: " << selected.physicalDevice.getProperties().deviceName << "\n";

        const std::set<uint32_t> uniqueQueueFamilies = {
            *selected.queues.graphicsFamily,
            *selected.queues.presentFamily
        };
        const float queuePriority = 1.0f;
        std::vector<vk::DeviceQueueCreateInfo> queueCreateInfos;
        for (uint32_t family : uniqueQueueFamilies) {
            queueCreateInfos.emplace_back(vk::DeviceQueueCreateFlags{}, family, 1, &queuePriority);
        }

        const vk::PhysicalDeviceFeatures supportedFeatures = selected.physicalDevice.getFeatures();
        vk::PhysicalDeviceFeatures enabledFeatures{};
        const bool hasWideLines = (supportedFeatures.wideLines == VK_TRUE);
        if (hasWideLines) {
            enabledFeatures.wideLines = VK_TRUE;
        }
        const float wireframeLineWidth = hasWideLines ? 2.5f : 1.0f;

        const std::array<const char*, 1> deviceExtensions = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
        vk::UniqueDevice device = selected.physicalDevice.createDeviceUnique(vk::DeviceCreateInfo(
            {},
            static_cast<uint32_t>(queueCreateInfos.size()), queueCreateInfos.data(),
            0, nullptr,
            static_cast<uint32_t>(deviceExtensions.size()), deviceExtensions.data(),
            &enabledFeatures
        ));

        const vk::Queue graphicsQueue = device->getQueue(*selected.queues.graphicsFamily, 0);
        const vk::Queue presentQueue = device->getQueue(*selected.queues.presentFamily, 0);

        // 5. Configurar formato de superficie, depth, render pass e pipelines
        const vk::Format colorFormat =
            chooseSurfaceFormat(selected.physicalDevice.getSurfaceFormatsKHR(*surface)).format;
        const vk::Format depthFormat = findDepthFormat(selected.physicalDevice);

        vk::UniqueRenderPass renderPass = createRenderPass(*device, colorFormat, depthFormat);

        vk::UniqueShaderModule vertModule = device->createShaderModuleUnique(
            vk::ShaderModuleCreateInfo({}, sizeof(kVertexShaderSpirv), kVertexShaderSpirv));
        vk::UniqueShaderModule fragModule = device->createShaderModuleUnique(
            vk::ShaderModuleCreateInfo({}, sizeof(kFragmentShaderSpirv), kFragmentShaderSpirv));

        const vk::PushConstantRange pushRange(
            vk::ShaderStageFlagBits::eFragment, 0, sizeof(float));
        vk::UniquePipelineLayout pipelineLayout = device->createPipelineLayoutUnique(
            vk::PipelineLayoutCreateInfo({}, 0, nullptr, 1, &pushRange));
        vk::UniquePipeline wireframeLetterPipeline = createGraphicsPipeline(
            *device, *pipelineLayout, *renderPass, *vertModule, *fragModule,
            vk::PrimitiveTopology::eLineList, wireframeLineWidth, false);
        vk::UniquePipeline transparentTrianglePipeline = createGraphicsPipeline(
            *device, *pipelineLayout, *renderPass, *vertModule, *fragModule,
            vk::PrimitiveTopology::eTriangleList, 1.0f, true);

        SwapchainResources swap = createSwapchainResources(
            selected.physicalDevice, *device, *surface, *renderPass, depthFormat,
            selected.queues, window.width, window.height);

        // 6. Criar Vertex Buffer com a letra E (opaca, z=0.7) e o triangulo (transparente, z=0.2)
        const SceneGeometry scene = buildSceneGeometry();
        const vk::DeviceSize bufferSize = scene.vertices.size() * sizeof(Vertex);

        vk::UniqueBuffer vertexBuffer = device->createBufferUnique(vk::BufferCreateInfo(
            {}, bufferSize, vk::BufferUsageFlagBits::eVertexBuffer, vk::SharingMode::eExclusive));
        const auto memReqs = device->getBufferMemoryRequirements(*vertexBuffer);
        const uint32_t memType = findMemoryType(
            selected.physicalDevice,
            memReqs.memoryTypeBits,
            vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
        vk::UniqueDeviceMemory vertexMemory = device->allocateMemoryUnique(
            vk::MemoryAllocateInfo(memReqs.size, memType));
        device->bindBufferMemory(*vertexBuffer, *vertexMemory, 0);

        void* mapped = device->mapMemory(*vertexMemory, 0, bufferSize);
        std::memcpy(mapped, scene.vertices.data(), static_cast<std::size_t>(bufferSize));
        device->unmapMemory(*vertexMemory);

        // 7. Command pool, command buffers e sincronizacao
        vk::UniqueCommandPool commandPool = device->createCommandPoolUnique(vk::CommandPoolCreateInfo(
            vk::CommandPoolCreateFlagBits::eResetCommandBuffer, *selected.queues.graphicsFamily));
        std::vector<vk::UniqueCommandBuffer> commandBuffers = device->allocateCommandBuffersUnique(
            vk::CommandBufferAllocateInfo(*commandPool, vk::CommandBufferLevel::ePrimary, kMaxFramesInFlight));

        std::vector<vk::UniqueSemaphore> imageAvailableSemaphores;
        std::vector<vk::UniqueFence> inFlightFences;
        for (int i = 0; i < kMaxFramesInFlight; ++i) {
            imageAvailableSemaphores.push_back(device->createSemaphoreUnique({}));
            inFlightFences.push_back(device->createFenceUnique(
                vk::FenceCreateInfo(vk::FenceCreateFlagBits::eSignaled)));
        }

        // 8. Loop de renderizacao
        std::size_t currentFrame = 0;
        uint64_t renderedFrames = 0;

        while (!window.shouldClose) {
            window.pollEvents(triangleAlpha);
            if (triangleAlpha != lastTitleAlpha) {
                lastTitleAlpha = triangleAlpha;
                window.setTitle(makeWindowTitle(triangleAlpha));
            }
            if (window.shouldClose) {
                break;
            }
            if (window.width == 0 || window.height == 0) {
                continue;
            }

            if (window.resized) {
                window.resized = false;
                device->waitIdle();
                swap = createSwapchainResources(
                    selected.physicalDevice, *device, *surface, *renderPass, depthFormat,
                    selected.queues, window.width, window.height);
                continue;
            }

            const vk::Fence fence = *inFlightFences[currentFrame];
            if (device->waitForFences(1, &fence, VK_TRUE, std::numeric_limits<uint64_t>::max()) != vk::Result::eSuccess) {
                throw std::runtime_error("Falha ao aguardar fence do frame.");
            }

            uint32_t imageIndex = 0;
            const vk::Result acquireRes = device->acquireNextImageKHR(
                *swap.swapchain,
                std::numeric_limits<uint64_t>::max(),
                *imageAvailableSemaphores[currentFrame],
                nullptr,
                &imageIndex);

            if (acquireRes == vk::Result::eErrorOutOfDateKHR) {
                device->waitIdle();
                swap = createSwapchainResources(
                    selected.physicalDevice, *device, *surface, *renderPass, depthFormat,
                    selected.queues, window.width, window.height);
                continue;
            }
            if (acquireRes != vk::Result::eSuccess && acquireRes != vk::Result::eSuboptimalKHR) {
                throw std::runtime_error("Falha ao adquirir imagem do swapchain.");
            }

            if (device->resetFences(1, &fence) != vk::Result::eSuccess) {
                throw std::runtime_error("Falha ao resetar fence do frame.");
            }

            const vk::CommandBuffer cmd = *commandBuffers[currentFrame];
            cmd.reset({});
            cmd.begin(vk::CommandBufferBeginInfo{});

            const std::array<vk::ClearValue, 2> clearValues = {
                vk::ClearColorValue(std::array<float, 4>{0.08f, 0.10f, 0.16f, 1.0f}),
                vk::ClearDepthStencilValue(1.0f, 0)
            };

            cmd.beginRenderPass(
                vk::RenderPassBeginInfo(
                    *renderPass,
                    *swap.framebuffers[imageIndex],
                    vk::Rect2D({0, 0}, swap.extent),
                    static_cast<uint32_t>(clearValues.size()),
                    clearValues.data()),
                vk::SubpassContents::eInline);

            const vk::Viewport viewport(
                0.0f, 0.0f,
                static_cast<float>(swap.extent.width),
                static_cast<float>(swap.extent.height),
                0.0f, 1.0f);
            const vk::Rect2D scissor({0, 0}, swap.extent);
            cmd.setViewport(0, 1, &viewport);
            cmd.setScissor(0, 1, &scissor);

            const vk::DeviceSize offset = 0;
            const vk::Buffer vb = *vertexBuffer;
            cmd.bindVertexBuffers(0, 1, &vb, &offset);

            // Passo 1: desenhar o contorno wireframe da letra "E" atras (z = 0.7), opaco
            constexpr float kLetterAlpha = 1.0f;
            cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, *wireframeLetterPipeline);
            cmd.pushConstants<float>(*pipelineLayout, vk::ShaderStageFlagBits::eFragment, 0, kLetterAlpha);
            cmd.draw(scene.letterECount, 1, scene.letterEOffset, 0);

            // Passo 2: desenhar o triangulo na frente (z = 0.2) com a opacidade configurada
            cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, *transparentTrianglePipeline);
            cmd.pushConstants<float>(*pipelineLayout, vk::ShaderStageFlagBits::eFragment, 0, triangleAlpha);
            cmd.draw(scene.triangleCount, 1, scene.triangleOffset, 0);

            cmd.endRenderPass();
            cmd.end();

            const vk::PipelineStageFlags waitStage = vk::PipelineStageFlagBits::eColorAttachmentOutput;
            const vk::Semaphore waitSem = *imageAvailableSemaphores[currentFrame];
            const vk::Semaphore signalSem = *swap.renderFinishedSemaphores[imageIndex];

            graphicsQueue.submit(
                vk::SubmitInfo(1, &waitSem, &waitStage, 1, &cmd, 1, &signalSem),
                fence);

            const vk::SwapchainKHR swapchainHandle = *swap.swapchain;
            const vk::Result presentRes = presentQueue.presentKHR(
                vk::PresentInfoKHR(1, &signalSem, 1, &swapchainHandle, &imageIndex));

            if (presentRes == vk::Result::eErrorOutOfDateKHR || presentRes == vk::Result::eSuboptimalKHR) {
                device->waitIdle();
                swap = createSwapchainResources(
                    selected.physicalDevice, *device, *surface, *renderPass, depthFormat,
                    selected.queues, window.width, window.height);
            } else if (presentRes != vk::Result::eSuccess) {
                throw std::runtime_error("Falha ao apresentar frame no swapchain.");
            }

            currentFrame = (currentFrame + 1) % kMaxFramesInFlight;
            ++renderedFrames;
            if (maxFrames.has_value() && renderedFrames >= *maxFrames) {
                break;
            }
        }

        device->waitIdle();
    } catch (const std::exception& err) {
        std::cerr << "Erro: " << err.what() << "\n";
        return 1;
    }

    return 0;
}
