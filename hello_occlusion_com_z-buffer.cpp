#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <dlfcn.h>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

// ============================================================================
// Declaracoes minimas da ABI Vulkan 1.0 + SDL2 (compilacao direta sem -dev)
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
    VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO = 14,
    VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO = 15,
    VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO = 16,
    VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO = 18,
    VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO = 19,
    VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO = 20,
    VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO = 22,
    VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO = 23,
    VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO = 24,
    VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO = 25,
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
constexpr std::uint32_t VK_FORMAT_R32G32B32_SFLOAT = 106;
constexpr std::uint32_t VK_FORMAT_R32G32B32A32_SFLOAT = 109;
constexpr std::uint32_t VK_FORMAT_D32_SFLOAT = 126;

constexpr std::uint32_t VK_COLOR_SPACE_SRGB_NONLINEAR_KHR = 0;
constexpr std::uint32_t VK_PRESENT_MODE_MAILBOX_KHR = 1;
constexpr std::uint32_t VK_PRESENT_MODE_FIFO_KHR = 2;

constexpr VkFlags VK_QUEUE_GRAPHICS_BIT = 0x00000001;
constexpr std::uint32_t VK_IMAGE_TYPE_2D = 1;
constexpr std::uint32_t VK_IMAGE_TILING_OPTIMAL = 0;
constexpr VkFlags VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT = 0x00000010;
constexpr VkFlags VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT = 0x00000020;
constexpr std::uint32_t VK_SHARING_MODE_EXCLUSIVE = 0;
constexpr std::uint32_t VK_SHARING_MODE_CONCURRENT = 1;
constexpr VkFlags VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR = 0x00000001;
constexpr std::uint32_t VK_IMAGE_VIEW_TYPE_2D = 1;
constexpr std::uint32_t VK_COMPONENT_SWIZZLE_IDENTITY = 0;
constexpr VkFlags VK_IMAGE_ASPECT_COLOR_BIT = 0x00000001;
constexpr VkFlags VK_IMAGE_ASPECT_DEPTH_BIT = 0x00000002;
constexpr VkFlags VK_SAMPLE_COUNT_1_BIT = 0x00000001;
constexpr std::uint32_t VK_ATTACHMENT_LOAD_OP_CLEAR = 1;
constexpr std::uint32_t VK_ATTACHMENT_LOAD_OP_DONT_CARE = 2;
constexpr std::uint32_t VK_ATTACHMENT_STORE_OP_STORE = 0;
constexpr std::uint32_t VK_ATTACHMENT_STORE_OP_DONT_CARE = 1;
constexpr std::uint32_t VK_IMAGE_LAYOUT_UNDEFINED = 0;
constexpr std::uint32_t VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL = 2;
constexpr std::uint32_t VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL = 3;
constexpr std::uint32_t VK_IMAGE_LAYOUT_PRESENT_SRC_KHR = 1000001002;
constexpr std::uint32_t VK_PIPELINE_BIND_POINT_GRAPHICS = 0;
constexpr VkFlags VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT = 0x00000100;
constexpr VkFlags VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT = 0x00000400;
constexpr VkFlags VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT = 0x00000100;
constexpr VkFlags VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT = 0x00000400;
constexpr VkFlags VK_SHADER_STAGE_VERTEX_BIT = 0x00000001;
constexpr VkFlags VK_SHADER_STAGE_FRAGMENT_BIT = 0x00000010;
constexpr std::uint32_t VK_VERTEX_INPUT_RATE_VERTEX = 0;
constexpr std::uint32_t VK_PRIMITIVE_TOPOLOGY_LINE_LIST = 1;
constexpr std::uint32_t VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST = 3;
constexpr std::uint32_t VK_POLYGON_MODE_FILL = 0;
constexpr VkFlags VK_CULL_MODE_NONE = 0;
constexpr std::uint32_t VK_FRONT_FACE_CLOCKWISE = 1;
constexpr std::uint32_t VK_COMPARE_OP_LESS_OR_EQUAL = 3;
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
constexpr VkFlags VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT = 0x00000001;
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

struct VkImageCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    std::uint32_t imageType;
    std::uint32_t format;
    VkExtent3D extent;
    std::uint32_t mipLevels;
    std::uint32_t arrayLayers;
    VkFlags samples;
    std::uint32_t tiling;
    VkFlags usage;
    std::uint32_t sharingMode;
    std::uint32_t queueFamilyIndexCount;
    const std::uint32_t* pQueueFamilyIndices;
    std::uint32_t initialLayout;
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

struct VkStencilOpState {
    std::uint32_t failOp;
    std::uint32_t passOp;
    std::uint32_t depthFailOp;
    std::uint32_t compareOp;
    std::uint32_t compareMask;
    std::uint32_t writeMask;
    std::uint32_t reference;
};

struct VkPipelineDepthStencilStateCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    VkBool32 depthTestEnable;
    VkBool32 depthWriteEnable;
    std::uint32_t depthCompareOp;
    VkBool32 depthBoundsTestEnable;
    VkBool32 stencilTestEnable;
    VkStencilOpState front;
    VkStencilOpState back;
    float minDepthBounds;
    float maxDepthBounds;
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

struct VkPushConstantRange {
    VkFlags stageFlags;
    std::uint32_t offset;
    std::uint32_t size;
};

struct VkPipelineLayoutCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    std::uint32_t setLayoutCount;
    const void* pSetLayouts;
    std::uint32_t pushConstantRangeCount;
    const VkPushConstantRange* pPushConstantRanges;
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
    const VkPipelineDepthStencilStateCreateInfo* pDepthStencilState;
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

struct VkClearDepthStencilValue {
    float depth;
    std::uint32_t stencil;
};

union VkClearValue {
    VkClearColorValue color;
    VkClearDepthStencilValue depthStencil;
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
    VkResult (*createImage)(VkDevice, const VkImageCreateInfo*, const void*, VkImage*) = nullptr;
    void (*destroyImage)(VkDevice, VkImage, const void*) = nullptr;
    void (*getImageMemoryRequirements)(VkDevice, VkImage, VkMemoryRequirements*) = nullptr;
    VkResult (*bindImageMemory)(VkDevice, VkImage, VkDeviceMemory, VkDeviceSize) = nullptr;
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
    void (*cmdPushConstants)(VkCommandBuffer, VkPipelineLayout, VkFlags, std::uint32_t, std::uint32_t, const void*) = nullptr;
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
constexpr std::uint32_t SDL_MOUSEMOTION = 0x400u;
constexpr std::uint32_t SDL_MOUSEBUTTONDOWN = 0x401u;
constexpr std::uint32_t SDL_MOUSEBUTTONUP = 0x402u;
constexpr std::uint32_t SDL_MOUSEWHEEL = 0x403u;
constexpr std::uint8_t SDL_WINDOWEVENT_SIZE_CHANGED = 6u;
constexpr std::uint8_t SDL_BUTTON_LEFT = 1u;
constexpr std::uint32_t SDL_MOUSEWHEEL_FLIPPED = 1u;

constexpr std::int32_t SDLK_ESCAPE = 27;
constexpr std::int32_t SDLK_PLUS = 43;
constexpr std::int32_t SDLK_MINUS = 45;
constexpr std::int32_t SDLK_EQUALS = 61;
constexpr std::int32_t SDLK_c = 99;
constexpr std::int32_t SDLK_r = 114;
constexpr std::int32_t SDLK_RIGHT = (1 << 30) | 79;
constexpr std::int32_t SDLK_LEFT = (1 << 30) | 80;
constexpr std::int32_t SDLK_DOWN = (1 << 30) | 81;
constexpr std::int32_t SDLK_UP = (1 << 30) | 82;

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
    struct {
        std::uint32_t type;
        std::uint32_t timestamp;
        std::uint32_t windowID;
        std::uint32_t which;
        std::uint32_t state;
        std::int32_t x;
        std::int32_t y;
        std::int32_t xrel;
        std::int32_t yrel;
    } motion;
    struct {
        std::uint32_t type;
        std::uint32_t timestamp;
        std::uint32_t windowID;
        std::uint32_t which;
        std::uint8_t button;
        std::uint8_t state;
        std::uint8_t clicks;
        std::uint8_t padding1;
        std::int32_t x;
        std::int32_t y;
    } button;
    struct {
        std::uint32_t type;
        std::uint32_t timestamp;
        std::uint32_t windowID;
        std::uint32_t which;
        std::int32_t x;
        std::int32_t y;
        std::uint32_t direction;
        float preciseX;
        float preciseY;
    } wheel;
    std::uint8_t padding[64];
};

struct SdlApi {
    void* handle = nullptr;
    int (*init)(std::uint32_t) = nullptr;
    void (*quit)() = nullptr;
    const char* (*getError)() = nullptr;
    SDL_Window* (*createWindow)(const char*, int, int, int, int, std::uint32_t) = nullptr;
    void (*destroyWindow)(SDL_Window*) = nullptr;
    void (*setWindowTitle)(SDL_Window*, const char*) = nullptr;
    int (*pollEvent)(SDL_Event*) = nullptr;
    std::uint32_t (*getMouseState)(int*, int*) = nullptr;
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
    sdl.setWindowTitle = loadSdlSym<void (*)(SDL_Window*, const char*)>(sdl.handle, "SDL_SetWindowTitle");
    sdl.pollEvent = loadSdlSym<int (*)(SDL_Event*)>(sdl.handle, "SDL_PollEvent");
    sdl.getMouseState = loadSdlSym<std::uint32_t (*)(int*, int*)>(sdl.handle, "SDL_GetMouseState");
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
// Shaders SPIR-V embutidos (com Push Constant mat4 mvp + vec3 inPosition)
// ============================================================================
// Equivalente GLSL do Vertex Shader:
//   #version 450
//   layout(push_constant) uniform Push { mat4 mvp; } push;
//   layout(location = 0) in vec3 inPosition;
//   layout(location = 1) in vec4 inColor;
//   layout(location = 0) out vec4 fragColor;
//   void main() {
//       gl_Position = push.mvp * vec4(inPosition, 1.0);
//       fragColor = inColor;
//   }
constexpr std::uint32_t kVertexShaderSpv[] = {
    0x07230203u, 0x00010000u, 0x00000000u, 0x00000023u, 0x00000000u, 0x00020011u,
    0x00000001u, 0x0003000eu, 0x00000000u, 0x00000001u, 0x0009000fu, 0x00000000u,
    0x00000017u, 0x6e69616du, 0x00000000u, 0x00000009u, 0x00000011u, 0x00000013u,
    0x00000015u, 0x00050048u, 0x00000007u, 0x00000000u, 0x0000000bu, 0x00000000u,
    0x00030047u, 0x00000007u, 0x00000002u, 0x00040048u, 0x0000000cu, 0x00000000u,
    0x00000005u, 0x00050048u, 0x0000000cu, 0x00000000u, 0x00000023u, 0x00000000u,
    0x00050048u, 0x0000000cu, 0x00000000u, 0x00000007u, 0x00000010u, 0x00030047u,
    0x0000000cu, 0x00000002u, 0x00040047u, 0x00000011u, 0x0000001eu, 0x00000000u,
    0x00040047u, 0x00000013u, 0x0000001eu, 0x00000001u, 0x00040047u, 0x00000015u,
    0x0000001eu, 0x00000000u, 0x00020013u, 0x00000001u, 0x00030021u, 0x00000002u,
    0x00000001u, 0x00030016u, 0x00000003u, 0x00000020u, 0x00040017u, 0x00000004u,
    0x00000003u, 0x00000003u, 0x00040017u, 0x00000005u, 0x00000003u, 0x00000004u,
    0x00040018u, 0x00000006u, 0x00000005u, 0x00000004u, 0x0003001eu, 0x00000007u,
    0x00000005u, 0x00040020u, 0x00000008u, 0x00000003u, 0x00000007u, 0x0004003bu,
    0x00000008u, 0x00000009u, 0x00000003u, 0x00040015u, 0x0000000au, 0x00000020u,
    0x00000001u, 0x0004002bu, 0x0000000au, 0x0000000bu, 0x00000000u, 0x0003001eu,
    0x0000000cu, 0x00000006u, 0x00040020u, 0x0000000du, 0x00000009u, 0x0000000cu,
    0x0004003bu, 0x0000000du, 0x0000000eu, 0x00000009u, 0x00040020u, 0x0000000fu,
    0x00000009u, 0x00000006u, 0x00040020u, 0x00000010u, 0x00000001u, 0x00000004u,
    0x0004003bu, 0x00000010u, 0x00000011u, 0x00000001u, 0x00040020u, 0x00000012u,
    0x00000001u, 0x00000005u, 0x0004003bu, 0x00000012u, 0x00000013u, 0x00000001u,
    0x00040020u, 0x00000014u, 0x00000003u, 0x00000005u, 0x0004003bu, 0x00000014u,
    0x00000015u, 0x00000003u, 0x0004002bu, 0x00000003u, 0x00000016u, 0x3f800000u,
    0x00050036u, 0x00000001u, 0x00000017u, 0x00000000u, 0x00000002u, 0x000200f8u,
    0x00000018u, 0x00050041u, 0x0000000fu, 0x00000019u, 0x0000000eu, 0x0000000bu,
    0x0004003du, 0x00000006u, 0x0000001au, 0x00000019u, 0x0004003du, 0x00000004u,
    0x0000001bu, 0x00000011u, 0x00050051u, 0x00000003u, 0x0000001cu, 0x0000001bu,
    0x00000000u, 0x00050051u, 0x00000003u, 0x0000001du, 0x0000001bu, 0x00000001u,
    0x00050051u, 0x00000003u, 0x0000001eu, 0x0000001bu, 0x00000002u, 0x00070050u,
    0x00000005u, 0x0000001fu, 0x0000001cu, 0x0000001du, 0x0000001eu, 0x00000016u,
    0x00050091u, 0x00000005u, 0x00000020u, 0x0000001au, 0x0000001fu, 0x00050041u,
    0x00000014u, 0x00000021u, 0x00000009u, 0x0000000bu, 0x0003003eu, 0x00000021u,
    0x00000020u, 0x0004003du, 0x00000005u, 0x00000022u, 0x00000013u, 0x0003003eu,
    0x00000015u, 0x00000022u, 0x000100fdu, 0x00010038u
};

// Equivalente GLSL do Fragment Shader:
//   #version 450
//   layout(location = 0) in vec4 fragColor;
//   layout(location = 0) out vec4 outColor;
//   void main() { outColor = fragColor; }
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
// Algebra linear 3D para rotacao + zoom (coluna-major para GLSL mat4)
// ============================================================================
struct Vec3 {
    float x, y, z;
};

struct Mat4 {
    float m[16];  // coluna-major: m[col * 4 + row]
};

Mat4 multiplyMat4(const Mat4& a, const Mat4& b) {
    Mat4 r{};
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k) {
                sum += a.m[k * 4 + row] * b.m[col * 4 + k];
            }
            r.m[col * 4 + row] = sum;
        }
    }
    return r;
}

Mat4 makeRotationX(float rad) {
    const float c = std::cos(rad);
    const float s = std::sin(rad);
    return {{
        1.0f, 0.0f, 0.0f, 0.0f,
        0.0f,    c,    s, 0.0f,
        0.0f,   -s,    c, 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f
    }};
}

Mat4 makeRotationY(float rad) {
    const float c = std::cos(rad);
    const float s = std::sin(rad);
    return {{
           c, 0.0f,   -s, 0.0f,
        0.0f, 1.0f, 0.0f, 0.0f,
           s, 0.0f,    c, 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f
    }};
}

/**
 * Projecao perspectiva Vulkan (NDC x,y em [-1,1] com y para baixo, z em [0,1]).
 * Mantem z monotonicamente crescente e proporcional ao zoom apenas em X/Y,
 * evitando recorte nos planos near/far durante zoom intenso ou rotacao 360.
 */
Mat4 buildMvpMatrix(float pitchRad, float yawRad, float zoom, float aspect,
                    float panX, float panY) {
    const Mat4 proj{{
        zoom / aspect, 0.0f,          0.0f,          0.0f,
        0.0f,          zoom,          0.0f,          0.0f,
        panX / 3.2f,   panY / 3.2f,   0.35f,  1.0f / 3.2f,
        panX,          panY,          0.50f,         1.0f
    }};
    const Mat4 rot = multiplyMat4(makeRotationY(yawRad), makeRotationX(pitchRad));
    return multiplyMat4(proj, rot);
}

struct ProjectedPoint {
    float x;
    float y;
    float depth;
};

bool projectPoint(const Mat4& mvp, const Vec3& point, ProjectedPoint& projected) {
    const float clipX = mvp.m[0] * point.x + mvp.m[4] * point.y +
                        mvp.m[8] * point.z + mvp.m[12];
    const float clipY = mvp.m[1] * point.x + mvp.m[5] * point.y +
                        mvp.m[9] * point.z + mvp.m[13];
    const float clipZ = mvp.m[2] * point.x + mvp.m[6] * point.y +
                        mvp.m[10] * point.z + mvp.m[14];
    const float clipW = mvp.m[3] * point.x + mvp.m[7] * point.y +
                        mvp.m[11] * point.z + mvp.m[15];
    if (clipW <= 1e-6f) {
        return false;
    }

    projected = {clipX / clipW, clipY / clipW, clipZ / clipW};
    return true;
}

const char* classifyPointAgainstTriangle(const Vec3& point,
                                         const std::array<Vec3, 3>& triangle,
                                         const Mat4& mvp) {
    ProjectedPoint projectedPoint{};
    std::array<ProjectedPoint, 3> projectedTriangle{};
    if (!projectPoint(mvp, point, projectedPoint)) {
        return "fora";
    }
    for (std::size_t i = 0; i < triangle.size(); ++i) {
        if (!projectPoint(mvp, triangle[i], projectedTriangle[i])) {
            return "fora";
        }
    }

    if (projectedPoint.x < -1.0f || projectedPoint.x > 1.0f ||
        projectedPoint.y < -1.0f || projectedPoint.y > 1.0f ||
        projectedPoint.depth < 0.0f || projectedPoint.depth > 1.0f) {
        return "fora";
    }

    const auto& a = projectedTriangle[0];
    const auto& b = projectedTriangle[1];
    const auto& c = projectedTriangle[2];
    const float denominator = (b.y - c.y) * (a.x - c.x) +
                              (c.x - b.x) * (a.y - c.y);
    if (std::abs(denominator) <= 1e-7f) {
        return "fora";
    }

    const float weightA = ((b.y - c.y) * (projectedPoint.x - c.x) +
                           (c.x - b.x) * (projectedPoint.y - c.y)) / denominator;
    const float weightB = ((c.y - a.y) * (projectedPoint.x - c.x) +
                           (a.x - c.x) * (projectedPoint.y - c.y)) / denominator;
    const float weightC = 1.0f - weightA - weightB;
    constexpr float edgeTolerance = 1e-5f;
    if (weightA < -edgeTolerance || weightB < -edgeTolerance || weightC < -edgeTolerance) {
        return "fora";
    }

    const float triangleDepth = weightA * a.depth + weightB * b.depth + weightC * c.depth;
    return projectedPoint.depth <= triangleDepth + edgeTolerance ? "frente" : "trás";
}

// ============================================================================
// Avaliacao NURBS (Cox-de Boor) + Tesselacao Adaptativa de Splines
// ============================================================================
struct ControlPoint {
    float x, y, z;
    float w;  // peso racional
};

struct ColorRGBA {
    float r, g, b, a;
};

struct NurbsCurve {
    int degree = 3;
    std::vector<ControlPoint> controlPoints;
    std::vector<float> knots;
    ColorRGBA startColor{};
    ColorRGBA endColor{};
};

/** Constroi vetor de nos clamped uniforme em [0, 1] para n+1 pontos e grau p. */
std::vector<float> makeClampedUniformKnots(int numControlPoints, int degree) {
    const int n = numControlPoints - 1;
    const int m = n + degree + 1;
    std::vector<float> knots(static_cast<std::size_t>(m + 1), 0.0f);
    const int interior = m - 2 * degree;
    for (int i = 0; i <= m; ++i) {
        if (i <= degree) {
            knots[static_cast<std::size_t>(i)] = 0.0f;
        } else if (i >= m - degree) {
            knots[static_cast<std::size_t>(i)] = 1.0f;
        } else {
            knots[static_cast<std::size_t>(i)] =
                static_cast<float>(i - degree) / static_cast<float>(interior);
        }
    }
    return knots;
}

/** Calcula a funcao base B-spline N_{i,p}(u) pelo algoritmo de Cox-de Boor. */
float basisCoxDeBoor(int i, int p, float u, const std::vector<float>& knots, int numCtrlPts) {
    if (p == 0) {
        const float u0 = knots[static_cast<std::size_t>(i)];
        const float u1 = knots[static_cast<std::size_t>(i + 1)];
        const bool isLastSpan = (i == numCtrlPts - 1) && (u >= 1.0f - 1e-6f);
        return ((u >= u0 && u < u1) || (isLastSpan && u <= u1)) ? 1.0f : 0.0f;
    }

    const float denom1 = knots[static_cast<std::size_t>(i + p)] - knots[static_cast<std::size_t>(i)];
    const float denom2 = knots[static_cast<std::size_t>(i + p + 1)] - knots[static_cast<std::size_t>(i + 1)];

    float term1 = 0.0f;
    if (denom1 > 1e-7f) {
        term1 = ((u - knots[static_cast<std::size_t>(i)]) / denom1) *
                basisCoxDeBoor(i, p - 1, u, knots, numCtrlPts);
    }

    float term2 = 0.0f;
    if (denom2 > 1e-7f) {
        term2 = ((knots[static_cast<std::size_t>(i + p + 1)] - u) / denom2) *
                basisCoxDeBoor(i + 1, p - 1, u, knots, numCtrlPts);
    }
    return term1 + term2;
}

/** Avalia ponto 3D da curva NURBS racional em u in [0, 1]. */
Vec3 evaluateNurbs(const NurbsCurve& curve, float u) {
    const int n = static_cast<int>(curve.controlPoints.size());
    float wx = 0.0f;
    float wy = 0.0f;
    float wz = 0.0f;
    float wSum = 0.0f;

    for (int i = 0; i < n; ++i) {
        const float basis = basisCoxDeBoor(i, curve.degree, u, curve.knots, n);
        if (basis <= 0.0f) {
            continue;
        }
        const auto& cp = curve.controlPoints[static_cast<std::size_t>(i)];
        const float wb = basis * cp.w;
        wx += wb * cp.x;
        wy += wb * cp.y;
        wz += wb * cp.z;
        wSum += wb;
    }

    if (wSum <= 1e-7f) {
        const auto& last = curve.controlPoints.back();
        return {last.x, last.y, last.z};
    }
    return {wx / wSum, wy / wSum, wz / wSum};
}

/** Distancia perpendicular de um ponto M ao segmento AB em 3D. */
float distancePointToSegment(const Vec3& m, const Vec3& a, const Vec3& b) {
    const float abx = b.x - a.x;
    const float aby = b.y - a.y;
    const float abz = b.z - a.z;
    const float lenSq = abx * abx + aby * aby + abz * abz;
    if (lenSq <= 1e-12f) {
        const float dx = m.x - a.x;
        const float dy = m.y - a.y;
        const float dz = m.z - a.z;
        return std::sqrt(dx * dx + dy * dy + dz * dz);
    }
    const float t = std::clamp(
        ((m.x - a.x) * abx + (m.y - a.y) * aby + (m.z - a.z) * abz) / lenSq, 0.0f, 1.0f);
    const float px = a.x + t * abx;
    const float py = a.y + t * aby;
    const float pz = a.z + t * abz;
    const float dx = m.x - px;
    const float dy = m.y - py;
    const float dz = m.z - pz;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

struct Vertex {
    float x, y, z;
    float r, g, b, a;
};

ColorRGBA lerpColor(const ColorRGBA& a, const ColorRGBA& b, float t) {
    return {
        a.r + (b.r - a.r) * t,
        a.g + (b.g - a.g) * t,
        a.b + (b.b - a.b) * t,
        a.a + (b.a - a.a) * t
    };
}

/**
 * Subdivisao adaptativa da spline NURBS em espaco de tela:
 * Refina recursivamente intervalos [u0, u1] quando o desvio da corda
 * (avaliado no ponto medio e nos quartos para evitar falsos negativos em curvas em S)
 * excede a tolerancia em pixels considerando o zoom atual.
 */
void subdivideNurbsAdaptive(const NurbsCurve& curve,
                            float u0,
                            float u1,
                            const Vec3& p0,
                            const Vec3& p1,
                            int depth,
                            float pixelScale,
                            std::vector<Vertex>& outLineVertices) {
    constexpr int kMinDepth = 2;
    constexpr int kMaxDepth = 10;
    constexpr float kPixelTolerance = 0.65f;

    const float um = 0.5f * (u0 + u1);
    const Vec3 pm = evaluateNurbs(curve, um);
    const Vec3 pq1 = evaluateNurbs(curve, 0.75f * u0 + 0.25f * u1);
    const Vec3 pq3 = evaluateNurbs(curve, 0.25f * u0 + 0.75f * u1);

    const float maxDeviationWorld = std::max({
        distancePointToSegment(pm, p0, p1),
        distancePointToSegment(pq1, p0, p1),
        distancePointToSegment(pq3, p0, p1)
    });
    const float errorPx = maxDeviationWorld * pixelScale;

    if ((depth < kMinDepth || errorPx > kPixelTolerance) && depth < kMaxDepth) {
        subdivideNurbsAdaptive(curve, u0, um, p0, pm, depth + 1, pixelScale, outLineVertices);
        subdivideNurbsAdaptive(curve, um, u1, pm, p1, depth + 1, pixelScale, outLineVertices);
        return;
    }

    const ColorRGBA c0 = lerpColor(curve.startColor, curve.endColor, u0);
    const ColorRGBA c1 = lerpColor(curve.startColor, curve.endColor, u1);
    outLineVertices.push_back({p0.x, p0.y, p0.z, c0.r, c0.g, c0.b, c0.a});
    outLineVertices.push_back({p1.x, p1.y, p1.z, c1.r, c1.g, c1.b, c1.a});
}

/** Define as curvas NURBS para as letras 'A' (curva) e 'V' (curva) ao lado. */
std::vector<NurbsCurve> buildLetterNurbsCurves() {
    std::vector<NurbsCurve> curves;
    constexpr float zLetters = 0.16f;

    const ColorRGBA goldTop{1.00f, 0.90f, 0.28f, 1.0f};
    const ColorRGBA goldBot{1.00f, 0.55f, 0.14f, 1.0f};
    const ColorRGBA coralTop{1.00f, 0.48f, 0.60f, 1.0f};
    const ColorRGBA coralBot{1.00f, 0.80f, 0.30f, 1.0f};

    // 1) Letra 'A' curva (arco suave com pontas enroladas, a esquerda e atras do triangulo)
    {
        NurbsCurve arch;
        arch.degree = 3;
        arch.controlPoints = {
            {-0.78f,  0.34f, zLetters, 1.0f},
            {-0.68f,  0.54f, zLetters, 1.5f},
            {-0.54f,  0.20f, zLetters, 1.0f},
            {-0.49f, -0.34f, zLetters, 1.2f},
            {-0.42f, -0.58f, zLetters, 2.2f},  // apice arredondado da letra A
            {-0.35f, -0.34f, zLetters, 1.2f},
            {-0.30f,  0.20f, zLetters, 1.0f},
            {-0.16f,  0.54f, zLetters, 1.5f},
            {-0.06f,  0.34f, zLetters, 1.0f}
        };
        arch.knots = makeClampedUniformKnots(static_cast<int>(arch.controlPoints.size()), arch.degree);
        arch.startColor = goldBot;
        arch.endColor = goldTop;
        curves.push_back(std::move(arch));
    }

    // 2) Barra curva em S da letra 'A'
    {
        NurbsCurve crossbar;
        crossbar.degree = 3;
        crossbar.controlPoints = {
            {-0.64f,  0.14f, zLetters, 1.0f},
            {-0.52f,  0.00f, zLetters, 1.4f},
            {-0.42f,  0.10f, zLetters, 1.0f},
            {-0.30f,  0.20f, zLetters, 1.4f},
            {-0.18f,  0.06f, zLetters, 1.0f}
        };
        crossbar.knots = makeClampedUniformKnots(
            static_cast<int>(crossbar.controlPoints.size()), crossbar.degree);
        crossbar.startColor = goldTop;
        crossbar.endColor = goldBot;
        curves.push_back(std::move(crossbar));
    }

    // 3) Letra 'V' curva ao lado de 'A' (curva NURBS caligrafica com base arredondada)
    {
        NurbsCurve vCurve;
        vCurve.degree = 2;
        vCurve.controlPoints = {
            {-0.02f, -0.32f, zLetters, 1.0f},
            { 0.32f,  0.58f, zLetters, 2.2f},
            { 0.66f, -0.32f, zLetters, 1.0f}
        };
        vCurve.knots = makeClampedUniformKnots(static_cast<int>(vCurve.controlPoints.size()), vCurve.degree);
        vCurve.startColor = coralTop;
        vCurve.endColor = coralBot;
        curves.push_back(std::move(vCurve));
    }

    return curves;
}

constexpr std::uint32_t kTriangleVertexCount = 3;
constexpr std::array<Vec3, 3> kTrianglePositions{{
    {0.04f, -0.58f, -0.14f},
    {-0.46f, 0.60f, -0.14f},
    {0.58f, 0.60f, -0.14f}
}};
constexpr std::size_t kMaxSplineLineVertices = 16384;
constexpr std::size_t kMaxControlLineVertices = 256;

struct SceneGeometry {
    std::vector<Vertex> vertices;
    std::uint32_t splineVertexCount = 0;
    std::uint32_t controlVertexCount = 0;
    std::uint32_t triangleOffset = 0;
};

/**
 * Monta o buffer unificado da cena:
 * [0 .. splineVertexCount): segmentos adaptativos das curvas NURBS ('A' e 'V')
 * [splineVertexCount .. +controlVertexCount): poligono de controle das NURBS
 * [triangleOffset .. +3): triangulo na frente com 90% de opacidade
 */
SceneGeometry buildSceneGeometry(const std::vector<NurbsCurve>& curves,
                                 float zoom,
                                 std::uint32_t viewportWidth,
                                 std::uint32_t viewportHeight) {
    SceneGeometry geo;
    const float minDim = static_cast<float>(std::min(viewportWidth, viewportHeight));
    const float pixelScale = std::max(0.1f, zoom) * 0.5f * minDim;

    for (const auto& curve : curves) {
        const Vec3 pStart = evaluateNurbs(curve, 0.0f);
        const Vec3 pEnd = evaluateNurbs(curve, 1.0f);
        std::vector<Vertex> curveVerts;
        subdivideNurbsAdaptive(curve, 0.0f, 1.0f, pStart, pEnd, 0, pixelScale, curveVerts);

        if (geo.vertices.size() + curveVerts.size() <= kMaxSplineLineVertices) {
            geo.vertices.insert(geo.vertices.end(), curveVerts.begin(), curveVerts.end());
        }
    }
    geo.splineVertexCount = static_cast<std::uint32_t>(geo.vertices.size());

    // Poligono de controle (visivel ao pressionar 'C')
    for (const auto& curve : curves) {
        for (std::size_t i = 0; i + 1 < curve.controlPoints.size(); ++i) {
            if (geo.controlVertexCount + 2 > kMaxControlLineVertices) {
                break;
            }
            const auto& a = curve.controlPoints[i];
            const auto& b = curve.controlPoints[i + 1];
            geo.vertices.push_back({a.x, a.y, a.z, 0.55f, 0.65f, 0.80f, 0.45f});
            geo.vertices.push_back({b.x, b.y, b.z, 0.55f, 0.65f, 0.80f, 0.45f});
            geo.controlVertexCount += 2;
        }
    }

    // Triangulo na frente (z = -0.14) com 90% de opacidade (alpha = 0.90)
    geo.triangleOffset = static_cast<std::uint32_t>(geo.vertices.size());
    constexpr float zTri = -0.14f;
    geo.vertices.push_back({ 0.04f, -0.58f, zTri, 0.10f, 0.85f, 1.00f, 0.90f});
    geo.vertices.push_back({-0.46f,  0.60f, zTri, 0.20f, 0.45f, 1.00f, 0.90f});
    geo.vertices.push_back({ 0.58f,  0.60f, zTri, 0.90f, 0.25f, 0.85f, 0.90f});

    return geo;
}

void checkVk(VkResult res, const char* msg) {
    if (res != VK_SUCCESS) {
        throw std::runtime_error(std::string(msg) + " (VkResult=" + std::to_string(res) + ")");
    }
}

class HelloNurbsApp {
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
    VkExtent2D swapchainExtent_{960, 700};
    std::vector<VkImage> swapchainImages_;
    std::vector<VkImageView> swapchainImageViews_;

    VkImage depthImage_ = VK_NULL_HANDLE_U64;
    VkDeviceMemory depthMemory_ = VK_NULL_HANDLE_U64;
    VkImageView depthImageView_ = VK_NULL_HANDLE_U64;
    std::vector<VkFramebuffer> framebuffers_;

    VkRenderPass renderPass_ = VK_NULL_HANDLE_U64;
    VkPipelineLayout pipelineLayout_ = VK_NULL_HANDLE_U64;
    VkPipeline splinePipeline_ = VK_NULL_HANDLE_U64;
    VkPipeline trianglePipeline_ = VK_NULL_HANDLE_U64;

    VkCommandPool commandPool_ = VK_NULL_HANDLE_U64;
    std::vector<VkCommandBuffer> commandBuffers_;

    VkBuffer vertexBuffer_ = VK_NULL_HANDLE_U64;
    VkDeviceMemory vertexMemory_ = VK_NULL_HANDLE_U64;
    void* mappedVertexMemory_ = nullptr;

    static constexpr int kMaxFramesInFlight = 2;
    std::array<VkSemaphore, kMaxFramesInFlight> imageAvailableSemaphores_{};
    std::array<VkSemaphore, kMaxFramesInFlight> renderFinishedSemaphores_{};
    std::array<VkFence, kMaxFramesInFlight> inFlightFences_{};
    std::size_t currentFrame_ = 0;
    bool framebufferResized_ = false;

    // Estado de interacao + tesselacao adaptativa NURBS
    std::vector<NurbsCurve> curves_;
    SceneGeometry scene_{};
    float yawRad_ = 0.0f;
    float pitchRad_ = 0.0f;
    float zoom_ = 1.0f;
    float panX_ = 0.0f;
    float panY_ = 0.0f;
    bool dragging_ = false;
    bool showControlPolygon_ = false;
    bool geometryDirty_ = true;

    void initWindow() {
        sdl_ = loadSdl2();
        if (sdl_.init(SDL_INIT_VIDEO) != 0) {
            throw std::runtime_error(std::string("SDL_Init falhou: ") + sdl_.getError());
        }
        if (sdl_.vulkanLoadLibrary(nullptr) != 0) {
            throw std::runtime_error(std::string("SDL_Vulkan_LoadLibrary falhou: ") + sdl_.getError());
        }
        window_ = sdl_.createWindow(
            "Hello NURBS (AV) - Vulkan",
            static_cast<int>(SDL_WINDOWPOS_CENTERED),
            static_cast<int>(SDL_WINDOWPOS_CENTERED),
            960,
            700,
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
        createDepthResources();
        createRenderPass();
        createGraphicsPipelines();
        createFramebuffers();
        createCommandPool();
        createVertexBuffer();
        curves_ = buildLetterNurbsCurves();
        updateAdaptiveGeometry();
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
        appInfo.pApplicationName = "Hello NURBS Adaptive Splines";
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
        vk_.createImage = loadProc<decltype(vk_.createImage)>(g, instance_, "vkCreateImage");
        vk_.destroyImage = loadProc<decltype(vk_.destroyImage)>(g, instance_, "vkDestroyImage");
        vk_.getImageMemoryRequirements =
            loadProc<decltype(vk_.getImageMemoryRequirements)>(g, instance_, "vkGetImageMemoryRequirements");
        vk_.bindImageMemory = loadProc<decltype(vk_.bindImageMemory)>(g, instance_, "vkBindImageMemory");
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
        vk_.cmdPushConstants = loadProc<decltype(vk_.cmdPushConstants)>(g, instance_, "vkCmdPushConstants");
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
                std::cout << "Controles: Arrastar mouse/Setas = Girar | Scroll/+/- = Zoom | "
                          << "C = Poligono de controle | R = Resetar | ESC = Sair\n";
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
            int w = 960, h = 700;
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

    void createDepthResources() {
        VkImageCreateInfo imgInfo{};
        imgInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
        imgInfo.imageType = VK_IMAGE_TYPE_2D;
        imgInfo.format = VK_FORMAT_D32_SFLOAT;
        imgInfo.extent = {swapchainExtent_.width, swapchainExtent_.height, 1};
        imgInfo.mipLevels = 1;
        imgInfo.arrayLayers = 1;
        imgInfo.samples = VK_SAMPLE_COUNT_1_BIT;
        imgInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
        imgInfo.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
        imgInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        imgInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        checkVk(vk_.createImage(device_, &imgInfo, nullptr, &depthImage_), "vkCreateImage (depth) falhou");

        VkMemoryRequirements memReq{};
        vk_.getImageMemoryRequirements(device_, depthImage_, &memReq);
        VkMemoryAllocateInfo allocInfo{};
        allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        allocInfo.allocationSize = memReq.size;
        allocInfo.memoryTypeIndex = findMemoryType(memReq.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        checkVk(vk_.allocateMemory(device_, &allocInfo, nullptr, &depthMemory_), "vkAllocateMemory (depth) falhou");
        checkVk(vk_.bindImageMemory(device_, depthImage_, depthMemory_, 0), "vkBindImageMemory (depth) falhou");

        VkImageViewCreateInfo viewInfo{};
        viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        viewInfo.image = depthImage_;
        viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        viewInfo.format = VK_FORMAT_D32_SFLOAT;
        viewInfo.subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1};
        checkVk(vk_.createImageView(device_, &viewInfo, nullptr, &depthImageView_),
                "vkCreateImageView (depth) falhou");
    }

    void createRenderPass() {
        VkAttachmentDescription attachments[2]{};
        attachments[0].format = swapchainFormat_;
        attachments[0].samples = VK_SAMPLE_COUNT_1_BIT;
        attachments[0].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        attachments[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        attachments[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        attachments[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        attachments[0].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        attachments[0].finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

        attachments[1].format = VK_FORMAT_D32_SFLOAT;
        attachments[1].samples = VK_SAMPLE_COUNT_1_BIT;
        attachments[1].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        attachments[1].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        attachments[1].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        attachments[1].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        attachments[1].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        attachments[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

        VkAttachmentReference colorRef{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
        VkAttachmentReference depthRef{1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};

        VkSubpassDescription subpass{};
        subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        subpass.colorAttachmentCount = 1;
        subpass.pColorAttachments = &colorRef;
        subpass.pDepthStencilAttachment = &depthRef;

        VkSubpassDependency dependency{};
        dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
        dependency.dstSubpass = 0;
        dependency.srcStageMask =
            VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
        dependency.dstStageMask =
            VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
        dependency.dstAccessMask =
            VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

        VkRenderPassCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
        info.attachmentCount = 2;
        info.pAttachments = attachments;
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
                                         bool depthWrite,
                                         VkShaderModule vertModule,
                                         VkShaderModule fragModule) {
        VkPipelineShaderStageCreateInfo stages[2]{};
        stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
        stages[0].module = vertModule;
        stages[0].pName = "main";

        stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
        stages[1].module = fragModule;
        stages[1].pName = "main";

        VkVertexInputBindingDescription binding{0, sizeof(Vertex), VK_VERTEX_INPUT_RATE_VERTEX};
        VkVertexInputAttributeDescription attrs[2]{
            {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, x)},
            {1, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(Vertex, r)}
        };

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

        VkPipelineDepthStencilStateCreateInfo depthStencil{};
        depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
        depthStencil.depthTestEnable = VK_TRUE;
        depthStencil.depthWriteEnable = depthWrite ? VK_TRUE : VK_FALSE;
        depthStencil.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;

        VkPipelineColorBlendAttachmentState colorBlendAttachment{};
        colorBlendAttachment.blendEnable = VK_TRUE;
        colorBlendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        colorBlendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        colorBlendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
        colorBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        colorBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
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
        pipelineInfo.pDepthStencilState = &depthStencil;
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

    void createGraphicsPipelines() {
        VkShaderModule vertModule = createShaderModule(kVertexShaderSpv, sizeof(kVertexShaderSpv));
        VkShaderModule fragModule = createShaderModule(kFragmentShaderSpv, sizeof(kFragmentShaderSpv));

        VkPushConstantRange pushRange{};
        pushRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
        pushRange.offset = 0;
        pushRange.size = sizeof(Mat4);

        VkPipelineLayoutCreateInfo layoutInfo{};
        layoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        layoutInfo.pushConstantRangeCount = 1;
        layoutInfo.pPushConstantRanges = &pushRange;
        checkVk(vk_.createPipelineLayout(device_, &layoutInfo, nullptr, &pipelineLayout_),
                "vkCreatePipelineLayout falhou");

        splinePipeline_ = createPipelineForTopology(
            VK_PRIMITIVE_TOPOLOGY_LINE_LIST, true, vertModule, fragModule);
        trianglePipeline_ = createPipelineForTopology(
            VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, false, vertModule, fragModule);

        vk_.destroyShaderModule(device_, fragModule, nullptr);
        vk_.destroyShaderModule(device_, vertModule, nullptr);
    }

    void createFramebuffers() {
        framebuffers_.resize(swapchainImageViews_.size());
        for (std::size_t i = 0; i < swapchainImageViews_.size(); ++i) {
            const VkImageView attachments[] = {swapchainImageViews_[i], depthImageView_};
            VkFramebufferCreateInfo info{};
            info.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
            info.renderPass = renderPass_;
            info.attachmentCount = 2;
            info.pAttachments = attachments;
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

    void createVertexBuffer() {
        const VkDeviceSize capacity = static_cast<VkDeviceSize>(
            (kMaxSplineLineVertices + kMaxControlLineVertices + kTriangleVertexCount) * sizeof(Vertex));

        VkBufferCreateInfo bufInfo{};
        bufInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        bufInfo.size = capacity;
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
        checkVk(vk_.mapMemory(device_, vertexMemory_, 0, capacity, 0, &mappedVertexMemory_),
                "vkMapMemory falhou");
    }

    void updateAdaptiveGeometry() {
        vk_.deviceWaitIdle(device_);
        scene_ = buildSceneGeometry(curves_, zoom_, swapchainExtent_.width, swapchainExtent_.height);
        std::memcpy(mappedVertexMemory_, scene_.vertices.data(),
                    scene_.vertices.size() * sizeof(Vertex));
        geometryDirty_ = false;

        std::ostringstream title;
        title << std::fixed << std::setprecision(2)
              << "Hello NURBS (A + V curvas adaptativas) | Zoom: " << zoom_
              << "x | Com Z-buffer";
        sdl_.setWindowTitle(window_, title.str().c_str());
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

        VkClearValue clearValues[2]{};
        clearValues[0].color.float32[0] = 0.08f;
        clearValues[0].color.float32[1] = 0.09f;
        clearValues[0].color.float32[2] = 0.14f;
        clearValues[0].color.float32[3] = 1.0f;
        clearValues[1].depthStencil = {1.0f, 0};

        VkRenderPassBeginInfo rpInfo{};
        rpInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        rpInfo.renderPass = renderPass_;
        rpInfo.framebuffer = framebuffers_[imageIndex];
        rpInfo.renderArea = {{0, 0}, swapchainExtent_};
        rpInfo.clearValueCount = 2;
        rpInfo.pClearValues = clearValues;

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

        const float aspect = static_cast<float>(swapchainExtent_.width) /
                             static_cast<float>(std::max(1U, swapchainExtent_.height));
        const Mat4 mvp = buildMvpMatrix(pitchRad_, yawRad_, zoom_, aspect, panX_, panY_);
        vk_.cmdPushConstants(cmd, pipelineLayout_, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(Mat4), &mvp);

        const VkDeviceSize offset = 0;
        vk_.cmdBindVertexBuffers(cmd, 0, 1, &vertexBuffer_, &offset);

        // 1) Curvas NURBS adaptativas das letras 'A' e 'V' (e poligono de controle opcional)
        vk_.cmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, splinePipeline_);
        const std::uint32_t lineCount = showControlPolygon_
            ? (scene_.splineVertexCount + scene_.controlVertexCount)
            : scene_.splineVertexCount;
        vk_.cmdDraw(cmd, lineCount, 1, 0, 0);

        // 2) Triangulo semitransparente (90% opacidade)
        vk_.cmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, trianglePipeline_);
        vk_.cmdDraw(cmd, kTriangleVertexCount, 1, scene_.triangleOffset, 0);

        vk_.cmdEndRenderPass(cmd);
        checkVk(vk_.endCommandBuffer(cmd), "vkEndCommandBuffer falhou");
    }

    void cleanupSwapchain() {
        for (VkFramebuffer fb : framebuffers_) {
            vk_.destroyFramebuffer(device_, fb, nullptr);
        }
        framebuffers_.clear();
        if (depthImageView_ != VK_NULL_HANDLE_U64) {
            vk_.destroyImageView(device_, depthImageView_, nullptr);
            depthImageView_ = VK_NULL_HANDLE_U64;
        }
        if (depthImage_ != VK_NULL_HANDLE_U64) {
            vk_.destroyImage(device_, depthImage_, nullptr);
            depthImage_ = VK_NULL_HANDLE_U64;
        }
        if (depthMemory_ != VK_NULL_HANDLE_U64) {
            vk_.freeMemory(device_, depthMemory_, nullptr);
            depthMemory_ = VK_NULL_HANDLE_U64;
        }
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
        createDepthResources();
        createFramebuffers();
        geometryDirty_ = true;
    }

    void drawFrame() {
        if (geometryDirty_) {
            updateAdaptiveGeometry();
        }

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

    void adjustZoom(float factor) {
        adjustZoomAt(factor, 0.0f, 0.0f);
    }

    void adjustZoomAtMouse(float factor) {
        int mouseX = 0;
        int mouseY = 0;
        sdl_.getMouseState(&mouseX, &mouseY);
        const float anchorX = 2.0f * static_cast<float>(mouseX) /
                              static_cast<float>(std::max(1U, swapchainExtent_.width)) - 1.0f;
        const float anchorY = 1.0f - 2.0f * static_cast<float>(mouseY) /
                              static_cast<float>(std::max(1U, swapchainExtent_.height));
        adjustZoomAt(factor, anchorX, anchorY);
    }

    void adjustZoomAt(float factor, float anchorX, float anchorY) {
        const float nextZoom = std::clamp(zoom_ * factor, 0.20f, 12.0f);
        if (std::abs(nextZoom - zoom_) <= 1e-4f) {
            return;
        }
        const float ratio = nextZoom / zoom_;
        panX_ = anchorX - ratio * (anchorX - panX_);
        panY_ = anchorY - ratio * (anchorY - panY_);
        zoom_ = nextZoom;
        geometryDirty_ = true;
        printPointAVisibility();
    }

    void printPointAVisibility() const {
        // A e a extremidade superior esquerda da curva V.
        const auto& vertexA = curves_[2].controlPoints.front();
        const Vec3 pointA{vertexA.x, vertexA.y, vertexA.z};
        const float aspect = static_cast<float>(swapchainExtent_.width) /
                             static_cast<float>(std::max(1U, swapchainExtent_.height));
        const Mat4 mvp = buildMvpMatrix(pitchRad_, yawRad_, zoom_, aspect, panX_, panY_);
        std::cout << "A: "
                  << classifyPointAgainstTriangle(pointA, kTrianglePositions, mvp)
                  << std::endl;
    }

    void mainLoop() {
        bool running = true;
        SDL_Event event{};
        printPointAVisibility();
        while (running) {
            while (sdl_.pollEvent(&event)) {
                if (event.type == SDL_QUIT) {
                    running = false;
                } else if (event.type == SDL_WINDOWEVENT &&
                           event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                    framebufferResized_ = true;
                } else if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
                    dragging_ = true;
                } else if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
                    dragging_ = false;
                } else if (event.type == SDL_MOUSEMOTION && dragging_) {
                    yawRad_ += static_cast<float>(event.motion.xrel) * 0.008f;
                    pitchRad_ = std::clamp(
                        pitchRad_ - static_cast<float>(event.motion.yrel) * 0.008f, -1.55f, 1.55f);
                    printPointAVisibility();
                } else if (event.type == SDL_MOUSEWHEEL) {
                    const float delta = (event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED)
                        ? -static_cast<float>(event.wheel.y)
                        : static_cast<float>(event.wheel.y);
                    if (delta > 0.0f) {
                        adjustZoomAtMouse(1.12f);
                    } else if (delta < 0.0f) {
                        adjustZoomAtMouse(1.0f / 1.12f);
                    }
                } else if (event.type == SDL_KEYDOWN) {
                    const std::int32_t sym = event.key.sym;
                    if (sym == SDLK_ESCAPE) {
                        running = false;
                    } else if (sym == SDLK_LEFT) {
                        yawRad_ -= 0.08f;
                        printPointAVisibility();
                    } else if (sym == SDLK_RIGHT) {
                        yawRad_ += 0.08f;
                        printPointAVisibility();
                    } else if (sym == SDLK_UP) {
                        pitchRad_ = std::clamp(pitchRad_ + 0.08f, -1.55f, 1.55f);
                        printPointAVisibility();
                    } else if (sym == SDLK_DOWN) {
                        pitchRad_ = std::clamp(pitchRad_ - 0.08f, -1.55f, 1.55f);
                        printPointAVisibility();
                    } else if (sym == SDLK_PLUS || sym == SDLK_EQUALS) {
                        adjustZoom(1.15f);
                    } else if (sym == SDLK_MINUS) {
                        adjustZoom(1.0f / 1.15f);
                    } else if (sym == SDLK_r) {
                        yawRad_ = 0.0f;
                        pitchRad_ = 0.0f;
                        zoom_ = 1.0f;
                        panX_ = 0.0f;
                        panY_ = 0.0f;
                        geometryDirty_ = true;
                    } else if (sym == SDLK_c) {
                        showControlPolygon_ = !showControlPolygon_;
                    }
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
            if (mappedVertexMemory_ && vertexMemory_ != VK_NULL_HANDLE_U64) {
                vk_.unmapMemory(device_, vertexMemory_);
                mappedVertexMemory_ = nullptr;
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
            if (splinePipeline_ != VK_NULL_HANDLE_U64) {
                vk_.destroyPipeline(device_, splinePipeline_, nullptr);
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
        HelloNurbsApp app;
        app.run();
    } catch (const std::exception& err) {
        std::cerr << "Erro: " << err.what() << "\n";
        return 1;
    }
    return 0;
}
