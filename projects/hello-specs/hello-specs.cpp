#include <vulkan/vulkan.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unistd.h>
#include <vector>

namespace specs {

#define VK_CHECK(expr)                                                          \
    do {                                                                        \
        VkResult res__ = (expr);                                                \
        if (res__ != VK_SUCCESS) {                                              \
            std::ostringstream oss__;                                           \
            oss__ << "Vulkan error (" << static_cast<int>(res__)                \
                  << ") at " << #expr;                                          \
            throw std::runtime_error(oss__.str());                              \
        }                                                                       \
    } while (false)

/*
 * Embedded SPIR-V compute shader compiled with glslangValidator (-V --vn kAluBenchSpv)
 * from the following GLSL 4.50 source:
 *
 *   #version 450
 *   layout(local_size_x = 64) in;
 *   layout(std430, binding = 0) writeonly buffer OutBuf { float data[]; };
 *   layout(push_constant) uniform Params { uint iters; } params;
 *   void main() {
 *       uint gid = gl_GlobalInvocationID.x;
 *       float a = float(gid & 255u) * 0.001 + 1.0001;
 *       float b = 1.000001, c = 0.000001;
 *       float d = a + 0.1, e = a + 0.2, f = a + 0.3;
 *       for (uint i = 0u; i < params.iters; ++i) {
 *           a = fma(a, b, c);
 *           d = fma(d, b, c);
 *           e = fma(e, b, c);
 *           f = fma(f, b, c);
 *       }
 *       data[gid] = a + d + e + f;
 *   }
 */
constexpr uint32_t kAluBenchSpv[] = {
    0x07230203,0x00010000,0x0008000b,0x00000060,0x00000000,0x00020011,0x00000001,0x0006000b,
    0x00000001,0x4c534c47,0x6474732e,0x3035342e,0x00000000,0x0003000e,0x00000000,0x00000001,
    0x0006000f,0x00000005,0x00000004,0x6e69616d,0x00000000,0x0000000b,0x00060010,0x00000004,
    0x00000011,0x00000040,0x00000001,0x00000001,0x00030003,0x00000002,0x000001c2,0x00040005,
    0x00000004,0x6e69616d,0x00000000,0x00030005,0x00000008,0x00646967,0x00080005,0x0000000b,
    0x475f6c67,0x61626f6c,0x766e496c,0x7461636f,0x496e6f69,0x00000044,0x00030005,0x00000012,
    0x00000061,0x00030005,0x0000001b,0x00000062,0x00030005,0x0000001d,0x00000063,0x00030005,
    0x0000001f,0x00000064,0x00030005,0x00000023,0x00000065,0x00030005,0x00000027,0x00000066,
    0x00030005,0x0000002b,0x00000069,0x00040005,0x00000032,0x61726150,0x0000736d,0x00050006,
    0x00000032,0x00000000,0x72657469,0x00000073,0x00040005,0x00000034,0x61726170,0x0000736d,
    0x00040005,0x00000050,0x4274754f,0x00006675,0x00050006,0x00000050,0x00000000,0x61746164,
    0x00000000,0x00030005,0x00000052,0x00000000,0x00040047,0x0000000b,0x0000000b,0x0000001c,
    0x00030047,0x00000032,0x00000002,0x00050048,0x00000032,0x00000000,0x00000023,0x00000000,
    0x00040047,0x0000004f,0x00000006,0x00000004,0x00030047,0x00000050,0x00000003,0x00040048,
    0x00000050,0x00000000,0x00000019,0x00050048,0x00000050,0x00000000,0x00000023,0x00000000,
    0x00030047,0x00000052,0x00000019,0x00040047,0x00000052,0x00000021,0x00000000,0x00040047,
    0x00000052,0x00000022,0x00000000,0x00040047,0x0000005f,0x0000000b,0x00000019,0x00020013,
    0x00000002,0x00030021,0x00000003,0x00000002,0x00040015,0x00000006,0x00000020,0x00000000,
    0x00040020,0x00000007,0x00000007,0x00000006,0x00040017,0x00000009,0x00000006,0x00000003,
    0x00040020,0x0000000a,0x00000001,0x00000009,0x0004003b,0x0000000a,0x0000000b,0x00000001,
    0x0004002b,0x00000006,0x0000000c,0x00000000,0x00040020,0x0000000d,0x00000001,0x00000006,
    0x00030016,0x00000010,0x00000020,0x00040020,0x00000011,0x00000007,0x00000010,0x0004002b,
    0x00000006,0x00000014,0x000000ff,0x0004002b,0x00000010,0x00000017,0x3a83126f,0x0004002b,
    0x00000010,0x00000019,0x3f800347,0x0004002b,0x00000010,0x0000001c,0x3f800008,0x0004002b,
    0x00000010,0x0000001e,0x358637bd,0x0004002b,0x00000010,0x00000021,0x3dcccccd,0x0004002b,
    0x00000010,0x00000025,0x3e4ccccd,0x0004002b,0x00000010,0x00000029,0x3e99999a,0x0003001e,
    0x00000032,0x00000006,0x00040020,0x00000033,0x00000009,0x00000032,0x0004003b,0x00000033,
    0x00000034,0x00000009,0x00040015,0x00000035,0x00000020,0x00000001,0x0004002b,0x00000035,
    0x00000036,0x00000000,0x00040020,0x00000037,0x00000009,0x00000006,0x00020014,0x0000003a,
    0x0004002b,0x00000035,0x0000004d,0x00000001,0x0003001d,0x0000004f,0x00000010,0x0003001e,
    0x00000050,0x0000004f,0x00040020,0x00000051,0x00000002,0x00000050,0x0004003b,0x00000051,
    0x00000052,0x00000002,0x00040020,0x0000005b,0x00000002,0x00000010,0x0004002b,0x00000006,
    0x0000005d,0x00000040,0x0004002b,0x00000006,0x0000005e,0x00000001,0x0006002c,0x00000009,
    0x0000005f,0x0000005d,0x0000005e,0x0000005e,0x00050036,0x00000002,0x00000004,0x00000000,
    0x00000003,0x000200f8,0x00000005,0x0004003b,0x00000007,0x00000008,0x00000007,0x0004003b,
    0x00000011,0x00000012,0x00000007,0x0004003b,0x00000011,0x0000001b,0x00000007,0x0004003b,
    0x00000011,0x0000001d,0x00000007,0x0004003b,0x00000011,0x0000001f,0x00000007,0x0004003b,
    0x00000011,0x00000023,0x00000007,0x0004003b,0x00000011,0x00000027,0x00000007,0x0004003b,
    0x00000007,0x0000002b,0x00000007,0x00050041,0x0000000d,0x0000000e,0x0000000b,0x0000000c,
    0x0004003d,0x00000006,0x0000000f,0x0000000e,0x0003003e,0x00000008,0x0000000f,0x0004003d,
    0x00000006,0x00000013,0x00000008,0x000500c7,0x00000006,0x00000015,0x00000013,0x00000014,
    0x00040070,0x00000010,0x00000016,0x00000015,0x00050085,0x00000010,0x00000018,0x00000016,
    0x00000017,0x00050081,0x00000010,0x0000001a,0x00000018,0x00000019,0x0003003e,0x00000012,
    0x0000001a,0x0003003e,0x0000001b,0x0000001c,0x0003003e,0x0000001d,0x0000001e,0x0004003d,
    0x00000010,0x00000020,0x00000012,0x00050081,0x00000010,0x00000022,0x00000020,0x00000021,
    0x0003003e,0x0000001f,0x00000022,0x0004003d,0x00000010,0x00000024,0x00000012,0x00050081,
    0x00000010,0x00000026,0x00000024,0x00000025,0x0003003e,0x00000023,0x00000026,0x0004003d,
    0x00000010,0x00000028,0x00000012,0x00050081,0x00000010,0x0000002a,0x00000028,0x00000029,
    0x0003003e,0x00000027,0x0000002a,0x0003003e,0x0000002b,0x0000000c,0x000200f9,0x0000002c,
    0x000200f8,0x0000002c,0x000400f6,0x0000002e,0x0000002f,0x00000000,0x000200f9,0x00000030,
    0x000200f8,0x00000030,0x0004003d,0x00000006,0x00000031,0x0000002b,0x00050041,0x00000037,
    0x00000038,0x00000034,0x00000036,0x0004003d,0x00000006,0x00000039,0x00000038,0x000500b0,
    0x0000003a,0x0000003b,0x00000031,0x00000039,0x000400fa,0x0000003b,0x0000002d,0x0000002e,
    0x000200f8,0x0000002d,0x0004003d,0x00000010,0x0000003c,0x00000012,0x0004003d,0x00000010,
    0x0000003d,0x0000001b,0x0004003d,0x00000010,0x0000003e,0x0000001d,0x0008000c,0x00000010,
    0x0000003f,0x00000001,0x00000032,0x0000003c,0x0000003d,0x0000003e,0x0003003e,0x00000012,
    0x0000003f,0x0004003d,0x00000010,0x00000040,0x0000001f,0x0004003d,0x00000010,0x00000041,
    0x0000001b,0x0004003d,0x00000010,0x00000042,0x0000001d,0x0008000c,0x00000010,0x00000043,
    0x00000001,0x00000032,0x00000040,0x00000041,0x00000042,0x0003003e,0x0000001f,0x00000043,
    0x0004003d,0x00000010,0x00000044,0x00000023,0x0004003d,0x00000010,0x00000045,0x0000001b,
    0x0004003d,0x00000010,0x00000046,0x0000001d,0x0008000c,0x00000010,0x00000047,0x00000001,
    0x00000032,0x00000044,0x00000045,0x00000046,0x0003003e,0x00000023,0x00000047,0x0004003d,
    0x00000010,0x00000048,0x00000027,0x0004003d,0x00000010,0x00000049,0x0000001b,0x0004003d,
    0x00000010,0x0000004a,0x0000001d,0x0008000c,0x00000010,0x0000004b,0x00000001,0x00000032,
    0x00000048,0x00000049,0x0000004a,0x0003003e,0x00000027,0x0000004b,0x000200f9,0x0000002f,
    0x000200f8,0x0000002f,0x0004003d,0x00000006,0x0000004c,0x0000002b,0x00050080,0x00000006,
    0x0000004e,0x0000004c,0x0000004d,0x0003003e,0x0000002b,0x0000004e,0x000200f9,0x0000002c,
    0x000200f8,0x0000002e,0x0004003d,0x00000006,0x00000053,0x00000008,0x0004003d,0x00000010,
    0x00000054,0x00000012,0x0004003d,0x00000010,0x00000055,0x0000001f,0x00050081,0x00000010,
    0x00000056,0x00000054,0x00000055,0x0004003d,0x00000010,0x00000057,0x00000023,0x00050081,
    0x00000010,0x00000058,0x00000056,0x00000057,0x0004003d,0x00000010,0x00000059,0x00000027,
    0x00050081,0x00000010,0x0000005a,0x00000058,0x00000059,0x00060041,0x0000005b,0x0000005c,
    0x00000052,0x00000036,0x00000053,0x0003003e,0x0000005c,0x0000005a,0x000100fd,0x00010038
};

struct BandwidthResult {
    bool supported = false;
    std::string note;
    std::size_t bufferBytes = 0;
    uint32_t iterations = 0;
    double elapsedSeconds = 0.0;
    double payloadGBps = 0.0;      // bytes copied / s (decimal GB/s, 10^9 B)
    double totalTrafficGBps = 0.0; // read + write = 2 * bytes copied / s
};

struct AluBenchResult {
    bool supported = false;
    std::string note;
    uint32_t workgroups = 0;
    uint32_t localSize = 64;
    uint32_t itersPerThread = 0;
    double elapsedSeconds = 0.0;
    double gflops = 0.0; // FP32 FMA GFLOP/s (10^9 FLOP/s)
};

class ScopedFmt {
public:
    explicit ScopedFmt(std::ostream& os)
        : os_(os), flags_(os.flags()), prec_(os.precision()), fill_(os.fill()) {}
    ~ScopedFmt() {
        os_.flags(flags_);
        os_.precision(prec_);
        os_.fill(fill_);
    }
    ScopedFmt(const ScopedFmt&) = delete;
    ScopedFmt& operator=(const ScopedFmt&) = delete;

private:
    std::ostream& os_;
    std::ios_base::fmtflags flags_;
    std::streamsize prec_;
    char fill_;
};

std::string formatApiVersion(uint32_t version) {
    std::ostringstream oss;
    oss << VK_API_VERSION_MAJOR(version) << "."
        << VK_API_VERSION_MINOR(version) << "."
        << VK_API_VERSION_PATCH(version);
    return oss.str();
}

std::string formatDriverVersion(uint32_t vendorId, uint32_t driverVersion) {
    std::ostringstream oss;
    if (vendorId == 0x10DE) { // NVIDIA encoding
        oss << ((driverVersion >> 22) & 0x3FF) << "."
            << ((driverVersion >> 14) & 0xFF) << "."
            << ((driverVersion >> 6) & 0xFF) << "."
            << (driverVersion & 0x3F);
    } else {
        oss << VK_VERSION_MAJOR(driverVersion) << "."
            << VK_VERSION_MINOR(driverVersion) << "."
            << VK_VERSION_PATCH(driverVersion);
    }
    return oss.str();
}

std::string formatVendorName(uint32_t vendorId) {
    switch (vendorId) {
        case 0x1002: return "AMD";
        case 0x10DE: return "NVIDIA";
        case 0x8086: return "Intel";
        case 0x13B5: return "ARM";
        case 0x5143: return "Qualcomm";
        case 0x10005: return "Mesa (Software)";
        default: return "Unknown";
    }
}

std::string formatDeviceType(VkPhysicalDeviceType type) {
    switch (type) {
        case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU: return "Integrated GPU";
        case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:   return "Discrete GPU";
        case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:    return "Virtual GPU";
        case VK_PHYSICAL_DEVICE_TYPE_CPU:            return "CPU (Software Rasterizer)";
        default:                                     return "Other";
    }
}

std::string formatBytes(VkDeviceSize bytes) {
    constexpr double kGiB = 1024.0 * 1024.0 * 1024.0;
    constexpr double kMiB = 1024.0 * 1024.0;
    constexpr double kKiB = 1024.0;
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);
    if (bytes >= static_cast<VkDeviceSize>(kGiB)) {
        oss << (static_cast<double>(bytes) / kGiB) << " GiB";
    } else if (bytes >= static_cast<VkDeviceSize>(kMiB)) {
        oss << (static_cast<double>(bytes) / kMiB) << " MiB";
    } else {
        oss << (static_cast<double>(bytes) / kKiB) << " KiB";
    }
    oss << " (" << bytes << " B)";
    return oss.str();
}

std::string formatQueueFlags(VkQueueFlags flags) {
    std::vector<std::string> parts;
    if (flags & VK_QUEUE_GRAPHICS_BIT)       parts.push_back("Graphics");
    if (flags & VK_QUEUE_COMPUTE_BIT)        parts.push_back("Compute");
    if (flags & VK_QUEUE_TRANSFER_BIT)       parts.push_back("Transfer");
    if (flags & VK_QUEUE_SPARSE_BINDING_BIT) parts.push_back("Sparse");
    if (flags & VK_QUEUE_PROTECTED_BIT)      parts.push_back("Protected");
    std::ostringstream oss;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) oss << " | ";
        oss << parts[i];
    }
    return parts.empty() ? "None" : oss.str();
}

std::string formatSubgroupOps(VkSubgroupFeatureFlags flags) {
    std::vector<std::string> ops;
    if (flags & VK_SUBGROUP_FEATURE_BASIC_BIT)            ops.push_back("Basic");
    if (flags & VK_SUBGROUP_FEATURE_VOTE_BIT)             ops.push_back("Vote");
    if (flags & VK_SUBGROUP_FEATURE_ARITHMETIC_BIT)       ops.push_back("Arithmetic");
    if (flags & VK_SUBGROUP_FEATURE_BALLOT_BIT)           ops.push_back("Ballot");
    if (flags & VK_SUBGROUP_FEATURE_SHUFFLE_BIT)          ops.push_back("Shuffle");
    if (flags & VK_SUBGROUP_FEATURE_SHUFFLE_RELATIVE_BIT) ops.push_back("ShuffleRel");
    if (flags & VK_SUBGROUP_FEATURE_CLUSTERED_BIT)        ops.push_back("Clustered");
    if (flags & VK_SUBGROUP_FEATURE_QUAD_BIT)             ops.push_back("Quad");
    std::ostringstream oss;
    for (std::size_t i = 0; i < ops.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << ops[i];
    }
    return ops.empty() ? "None" : oss.str();
}

std::string formatMemTypeFlags(VkMemoryPropertyFlags flags) {
    std::vector<std::string> parts;
    if (flags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)        parts.push_back("DEVICE_LOCAL");
    if (flags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT)        parts.push_back("HOST_VISIBLE");
    if (flags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)       parts.push_back("HOST_COHERENT");
    if (flags & VK_MEMORY_PROPERTY_HOST_CACHED_BIT)         parts.push_back("HOST_CACHED");
    if (flags & VK_MEMORY_PROPERTY_LAZILY_ALLOCATED_BIT)    parts.push_back("LAZILY_ALLOCATED");
    if (flags & VK_MEMORY_PROPERTY_DEVICE_UNCACHED_BIT_AMD) parts.push_back("DEVICE_UNCACHED_AMD");
    if (flags & VK_MEMORY_PROPERTY_DEVICE_COHERENT_BIT_AMD) parts.push_back("DEVICE_COHERENT_AMD");
    std::ostringstream oss;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) oss << " | ";
        oss << parts[i];
    }
    return parts.empty() ? "None" : oss.str();
}

bool hasExtension(const std::vector<VkExtensionProperties>& exts, const char* name) {
    return std::any_of(exts.begin(), exts.end(), [name](const VkExtensionProperties& ext) {
        return std::strcmp(ext.extensionName, name) == 0;
    });
}

int32_t findMemoryType(const VkPhysicalDeviceMemoryProperties& memProps,
                       uint32_t typeBits,
                       VkMemoryPropertyFlags requiredFlags,
                       VkMemoryPropertyFlags forbiddenFlags = 0) {
    for (uint32_t i = 0; i < memProps.memoryTypeCount; ++i) {
        const bool typeMatches = (typeBits & (1u << i)) != 0;
        const VkMemoryPropertyFlags flags = memProps.memoryTypes[i].propertyFlags;
        if (typeMatches &&
            (flags & requiredFlags) == requiredFlags &&
            (flags & forbiddenFlags) == 0) {
            return static_cast<int32_t>(i);
        }
    }
    return -1;
}

class VulkanInstance {
public:
    VulkanInstance() {
        uint32_t loaderVersion = VK_API_VERSION_1_0;
        if (vkGetInstanceProcAddr(VK_NULL_HANDLE, "vkEnumerateInstanceVersion") != nullptr) {
            VK_CHECK(vkEnumerateInstanceVersion(&loaderVersion));
        }
        loaderVersion_ = loaderVersion;

        uint32_t targetVersion = std::min(loaderVersion, VK_API_VERSION_1_3);
        VkApplicationInfo appInfo{};
        appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
        appInfo.pApplicationName = "hello-specs";
        appInfo.applicationVersion = VK_MAKE_VERSION(1, 1, 0);
        appInfo.pEngineName = "none";
        appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
        appInfo.apiVersion = targetVersion;

        VkInstanceCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
        createInfo.pApplicationInfo = &appInfo;

        VK_CHECK(vkCreateInstance(&createInfo, nullptr, &handle_));
    }

    ~VulkanInstance() {
        if (handle_ != VK_NULL_HANDLE) {
            vkDestroyInstance(handle_, nullptr);
        }
    }

    VulkanInstance(const VulkanInstance&) = delete;
    VulkanInstance& operator=(const VulkanInstance&) = delete;

    uint32_t loaderVersion() const { return loaderVersion_; }

    std::vector<VkPhysicalDevice> enumeratePhysicalDevices() const {
        uint32_t count = 0;
        VK_CHECK(vkEnumeratePhysicalDevices(handle_, &count, nullptr));
        std::vector<VkPhysicalDevice> devices(count);
        if (count > 0) {
            VK_CHECK(vkEnumeratePhysicalDevices(handle_, &count, devices.data()));
        }
        return devices;
    }

private:
    VkInstance handle_ = VK_NULL_HANDLE;
    uint32_t loaderVersion_ = VK_API_VERSION_1_0;
};

class VulkanDeviceContext {
public:
    VulkanDeviceContext(VkPhysicalDevice physDev,
                        const VkPhysicalDeviceProperties& baseProps,
                        const std::vector<VkQueueFamilyProperties>& queueFamilies)
        : timestampPeriodNs_(baseProps.limits.timestampPeriod) {
        if (timestampPeriodNs_ <= 0.0f) {
            note_ = "Device does not report a valid timestampPeriod.";
            return;
        }

        // Prefer a queue supporting Compute + Transfer + Timestamps so one context can run all benchmarks.
        for (uint32_t i = 0; i < static_cast<uint32_t>(queueFamilies.size()); ++i) {
            const auto& qf = queueFamilies[i];
            const bool hasCompute = (qf.queueFlags & VK_QUEUE_COMPUTE_BIT) != 0;
            const bool hasTransfer = (qf.queueFlags & (VK_QUEUE_TRANSFER_BIT | VK_QUEUE_COMPUTE_BIT | VK_QUEUE_GRAPHICS_BIT)) != 0;
            if (hasCompute && hasTransfer && qf.timestampValidBits > 0) {
                queueFamilyIndex_ = i;
                timestampValidBits_ = qf.timestampValidBits;
                break;
            }
        }
        if (queueFamilyIndex_ == UINT32_MAX) {
            note_ = "No queue family supports compute, transfer, and timestamps.";
            return;
        }

        float priority = 1.0f;
        VkDeviceQueueCreateInfo queueInfo{};
        queueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        queueInfo.queueFamilyIndex = queueFamilyIndex_;
        queueInfo.queueCount = 1;
        queueInfo.pQueuePriorities = &priority;

        VkDeviceCreateInfo devInfo{};
        devInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
        devInfo.queueCreateInfoCount = 1;
        devInfo.pQueueCreateInfos = &queueInfo;

        VK_CHECK(vkCreateDevice(physDev, &devInfo, nullptr, &device_));
        vkGetDeviceQueue(device_, queueFamilyIndex_, 0, &queue_);

        VkCommandPoolCreateInfo poolInfo{};
        poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        poolInfo.queueFamilyIndex = queueFamilyIndex_;
        VK_CHECK(vkCreateCommandPool(device_, &poolInfo, nullptr, &cmdPool_));

        VkCommandBufferAllocateInfo cmdAlloc{};
        cmdAlloc.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        cmdAlloc.commandPool = cmdPool_;
        cmdAlloc.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        cmdAlloc.commandBufferCount = 1;
        VK_CHECK(vkAllocateCommandBuffers(device_, &cmdAlloc, &cmd_));

        VkQueryPoolCreateInfo qpInfo{};
        qpInfo.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
        qpInfo.queryType = VK_QUERY_TYPE_TIMESTAMP;
        qpInfo.queryCount = 2;
        VK_CHECK(vkCreateQueryPool(device_, &qpInfo, nullptr, &queryPool_));

        VkFenceCreateInfo fenceInfo{};
        fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        VK_CHECK(vkCreateFence(device_, &fenceInfo, nullptr, &fence_));

        ready_ = true;
    }

    ~VulkanDeviceContext() {
        if (device_ == VK_NULL_HANDLE) return;
        if (fence_ != VK_NULL_HANDLE) vkDestroyFence(device_, fence_, nullptr);
        if (queryPool_ != VK_NULL_HANDLE) vkDestroyQueryPool(device_, queryPool_, nullptr);
        if (cmdPool_ != VK_NULL_HANDLE) vkDestroyCommandPool(device_, cmdPool_, nullptr);
        vkDestroyDevice(device_, nullptr);
    }

    VulkanDeviceContext(const VulkanDeviceContext&) = delete;
    VulkanDeviceContext& operator=(const VulkanDeviceContext&) = delete;

    bool ready() const { return ready_; }
    const std::string& note() const { return note_; }
    VkDevice device() const { return device_; }

    struct BufferAlloc {
        VkDevice device = VK_NULL_HANDLE;
        VkBuffer buffer = VK_NULL_HANDLE;
        VkDeviceMemory memory = VK_NULL_HANDLE;
        VkDeviceSize size = 0;
        uint32_t memoryTypeIndex = 0;

        ~BufferAlloc() {
            if (device == VK_NULL_HANDLE) return;
            if (buffer != VK_NULL_HANDLE) vkDestroyBuffer(device, buffer, nullptr);
            if (memory != VK_NULL_HANDLE) vkFreeMemory(device, memory, nullptr);
        }
        BufferAlloc() = default;
        BufferAlloc(const BufferAlloc&) = delete;
        BufferAlloc& operator=(const BufferAlloc&) = delete;
    };

    bool allocateBuffer(const VkPhysicalDeviceMemoryProperties& memProps,
                        VkDeviceSize size,
                        VkBufferUsageFlags usage,
                        VkMemoryPropertyFlags requiredFlags,
                        VkMemoryPropertyFlags preferredForbiddenFlags,
                        BufferAlloc& out) const {
        out.device = device_;
        out.size = size;

        VkBufferCreateInfo bufInfo{};
        bufInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        bufInfo.size = size;
        bufInfo.usage = usage;
        bufInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        VK_CHECK(vkCreateBuffer(device_, &bufInfo, nullptr, &out.buffer));

        VkMemoryRequirements reqs{};
        vkGetBufferMemoryRequirements(device_, out.buffer, &reqs);

        int32_t memTypeIdx = findMemoryType(memProps, reqs.memoryTypeBits,
                                            requiredFlags, preferredForbiddenFlags);
        if (memTypeIdx < 0) {
            memTypeIdx = findMemoryType(memProps, reqs.memoryTypeBits, requiredFlags, 0);
        }
        if (memTypeIdx < 0) {
            vkDestroyBuffer(device_, out.buffer, nullptr);
            out.buffer = VK_NULL_HANDLE;
            return false;
        }
        out.memoryTypeIndex = static_cast<uint32_t>(memTypeIdx);

        VkMemoryAllocateInfo allocInfo{};
        allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        allocInfo.allocationSize = reqs.size;
        allocInfo.memoryTypeIndex = out.memoryTypeIndex;
        VK_CHECK(vkAllocateMemory(device_, &allocInfo, nullptr, &out.memory));
        VK_CHECK(vkBindBufferMemory(device_, out.buffer, out.memory, 0));
        return true;
    }

    template <typename RecordFn>
    double submitAndTimeSeconds(RecordFn&& recordFn) const {
        VK_CHECK(vkResetFences(device_, 1, &fence_));
        VK_CHECK(vkResetCommandBuffer(cmd_, 0));

        VkCommandBufferBeginInfo beginInfo{};
        beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        VK_CHECK(vkBeginCommandBuffer(cmd_, &beginInfo));

        vkCmdResetQueryPool(cmd_, queryPool_, 0, 2);
        recordFn(cmd_, queryPool_);
        VK_CHECK(vkEndCommandBuffer(cmd_));

        VkSubmitInfo submitInfo{};
        submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        submitInfo.commandBufferCount = 1;
        submitInfo.pCommandBuffers = &cmd_;

        VK_CHECK(vkQueueSubmit(queue_, 1, &submitInfo, fence_));
        VK_CHECK(vkWaitForFences(device_, 1, &fence_, VK_TRUE, UINT64_MAX));

        uint64_t timestamps[2] = {0, 0};
        VK_CHECK(vkGetQueryPoolResults(device_, queryPool_, 0, 2,
                                       sizeof(timestamps), timestamps, sizeof(uint64_t),
                                       VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT));

        const uint64_t mask = (timestampValidBits_ == 64)
                                  ? UINT64_MAX
                                  : ((1ull << timestampValidBits_) - 1ull);
        const uint64_t t0 = timestamps[0] & mask;
        const uint64_t t1 = timestamps[1] & mask;
        const uint64_t deltaTicks = (t1 >= t0) ? (t1 - t0) : 0;

        return static_cast<double>(deltaTicks) * static_cast<double>(timestampPeriodNs_) * 1e-9;
    }

private:
    bool ready_ = false;
    std::string note_;
    float timestampPeriodNs_ = 0.0f;
    uint32_t queueFamilyIndex_ = UINT32_MAX;
    uint32_t timestampValidBits_ = 0;

    VkDevice device_ = VK_NULL_HANDLE;
    VkQueue queue_ = VK_NULL_HANDLE;
    VkCommandPool cmdPool_ = VK_NULL_HANDLE;
    VkCommandBuffer cmd_ = VK_NULL_HANDLE;
    VkQueryPool queryPool_ = VK_NULL_HANDLE;
    VkFence fence_ = VK_NULL_HANDLE;
};

BandwidthResult benchmarkCopyBandwidth(const VulkanDeviceContext& ctx,
                                       const VkPhysicalDeviceMemoryProperties& memProps,
                                       VkMemoryPropertyFlags requiredMemFlags,
                                       VkMemoryPropertyFlags preferredForbiddenFlags,
                                       VkDeviceSize maxBufferBytes,
                                       uint32_t timedIters) {
    BandwidthResult result;
    if (!ctx.ready()) {
        result.note = ctx.note();
        return result;
    }

    VkBufferCreateInfo probeInfo{};
    probeInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    probeInfo.size = 4096;
    probeInfo.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    probeInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    VkBuffer probeBuf = VK_NULL_HANDLE;
    VK_CHECK(vkCreateBuffer(ctx.device(), &probeInfo, nullptr, &probeBuf));
    VkMemoryRequirements probeReqs{};
    vkGetBufferMemoryRequirements(ctx.device(), probeBuf, &probeReqs);
    vkDestroyBuffer(ctx.device(), probeBuf, nullptr);

    int32_t memTypeIdx = findMemoryType(memProps, probeReqs.memoryTypeBits,
                                        requiredMemFlags, preferredForbiddenFlags);
    if (memTypeIdx < 0) {
        memTypeIdx = findMemoryType(memProps, probeReqs.memoryTypeBits, requiredMemFlags, 0);
    }
    if (memTypeIdx < 0) {
        result.note = "Requested memory type not available on this device.";
        return result;
    }

    const VkDeviceSize heapSize = memProps.memoryHeaps[memProps.memoryTypes[memTypeIdx].heapIndex].size;
    VkDeviceSize targetSize = std::min(maxBufferBytes, heapSize / 8);
    targetSize = (targetSize / 4096) * 4096;
    if (targetSize < 64 * 1024) {
        result.note = "Matching memory heap is too small for bandwidth measurement.";
        return result;
    }

    VulkanDeviceContext::BufferAlloc srcAlloc;
    VulkanDeviceContext::BufferAlloc dstAlloc;
    if (!ctx.allocateBuffer(memProps, targetSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                            requiredMemFlags, preferredForbiddenFlags, srcAlloc) ||
        !ctx.allocateBuffer(memProps, targetSize, VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                            requiredMemFlags, preferredForbiddenFlags, dstAlloc)) {
        result.note = "Buffer allocation failed.";
        return result;
    }

    if (memProps.memoryTypes[srcAlloc.memoryTypeIndex].propertyFlags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) {
        void* mappedSrc = nullptr;
        VK_CHECK(vkMapMemory(ctx.device(), srcAlloc.memory, 0, targetSize, 0, &mappedSrc));
        std::memset(mappedSrc, 0xA5, static_cast<std::size_t>(targetSize));
        vkUnmapMemory(ctx.device(), srcAlloc.memory);

        void* mappedDst = nullptr;
        VK_CHECK(vkMapMemory(ctx.device(), dstAlloc.memory, 0, targetSize, 0, &mappedDst));
        std::memset(mappedDst, 0x00, static_cast<std::size_t>(targetSize));
        vkUnmapMemory(ctx.device(), dstAlloc.memory);
    }

    constexpr uint32_t kWarmupIters = 2;
    const double seconds = ctx.submitAndTimeSeconds([&](VkCommandBuffer cmd, VkQueryPool qp) {
        VkBufferCopy copyRegion{};
        copyRegion.size = targetSize;

        for (uint32_t i = 0; i < kWarmupIters; ++i) {
            vkCmdCopyBuffer(cmd, srcAlloc.buffer, dstAlloc.buffer, 1, &copyRegion);
        }

        VkMemoryBarrier barrier{};
        barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT | VK_ACCESS_TRANSFER_WRITE_BIT;
        vkCmdPipelineBarrier(cmd,
                             VK_PIPELINE_STAGE_TRANSFER_BIT,
                             VK_PIPELINE_STAGE_TRANSFER_BIT,
                             0, 1, &barrier, 0, nullptr, 0, nullptr);

        vkCmdWriteTimestamp(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, qp, 0);
        for (uint32_t i = 0; i < timedIters; ++i) {
            vkCmdCopyBuffer(cmd, srcAlloc.buffer, dstAlloc.buffer, 1, &copyRegion);
        }
        vkCmdWriteTimestamp(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, qp, 1);
    });

    if (seconds > 0.0) {
        const double totalCopiedBytes = static_cast<double>(targetSize) * timedIters;
        result.supported = true;
        result.bufferBytes = static_cast<std::size_t>(targetSize);
        result.iterations = timedIters;
        result.elapsedSeconds = seconds;
        result.payloadGBps = totalCopiedBytes / seconds / 1e9;
        result.totalTrafficGBps = (2.0 * totalCopiedBytes) / seconds / 1e9;
    } else {
        result.note = "Timestamp delta was zero.";
    }
    return result;
}

AluBenchResult benchmarkAluThroughput(const VulkanDeviceContext& ctx,
                                      const VkPhysicalDeviceMemoryProperties& memProps) {
    AluBenchResult result;
    if (!ctx.ready()) {
        result.note = ctx.note();
        return result;
    }

    constexpr uint32_t kLocalSize = 64;
    constexpr uint32_t kWorkgroups = 1024; // 65,536 shader invocations
    constexpr uint32_t kIters = 1024;      // 4 FMAs * 2 FLOPs = 8 FLOPs/iter/thread
    const VkDeviceSize outBytes = static_cast<VkDeviceSize>(kWorkgroups) * kLocalSize * sizeof(float);

    VulkanDeviceContext::BufferAlloc outAlloc;
    if (!ctx.allocateBuffer(memProps, outBytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0, outAlloc)) {
        result.note = "Could not allocate storage buffer for ALU benchmark.";
        return result;
    }

    VkDevice dev = ctx.device();
    VkShaderModule shaderModule = VK_NULL_HANDLE;
    VkDescriptorSetLayout descLayout = VK_NULL_HANDLE;
    VkPipelineLayout pipeLayout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;
    VkDescriptorPool descPool = VK_NULL_HANDLE;

    auto cleanup = [&]() {
        if (descPool != VK_NULL_HANDLE) vkDestroyDescriptorPool(dev, descPool, nullptr);
        if (pipeline != VK_NULL_HANDLE) vkDestroyPipeline(dev, pipeline, nullptr);
        if (pipeLayout != VK_NULL_HANDLE) vkDestroyPipelineLayout(dev, pipeLayout, nullptr);
        if (descLayout != VK_NULL_HANDLE) vkDestroyDescriptorSetLayout(dev, descLayout, nullptr);
        if (shaderModule != VK_NULL_HANDLE) vkDestroyShaderModule(dev, shaderModule, nullptr);
    };

    try {
        VkShaderModuleCreateInfo smInfo{};
        smInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        smInfo.codeSize = sizeof(kAluBenchSpv);
        smInfo.pCode = kAluBenchSpv;
        VK_CHECK(vkCreateShaderModule(dev, &smInfo, nullptr, &shaderModule));

        VkDescriptorSetLayoutBinding binding{};
        binding.binding = 0;
        binding.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        binding.descriptorCount = 1;
        binding.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

        VkDescriptorSetLayoutCreateInfo dslInfo{};
        dslInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        dslInfo.bindingCount = 1;
        dslInfo.pBindings = &binding;
        VK_CHECK(vkCreateDescriptorSetLayout(dev, &dslInfo, nullptr, &descLayout));

        VkPushConstantRange pcRange{};
        pcRange.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
        pcRange.offset = 0;
        pcRange.size = sizeof(uint32_t);

        VkPipelineLayoutCreateInfo plInfo{};
        plInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        plInfo.setLayoutCount = 1;
        plInfo.pSetLayouts = &descLayout;
        plInfo.pushConstantRangeCount = 1;
        plInfo.pPushConstantRanges = &pcRange;
        VK_CHECK(vkCreatePipelineLayout(dev, &plInfo, nullptr, &pipeLayout));

        VkComputePipelineCreateInfo cpInfo{};
        cpInfo.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
        cpInfo.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        cpInfo.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
        cpInfo.stage.module = shaderModule;
        cpInfo.stage.pName = "main";
        cpInfo.layout = pipeLayout;
        VK_CHECK(vkCreateComputePipelines(dev, VK_NULL_HANDLE, 1, &cpInfo, nullptr, &pipeline));

        VkDescriptorPoolSize poolSize{};
        poolSize.type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        poolSize.descriptorCount = 1;

        VkDescriptorPoolCreateInfo dpInfo{};
        dpInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        dpInfo.maxSets = 1;
        dpInfo.poolSizeCount = 1;
        dpInfo.pPoolSizes = &poolSize;
        VK_CHECK(vkCreateDescriptorPool(dev, &dpInfo, nullptr, &descPool));

        VkDescriptorSetAllocateInfo dsAlloc{};
        dsAlloc.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        dsAlloc.descriptorPool = descPool;
        dsAlloc.descriptorSetCount = 1;
        dsAlloc.pSetLayouts = &descLayout;

        VkDescriptorSet descSet = VK_NULL_HANDLE;
        VK_CHECK(vkAllocateDescriptorSets(dev, &dsAlloc, &descSet));

        VkDescriptorBufferInfo dbInfo{};
        dbInfo.buffer = outAlloc.buffer;
        dbInfo.offset = 0;
        dbInfo.range = outBytes;

        VkWriteDescriptorSet writeDs{};
        writeDs.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writeDs.dstSet = descSet;
        writeDs.dstBinding = 0;
        writeDs.descriptorCount = 1;
        writeDs.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        writeDs.pBufferInfo = &dbInfo;
        vkUpdateDescriptorSets(dev, 1, &writeDs, 0, nullptr);

        // Warmup dispatch (small iteration count)
        uint32_t warmupIters = 16;
        ctx.submitAndTimeSeconds([&](VkCommandBuffer cmd, VkQueryPool qp) {
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeLayout, 0, 1, &descSet, 0, nullptr);
            vkCmdPushConstants(cmd, pipeLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(uint32_t), &warmupIters);
            vkCmdWriteTimestamp(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, qp, 0);
            vkCmdDispatch(cmd, kWorkgroups, 1, 1);
            vkCmdWriteTimestamp(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, qp, 1);
        });

        // Timed dispatch
        const double seconds = ctx.submitAndTimeSeconds([&](VkCommandBuffer cmd, VkQueryPool qp) {
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeLayout, 0, 1, &descSet, 0, nullptr);
            vkCmdPushConstants(cmd, pipeLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(uint32_t), &kIters);
            vkCmdWriteTimestamp(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, qp, 0);
            vkCmdDispatch(cmd, kWorkgroups, 1, 1);
            vkCmdWriteTimestamp(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, qp, 1);
        });

        if (seconds > 0.0) {
            const double totalFlops = static_cast<double>(kWorkgroups) * kLocalSize * kIters * 8.0;
            result.supported = true;
            result.workgroups = kWorkgroups;
            result.localSize = kLocalSize;
            result.itersPerThread = kIters;
            result.elapsedSeconds = seconds;
            result.gflops = totalFlops / seconds / 1e9;
        } else {
            result.note = "Timestamp delta was zero.";
        }
    } catch (...) {
        cleanup();
        throw;
    }

    cleanup();
    return result;
}

class Ui {
public:
    Ui() {
        color_ = (isatty(STDOUT_FILENO) != 0) && (std::getenv("NO_COLOR") == nullptr);
    }

    std::string c(const char* ansi, const std::string& text) const {
        if (!color_) return text;
        return std::string(ansi) + text + "\033[0m";
    }

    std::string bold(const std::string& t) const { return c("\033[1m", t); }
    std::string dim(const std::string& t) const { return c("\033[2m", t); }
    std::string cyan(const std::string& t) const { return c("\033[1;36m", t); }
    std::string green(const std::string& t) const { return c("\033[1;32m", t); }
    std::string yellow(const std::string& t) const { return c("\033[1;33m", t); }
    std::string magenta(const std::string& t) const { return c("\033[1;35m", t); }

    static std::size_t displayColumns(const std::string& s) {
        std::size_t cols = 0;
        bool inEscape = false;
        for (unsigned char ch : s) {
            if (inEscape) {
                if (ch == 'm') inEscape = false;
                continue;
            }
            if (ch == '\033') {
                inEscape = true;
                continue;
            }
            if ((ch & 0xC0u) != 0x80u) {
                ++cols;
            }
        }
        return cols;
    }

    static std::string repeatStr(const char* unit, std::size_t n) {
        std::string out;
        out.reserve(n * std::strlen(unit));
        for (std::size_t i = 0; i < n; ++i) out += unit;
        return out;
    }

    void banner(const std::string& title, const std::string& subtitle) const {
        const std::string h = repeatStr("═", kInnerWidth);
        std::cout << cyan("╔" + h + "╗") << "\n";
        printBoxLine(bold(title), "║", "\033[1;36m");
        printBoxLine(dim(subtitle), "║", "\033[1;36m");
        std::cout << cyan("╚" + h + "╝") << "\n\n";
    }

    void cardHeader(const std::string& title, const std::string& badge) const {
        const std::string h = repeatStr("─", kInnerWidth);
        std::cout << cyan("┌" + h + "┐") << "\n";
        const std::size_t gap = (kInnerWidth > 2 + displayColumns(title) + displayColumns(badge))
                                    ? (kInnerWidth - 2 - displayColumns(title) - displayColumns(badge))
                                    : 1;
        printBoxLine(bold(title) + std::string(gap, ' ') + badge, "│", "\033[1;36m");
        std::cout << cyan("├" + h + "┤") << "\n";
    }

    void cardSection(const std::string& title) const {
        const std::string label = " " + title + " ";
        const std::size_t left = 2;
        const std::size_t cols = displayColumns(label);
        const std::size_t right = (kInnerWidth > left + cols) ? (kInnerWidth - left - cols) : 0;
        std::cout << cyan("├" + repeatStr("─", left))
                  << yellow(label)
                  << cyan(repeatStr("─", right) + "┤") << "\n";
    }

    void cardRow(const std::string& key, const std::string& value) const {
        constexpr std::size_t kKeyCols = 23;
        const std::size_t keyLen = displayColumns(key);
        const std::string pad = (kKeyCols > keyLen) ? std::string(kKeyCols - keyLen, ' ') : " ";
        const std::string prefix = dim(key) + pad + ": ";
        const std::size_t prefixCols = kKeyCols + 2;
        const std::size_t maxValCols = (kInnerWidth > prefixCols + 2) ? (kInnerWidth - prefixCols - 2) : 20;

        if (displayColumns(value) <= maxValCols) {
            printBoxLine(prefix + value, "│", "\033[1;36m");
            return;
        }

        // Wrap plain-text long lines cleanly along spaces while keeping key alignment.
        std::size_t pos = 0;
        bool first = true;
        while (pos < value.size()) {
            std::size_t end = pos;
            std::size_t lastSpace = std::string::npos;
            std::size_t cols = 0;
            bool inEsc = false;
            while (end < value.size()) {
                unsigned char ch = static_cast<unsigned char>(value[end]);
                if (inEsc) {
                    if (ch == 'm') inEsc = false;
                    ++end;
                    continue;
                }
                if (ch == '\033') {
                    inEsc = true;
                    ++end;
                    continue;
                }
                if ((ch & 0xC0u) != 0x80u) {
                    if (cols >= maxValCols) break;
                    if (ch == ' ') lastSpace = end;
                    ++cols;
                }
                ++end;
            }
            if (end < value.size() && lastSpace != std::string::npos && lastSpace > pos) {
                end = lastSpace;
            }
            std::string chunk = value.substr(pos, end - pos);
            const std::string linePrefix = first ? prefix : std::string(prefixCols, ' ');
            printBoxLine(linePrefix + chunk, "│", "\033[1;36m");
            first = false;
            pos = end;
            while (pos < value.size() && value[pos] == ' ') ++pos;
        }
    }

    void cardText(const std::string& text) const {
        printBoxLine(text, "│", "\033[1;36m");
    }

    void cardFooter() const {
        std::cout << cyan("└" + repeatStr("─", kInnerWidth) + "┘") << "\n\n";
    }

    std::string makeBar(double value, double maxValue, std::size_t width = 18) const {
        if (maxValue <= 0.0) return repeatStr("░", width);
        double ratio = std::clamp(value / maxValue, 0.0, 1.0);
        std::size_t filled = static_cast<std::size_t>(ratio * static_cast<double>(width) + 0.5);
        std::string bar = green(repeatStr("█", filled)) + dim(repeatStr("░", width - filled));
        return bar;
    }

private:
    static constexpr std::size_t kInnerWidth = 96;
    bool color_ = false;

    void printBoxLine(const std::string& content, const char* border, const char* borderAnsi) const {
        const std::string line = " " + content;
        const std::size_t cols = displayColumns(line);
        const std::string pad = (kInnerWidth > cols) ? std::string(kInnerWidth - cols, ' ') : "";
        const std::string b = color_ ? (std::string(borderAnsi) + border + "\033[0m") : std::string(border);
        std::cout << b << line << pad << b << "\n";
    }
};

void printDeviceSpecs(const Ui& ui, uint32_t index, VkPhysicalDevice physDev) {
    uint32_t extCount = 0;
    VK_CHECK(vkEnumerateDeviceExtensionProperties(physDev, nullptr, &extCount, nullptr));
    std::vector<VkExtensionProperties> extensions(extCount);
    if (extCount > 0) {
        VK_CHECK(vkEnumerateDeviceExtensionProperties(physDev, nullptr, &extCount, extensions.data()));
    }

    VkPhysicalDeviceProperties baseProps{};
    vkGetPhysicalDeviceProperties(physDev, &baseProps);

    VkPhysicalDeviceDriverProperties driverProps{};
    driverProps.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES;

    VkPhysicalDeviceSubgroupProperties subgroupProps{};
    subgroupProps.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_PROPERTIES;

    VkPhysicalDeviceSubgroupSizeControlProperties subgroupCtrlProps{};
    subgroupCtrlProps.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_SIZE_CONTROL_PROPERTIES;

    VkPhysicalDeviceShaderCorePropertiesAMD amdCoreProps{};
    amdCoreProps.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_CORE_PROPERTIES_AMD;

    VkPhysicalDeviceShaderCoreProperties2AMD amdCoreProps2{};
    amdCoreProps2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_CORE_PROPERTIES_2_AMD;

    VkPhysicalDevicePCIBusInfoPropertiesEXT pciBusProps{};
    pciBusProps.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PCI_BUS_INFO_PROPERTIES_EXT;

    VkPhysicalDeviceProperties2 props2{};
    props2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;

    void** nextProp = &props2.pNext;
    auto chainProp = [&](auto& s) {
        *nextProp = &s;
        nextProp = &s.pNext;
    };

    if (baseProps.apiVersion >= VK_API_VERSION_1_2) chainProp(driverProps);
    if (baseProps.apiVersion >= VK_API_VERSION_1_1) chainProp(subgroupProps);
    if (baseProps.apiVersion >= VK_API_VERSION_1_3 ||
        hasExtension(extensions, VK_EXT_SUBGROUP_SIZE_CONTROL_EXTENSION_NAME)) {
        chainProp(subgroupCtrlProps);
    }

    const bool hasAmdCore = hasExtension(extensions, VK_AMD_SHADER_CORE_PROPERTIES_EXTENSION_NAME);
    const bool hasAmdCore2 = hasExtension(extensions, VK_AMD_SHADER_CORE_PROPERTIES_2_EXTENSION_NAME);
    const bool hasPciBus = hasExtension(extensions, VK_EXT_PCI_BUS_INFO_EXTENSION_NAME);
    const bool hasShaderFma = hasExtension(extensions, VK_KHR_SHADER_FMA_EXTENSION_NAME);

    if (hasAmdCore) chainProp(amdCoreProps);
    if (hasAmdCore2) chainProp(amdCoreProps2);
    if (hasPciBus) chainProp(pciBusProps);

    vkGetPhysicalDeviceProperties2(physDev, &props2);

    VkPhysicalDeviceVulkan12Features vk12Features{};
    vk12Features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;

    VkPhysicalDeviceVulkan13Features vk13Features{};
    vk13Features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;

    VkPhysicalDeviceFeatures2 features2{};
    features2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;

    void** nextFeat = &features2.pNext;
    auto chainFeat = [&](auto& s) {
        *nextFeat = &s;
        nextFeat = &s.pNext;
    };
    if (baseProps.apiVersion >= VK_API_VERSION_1_2) chainFeat(vk12Features);
    if (baseProps.apiVersion >= VK_API_VERSION_1_3) chainFeat(vk13Features);

    vkGetPhysicalDeviceFeatures2(physDev, &features2);

    const bool hasMemBudget = hasExtension(extensions, VK_EXT_MEMORY_BUDGET_EXTENSION_NAME);
    VkPhysicalDeviceMemoryBudgetPropertiesEXT budgetProps{};
    budgetProps.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_BUDGET_PROPERTIES_EXT;

    VkPhysicalDeviceMemoryProperties2 memProps2{};
    memProps2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2;
    if (hasMemBudget) {
        memProps2.pNext = &budgetProps;
    }
    vkGetPhysicalDeviceMemoryProperties2(physDev, &memProps2);
    const auto& memProps = memProps2.memoryProperties;

    uint32_t qfCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(physDev, &qfCount, nullptr);
    std::vector<VkQueueFamilyProperties> queueFamilies(qfCount);
    if (qfCount > 0) {
        vkGetPhysicalDeviceQueueFamilyProperties(physDev, &qfCount, queueFamilies.data());
    }

    VulkanDeviceContext devCtx(physDev, baseProps, queueFamilies);

    const std::string badge = (baseProps.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU)
                                  ? ui.magenta("[CPU SOFTWARE]")
                                  : ui.green("[GPU HARDWARE]");
    ui.cardHeader("Device #" + std::to_string(index) + ": " + baseProps.deviceName, badge);

    // 1. Identity & Driver
    ui.cardRow("Device Type", formatDeviceType(baseProps.deviceType));
    {
        std::ostringstream oss;
        oss << formatVendorName(baseProps.vendorID)
            << " (0x" << std::hex << std::setw(4) << std::setfill('0') << baseProps.vendorID
            << " : 0x" << std::setw(4) << baseProps.deviceID << ")";
        ui.cardRow("Vendor / Device ID", oss.str());
    }
    ui.cardRow("Vulkan API / Driver",
               formatApiVersion(baseProps.apiVersion) + "  |  driver " +
                   formatDriverVersion(baseProps.vendorID, baseProps.driverVersion));
    if (baseProps.apiVersion >= VK_API_VERSION_1_2) {
        ui.cardRow("Driver Info", std::string(driverProps.driverName) + " (" + driverProps.driverInfo + ")");
    }
    if (hasPciBus) {
        std::ostringstream oss;
        oss << std::hex << std::setfill('0')
            << std::setw(4) << pciBusProps.pciDomain << ":"
            << std::setw(2) << pciBusProps.pciBus << ":"
            << std::setw(2) << pciBusProps.pciDevice << "."
            << pciBusProps.pciFunction;
        ui.cardRow("PCI Bus Location", oss.str());
    }

    // 2. ALU & SIMD Execution Units
    ui.cardSection("ALU & SIMD Execution Units");
    if (baseProps.apiVersion >= VK_API_VERSION_1_1) {
        std::string laneStr = ui.bold(std::to_string(subgroupProps.subgroupSize) + " lanes") +
                              " (lockstep subgroup/wavefront width)";
        if (baseProps.apiVersion >= VK_API_VERSION_1_3 ||
            hasExtension(extensions, VK_EXT_SUBGROUP_SIZE_CONTROL_EXTENSION_NAME)) {
            laneStr += " [range " + std::to_string(subgroupCtrlProps.minSubgroupSize) +
                       "-" + std::to_string(subgroupCtrlProps.maxSubgroupSize) + "]";
        }
        ui.cardRow("Subgroup / Lane Width", laneStr);
        ui.cardRow("Subgroup ALU Ops", formatSubgroupOps(subgroupProps.supportedOperations));
    }

    if (hasAmdCore) {
        const uint32_t totalConfiguredCUs = amdCoreProps.shaderEngineCount *
                                            amdCoreProps.shaderArraysPerEngineCount *
                                            amdCoreProps.computeUnitsPerShaderArray;
        const uint32_t activeCUs = hasAmdCore2 ? amdCoreProps2.activeComputeUnitCount : totalConfiguredCUs;
        const uint32_t activeSimdUnits = activeCUs * amdCoreProps.simdPerComputeUnit;

        ui.cardRow("Shader Topology",
                   std::to_string(amdCoreProps.shaderEngineCount) + " SE  |  " +
                       std::to_string(amdCoreProps.shaderArraysPerEngineCount) + " Array/SE  |  " +
                       ui.bold(std::to_string(activeCUs) + " Active CUs"));
        ui.cardRow("SIMD Units",
                   ui.bold(std::to_string(activeSimdUnits) + " total") + " (" +
                       std::to_string(amdCoreProps.simdPerComputeUnit) + " SIMD/CU, max " +
                       std::to_string(amdCoreProps.wavefrontsPerSimd) + " waves/SIMD)");
    } else {
        ui.cardRow("Shader Core Topology", ui.dim("Not exposed (no vendor shader-core extension)"));
    }

    std::string aluTypes = "FP32";
    if (features2.features.shaderFloat64) aluTypes += ", FP64";
    if (baseProps.apiVersion >= VK_API_VERSION_1_2 && vk12Features.shaderFloat16) aluTypes += ", FP16";
    aluTypes += ", INT32";
    if (features2.features.shaderInt64) aluTypes += ", INT64";
    if (features2.features.shaderInt16) aluTypes += ", INT16";
    if (baseProps.apiVersion >= VK_API_VERSION_1_2 && vk12Features.shaderInt8) aluTypes += ", INT8";
    ui.cardRow("ALU Operand Types", aluTypes);

    ui.cardRow("ALU Special Ops",
               std::string("IntDotProduct=") +
                   ((baseProps.apiVersion >= VK_API_VERSION_1_3 && vk13Features.shaderIntegerDotProduct) ? "yes" : "no") +
                   "  |  VK_KHR_shader_fma=" + (hasShaderFma ? "yes" : "no"));

    const auto aluRes = benchmarkAluThroughput(devCtx, memProps);
    if (aluRes.supported) {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(2) << aluRes.gflops << " GFLOP/s";
        std::ostringstream meta;
        meta << " (" << aluRes.workgroups << "x" << aluRes.localSize << " threads x "
             << aluRes.itersPerThread << " iters in "
             << std::fixed << std::setprecision(3) << (aluRes.elapsedSeconds * 1000.0) << " ms)";
        ui.cardRow("FP32 FMA Throughput", ui.green(oss.str()) + ui.dim(meta.str()));
    } else {
        ui.cardRow("FP32 FMA Throughput", ui.dim("Unavailable (" + aluRes.note + ")"));
    }

    // 3. Cache, On-Chip SRAM & Coherency
    ui.cardSection("Cache, On-Chip SRAM & Coherency");
    ui.cardRow("Hardware L1 / L2 / L3", ui.dim("Not exposed statically by Vulkan (see sweep below)"));
    ui.cardRow("Shared Memory (LDS)",
               ui.bold(std::to_string(baseProps.limits.maxComputeSharedMemorySize / 1024) + " KiB") +
                   " / workgroup (on-chip scratchpad SRAM)");
    if (hasAmdCore) {
        const VkDeviceSize sgprBytes = static_cast<VkDeviceSize>(amdCoreProps.sgprsPerSimd) * 4;
        const VkDeviceSize vgprBytes = static_cast<VkDeviceSize>(amdCoreProps.vgprsPerSimd) * 4 * amdCoreProps.wavefrontSize;
        ui.cardRow("Register File / SIMD",
                   std::to_string(amdCoreProps.sgprsPerSimd) + " SGPRs (" + formatBytes(sgprBytes) + ")");
        ui.cardRow("Vector Regs / SIMD",
                   std::to_string(amdCoreProps.vgprsPerSimd) + " VGPRs (" + formatBytes(vgprBytes) + ")");
        ui.cardRow("Reg Alloc Step",
                   "SGPR min=" + std::to_string(amdCoreProps.minSgprAllocation) +
                       " step=" + std::to_string(amdCoreProps.sgprAllocationGranularity) +
                       "  |  VGPR min=" + std::to_string(amdCoreProps.minVgprAllocation) +
                       " step=" + std::to_string(amdCoreProps.vgprAllocationGranularity));
    }
    ui.cardRow("Cache Flush Atom",
               std::to_string(baseProps.limits.nonCoherentAtomSize) + " B (nonCoherentAtomSize)");
    ui.cardRow("Map / Copy Alignment",
               "map=" + std::to_string(baseProps.limits.minMemoryMapAlignment) +
                   " B  |  copyOffset=" + std::to_string(baseProps.limits.optimalBufferCopyOffsetAlignment) + " B");

    uint32_t hostCachedCount = 0;
    uint32_t deviceUncachedCount = 0;
    for (uint32_t i = 0; i < memProps.memoryTypeCount; ++i) {
        const auto f = memProps.memoryTypes[i].propertyFlags;
        if (f & VK_MEMORY_PROPERTY_HOST_CACHED_BIT) ++hostCachedCount;
        if (f & VK_MEMORY_PROPERTY_DEVICE_UNCACHED_BIT_AMD) ++deviceUncachedCount;
    }
    ui.cardRow("Memory Cache Types",
               std::to_string(memProps.memoryTypeCount) + " total (" +
                   std::to_string(hostCachedCount) + " HOST_CACHED, " +
                   std::to_string(deviceUncachedCount) + " DEVICE_UNCACHED_AMD)");

    // 4. Compute Limits, Queues & Memory Heaps
    ui.cardSection("Compute Limits, Queues & Memory Heaps");
    ui.cardRow("Max Workgroup Invoc.",
               std::to_string(baseProps.limits.maxComputeWorkGroupInvocations) + " threads  [" +
                   std::to_string(baseProps.limits.maxComputeWorkGroupSize[0]) + " x " +
                   std::to_string(baseProps.limits.maxComputeWorkGroupSize[1]) + " x " +
                   std::to_string(baseProps.limits.maxComputeWorkGroupSize[2]) + "]");
    {
        std::ostringstream oss;
        oss << baseProps.limits.timestampPeriod << " ns/tick (hardware timer, NOT shader clock)";
        ui.cardRow("Timestamp Counter", oss.str());
    }
    for (uint32_t i = 0; i < qfCount; ++i) {
        ui.cardRow("Queue Family #" + std::to_string(i),
                   std::to_string(queueFamilies[i].queueCount) + "x  [" +
                       formatQueueFlags(queueFamilies[i].queueFlags) + "]");
    }
    for (uint32_t i = 0; i < memProps.memoryHeapCount; ++i) {
        const bool isDeviceLocal = (memProps.memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) != 0;
        std::string val = formatBytes(memProps.memoryHeaps[i].size) +
                          (isDeviceLocal ? " [DEVICE_LOCAL]" : " [HOST / SYSTEM]");
        if (hasMemBudget) {
            val += "  |  budget " + formatBytes(budgetProps.heapBudget[i]);
        }
        ui.cardRow("Memory Heap #" + std::to_string(i), val);
    }

    // 5. Empirical RAM & Cache Working-Set Bandwidth Sweep
    ui.cardSection("RAM & Cache Bandwidth Sweep (vkCmdCopyBuffer)");

    struct SweepEntry {
        std::string label;
        BandwidthResult res;
    };
    std::vector<SweepEntry> entries;

    entries.push_back({"Host-Visible RAM",
                       benchmarkCopyBandwidth(
                           devCtx, memProps,
                           VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                           VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                           64ull * 1024ull * 1024ull, 8)});

    struct SweepPoint {
        VkDeviceSize bytes;
        uint32_t iters;
        const char* label;
    };
    const std::array<SweepPoint, 5> kSweepPoints{{
        {256ull * 1024ull,         256, "Working Set  256 KiB"},
        {1ull * 1024ull * 1024ull,  64, "Working Set    1 MiB"},
        {4ull * 1024ull * 1024ull,  16, "Working Set    4 MiB"},
        {16ull * 1024ull * 1024ull,  4, "Working Set   16 MiB"},
        {64ull * 1024ull * 1024ull,  8, "Working Set   64 MiB"},
    }};
    for (const auto& pt : kSweepPoints) {
        entries.push_back({pt.label,
                           benchmarkCopyBandwidth(
                               devCtx, memProps, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0, pt.bytes, pt.iters)});
    }

    double maxPayload = 1.0;
    for (const auto& e : entries) {
        if (e.res.supported) maxPayload = std::max(maxPayload, e.res.payloadGBps);
    }

    for (const auto& e : entries) {
        if (!e.res.supported) {
            ui.cardRow(e.label, ui.dim("Unavailable (" + e.res.note + ")"));
            continue;
        }
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(2)
            << std::setw(6) << e.res.payloadGBps << " GB/s"
            << " (" << std::setw(6) << e.res.totalTrafficGBps << " R+W) "
            << ui.makeBar(e.res.payloadGBps, maxPayload, 16)
            << ui.dim("  " + std::to_string(e.res.iterations) + "x, " +
                      [&]() {
                          std::ostringstream t;
                          t << std::fixed << std::setprecision(1) << (e.res.elapsedSeconds * 1000.0) << "ms";
                          return t.str();
                      }());
        ui.cardRow(e.label, oss.str());
    }

    ui.cardFooter();
}

void printVulkanLimitations(const Ui& ui) {
    ui.cardHeader("Vulkan API Scope & Limitations", ui.yellow("[NOTE]"));
    ui.cardRow("Host CPU Hardware",
               "Physical CPU model, cores, clocks & AVX flags are outside Vulkan "
               "(only software rasterizers like llvmpipe appear as CPU devices).");
    ui.cardRow("GPU / CPU Clocks", "timestampPeriod is timer resolution, not shader or core MHz.");
    ui.cardRow("L1 / L2 / L3 Caches", "Not exposed statically; infer cache tiers from the sweep bars above.");
    ui.cardRow("Max Wattage (TDP)", "Vulkan provides no power-cap, PPT, or thermal telemetry API.");
    ui.cardRow("Static RAM Speed", "DDR MT/s & bus width are unavailable; GB/s is measured empirically.");
    ui.cardFooter();
}

} // namespace specs

int main() {
    specs::Ui ui;
    try {
        specs::VulkanInstance instance;
        ui.banner("HELLO-SPECS  //  Pure-Vulkan Hardware, ALU, Cache & RAM Inspector",
                  "Vulkan Loader v" + specs::formatApiVersion(instance.loaderVersion()) +
                      "  |  100% Pure Vulkan API (no /proc, /sys, or OS probes)");

        const auto devices = instance.enumeratePhysicalDevices();
        if (devices.empty()) {
            std::cout << "No Vulkan physical devices found.\n";
            return 1;
        }

        for (uint32_t i = 0; i < static_cast<uint32_t>(devices.size()); ++i) {
            specs::printDeviceSpecs(ui, i, devices[i]);
        }
        specs::printVulkanLimitations(ui);
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Fatal error: " << ex.what() << "\n";
        return 1;
    }
}
