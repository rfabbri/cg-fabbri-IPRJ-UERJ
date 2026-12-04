// hello-triangle.cpp
// Renderiza um triangulo preenchido com 96% de opacidade na tela com a letra "M"
// em estilo wireframe posicionada ao lado e atras desse triangulo usando C++17
// e a API Vulkan 1.4 (Dynamic Rendering + Synchronization2 + Depth Buffer +
// Alpha Blending sobre XCB).
//
// Shaders GLSL equivalentes (compilados com `glslc --target-env=vulkan1.4`):
//
// Vertex Shader:
//   #version 450
//   layout(push_constant) uniform PushConstants {
//       vec2 scale;
//   } pc;
//   layout(location = 0) in vec3 inPos;
//   layout(location = 1) in vec4 inColor;
//   layout(location = 0) out vec4 fragColor;
//   void main() {
//       gl_Position = vec4(inPos.xy * pc.scale, inPos.z, 1.0);
//       fragColor = inColor;
//   }
//
// Fragment Shader:
//   #version 450
//   layout(location = 0) in vec4 fragColor;
//   layout(location = 0) out vec4 outColor;
//   void main() {
//       outColor = fragColor;
//   }

#define VK_USE_PLATFORM_XCB_KHR
#include <vulkan/vulkan.hpp>
#include <xcb/xcb.h>

#include <algorithm>
#include <array>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

constexpr uint32_t kInitialWidth = 960;
constexpr uint32_t kInitialHeight = 720;
constexpr uint32_t kMaxFramesInFlight = 2;

volatile std::sig_atomic_t gShouldQuit = 0;

void handleSignal(int /*signal*/) {
    gShouldQuit = 1;
}

// SPIR-V (Vulkan 1.4 / SPIR-V 1.6) gerado a partir do vertex shader GLSL acima.
const std::vector<uint32_t> kVertexShaderSpirv = {
    0x07230203, 0x00010600, 0x000d000b, 0x0000002b, 0x00000000, 0x00020011,
    0x00000001, 0x0006000b, 0x00000001, 0x4c534c47, 0x6474732e, 0x3035342e,
    0x00000000, 0x0003000e, 0x00000000, 0x00000001, 0x000a000f, 0x00000000,
    0x00000004, 0x6e69616d, 0x00000000, 0x0000000d, 0x00000012, 0x00000018,
    0x00000027, 0x00000029, 0x00030003, 0x00000002, 0x000001c2, 0x000a0004,
    0x475f4c47, 0x4c474f4f, 0x70635f45, 0x74735f70, 0x5f656c79, 0x656e696c,
    0x7269645f, 0x69746365, 0x00006576, 0x00080004, 0x475f4c47, 0x4c474f4f,
    0x6e695f45, 0x64756c63, 0x69645f65, 0x74636572, 0x00657669, 0x00040005,
    0x00000004, 0x6e69616d, 0x00000000, 0x00060005, 0x0000000b, 0x505f6c67,
    0x65567265, 0x78657472, 0x00000000, 0x00060006, 0x0000000b, 0x00000000,
    0x505f6c67, 0x7469736f, 0x006e6f69, 0x00070006, 0x0000000b, 0x00000001,
    0x505f6c67, 0x746e696f, 0x657a6953, 0x00000000, 0x00070006, 0x0000000b,
    0x00000002, 0x435f6c67, 0x4470696c, 0x61747369, 0x0065636e, 0x00070006,
    0x0000000b, 0x00000003, 0x435f6c67, 0x446c6c75, 0x61747369, 0x0065636e,
    0x00030005, 0x0000000d, 0x00000000, 0x00040005, 0x00000012, 0x6f506e69,
    0x00000073, 0x00060005, 0x00000016, 0x68737550, 0x736e6f43, 0x746e6174,
    0x00000073, 0x00050006, 0x00000016, 0x00000000, 0x6c616373, 0x00000065,
    0x00030005, 0x00000018, 0x00006370, 0x00050005, 0x00000027, 0x67617266,
    0x6f6c6f43, 0x00000072, 0x00040005, 0x00000029, 0x6f436e69, 0x00726f6c,
    0x00030047, 0x0000000b, 0x00000002, 0x00050048, 0x0000000b, 0x00000000,
    0x0000000b, 0x00000000, 0x00050048, 0x0000000b, 0x00000001, 0x0000000b,
    0x00000001, 0x00050048, 0x0000000b, 0x00000002, 0x0000000b, 0x00000003,
    0x00050048, 0x0000000b, 0x00000003, 0x0000000b, 0x00000004, 0x00040047,
    0x00000012, 0x0000001e, 0x00000000, 0x00030047, 0x00000016, 0x00000002,
    0x00050048, 0x00000016, 0x00000000, 0x00000023, 0x00000000, 0x00040047,
    0x00000027, 0x0000001e, 0x00000000, 0x00040047, 0x00000029, 0x0000001e,
    0x00000001, 0x00020013, 0x00000002, 0x00030021, 0x00000003, 0x00000002,
    0x00030016, 0x00000006, 0x00000020, 0x00040017, 0x00000007, 0x00000006,
    0x00000004, 0x00040015, 0x00000008, 0x00000020, 0x00000000, 0x0004002b,
    0x00000008, 0x00000009, 0x00000001, 0x0004001c, 0x0000000a, 0x00000006,
    0x00000009, 0x0006001e, 0x0000000b, 0x00000007, 0x00000006, 0x0000000a,
    0x0000000a, 0x00040020, 0x0000000c, 0x00000003, 0x0000000b, 0x0004003b,
    0x0000000c, 0x0000000d, 0x00000003, 0x00040015, 0x0000000e, 0x00000020,
    0x00000001, 0x0004002b, 0x0000000e, 0x0000000f, 0x00000000, 0x00040017,
    0x00000010, 0x00000006, 0x00000003, 0x00040020, 0x00000011, 0x00000001,
    0x00000010, 0x0004003b, 0x00000011, 0x00000012, 0x00000001, 0x00040017,
    0x00000013, 0x00000006, 0x00000002, 0x0003001e, 0x00000016, 0x00000013,
    0x00040020, 0x00000017, 0x00000009, 0x00000016, 0x0004003b, 0x00000017,
    0x00000018, 0x00000009, 0x00040020, 0x00000019, 0x00000009, 0x00000013,
    0x0004002b, 0x00000008, 0x0000001d, 0x00000002, 0x00040020, 0x0000001e,
    0x00000001, 0x00000006, 0x0004002b, 0x00000006, 0x00000021, 0x3f800000,
    0x00040020, 0x00000025, 0x00000003, 0x00000007, 0x0004003b, 0x00000025,
    0x00000027, 0x00000003, 0x00040020, 0x00000028, 0x00000001, 0x00000007,
    0x0004003b, 0x00000028, 0x00000029, 0x00000001, 0x00050036, 0x00000002,
    0x00000004, 0x00000000, 0x00000003, 0x000200f8, 0x00000005, 0x0004003d,
    0x00000010, 0x00000014, 0x00000012, 0x0007004f, 0x00000013, 0x00000015,
    0x00000014, 0x00000014, 0x00000000, 0x00000001, 0x00050041, 0x00000019,
    0x0000001a, 0x00000018, 0x0000000f, 0x0004003d, 0x00000013, 0x0000001b,
    0x0000001a, 0x00050085, 0x00000013, 0x0000001c, 0x00000015, 0x0000001b,
    0x00050041, 0x0000001e, 0x0000001f, 0x00000012, 0x0000001d, 0x0004003d,
    0x00000006, 0x00000020, 0x0000001f, 0x00050051, 0x00000006, 0x00000022,
    0x0000001c, 0x00000000, 0x00050051, 0x00000006, 0x00000023, 0x0000001c,
    0x00000001, 0x00070050, 0x00000007, 0x00000024, 0x00000022, 0x00000023,
    0x00000020, 0x00000021, 0x00050041, 0x00000025, 0x00000026, 0x0000000d,
    0x0000000f, 0x0003003e, 0x00000026, 0x00000024, 0x0004003d, 0x00000007,
    0x0000002a, 0x00000029, 0x0003003e, 0x00000027, 0x0000002a, 0x000100fd,
    0x00010038
};

// SPIR-V (Vulkan 1.4 / SPIR-V 1.6) gerado a partir do fragment shader GLSL acima.
const std::vector<uint32_t> kFragmentShaderSpirv = {
    0x07230203, 0x00010600, 0x000d000b, 0x0000000d, 0x00000000, 0x00020011,
    0x00000001, 0x0006000b, 0x00000001, 0x4c534c47, 0x6474732e, 0x3035342e,
    0x00000000, 0x0003000e, 0x00000000, 0x00000001, 0x0007000f, 0x00000004,
    0x00000004, 0x6e69616d, 0x00000000, 0x00000009, 0x0000000b, 0x00030010,
    0x00000004, 0x00000007, 0x00030003, 0x00000002, 0x000001c2, 0x000a0004,
    0x475f4c47, 0x4c474f4f, 0x70635f45, 0x74735f70, 0x5f656c79, 0x656e696c,
    0x7269645f, 0x69746365, 0x00006576, 0x00080004, 0x475f4c47, 0x4c474f4f,
    0x6e695f45, 0x64756c63, 0x69645f65, 0x74636572, 0x00657669, 0x00040005,
    0x00000004, 0x6e69616d, 0x00000000, 0x00050005, 0x00000009, 0x4374756f,
    0x726f6c6f, 0x00000000, 0x00050005, 0x0000000b, 0x67617266, 0x6f6c6f43,
    0x00000072, 0x00040047, 0x00000009, 0x0000001e, 0x00000000, 0x00040047,
    0x0000000b, 0x0000001e, 0x00000000, 0x00020013, 0x00000002, 0x00030021,
    0x00000003, 0x00000002, 0x00030016, 0x00000006, 0x00000020, 0x00040017,
    0x00000007, 0x00000006, 0x00000004, 0x00040020, 0x00000008, 0x00000003,
    0x00000007, 0x0004003b, 0x00000008, 0x00000009, 0x00000003, 0x00040020,
    0x0000000a, 0x00000001, 0x00000007, 0x0004003b, 0x0000000a, 0x0000000b,
    0x00000001, 0x00050036, 0x00000002, 0x00000004, 0x00000000, 0x00000003,
    0x000200f8, 0x00000005, 0x0004003d, 0x00000007, 0x0000000c, 0x0000000b,
    0x0003003e, 0x00000009, 0x0000000c, 0x000100fd, 0x00010038
};

struct Vertex {
    float pos[3];
    float color[4];
};

struct PushConstants {
    float scale[2];
};

struct SceneGeometry {
    std::vector<Vertex> vertices;
    uint32_t mVertexCount = 0;
    uint32_t triVertexCount = 0;
};

struct QueueFamilyIndices {
    std::optional<uint32_t> graphics;
    std::optional<uint32_t> present;

    bool isComplete() const {
        return graphics.has_value() && present.has_value();
    }
};

// Constroi os segmentos de linha (wireframe) da letra "M" ao lado e atras
// (z = 0.75) e o triangulo preenchido principal a frente (z = 0.25).
SceneGeometry buildSceneGeometry() {
    SceneGeometry scene;

    constexpr float kDepthM = 0.75f;
    constexpr float kCenterX = 0.31f;
    constexpr float kCenterY = 0.19f;
    constexpr float kWidth = 0.82f;
    constexpr float kHeight = 0.82f;
    constexpr std::array<float, 4> kColorMTop = {1.00f, 0.88f, 0.18f, 1.00f};
    constexpr std::array<float, 4> kColorMBot = {0.96f, 0.56f, 0.04f, 1.00f};

    auto makeMVertex = [&](const std::array<float, 2>& uv) {
        const float t = uv[1] + 0.5f;
        return Vertex{
            {kCenterX + uv[0] * kWidth, kCenterY + uv[1] * kHeight, kDepthM},
            {
                kColorMTop[0] + (kColorMBot[0] - kColorMTop[0]) * t,
                kColorMTop[1] + (kColorMBot[1] - kColorMTop[1]) * t,
                kColorMTop[2] + (kColorMBot[2] - kColorMTop[2]) * t,
                1.0f
            }
        };
    };

    // Contorno fechado da letra "M" em [-0.5, +0.5]^2 (sem diagonais internas).
    constexpr float kJoinV = -0.50f + 0.74f * (0.16f / 0.44f);
    const std::array<std::array<float, 2>, 13> mContour = {{
        {-0.50f,  0.50f},
        {-0.50f, -0.50f},
        {-0.34f, -0.50f},
        { 0.00f, -0.02f},
        { 0.34f, -0.50f},
        { 0.50f, -0.50f},
        { 0.50f,  0.50f},
        { 0.34f,  0.50f},
        { 0.34f,  kJoinV},
        { 0.06f,  0.24f},
        {-0.06f,  0.24f},
        {-0.34f,  kJoinV},
        {-0.34f,  0.50f}
    }};

    for (size_t i = 0; i < mContour.size(); ++i) {
        const size_t next = (i + 1) % mContour.size();
        scene.vertices.push_back(makeMVertex(mContour[i]));
        scene.vertices.push_back(makeMVertex(mContour[next]));
    }

    scene.mVertexCount = static_cast<uint32_t>(scene.vertices.size());

    // Triangulo preenchido com 96% de opacidade a frente da letra "M" (z = 0.25 < 0.75).
    constexpr float kDepthTri = 0.25f;
    constexpr float kAlphaTri = 0.96f;
    const std::array<Vertex, 3> triVerts = {{
        {{-0.20f, -0.62f, kDepthTri}, {0.95f, 0.22f, 0.26f, kAlphaTri}},
        {{-0.82f,  0.56f, kDepthTri}, {0.18f, 0.90f, 0.38f, kAlphaTri}},
        {{ 0.42f,  0.56f, kDepthTri}, {0.22f, 0.48f, 1.00f, kAlphaTri}}
    }};

    scene.vertices.insert(scene.vertices.end(), triVerts.begin(), triVerts.end());

    scene.triVertexCount = static_cast<uint32_t>(scene.vertices.size()) - scene.mVertexCount;
    return scene;
}

class XcbWindow {
public:
    XcbWindow(uint32_t width, uint32_t height, const char* title)
        : width_(width), height_(height) {
        int screenIdx = 0;
        connection_ = xcb_connect(nullptr, &screenIdx);
        if (!connection_ || xcb_connection_has_error(connection_)) {
            throw std::runtime_error("Falha ao conectar ao servidor X11/XCB (verifique DISPLAY).");
        }

        const xcb_setup_t* setup = xcb_get_setup(connection_);
        xcb_screen_iterator_t iter = xcb_setup_roots_iterator(setup);
        for (int i = 0; i < screenIdx; ++i) {
            xcb_screen_next(&iter);
        }
        xcb_screen_t* screen = iter.data;

        window_ = xcb_generate_id(connection_);
        const uint32_t valueMask = XCB_CW_BACK_PIXEL | XCB_CW_EVENT_MASK;
        const uint32_t valueList[] = {
            screen->black_pixel,
            XCB_EVENT_MASK_EXPOSURE | XCB_EVENT_MASK_STRUCTURE_NOTIFY | XCB_EVENT_MASK_KEY_PRESS
        };

        xcb_create_window(
            connection_,
            XCB_COPY_FROM_PARENT,
            window_,
            screen->root,
            0, 0,
            static_cast<uint16_t>(width_),
            static_cast<uint16_t>(height_),
            0,
            XCB_WINDOW_CLASS_INPUT_OUTPUT,
            screen->root_visual,
            valueMask,
            valueList
        );

        xcb_change_property(
            connection_,
            XCB_PROP_MODE_REPLACE,
            window_,
            XCB_ATOM_WM_NAME,
            XCB_ATOM_STRING,
            8,
            static_cast<uint32_t>(std::strlen(title)),
            title
        );

        wmProtocolsAtom_ = internAtom("WM_PROTOCOLS");
        wmDeleteWindowAtom_ = internAtom("WM_DELETE_WINDOW");
        if (wmProtocolsAtom_ != XCB_ATOM_NONE && wmDeleteWindowAtom_ != XCB_ATOM_NONE) {
            xcb_change_property(
                connection_,
                XCB_PROP_MODE_REPLACE,
                window_,
                wmProtocolsAtom_,
                XCB_ATOM_ATOM,
                32,
                1,
                &wmDeleteWindowAtom_
            );
        }

        xcb_map_window(connection_, window_);
        xcb_flush(connection_);
    }

    ~XcbWindow() {
        if (connection_) {
            if (window_ != 0) {
                xcb_destroy_window(connection_, window_);
            }
            xcb_flush(connection_);
            xcb_disconnect(connection_);
        }
    }

    XcbWindow(const XcbWindow&) = delete;
    XcbWindow& operator=(const XcbWindow&) = delete;

    void pollEvents() {
        while (xcb_generic_event_t* event = xcb_poll_for_event(connection_)) {
            const uint8_t type = event->response_type & ~0x80;
            switch (type) {
                case XCB_CLIENT_MESSAGE: {
                    auto* cm = reinterpret_cast<xcb_client_message_event_t*>(event);
                    if (cm->data.data32[0] == wmDeleteWindowAtom_) {
                        shouldClose_ = true;
                    }
                    break;
                }
                case XCB_CONFIGURE_NOTIFY: {
                    auto* cfg = reinterpret_cast<xcb_configure_notify_event_t*>(event);
                    if (cfg->width != width_ || cfg->height != height_) {
                        width_ = cfg->width;
                        height_ = cfg->height;
                        resized_ = true;
                    }
                    break;
                }
                case XCB_KEY_PRESS: {
                    auto* kp = reinterpret_cast<xcb_key_press_event_t*>(event);
                    // Keycode 9 corresponde a tecla Escape no X11/evdev padrao.
                    if (kp->detail == 9) {
                        shouldClose_ = true;
                    }
                    break;
                }
                default:
                    break;
            }
            std::free(event);
        }
    }

    xcb_connection_t* connection() const { return connection_; }
    xcb_window_t handle() const { return window_; }
    uint32_t width() const { return width_; }
    uint32_t height() const { return height_; }
    bool shouldClose() const { return shouldClose_ || gShouldQuit != 0; }
    bool consumeResized() {
        const bool was = resized_;
        resized_ = false;
        return was;
    }

private:
    xcb_atom_t internAtom(const char* name) const {
        const xcb_intern_atom_cookie_t cookie =
            xcb_intern_atom(connection_, 0, static_cast<uint16_t>(std::strlen(name)), name);
        xcb_intern_atom_reply_t* reply = xcb_intern_atom_reply(connection_, cookie, nullptr);
        if (!reply) {
            return XCB_ATOM_NONE;
        }
        const xcb_atom_t atom = reply->atom;
        std::free(reply);
        return atom;
    }

    xcb_connection_t* connection_ = nullptr;
    xcb_window_t window_ = 0;
    xcb_atom_t wmProtocolsAtom_ = XCB_ATOM_NONE;
    xcb_atom_t wmDeleteWindowAtom_ = XCB_ATOM_NONE;
    uint32_t width_ = 0;
    uint32_t height_ = 0;
    bool shouldClose_ = false;
    bool resized_ = false;
};

class HelloTriangleApp {
public:
    void run() {
        window_ = std::make_unique<XcbWindow>(
            kInitialWidth, kInitialHeight, "Vulkan 1.4 - Hello Triangle & M");
        initVulkan();
        mainLoop();
        cleanup();
    }

private:
    void initVulkan() {
        createInstance();
        createSurface();
        pickPhysicalDevice();
        createLogicalDevice();
        createCommandPoolAndBuffers();
        createSwapchain();
        createDepthResources();
        createSyncObjects();
        createPipelineLayout();
        linePipeline_ = createGraphicsPipeline(false, vk::PrimitiveTopology::eLineList);
        trianglePipeline_ = createGraphicsPipeline(true, vk::PrimitiveTopology::eTriangleList);
        createVertexBuffer();
    }

    void createInstance() {
        const uint32_t loaderVersion = vk::enumerateInstanceVersion();
        if (loaderVersion < vk::ApiVersion14) {
            throw std::runtime_error("O loader Vulkan precisa suportar Vulkan 1.4 ou superior.");
        }

        vk::ApplicationInfo appInfo(
            "HelloTriangle",
            VK_MAKE_VERSION(1, 0, 0),
            "CG-IPRJ",
            VK_MAKE_VERSION(1, 0, 0),
            vk::ApiVersion14
        );

        std::vector<const char*> extensions = {
            VK_KHR_SURFACE_EXTENSION_NAME,
            VK_KHR_XCB_SURFACE_EXTENSION_NAME
        };

        std::vector<const char*> layers;
#ifndef NDEBUG
        const auto availableLayers = vk::enumerateInstanceLayerProperties();
        for (const auto& layer : availableLayers) {
            if (std::strcmp(layer.layerName, "VK_LAYER_KHRONOS_validation") == 0) {
                layers.push_back("VK_LAYER_KHRONOS_validation");
                break;
            }
        }
#endif

        vk::InstanceCreateInfo createInfo(
            {},
            &appInfo,
            static_cast<uint32_t>(layers.size()),
            layers.data(),
            static_cast<uint32_t>(extensions.size()),
            extensions.data()
        );
        instance_ = vk::createInstance(createInfo);
    }

    void createSurface() {
        vk::XcbSurfaceCreateInfoKHR surfaceInfo({}, window_->connection(), window_->handle());
        surface_ = instance_.createXcbSurfaceKHR(surfaceInfo);
    }

    QueueFamilyIndices findQueueFamilies(vk::PhysicalDevice dev) const {
        QueueFamilyIndices indices;
        const auto families = dev.getQueueFamilyProperties();
        for (uint32_t i = 0; i < static_cast<uint32_t>(families.size()); ++i) {
            const bool hasGraphics =
                (families[i].queueFlags & vk::QueueFlagBits::eGraphics) != vk::QueueFlags{};
            const bool hasPresent = dev.getSurfaceSupportKHR(i, surface_) == VK_TRUE;

            if (hasGraphics && hasPresent) {
                indices.graphics = i;
                indices.present = i;
                return indices;
            }
            if (hasGraphics && !indices.graphics) {
                indices.graphics = i;
            }
            if (hasPresent && !indices.present) {
                indices.present = i;
            }
        }
        return indices;
    }

    bool supportsDeviceRequirements(vk::PhysicalDevice dev) const {
        const auto props = dev.getProperties();
        if (props.apiVersion < vk::ApiVersion14) {
            return false;
        }

        const auto exts = dev.enumerateDeviceExtensionProperties();
        const bool hasSwapchain = std::any_of(exts.begin(), exts.end(), [](const vk::ExtensionProperties& e) {
            return std::strcmp(e.extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME) == 0;
        });
        if (!hasSwapchain) {
            return false;
        }

        const auto featuresChain = dev.getFeatures2<
            vk::PhysicalDeviceFeatures2,
            vk::PhysicalDeviceVulkan13Features,
            vk::PhysicalDeviceVulkan14Features>();
        const auto& v13 = featuresChain.get<vk::PhysicalDeviceVulkan13Features>();
        if (!v13.dynamicRendering || !v13.synchronization2) {
            return false;
        }

        if (!findQueueFamilies(dev).isComplete()) {
            return false;
        }

        const auto formats = dev.getSurfaceFormatsKHR(surface_);
        const auto presentModes = dev.getSurfacePresentModesKHR(surface_);
        return !formats.empty() && !presentModes.empty();
    }

    void pickPhysicalDevice() {
        const auto devices = instance_.enumeratePhysicalDevices();
        int bestScore = -1;

        for (const auto& dev : devices) {
            if (!supportsDeviceRequirements(dev)) {
                continue;
            }
            const auto props = dev.getProperties();
            int score = 1;
            if (props.deviceType == vk::PhysicalDeviceType::eDiscreteGpu) {
                score = 1000;
            } else if (props.deviceType == vk::PhysicalDeviceType::eIntegratedGpu) {
                score = 500;
            }
            if (score > bestScore) {
                bestScore = score;
                physicalDevice_ = dev;
            }
        }

        if (!physicalDevice_) {
            throw std::runtime_error("Nenhuma GPU compativel com Vulkan 1.4 e Dynamic Rendering encontrada.");
        }

        queueFamilies_ = findQueueFamilies(physicalDevice_);
        std::cout << "GPU selecionada (Vulkan 1.4): "
                  << physicalDevice_.getProperties().deviceName << "\n";
    }

    void createLogicalDevice() {
        const float queuePriority = 1.0f;
        std::vector<vk::DeviceQueueCreateInfo> queueInfos;
        queueInfos.emplace_back(vk::DeviceQueueCreateFlags{}, *queueFamilies_.graphics, 1, &queuePriority);
        if (*queueFamilies_.present != *queueFamilies_.graphics) {
            queueInfos.emplace_back(vk::DeviceQueueCreateFlags{}, *queueFamilies_.present, 1, &queuePriority);
        }

        const std::array<const char*, 1> deviceExtensions = {
            VK_KHR_SWAPCHAIN_EXTENSION_NAME
        };

        const auto physProps = physicalDevice_.getProperties();
        const auto physFeatures = physicalDevice_.getFeatures();
        const bool supportsWideLines = physFeatures.wideLines == VK_TRUE;
        if (supportsWideLines) {
            lineWidth_ = std::clamp(
                3.0f,
                physProps.limits.lineWidthRange[0],
                physProps.limits.lineWidthRange[1]
            );
        } else {
            lineWidth_ = 1.0f;
        }

        vk::PhysicalDeviceVulkan14Features vulkan14Features;
        vk::PhysicalDeviceVulkan13Features vulkan13Features;
        vulkan13Features.setDynamicRendering(VK_TRUE)
                        .setSynchronization2(VK_TRUE)
                        .setPNext(&vulkan14Features);
        vk::PhysicalDeviceFeatures2 features2;
        features2.features.setWideLines(supportsWideLines ? VK_TRUE : VK_FALSE);
        features2.setPNext(&vulkan13Features);

        vk::DeviceCreateInfo deviceInfo(
            {},
            static_cast<uint32_t>(queueInfos.size()),
            queueInfos.data(),
            0, nullptr,
            static_cast<uint32_t>(deviceExtensions.size()),
            deviceExtensions.data(),
            nullptr,
            &features2
        );

        device_ = physicalDevice_.createDevice(deviceInfo);
        graphicsQueue_ = device_.getQueue(*queueFamilies_.graphics, 0);
        presentQueue_ = device_.getQueue(*queueFamilies_.present, 0);
    }

    void createCommandPoolAndBuffers() {
        vk::CommandPoolCreateInfo poolInfo(
            vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
            *queueFamilies_.graphics
        );
        commandPool_ = device_.createCommandPool(poolInfo);

        vk::CommandBufferAllocateInfo allocInfo(
            commandPool_,
            vk::CommandBufferLevel::ePrimary,
            kMaxFramesInFlight
        );
        commandBuffers_ = device_.allocateCommandBuffers(allocInfo);
    }

    vk::SurfaceFormatKHR chooseSurfaceFormat(const std::vector<vk::SurfaceFormatKHR>& formats) const {
        for (const auto& fmt : formats) {
            if (fmt.format == vk::Format::eB8G8R8A8Srgb &&
                fmt.colorSpace == vk::ColorSpaceKHR::eSrgbNonlinear) {
                return fmt;
            }
        }
        for (const auto& fmt : formats) {
            if (fmt.format == vk::Format::eB8G8R8A8Unorm) {
                return fmt;
            }
        }
        return formats.front();
    }

    vk::PresentModeKHR choosePresentMode(const std::vector<vk::PresentModeKHR>& modes) const {
        for (const auto& mode : modes) {
            if (mode == vk::PresentModeKHR::eMailbox) {
                return mode;
            }
        }
        return vk::PresentModeKHR::eFifo;
    }

    vk::Extent2D chooseSwapExtent(const vk::SurfaceCapabilitiesKHR& caps) const {
        if (caps.currentExtent.width != (std::numeric_limits<uint32_t>::max)()) {
            return caps.currentExtent;
        }
        vk::Extent2D extent{
            std::max<uint32_t>(1u, window_->width()),
            std::max<uint32_t>(1u, window_->height())
        };
        extent.width = std::clamp(extent.width, caps.minImageExtent.width, caps.maxImageExtent.width);
        extent.height = std::clamp(extent.height, caps.minImageExtent.height, caps.maxImageExtent.height);
        return extent;
    }

    void createSwapchain() {
        const auto caps = physicalDevice_.getSurfaceCapabilitiesKHR(surface_);
        const auto formats = physicalDevice_.getSurfaceFormatsKHR(surface_);
        const auto modes = physicalDevice_.getSurfacePresentModesKHR(surface_);

        const vk::SurfaceFormatKHR surfaceFormat = chooseSurfaceFormat(formats);
        const vk::PresentModeKHR presentMode = choosePresentMode(modes);
        swapchainExtent_ = chooseSwapExtent(caps);
        swapchainFormat_ = surfaceFormat.format;

        uint32_t imageCount = caps.minImageCount + 1;
        if (caps.maxImageCount > 0 && imageCount > caps.maxImageCount) {
            imageCount = caps.maxImageCount;
        }

        const std::array<uint32_t, 2> queueFamilyArray = {
            *queueFamilies_.graphics,
            *queueFamilies_.present
        };
        const bool concurrent = (*queueFamilies_.graphics != *queueFamilies_.present);

        vk::SwapchainCreateInfoKHR createInfo(
            {},
            surface_,
            imageCount,
            surfaceFormat.format,
            surfaceFormat.colorSpace,
            swapchainExtent_,
            1,
            vk::ImageUsageFlagBits::eColorAttachment,
            concurrent ? vk::SharingMode::eConcurrent : vk::SharingMode::eExclusive,
            concurrent ? 2u : 0u,
            concurrent ? queueFamilyArray.data() : nullptr,
            caps.currentTransform,
            vk::CompositeAlphaFlagBitsKHR::eOpaque,
            presentMode,
            VK_TRUE
        );

        swapchain_ = device_.createSwapchainKHR(createInfo);
        swapchainImages_ = device_.getSwapchainImagesKHR(swapchain_);

        swapchainImageViews_.reserve(swapchainImages_.size());
        for (const auto& img : swapchainImages_) {
            vk::ImageViewCreateInfo viewInfo(
                {},
                img,
                vk::ImageViewType::e2D,
                swapchainFormat_,
                {},
                vk::ImageSubresourceRange(vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1)
            );
            swapchainImageViews_.push_back(device_.createImageView(viewInfo));
        }
    }

    vk::Format findDepthFormat() const {
        const std::array<vk::Format, 3> candidates = {
            vk::Format::eD32Sfloat,
            vk::Format::eD24UnormS8Uint,
            vk::Format::eD16Unorm
        };
        for (vk::Format fmt : candidates) {
            const auto props = physicalDevice_.getFormatProperties(fmt);
            if ((props.optimalTilingFeatures & vk::FormatFeatureFlagBits::eDepthStencilAttachment) ==
                vk::FormatFeatureFlagBits::eDepthStencilAttachment) {
                return fmt;
            }
        }
        throw std::runtime_error("Nenhum formato de depth buffer suportado encontrado.");
    }

    uint32_t findMemoryType(uint32_t typeFilter, vk::MemoryPropertyFlags requiredFlags) const {
        const auto memProps = physicalDevice_.getMemoryProperties();
        for (uint32_t i = 0; i < memProps.memoryTypeCount; ++i) {
            if ((typeFilter & (1u << i)) != 0 &&
                (memProps.memoryTypes[i].propertyFlags & requiredFlags) == requiredFlags) {
                return i;
            }
        }
        throw std::runtime_error("Tipo de memoria Vulkan compativel nao encontrado.");
    }

    void createDepthResources() {
        depthFormat_ = findDepthFormat();

        vk::ImageCreateInfo imageInfo(
            {},
            vk::ImageType::e2D,
            depthFormat_,
            vk::Extent3D(swapchainExtent_.width, swapchainExtent_.height, 1),
            1, 1,
            vk::SampleCountFlagBits::e1,
            vk::ImageTiling::eOptimal,
            vk::ImageUsageFlagBits::eDepthStencilAttachment,
            vk::SharingMode::eExclusive
        );
        depthImage_ = device_.createImage(imageInfo);

        const auto memReq = device_.getImageMemoryRequirements(depthImage_);
        vk::MemoryAllocateInfo allocInfo(
            memReq.size,
            findMemoryType(memReq.memoryTypeBits, vk::MemoryPropertyFlagBits::eDeviceLocal)
        );
        depthImageMemory_ = device_.allocateMemory(allocInfo);
        device_.bindImageMemory(depthImage_, depthImageMemory_, 0);

        vk::ImageViewCreateInfo viewInfo(
            {},
            depthImage_,
            vk::ImageViewType::e2D,
            depthFormat_,
            {},
            vk::ImageSubresourceRange(vk::ImageAspectFlagBits::eDepth, 0, 1, 0, 1)
        );
        depthImageView_ = device_.createImageView(viewInfo);
    }

    void createSyncObjects() {
        imageAvailableSemaphores_.resize(kMaxFramesInFlight);
        inFlightFences_.resize(kMaxFramesInFlight);
        for (uint32_t i = 0; i < kMaxFramesInFlight; ++i) {
            imageAvailableSemaphores_[i] = device_.createSemaphore({});
            inFlightFences_[i] = device_.createFence(vk::FenceCreateInfo(vk::FenceCreateFlagBits::eSignaled));
        }

        renderFinishedSemaphores_.resize(swapchainImages_.size());
        for (size_t i = 0; i < swapchainImages_.size(); ++i) {
            renderFinishedSemaphores_[i] = device_.createSemaphore({});
        }
    }

    void createPipelineLayout() {
        vk::PushConstantRange pushRange(
            vk::ShaderStageFlagBits::eVertex,
            0,
            sizeof(PushConstants)
        );
        vk::PipelineLayoutCreateInfo layoutInfo({}, 0, nullptr, 1, &pushRange);
        pipelineLayout_ = device_.createPipelineLayout(layoutInfo);
    }

    vk::ShaderModule createShaderModule(const std::vector<uint32_t>& code) const {
        vk::ShaderModuleCreateInfo info({}, code.size() * sizeof(uint32_t), code.data());
        return device_.createShaderModule(info);
    }

    vk::Pipeline createGraphicsPipeline(bool transparent, vk::PrimitiveTopology topology) {
        const vk::ShaderModule vertModule = createShaderModule(kVertexShaderSpirv);
        const vk::ShaderModule fragModule = createShaderModule(kFragmentShaderSpirv);

        const std::array<vk::PipelineShaderStageCreateInfo, 2> stages = {
            vk::PipelineShaderStageCreateInfo({}, vk::ShaderStageFlagBits::eVertex, vertModule, "main"),
            vk::PipelineShaderStageCreateInfo({}, vk::ShaderStageFlagBits::eFragment, fragModule, "main")
        };

        vk::VertexInputBindingDescription binding(0, sizeof(Vertex), vk::VertexInputRate::eVertex);
        const std::array<vk::VertexInputAttributeDescription, 2> attributes = {
            vk::VertexInputAttributeDescription(0, 0, vk::Format::eR32G32B32Sfloat, offsetof(Vertex, pos)),
            vk::VertexInputAttributeDescription(1, 0, vk::Format::eR32G32B32A32Sfloat, offsetof(Vertex, color))
        };

        vk::PipelineVertexInputStateCreateInfo vertexInput(
            {},
            1, &binding,
            static_cast<uint32_t>(attributes.size()), attributes.data()
        );

        vk::PipelineInputAssemblyStateCreateInfo inputAssembly(
            {}, topology, VK_FALSE
        );

        vk::PipelineViewportStateCreateInfo viewportState({}, 1, nullptr, 1, nullptr);

        vk::PipelineRasterizationStateCreateInfo rasterizer(
            {},
            VK_FALSE,
            VK_FALSE,
            vk::PolygonMode::eFill,
            vk::CullModeFlagBits::eNone,
            vk::FrontFace::eCounterClockwise,
            VK_FALSE,
            0.0f, 0.0f, 0.0f,
            lineWidth_
        );

        vk::PipelineMultisampleStateCreateInfo multisampling({}, vk::SampleCountFlagBits::e1);

        vk::PipelineDepthStencilStateCreateInfo depthStencil(
            {},
            VK_TRUE,                                  // depthTestEnable
            transparent ? VK_FALSE : VK_TRUE,         // depthWriteEnable (desligado para transparencia)
            vk::CompareOp::eLess
        );

        vk::PipelineColorBlendAttachmentState colorBlendAttachment;
        colorBlendAttachment.setColorWriteMask(
            vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG |
            vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA
        );
        if (transparent) {
            colorBlendAttachment
                .setBlendEnable(VK_TRUE)
                .setSrcColorBlendFactor(vk::BlendFactor::eSrcAlpha)
                .setDstColorBlendFactor(vk::BlendFactor::eOneMinusSrcAlpha)
                .setColorBlendOp(vk::BlendOp::eAdd)
                .setSrcAlphaBlendFactor(vk::BlendFactor::eOne)
                .setDstAlphaBlendFactor(vk::BlendFactor::eZero)
                .setAlphaBlendOp(vk::BlendOp::eAdd);
        } else {
            colorBlendAttachment.setBlendEnable(VK_FALSE);
        }

        vk::PipelineColorBlendStateCreateInfo colorBlending(
            {}, VK_FALSE, vk::LogicOp::eCopy, 1, &colorBlendAttachment
        );

        const std::array<vk::DynamicState, 2> dynamicStates = {
            vk::DynamicState::eViewport,
            vk::DynamicState::eScissor
        };
        vk::PipelineDynamicStateCreateInfo dynamicState(
            {}, static_cast<uint32_t>(dynamicStates.size()), dynamicStates.data()
        );

        vk::PipelineRenderingCreateInfo renderingInfo(
            0, 1, &swapchainFormat_, depthFormat_, vk::Format::eUndefined
        );

        vk::GraphicsPipelineCreateInfo pipelineInfo(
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
            pipelineLayout_,
            nullptr, 0, nullptr, 0,
            &renderingInfo
        );

        auto result = device_.createGraphicsPipeline(nullptr, pipelineInfo);
        device_.destroyShaderModule(fragModule);
        device_.destroyShaderModule(vertModule);
        return result.value;
    }

    void createVertexBuffer() {
        const SceneGeometry scene = buildSceneGeometry();
        mVertexCount_ = scene.mVertexCount;
        triVertexCount_ = scene.triVertexCount;

        const vk::DeviceSize bufferSize = scene.vertices.size() * sizeof(Vertex);
        vk::BufferCreateInfo bufferInfo(
            {}, bufferSize, vk::BufferUsageFlagBits::eVertexBuffer, vk::SharingMode::eExclusive
        );
        vertexBuffer_ = device_.createBuffer(bufferInfo);

        const auto memReq = device_.getBufferMemoryRequirements(vertexBuffer_);
        vk::MemoryAllocateInfo allocInfo(
            memReq.size,
            findMemoryType(
                memReq.memoryTypeBits,
                vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent
            )
        );
        vertexBufferMemory_ = device_.allocateMemory(allocInfo);
        device_.bindBufferMemory(vertexBuffer_, vertexBufferMemory_, 0);

        void* mapped = device_.mapMemory(vertexBufferMemory_, 0, bufferSize);
        std::memcpy(mapped, scene.vertices.data(), static_cast<size_t>(bufferSize));
        device_.unmapMemory(vertexBufferMemory_);
    }

    void destroySwapchainResources() {
        for (const auto& sem : renderFinishedSemaphores_) {
            device_.destroySemaphore(sem);
        }
        renderFinishedSemaphores_.clear();

        if (depthImageView_) {
            device_.destroyImageView(depthImageView_);
            depthImageView_ = nullptr;
        }
        if (depthImage_) {
            device_.destroyImage(depthImage_);
            depthImage_ = nullptr;
        }
        if (depthImageMemory_) {
            device_.freeMemory(depthImageMemory_);
            depthImageMemory_ = nullptr;
        }

        for (const auto& view : swapchainImageViews_) {
            device_.destroyImageView(view);
        }
        swapchainImageViews_.clear();

        if (swapchain_) {
            device_.destroySwapchainKHR(swapchain_);
            swapchain_ = nullptr;
        }
    }

    void recreateSwapchain() {
        if (window_->width() == 0 || window_->height() == 0) {
            return;
        }
        device_.waitIdle();
        destroySwapchainResources();
        createSwapchain();
        createDepthResources();
        renderFinishedSemaphores_.resize(swapchainImages_.size());
        for (size_t i = 0; i < swapchainImages_.size(); ++i) {
            renderFinishedSemaphores_[i] = device_.createSemaphore({});
        }
    }

    static void transitionImage(vk::CommandBuffer cmd,
                                vk::Image image,
                                vk::ImageAspectFlags aspectMask,
                                vk::PipelineStageFlags2 srcStage,
                                vk::AccessFlags2 srcAccess,
                                vk::PipelineStageFlags2 dstStage,
                                vk::AccessFlags2 dstAccess,
                                vk::ImageLayout oldLayout,
                                vk::ImageLayout newLayout) {
        vk::ImageMemoryBarrier2 barrier(
            srcStage, srcAccess,
            dstStage, dstAccess,
            oldLayout, newLayout,
            VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED,
            image,
            vk::ImageSubresourceRange(aspectMask, 0, 1, 0, 1)
        );
        vk::DependencyInfo dep({}, 0, nullptr, 0, nullptr, 1, &barrier);
        cmd.pipelineBarrier2(dep);
    }

    void recordCommandBuffer(vk::CommandBuffer cmd, uint32_t imageIndex) const {
        cmd.begin(vk::CommandBufferBeginInfo(vk::CommandBufferUsageFlagBits::eOneTimeSubmit));

        transitionImage(
            cmd,
            swapchainImages_[imageIndex],
            vk::ImageAspectFlagBits::eColor,
            vk::PipelineStageFlagBits2::eColorAttachmentOutput,
            vk::AccessFlagBits2::eNone,
            vk::PipelineStageFlagBits2::eColorAttachmentOutput,
            vk::AccessFlagBits2::eColorAttachmentWrite,
            vk::ImageLayout::eUndefined,
            vk::ImageLayout::eColorAttachmentOptimal
        );

        transitionImage(
            cmd,
            depthImage_,
            vk::ImageAspectFlagBits::eDepth,
            vk::PipelineStageFlagBits2::eEarlyFragmentTests | vk::PipelineStageFlagBits2::eLateFragmentTests,
            vk::AccessFlagBits2::eNone,
            vk::PipelineStageFlagBits2::eEarlyFragmentTests | vk::PipelineStageFlagBits2::eLateFragmentTests,
            vk::AccessFlagBits2::eDepthStencilAttachmentRead | vk::AccessFlagBits2::eDepthStencilAttachmentWrite,
            vk::ImageLayout::eUndefined,
            vk::ImageLayout::eDepthAttachmentOptimal
        );

        vk::RenderingAttachmentInfo colorAttachment;
        colorAttachment
            .setImageView(swapchainImageViews_[imageIndex])
            .setImageLayout(vk::ImageLayout::eColorAttachmentOptimal)
            .setLoadOp(vk::AttachmentLoadOp::eClear)
            .setStoreOp(vk::AttachmentStoreOp::eStore)
            .setClearValue(vk::ClearColorValue(0.025f, 0.032f, 0.055f, 1.0f));

        vk::RenderingAttachmentInfo depthAttachment;
        depthAttachment
            .setImageView(depthImageView_)
            .setImageLayout(vk::ImageLayout::eDepthAttachmentOptimal)
            .setLoadOp(vk::AttachmentLoadOp::eClear)
            .setStoreOp(vk::AttachmentStoreOp::eDontCare)
            .setClearValue(vk::ClearDepthStencilValue(1.0f, 0));

        vk::RenderingInfo renderingInfo(
            {},
            vk::Rect2D({0, 0}, swapchainExtent_),
            1,
            0,
            1, &colorAttachment,
            &depthAttachment,
            nullptr
        );

        cmd.beginRendering(renderingInfo);

        vk::Viewport viewport(
            0.0f, 0.0f,
            static_cast<float>(swapchainExtent_.width),
            static_cast<float>(swapchainExtent_.height),
            0.0f, 1.0f
        );
        vk::Rect2D scissor({0, 0}, swapchainExtent_);
        cmd.setViewport(0, 1, &viewport);
        cmd.setScissor(0, 1, &scissor);

        const float w = static_cast<float>(swapchainExtent_.width);
        const float h = static_cast<float>(swapchainExtent_.height);
        const PushConstants pc{
            {std::min(1.0f, h / w), std::min(1.0f, w / h)}
        };
        cmd.pushConstants(
            pipelineLayout_,
            vk::ShaderStageFlagBits::eVertex,
            0,
            sizeof(PushConstants),
            &pc
        );

        const vk::DeviceSize offset = 0;
        cmd.bindVertexBuffers(0, 1, &vertexBuffer_, &offset);

        // 1. Desenha a letra "M" opaca ao lado e atras (z = 0.75)
        cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, linePipeline_);
        cmd.draw(mVertexCount_, 1, 0, 0);

        // 2. Desenha o triangulo a frente (z = 0.25) com 96% de opacidade via alpha blending
        cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, trianglePipeline_);
        cmd.draw(triVertexCount_, 1, mVertexCount_, 0);

        cmd.endRendering();

        transitionImage(
            cmd,
            swapchainImages_[imageIndex],
            vk::ImageAspectFlagBits::eColor,
            vk::PipelineStageFlagBits2::eColorAttachmentOutput,
            vk::AccessFlagBits2::eColorAttachmentWrite,
            vk::PipelineStageFlagBits2::eBottomOfPipe,
            vk::AccessFlagBits2::eNone,
            vk::ImageLayout::eColorAttachmentOptimal,
            vk::ImageLayout::ePresentSrcKHR
        );

        cmd.end();
    }

    void drawFrame() {
        const vk::Fence frameFence = inFlightFences_[currentFrame_];
        (void)device_.waitForFences(1, &frameFence, VK_TRUE, (std::numeric_limits<uint64_t>::max)());

        uint32_t imageIndex = 0;
        const vk::Result acquireRes = device_.acquireNextImageKHR(
            swapchain_,
            (std::numeric_limits<uint64_t>::max)(),
            imageAvailableSemaphores_[currentFrame_],
            nullptr,
            &imageIndex
        );
        if (acquireRes == vk::Result::eErrorOutOfDateKHR) {
            recreateSwapchain();
            return;
        }
        if (acquireRes != vk::Result::eSuccess && acquireRes != vk::Result::eSuboptimalKHR) {
            throw std::runtime_error("Falha ao adquirir imagem da swapchain.");
        }

        (void)device_.resetFences(1, &frameFence);

        const vk::CommandBuffer cmd = commandBuffers_[currentFrame_];
        cmd.reset();
        recordCommandBuffer(cmd, imageIndex);

        vk::SemaphoreSubmitInfo waitSemaphore(
            imageAvailableSemaphores_[currentFrame_],
            0,
            vk::PipelineStageFlagBits2::eColorAttachmentOutput
        );
        vk::CommandBufferSubmitInfo cmdInfo(cmd);
        vk::SemaphoreSubmitInfo signalSemaphore(
            renderFinishedSemaphores_[imageIndex],
            0,
            vk::PipelineStageFlagBits2::eAllCommands
        );

        vk::SubmitInfo2 submitInfo({}, 1, &waitSemaphore, 1, &cmdInfo, 1, &signalSemaphore);
        graphicsQueue_.submit2(submitInfo, frameFence);

        vk::PresentInfoKHR presentInfo(
            1, &renderFinishedSemaphores_[imageIndex],
            1, &swapchain_,
            &imageIndex
        );
        const vk::Result presentRes = presentQueue_.presentKHR(&presentInfo);
        if (presentRes == vk::Result::eErrorOutOfDateKHR ||
            presentRes == vk::Result::eSuboptimalKHR ||
            window_->consumeResized()) {
            recreateSwapchain();
        } else if (presentRes != vk::Result::eSuccess) {
            throw std::runtime_error("Falha ao apresentar imagem na swapchain.");
        }

        currentFrame_ = (currentFrame_ + 1) % kMaxFramesInFlight;
    }

    void mainLoop() {
        while (!window_->shouldClose()) {
            window_->pollEvents();
            if (window_->consumeResized()) {
                recreateSwapchain();
            }
            if (window_->width() > 0 && window_->height() > 0) {
                drawFrame();
            }
        }
        device_.waitIdle();
    }

    void cleanup() {
        if (device_) {
            device_.waitIdle();

            for (size_t i = 0; i < imageAvailableSemaphores_.size(); ++i) {
                device_.destroySemaphore(imageAvailableSemaphores_[i]);
            }
            for (size_t i = 0; i < inFlightFences_.size(); ++i) {
                device_.destroyFence(inFlightFences_[i]);
            }

            destroySwapchainResources();

            if (vertexBuffer_) {
                device_.destroyBuffer(vertexBuffer_);
            }
            if (vertexBufferMemory_) {
                device_.freeMemory(vertexBufferMemory_);
            }
            if (linePipeline_) {
                device_.destroyPipeline(linePipeline_);
            }
            if (trianglePipeline_) {
                device_.destroyPipeline(trianglePipeline_);
            }
            if (pipelineLayout_) {
                device_.destroyPipelineLayout(pipelineLayout_);
            }
            if (commandPool_) {
                device_.destroyCommandPool(commandPool_);
            }
            device_.destroy();
        }

        if (surface_) {
            instance_.destroySurfaceKHR(surface_);
        }
        if (instance_) {
            instance_.destroy();
        }
        window_.reset();
    }

    std::unique_ptr<XcbWindow> window_;

    vk::Instance instance_;
    vk::SurfaceKHR surface_;
    vk::PhysicalDevice physicalDevice_;
    vk::Device device_;
    QueueFamilyIndices queueFamilies_;
    vk::Queue graphicsQueue_;
    vk::Queue presentQueue_;

    vk::CommandPool commandPool_;
    std::vector<vk::CommandBuffer> commandBuffers_;

    vk::SwapchainKHR swapchain_;
    vk::Format swapchainFormat_ = vk::Format::eUndefined;
    vk::Extent2D swapchainExtent_{};
    std::vector<vk::Image> swapchainImages_;
    std::vector<vk::ImageView> swapchainImageViews_;

    vk::Format depthFormat_ = vk::Format::eUndefined;
    vk::Image depthImage_;
    vk::DeviceMemory depthImageMemory_;
    vk::ImageView depthImageView_;

    vk::PipelineLayout pipelineLayout_;
    vk::Pipeline linePipeline_;
    vk::Pipeline trianglePipeline_;
    float lineWidth_ = 1.0f;

    vk::Buffer vertexBuffer_;
    vk::DeviceMemory vertexBufferMemory_;
    uint32_t mVertexCount_ = 0;
    uint32_t triVertexCount_ = 0;

    std::vector<vk::Semaphore> imageAvailableSemaphores_;
    std::vector<vk::Semaphore> renderFinishedSemaphores_;
    std::vector<vk::Fence> inFlightFences_;
    uint32_t currentFrame_ = 0;
};

} // namespace

int main() {
    std::signal(SIGINT, handleSignal);
    std::signal(SIGTERM, handleSignal);

    try {
        HelloTriangleApp app;
        app.run();
    } catch (const vk::SystemError& err) {
        std::cerr << "Erro Vulkan: " << err.what() << "\n";
        return 1;
    } catch (const std::exception& err) {
        std::cerr << "Erro: " << err.what() << "\n";
        return 1;
    }
    return 0;
}
