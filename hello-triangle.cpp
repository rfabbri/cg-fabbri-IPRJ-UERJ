#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <dlfcn.h>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

// ============================================================================
// Declaracoes minimas da ABI Vulkan 1.0 + SDL2 (permite compilar sem -dev)
// ============================================================================
namespace {

using VkBool32 = std::uint32_t;
using VkFlags = std::uint32_t;
using VkDeviceSize = std::uint64_t;
using VkResult = std::int32_t;

constexpr VkBool32 VK_FALSE = 0;
constexpr VkBool32 VK_TRUE = 1;
constexpr std::uint64_t VK_NULL_HANDLE_U64 = 0;
constexpr std::uint32_t VK_SUBPASS_EXTERNAL = ~0U;

constexpr VkResult VK_SUCCESS = 0;
constexpr VkResult VK_SUBOPTIMAL_KHR = 1000001003;
constexpr VkResult VK_ERROR_OUT_OF_DATE_KHR = -1000001004;

// Handles dispatchable (ponteiros) e non-dispatchable (uint64_t em 64 bits)
struct VkInstance_T;
struct VkPhysicalDevice_T;
struct VkDevice_T;
struct VkQueue_T;
struct VkCommandBuffer_T;

using VkInstance = VkInstance_T*;
using VkPhysicalDevice = VkPhysicalDevice_T*;
using VkDevice = VkDevice_T*;
using VkQueue = VkQueue_T*;
using VkCommandBuffer = VkCommandBuffer_T*;

using VkSurfaceKHR = std::uint64_t;
using VkSwapchainKHR = std::uint64_t;
using VkImage = std::uint64_t;
using VkImageView = std::uint64_t;
using VkRenderPass = std::uint64_t;
using VkFramebuffer = std::uint64_t;
using VkShaderModule = std::uint64_t;
using VkPipelineLayout = std::uint64_t;
using VkPipeline = std::uint64_t;
using VkCommandPool = std::uint64_t;
using VkSemaphore = std::uint64_t;
using VkFence = std::uint64_t;
using VkBuffer = std::uint64_t;
using VkDeviceMemory = std::uint64_t;

using PFN_vkVoidFunction = void (*)();
using PFN_vkGetInstanceProcAddr = PFN_vkVoidFunction (*)(VkInstance, const char*);

enum VkStructureType : std::uint32_t {
    VK_STRUCTURE_TYPE_APPLICATION_INFO = 0,
    VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO = 1,
    VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO = 2,
    VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO = 3,
    VK_STRUCTURE_TYPE_SUBMIT_INFO = 4,
    VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO = 5,
    VK_STRUCTURE_TYPE_FENCE_CREATE_INFO = 8,
    VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO = 9,
    VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO = 12,
    VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO = 15,
    VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO = 16,
    VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO = 18,
    VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO = 19,
    VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO = 20,
    VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO = 22,
    VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO = 23,
    VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO = 24,
    VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO = 26,
    VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO = 27,
    VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO = 28,
    VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO = 30,
    VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO = 37,
    VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO = 38,
    VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO = 39,
    VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO = 40,
    VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO = 42,
    VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO = 43,
    VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR = 1000001000,
    VK_STRUCTURE_TYPE_PRESENT_INFO_KHR = 1000001001
};

constexpr std::uint32_t VK_API_VERSION_1_0 = (1U << 22);

constexpr std::uint32_t VK_FORMAT_B8G8R8A8_UNORM = 44;
constexpr std::uint32_t VK_FORMAT_B8G8R8A8_SRGB = 50;
constexpr std::uint32_t VK_FORMAT_R32G32_SFLOAT = 103;
constexpr std::uint32_t VK_FORMAT_R32G32B32A32_SFLOAT = 109;

constexpr std::uint32_t VK_COLOR_SPACE_SRGB_NONLINEAR_KHR = 0;
constexpr std::uint32_t VK_PRESENT_MODE_MAILBOX_KHR = 1;
constexpr std::uint32_t VK_PRESENT_MODE_FIFO_KHR = 2;

constexpr VkFlags VK_QUEUE_GRAPHICS_BIT = 0x00000001;
constexpr VkFlags VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT = 0x00000010;
constexpr std::uint32_t VK_SHARING_MODE_EXCLUSIVE = 0;
constexpr std::uint32_t VK_SHARING_MODE_CONCURRENT = 1;
constexpr VkFlags VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR = 0x00000001;
constexpr std::uint32_t VK_IMAGE_VIEW_TYPE_2D = 1;
constexpr std::uint32_t VK_COMPONENT_SWIZZLE_IDENTITY = 0;
constexpr VkFlags VK_IMAGE_ASPECT_COLOR_BIT = 0x00000001;
constexpr VkFlags VK_SAMPLE_COUNT_1_BIT = 0x00000001;
constexpr std::uint32_t VK_ATTACHMENT_LOAD_OP_CLEAR = 1;
constexpr std::uint32_t VK_ATTACHMENT_LOAD_OP_DONT_CARE = 2;
constexpr std::uint32_t VK_ATTACHMENT_STORE_OP_STORE = 0;
constexpr std::uint32_t VK_ATTACHMENT_STORE_OP_DONT_CARE = 1;
constexpr std::uint32_t VK_IMAGE_LAYOUT_UNDEFINED = 0;
constexpr std::uint32_t VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL = 2;
constexpr std::uint32_t VK_IMAGE_LAYOUT_PRESENT_SRC_KHR = 1000001002;
constexpr std::uint32_t VK_PIPELINE_BIND_POINT_GRAPHICS = 0;
constexpr VkFlags VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT = 0x00000400;
constexpr VkFlags VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT = 0x00000100;
constexpr VkFlags VK_SHADER_STAGE_VERTEX_BIT = 0x00000001;
constexpr VkFlags VK_SHADER_STAGE_FRAGMENT_BIT = 0x00000010;
constexpr std::uint32_t VK_VERTEX_INPUT_RATE_VERTEX = 0;
constexpr std::uint32_t VK_PRIMITIVE_TOPOLOGY_LINE_LIST = 1;
constexpr std::uint32_t VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST = 3;
constexpr std::uint32_t VK_POLYGON_MODE_FILL = 0;
constexpr VkFlags VK_CULL_MODE_NONE = 0;
constexpr std::uint32_t VK_FRONT_FACE_CLOCKWISE = 1;
constexpr std::uint32_t VK_BLEND_FACTOR_ZERO = 0;
constexpr std::uint32_t VK_BLEND_FACTOR_ONE = 1;
constexpr std::uint32_t VK_BLEND_FACTOR_SRC_ALPHA = 6;
constexpr std::uint32_t VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA = 7;
constexpr std::uint32_t VK_BLEND_OP_ADD = 0;
constexpr VkFlags VK_COLOR_COMPONENT_RGBA = 0x0000000F;
constexpr std::uint32_t VK_LOGIC_OP_COPY = 3;
constexpr std::uint32_t VK_DYNAMIC_STATE_VIEWPORT = 0;
constexpr std::uint32_t VK_DYNAMIC_STATE_SCISSOR = 1;
constexpr VkFlags VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT = 0x00000002;
constexpr std::uint32_t VK_COMMAND_BUFFER_LEVEL_PRIMARY = 0;
constexpr VkFlags VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT = 0x00000001;
constexpr std::uint32_t VK_SUBPASS_CONTENTS_INLINE = 0;
constexpr VkFlags VK_FENCE_CREATE_SIGNALED_BIT = 0x00000001;
constexpr VkFlags VK_BUFFER_USAGE_VERTEX_BUFFER_BIT = 0x00000080;
constexpr VkFlags VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT = 0x00000002;
constexpr VkFlags VK_MEMORY_PROPERTY_HOST_COHERENT_BIT = 0x00000004;

struct VkExtent2D {
    std::uint32_t width;
    std::uint32_t height;
};

struct VkExtent3D {
    std::uint32_t width;
    std::uint32_t height;
    std::uint32_t depth;
};

struct VkOffset2D {
    std::int32_t x;
    std::int32_t y;
};

struct VkRect2D {
    VkOffset2D offset;
    VkExtent2D extent;
};

struct VkViewport {
    float x;
    float y;
    float width;
    float height;
    float minDepth;
    float maxDepth;
};

struct VkApplicationInfo {
    VkStructureType sType;
    const void* pNext;
    const char* pApplicationName;
    std::uint32_t applicationVersion;
    const char* pEngineName;
    std::uint32_t engineVersion;
    std::uint32_t apiVersion;
};

struct VkInstanceCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    const VkApplicationInfo* pApplicationInfo;
    std::uint32_t enabledLayerCount;
    const char* const* ppEnabledLayerNames;
    std::uint32_t enabledExtensionCount;
    const char* const* ppEnabledExtensionNames;
};

struct VkPhysicalDevicePropertiesHeader {
    std::uint32_t apiVersion;
    std::uint32_t driverVersion;
    std::uint32_t vendorID;
    std::uint32_t deviceID;
    std::uint32_t deviceType;
    char deviceName[256];
    std::uint8_t padding[1024];
};

struct VkQueueFamilyProperties {
    VkFlags queueFlags;
    std::uint32_t queueCount;
    std::uint32_t timestampValidBits;
    VkExtent3D minImageTransferGranularity;
};

struct VkMemoryType {
    VkFlags propertyFlags;
    std::uint32_t heapIndex;
};

struct VkMemoryHeap {
    VkDeviceSize size;
    VkFlags flags;
};

struct VkPhysicalDeviceMemoryProperties {
    std::uint32_t memoryTypeCount;
    VkMemoryType memoryTypes[32];
    std::uint32_t memoryHeapCount;
    VkMemoryHeap memoryHeaps[16];
};

struct VkDeviceQueueCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    std::uint32_t queueFamilyIndex;
    std::uint32_t queueCount;
    const float* pQueuePriorities;
};

struct VkDeviceCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    std::uint32_t queueCreateInfoCount;
    const VkDeviceQueueCreateInfo* pQueueCreateInfos;
    std::uint32_t enabledLayerCount;
    const char* const* ppEnabledLayerNames;
    std::uint32_t enabledExtensionCount;
    const char* const* ppEnabledExtensionNames;
    const void* pEnabledFeatures;
};

struct VkSurfaceCapabilitiesKHR {
    std::uint32_t minImageCount;
    std::uint32_t maxImageCount;
    VkExtent2D currentExtent;
    VkExtent2D minImageExtent;
    VkExtent2D maxImageExtent;
    std::uint32_t maxImageArrayLayers;
    VkFlags supportedTransforms;
    VkFlags currentTransform;
    VkFlags supportedCompositeAlpha;
    VkFlags supportedUsageFlags;
};

struct VkSurfaceFormatKHR {
    std::uint32_t format;
    std::uint32_t colorSpace;
};

struct VkSwapchainCreateInfoKHR {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    VkSurfaceKHR surface;
    std::uint32_t minImageCount;
    std::uint32_t imageFormat;
    std::uint32_t imageColorSpace;
    VkExtent2D imageExtent;
    std::uint32_t imageArrayLayers;
    VkFlags imageUsage;
    std::uint32_t imageSharingMode;
    std::uint32_t queueFamilyIndexCount;
    const std::uint32_t* pQueueFamilyIndices;
    VkFlags preTransform;
    VkFlags compositeAlpha;
    std::uint32_t presentMode;
    VkBool32 clipped;
    VkSwapchainKHR oldSwapchain;
};

struct VkComponentMapping {
    std::uint32_t r;
    std::uint32_t g;
    std::uint32_t b;
    std::uint32_t a;
};

struct VkImageSubresourceRange {
    VkFlags aspectMask;
    std::uint32_t baseMipLevel;
    std::uint32_t levelCount;
    std::uint32_t baseArrayLayer;
    std::uint32_t layerCount;
};

struct VkImageViewCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    VkImage image;
    std::uint32_t viewType;
    std::uint32_t format;
    VkComponentMapping components;
    VkImageSubresourceRange subresourceRange;
};

struct VkAttachmentDescription {
    VkFlags flags;
    std::uint32_t format;
    VkFlags samples;
    std::uint32_t loadOp;
    std::uint32_t storeOp;
    std::uint32_t stencilLoadOp;
    std::uint32_t stencilStoreOp;
    std::uint32_t initialLayout;
    std::uint32_t finalLayout;
};

struct VkAttachmentReference {
    std::uint32_t attachment;
    std::uint32_t layout;
};

struct VkSubpassDescription {
    VkFlags flags;
    std::uint32_t pipelineBindPoint;
    std::uint32_t inputAttachmentCount;
    const VkAttachmentReference* pInputAttachments;
    std::uint32_t colorAttachmentCount;
    const VkAttachmentReference* pColorAttachments;
    const VkAttachmentReference* pResolveAttachments;
    const VkAttachmentReference* pDepthStencilAttachment;
    std::uint32_t preserveAttachmentCount;
    const std::uint32_t* pPreserveAttachments;
};

struct VkSubpassDependency {
    std::uint32_t srcSubpass;
    std::uint32_t dstSubpass;
    VkFlags srcStageMask;
    VkFlags dstStageMask;
    VkFlags srcAccessMask;
    VkFlags dstAccessMask;
    VkFlags dependencyFlags;
};

struct VkRenderPassCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    std::uint32_t attachmentCount;
    const VkAttachmentDescription* pAttachments;
    std::uint32_t subpassCount;
    const VkSubpassDescription* pSubpasses;
    std::uint32_t dependencyCount;
    const VkSubpassDependency* pDependencies;
};

struct VkShaderModuleCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    std::size_t codeSize;
    const std::uint32_t* pCode;
};

struct VkPipelineShaderStageCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    VkFlags stage;
    VkShaderModule module;
    const char* pName;
    const void* pSpecializationInfo;
};

struct VkVertexInputBindingDescription {
    std::uint32_t binding;
    std::uint32_t stride;
    std::uint32_t inputRate;
};

struct VkVertexInputAttributeDescription {
    std::uint32_t location;
    std::uint32_t binding;
    std::uint32_t format;
    std::uint32_t offset;
};

struct VkPipelineVertexInputStateCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    std::uint32_t vertexBindingDescriptionCount;
    const VkVertexInputBindingDescription* pVertexBindingDescriptions;
    std::uint32_t vertexAttributeDescriptionCount;
    const VkVertexInputAttributeDescription* pVertexAttributeDescriptions;
};

struct VkPipelineInputAssemblyStateCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    std::uint32_t topology;
    VkBool32 primitiveRestartEnable;
};

struct VkPipelineViewportStateCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    std::uint32_t viewportCount;
    const VkViewport* pViewports;
    std::uint32_t scissorCount;
    const VkRect2D* pScissors;
};

struct VkPipelineRasterizationStateCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    VkBool32 depthClampEnable;
    VkBool32 rasterizerDiscardEnable;
    std::uint32_t polygonMode;
    VkFlags cullMode;
    std::uint32_t frontFace;
    VkBool32 depthBiasEnable;
    float depthBiasConstantFactor;
    float depthBiasClamp;
    float depthBiasSlopeFactor;
    float lineWidth;
};

struct VkPipelineMultisampleStateCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    VkFlags rasterizationSamples;
    VkBool32 sampleShadingEnable;
    float minSampleShading;
    const std::uint32_t* pSampleMask;
    VkBool32 alphaToCoverageEnable;
    VkBool32 alphaToOneEnable;
};

struct VkPipelineColorBlendAttachmentState {
    VkBool32 blendEnable;
    std::uint32_t srcColorBlendFactor;
    std::uint32_t dstColorBlendFactor;
    std::uint32_t colorBlendOp;
    std::uint32_t srcAlphaBlendFactor;
    std::uint32_t dstAlphaBlendFactor;
    std::uint32_t alphaBlendOp;
    VkFlags colorWriteMask;
};

struct VkPipelineColorBlendStateCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    VkBool32 logicOpEnable;
    std::uint32_t logicOp;
    std::uint32_t attachmentCount;
    const VkPipelineColorBlendAttachmentState* pAttachments;
    float blendConstants[4];
};

struct VkPipelineDynamicStateCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    std::uint32_t dynamicStateCount;
    const std::uint32_t* pDynamicStates;
};

struct VkPipelineLayoutCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    std::uint32_t setLayoutCount;
    const void* pSetLayouts;
    std::uint32_t pushConstantRangeCount;
    const void* pPushConstantRanges;
};

struct VkGraphicsPipelineCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    std::uint32_t stageCount;
    const VkPipelineShaderStageCreateInfo* pStages;
    const VkPipelineVertexInputStateCreateInfo* pVertexInputState;
    const VkPipelineInputAssemblyStateCreateInfo* pInputAssemblyState;
    const void* pTessellationState;
    const VkPipelineViewportStateCreateInfo* pViewportState;
    const VkPipelineRasterizationStateCreateInfo* pRasterizationState;
    const VkPipelineMultisampleStateCreateInfo* pMultisampleState;
    const void* pDepthStencilState;
    const VkPipelineColorBlendStateCreateInfo* pColorBlendState;
    const VkPipelineDynamicStateCreateInfo* pDynamicState;
    VkPipelineLayout layout;
    VkRenderPass renderPass;
    std::uint32_t subpass;
    VkPipeline basePipelineHandle;
    std::int32_t basePipelineIndex;
};

struct VkFramebufferCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    VkRenderPass renderPass;
    std::uint32_t attachmentCount;
    const VkImageView* pAttachments;
    std::uint32_t width;
    std::uint32_t height;
    std::uint32_t layers;
};

struct VkCommandPoolCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    std::uint32_t queueFamilyIndex;
};

struct VkCommandBufferAllocateInfo {
    VkStructureType sType;
    const void* pNext;
    VkCommandPool commandPool;
    std::uint32_t level;
    std::uint32_t commandBufferCount;
};

struct VkCommandBufferBeginInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    const void* pInheritanceInfo;
};

union VkClearColorValue {
    float float32[4];
    std::int32_t int32[4];
    std::uint32_t uint32[4];
};

union VkClearValue {
    VkClearColorValue color;
    struct {
        float depth;
        std::uint32_t stencil;
    } depthStencil;
};

struct VkRenderPassBeginInfo {
    VkStructureType sType;
    const void* pNext;
    VkRenderPass renderPass;
    VkFramebuffer framebuffer;
    VkRect2D renderArea;
    std::uint32_t clearValueCount;
    const VkClearValue* pClearValues;
};

struct VkSemaphoreCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
};

struct VkFenceCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
};

struct VkSubmitInfo {
    VkStructureType sType;
    const void* pNext;
    std::uint32_t waitSemaphoreCount;
    const VkSemaphore* pWaitSemaphores;
    const VkFlags* pWaitDstStageMask;
    std::uint32_t commandBufferCount;
    const VkCommandBuffer* pCommandBuffers;
    std::uint32_t signalSemaphoreCount;
    const VkSemaphore* pSignalSemaphores;
};

struct VkPresentInfoKHR {
    VkStructureType sType;
    const void* pNext;
    std::uint32_t waitSemaphoreCount;
    const VkSemaphore* pWaitSemaphores;
    std::uint32_t swapchainCount;
    const VkSwapchainKHR* pSwapchains;
    const std::uint32_t* pImageIndices;
    VkResult* pResults;
};

struct VkBufferCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    VkDeviceSize size;
    VkFlags usage;
    std::uint32_t sharingMode;
    std::uint32_t queueFamilyIndexCount;
    const std::uint32_t* pQueueFamilyIndices;
};

struct VkMemoryRequirements {
    VkDeviceSize size;
    VkDeviceSize alignment;
    std::uint32_t memoryTypeBits;
};

struct VkMemoryAllocateInfo {
    VkStructureType sType;
    const void* pNext;
    VkDeviceSize allocationSize;
    std::uint32_t memoryTypeIndex;
};

// Ponteiros de funcoes Vulkan carregados dinamicamente
struct VkApi {
    PFN_vkGetInstanceProcAddr getInstanceProcAddr = nullptr;
    VkResult (*createInstance)(const VkInstanceCreateInfo*, const void*, VkInstance*) = nullptr;
    void (*destroyInstance)(VkInstance, const void*) = nullptr;
    VkResult (*enumeratePhysicalDevices)(VkInstance, std::uint32_t*, VkPhysicalDevice*) = nullptr;
    void (*getPhysicalDeviceProperties)(VkPhysicalDevice, VkPhysicalDevicePropertiesHeader*) = nullptr;
    void (*getPhysicalDeviceQueueFamilyProperties)(VkPhysicalDevice, std::uint32_t*, VkQueueFamilyProperties*) = nullptr;
    void (*getPhysicalDeviceMemoryProperties)(VkPhysicalDevice, VkPhysicalDeviceMemoryProperties*) = nullptr;
    VkResult (*getPhysicalDeviceSurfaceSupportKHR)(VkPhysicalDevice, std::uint32_t, VkSurfaceKHR, VkBool32*) = nullptr;
    VkResult (*getPhysicalDeviceSurfaceCapabilitiesKHR)(VkPhysicalDevice, VkSurfaceKHR, VkSurfaceCapabilitiesKHR*) = nullptr;
    VkResult (*getPhysicalDeviceSurfaceFormatsKHR)(VkPhysicalDevice, VkSurfaceKHR, std::uint32_t*, VkSurfaceFormatKHR*) = nullptr;
    VkResult (*getPhysicalDeviceSurfacePresentModesKHR)(VkPhysicalDevice, VkSurfaceKHR, std::uint32_t*, std::uint32_t*) = nullptr;
    void (*destroySurfaceKHR)(VkInstance, VkSurfaceKHR, const void*) = nullptr;
    VkResult (*createDevice)(VkPhysicalDevice, const VkDeviceCreateInfo*, const void*, VkDevice*) = nullptr;
    void (*destroyDevice)(VkDevice, const void*) = nullptr;
    void (*getDeviceQueue)(VkDevice, std::uint32_t, std::uint32_t, VkQueue*) = nullptr;
    VkResult (*deviceWaitIdle)(VkDevice) = nullptr;
    VkResult (*createSwapchainKHR)(VkDevice, const VkSwapchainCreateInfoKHR*, const void*, VkSwapchainKHR*) = nullptr;
    void (*destroySwapchainKHR)(VkDevice, VkSwapchainKHR, const void*) = nullptr;
    VkResult (*getSwapchainImagesKHR)(VkDevice, VkSwapchainKHR, std::uint32_t*, VkImage*) = nullptr;
    VkResult (*acquireNextImageKHR)(VkDevice, VkSwapchainKHR, std::uint64_t, VkSemaphore, VkFence, std::uint32_t*) = nullptr;
    VkResult (*queuePresentKHR)(VkQueue, const VkPresentInfoKHR*) = nullptr;
    VkResult (*createImageView)(VkDevice, const VkImageViewCreateInfo*, const void*, VkImageView*) = nullptr;
    void (*destroyImageView)(VkDevice, VkImageView, const void*) = nullptr;
    VkResult (*createRenderPass)(VkDevice, const VkRenderPassCreateInfo*, const void*, VkRenderPass*) = nullptr;
    void (*destroyRenderPass)(VkDevice, VkRenderPass, const void*) = nullptr;
    VkResult (*createShaderModule)(VkDevice, const VkShaderModuleCreateInfo*, const void*, VkShaderModule*) = nullptr;
    void (*destroyShaderModule)(VkDevice, VkShaderModule, const void*) = nullptr;
    VkResult (*createPipelineLayout)(VkDevice, const VkPipelineLayoutCreateInfo*, const void*, VkPipelineLayout*) = nullptr;
    void (*destroyPipelineLayout)(VkDevice, VkPipelineLayout, const void*) = nullptr;
    VkResult (*createGraphicsPipelines)(VkDevice, std::uint64_t, std::uint32_t, const VkGraphicsPipelineCreateInfo*, const void*, VkPipeline*) = nullptr;
    void (*destroyPipeline)(VkDevice, VkPipeline, const void*) = nullptr;
    VkResult (*createFramebuffer)(VkDevice, const VkFramebufferCreateInfo*, const void*, VkFramebuffer*) = nullptr;
    void (*destroyFramebuffer)(VkDevice, VkFramebuffer, const void*) = nullptr;
    VkResult (*createCommandPool)(VkDevice, const VkCommandPoolCreateInfo*, const void*, VkCommandPool*) = nullptr;
    void (*destroyCommandPool)(VkDevice, VkCommandPool, const void*) = nullptr;
    VkResult (*allocateCommandBuffers)(VkDevice, const VkCommandBufferAllocateInfo*, VkCommandBuffer*) = nullptr;
    VkResult (*resetCommandBuffer)(VkCommandBuffer, VkFlags) = nullptr;
    VkResult (*beginCommandBuffer)(VkCommandBuffer, const VkCommandBufferBeginInfo*) = nullptr;
    VkResult (*endCommandBuffer)(VkCommandBuffer) = nullptr;
    void (*cmdBeginRenderPass)(VkCommandBuffer, const VkRenderPassBeginInfo*, std::uint32_t) = nullptr;
    void (*cmdEndRenderPass)(VkCommandBuffer) = nullptr;
    void (*cmdBindPipeline)(VkCommandBuffer, std::uint32_t, VkPipeline) = nullptr;
    void (*cmdSetViewport)(VkCommandBuffer, std::uint32_t, std::uint32_t, const VkViewport*) = nullptr;
    void (*cmdSetScissor)(VkCommandBuffer, std::uint32_t, std::uint32_t, const VkRect2D*) = nullptr;
    void (*cmdBindVertexBuffers)(VkCommandBuffer, std::uint32_t, std::uint32_t, const VkBuffer*, const VkDeviceSize*) = nullptr;
    void (*cmdDraw)(VkCommandBuffer, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t) = nullptr;
    VkResult (*createSemaphore)(VkDevice, const VkSemaphoreCreateInfo*, const void*, VkSemaphore*) = nullptr;
    void (*destroySemaphore)(VkDevice, VkSemaphore, const void*) = nullptr;
    VkResult (*createFence)(VkDevice, const VkFenceCreateInfo*, const void*, VkFence*) = nullptr;
    void (*destroyFence)(VkDevice, VkFence, const void*) = nullptr;
    VkResult (*waitForFences)(VkDevice, std::uint32_t, const VkFence*, VkBool32, std::uint64_t) = nullptr;
    VkResult (*resetFences)(VkDevice, std::uint32_t, const VkFence*) = nullptr;
    VkResult (*queueSubmit)(VkQueue, std::uint32_t, const VkSubmitInfo*, VkFence) = nullptr;
    VkResult (*createBuffer)(VkDevice, const VkBufferCreateInfo*, const void*, VkBuffer*) = nullptr;
    void (*destroyBuffer)(VkDevice, VkBuffer, const void*) = nullptr;
    void (*getBufferMemoryRequirements)(VkDevice, VkBuffer, VkMemoryRequirements*) = nullptr;
    VkResult (*allocateMemory)(VkDevice, const VkMemoryAllocateInfo*, const void*, VkDeviceMemory*) = nullptr;
    void (*freeMemory)(VkDevice, VkDeviceMemory, const void*) = nullptr;
    VkResult (*bindBufferMemory)(VkDevice, VkBuffer, VkDeviceMemory, VkDeviceSize) = nullptr;
    VkResult (*mapMemory)(VkDevice, VkDeviceMemory, VkDeviceSize, VkDeviceSize, VkFlags, void**) = nullptr;
    void (*unmapMemory)(VkDevice, VkDeviceMemory) = nullptr;
};

template <typename Fn>
Fn loadProc(PFN_vkGetInstanceProcAddr getter, VkInstance instance, const char* name) {
    auto fn = reinterpret_cast<Fn>(getter(instance, name));
    if (!fn) {
        throw std::runtime_error(std::string("Falha ao carregar funcao Vulkan: ") + name);
    }
    return fn;
}

// ============================================================================
// Declaracoes minimas da ABI SDL2 (carregada via dlopen("libSDL2-2.0.so.0"))
// ============================================================================
struct SDL_Window;

constexpr std::uint32_t SDL_INIT_VIDEO = 0x00000020u;
constexpr std::uint32_t SDL_WINDOWPOS_CENTERED = 0x2FFF0000u;
constexpr std::uint32_t SDL_WINDOW_RESIZABLE = 0x00000020u;
constexpr std::uint32_t SDL_WINDOW_VULKAN = 0x10000000u;
constexpr std::uint32_t SDL_QUIT = 0x100u;
constexpr std::uint32_t SDL_WINDOWEVENT = 0x200u;
constexpr std::uint32_t SDL_KEYDOWN = 0x300u;
constexpr std::uint8_t SDL_WINDOWEVENT_SIZE_CHANGED = 6u;
constexpr std::int32_t SDLK_ESCAPE = 27;

union SDL_Event {
    std::uint32_t type;
    struct {
        std::uint32_t type;
        std::uint32_t timestamp;
        std::uint32_t windowID;
        std::uint8_t event;
        std::uint8_t pad1;
        std::uint8_t pad2;
        std::uint8_t pad3;
        std::int32_t data1;
        std::int32_t data2;
    } window;
    struct {
        std::uint32_t type;
        std::uint32_t timestamp;
        std::uint32_t windowID;
        std::uint8_t state;
        std::uint8_t repeat;
        std::uint8_t pad2;
        std::uint8_t pad3;
        std::int32_t scancode;
        std::int32_t sym;
    } key;
    std::uint8_t padding[64];
};

struct SdlApi {
    void* handle = nullptr;
    int (*init)(std::uint32_t) = nullptr;
    void (*quit)() = nullptr;
    const char* (*getError)() = nullptr;
    SDL_Window* (*createWindow)(const char*, int, int, int, int, std::uint32_t) = nullptr;
    void (*destroyWindow)(SDL_Window*) = nullptr;
    int (*pollEvent)(SDL_Event*) = nullptr;
    int (*vulkanLoadLibrary)(const char*) = nullptr;
    void (*vulkanUnloadLibrary)() = nullptr;
    void* (*vulkanGetVkGetInstanceProcAddr)() = nullptr;
    int (*vulkanGetInstanceExtensions)(SDL_Window*, unsigned int*, const char**) = nullptr;
    int (*vulkanCreateSurface)(SDL_Window*, VkInstance, VkSurfaceKHR*) = nullptr;
    void (*vulkanGetDrawableSize)(SDL_Window*, int*, int*) = nullptr;
};

template <typename Fn>
Fn loadSdlSym(void* lib, const char* name) {
    auto fn = reinterpret_cast<Fn>(dlsym(lib, name));
    if (!fn) {
        throw std::runtime_error(std::string("Falha ao carregar simbolo SDL2: ") + name);
    }
    return fn;
}

SdlApi loadSdl2() {
    SdlApi sdl;
    sdl.handle = dlopen("libSDL2-2.0.so.0", RTLD_NOW);
    if (!sdl.handle) {
        throw std::runtime_error(std::string("Nao foi possivel abrir libSDL2-2.0.so.0: ") + dlerror());
    }
    sdl.init = loadSdlSym<int (*)(std::uint32_t)>(sdl.handle, "SDL_Init");
    sdl.quit = loadSdlSym<void (*)()>(sdl.handle, "SDL_Quit");
    sdl.getError = loadSdlSym<const char* (*)()>(sdl.handle, "SDL_GetError");
    sdl.createWindow = loadSdlSym<SDL_Window* (*)(const char*, int, int, int, int, std::uint32_t)>(
        sdl.handle, "SDL_CreateWindow");
    sdl.destroyWindow = loadSdlSym<void (*)(SDL_Window*)>(sdl.handle, "SDL_DestroyWindow");
    sdl.pollEvent = loadSdlSym<int (*)(SDL_Event*)>(sdl.handle, "SDL_PollEvent");
    sdl.vulkanLoadLibrary = loadSdlSym<int (*)(const char*)>(sdl.handle, "SDL_Vulkan_LoadLibrary");
    sdl.vulkanUnloadLibrary = loadSdlSym<void (*)()>(sdl.handle, "SDL_Vulkan_UnloadLibrary");
    sdl.vulkanGetVkGetInstanceProcAddr =
        loadSdlSym<void* (*)()>(sdl.handle, "SDL_Vulkan_GetVkGetInstanceProcAddr");
    sdl.vulkanGetInstanceExtensions =
        loadSdlSym<int (*)(SDL_Window*, unsigned int*, const char**)>(
            sdl.handle, "SDL_Vulkan_GetInstanceExtensions");
    sdl.vulkanCreateSurface =
        loadSdlSym<int (*)(SDL_Window*, VkInstance, VkSurfaceKHR*)>(sdl.handle, "SDL_Vulkan_CreateSurface");
    sdl.vulkanGetDrawableSize =
        loadSdlSym<void (*)(SDL_Window*, int*, int*)>(sdl.handle, "SDL_Vulkan_GetDrawableSize");
    return sdl;
}

// ============================================================================
// Shaders SPIR-V embutidos (dispensa glslc/glslangValidator externo)
// ============================================================================
// Equivalente GLSL do Vertex Shader:
//   #version 450
//   layout(location = 0) in vec2 inPosition;
//   layout(location = 1) in vec4 inColor;
//   layout(location = 0) out vec4 fragColor;
//   void main() {
//       gl_Position = vec4(inPosition, 0.0, 1.0);
//       fragColor = inColor;
//   }
constexpr std::uint32_t kVertexShaderSpv[] = {
    0x07230203u, 0x00010000u, 0x00000000u, 0x0000001cu, 0x00000000u, 0x00020011u,
    0x00000001u, 0x0003000eu, 0x00000000u, 0x00000001u, 0x0009000fu, 0x00000000u,
    0x00000014u, 0x6e69616du, 0x00000000u, 0x00000009u, 0x0000000du, 0x0000000fu,
    0x00000011u, 0x00050048u, 0x00000007u, 0x00000000u, 0x0000000bu, 0x00000000u,
    0x00030047u, 0x00000007u, 0x00000002u, 0x00040047u, 0x0000000du, 0x0000001eu,
    0x00000000u, 0x00040047u, 0x0000000fu, 0x0000001eu, 0x00000001u, 0x00040047u,
    0x00000011u, 0x0000001eu, 0x00000000u, 0x00020013u, 0x00000002u, 0x00030021u,
    0x00000003u, 0x00000002u, 0x00030016u, 0x00000004u, 0x00000020u, 0x00040017u,
    0x00000005u, 0x00000004u, 0x00000002u, 0x00040017u, 0x00000006u, 0x00000004u,
    0x00000004u, 0x0003001eu, 0x00000007u, 0x00000006u, 0x00040020u, 0x00000008u,
    0x00000003u, 0x00000007u, 0x0004003bu, 0x00000008u, 0x00000009u, 0x00000003u,
    0x00040015u, 0x0000000au, 0x00000020u, 0x00000001u, 0x0004002bu, 0x0000000au,
    0x0000000bu, 0x00000000u, 0x00040020u, 0x0000000cu, 0x00000001u, 0x00000005u,
    0x0004003bu, 0x0000000cu, 0x0000000du, 0x00000001u, 0x00040020u, 0x0000000eu,
    0x00000001u, 0x00000006u, 0x0004003bu, 0x0000000eu, 0x0000000fu, 0x00000001u,
    0x00040020u, 0x00000010u, 0x00000003u, 0x00000006u, 0x0004003bu, 0x00000010u,
    0x00000011u, 0x00000003u, 0x0004002bu, 0x00000004u, 0x00000012u, 0x00000000u,
    0x0004002bu, 0x00000004u, 0x00000013u, 0x3f800000u, 0x00050036u, 0x00000002u,
    0x00000014u, 0x00000000u, 0x00000003u, 0x000200f8u, 0x00000015u, 0x0004003du,
    0x00000005u, 0x00000016u, 0x0000000du, 0x00050051u, 0x00000004u, 0x00000017u,
    0x00000016u, 0x00000000u, 0x00050051u, 0x00000004u, 0x00000018u, 0x00000016u,
    0x00000001u, 0x00070050u, 0x00000006u, 0x00000019u, 0x00000017u, 0x00000018u,
    0x00000012u, 0x00000013u, 0x00050041u, 0x00000010u, 0x0000001au, 0x00000009u,
    0x0000000bu, 0x0003003eu, 0x0000001au, 0x00000019u, 0x0004003du, 0x00000006u,
    0x0000001bu, 0x0000000fu, 0x0003003eu, 0x00000011u, 0x0000001bu, 0x000100fdu,
    0x00010038u
};

// Equivalente GLSL do Fragment Shader:
//   #version 450
//   layout(location = 0) in vec4 fragColor;
//   layout(location = 0) out vec4 outColor;
//   void main() {
//       outColor = fragColor;
//   }
constexpr std::uint32_t kFragmentShaderSpv[] = {
    0x07230203u, 0x00010000u, 0x00000000u, 0x0000000cu, 0x00000000u, 0x00020011u,
    0x00000001u, 0x0003000eu, 0x00000000u, 0x00000001u, 0x0007000fu, 0x00000004u,
    0x00000009u, 0x6e69616du, 0x00000000u, 0x00000006u, 0x00000008u, 0x00030010u,
    0x00000009u, 0x00000007u, 0x00040047u, 0x00000006u, 0x0000001eu, 0x00000000u,
    0x00040047u, 0x00000008u, 0x0000001eu, 0x00000000u, 0x00020013u, 0x00000001u,
    0x00030021u, 0x00000002u, 0x00000001u, 0x00030016u, 0x00000003u, 0x00000020u,
    0x00040017u, 0x00000004u, 0x00000003u, 0x00000004u, 0x00040020u, 0x00000005u,
    0x00000001u, 0x00000004u, 0x0004003bu, 0x00000005u, 0x00000006u, 0x00000001u,
    0x00040020u, 0x00000007u, 0x00000003u, 0x00000004u, 0x0004003bu, 0x00000007u,
    0x00000008u, 0x00000003u, 0x00050036u, 0x00000001u, 0x00000009u, 0x00000000u,
    0x00000002u, 0x000200f8u, 0x0000000au, 0x0004003du, 0x00000004u, 0x0000000bu,
    0x00000006u, 0x0003003eu, 0x00000008u, 0x0000000bu, 0x000100fdu, 0x00010038u
};

// ============================================================================
// Geometria da cena: Letra 'A' (Ana Clara) atras + Triangulo transparente
// ============================================================================
struct Vertex {
    float x, y;
    float r, g, b, a;
};

constexpr std::uint32_t kLetterVertexCount = 22;   // 11 segmentos (wireframe da letra 'A')
constexpr std::uint32_t kTriangleVertexCount = 3;  // 1 triangulo com 90% de opacidade

/**
 * Ordem de desenho (algoritmo do pintor):
 * 1) Contorno wireframe da letra 'A' (LINE_LIST, sem preenchimento / sem area),
 *    posicionada ao lado (esquerda) e parcialmente atras do triangulo
 *    (11 segmentos = 22 vertices).
 * 2) Triangulo preenchido (TRIANGLE_LIST, alpha = 0.90, com blending)
 *    desenhado depois a direita/frente (3 vertices).
 */
std::vector<Vertex> buildSceneVertices() {
    // Cor dourado-ambar para o contorno wireframe do 'A'
    constexpr float ar1 = 1.00f, ag1 = 0.88f, ab1 = 0.25f;  // topo
    constexpr float ar2 = 1.00f, ag2 = 0.58f, ab2 = 0.15f;  // base
    constexpr float arm = 1.00f, agm = 0.75f, abm = 0.20f;  // meio / barra

    std::vector<Vertex> vertices{
        // --- Letra 'A' em wireframe (ao lado esquerdo e atras do triangulo) ---
        // Contorno externo (8 segmentos = 16 vertices)
        {-0.3400f, -0.48f, ar1, ag1, ab1, 1.0f}, {-0.6600f,  0.52f, ar2, ag2, ab2, 1.0f},
        {-0.6600f,  0.52f, ar2, ag2, ab2, 1.0f}, {-0.5200f,  0.52f, ar2, ag2, ab2, 1.0f},
        {-0.5200f,  0.52f, ar2, ag2, ab2, 1.0f}, {-0.4234f,  0.19f, arm, agm, abm, 1.0f},
        {-0.4234f,  0.19f, arm, agm, abm, 1.0f}, {-0.1366f,  0.19f, arm, agm, abm, 1.0f},
        {-0.1366f,  0.19f, arm, agm, abm, 1.0f}, {-0.0400f,  0.52f, ar2, ag2, ab2, 1.0f},
        {-0.0400f,  0.52f, ar2, ag2, ab2, 1.0f}, { 0.1000f,  0.52f, ar2, ag2, ab2, 1.0f},
        { 0.1000f,  0.52f, ar2, ag2, ab2, 1.0f}, {-0.2200f, -0.48f, ar1, ag1, ab1, 1.0f},
        {-0.2200f, -0.48f, ar1, ag1, ab1, 1.0f}, {-0.3400f, -0.48f, ar1, ag1, ab1, 1.0f},

        // Abertura triangular interna do 'A' (3 segmentos = 6 vertices)
        {-0.2800f, -0.30f, ar1, ag1, ab1, 1.0f}, {-0.3854f,  0.06f, arm, agm, abm, 1.0f},
        {-0.3854f,  0.06f, arm, agm, abm, 1.0f}, {-0.1746f,  0.06f, arm, agm, abm, 1.0f},
        {-0.1746f,  0.06f, arm, agm, abm, 1.0f}, {-0.2800f, -0.30f, ar1, ag1, ab1, 1.0f},

        // --- Triangulo principal (90% opaco, desenhado na frente) ---
        { 0.14f, -0.58f, 0.10f, 0.85f, 1.00f, 0.90f},  // topo (ciano)
        {-0.32f,  0.62f, 0.20f, 0.45f, 1.00f, 0.90f},  // base esquerda (azul)
        { 0.76f,  0.62f, 0.90f, 0.25f, 0.85f, 0.90f},  // base direita (magenta)
    };

    constexpr float kLetterOffsetX = 0.08f;
    for (std::uint32_t i = 0; i < kLetterVertexCount; ++i) {
        vertices[i].x += kLetterOffsetX;
    }
    return vertices;
}

void checkVk(VkResult res, const char* msg) {
    if (res != VK_SUCCESS) {
        throw std::runtime_error(std::string(msg) + " (VkResult=" + std::to_string(res) + ")");
    }
}

class HelloTriangleApp {
public:
    void run() {
        initWindow();
        initVulkan();
        mainLoop();
        cleanup();
    }

private:
    SdlApi sdl_{};
    SDL_Window* window_ = nullptr;
    VkApi vk_{};

    VkInstance instance_ = nullptr;
    VkSurfaceKHR surface_ = VK_NULL_HANDLE_U64;
    VkPhysicalDevice physicalDevice_ = nullptr;
    VkDevice device_ = nullptr;
    std::uint32_t graphicsFamily_ = 0;
    std::uint32_t presentFamily_ = 0;
    VkQueue graphicsQueue_ = nullptr;
    VkQueue presentQueue_ = nullptr;

    VkSwapchainKHR swapchain_ = VK_NULL_HANDLE_U64;
    std::uint32_t swapchainFormat_ = VK_FORMAT_B8G8R8A8_SRGB;
    VkExtent2D swapchainExtent_{800, 600};
    std::vector<VkImage> swapchainImages_;
    std::vector<VkImageView> swapchainImageViews_;
    std::vector<VkFramebuffer> framebuffers_;

    VkRenderPass renderPass_ = VK_NULL_HANDLE_U64;
    VkPipelineLayout pipelineLayout_ = VK_NULL_HANDLE_U64;
    VkPipeline letterWireframePipeline_ = VK_NULL_HANDLE_U64;
    VkPipeline trianglePipeline_ = VK_NULL_HANDLE_U64;

    VkCommandPool commandPool_ = VK_NULL_HANDLE_U64;
    std::vector<VkCommandBuffer> commandBuffers_;

    VkBuffer vertexBuffer_ = VK_NULL_HANDLE_U64;
    VkDeviceMemory vertexMemory_ = VK_NULL_HANDLE_U64;
    std::uint32_t vertexCount_ = 0;

    static constexpr int kMaxFramesInFlight = 2;
    std::array<VkSemaphore, kMaxFramesInFlight> imageAvailableSemaphores_{};
    std::array<VkSemaphore, kMaxFramesInFlight> renderFinishedSemaphores_{};
    std::array<VkFence, kMaxFramesInFlight> inFlightFences_{};
    std::size_t currentFrame_ = 0;
    bool framebufferResized_ = false;

    void initWindow() {
        sdl_ = loadSdl2();
        if (sdl_.init(SDL_INIT_VIDEO) != 0) {
            throw std::runtime_error(std::string("SDL_Init falhou: ") + sdl_.getError());
        }
        if (sdl_.vulkanLoadLibrary(nullptr) != 0) {
            throw std::runtime_error(std::string("SDL_Vulkan_LoadLibrary falhou: ") + sdl_.getError());
        }
        window_ = sdl_.createWindow(
            "Hello Triangle + Letra A (Vulkan Transparente)",
            static_cast<int>(SDL_WINDOWPOS_CENTERED),
            static_cast<int>(SDL_WINDOWPOS_CENTERED),
            800,
            600,
            SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE
        );
        if (!window_) {
            throw std::runtime_error(std::string("SDL_CreateWindow falhou: ") + sdl_.getError());
        }
    }

    void initVulkan() {
        vk_.getInstanceProcAddr = reinterpret_cast<PFN_vkGetInstanceProcAddr>(
            sdl_.vulkanGetVkGetInstanceProcAddr());
        if (!vk_.getInstanceProcAddr) {
            throw std::runtime_error("vkGetInstanceProcAddr nulo");
        }

        createInstance();
        loadInstanceFunctions();
        if (!sdl_.vulkanCreateSurface(window_, instance_, &surface_)) {
            throw std::runtime_error(std::string("SDL_Vulkan_CreateSurface falhou: ") + sdl_.getError());
        }
        pickPhysicalDevice();
        createLogicalDevice();
        createSwapchain();
        createImageViews();
        createRenderPass();
        createGraphicsPipeline();
        createFramebuffers();
        createCommandPool();
        createVertexBuffer();
        createCommandBuffers();
        createSyncObjects();
    }

    void createInstance() {
        vk_.createInstance = loadProc<decltype(vk_.createInstance)>(
            vk_.getInstanceProcAddr, nullptr, "vkCreateInstance");

        unsigned int extCount = 0;
        if (!sdl_.vulkanGetInstanceExtensions(window_, &extCount, nullptr)) {
            throw std::runtime_error("Falha ao consultar extensoes Vulkan da SDL2");
        }
        std::vector<const char*> extensions(extCount);
        if (!sdl_.vulkanGetInstanceExtensions(window_, &extCount, extensions.data())) {
            throw std::runtime_error("Falha ao listar extensoes Vulkan da SDL2");
        }

        VkApplicationInfo appInfo{};
        appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
        appInfo.pApplicationName = "Hello Triangle Alpha";
        appInfo.applicationVersion = 1;
        appInfo.pEngineName = "NoEngine";
        appInfo.engineVersion = 1;
        appInfo.apiVersion = VK_API_VERSION_1_0;

        VkInstanceCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
        createInfo.pApplicationInfo = &appInfo;
        createInfo.enabledExtensionCount = static_cast<std::uint32_t>(extensions.size());
        createInfo.ppEnabledExtensionNames = extensions.data();

        checkVk(vk_.createInstance(&createInfo, nullptr, &instance_), "vkCreateInstance falhou");
    }

    void loadInstanceFunctions() {
        auto g = vk_.getInstanceProcAddr;
        vk_.destroyInstance = loadProc<decltype(vk_.destroyInstance)>(g, instance_, "vkDestroyInstance");
        vk_.enumeratePhysicalDevices =
            loadProc<decltype(vk_.enumeratePhysicalDevices)>(g, instance_, "vkEnumeratePhysicalDevices");
        vk_.getPhysicalDeviceProperties =
            loadProc<decltype(vk_.getPhysicalDeviceProperties)>(g, instance_, "vkGetPhysicalDeviceProperties");
        vk_.getPhysicalDeviceQueueFamilyProperties =
            loadProc<decltype(vk_.getPhysicalDeviceQueueFamilyProperties)>(
                g, instance_, "vkGetPhysicalDeviceQueueFamilyProperties");
        vk_.getPhysicalDeviceMemoryProperties =
            loadProc<decltype(vk_.getPhysicalDeviceMemoryProperties)>(
                g, instance_, "vkGetPhysicalDeviceMemoryProperties");
        vk_.getPhysicalDeviceSurfaceSupportKHR =
            loadProc<decltype(vk_.getPhysicalDeviceSurfaceSupportKHR)>(
                g, instance_, "vkGetPhysicalDeviceSurfaceSupportKHR");
        vk_.getPhysicalDeviceSurfaceCapabilitiesKHR =
            loadProc<decltype(vk_.getPhysicalDeviceSurfaceCapabilitiesKHR)>(
                g, instance_, "vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
        vk_.getPhysicalDeviceSurfaceFormatsKHR =
            loadProc<decltype(vk_.getPhysicalDeviceSurfaceFormatsKHR)>(
                g, instance_, "vkGetPhysicalDeviceSurfaceFormatsKHR");
        vk_.getPhysicalDeviceSurfacePresentModesKHR =
            loadProc<decltype(vk_.getPhysicalDeviceSurfacePresentModesKHR)>(
                g, instance_, "vkGetPhysicalDeviceSurfacePresentModesKHR");
        vk_.destroySurfaceKHR = loadProc<decltype(vk_.destroySurfaceKHR)>(g, instance_, "vkDestroySurfaceKHR");
        vk_.createDevice = loadProc<decltype(vk_.createDevice)>(g, instance_, "vkCreateDevice");
        vk_.destroyDevice = loadProc<decltype(vk_.destroyDevice)>(g, instance_, "vkDestroyDevice");
        vk_.getDeviceQueue = loadProc<decltype(vk_.getDeviceQueue)>(g, instance_, "vkGetDeviceQueue");
        vk_.deviceWaitIdle = loadProc<decltype(vk_.deviceWaitIdle)>(g, instance_, "vkDeviceWaitIdle");
        vk_.createSwapchainKHR = loadProc<decltype(vk_.createSwapchainKHR)>(g, instance_, "vkCreateSwapchainKHR");
        vk_.destroySwapchainKHR = loadProc<decltype(vk_.destroySwapchainKHR)>(g, instance_, "vkDestroySwapchainKHR");
        vk_.getSwapchainImagesKHR =
            loadProc<decltype(vk_.getSwapchainImagesKHR)>(g, instance_, "vkGetSwapchainImagesKHR");
        vk_.acquireNextImageKHR = loadProc<decltype(vk_.acquireNextImageKHR)>(g, instance_, "vkAcquireNextImageKHR");
        vk_.queuePresentKHR = loadProc<decltype(vk_.queuePresentKHR)>(g, instance_, "vkQueuePresentKHR");
        vk_.createImageView = loadProc<decltype(vk_.createImageView)>(g, instance_, "vkCreateImageView");
        vk_.destroyImageView = loadProc<decltype(vk_.destroyImageView)>(g, instance_, "vkDestroyImageView");
        vk_.createRenderPass = loadProc<decltype(vk_.createRenderPass)>(g, instance_, "vkCreateRenderPass");
        vk_.destroyRenderPass = loadProc<decltype(vk_.destroyRenderPass)>(g, instance_, "vkDestroyRenderPass");
        vk_.createShaderModule = loadProc<decltype(vk_.createShaderModule)>(g, instance_, "vkCreateShaderModule");
        vk_.destroyShaderModule =
            loadProc<decltype(vk_.destroyShaderModule)>(g, instance_, "vkDestroyShaderModule");
        vk_.createPipelineLayout =
            loadProc<decltype(vk_.createPipelineLayout)>(g, instance_, "vkCreatePipelineLayout");
        vk_.destroyPipelineLayout =
            loadProc<decltype(vk_.destroyPipelineLayout)>(g, instance_, "vkDestroyPipelineLayout");
        vk_.createGraphicsPipelines =
            loadProc<decltype(vk_.createGraphicsPipelines)>(g, instance_, "vkCreateGraphicsPipelines");
        vk_.destroyPipeline = loadProc<decltype(vk_.destroyPipeline)>(g, instance_, "vkDestroyPipeline");
        vk_.createFramebuffer = loadProc<decltype(vk_.createFramebuffer)>(g, instance_, "vkCreateFramebuffer");
        vk_.destroyFramebuffer = loadProc<decltype(vk_.destroyFramebuffer)>(g, instance_, "vkDestroyFramebuffer");
        vk_.createCommandPool = loadProc<decltype(vk_.createCommandPool)>(g, instance_, "vkCreateCommandPool");
        vk_.destroyCommandPool = loadProc<decltype(vk_.destroyCommandPool)>(g, instance_, "vkDestroyCommandPool");
        vk_.allocateCommandBuffers =
            loadProc<decltype(vk_.allocateCommandBuffers)>(g, instance_, "vkAllocateCommandBuffers");
        vk_.resetCommandBuffer = loadProc<decltype(vk_.resetCommandBuffer)>(g, instance_, "vkResetCommandBuffer");
        vk_.beginCommandBuffer = loadProc<decltype(vk_.beginCommandBuffer)>(g, instance_, "vkBeginCommandBuffer");
        vk_.endCommandBuffer = loadProc<decltype(vk_.endCommandBuffer)>(g, instance_, "vkEndCommandBuffer");
        vk_.cmdBeginRenderPass = loadProc<decltype(vk_.cmdBeginRenderPass)>(g, instance_, "vkCmdBeginRenderPass");
        vk_.cmdEndRenderPass = loadProc<decltype(vk_.cmdEndRenderPass)>(g, instance_, "vkCmdEndRenderPass");
        vk_.cmdBindPipeline = loadProc<decltype(vk_.cmdBindPipeline)>(g, instance_, "vkCmdBindPipeline");
        vk_.cmdSetViewport = loadProc<decltype(vk_.cmdSetViewport)>(g, instance_, "vkCmdSetViewport");
        vk_.cmdSetScissor = loadProc<decltype(vk_.cmdSetScissor)>(g, instance_, "vkCmdSetScissor");
        vk_.cmdBindVertexBuffers =
            loadProc<decltype(vk_.cmdBindVertexBuffers)>(g, instance_, "vkCmdBindVertexBuffers");
        vk_.cmdDraw = loadProc<decltype(vk_.cmdDraw)>(g, instance_, "vkCmdDraw");
        vk_.createSemaphore = loadProc<decltype(vk_.createSemaphore)>(g, instance_, "vkCreateSemaphore");
        vk_.destroySemaphore = loadProc<decltype(vk_.destroySemaphore)>(g, instance_, "vkDestroySemaphore");
        vk_.createFence = loadProc<decltype(vk_.createFence)>(g, instance_, "vkCreateFence");
        vk_.destroyFence = loadProc<decltype(vk_.destroyFence)>(g, instance_, "vkDestroyFence");
        vk_.waitForFences = loadProc<decltype(vk_.waitForFences)>(g, instance_, "vkWaitForFences");
        vk_.resetFences = loadProc<decltype(vk_.resetFences)>(g, instance_, "vkResetFences");
        vk_.queueSubmit = loadProc<decltype(vk_.queueSubmit)>(g, instance_, "vkQueueSubmit");
        vk_.createBuffer = loadProc<decltype(vk_.createBuffer)>(g, instance_, "vkCreateBuffer");
        vk_.destroyBuffer = loadProc<decltype(vk_.destroyBuffer)>(g, instance_, "vkDestroyBuffer");
        vk_.getBufferMemoryRequirements =
            loadProc<decltype(vk_.getBufferMemoryRequirements)>(g, instance_, "vkGetBufferMemoryRequirements");
        vk_.allocateMemory = loadProc<decltype(vk_.allocateMemory)>(g, instance_, "vkAllocateMemory");
        vk_.freeMemory = loadProc<decltype(vk_.freeMemory)>(g, instance_, "vkFreeMemory");
        vk_.bindBufferMemory = loadProc<decltype(vk_.bindBufferMemory)>(g, instance_, "vkBindBufferMemory");
        vk_.mapMemory = loadProc<decltype(vk_.mapMemory)>(g, instance_, "vkMapMemory");
        vk_.unmapMemory = loadProc<decltype(vk_.unmapMemory)>(g, instance_, "vkUnmapMemory");
    }

    bool findQueueFamilies(VkPhysicalDevice dev, std::uint32_t& gfx, std::uint32_t& present) {
        std::uint32_t count = 0;
        vk_.getPhysicalDeviceQueueFamilyProperties(dev, &count, nullptr);
        std::vector<VkQueueFamilyProperties> families(count);
        vk_.getPhysicalDeviceQueueFamilyProperties(dev, &count, families.data());

        bool hasGfx = false;
        bool hasPresent = false;
        for (std::uint32_t i = 0; i < count; ++i) {
            if (families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) {
                gfx = i;
                hasGfx = true;
            }
            VkBool32 supported = VK_FALSE;
            vk_.getPhysicalDeviceSurfaceSupportKHR(dev, i, surface_, &supported);
            if (supported) {
                present = i;
                hasPresent = true;
            }
            if (hasGfx && hasPresent) {
                return true;
            }
        }
        return false;
    }

    void pickPhysicalDevice() {
        std::uint32_t count = 0;
        vk_.enumeratePhysicalDevices(instance_, &count, nullptr);
        if (count == 0) {
            throw std::runtime_error("Nenhuma GPU com suporte a Vulkan encontrada");
        }
        std::vector<VkPhysicalDevice> devices(count);
        vk_.enumeratePhysicalDevices(instance_, &count, devices.data());

        for (VkPhysicalDevice dev : devices) {
            std::uint32_t gfx = 0, present = 0;
            if (!findQueueFamilies(dev, gfx, present)) {
                continue;
            }
            std::uint32_t fmtCount = 0;
            vk_.getPhysicalDeviceSurfaceFormatsKHR(dev, surface_, &fmtCount, nullptr);
            std::uint32_t modeCount = 0;
            vk_.getPhysicalDeviceSurfacePresentModesKHR(dev, surface_, &modeCount, nullptr);
            if (fmtCount > 0 && modeCount > 0) {
                physicalDevice_ = dev;
                graphicsFamily_ = gfx;
                presentFamily_ = present;

                VkPhysicalDevicePropertiesHeader props{};
                vk_.getPhysicalDeviceProperties(dev, &props);
                std::cout << "GPU selecionada: " << props.deviceName << "\n";
                return;
            }
        }
        throw std::runtime_error("Nenhuma GPU compativel com swapchain encontrada");
    }

    void createLogicalDevice() {
        std::vector<std::uint32_t> uniqueFamilies{graphicsFamily_};
        if (presentFamily_ != graphicsFamily_) {
            uniqueFamilies.push_back(presentFamily_);
        }

        const float priority = 1.0f;
        std::vector<VkDeviceQueueCreateInfo> queueInfos;
        for (std::uint32_t family : uniqueFamilies) {
            VkDeviceQueueCreateInfo q{};
            q.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
            q.queueFamilyIndex = family;
            q.queueCount = 1;
            q.pQueuePriorities = &priority;
            queueInfos.push_back(q);
        }

        const char* swapchainExt = "VK_KHR_swapchain";
        VkDeviceCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
        createInfo.queueCreateInfoCount = static_cast<std::uint32_t>(queueInfos.size());
        createInfo.pQueueCreateInfos = queueInfos.data();
        createInfo.enabledExtensionCount = 1;
        createInfo.ppEnabledExtensionNames = &swapchainExt;

        checkVk(vk_.createDevice(physicalDevice_, &createInfo, nullptr, &device_), "vkCreateDevice falhou");
        vk_.getDeviceQueue(device_, graphicsFamily_, 0, &graphicsQueue_);
        vk_.getDeviceQueue(device_, presentFamily_, 0, &presentQueue_);
    }

    void createSwapchain() {
        VkSurfaceCapabilitiesKHR caps{};
        vk_.getPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice_, surface_, &caps);

        std::uint32_t fmtCount = 0;
        vk_.getPhysicalDeviceSurfaceFormatsKHR(physicalDevice_, surface_, &fmtCount, nullptr);
        std::vector<VkSurfaceFormatKHR> formats(fmtCount);
        vk_.getPhysicalDeviceSurfaceFormatsKHR(physicalDevice_, surface_, &fmtCount, formats.data());

        VkSurfaceFormatKHR chosenFormat = formats[0];
        for (const auto& f : formats) {
            if ((f.format == VK_FORMAT_B8G8R8A8_SRGB || f.format == VK_FORMAT_B8G8R8A8_UNORM) &&
                f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
                chosenFormat = f;
                break;
            }
        }

        std::uint32_t modeCount = 0;
        vk_.getPhysicalDeviceSurfacePresentModesKHR(physicalDevice_, surface_, &modeCount, nullptr);
        std::vector<std::uint32_t> modes(modeCount);
        vk_.getPhysicalDeviceSurfacePresentModesKHR(physicalDevice_, surface_, &modeCount, modes.data());

        std::uint32_t chosenMode = VK_PRESENT_MODE_FIFO_KHR;
        for (std::uint32_t m : modes) {
            if (m == VK_PRESENT_MODE_MAILBOX_KHR) {
                chosenMode = m;
                break;
            }
        }

        VkExtent2D extent = caps.currentExtent;
        if (extent.width == std::numeric_limits<std::uint32_t>::max()) {
            int w = 800, h = 600;
            sdl_.vulkanGetDrawableSize(window_, &w, &h);
            extent.width = std::clamp(static_cast<std::uint32_t>(w),
                                      caps.minImageExtent.width, caps.maxImageExtent.width);
            extent.height = std::clamp(static_cast<std::uint32_t>(h),
                                       caps.minImageExtent.height, caps.maxImageExtent.height);
        }

        std::uint32_t imageCount = caps.minImageCount + 1;
        if (caps.maxImageCount > 0 && imageCount > caps.maxImageCount) {
            imageCount = caps.maxImageCount;
        }

        const std::uint32_t families[] = {graphicsFamily_, presentFamily_};
        VkSwapchainCreateInfoKHR createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
        createInfo.surface = surface_;
        createInfo.minImageCount = imageCount;
        createInfo.imageFormat = chosenFormat.format;
        createInfo.imageColorSpace = chosenFormat.colorSpace;
        createInfo.imageExtent = extent;
        createInfo.imageArrayLayers = 1;
        createInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        if (graphicsFamily_ != presentFamily_) {
            createInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
            createInfo.queueFamilyIndexCount = 2;
            createInfo.pQueueFamilyIndices = families;
        } else {
            createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        }
        createInfo.preTransform = caps.currentTransform;
        createInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        createInfo.presentMode = chosenMode;
        createInfo.clipped = VK_TRUE;

        checkVk(vk_.createSwapchainKHR(device_, &createInfo, nullptr, &swapchain_),
                "vkCreateSwapchainKHR falhou");

        swapchainFormat_ = chosenFormat.format;
        swapchainExtent_ = extent;

        std::uint32_t actualCount = 0;
        vk_.getSwapchainImagesKHR(device_, swapchain_, &actualCount, nullptr);
        swapchainImages_.resize(actualCount);
        vk_.getSwapchainImagesKHR(device_, swapchain_, &actualCount, swapchainImages_.data());
    }

    void createImageViews() {
        swapchainImageViews_.resize(swapchainImages_.size());
        for (std::size_t i = 0; i < swapchainImages_.size(); ++i) {
            VkImageViewCreateInfo info{};
            info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
            info.image = swapchainImages_[i];
            info.viewType = VK_IMAGE_VIEW_TYPE_2D;
            info.format = swapchainFormat_;
            info.components = {
                VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY,
                VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY
            };
            info.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
            checkVk(vk_.createImageView(device_, &info, nullptr, &swapchainImageViews_[i]),
                    "vkCreateImageView falhou");
        }
    }

    void createRenderPass() {
        VkAttachmentDescription colorAttachment{};
        colorAttachment.format = swapchainFormat_;
        colorAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
        colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        colorAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        colorAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        colorAttachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

        VkAttachmentReference colorRef{};
        colorRef.attachment = 0;
        colorRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

        VkSubpassDescription subpass{};
        subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        subpass.colorAttachmentCount = 1;
        subpass.pColorAttachments = &colorRef;

        VkSubpassDependency dependency{};
        dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
        dependency.dstSubpass = 0;
        dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

        VkRenderPassCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
        info.attachmentCount = 1;
        info.pAttachments = &colorAttachment;
        info.subpassCount = 1;
        info.pSubpasses = &subpass;
        info.dependencyCount = 1;
        info.pDependencies = &dependency;

        checkVk(vk_.createRenderPass(device_, &info, nullptr, &renderPass_), "vkCreateRenderPass falhou");
    }

    VkShaderModule createShaderModule(const std::uint32_t* words, std::size_t byteSize) {
        VkShaderModuleCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        info.codeSize = byteSize;
        info.pCode = words;
        VkShaderModule mod = VK_NULL_HANDLE_U64;
        checkVk(vk_.createShaderModule(device_, &info, nullptr, &mod), "vkCreateShaderModule falhou");
        return mod;
    }

    VkPipeline createPipelineForTopology(std::uint32_t topology,
                                         VkShaderModule vertModule,
                                         VkShaderModule fragModule,
                                         bool enableAlphaBlending) {
        VkPipelineShaderStageCreateInfo stages[2]{};
        stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
        stages[0].module = vertModule;
        stages[0].pName = "main";

        stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
        stages[1].module = fragModule;
        stages[1].pName = "main";

        VkVertexInputBindingDescription binding{};
        binding.binding = 0;
        binding.stride = sizeof(Vertex);
        binding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

        VkVertexInputAttributeDescription attrs[2]{};
        attrs[0].location = 0;
        attrs[0].binding = 0;
        attrs[0].format = VK_FORMAT_R32G32_SFLOAT;
        attrs[0].offset = offsetof(Vertex, x);

        attrs[1].location = 1;
        attrs[1].binding = 0;
        attrs[1].format = VK_FORMAT_R32G32B32A32_SFLOAT;
        attrs[1].offset = offsetof(Vertex, r);

        VkPipelineVertexInputStateCreateInfo vertexInput{};
        vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
        vertexInput.vertexBindingDescriptionCount = 1;
        vertexInput.pVertexBindingDescriptions = &binding;
        vertexInput.vertexAttributeDescriptionCount = 2;
        vertexInput.pVertexAttributeDescriptions = attrs;

        VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
        inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
        inputAssembly.topology = topology;
        inputAssembly.primitiveRestartEnable = VK_FALSE;

        VkPipelineViewportStateCreateInfo viewportState{};
        viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
        viewportState.viewportCount = 1;
        viewportState.scissorCount = 1;

        VkPipelineRasterizationStateCreateInfo rasterizer{};
        rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
        rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
        rasterizer.lineWidth = 1.0f;
        rasterizer.cullMode = VK_CULL_MODE_NONE;
        rasterizer.frontFace = VK_FRONT_FACE_CLOCKWISE;

        VkPipelineMultisampleStateCreateInfo multisampling{};
        multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
        multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

        VkPipelineColorBlendAttachmentState colorBlendAttachment{};
        colorBlendAttachment.blendEnable = enableAlphaBlending ? VK_TRUE : VK_FALSE;
        colorBlendAttachment.srcColorBlendFactor =
            enableAlphaBlending ? VK_BLEND_FACTOR_SRC_ALPHA : VK_BLEND_FACTOR_ONE;
        colorBlendAttachment.dstColorBlendFactor =
            enableAlphaBlending ? VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA : VK_BLEND_FACTOR_ZERO;
        colorBlendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
        colorBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        colorBlendAttachment.dstAlphaBlendFactor =
            enableAlphaBlending ? VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA : VK_BLEND_FACTOR_ZERO;
        colorBlendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;
        colorBlendAttachment.colorWriteMask = VK_COLOR_COMPONENT_RGBA;

        VkPipelineColorBlendStateCreateInfo colorBlending{};
        colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        colorBlending.logicOpEnable = VK_FALSE;
        colorBlending.logicOp = VK_LOGIC_OP_COPY;
        colorBlending.attachmentCount = 1;
        colorBlending.pAttachments = &colorBlendAttachment;

        const std::uint32_t dynamicStates[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo dynamicState{};
        dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
        dynamicState.dynamicStateCount = 2;
        dynamicState.pDynamicStates = dynamicStates;

        VkGraphicsPipelineCreateInfo pipelineInfo{};
        pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        pipelineInfo.stageCount = 2;
        pipelineInfo.pStages = stages;
        pipelineInfo.pVertexInputState = &vertexInput;
        pipelineInfo.pInputAssemblyState = &inputAssembly;
        pipelineInfo.pViewportState = &viewportState;
        pipelineInfo.pRasterizationState = &rasterizer;
        pipelineInfo.pMultisampleState = &multisampling;
        pipelineInfo.pColorBlendState = &colorBlending;
        pipelineInfo.pDynamicState = &dynamicState;
        pipelineInfo.layout = pipelineLayout_;
        pipelineInfo.renderPass = renderPass_;
        pipelineInfo.subpass = 0;
        pipelineInfo.basePipelineIndex = -1;

        VkPipeline pipeline = VK_NULL_HANDLE_U64;
        checkVk(vk_.createGraphicsPipelines(device_, VK_NULL_HANDLE_U64, 1, &pipelineInfo, nullptr, &pipeline),
                "vkCreateGraphicsPipelines falhou");
        return pipeline;
    }

    void createGraphicsPipeline() {
        VkShaderModule vertModule = createShaderModule(kVertexShaderSpv, sizeof(kVertexShaderSpv));
        VkShaderModule fragModule = createShaderModule(kFragmentShaderSpv, sizeof(kFragmentShaderSpv));

        VkPipelineLayoutCreateInfo layoutInfo{};
        layoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        checkVk(vk_.createPipelineLayout(device_, &layoutInfo, nullptr, &pipelineLayout_),
                "vkCreatePipelineLayout falhou");

        letterWireframePipeline_ =
            createPipelineForTopology(VK_PRIMITIVE_TOPOLOGY_LINE_LIST, vertModule, fragModule, false);
        trianglePipeline_ =
            createPipelineForTopology(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, vertModule, fragModule, true);

        vk_.destroyShaderModule(device_, fragModule, nullptr);
        vk_.destroyShaderModule(device_, vertModule, nullptr);
    }

    void createFramebuffers() {
        framebuffers_.resize(swapchainImageViews_.size());
        for (std::size_t i = 0; i < swapchainImageViews_.size(); ++i) {
            VkFramebufferCreateInfo info{};
            info.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
            info.renderPass = renderPass_;
            info.attachmentCount = 1;
            info.pAttachments = &swapchainImageViews_[i];
            info.width = swapchainExtent_.width;
            info.height = swapchainExtent_.height;
            info.layers = 1;
            checkVk(vk_.createFramebuffer(device_, &info, nullptr, &framebuffers_[i]),
                    "vkCreateFramebuffer falhou");
        }
    }

    void createCommandPool() {
        VkCommandPoolCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        info.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        info.queueFamilyIndex = graphicsFamily_;
        checkVk(vk_.createCommandPool(device_, &info, nullptr, &commandPool_), "vkCreateCommandPool falhou");
    }

    std::uint32_t findMemoryType(std::uint32_t typeFilter, VkFlags properties) {
        VkPhysicalDeviceMemoryProperties memProps{};
        vk_.getPhysicalDeviceMemoryProperties(physicalDevice_, &memProps);
        for (std::uint32_t i = 0; i < memProps.memoryTypeCount; ++i) {
            if ((typeFilter & (1U << i)) &&
                (memProps.memoryTypes[i].propertyFlags & properties) == properties) {
                return i;
            }
        }
        throw std::runtime_error("Tipo de memoria Vulkan compativel nao encontrado");
    }

    void createVertexBuffer() {
        const std::vector<Vertex> vertices = buildSceneVertices();
        vertexCount_ = static_cast<std::uint32_t>(vertices.size());
        const VkDeviceSize size = static_cast<VkDeviceSize>(vertices.size() * sizeof(Vertex));

        VkBufferCreateInfo bufInfo{};
        bufInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        bufInfo.size = size;
        bufInfo.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
        bufInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        checkVk(vk_.createBuffer(device_, &bufInfo, nullptr, &vertexBuffer_), "vkCreateBuffer falhou");

        VkMemoryRequirements memReq{};
        vk_.getBufferMemoryRequirements(device_, vertexBuffer_, &memReq);

        VkMemoryAllocateInfo allocInfo{};
        allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        allocInfo.allocationSize = memReq.size;
        allocInfo.memoryTypeIndex = findMemoryType(
            memReq.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        checkVk(vk_.allocateMemory(device_, &allocInfo, nullptr, &vertexMemory_), "vkAllocateMemory falhou");
        checkVk(vk_.bindBufferMemory(device_, vertexBuffer_, vertexMemory_, 0), "vkBindBufferMemory falhou");

        void* mapped = nullptr;
        checkVk(vk_.mapMemory(device_, vertexMemory_, 0, size, 0, &mapped), "vkMapMemory falhou");
        std::memcpy(mapped, vertices.data(), static_cast<std::size_t>(size));
        vk_.unmapMemory(device_, vertexMemory_);
    }

    void createCommandBuffers() {
        commandBuffers_.resize(kMaxFramesInFlight);
        VkCommandBufferAllocateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        info.commandPool = commandPool_;
        info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        info.commandBufferCount = static_cast<std::uint32_t>(commandBuffers_.size());
        checkVk(vk_.allocateCommandBuffers(device_, &info, commandBuffers_.data()),
                "vkAllocateCommandBuffers falhou");
    }

    void createSyncObjects() {
        VkSemaphoreCreateInfo semInfo{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO, nullptr, 0};
        VkFenceCreateInfo fenceInfo{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, nullptr, VK_FENCE_CREATE_SIGNALED_BIT};
        for (int i = 0; i < kMaxFramesInFlight; ++i) {
            checkVk(vk_.createSemaphore(device_, &semInfo, nullptr, &imageAvailableSemaphores_[i]),
                    "vkCreateSemaphore falhou");
            checkVk(vk_.createSemaphore(device_, &semInfo, nullptr, &renderFinishedSemaphores_[i]),
                    "vkCreateSemaphore falhou");
            checkVk(vk_.createFence(device_, &fenceInfo, nullptr, &inFlightFences_[i]),
                    "vkCreateFence falhou");
        }
    }

    void recordCommandBuffer(VkCommandBuffer cmd, std::uint32_t imageIndex) {
        VkCommandBufferBeginInfo beginInfo{};
        beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        checkVk(vk_.beginCommandBuffer(cmd, &beginInfo), "vkBeginCommandBuffer falhou");

        VkClearValue clearColor{};
        clearColor.color.float32[0] = 0.08f;
        clearColor.color.float32[1] = 0.09f;
        clearColor.color.float32[2] = 0.14f;
        clearColor.color.float32[3] = 1.0f;

        VkRenderPassBeginInfo rpInfo{};
        rpInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        rpInfo.renderPass = renderPass_;
        rpInfo.framebuffer = framebuffers_[imageIndex];
        rpInfo.renderArea = {{0, 0}, swapchainExtent_};
        rpInfo.clearValueCount = 1;
        rpInfo.pClearValues = &clearColor;

        vk_.cmdBeginRenderPass(cmd, &rpInfo, VK_SUBPASS_CONTENTS_INLINE);

        VkViewport viewport{
            0.0f, 0.0f,
            static_cast<float>(swapchainExtent_.width),
            static_cast<float>(swapchainExtent_.height),
            0.0f, 1.0f
        };
        vk_.cmdSetViewport(cmd, 0, 1, &viewport);

        VkRect2D scissor{{0, 0}, swapchainExtent_};
        vk_.cmdSetScissor(cmd, 0, 1, &scissor);

        const VkDeviceSize offset = 0;
        vk_.cmdBindVertexBuffers(cmd, 0, 1, &vertexBuffer_, &offset);

        // 1) Letra 'A' em wireframe (sem preenchimento) atras
        vk_.cmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, letterWireframePipeline_);
        vk_.cmdDraw(cmd, kLetterVertexCount, 1, 0, 0);

        // 2) Triangulo transparente preenchido na frente
        vk_.cmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, trianglePipeline_);
        vk_.cmdDraw(cmd, kTriangleVertexCount, 1, kLetterVertexCount, 0);

        vk_.cmdEndRenderPass(cmd);
        checkVk(vk_.endCommandBuffer(cmd), "vkEndCommandBuffer falhou");
    }

    void cleanupSwapchain() {
        for (VkFramebuffer fb : framebuffers_) {
            vk_.destroyFramebuffer(device_, fb, nullptr);
        }
        framebuffers_.clear();
        for (VkImageView view : swapchainImageViews_) {
            vk_.destroyImageView(device_, view, nullptr);
        }
        swapchainImageViews_.clear();
        if (swapchain_ != VK_NULL_HANDLE_U64) {
            vk_.destroySwapchainKHR(device_, swapchain_, nullptr);
            swapchain_ = VK_NULL_HANDLE_U64;
        }
    }

    void recreateSwapchain() {
        int w = 0, h = 0;
        sdl_.vulkanGetDrawableSize(window_, &w, &h);
        if (w == 0 || h == 0) {
            return;
        }
        vk_.deviceWaitIdle(device_);
        cleanupSwapchain();
        createSwapchain();
        createImageViews();
        createFramebuffers();
    }

    void drawFrame() {
        vk_.waitForFences(device_, 1, &inFlightFences_[currentFrame_], VK_TRUE,
                          std::numeric_limits<std::uint64_t>::max());

        std::uint32_t imageIndex = 0;
        VkResult acqRes = vk_.acquireNextImageKHR(
            device_, swapchain_, std::numeric_limits<std::uint64_t>::max(),
            imageAvailableSemaphores_[currentFrame_], VK_NULL_HANDLE_U64, &imageIndex);

        if (acqRes == VK_ERROR_OUT_OF_DATE_KHR) {
            recreateSwapchain();
            return;
        }
        if (acqRes != VK_SUCCESS && acqRes != VK_SUBOPTIMAL_KHR) {
            throw std::runtime_error("Falha ao adquirir imagem da swapchain");
        }

        vk_.resetFences(device_, 1, &inFlightFences_[currentFrame_]);
        vk_.resetCommandBuffer(commandBuffers_[currentFrame_], 0);
        recordCommandBuffer(commandBuffers_[currentFrame_], imageIndex);

        const VkFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        VkSubmitInfo submitInfo{};
        submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        submitInfo.waitSemaphoreCount = 1;
        submitInfo.pWaitSemaphores = &imageAvailableSemaphores_[currentFrame_];
        submitInfo.pWaitDstStageMask = &waitStage;
        submitInfo.commandBufferCount = 1;
        submitInfo.pCommandBuffers = &commandBuffers_[currentFrame_];
        submitInfo.signalSemaphoreCount = 1;
        submitInfo.pSignalSemaphores = &renderFinishedSemaphores_[currentFrame_];

        checkVk(vk_.queueSubmit(graphicsQueue_, 1, &submitInfo, inFlightFences_[currentFrame_]),
                "vkQueueSubmit falhou");

        VkPresentInfoKHR presentInfo{};
        presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
        presentInfo.waitSemaphoreCount = 1;
        presentInfo.pWaitSemaphores = &renderFinishedSemaphores_[currentFrame_];
        presentInfo.swapchainCount = 1;
        presentInfo.pSwapchains = &swapchain_;
        presentInfo.pImageIndices = &imageIndex;

        VkResult presRes = vk_.queuePresentKHR(presentQueue_, &presentInfo);
        if (presRes == VK_ERROR_OUT_OF_DATE_KHR || presRes == VK_SUBOPTIMAL_KHR || framebufferResized_) {
            framebufferResized_ = false;
            recreateSwapchain();
        } else if (presRes != VK_SUCCESS) {
            throw std::runtime_error("Falha ao apresentar imagem na swapchain");
        }

        currentFrame_ = (currentFrame_ + 1) % kMaxFramesInFlight;
    }

    void mainLoop() {
        bool running = true;
        SDL_Event event{};
        while (running) {
            while (sdl_.pollEvent(&event)) {
                if (event.type == SDL_QUIT) {
                    running = false;
                } else if (event.type == SDL_KEYDOWN && event.key.sym == SDLK_ESCAPE) {
                    running = false;
                } else if (event.type == SDL_WINDOWEVENT &&
                           event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                    framebufferResized_ = true;
                }
            }
            drawFrame();
        }
        vk_.deviceWaitIdle(device_);
    }

    void cleanup() {
        if (device_) {
            cleanupSwapchain();
            for (int i = 0; i < kMaxFramesInFlight; ++i) {
                vk_.destroySemaphore(device_, renderFinishedSemaphores_[i], nullptr);
                vk_.destroySemaphore(device_, imageAvailableSemaphores_[i], nullptr);
                vk_.destroyFence(device_, inFlightFences_[i], nullptr);
            }
            if (vertexBuffer_ != VK_NULL_HANDLE_U64) {
                vk_.destroyBuffer(device_, vertexBuffer_, nullptr);
            }
            if (vertexMemory_ != VK_NULL_HANDLE_U64) {
                vk_.freeMemory(device_, vertexMemory_, nullptr);
            }
            if (commandPool_ != VK_NULL_HANDLE_U64) {
                vk_.destroyCommandPool(device_, commandPool_, nullptr);
            }
            if (trianglePipeline_ != VK_NULL_HANDLE_U64) {
                vk_.destroyPipeline(device_, trianglePipeline_, nullptr);
            }
            if (letterWireframePipeline_ != VK_NULL_HANDLE_U64) {
                vk_.destroyPipeline(device_, letterWireframePipeline_, nullptr);
            }
            if (pipelineLayout_ != VK_NULL_HANDLE_U64) {
                vk_.destroyPipelineLayout(device_, pipelineLayout_, nullptr);
            }
            if (renderPass_ != VK_NULL_HANDLE_U64) {
                vk_.destroyRenderPass(device_, renderPass_, nullptr);
            }
            vk_.destroyDevice(device_, nullptr);
        }
        if (surface_ != VK_NULL_HANDLE_U64 && instance_) {
            vk_.destroySurfaceKHR(instance_, surface_, nullptr);
        }
        if (instance_) {
            vk_.destroyInstance(instance_, nullptr);
        }
        if (window_) {
            sdl_.destroyWindow(window_);
        }
        if (sdl_.vulkanUnloadLibrary) {
            sdl_.vulkanUnloadLibrary();
        }
        if (sdl_.quit) {
            sdl_.quit();
        }
        if (sdl_.handle) {
            dlclose(sdl_.handle);
        }
    }
};

}  // namespace

int main() {
    try {
        HelloTriangleApp app;
        app.run();
    } catch (const std::exception& err) {
        std::cerr << "Erro: " << err.what() << "\n";
        return 1;
    }
    return 0;
}
