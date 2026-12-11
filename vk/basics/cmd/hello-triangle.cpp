#include <SDL.h>
#include <SDL_vulkan.h>
#include <vulkan/vulkan.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>

// A deliberately small, single-frame-in-flight Vulkan renderer. The geometry
// uses line-list geometry for the B outline and triangle outline.
// Polygon fill mode is not used (and fillModeNonSolid is not required).
struct Vertex { float x, y, r, g, b, a; };
static_assert(sizeof(Vertex) == 6 * sizeof(float));

static std::vector<char> readFile(const char* path) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f) throw std::runtime_error("Cannot open compiled shader");
    auto n = f.tellg();
    std::vector<char> bytes(static_cast<size_t>(n));
    f.seekg(0); f.read(bytes.data(), n);
    return bytes;
}

int main() try {
    // SDL owns the native window and supplies the platform-specific WSI
    // extensions (X11/Wayland, Win32, or Cocoa) needed to present GPU images.
    if (SDL_Init(SDL_INIT_VIDEO) != 0) throw std::runtime_error(SDL_GetError());
    SDL_Window* window = SDL_CreateWindow("hello-triangle", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        800, 600, SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!window) throw std::runtime_error(SDL_GetError());

    unsigned int extCount = 0;
    if (!SDL_Vulkan_GetInstanceExtensions(window, &extCount, nullptr)) throw std::runtime_error(SDL_GetError());
    std::vector<const char*> ext(extCount);
    if (!SDL_Vulkan_GetInstanceExtensions(window, &extCount, ext.data())) throw std::runtime_error(SDL_GetError());
    vk::ApplicationInfo app("hello-triangle", 1, "cg", 1, VK_API_VERSION_1_4);
    vk::Instance instance = vk::createInstance(vk::InstanceCreateInfo({}, &app, 0, nullptr, extCount, ext.data()));
    VkSurfaceKHR rawSurface{};
    if (!SDL_Vulkan_CreateSurface(window, instance, &rawSurface))
        throw std::runtime_error("Could not create window surface");
    vk::SurfaceKHR surface(rawSurface);

    // Select one queue family that can both execute graphics commands and
    // present completed swapchain images to this window's display engine.
    auto physicals = instance.enumeratePhysicalDevices();
    vk::PhysicalDevice physical{};
    uint32_t family = UINT32_MAX;
    for (auto p : physicals) {
        auto qps = p.getQueueFamilyProperties();
        for (uint32_t i = 0; i < qps.size(); ++i) {
            if ((qps[i].queueFlags & vk::QueueFlagBits::eGraphics) && p.getSurfaceSupportKHR(i, surface)) {
                physical = p; family = i; break;
            }
        }
        if (family != UINT32_MAX) break;
    }
    if (family == UINT32_MAX) throw std::runtime_error("No graphics/present queue");
    float priority = 1.0f;
    vk::DeviceQueueCreateInfo qci({}, family, 1, &priority);
    const char* swapExt = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
    vk::Device device = physical.createDevice(vk::DeviceCreateInfo({}, 1, &qci, 0, nullptr, 1, &swapExt));
    vk::Queue queue = device.getQueue(family, 0);

    auto caps = physical.getSurfaceCapabilitiesKHR(surface);
    auto formats = physical.getSurfaceFormatsKHR(surface);
    auto modes = physical.getSurfacePresentModesKHR(surface);
    if (formats.empty() || modes.empty()) throw std::runtime_error("Surface has no swapchain formats/modes");
    auto format = formats.front();
    vk::Extent2D extent = caps.currentExtent;
    if (extent.width == UINT32_MAX) {
        int w, h; SDL_Vulkan_GetDrawableSize(window, &w, &h);
        extent.width = std::clamp(static_cast<uint32_t>(w), caps.minImageExtent.width, caps.maxImageExtent.width);
        extent.height = std::clamp(static_cast<uint32_t>(h), caps.minImageExtent.height, caps.maxImageExtent.height);
    }
    uint32_t imageCount = caps.minImageCount + 1;
    if (caps.maxImageCount && imageCount > caps.maxImageCount) imageCount = caps.maxImageCount;
    vk::SwapchainCreateInfoKHR sci({}, surface, imageCount, format.format, format.colorSpace, extent, 1,
        vk::ImageUsageFlagBits::eColorAttachment, vk::SharingMode::eExclusive,
        0, nullptr, caps.currentTransform, vk::CompositeAlphaFlagBitsKHR::eOpaque,
        vk::PresentModeKHR::eFifo, true);
    vk::SwapchainKHR swapchain = device.createSwapchainKHR(sci);
    auto images = device.getSwapchainImagesKHR(swapchain);

    // Each swapchain image is a GPU-owned color target. A view tells the
    // render pass how to interpret its bits as RGBA/BGRA color channels.
    std::vector<vk::ImageView> views;
    for (auto image : images) views.push_back(device.createImageView(vk::ImageViewCreateInfo({}, image,
        vk::ImageViewType::e2D, format.format, {}, {vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1})));
    vk::AttachmentDescription attachment({}, format.format, vk::SampleCountFlagBits::e1,
        vk::AttachmentLoadOp::eClear, vk::AttachmentStoreOp::eStore,
        vk::AttachmentLoadOp::eDontCare, vk::AttachmentStoreOp::eDontCare,
        vk::ImageLayout::eUndefined, vk::ImageLayout::ePresentSrcKHR);
    vk::AttachmentReference colorRef(0, vk::ImageLayout::eColorAttachmentOptimal);
    vk::SubpassDescription subpass({}, vk::PipelineBindPoint::eGraphics, 0, nullptr, 1, &colorRef);
    vk::SubpassDependency dep(VK_SUBPASS_EXTERNAL, 0, vk::PipelineStageFlagBits::eColorAttachmentOutput,
        vk::PipelineStageFlagBits::eColorAttachmentOutput, {}, vk::AccessFlagBits::eColorAttachmentWrite);
    vk::RenderPass pass = device.createRenderPass(vk::RenderPassCreateInfo({}, 1, &attachment, 1, &subpass, 1, &dep));
    std::vector<vk::Framebuffer> framebuffers;
    for (auto view : views) framebuffers.push_back(device.createFramebuffer(vk::FramebufferCreateInfo({}, pass, 1, &view, extent.width, extent.height, 1)));

    auto vertCode = readFile(TRIANGLE_VERT_SPV), fragCode = readFile(TRIANGLE_FRAG_SPV);
    vk::ShaderModule vert = device.createShaderModule(vk::ShaderModuleCreateInfo({}, vertCode.size(), reinterpret_cast<const uint32_t*>(vertCode.data())));
    vk::ShaderModule frag = device.createShaderModule(vk::ShaderModuleCreateInfo({}, fragCode.size(), reinterpret_cast<const uint32_t*>(fragCode.data())));
    vk::PipelineShaderStageCreateInfo stages[] = {
        { {}, vk::ShaderStageFlagBits::eVertex, vert, "main" },
        { {}, vk::ShaderStageFlagBits::eFragment, frag, "main" }
    };
    vk::VertexInputBindingDescription binding(0, sizeof(Vertex), vk::VertexInputRate::eVertex);
    vk::VertexInputAttributeDescription attrs[] = {
        {0, 0, vk::Format::eR32G32Sfloat, offsetof(Vertex, x)},
        {1, 0, vk::Format::eR32G32B32A32Sfloat, offsetof(Vertex, r)}
    };
    vk::PipelineVertexInputStateCreateInfo vi({}, 1, &binding, 2, attrs);
    vk::PipelineInputAssemblyStateCreateInfo ia({}, vk::PrimitiveTopology::eLineList);
    vk::Viewport viewport(0, 0, float(extent.width), float(extent.height), 0, 1);
    vk::Rect2D scissor({0, 0}, extent);
    vk::PipelineViewportStateCreateInfo vp({}, 1, &viewport, 1, &scissor);
    vk::PipelineRasterizationStateCreateInfo rs({}, false, false, vk::PolygonMode::eFill,
        vk::CullModeFlagBits::eNone, vk::FrontFace::eCounterClockwise, false, 0, 0, 0, 1.0f);
    vk::PipelineMultisampleStateCreateInfo ms({}, vk::SampleCountFlagBits::e1);
    // Source alpha compositing mixes the triangle's RGB with the already drawn
    // B and background. Fragment alpha controls color blending, not depth.
    vk::PipelineColorBlendAttachmentState blend(true,
        vk::BlendFactor::eSrcAlpha, vk::BlendFactor::eOneMinusSrcAlpha, vk::BlendOp::eAdd,
        vk::BlendFactor::eOne, vk::BlendFactor::eZero, vk::BlendOp::eAdd,
        vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG | vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA);
    vk::PipelineColorBlendStateCreateInfo bs({}, false, vk::LogicOp::eCopy, 1, &blend);
    vk::PipelineLayout layout = device.createPipelineLayout(vk::PipelineLayoutCreateInfo{});
    vk::GraphicsPipelineCreateInfo pci({}, 2, stages, &vi, &ia, nullptr, &vp, &rs, &ms, nullptr, &bs, nullptr, layout, pass);
    vk::Pipeline linePipeline = device.createGraphicsPipeline({}, pci).value;
    vk::PipelineInputAssemblyStateCreateInfo triangleIa({}, vk::PrimitiveTopology::eTriangleList);
    pci.pInputAssemblyState = &triangleIa;
    vk::Pipeline trianglePipeline = device.createGraphicsPipeline({}, pci).value;

    // Host-visible coherent memory is convenient for this tiny static mesh:
    // CPU writes become visible to the GPU without an explicit cache flush.
    // The B is only a sequence of centerline outline strokes: it has no width
    // mesh, faces, or internal diagonals. Shift every letter vertex +0.15 NDC.
    const std::array<std::array<float, 4>, 9> strokes = {{
        {{-.72f,-.55f,-.72f,.55f}}, {{-.72f,.55f,-.48f,.55f}},
        {{-.48f,.55f,-.32f,.40f}}, {{-.32f,.40f,-.32f,.08f}},
        {{-.32f,.08f,-.48f,0.f}}, {{-.48f,0.f,-.32f,-.12f}},
        {{-.32f,-.12f,-.32f,-.40f}}, {{-.32f,-.40f,-.48f,-.55f}},
        {{-.48f,-.55f,-.72f,-.55f}}
    }};
    std::vector<Vertex> vertices;
    vertices.reserve(9 * 2 + 3);
    auto addEdge = [&](const Vertex& a, const Vertex& b) {
        vertices.push_back(a); vertices.push_back(b);
    };
    for (const auto& s : strokes) {
        addEdge({s[0]+.15f,s[1],1,.85f,.1f,1}, {s[2]+.15f,s[3],1,.85f,.1f,1});
    }
    const uint32_t letterVertexCount = static_cast<uint32_t>(vertices.size());
    // A filled triangle is drawn after the letter. Vertex colors interpolate
    // across its face, and 0.9 alpha lets the letter show through faintly.
    const Vertex red{-.55f,-.35f,1.0f,.12f,.12f,.9f};
    const Vertex green{.42f,-.35f,.12f,1.0f,.22f,.9f};
    const Vertex blue{-.05f,.53f,.12f,.28f,1.0f,.9f};
    vertices.push_back(red); vertices.push_back(green); vertices.push_back(blue);
    vk::BufferCreateInfo bci({}, vertices.size() * sizeof(Vertex), vk::BufferUsageFlagBits::eVertexBuffer, vk::SharingMode::eExclusive);
    vk::Buffer vbuf = device.createBuffer(bci);
    auto req = device.getBufferMemoryRequirements(vbuf); auto mp = physical.getMemoryProperties();
    uint32_t mt = 0;
    for (; mt < mp.memoryTypeCount; ++mt) if ((req.memoryTypeBits & (1u << mt)) &&
        (mp.memoryTypes[mt].propertyFlags & (vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent)) ==
        (vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent)) break;
    if (mt == mp.memoryTypeCount) throw std::runtime_error("No coherent host-visible vertex memory");
    vk::DeviceMemory memory = device.allocateMemory(vk::MemoryAllocateInfo(req.size, mt));
    device.bindBufferMemory(vbuf, memory, 0);
    void* mapped = device.mapMemory(memory, 0, bci.size);
    std::memcpy(mapped, vertices.data(), bci.size);
    device.unmapMemory(memory);

    vk::Semaphore acquired = device.createSemaphore(vk::SemaphoreCreateInfo{});
    vk::Semaphore rendered = device.createSemaphore(vk::SemaphoreCreateInfo{});
    vk::Fence fence = device.createFence(vk::FenceCreateInfo(vk::FenceCreateFlagBits::eSignaled));
    bool running = true;
    while (running) {
        SDL_Event event; while (SDL_PollEvent(&event)) if (event.type == SDL_QUIT) running = false;
        if (!running) break;
        (void)device.waitForFences(fence, true, UINT64_MAX); device.resetFences(fence);
        uint32_t index = device.acquireNextImageKHR(swapchain, UINT64_MAX, acquired).value;
        vk::CommandBufferAllocateInfo cai(device.createCommandPool(vk::CommandPoolCreateInfo({}, family)), vk::CommandBufferLevel::ePrimary, 1);
        vk::CommandPool pool = cai.commandPool;
        vk::CommandBuffer cmd = device.allocateCommandBuffers(cai).front();
        cmd.begin(vk::CommandBufferBeginInfo(vk::CommandBufferUsageFlagBits::eOneTimeSubmit));
        vk::ClearValue clear(vk::ClearColorValue(std::array<float,4>{0.025f,0.035f,0.07f,1.0f}));
        cmd.beginRenderPass(vk::RenderPassBeginInfo(pass, framebuffers[index], {{0,0},extent}, 1, &clear), vk::SubpassContents::eInline);
        vk::DeviceSize offset = 0; cmd.bindVertexBuffers(0, vbuf, offset);
        cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, linePipeline);
        cmd.draw(letterVertexCount, 1, 0, 0); // Outline-only B, first and behind.
        cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, trianglePipeline);
        cmd.draw(3, 1, letterVertexCount, 0); // Gradient-filled translucent triangle, in front.
        cmd.endRenderPass(); cmd.end();
        vk::PipelineStageFlags waitStage = vk::PipelineStageFlagBits::eColorAttachmentOutput;
        queue.submit(vk::SubmitInfo(acquired, waitStage, cmd, rendered), fence);
        (void)queue.presentKHR(vk::PresentInfoKHR(rendered, swapchain, index));
        device.freeCommandBuffers(pool, cmd); device.destroyCommandPool(pool);
    }
    device.waitIdle();
    device.destroyFence(fence); device.destroySemaphore(acquired); device.destroySemaphore(rendered);
    device.destroyBuffer(vbuf); device.freeMemory(memory);
    device.destroyPipeline(linePipeline); device.destroyPipeline(trianglePipeline); device.destroyPipelineLayout(layout);
    device.destroyShaderModule(vert); device.destroyShaderModule(frag);
    for (auto f : framebuffers) device.destroyFramebuffer(f);
    device.destroyRenderPass(pass); for (auto v : views) device.destroyImageView(v);
    device.destroySwapchainKHR(swapchain); device.destroy();
    instance.destroySurfaceKHR(surface); instance.destroy();
    SDL_DestroyWindow(window); SDL_Quit();
    return 0;
} catch (const std::exception& e) {
    std::cerr << "hello-triangle: " << e.what() << '\n';
    return 1;
}
