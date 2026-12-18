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

#define OCCLUSION_NAME "hello-npr"

// A small Vulkan renderer with zoom-adaptive Catmull-Rom letter splines.
// Polygon fill mode is not used (and fillModeNonSolid is not required).
struct Vertex { float x, y, z, r, g, b, a; };
static_assert(sizeof(Vertex) == 7 * sizeof(float));
struct ViewPush { int mode; float angleX, angleY, zoom, panX, panY; };
static_assert(sizeof(ViewPush) == 6 * sizeof(float));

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
    SDL_Window* window = SDL_CreateWindow(OCCLUSION_NAME, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        800, 600, SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!window) throw std::runtime_error(SDL_GetError());

    unsigned int extCount = 0;
    if (!SDL_Vulkan_GetInstanceExtensions(window, &extCount, nullptr)) throw std::runtime_error(SDL_GetError());
    std::vector<const char*> ext(extCount);
    if (!SDL_Vulkan_GetInstanceExtensions(window, &extCount, ext.data())) throw std::runtime_error(SDL_GetError());
    vk::ApplicationInfo app(OCCLUSION_NAME, 1, "cg", 1, VK_API_VERSION_1_4);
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
    auto mp = physical.getMemoryProperties();

    // Each swapchain image is a GPU-owned color target. A view tells the
    // render pass how to interpret its bits as RGBA/BGRA color channels.
    std::vector<vk::ImageView> views;
    for (auto image : images) views.push_back(device.createImageView(vk::ImageViewCreateInfo({}, image,
        vk::ImageViewType::e2D, format.format, {}, {vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1})));
#ifndef NO_Z_BUFFER
    vk::Format depthFormat = vk::Format::eD32Sfloat;
    vk::Image depthImage = device.createImage(vk::ImageCreateInfo({}, vk::ImageType::e2D, depthFormat,
        {extent.width, extent.height, 1}, 1, 1, vk::SampleCountFlagBits::e1,
        vk::ImageTiling::eOptimal, vk::ImageUsageFlagBits::eDepthStencilAttachment));
    auto depthReq = device.getImageMemoryRequirements(depthImage);
    uint32_t depthMemoryType = 0;
    for (; depthMemoryType < mp.memoryTypeCount; ++depthMemoryType) {
        if ((depthReq.memoryTypeBits & (1u << depthMemoryType)) &&
            (mp.memoryTypes[depthMemoryType].propertyFlags & vk::MemoryPropertyFlagBits::eDeviceLocal)) break;
    }
    if (depthMemoryType == mp.memoryTypeCount) throw std::runtime_error("No device-local depth memory");
    vk::DeviceMemory depthMemory = device.allocateMemory(vk::MemoryAllocateInfo(depthReq.size, depthMemoryType));
    device.bindImageMemory(depthImage, depthMemory, 0);
    vk::ImageView depthView = device.createImageView(vk::ImageViewCreateInfo({}, depthImage,
        vk::ImageViewType::e2D, depthFormat, {}, {vk::ImageAspectFlagBits::eDepth, 0, 1, 0, 1}));
#endif
    vk::AttachmentDescription attachment({}, format.format, vk::SampleCountFlagBits::e1,
        vk::AttachmentLoadOp::eClear, vk::AttachmentStoreOp::eStore,
        vk::AttachmentLoadOp::eDontCare, vk::AttachmentStoreOp::eDontCare,
        vk::ImageLayout::eUndefined, vk::ImageLayout::ePresentSrcKHR);
#ifndef NO_Z_BUFFER
    vk::AttachmentDescription depthAttachment({}, depthFormat, vk::SampleCountFlagBits::e1,
        vk::AttachmentLoadOp::eClear, vk::AttachmentStoreOp::eDontCare,
        vk::AttachmentLoadOp::eDontCare, vk::AttachmentStoreOp::eDontCare,
        vk::ImageLayout::eUndefined, vk::ImageLayout::eDepthStencilAttachmentOptimal);
    vk::AttachmentReference colorRef(0, vk::ImageLayout::eColorAttachmentOptimal);
    vk::AttachmentReference depthRef(1, vk::ImageLayout::eDepthStencilAttachmentOptimal);
    vk::SubpassDescription subpass({}, vk::PipelineBindPoint::eGraphics, 0, nullptr, 1, &colorRef, nullptr, &depthRef);
    vk::SubpassDependency dep(VK_SUBPASS_EXTERNAL, 0,
        vk::PipelineStageFlagBits::eColorAttachmentOutput | vk::PipelineStageFlagBits::eEarlyFragmentTests,
        vk::PipelineStageFlagBits::eColorAttachmentOutput | vk::PipelineStageFlagBits::eEarlyFragmentTests,
        {}, vk::AccessFlagBits::eColorAttachmentWrite | vk::AccessFlagBits::eDepthStencilAttachmentWrite);
    vk::AttachmentDescription attachments[] = {attachment, depthAttachment};
    vk::RenderPass pass = device.createRenderPass(vk::RenderPassCreateInfo({}, 2, attachments, 1, &subpass, 1, &dep));
#else
    vk::AttachmentReference colorRef(0, vk::ImageLayout::eColorAttachmentOptimal);
    vk::SubpassDescription subpass({}, vk::PipelineBindPoint::eGraphics, 0, nullptr, 1, &colorRef);
    vk::SubpassDependency dep(VK_SUBPASS_EXTERNAL, 0, vk::PipelineStageFlagBits::eColorAttachmentOutput,
        vk::PipelineStageFlagBits::eColorAttachmentOutput, {}, vk::AccessFlagBits::eColorAttachmentWrite);
    vk::RenderPass pass = device.createRenderPass(vk::RenderPassCreateInfo({}, 1, &attachment, 1, &subpass, 1, &dep));
#endif
    std::vector<vk::Framebuffer> framebuffers;
    for (auto view : views) {
#ifndef NO_Z_BUFFER
        vk::ImageView attachments[] = {view, depthView};
        framebuffers.push_back(device.createFramebuffer(vk::FramebufferCreateInfo({}, pass, 2, attachments, extent.width, extent.height, 1)));
#else
        framebuffers.push_back(device.createFramebuffer(vk::FramebufferCreateInfo({}, pass, 1, &view, extent.width, extent.height, 1)));
#endif
    }

    auto vertCode = readFile(OCCLUSION_VERT_SPV), fragCode = readFile(TRIANGLE_FRAG_SPV);
    vk::ShaderModule vert = device.createShaderModule(vk::ShaderModuleCreateInfo({}, vertCode.size(), reinterpret_cast<const uint32_t*>(vertCode.data())));
    vk::ShaderModule frag = device.createShaderModule(vk::ShaderModuleCreateInfo({}, fragCode.size(), reinterpret_cast<const uint32_t*>(fragCode.data())));
    vk::PipelineShaderStageCreateInfo stages[] = {
        { {}, vk::ShaderStageFlagBits::eVertex, vert, "main" },
        { {}, vk::ShaderStageFlagBits::eFragment, frag, "main" }
    };
    vk::VertexInputBindingDescription binding(0, sizeof(Vertex), vk::VertexInputRate::eVertex);
    vk::VertexInputAttributeDescription attrs[] = {
        {0, 0, vk::Format::eR32G32B32Sfloat, offsetof(Vertex, x)},
        {1, 0, vk::Format::eR32G32B32A32Sfloat, offsetof(Vertex, r)}
    };
    vk::PipelineVertexInputStateCreateInfo vi({}, 1, &binding, 2, attrs);
    vk::PipelineInputAssemblyStateCreateInfo ia({}, vk::PrimitiveTopology::eLineList);
    vk::Viewport viewport(0, 0, float(extent.width), float(extent.height), 0, 1);
    vk::Rect2D scissor({0, 0}, extent);
    vk::PipelineViewportStateCreateInfo vp({}, 1, &viewport, 1, &scissor);
#ifdef VIEWPORTS
    vk::DynamicState dynamicStates[] = {vk::DynamicState::eViewport, vk::DynamicState::eScissor};
    vk::PipelineDynamicStateCreateInfo dynamicInfo({}, 2, dynamicStates);
#endif
    vk::PipelineRasterizationStateCreateInfo rs({}, false, false, vk::PolygonMode::eFill,
        vk::CullModeFlagBits::eNone, vk::FrontFace::eCounterClockwise, false, 0, 0, 0, 1.0f);
    vk::PipelineMultisampleStateCreateInfo ms({}, vk::SampleCountFlagBits::e1);
#ifndef NO_Z_BUFFER
    vk::PipelineDepthStencilStateCreateInfo depthState({}, true, true, vk::CompareOp::eLess,
        false, false, {}, {}, 0.0f, 1.0f);
#endif
    // Alpha compositing lets the triangle act as a translucent color lens.
    vk::PipelineColorBlendAttachmentState blend(true,
        vk::BlendFactor::eSrcAlpha, vk::BlendFactor::eOneMinusSrcAlpha, vk::BlendOp::eAdd,
        vk::BlendFactor::eOne, vk::BlendFactor::eZero, vk::BlendOp::eAdd,
        vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG | vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA);
    vk::PipelineColorBlendStateCreateInfo bs({}, false, vk::LogicOp::eCopy, 1, &blend);
    vk::PushConstantRange viewModeRange(vk::ShaderStageFlagBits::eVertex, 0, sizeof(ViewPush));
    vk::PipelineLayout layout = device.createPipelineLayout(vk::PipelineLayoutCreateInfo({}, 0, nullptr, 1, &viewModeRange));
    vk::PipelineDepthStencilStateCreateInfo* depthStatePtr = nullptr;
#ifndef NO_Z_BUFFER
    depthStatePtr = &depthState;
#endif
    vk::GraphicsPipelineCreateInfo pci({}, 2, stages, &vi, &ia, nullptr, &vp, &rs, &ms, depthStatePtr, &bs, nullptr, layout, pass);
#ifdef VIEWPORTS
    pci.pDynamicState = &dynamicInfo;
#endif
    vk::Pipeline linePipeline = device.createGraphicsPipeline({}, pci).value;
    vk::PipelineInputAssemblyStateCreateInfo triangleIa({}, vk::PrimitiveTopology::eTriangleList);
    pci.pInputAssemblyState = &triangleIa;
    vk::Pipeline trianglePipeline = device.createGraphicsPipeline({}, pci).value;

    // Catmull-Rom paths are tessellated more finely as the view zooms in.
    // The resulting line list is rebuilt each frame and uploaded to coherent memory.
    std::vector<Vertex> vertices;
    vertices.reserve(4096);
    const std::vector<std::array<float,2>> paths[] = {
        {{-.78f,-.55f},{-.78f,.55f},{-.56f,.55f},{-.38f,.48f},{-.34f,.30f},
         {-.36f,.12f},{-.55f,.02f},{-.36f,-.10f},{-.34f,-.34f},{-.42f,-.52f},{-.58f,-.55f}},
        {{-.12f,.55f},{.02f,.10f},{.16f,-.40f},{.30f,.08f},{.48f,.55f}}
    };
    float zoom = 1.0f, panX = 0.0f, panY = 0.0f, angleX = 0.0f, angleY = 0.0f;
    int occlusionStatus = 0;
    bool dragging = false;
    int lastX = 0, lastY = 0;
    auto project = [&](float x, float y, float z) {
        const float cx=std::cos(angleX), sx=std::sin(angleX);
        const float cy=std::cos(angleY), sy=std::sin(angleY);
        const float y1=y*cx-z*sx, z1=y*sx+z*cx;
        const float x2=x*cy+z1*sy, z2=-x*sy+z1*cy;
        const float perspective=2.0f/(2.0f+z2);
        return std::array<float,3>{(x2*perspective)*zoom+panX,
                                   (y1*perspective)*zoom+panY,
                                   0.5f+z2*0.2f};
    };
    auto addEdge = [&](const Vertex& inputA, const Vertex& inputB) {
        Vertex a = inputA, b = inputB;
        const auto p = project((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f, (a.z + b.z) * 0.5f);
        const auto ta = project(-.48f, -.30f, -.05f);
        const auto tb = project(.44f, -.30f, -.05f);
        const auto tc = project(-.02f, .75f, -.05f);
        const float d = (tb[1] - tc[1]) * (ta[0] - tc[0]) + (tc[0] - tb[0]) * (ta[1] - tc[1]);
        bool occluded = false;
        if (std::abs(d) > 1e-6f) {
            const float wa = ((tb[1] - tc[1]) * (p[0] - tc[0]) + (tc[0] - tb[0]) * (p[1] - tc[1])) / d;
            const float wb = ((tc[1] - ta[1]) * (p[0] - tc[0]) + (ta[0] - tc[0]) * (p[1] - tc[1])) / d;
            const float wc = 1.0f - wa - wb;
            const float triangleDepth = wa * ta[2] + wb * tb[2] + wc * tc[2];
            occluded = wa >= 0.0f && wb >= 0.0f && wc >= 0.0f && p[2] > triangleDepth + 0.00001f;
        }
        if (occluded) {
            const float shift = 8.0f / (static_cast<float>(extent.width) * zoom);
            a.x -= shift; b.x -= shift;
        }
        vertices.push_back(a); vertices.push_back(b);
        if (occluded) return;
        const float dx = b.x - a.x, dy = b.y - a.y;
        const float length = std::hypot(dx, dy);
        const float ox = length > 0.0f ? -dy * 0.006f / length : 0.0f;
        const float oy = length > 0.0f ? dx * 0.006f / length : 0.0f;
        Vertex leftA = a, leftB = b, rightA = a, rightB = b;
        leftA.x += ox; leftA.y += oy; leftB.x += ox; leftB.y += oy;
        rightA.x -= ox; rightA.y -= oy; rightB.x -= ox; rightB.y -= oy;
        leftA.a = leftB.a = rightA.a = rightB.a = 0.28f;
        vertices.push_back(leftA); vertices.push_back(leftB);
        vertices.push_back(rightA); vertices.push_back(rightB);
    };
#if defined(VIEWPORTS) && defined(OCCLUSION_GRAPHIC)
    auto classifyViewport = [&](int mode) {
        auto viewProject = [&](float x, float y, float z) {
            if (mode == 0) return project(x, y, z);
            const float y1 = y * std::cos(angleX) - z * std::sin(angleX);
            const float z1 = y * std::sin(angleX) + z * std::cos(angleX);
            const float x2 = x * std::cos(angleY) + z1 * std::sin(angleY);
            const float z2 = -x * std::sin(angleY) + z1 * std::cos(angleY);
            if (mode == 1) return std::array<float,3>{x2 * zoom + panX, z2 * 2.0f * zoom + panY, 0.5f + y1 * 0.2f};
            if (mode == 2) return std::array<float,3>{z2 * 2.0f * zoom + panX, y1 * zoom + panY, 0.5f + x2 * 0.2f};
            return std::array<float,3>{x2 * zoom + panX, y1 * zoom + panY, 0.5f + z2 * 0.2f};
        };
        const auto p = viewProject(-.12f, .55f, .30f);
        const auto a = viewProject(-.48f, -.30f, -.05f);
        const auto b = viewProject(.44f, -.30f, -.05f);
        const auto c = viewProject(-.02f, .75f, -.05f);
        const int pixelX = static_cast<int>(std::floor((p[0] + 1.0f) * 0.5f * extent.width));
        const int pixelY = static_cast<int>(std::floor((p[1] + 1.0f) * 0.5f * extent.height));
        if (pixelX < 0 || pixelY < 0 || pixelX >= static_cast<int>(extent.width) || pixelY >= static_cast<int>(extent.height)) return 0;
        const float sampleX = pixelX + 0.5f, sampleY = pixelY + 0.5f;
        const auto pixel = [&](const std::array<float,3>& q) {
            return std::array<float,2>{(q[0] + 1.0f) * 0.5f * extent.width, (q[1] + 1.0f) * 0.5f * extent.height};
        };
        const auto pa = pixel(a), pb = pixel(b), pc = pixel(c);
        const float denominator = (pb[1] - pc[1]) * (pa[0] - pc[0]) + (pc[0] - pb[0]) * (pa[1] - pc[1]);
        if (std::abs(denominator) < 1e-6f) return 0;
        const float wa = ((pb[1] - pc[1]) * (sampleX - pc[0]) + (pc[0] - pb[0]) * (sampleY - pc[1])) / denominator;
        const float wb = ((pc[1] - pa[1]) * (sampleX - pc[0]) + (pa[0] - pc[0]) * (sampleY - pc[1])) / denominator;
        const float wc = 1.0f - wa - wb;
        if (wa < 0.0f || wb < 0.0f || wc < 0.0f) return 0;
        const float triangleDepth = wa * a[2] + wb * b[2] + wc * c[2];
        return p[2] < triangleDepth ? 1 : -1;
    };
#endif
    auto reportOcclusion = [&]() {
        auto pixel = [&](const std::array<float,3>& p) {
            return std::array<float,2>{(p[0]+1.0f)*0.5f*extent.width,
                                       (p[1]+1.0f)*0.5f*extent.height};
        };
        const auto point = project(-.12f,.55f,.30f);
        const auto a = project(-.48f,-.30f,-.05f);
        const auto b = project(.44f,-.30f,-.05f);
        const auto c = project(-.02f,.75f,-.05f);
        const auto pointPixel = pixel(point), pa = pixel(a), pb = pixel(b), pc = pixel(c);
        const int pixelX = static_cast<int>(std::floor(pointPixel[0]));
        const int pixelY = static_cast<int>(std::floor(pointPixel[1]));
        if (pixelX < 0 || pixelY < 0 || pixelX >= static_cast<int>(extent.width) || pixelY >= static_cast<int>(extent.height)) {
#ifdef OCCLUSION_GRAPHIC
            occlusionStatus = 0;
#else
            std::cout << "V left endpoint projects outside the screen\n";
#endif
            return;
        }
        const float sampleX = pixelX + 0.5f, sampleY = pixelY + 0.5f;
        const float denominator = (pb[1]-pc[1])*(pa[0]-pc[0]) + (pc[0]-pb[0])*(pa[1]-pc[1]);
        if (std::abs(denominator) < 1e-6f) {
#ifdef OCCLUSION_GRAPHIC
            occlusionStatus = 0;
#else
            std::cout << "Triangle is edge-on at the projected V endpoint pixel\n";
#endif
            return;
        }
        const float wa = ((pb[1]-pc[1])*(sampleX-pc[0]) + (pc[0]-pb[0])*(sampleY-pc[1])) / denominator;
        const float wb = ((pc[1]-pa[1])*(sampleX-pc[0]) + (pa[0]-pc[0])*(sampleY-pc[1])) / denominator;
        const float wc = 1.0f-wa-wb;
        if (wa < 0.0f || wb < 0.0f || wc < 0.0f) {
#ifdef OCCLUSION_GRAPHIC
            occlusionStatus = 0;
#else
            std::cout << "V left endpoint pixel (" << pixelX << ", " << pixelY << ") is outside the projected triangle\n";
#endif
            return;
        }
        const float triangleDepth = wa*a[2] + wb*b[2] + wc*c[2];
#ifdef OCCLUSION_GRAPHIC
        occlusionStatus = point[2] < triangleDepth ? 1 : -1;
#else
        std::cout << "V left endpoint shares pixel (" << pixelX << ", " << pixelY << ") with the triangle and is "
                  << (point[2] < triangleDepth ? "in front of" : "behind")
                  << " it (depth " << point[2] << " vs " << triangleDepth << ")\n";
#endif
    };
    auto zoomAt = [&](float nextZoom, float anchorX, float anchorY) {
        const float zoomRatio = nextZoom / zoom;
        panX = anchorX + (panX - anchorX) * zoomRatio;
        panY = anchorY + (panY - anchorY) * zoomRatio;
        zoom = nextZoom;
        reportOcclusion();
    };
#ifdef OCCLUSION_GRAPHIC
    reportOcclusion();
#endif
    auto zoomAtMouse = [&](float nextZoom) {
        int mouseX, mouseY, windowWidth, windowHeight;
        SDL_GetMouseState(&mouseX, &mouseY);
        SDL_GetWindowSize(window, &windowWidth, &windowHeight);
        if (windowWidth <= 0 || windowHeight <= 0) return;
        const float anchorX = 2.0f * mouseX / windowWidth - 1.0f;
        const float anchorY = 2.0f * mouseY / windowHeight - 1.0f;
        zoomAt(nextZoom, anchorX, anchorY);
    };
    auto splinePoint = [](const auto& p0, const auto& p1, const auto& p2, const auto& p3, float t) {
        float t2=t*t, t3=t2*t;
        return std::array<float,2>{.5f*((2*p1[0])+(-p0[0]+p2[0])*t+(2*p0[0]-5*p1[0]+4*p2[0]-p3[0])*t2+(-p0[0]+3*p1[0]-3*p2[0]+p3[0])*t3),
                                   .5f*((2*p1[1])+(-p0[1]+p2[1])*t+(2*p0[1]-5*p1[1]+4*p2[1]-p3[1])*t2+(-p0[1]+3*p1[1]-3*p2[1]+p3[1])*t3)};
    };
    constexpr size_t maxSplineVertices = 524288;
    vk::BufferCreateInfo bci({}, maxSplineVertices * sizeof(Vertex), vk::BufferUsageFlagBits::eVertexBuffer, vk::SharingMode::eExclusive);
    vk::Buffer vbuf = device.createBuffer(bci);
    auto req = device.getBufferMemoryRequirements(vbuf);
    uint32_t mt = 0;
    for (; mt < mp.memoryTypeCount; ++mt) if ((req.memoryTypeBits & (1u << mt)) &&
        (mp.memoryTypes[mt].propertyFlags & (vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent)) ==
        (vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent)) break;
    if (mt == mp.memoryTypeCount) throw std::runtime_error("No coherent host-visible vertex memory");
    vk::DeviceMemory memory = device.allocateMemory(vk::MemoryAllocateInfo(req.size, mt));
    device.bindBufferMemory(vbuf, memory, 0);
    void* mapped = device.mapMemory(memory, 0, bci.size);
    // Keep mapped for inexpensive per-frame geometry updates.

    vk::Semaphore acquired = device.createSemaphore(vk::SemaphoreCreateInfo{});
    vk::Semaphore rendered = device.createSemaphore(vk::SemaphoreCreateInfo{});
    vk::Fence fence = device.createFence(vk::FenceCreateInfo(vk::FenceCreateFlagBits::eSignaled));
    bool running = true;
    while (running) {
        SDL_Event event; while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) running = false;
            if (event.type == SDL_MOUSEWHEEL) {
                zoomAtMouse(zoom * std::pow(1.12f, float(event.wheel.y)));
            }
            if (event.type == SDL_KEYDOWN && !event.key.repeat) {
                if (event.key.keysym.sym == SDLK_UP) zoomAtMouse(zoom * 1.12f);
                if (event.key.keysym.sym == SDLK_DOWN) zoomAtMouse(zoom / 1.12f);
            }
            if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) { dragging=true; lastX=event.button.x; lastY=event.button.y; }
            if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) dragging=false;
            if (event.type == SDL_MOUSEMOTION && dragging) {
                angleY += (event.motion.x-lastX)*.01f;
                angleX += (event.motion.y-lastY)*.01f;
                lastX=event.motion.x; lastY=event.motion.y;
                reportOcclusion();
            }
        }
        if (!running) break;
        vertices.clear();
        auto screenPoint = [&](float x, float y, float z) {
            const auto p=project(x,y,z);
            return std::array<float,2>{p[0]*extent.width*0.5f,p[1]*extent.height*0.5f};
        };
        auto distanceToChord = [](const std::array<float,2>& p, const std::array<float,2>& a, const std::array<float,2>& b) {
            const float dx=b[0]-a[0], dy=b[1]-a[1];
            const float lengthSquared=dx*dx+dy*dy;
            const float t=lengthSquared > 0.0f ? std::clamp(((p[0]-a[0])*dx+(p[1]-a[1])*dy)/lengthSquared,0.0f,1.0f) : 0.0f;
            return std::hypot(p[0]-(a[0]+t*dx),p[1]-(a[1]+t*dy));
        };
        for (size_t pathIndex=0; pathIndex<2; ++pathIndex) {
            const auto& path = paths[pathIndex];
            const float modelZ = pathIndex == 1 ? .30f : 0.0f;
            const size_t n=path.size();
            for (size_t i=0; i+1<n; ++i) {
                const auto& p0=path[i ? i-1 : i]; const auto& p1=path[i];
                const auto& p2=path[i+1]; const auto& p3=path[std::min(i+2,n-1)];
                auto subdivide = [&](auto&& self, float t0, const std::array<float,2>& start,
                                     float t1, const std::array<float,2>& end, int depth) -> void {
                    const float span=t1-t0;
                    const float tq1=t0+span*.25f, tm=t0+span*.5f, tq3=t0+span*.75f;
                    const auto q1=splinePoint(p0,p1,p2,p3,tq1), mid=splinePoint(p0,p1,p2,p3,tm), q3=splinePoint(p0,p1,p2,p3,tq3);
                    const auto a=screenPoint(start[0],start[1],modelZ), b=screenPoint(end[0],end[1],modelZ);
                    const float error=std::max({distanceToChord(screenPoint(q1[0],q1[1],modelZ),a,b),
                                                distanceToChord(screenPoint(mid[0],mid[1],modelZ),a,b),
                                                distanceToChord(screenPoint(q3[0],q3[1],modelZ),a,b)});
                    if (error <= 0.5f || depth >= 14) {
                        addEdge({start[0],start[1],modelZ,1,.78f,.12f,1},{end[0],end[1],modelZ,1,.78f,.12f,1});
                        return;
                    }
                    self(self,t0,start,tm,mid,depth+1);
                    self(self,tm,mid,t1,end,depth+1);
                };
                const auto start=splinePoint(p0,p1,p2,p3,0.0f);
                const auto end=splinePoint(p0,p1,p2,p3,1.0f);
                subdivide(subdivide,0.0f,start,1.0f,end,0);
            }
        }
        uint32_t letterVertexCount=static_cast<uint32_t>(vertices.size());
        const float cx=std::cos(angleX), sx=std::sin(angleX);
        const float cy=std::cos(angleY), sy=std::sin(angleY);
        auto rotate=[&](float x,float y,float z=0.0f) {
#ifdef VIEWPORTS
            return std::array<float,3>{x,y,z};
#else
            const float y1=y*cx-z*sx, z1=y*sx+z*cx;
            const float x2=x*cy+z1*sy, z2=-x*sy+z1*cy;
            const float perspective=2.0f/(2.0f+z2);
            return std::array<float,3>{x2*perspective,y1*perspective,0.5f+z2*0.2f};
#endif
        };
        for (size_t i=0; i<letterVertexCount; ++i) {
            auto p=rotate(vertices[i].x,vertices[i].y,vertices[i].z);
            vertices[i].x=p[0]; vertices[i].y=p[1]; vertices[i].z=p[2];
        }
        auto redp=rotate(-.48f,-.30f,-.05f), greenp=rotate(.44f,-.30f,-.05f), bluep=rotate(-.02f,.75f,-.05f);
        const Vertex red{redp[0],redp[1],redp[2],.12f,.72f,.88f,.72f};
        const Vertex green{greenp[0],greenp[1],greenp[2],.12f,.72f,.88f,.72f};
        const Vertex blue{bluep[0],bluep[1],bluep[2],.12f,.72f,.88f,.72f};
        vertices.push_back(red); vertices.push_back(green); vertices.push_back(blue);
        const uint32_t sceneVertexCount = static_cast<uint32_t>(vertices.size());
#ifdef OCCLUSION_GRAPHIC
#ifdef VIEWPORTS
        const int viewportStatus[] = {
            classifyViewport(0), classifyViewport(1), classifyViewport(2), classifyViewport(3)};
#else
        const float circleR = occlusionStatus > 0 ? 0.12f : occlusionStatus < 0 ? 0.95f : 0.55f;
        const float circleG = occlusionStatus > 0 ? 0.92f : occlusionStatus < 0 ? 0.12f : 0.57f;
        const float circleB = occlusionStatus > 0 ? 0.22f : occlusionStatus < 0 ? 0.12f : 0.62f;
#endif
#ifdef VIEWPORTS
        const uint32_t statusVertexStart[] = {
            static_cast<uint32_t>(vertices.size()), static_cast<uint32_t>(vertices.size()) + 72,
            static_cast<uint32_t>(vertices.size()) + 144, static_cast<uint32_t>(vertices.size()) + 216};
        const auto trackedPoint = project(-.12f, .55f, .30f);
        const float trackedY = .55f * cx - .30f * sx;
        const float trackedZ = .55f * sx + .30f * cx;
        const float trackedX = -.12f * cy + trackedZ * sy;
        const float trackedDepth = .12f * sy + trackedZ * cy;
        const float centerX[] = {trackedPoint[0], trackedX * zoom + panX, trackedDepth * 2.0f * zoom + panX, trackedX * zoom + panX};
        const float centerY[] = {trackedPoint[1], trackedDepth * 2.0f * zoom + panY, trackedY * zoom + panY, trackedY * zoom + panY};
        for (int pane = 0; pane < 4; ++pane) {
            const float circleR = viewportStatus[pane] > 0 ? 0.12f : viewportStatus[pane] < 0 ? 0.95f : 0.55f;
            const float circleG = viewportStatus[pane] > 0 ? 0.92f : viewportStatus[pane] < 0 ? 0.12f : 0.57f;
            const float circleB = viewportStatus[pane] > 0 ? 0.22f : viewportStatus[pane] < 0 ? 0.12f : 0.62f;
            const float radius = viewportStatus[pane] < 0 ? 0.035f : 0.055f;
            const float cxStatus = centerX[pane], cyStatus = centerY[pane];
            for (int i = 0; i < 24; ++i) {
                const float a0 = 6.28318530718f * i / 24.0f;
                const float a1 = 6.28318530718f * (i + 1) / 24.0f;
                vertices.push_back({cxStatus, cyStatus, 0.0f, circleR, circleG, circleB, 1.0f});
                vertices.push_back({cxStatus + radius * std::cos(a0), cyStatus + radius * std::sin(a0), 0.0f, circleR, circleG, circleB, 1.0f});
                vertices.push_back({cxStatus + radius * std::cos(a1), cyStatus + radius * std::sin(a1), 0.0f, circleR, circleG, circleB, 1.0f});
            }
        }
#else
        const uint32_t statusVertexStart = static_cast<uint32_t>(vertices.size());
        const auto trackedPoint = rotate(-.12f, .55f, .30f);
        const float radius = (occlusionStatus < 0 ? 0.035f : 0.055f) / zoom;
        const float cxStatus = trackedPoint[0], cyStatus = trackedPoint[1];
        for (int i = 0; i < 24; ++i) {
            const float a0 = 6.28318530718f * i / 24.0f;
            const float a1 = 6.28318530718f * (i + 1) / 24.0f;
            vertices.push_back({cxStatus, cyStatus, 0.0f, circleR, circleG, circleB, 1.0f});
            vertices.push_back({cxStatus + radius * std::cos(a0), cyStatus + radius * std::sin(a0), 0.0f, circleR, circleG, circleB, 1.0f});
            vertices.push_back({cxStatus + radius * std::cos(a1), cyStatus + radius * std::sin(a1), 0.0f, circleR, circleG, circleB, 1.0f});
        }
#endif
#endif
#ifndef VIEWPORTS
        for (uint32_t i = 0; i < sceneVertexCount; ++i) { vertices[i].x = vertices[i].x * zoom + panX; vertices[i].y = vertices[i].y * zoom + panY; }
#endif
        if (vertices.size() > maxSplineVertices) throw std::runtime_error("Adaptive spline vertex capacity exceeded");
        std::memcpy(mapped, vertices.data(), vertices.size()*sizeof(Vertex));
        (void)device.waitForFences(fence, true, UINT64_MAX); device.resetFences(fence);
        uint32_t index = device.acquireNextImageKHR(swapchain, UINT64_MAX, acquired).value;
        vk::CommandBufferAllocateInfo cai(device.createCommandPool(vk::CommandPoolCreateInfo({}, family)), vk::CommandBufferLevel::ePrimary, 1);
        vk::CommandPool pool = cai.commandPool;
        vk::CommandBuffer cmd = device.allocateCommandBuffers(cai).front();
        cmd.begin(vk::CommandBufferBeginInfo(vk::CommandBufferUsageFlagBits::eOneTimeSubmit));
        vk::ClearValue clears[] = {vk::ClearColorValue(std::array<float,4>{0.025f,0.035f,0.07f,1.0f}), vk::ClearDepthStencilValue(1.0f,0)};
#ifdef NO_Z_BUFFER
        cmd.beginRenderPass(vk::RenderPassBeginInfo(pass, framebuffers[index], {{0,0},extent}, 1, clears), vk::SubpassContents::eInline);
#else
        cmd.beginRenderPass(vk::RenderPassBeginInfo(pass, framebuffers[index], {{0,0},extent}, 2, clears), vk::SubpassContents::eInline);
#endif
        vk::DeviceSize offset = 0; cmd.bindVertexBuffers(0, vbuf, offset);
        cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, linePipeline);
#ifdef VIEWPORTS
        const uint32_t halfWidth = extent.width / 2, halfHeight = extent.height / 2;
        const uint32_t paneX[] = {0, halfWidth, 0, halfWidth};
        const uint32_t paneY[] = {0, 0, halfHeight, halfHeight};
        const uint32_t paneWidth[] = {halfWidth, extent.width - halfWidth, halfWidth, extent.width - halfWidth};
        const uint32_t paneHeight[] = {halfHeight, halfHeight, extent.height - halfHeight, extent.height - halfHeight};
        const ViewPush viewModes[] = {
            {0, angleX, angleY, zoom, panX, panY},
            {1, angleX, angleY, zoom, panX, panY},
            {2, angleX, angleY, zoom, panX, panY},
            {3, angleX, angleY, zoom, panX, panY}
        };
        for (uint32_t pane = 0; pane < 4; ++pane) {
            cmd.setViewport(0, vk::Viewport(static_cast<float>(paneX[pane]), static_cast<float>(paneY[pane]),
                static_cast<float>(paneWidth[pane]), static_cast<float>(paneHeight[pane]), 0, 1));
            cmd.setScissor(0, vk::Rect2D({static_cast<int32_t>(paneX[pane]), static_cast<int32_t>(paneY[pane])},
                {paneWidth[pane], paneHeight[pane]}));
            cmd.pushConstants(layout, vk::ShaderStageFlagBits::eVertex, 0, sizeof(ViewPush), &viewModes[pane]);
            cmd.draw(letterVertexCount, 1, 0, 0);
            cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, trianglePipeline);
            cmd.draw(3, 1, letterVertexCount, 0);
#ifdef OCCLUSION_GRAPHIC
            const ViewPush statusView{4, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
            cmd.pushConstants(layout, vk::ShaderStageFlagBits::eVertex, 0, sizeof(statusView), &statusView);
            cmd.draw(72, 1, statusVertexStart[pane], 0);
#endif
            cmd.pushConstants(layout, vk::ShaderStageFlagBits::eVertex, 0, sizeof(ViewPush), &viewModes[pane]);
            cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, linePipeline);
        }
#else
        const ViewPush viewMode{4, angleX, angleY, zoom, panX, panY};
        cmd.pushConstants(layout, vk::ShaderStageFlagBits::eVertex, 0, sizeof(viewMode), &viewMode);
        cmd.draw(letterVertexCount, 1, 0, 0); // Outline-only B, first and behind.
        cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, trianglePipeline);
        cmd.draw(3, 1, letterVertexCount, 0); // Solid-color translucent lens over the letter.
#ifdef OCCLUSION_GRAPHIC
        cmd.draw(72, 1, statusVertexStart, 0);
#endif
#endif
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
#ifndef NO_Z_BUFFER
    device.destroyImageView(depthView); device.destroyImage(depthImage); device.freeMemory(depthMemory);
#endif
    device.destroySwapchainKHR(swapchain); device.destroy();
    instance.destroySurfaceKHR(surface); instance.destroy();
    SDL_DestroyWindow(window); SDL_Quit();
    return 0;
} catch (const std::exception& e) {
    std::cerr << "hello-occlusion: " << e.what() << '\n';
    return 1;
}
