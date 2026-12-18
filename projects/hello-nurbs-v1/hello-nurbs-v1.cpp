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

constexpr uint32_t kDefaultWidth = 900;
constexpr uint32_t kDefaultHeight = 900;
constexpr int kMaxFramesInFlight = 2;
constexpr float kPi = 3.14159265358979323846f;

/*
 * Embedded SPIR-V vertex shader compiled with glslc from:
 *   #version 450
 *   layout(location = 0) in vec3 inPos;
 *   layout(location = 1) in vec3 inNormal;
 *   layout(location = 2) in vec3 inColor;
 *   layout(push_constant) uniform PushConstants {
 *       mat4 mvp;
 *       mat4 model;
 *   } pc;
 *   layout(location = 0) out vec3 fragNormal;
 *   layout(location = 1) out vec3 fragColor;
 *   layout(location = 2) out vec3 fragWorldPos;
 *   void main() {
 *       vec4 worldPos = pc.model * vec4(inPos, 1.0);
 *       gl_Position = pc.mvp * vec4(inPos, 1.0);
 *       fragNormal = normalize(mat3(pc.model) * inNormal);
 *       fragColor = inColor;
 *       fragWorldPos = worldPos.xyz;
 *   }
 */
static const uint32_t kVertShaderSpirv[] =
{0x07230203,0x00010000,0x000d000b,0x00000044,
0x00000000,0x00020011,0x00000001,0x0006000b,
0x00000001,0x4c534c47,0x6474732e,0x3035342e,
0x00000000,0x0003000e,0x00000000,0x00000001,
0x000c000f,0x00000000,0x00000004,0x6e69616d,
0x00000000,0x00000015,0x00000022,0x0000002f,
0x0000003a,0x0000003e,0x0000003f,0x00000041,
0x00030003,0x00000002,0x000001c2,0x000a0004,
0x475f4c47,0x4c474f4f,0x70635f45,0x74735f70,
0x5f656c79,0x656e696c,0x7269645f,0x69746365,
0x00006576,0x00080004,0x475f4c47,0x4c474f4f,
0x6e695f45,0x64756c63,0x69645f65,0x74636572,
0x00657669,0x00040005,0x00000004,0x6e69616d,
0x00000000,0x00050005,0x00000009,0x6c726f77,
0x736f5064,0x00000000,0x00060005,0x0000000b,
0x68737550,0x736e6f43,0x746e6174,0x00000073,
0x00040006,0x0000000b,0x00000000,0x0070766d,
0x00050006,0x0000000b,0x00000001,0x65646f6d,
0x0000006c,0x00030005,0x0000000d,0x00006370,
0x00040005,0x00000015,0x6f506e69,0x00000073,
0x00060005,0x00000020,0x505f6c67,0x65567265,
0x78657472,0x00000000,0x00060006,0x00000020,
0x00000000,0x505f6c67,0x7469736f,0x006e6f69,
0x00070006,0x00000020,0x00000001,0x505f6c67,
0x746e696f,0x657a6953,0x00000000,0x00070006,
0x00000020,0x00000002,0x435f6c67,0x4470696c,
0x61747369,0x0065636e,0x00070006,0x00000020,
0x00000003,0x435f6c67,0x446c6c75,0x61747369,
0x0065636e,0x00030005,0x00000022,0x00000000,
0x00050005,0x0000002f,0x67617266,0x6d726f4e,
0x00006c61,0x00050005,0x0000003a,0x6f4e6e69,
0x6c616d72,0x00000000,0x00050005,0x0000003e,
0x67617266,0x6f6c6f43,0x00000072,0x00040005,
0x0000003f,0x6f436e69,0x00726f6c,0x00060005,
0x00000041,0x67617266,0x6c726f57,0x736f5064,
0x00000000,0x00030047,0x0000000b,0x00000002,
0x00040048,0x0000000b,0x00000000,0x00000005,
0x00050048,0x0000000b,0x00000000,0x00000007,
0x00000010,0x00050048,0x0000000b,0x00000000,
0x00000023,0x00000000,0x00040048,0x0000000b,
0x00000001,0x00000005,0x00050048,0x0000000b,
0x00000001,0x00000007,0x00000010,0x00050048,
0x0000000b,0x00000001,0x00000023,0x00000040,
0x00040047,0x00000015,0x0000001e,0x00000000,
0x00030047,0x00000020,0x00000002,0x00050048,
0x00000020,0x00000000,0x0000000b,0x00000000,
0x00050048,0x00000020,0x00000001,0x0000000b,
0x00000001,0x00050048,0x00000020,0x00000002,
0x0000000b,0x00000003,0x00050048,0x00000020,
0x00000003,0x0000000b,0x00000004,0x00040047,
0x0000002f,0x0000001e,0x00000000,0x00040047,
0x0000003a,0x0000001e,0x00000001,0x00040047,
0x0000003e,0x0000001e,0x00000001,0x00040047,
0x0000003f,0x0000001e,0x00000002,0x00040047,
0x00000041,0x0000001e,0x00000002,0x00020013,
0x00000002,0x00030021,0x00000003,0x00000002,
0x00030016,0x00000006,0x00000020,0x00040017,
0x00000007,0x00000006,0x00000004,0x00040020,
0x00000008,0x00000007,0x00000007,0x00040018,
0x0000000a,0x00000007,0x00000004,0x0004001e,
0x0000000b,0x0000000a,0x0000000a,0x00040020,
0x0000000c,0x00000009,0x0000000b,0x0004003b,
0x0000000c,0x0000000d,0x00000009,0x00040015,
0x0000000e,0x00000020,0x00000001,0x0004002b,
0x0000000e,0x0000000f,0x00000001,0x00040020,
0x00000010,0x00000009,0x0000000a,0x00040017,
0x00000013,0x00000006,0x00000003,0x00040020,
0x00000014,0x00000001,0x00000013,0x0004003b,
0x00000014,0x00000015,0x00000001,0x0004002b,
0x00000006,0x00000017,0x3f800000,0x00040015,
0x0000001d,0x00000020,0x00000000,0x0004002b,
0x0000001d,0x0000001e,0x00000001,0x0004001c,
0x0000001f,0x00000006,0x0000001e,0x0006001e,
0x00000020,0x00000007,0x00000006,0x0000001f,
0x0000001f,0x00040020,0x00000021,0x00000003,
0x00000020,0x0004003b,0x00000021,0x00000022,
0x00000003,0x0004002b,0x0000000e,0x00000023,
0x00000000,0x00040020,0x0000002c,0x00000003,
0x00000007,0x00040020,0x0000002e,0x00000003,
0x00000013,0x0004003b,0x0000002e,0x0000002f,
0x00000003,0x00040018,0x00000032,0x00000013,
0x00000003,0x0004003b,0x00000014,0x0000003a,
0x00000001,0x0004003b,0x0000002e,0x0000003e,
0x00000003,0x0004003b,0x00000014,0x0000003f,
0x00000001,0x0004003b,0x0000002e,0x00000041,
0x00000003,0x00050036,0x00000002,0x00000004,
0x00000000,0x00000003,0x000200f8,0x00000005,
0x0004003b,0x00000008,0x00000009,0x00000007,
0x00050041,0x00000010,0x00000011,0x0000000d,
0x0000000f,0x0004003d,0x0000000a,0x00000012,
0x00000011,0x0004003d,0x00000013,0x00000016,
0x00000015,0x00050051,0x00000006,0x00000018,
0x00000016,0x00000000,0x00050051,0x00000006,
0x00000019,0x00000016,0x00000001,0x00050051,
0x00000006,0x0000001a,0x00000016,0x00000002,
0x00070050,0x00000007,0x0000001b,0x00000018,
0x00000019,0x0000001a,0x00000017,0x00050091,
0x00000007,0x0000001c,0x00000012,0x0000001b,
0x0003003e,0x00000009,0x0000001c,0x00050041,
0x00000010,0x00000024,0x0000000d,0x00000023,
0x0004003d,0x0000000a,0x00000025,0x00000024,
0x0004003d,0x00000013,0x00000026,0x00000015,
0x00050051,0x00000006,0x00000027,0x00000026,
0x00000000,0x00050051,0x00000006,0x00000028,
0x00000026,0x00000001,0x00050051,0x00000006,
0x00000029,0x00000026,0x00000002,0x00070050,
0x00000007,0x0000002a,0x00000027,0x00000028,
0x00000029,0x00000017,0x00050091,0x00000007,
0x0000002b,0x00000025,0x0000002a,0x00050041,
0x0000002c,0x0000002d,0x00000022,0x00000023,
0x0003003e,0x0000002d,0x0000002b,0x00050041,
0x00000010,0x00000030,0x0000000d,0x0000000f,
0x0004003d,0x0000000a,0x00000031,0x00000030,
0x00050051,0x00000007,0x00000033,0x00000031,
0x00000000,0x0008004f,0x00000013,0x00000034,
0x00000033,0x00000033,0x00000000,0x00000001,
0x00000002,0x00050051,0x00000007,0x00000035,
0x00000031,0x00000001,0x0008004f,0x00000013,
0x00000036,0x00000035,0x00000035,0x00000000,
0x00000001,0x00000002,0x00050051,0x00000007,
0x00000037,0x00000031,0x00000002,0x0008004f,
0x00000013,0x00000038,0x00000037,0x00000037,
0x00000000,0x00000001,0x00000002,0x00060050,
0x00000032,0x00000039,0x00000034,0x00000036,
0x00000038,0x0004003d,0x00000013,0x0000003b,
0x0000003a,0x00050091,0x00000013,0x0000003c,
0x00000039,0x0000003b,0x0006000c,0x00000013,
0x0000003d,0x00000001,0x00000045,0x0000003c,
0x0003003e,0x0000002f,0x0000003d,0x0004003d,
0x00000013,0x00000040,0x0000003f,0x0003003e,
0x0000003e,0x00000040,0x0004003d,0x00000007,
0x00000042,0x00000009,0x0008004f,0x00000013,
0x00000043,0x00000042,0x00000042,0x00000000,
0x00000001,0x00000002,0x0003003e,0x00000041,
0x00000043,0x000100fd,0x00010038};

/*
 * Embedded SPIR-V fragment shader compiled with glslc from:
 *   #version 450
 *   layout(location = 0) in vec3 fragNormal;
 *   layout(location = 1) in vec3 fragColor;
 *   layout(location = 2) in vec3 fragWorldPos;
 *   layout(location = 0) out vec4 outColor;
 *   void main() {
 *       vec3 N = normalize(fragNormal);
 *       if (!gl_FrontFacing) {
 *           N = -N;
 *       }
 *       vec3 L = normalize(vec3(0.20, 0.30, 1.0));
 *       float diff = max(dot(N, L), 0.0);
 *       float light = 0.72 + 0.28 * diff;
 *       outColor = vec4(fragColor * light, 1.0);
 *   }
 */
static const uint32_t kFragShaderSpirv[] =
{0x07230203,0x00010000,0x000d000b,0x00000036,
0x00000000,0x00020011,0x00000001,0x0006000b,
0x00000001,0x4c534c47,0x6474732e,0x3035342e,
0x00000000,0x0003000e,0x00000000,0x00000001,
0x000a000f,0x00000004,0x00000004,0x6e69616d,
0x00000000,0x0000000b,0x00000010,0x0000002b,
0x0000002c,0x00000035,0x00030010,0x00000004,
0x00000007,0x00030003,0x00000002,0x000001c2,
0x000a0004,0x475f4c47,0x4c474f4f,0x70635f45,
0x74735f70,0x5f656c79,0x656e696c,0x7269645f,
0x69746365,0x00006576,0x00080004,0x475f4c47,
0x4c474f4f,0x6e695f45,0x64756c63,0x69645f65,
0x74636572,0x00657669,0x00040005,0x00000004,
0x6e69616d,0x00000000,0x00030005,0x00000009,
0x0000004e,0x00050005,0x0000000b,0x67617266,
0x6d726f4e,0x00006c61,0x00060005,0x00000010,
0x465f6c67,0x746e6f72,0x69636146,0x0000676e,
0x00030005,0x00000017,0x0000004c,0x00040005,
0x0000001d,0x66666964,0x00000000,0x00040005,
0x00000023,0x6867696c,0x00000074,0x00050005,
0x0000002b,0x4374756f,0x726f6c6f,0x00000000,
0x00050005,0x0000002c,0x67617266,0x6f6c6f43,
0x00000072,0x00060005,0x00000035,0x67617266,
0x6c726f57,0x736f5064,0x00000000,0x00040047,
0x0000000b,0x0000001e,0x00000000,0x00040047,
0x00000010,0x0000000b,0x00000011,0x00040047,
0x0000002b,0x0000001e,0x00000000,0x00040047,
0x0000002c,0x0000001e,0x00000001,0x00040047,
0x00000035,0x0000001e,0x00000002,0x00020013,
0x00000002,0x00030021,0x00000003,0x00000002,
0x00030016,0x00000006,0x00000020,0x00040017,
0x00000007,0x00000006,0x00000003,0x00040020,
0x00000008,0x00000007,0x00000007,0x00040020,
0x0000000a,0x00000001,0x00000007,0x0004003b,
0x0000000a,0x0000000b,0x00000001,0x00020014,
0x0000000e,0x00040020,0x0000000f,0x00000001,
0x0000000e,0x0004003b,0x0000000f,0x00000010,
0x00000001,0x0004002b,0x00000006,0x00000018,
0x3e40a8de,0x0004002b,0x00000006,0x00000019,
0x3e907ea6,0x0004002b,0x00000006,0x0000001a,
0x3f70d315,0x0006002c,0x00000007,0x0000001b,
0x00000018,0x00000019,0x0000001a,0x00040020,
0x0000001c,0x00000007,0x00000006,0x0004002b,
0x00000006,0x00000021,0x00000000,0x0004002b,
0x00000006,0x00000024,0x3f3851ec,0x0004002b,
0x00000006,0x00000025,0x3e8f5c29,0x00040017,
0x00000029,0x00000006,0x00000004,0x00040020,
0x0000002a,0x00000003,0x00000029,0x0004003b,
0x0000002a,0x0000002b,0x00000003,0x0004003b,
0x0000000a,0x0000002c,0x00000001,0x0004002b,
0x00000006,0x00000030,0x3f800000,0x0004003b,
0x0000000a,0x00000035,0x00000001,0x00050036,
0x00000002,0x00000004,0x00000000,0x00000003,
0x000200f8,0x00000005,0x0004003b,0x00000008,
0x00000009,0x00000007,0x0004003b,0x00000008,
0x00000017,0x00000007,0x0004003b,0x0000001c,
0x0000001d,0x00000007,0x0004003b,0x0000001c,
0x00000023,0x00000007,0x0004003d,0x00000007,
0x0000000c,0x0000000b,0x0006000c,0x00000007,
0x0000000d,0x00000001,0x00000045,0x0000000c,
0x0003003e,0x00000009,0x0000000d,0x0004003d,
0x0000000e,0x00000011,0x00000010,0x000400a8,
0x0000000e,0x00000012,0x00000011,0x000300f7,
0x00000014,0x00000000,0x000400fa,0x00000012,
0x00000013,0x00000014,0x000200f8,0x00000013,
0x0004003d,0x00000007,0x00000015,0x00000009,
0x0004007f,0x00000007,0x00000016,0x00000015,
0x0003003e,0x00000009,0x00000016,0x000200f9,
0x00000014,0x000200f8,0x00000014,0x0003003e,
0x00000017,0x0000001b,0x0004003d,0x00000007,
0x0000001e,0x00000009,0x0004003d,0x00000007,
0x0000001f,0x00000017,0x00050094,0x00000006,
0x00000020,0x0000001e,0x0000001f,0x0007000c,
0x00000006,0x00000022,0x00000001,0x00000028,
0x00000020,0x00000021,0x0003003e,0x0000001d,
0x00000022,0x0004003d,0x00000006,0x00000026,
0x0000001d,0x00050085,0x00000006,0x00000027,
0x00000025,0x00000026,0x00050081,0x00000006,
0x00000028,0x00000024,0x00000027,0x0003003e,
0x00000023,0x00000028,0x0004003d,0x00000007,
0x0000002d,0x0000002c,0x0004003d,0x00000006,
0x0000002e,0x00000023,0x0005008e,0x00000007,
0x0000002f,0x0000002d,0x0000002e,0x00050051,
0x00000006,0x00000031,0x0000002f,0x00000000,
0x00050051,0x00000006,0x00000032,0x0000002f,
0x00000001,0x00050051,0x00000006,0x00000033,
0x0000002f,0x00000002,0x00070050,0x00000029,
0x00000034,0x00000031,0x00000032,0x00000033,
0x00000030,0x0003003e,0x0000002b,0x00000034,
0x000100fd,0x00010038};

struct Vec2 {
    float x;
    float y;
};

struct Vec3 {
    float x;
    float y;
    float z;
};

struct Vec4 {
    float x;
    float y;
    float z;
    float w;
};

struct Mat4 {
    std::array<float, 16> m{}; // column-major

    static Mat4 identity() {
        Mat4 res;
        res.m = {
            1, 0, 0, 0,
            0, 1, 0, 0,
            0, 0, 1, 0,
            0, 0, 0, 1
        };
        return res;
    }

    static Mat4 translation(float tx, float ty, float tz) {
        Mat4 res = identity();
        res.m[12] = tx;
        res.m[13] = ty;
        res.m[14] = tz;
        return res;
    }

    static Mat4 perspectiveVulkan(float fovYRadians, float aspect, float nearZ, float farZ) {
        Mat4 res;
        const float f = 1.0f / std::tan(fovYRadians * 0.5f);
        res.m[0] = f / std::max(aspect, 1e-4f);
        res.m[5] = -f; // Flip Y for Vulkan NDC
        res.m[10] = farZ / (nearZ - farZ);
        res.m[11] = -1.0f;
        res.m[14] = (nearZ * farZ) / (nearZ - farZ);
        return res;
    }

    static Mat4 orthoVulkan(float left, float right, float bottom, float top, float nearZ, float farZ) {
        Mat4 res;
        res.m[0] = 2.0f / (right - left);
        res.m[5] = -2.0f / (top - bottom); // Flip Y for Vulkan NDC
        res.m[10] = -1.0f / (nearZ - farZ);
        res.m[12] = -(right + left) / (right - left);
        res.m[13] = (top + bottom) / (top - bottom);
        res.m[14] = -farZ / (nearZ - farZ);
        res.m[15] = 1.0f;
        return res;
    }
};

Mat4 operator*(const Mat4& a, const Mat4& b) {
    Mat4 res;
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k) {
                sum += a.m[k * 4 + row] * b.m[col * 4 + k];
            }
            res.m[col * 4 + row] = sum;
        }
    }
    return res;
}

Vec4 mulMat4Vec4(const Mat4& a, const Vec4& v) {
    return {
        a.m[0] * v.x + a.m[4] * v.y + a.m[8] * v.z + a.m[12] * v.w,
        a.m[1] * v.x + a.m[5] * v.y + a.m[9] * v.z + a.m[13] * v.w,
        a.m[2] * v.x + a.m[6] * v.y + a.m[10] * v.z + a.m[14] * v.w,
        a.m[3] * v.x + a.m[7] * v.y + a.m[11] * v.z + a.m[15] * v.w
    };
}

struct Quat {
    float w = 1.0f;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    static Quat fromAxisAngle(Vec3 axis, float radians) {
        const float len = std::sqrt(axis.x * axis.x + axis.y * axis.y + axis.z * axis.z);
        if (len < 1e-6f) {
            return {};
        }
        const float inv = 1.0f / len;
        const float half = radians * 0.5f;
        const float s = std::sin(half);
        return {std::cos(half), axis.x * inv * s, axis.y * inv * s, axis.z * inv * s};
    }

    Quat normalized() const {
        const float len = std::sqrt(w * w + x * x + y * y + z * z);
        if (len < 1e-8f) {
            return {};
        }
        const float inv = 1.0f / len;
        return {w * inv, x * inv, y * inv, z * inv};
    }

    Mat4 toMat4() const {
        const float xx = x * x;
        const float yy = y * y;
        const float zz = z * z;
        const float xy = x * y;
        const float xz = x * z;
        const float yz = y * z;
        const float wx = w * x;
        const float wy = w * y;
        const float wz = w * z;

        Mat4 res = Mat4::identity();
        res.m[0] = 1.0f - 2.0f * (yy + zz);
        res.m[1] = 2.0f * (xy + wz);
        res.m[2] = 2.0f * (xz - wy);

        res.m[4] = 2.0f * (xy - wz);
        res.m[5] = 1.0f - 2.0f * (xx + zz);
        res.m[6] = 2.0f * (yz + wx);

        res.m[8] = 2.0f * (xz + wy);
        res.m[9] = 2.0f * (yz - wx);
        res.m[10] = 1.0f - 2.0f * (xx + yy);
        return res;
    }
};

Quat operator*(const Quat& a, const Quat& b) {
    return {
        a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,
        a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
        a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
        a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w
    };
}

struct Vertex {
    Vec3 pos;
    Vec3 normal;
    Vec3 color;
};

struct PushConstants {
    Mat4 mvp;
    Mat4 model;
};

struct SceneGeometry {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    std::vector<uint32_t> lineIndices;
    std::array<Vec3, 3> triVertices{};
    Vec3 josephPos{};
};

struct Options {
    uint32_t width = kDefaultWidth;
    uint32_t height = kDefaultHeight;
    bool headless = false;
    bool validate = false;
    std::string outputPath = "hello-nurbs.ppm";
    bool outputExplicit = false;
    float yawDeg = 0.0f;
    float pitchDeg = 0.0f;
    float rollDeg = 0.0f;
    float cameraDist = 2.65f;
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

// ============================================================================
// NURBS Curve Representation & Cox-de Boor Evaluation
// ============================================================================

struct NurbsPoint {
    float x;
    float y;
    float w;
};

struct NurbsCurve {
    int degree = 1;
    std::vector<NurbsPoint> cp;
    std::vector<float> knots;
    int samples = 1;
};

Vec2 evalNurbs(const NurbsCurve& curve, float u) {
    const int n = static_cast<int>(curve.cp.size());
    const int p = curve.degree;
    const float uMin = curve.knots.front();
    const float uMax = curve.knots.back();

    if (u <= uMin + 1e-6f) {
        return {curve.cp.front().x, curve.cp.front().y};
    }
    if (u >= uMax - 1e-6f) {
        return {curve.cp.back().x, curve.cp.back().y};
    }

    int span = p;
    for (int i = p; i < n; ++i) {
        if (u >= curve.knots[i] && u < curve.knots[i + 1]) {
            span = i;
            break;
        }
    }

    std::vector<float> left(static_cast<size_t>(p + 1), 0.0f);
    std::vector<float> right(static_cast<size_t>(p + 1), 0.0f);
    std::vector<float> basis(static_cast<size_t>(p + 1), 0.0f);
    basis[0] = 1.0f;

    for (int j = 1; j <= p; ++j) {
        left[j] = u - curve.knots[span + 1 - j];
        right[j] = curve.knots[span + j] - u;
        float saved = 0.0f;
        for (int r = 0; r < j; ++r) {
            const float denom = right[r + 1] + left[j - r];
            const float temp = (denom > 1e-8f) ? (basis[r] / denom) : 0.0f;
            basis[r] = saved + right[r + 1] * temp;
            saved = left[j - r] * temp;
        }
        basis[j] = saved;
    }

    float hx = 0.0f;
    float hy = 0.0f;
    float hw = 0.0f;
    for (int i = 0; i <= p; ++i) {
        const auto& pt = curve.cp[span - p + i];
        const float coeff = basis[i] * pt.w;
        hx += coeff * pt.x;
        hy += coeff * pt.y;
        hw += coeff;
    }
    const float invW = (std::abs(hw) > 1e-8f) ? (1.0f / hw) : 1.0f;
    return {hx * invW, hy * invW};
}

NurbsCurve nurbsLine(Vec2 p0, Vec2 p1) {
    return {1, {{p0.x, p0.y, 1.0f}, {p1.x, p1.y, 1.0f}}, {0.0f, 0.0f, 1.0f, 1.0f}, 1};
}

NurbsCurve nurbsQuadBezier(Vec2 p0, Vec2 p1, Vec2 p2, float w1 = 1.0f, int samples = 16) {
    return {
        2,
        {{p0.x, p0.y, 1.0f}, {p1.x, p1.y, w1}, {p2.x, p2.y, 1.0f}},
        {0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f},
        samples
    };
}

NurbsCurve nurbsCubicBezier(Vec2 p0, Vec2 p1, Vec2 p2, Vec2 p3, int samples = 24) {
    return {
        3,
        {
            {p0.x, p0.y, 1.0f},
            {p1.x, p1.y, 1.0f},
            {p2.x, p2.y, 1.0f},
            {p3.x, p3.y, 1.0f}
        },
        {0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f},
        samples
    };
}

NurbsCurve nurbsQuadArc(Vec2 center, float radius, float a0, float a1, int samples = 36) {
    const float sweep = a1 - a0;
    const int numArcs = std::max(1, static_cast<int>(std::ceil(std::abs(sweep) / (0.5f * kPi))));
    const float dTheta = sweep / static_cast<float>(numArcs);
    const float wMid = std::cos(std::abs(dTheta) * 0.5f);

    NurbsCurve curve;
    curve.degree = 2;
    curve.samples = samples;
    curve.cp.push_back({
        center.x + radius * std::cos(a0),
        center.y + radius * std::sin(a0),
        1.0f
    });

    for (int i = 0; i < numArcs; ++i) {
        const float startA = a0 + static_cast<float>(i) * dTheta;
        const float endA = startA + dTheta;
        const float midA = 0.5f * (startA + endA);
        const float midR = radius / wMid;
        curve.cp.push_back({
            center.x + midR * std::cos(midA),
            center.y + midR * std::sin(midA),
            wMid
        });
        curve.cp.push_back({
            center.x + radius * std::cos(endA),
            center.y + radius * std::sin(endA),
            1.0f
        });
    }

    curve.knots.push_back(0.0f);
    curve.knots.push_back(0.0f);
    curve.knots.push_back(0.0f);
    for (int i = 1; i < numArcs; ++i) {
        const float kv = static_cast<float>(i) / static_cast<float>(numArcs);
        curve.knots.push_back(kv);
        curve.knots.push_back(kv);
    }
    curve.knots.push_back(1.0f);
    curve.knots.push_back(1.0f);
    curve.knots.push_back(1.0f);
    return curve;
}

std::vector<Vec2> sampleNurbsLoop(
    const std::vector<NurbsCurve>& segments,
    Vec2 offset,
    float scale) {
    std::vector<Vec2> pts;
    for (const auto& seg : segments) {
        const float uMin = seg.knots.front();
        const float uMax = seg.knots.back();
        for (int i = 0; i < seg.samples; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(seg.samples);
            const float u = uMin + (uMax - uMin) * t;
            const Vec2 p = evalNurbs(seg, u);
            const Vec2 worldP = {offset.x + p.x * scale, offset.y + p.y * scale};
            if (pts.empty() ||
                std::hypot(worldP.x - pts.back().x, worldP.y - pts.back().y) > 1e-6f) {
                pts.push_back(worldP);
            }
        }
    }
    if (pts.size() > 1 &&
        std::hypot(pts.front().x - pts.back().x, pts.front().y - pts.back().y) <= 1e-6f) {
        pts.pop_back();
    }
    return pts;
}

// ============================================================================
// Polygon Hole-Bridging, Ear-Clipping Triangulation & 3D Extrusion
// ============================================================================

float cross2(Vec2 a, Vec2 b, Vec2 c) {
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

float signedArea(const std::vector<Vec2>& poly) {
    float area = 0.0f;
    const size_t n = poly.size();
    for (size_t i = 0; i < n; ++i) {
        const Vec2& a = poly[i];
        const Vec2& b = poly[(i + 1) % n];
        area += (a.x * b.y - b.x * a.y);
    }
    return 0.5f * area;
}

bool pointInTriangle2D(Vec2 p, Vec2 a, Vec2 b, Vec2 c) {
    const float c1 = cross2(a, b, p);
    const float c2 = cross2(b, c, p);
    const float c3 = cross2(c, a, p);
    return c1 >= -1e-6f && c2 >= -1e-6f && c3 >= -1e-6f;
}

std::vector<Vec2> bridgeHoleIntoOuter(
    const std::vector<Vec2>& outerCCW,
    const std::vector<Vec2>& holeCW) {
    size_t mIdx = 0;
    for (size_t i = 1; i < holeCW.size(); ++i) {
        if (holeCW[i].x > holeCW[mIdx].x ||
            (holeCW[i].x == holeCW[mIdx].x && holeCW[i].y > holeCW[mIdx].y)) {
            mIdx = i;
        }
    }
    const Vec2 M = holeCW[mIdx];

    float bestX = std::numeric_limits<float>::infinity();
    size_t bestEdge = 0;
    for (size_t i = 0; i < outerCCW.size(); ++i) {
        const Vec2& A = outerCCW[i];
        const Vec2& B = outerCCW[(i + 1) % outerCCW.size()];
        const bool crossesY = ((A.y <= M.y && B.y > M.y) || (B.y <= M.y && A.y > M.y));
        if (!crossesY) {
            continue;
        }
        const float t = (M.y - A.y) / (B.y - A.y);
        const float xHit = A.x + t * (B.x - A.x);
        if (xHit >= M.x - 1e-6f && xHit < bestX) {
            bestX = xHit;
            bestEdge = i;
        }
    }

    const Vec2& A = outerCCW[bestEdge];
    const Vec2& B = outerCCW[(bestEdge + 1) % outerCCW.size()];
    size_t pIdx = (A.x >= B.x) ? bestEdge : ((bestEdge + 1) % outerCCW.size());
    const Vec2 I = {bestX, M.y};
    Vec2 P = outerCCW[pIdx];

    // Check if any reflex vertex of outerCCW lies inside triangle (M, I, P)
    float bestDist2 = (P.x - M.x) * (P.x - M.x) + (P.y - M.y) * (P.y - M.y);
    const size_t nOut = outerCCW.size();
    for (size_t i = 0; i < nOut; ++i) {
        if (i == pIdx) {
            continue;
        }
        const Vec2& prev = outerCCW[(i + nOut - 1) % nOut];
        const Vec2& curr = outerCCW[i];
        const Vec2& next = outerCCW[(i + 1) % nOut];
        if (cross2(prev, curr, next) < 0.0f) { // reflex vertex
            const bool inside =
                (cross2(M, I, P) >= 0.0f)
                    ? pointInTriangle2D(curr, M, I, P)
                    : pointInTriangle2D(curr, M, P, I);
            if (inside) {
                const float d2 = (curr.x - M.x) * (curr.x - M.x) + (curr.y - M.y) * (curr.y - M.y);
                if (d2 < bestDist2) {
                    bestDist2 = d2;
                    pIdx = i;
                    P = curr;
                }
            }
        }
    }

    std::vector<Vec2> merged;
    merged.reserve(outerCCW.size() + holeCW.size() + 2);
    for (size_t i = 0; i <= pIdx; ++i) {
        merged.push_back(outerCCW[i]);
    }
    for (size_t k = 0; k <= holeCW.size(); ++k) {
        merged.push_back(holeCW[(mIdx + k) % holeCW.size()]);
    }
    for (size_t i = pIdx; i < outerCCW.size(); ++i) {
        merged.push_back(outerCCW[i]);
    }
    return merged;
}

std::vector<uint32_t> triangulateEarClipping(const std::vector<Vec2>& poly) {
    const size_t n = poly.size();
    if (n < 3) {
        return {};
    }

    std::vector<uint32_t> active(n);
    for (size_t i = 0; i < n; ++i) {
        active[i] = static_cast<uint32_t>(i);
    }

    std::vector<uint32_t> tris;
    tris.reserve((n - 2) * 3);

    size_t guard = 0;
    const size_t maxIter = n * n * 2;
    while (active.size() > 3 && guard < maxIter) {
        bool clipped = false;
        const size_t m = active.size();
        for (size_t i = 0; i < m; ++i) {
            const uint32_t iPrev = active[(i + m - 1) % m];
            const uint32_t iCurr = active[i];
            const uint32_t iNext = active[(i + 1) % m];

            const Vec2& a = poly[iPrev];
            const Vec2& b = poly[iCurr];
            const Vec2& c = poly[iNext];

            if (cross2(a, b, c) <= 1e-7f) {
                continue;
            }

            bool hasInteriorPoint = false;
            for (size_t j = 0; j < m; ++j) {
                const uint32_t idx = active[j];
                if (idx == iPrev || idx == iCurr || idx == iNext) {
                    continue;
                }
                const Vec2& p = poly[idx];
                // Ignore duplicate vertices from hole-bridging
                if ((std::abs(p.x - a.x) < 1e-6f && std::abs(p.y - a.y) < 1e-6f) ||
                    (std::abs(p.x - b.x) < 1e-6f && std::abs(p.y - b.y) < 1e-6f) ||
                    (std::abs(p.x - c.x) < 1e-6f && std::abs(p.y - c.y) < 1e-6f)) {
                    continue;
                }
                if (pointInTriangle2D(p, a, b, c)) {
                    hasInteriorPoint = true;
                    break;
                }
            }

            if (!hasInteriorPoint) {
                tris.push_back(iPrev);
                tris.push_back(iCurr);
                tris.push_back(iNext);
                active.erase(active.begin() + static_cast<std::ptrdiff_t>(i));
                clipped = true;
                break;
            }
        }
        if (!clipped) {
            break;
        }
        ++guard;
    }

    if (active.size() == 3) {
        tris.push_back(active[0]);
        tris.push_back(active[1]);
        tris.push_back(active[2]);
    }
    return tris;
}

void appendFlatNurbsShape(
    SceneGeometry& geo,
    const std::vector<Vec2>& outerLoop,
    const std::vector<Vec2>* holeLoop,
    float zPlane,
    Vec3 color) {
    std::vector<Vec2> outerCCW = outerLoop;
    if (signedArea(outerCCW) < 0.0f) {
        std::reverse(outerCCW.begin(), outerCCW.end());
    }

    std::vector<Vec2> merged = outerCCW;
    if (holeLoop != nullptr && holeLoop->size() >= 3) {
        std::vector<Vec2> holeCW = *holeLoop;
        if (signedArea(holeCW) > 0.0f) {
            std::reverse(holeCW.begin(), holeCW.end());
        }
        merged = bridgeHoleIntoOuter(outerCCW, holeCW);
    }

    const std::vector<uint32_t> tris = triangulateEarClipping(merged);
    if (tris.empty()) {
        throw std::runtime_error("Failed to triangulate NURBS letter contour.");
    }

    const uint32_t base = static_cast<uint32_t>(geo.vertices.size());
    for (const Vec2& p : merged) {
        geo.vertices.push_back({{p.x, p.y, zPlane}, {0.0f, 0.0f, 1.0f}, color});
    }
    for (uint32_t idx : tris) {
        geo.indices.push_back(base + idx);
    }
}

void appendNurbsLineLoop(
    SceneGeometry& geo,
    const std::vector<Vec2>& loop,
    float zPlane,
    Vec3 color) {
    if (loop.size() < 2) {
        return;
    }
    const uint32_t base = static_cast<uint32_t>(geo.vertices.size());
    for (const Vec2& p : loop) {
        geo.vertices.push_back({{p.x, p.y, zPlane}, {0.0f, 0.0f, 1.0f}, color});
    }
    const uint32_t n = static_cast<uint32_t>(loop.size());
    for (uint32_t i = 0; i < n; ++i) {
        geo.lineIndices.push_back(base + i);
        geo.lineIndices.push_back(base + ((i + 1) % n));
    }
}

void appendNurbsOpenCurve(
    SceneGeometry& geo,
    const std::vector<Vec2>& pts,
    float zPlane,
    Vec3 color) {
    if (pts.size() < 2) {
        return;
    }
    const uint32_t base = static_cast<uint32_t>(geo.vertices.size());
    for (const Vec2& p : pts) {
        geo.vertices.push_back({{p.x, p.y, zPlane}, {0.0f, 0.0f, 1.0f}, color});
    }
    const uint32_t n = static_cast<uint32_t>(pts.size());
    for (uint32_t i = 0; i + 1 < n; ++i) {
        geo.lineIndices.push_back(base + i);
        geo.lineIndices.push_back(base + i + 1);
    }
}

int computeAdaptiveSamples(float cameraDist) {
    return std::clamp(
        static_cast<int>(std::round(64.0f / std::max(cameraDist, 0.25f))),
        8,
        128);
}

void appendVectorText(
    std::vector<Vertex>& vertices,
    std::vector<uint32_t>& lineIndices,
    const std::string& text,
    Vec3 origin,
    float charHeight,
    Vec3 color) {
    struct Seg { float x0, y0, x1, y1; };
    auto getGlyph = [](char c) -> std::vector<Seg> {
        switch (c) {
            case 'J': return {{0.2f, 1.0f, 0.9f, 1.0f}, {0.65f, 1.0f, 0.65f, 0.2f}, {0.65f, 0.2f, 0.4f, 0.0f}, {0.4f, 0.0f, 0.1f, 0.2f}};
            case 'O': return {{0.2f, 0.0f, 0.8f, 0.0f}, {0.8f, 0.0f, 0.8f, 1.0f}, {0.8f, 1.0f, 0.2f, 1.0f}, {0.2f, 1.0f, 0.2f, 0.0f}};
            case 'S': return {{0.85f, 0.85f, 0.7f, 1.0f}, {0.7f, 1.0f, 0.3f, 1.0f}, {0.3f, 1.0f, 0.15f, 0.75f}, {0.15f, 0.75f, 0.85f, 0.35f}, {0.85f, 0.35f, 0.7f, 0.0f}, {0.7f, 0.0f, 0.15f, 0.15f}};
            case 'E': return {{0.85f, 1.0f, 0.2f, 1.0f}, {0.2f, 1.0f, 0.2f, 0.0f}, {0.2f, 0.0f, 0.85f, 0.0f}, {0.2f, 0.5f, 0.7f, 0.5f}};
            case 'P': return {{0.2f, 0.0f, 0.2f, 1.0f}, {0.2f, 1.0f, 0.8f, 1.0f}, {0.8f, 1.0f, 0.8f, 0.5f}, {0.8f, 0.5f, 0.2f, 0.5f}};
            case 'H': return {{0.2f, 0.0f, 0.2f, 1.0f}, {0.8f, 0.0f, 0.8f, 1.0f}, {0.2f, 0.5f, 0.8f, 0.5f}};
            case 'I': return {{0.25f, 1.0f, 0.75f, 1.0f}, {0.5f, 1.0f, 0.5f, 0.0f}, {0.25f, 0.0f, 0.75f, 0.0f}};
            case 'N': return {{0.2f, 0.0f, 0.2f, 1.0f}, {0.2f, 1.0f, 0.8f, 0.0f}, {0.8f, 0.0f, 0.8f, 1.0f}};
            case 'F': return {{0.85f, 1.0f, 0.2f, 1.0f}, {0.2f, 1.0f, 0.2f, 0.0f}, {0.2f, 0.5f, 0.7f, 0.5f}};
            case 'R': return {{0.2f, 0.0f, 0.2f, 1.0f}, {0.2f, 1.0f, 0.8f, 1.0f}, {0.8f, 1.0f, 0.8f, 0.5f}, {0.8f, 0.5f, 0.2f, 0.5f}, {0.45f, 0.5f, 0.85f, 0.0f}};
            case 'T': return {{0.1f, 1.0f, 0.9f, 1.0f}, {0.5f, 1.0f, 0.5f, 0.0f}};
            case 'B': return {{0.2f, 0.0f, 0.2f, 1.0f}, {0.2f, 1.0f, 0.75f, 1.0f}, {0.75f, 1.0f, 0.85f, 0.75f}, {0.85f, 0.75f, 0.75f, 0.5f}, {0.75f, 0.5f, 0.2f, 0.5f}, {0.75f, 0.5f, 0.85f, 0.25f}, {0.85f, 0.25f, 0.75f, 0.0f}, {0.75f, 0.0f, 0.2f, 0.0f}};
            case 'D': return {{0.2f, 0.0f, 0.2f, 1.0f}, {0.2f, 1.0f, 0.65f, 1.0f}, {0.65f, 1.0f, 0.85f, 0.7f}, {0.85f, 0.7f, 0.85f, 0.3f}, {0.85f, 0.3f, 0.65f, 0.0f}, {0.65f, 0.0f, 0.2f, 0.0f}};
            case 'U': return {{0.2f, 1.0f, 0.2f, 0.2f}, {0.2f, 0.2f, 0.4f, 0.0f}, {0.4f, 0.0f, 0.6f, 0.0f}, {0.6f, 0.0f, 0.8f, 0.2f}, {0.8f, 0.2f, 0.8f, 1.0f}};
            case 'o': return {{0.2f, 0.0f, 0.8f, 0.0f}, {0.8f, 0.0f, 0.8f, 0.55f}, {0.8f, 0.55f, 0.2f, 0.55f}, {0.2f, 0.55f, 0.2f, 0.0f}};
            case 's': return {{0.8f, 0.55f, 0.2f, 0.55f}, {0.2f, 0.55f, 0.2f, 0.28f}, {0.2f, 0.28f, 0.8f, 0.28f}, {0.8f, 0.28f, 0.8f, 0.0f}, {0.8f, 0.0f, 0.2f, 0.0f}};
            case 'e': return {{0.2f, 0.28f, 0.8f, 0.28f}, {0.8f, 0.28f, 0.8f, 0.55f}, {0.8f, 0.55f, 0.2f, 0.55f}, {0.2f, 0.55f, 0.2f, 0.0f}, {0.2f, 0.0f, 0.8f, 0.0f}};
            case 'p': return {{0.2f, -0.3f, 0.2f, 0.55f}, {0.2f, 0.55f, 0.8f, 0.55f}, {0.8f, 0.55f, 0.8f, 0.0f}, {0.8f, 0.0f, 0.2f, 0.0f}};
            case 'h': return {{0.2f, 0.0f, 0.2f, 1.0f}, {0.2f, 0.55f, 0.8f, 0.55f}, {0.8f, 0.55f, 0.8f, 0.0f}};
            case ':': return {{0.45f, 0.65f, 0.55f, 0.65f}, {0.55f, 0.65f, 0.55f, 0.55f}, {0.45f, 0.25f, 0.55f, 0.25f}, {0.55f, 0.25f, 0.55f, 0.15f}};
            default: return {};
        }
    };

    const float charWidth = charHeight * 0.65f;
    const float advance = charHeight * 0.82f;
    float cursorX = origin.x;
    for (char c : text) {
        for (const Seg& s : getGlyph(c)) {
            const uint32_t base = static_cast<uint32_t>(vertices.size());
            vertices.push_back({{cursorX + s.x0 * charWidth, origin.y + s.y0 * charHeight, origin.z}, {0.0f, 0.0f, 1.0f}, color});
            vertices.push_back({{cursorX + s.x1 * charWidth, origin.y + s.y1 * charHeight, origin.z}, {0.0f, 0.0f, 1.0f}, color});
            lineIndices.push_back(base);
            lineIndices.push_back(base + 1);
        }
        cursorX += advance;
    }
}

std::string classifyJoseph(const SceneGeometry& geo, const Mat4& mvp) {
    auto toNdc = [&](Vec3 p, Vec3& ndcOut) -> bool {
        const Vec4 clip = mulMat4Vec4(mvp, {p.x, p.y, p.z, 1.0f});
        if (clip.w <= 1e-5f) {
            return false;
        }
        ndcOut = {clip.x / clip.w, clip.y / clip.w, clip.z / clip.w};
        return true;
    };

    Vec3 t0, t1, t2, jNdc;
    if (!toNdc(geo.triVertices[0], t0) ||
        !toNdc(geo.triVertices[1], t1) ||
        !toNdc(geo.triVertices[2], t2) ||
        !toNdc(geo.josephPos, jNdc)) {
        return "JOSEPH: OUTSIDE";
    }

    auto edge2D = [](Vec3 a, Vec3 b, Vec3 p) {
        return (p.x - a.x) * (b.y - a.y) - (p.y - a.y) * (b.x - a.x);
    };

    const float area = edge2D(t0, t1, t2);
    if (std::abs(area) < 1e-7f) {
        return "JOSEPH: OUTSIDE";
    }

    const float u = edge2D(t1, t2, jNdc) / area;
    const float v = edge2D(t2, t0, jNdc) / area;
    const float w = edge2D(t0, t1, jNdc) / area;

    if (u < 0.0f || v < 0.0f || w < 0.0f) {
        return "JOSEPH: OUTSIDE";
    }

    const float zTri = u * t0.z + v * t1.z + w * t2.z;
    if (jNdc.z < zTri - 1e-5f) {
        return "JOSEPH: IN FRONT";
    }
    return "JOSEPH: BEHIND";
}

SceneGeometry buildSceneGeometry(bool linearizeForSrgb, int curveSamples = 24) {
    SceneGeometry geo;

    const Vec3 red = makeColor(0xff, 0x00, 0x00, linearizeForSrgb);
    const Vec3 green = makeColor(0x00, 0xff, 0x00, linearizeForSrgb);
    const Vec3 blue = makeColor(0x00, 0x00, 0xff, linearizeForSrgb);
    const Vec3 white = makeColor(0xff, 0xff, 0xff, linearizeForSrgb);

    // 1. Flat 2D RGB Equilateral Triangle on the z = 0 plane in 3D space
    constexpr float rTri = 1.0f;
    constexpr float triCenterY = -0.16f;
    constexpr float triZ = 0.0f;
    const float halfBase = rTri * (std::sqrt(3.0f) * 0.5f);

    const std::array<Vec2, 3> tri2D = {{
        {0.0f, triCenterY + rTri},              // Top (Red)
        {-halfBase, triCenterY - 0.5f * rTri},  // Bottom-Left (Blue)
        {halfBase, triCenterY - 0.5f * rTri}    // Bottom-Right (Green)
    }};
    const std::array<Vec3, 3> triColors = {red, blue, green};

    const uint32_t triBase = static_cast<uint32_t>(geo.vertices.size());
    for (int i = 0; i < 3; ++i) {
        geo.triVertices[i] = {tri2D[i].x, tri2D[i].y, triZ};
        geo.vertices.push_back(
            {geo.triVertices[i], {0.0f, 0.0f, 1.0f}, triColors[i]});
    }
    geo.indices.insert(geo.indices.end(), {triBase, triBase + 1, triBase + 2});

    // 2. Cursive-style 2D NURBS spline letters 'R' and 'V' placed in front of the RGB triangle (+Z)
    constexpr float letterScale = 0.44f;
    constexpr float letterCenterY = -0.22f;
    constexpr float letterZ = 0.15f;

    // --- Cursive Letter R (flowing single-stroke NURBS splines) ---
    const Vec2 rCenter = {-0.21f, letterCenterY};
    const std::vector<NurbsCurve> rCursiveSegs = {
        // Entry flourish & upward stem
        nurbsCubicBezier({-0.42f, -0.35f}, {-0.38f, -0.58f}, {-0.30f, -0.55f}, {-0.26f, 0.00f}, curveSamples),
        nurbsCubicBezier({-0.26f, 0.00f}, {-0.22f, 0.35f}, {-0.20f, 0.52f}, {-0.12f, 0.56f}, curveSamples),
        // Upper bowl
        nurbsCubicBezier({-0.12f, 0.56f}, {0.22f, 0.62f}, {0.34f, 0.25f}, {0.05f, 0.05f}, curveSamples),
        // Loop inward & sweeping cursive leg/tail
        nurbsCubicBezier({0.05f, 0.05f}, {-0.12f, -0.05f}, {-0.16f, 0.06f}, {-0.02f, -0.02f}, curveSamples),
        nurbsCubicBezier({-0.02f, -0.02f}, {0.14f, -0.14f}, {0.22f, -0.52f}, {0.42f, -0.45f}, curveSamples)
    };
    const std::vector<Vec2> rCursivePts = sampleNurbsLoop(rCursiveSegs, rCenter, letterScale);
    appendNurbsOpenCurve(geo, rCursivePts, letterZ, white);

    // --- Cursive Letter V (flowing single-stroke NURBS splines) ---
    const Vec2 vCenter = {0.21f, letterCenterY};
    const std::vector<NurbsCurve> vCursiveSegs = {
        // Entry curl & sweeping downstroke
        nurbsCubicBezier({-0.40f, 0.42f}, {-0.34f, 0.58f}, {-0.24f, 0.52f}, {-0.18f, 0.10f}, curveSamples),
        nurbsCubicBezier({-0.18f, 0.10f}, {-0.12f, -0.32f}, {-0.06f, -0.56f}, {0.02f, -0.54f}, curveSamples),
        // Rounded cursive upstroke & exit flourish
        nurbsCubicBezier({0.02f, -0.54f}, {0.12f, -0.52f}, {0.20f, 0.05f}, {0.28f, 0.48f}, curveSamples),
        nurbsCubicBezier({0.28f, 0.48f}, {0.32f, 0.62f}, {0.42f, 0.52f}, {0.36f, 0.36f}, curveSamples)
    };
    const std::vector<Vec2> vCursivePts = sampleNurbsLoop(vCursiveSegs, vCenter, letterScale);
    appendNurbsOpenCurve(geo, vCursivePts, letterZ, white);

    // Pick bottom vertex of letter V and name it "Joseph"
    Vec2 bottomV = vCursivePts.front();
    for (const Vec2& p : vCursivePts) {
        if (p.y < bottomV.y) {
            bottomV = p;
        }
    }
    geo.josephPos = {bottomV.x, bottomV.y, letterZ};

    const Vec3 yellow = makeColor(0xff, 0xe0, 0x33, linearizeForSrgb);
    const float markR = 0.02f;
    const std::vector<Vec2> diamond = {
        {geo.josephPos.x, geo.josephPos.y + markR},
        {geo.josephPos.x + markR, geo.josephPos.y},
        {geo.josephPos.x, geo.josephPos.y - markR},
        {geo.josephPos.x - markR, geo.josephPos.y}
    };
    appendNurbsLineLoop(geo, diamond, letterZ, yellow);
    appendVectorText(
        geo.vertices,
        geo.lineIndices,
        "Joseph",
        {geo.josephPos.x + 0.035f, geo.josephPos.y - 0.02f, letterZ},
        0.055f,
        yellow);

    return geo;
}

// ============================================================================
// Vulkan Helpers & Pipeline Setup
// ============================================================================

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
    const auto counts =
        props.limits.framebufferColorSampleCounts & props.limits.framebufferDepthSampleCounts;
    if (counts & vk::SampleCountFlagBits::e4) {
        return vk::SampleCountFlagBits::e4;
    }
    if (counts & vk::SampleCountFlagBits::e2) {
        return vk::SampleCountFlagBits::e2;
    }
    return vk::SampleCountFlagBits::e1;
}

vk::Format findDepthFormat(const vk::PhysicalDevice& physicalDevice) {
    const std::array<vk::Format, 3> candidates = {
        vk::Format::eD32Sfloat,
        vk::Format::eD32SfloatS8Uint,
        vk::Format::eD24UnormS8Uint
    };
    for (vk::Format fmt : candidates) {
        const auto props = physicalDevice.getFormatProperties(fmt);
        if (props.optimalTilingFeatures & vk::FormatFeatureFlagBits::eDepthStencilAttachment) {
            return fmt;
        }
    }
    throw std::runtime_error("Failed to find a supported Vulkan depth format.");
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
    vk::ImageAspectFlags aspect,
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
        vk::ImageSubresourceRange(aspect, 0, 1, 0, 1));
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
    vk::Format depthFormat,
    vk::SampleCountFlagBits msaaSamples,
    vk::ImageLayout finalColorLayout) {
    std::vector<vk::AttachmentDescription> attachments;
    vk::AttachmentReference colorRef(0, vk::ImageLayout::eColorAttachmentOptimal);
    vk::AttachmentReference depthRef(1, vk::ImageLayout::eDepthStencilAttachmentOptimal);
    vk::AttachmentReference resolveRef(2, vk::ImageLayout::eColorAttachmentOptimal);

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
            depthFormat,
            msaaSamples,
            vk::AttachmentLoadOp::eClear,
            vk::AttachmentStoreOp::eDontCare,
            vk::AttachmentLoadOp::eDontCare,
            vk::AttachmentStoreOp::eDontCare,
            vk::ImageLayout::eUndefined,
            vk::ImageLayout::eDepthStencilAttachmentOptimal));
        attachments.push_back(vk::AttachmentDescription(
            {},
            colorFormat,
            vk::SampleCountFlagBits::e1,
            vk::AttachmentLoadOp::eDontCare,
            vk::AttachmentStoreOp::eStore,
            vk::AttachmentLoadOp::eDontCare,
            vk::AttachmentStoreOp::eDontCare,
            vk::ImageLayout::eUndefined,
            finalColorLayout));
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
            finalColorLayout));
        attachments.push_back(vk::AttachmentDescription(
            {},
            depthFormat,
            vk::SampleCountFlagBits::e1,
            vk::AttachmentLoadOp::eClear,
            vk::AttachmentStoreOp::eDontCare,
            vk::AttachmentLoadOp::eDontCare,
            vk::AttachmentStoreOp::eDontCare,
            vk::ImageLayout::eUndefined,
            vk::ImageLayout::eDepthStencilAttachmentOptimal));
    }

    vk::SubpassDescription subpass(
        {},
        vk::PipelineBindPoint::eGraphics,
        0, nullptr,
        1, &colorRef,
        (msaaSamples != vk::SampleCountFlagBits::e1) ? &resolveRef : nullptr,
        &depthRef);

    vk::SubpassDependency dependency(
        VK_SUBPASS_EXTERNAL,
        0,
        vk::PipelineStageFlagBits::eColorAttachmentOutput |
            vk::PipelineStageFlagBits::eEarlyFragmentTests,
        vk::PipelineStageFlagBits::eColorAttachmentOutput |
            vk::PipelineStageFlagBits::eEarlyFragmentTests,
        {},
        vk::AccessFlagBits::eColorAttachmentWrite |
            vk::AccessFlagBits::eDepthStencilAttachmentWrite);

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
    vk::SampleCountFlagBits msaaSamples,
    vk::PrimitiveTopology topology = vk::PrimitiveTopology::eTriangleList) {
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
    std::array<vk::VertexInputAttributeDescription, 3> attrDescs = {
        vk::VertexInputAttributeDescription(0, 0, vk::Format::eR32G32B32Sfloat, offsetof(Vertex, pos)),
        vk::VertexInputAttributeDescription(1, 0, vk::Format::eR32G32B32Sfloat, offsetof(Vertex, normal)),
        vk::VertexInputAttributeDescription(2, 0, vk::Format::eR32G32B32Sfloat, offsetof(Vertex, color))
    };

    vk::PipelineVertexInputStateCreateInfo vertexInput(
        {}, 1, &bindingDesc, static_cast<uint32_t>(attrDescs.size()), attrDescs.data());

    vk::PipelineInputAssemblyStateCreateInfo inputAssembly(
        {}, topology, VK_FALSE);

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
        1.0f);

    vk::PipelineMultisampleStateCreateInfo multisampling({}, msaaSamples);

    vk::PipelineDepthStencilStateCreateInfo depthStencil(
        {},
        VK_FALSE,
        VK_FALSE,
        vk::CompareOp::eLess,
        VK_FALSE,
        VK_FALSE);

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
        &depthStencil,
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

PushConstants computeTransforms(
    uint32_t width,
    uint32_t height,
    const Quat& rotation,
    float cameraDist) {
    const float aspect = static_cast<float>(width) / static_cast<float>(std::max(1u, height));
    const Mat4 model = rotation.toMat4();
    const Mat4 view = Mat4::translation(0.0f, 0.0f, -cameraDist);
    const Mat4 proj = Mat4::perspectiveVulkan(45.0f * (kPi / 180.0f), aspect, 0.05f, 50.0f);
    return {proj * view * model, model};
}

void recordDrawCommands(
    const vk::CommandBuffer& cmd,
    vk::RenderPass renderPass,
    vk::Framebuffer framebuffer,
    uint32_t width,
    uint32_t height,
    vk::Pipeline pipeline,
    vk::Pipeline linePipeline,
    vk::PipelineLayout pipelineLayout,
    vk::Buffer vertexBuffer,
    vk::Buffer indexBuffer,
    uint32_t indexCount,
    vk::Buffer lineIndexBuffer,
    uint32_t lineIndexCount,
    vk::Buffer hudVertexBuffer,
    vk::Buffer hudIndexBuffer,
    uint32_t hudIndexCount,
    const Vec3& clearRgb,
    const PushConstants& pc,
    const PushConstants& hudPc) {
    std::array<vk::ClearValue, 2> clearValues = {
        vk::ClearColorValue(std::array<float, 4>{clearRgb.x, clearRgb.y, clearRgb.z, 1.0f}),
        vk::ClearDepthStencilValue(1.0f, 0)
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

    cmd.pushConstants(pipelineLayout, vk::ShaderStageFlagBits::eVertex, 0, sizeof(PushConstants), &pc);

    vk::DeviceSize offset = 0;
    cmd.bindVertexBuffers(0, 1, &vertexBuffer, &offset);
    cmd.bindIndexBuffer(indexBuffer, 0, vk::IndexType::eUint32);
    cmd.drawIndexed(indexCount, 1, 0, 0, 0);

    if (lineIndexCount > 0) {
        cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, linePipeline);
        cmd.bindIndexBuffer(lineIndexBuffer, 0, vk::IndexType::eUint32);
        cmd.drawIndexed(lineIndexCount, 1, 0, 0, 0);
    }

    if (hudIndexCount > 0) {
        cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, linePipeline);
        cmd.pushConstants(pipelineLayout, vk::ShaderStageFlagBits::eVertex, 0, sizeof(PushConstants), &hudPc);
        cmd.bindVertexBuffers(0, 1, &hudVertexBuffer, &offset);
        cmd.bindIndexBuffer(hudIndexBuffer, 0, vk::IndexType::eUint32);
        cmd.drawIndexed(hudIndexCount, 1, 0, 0, 0);
    }

    cmd.endRenderPass();
}

vk::Instance createVulkanInstance(const std::vector<const char*>& extraExtensions, bool validate) {
    vk::ApplicationInfo appInfo("HelloNurbs3D", 1, "NoEngine", 1, VK_API_VERSION_1_0);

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

Quat initialRotationFromOptions(const Options& opts) {
    const float degToRad = kPi / 180.0f;
    Quat qYaw = Quat::fromAxisAngle({0.0f, 1.0f, 0.0f}, opts.yawDeg * degToRad);
    Quat qPitch = Quat::fromAxisAngle({1.0f, 0.0f, 0.0f}, opts.pitchDeg * degToRad);
    Quat qRoll = Quat::fromAxisAngle({0.0f, 0.0f, 1.0f}, opts.rollDeg * degToRad);
    return (qRoll * qPitch * qYaw).normalized();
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

    std::cout << "Headless 3D rendering on: " << physicalDevice.getProperties().deviceName << "\n";

    float queuePriority = 1.0f;
    vk::DeviceQueueCreateInfo queueInfo({}, graphicsQueueFamily, 1, &queuePriority);
    vk::Device device = physicalDevice.createDevice(vk::DeviceCreateInfo({}, 1, &queueInfo));
    vk::Queue queue = device.getQueue(graphicsQueueFamily, 0);

    const vk::Format colorFormat = vk::Format::eR8G8B8A8Srgb;
    const vk::Format depthFormat = findDepthFormat(physicalDevice);
    const bool srgb = isSrgbFormat(colorFormat);
    const vk::SampleCountFlagBits msaaSamples = pickMaxUsableSampleCount(physicalDevice);

    vk::RenderPass renderPass = createRenderPass(
        device, colorFormat, depthFormat, msaaSamples, vk::ImageLayout::eTransferSrcOptimal);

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
            vk::ImageAspectFlagBits::eColor,
            vk::MemoryPropertyFlagBits::eDeviceLocal);
    }

    ImageResource depthImage = createImageAndView(
        physicalDevice,
        device,
        opts.width,
        opts.height,
        depthFormat,
        msaaSamples,
        vk::ImageTiling::eOptimal,
        vk::ImageUsageFlagBits::eDepthStencilAttachment,
        vk::ImageAspectFlagBits::eDepth,
        vk::MemoryPropertyFlagBits::eDeviceLocal);

    ImageResource resolveTarget = createImageAndView(
        physicalDevice,
        device,
        opts.width,
        opts.height,
        colorFormat,
        vk::SampleCountFlagBits::e1,
        vk::ImageTiling::eOptimal,
        vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eTransferSrc,
        vk::ImageAspectFlagBits::eColor,
        vk::MemoryPropertyFlagBits::eDeviceLocal);

    std::vector<vk::ImageView> fbAttachments;
    if (msaaSamples != vk::SampleCountFlagBits::e1) {
        fbAttachments.push_back(msaaColor.view);
        fbAttachments.push_back(depthImage.view);
        fbAttachments.push_back(resolveTarget.view);
    } else {
        fbAttachments.push_back(resolveTarget.view);
        fbAttachments.push_back(depthImage.view);
    }

    vk::Framebuffer framebuffer = device.createFramebuffer(vk::FramebufferCreateInfo(
        {},
        renderPass,
        static_cast<uint32_t>(fbAttachments.size()),
        fbAttachments.data(),
        opts.width,
        opts.height,
        1));

    PipelineResources pipeline = createGraphicsPipeline(device, renderPass, msaaSamples);
    PipelineResources linePipeline = createGraphicsPipeline(
        device, renderPass, msaaSamples, vk::PrimitiveTopology::eLineList);
    const SceneGeometry geo = buildSceneGeometry(srgb, computeAdaptiveSamples(opts.cameraDist));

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
    BufferResource lineIndexBuffer = createHostBuffer(
        physicalDevice,
        device,
        sizeof(uint32_t) * geo.lineIndices.size(),
        vk::BufferUsageFlagBits::eIndexBuffer,
        geo.lineIndices.data());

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
    const Vec3 hudColor = makeColor(0xff, 0xff, 0xff, srgb);
    const Quat rotation = initialRotationFromOptions(opts);
    const PushConstants pc = computeTransforms(opts.width, opts.height, rotation, opts.cameraDist);
    const PushConstants hudPc = {
        Mat4::orthoVulkan(0.0f, static_cast<float>(opts.width), 0.0f, static_cast<float>(opts.height), 1.0f, -1.0f),
        Mat4::identity()
    };

    std::vector<Vertex> hudVertices;
    std::vector<uint32_t> hudIndices;
    appendVectorText(hudVertices, hudIndices, classifyJoseph(geo, pc.mvp), {20.0f, 20.0f, 0.99f}, 24.0f, hudColor);
    BufferResource hudVertexBuffer = createHostBuffer(
        physicalDevice,
        device,
        sizeof(Vertex) * std::max<size_t>(1, hudVertices.size()),
        vk::BufferUsageFlagBits::eVertexBuffer,
        hudVertices.empty() ? nullptr : hudVertices.data());
    BufferResource hudIndexBuffer = createHostBuffer(
        physicalDevice,
        device,
        sizeof(uint32_t) * std::max<size_t>(1, hudIndices.size()),
        vk::BufferUsageFlagBits::eIndexBuffer,
        hudIndices.empty() ? nullptr : hudIndices.data());

    cmd.begin(vk::CommandBufferBeginInfo(vk::CommandBufferUsageFlagBits::eOneTimeSubmit));
    recordDrawCommands(
        cmd,
        renderPass,
        framebuffer,
        opts.width,
        opts.height,
        pipeline.pipeline,
        linePipeline.pipeline,
        pipeline.layout,
        vertexBuffer.buffer,
        indexBuffer.buffer,
        static_cast<uint32_t>(geo.indices.size()),
        lineIndexBuffer.buffer,
        static_cast<uint32_t>(geo.lineIndices.size()),
        hudVertexBuffer.buffer,
        hudIndexBuffer.buffer,
        static_cast<uint32_t>(hudIndices.size()),
        bg,
        pc,
        hudPc);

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

    std::cout << "Saved 3D rendered image to " << opts.outputPath
              << " (" << opts.width << "x" << opts.height << ")\n";

    device.destroyFence(fence);
    device.destroyCommandPool(cmdPool);
    readbackBuffer.destroy(device);
    hudIndexBuffer.destroy(device);
    hudVertexBuffer.destroy(device);
    lineIndexBuffer.destroy(device);
    indexBuffer.destroy(device);
    vertexBuffer.destroy(device);
    linePipeline.destroy(device);
    pipeline.destroy(device);
    device.destroyFramebuffer(framebuffer);
    resolveTarget.destroy(device);
    depthImage.destroy(device);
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

    XStoreName(display, window, "3D RGB Equilateral Triangle + NURBS RV [Vulkan]");
    Atom wmDelete = XInternAtom(display, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(display, window, &wmDelete, 1);
    XSelectInput(
        display,
        window,
        ExposureMask | KeyPressMask | ButtonPressMask | ButtonReleaseMask |
            PointerMotionMask | StructureNotifyMask);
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

    std::cout << "Windowed 3D rendering on: " << physicalDevice.getProperties().deviceName << "\n"
              << "Controls:\n"
              << "  Left-drag              : Rotate freely in 3D (all angles)\n"
              << "  Middle-drag / Shift+L  : Roll around view axis\n"
              << "  Mouse wheel / Right-drag: Zoom in / out\n"
              << "  R / Space              : Reset view\n"
              << "  Esc / Q                : Quit\n";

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
    const vk::Format depthFormat = findDepthFormat(physicalDevice);
    const vk::SampleCountFlagBits msaaSamples = pickMaxUsableSampleCount(physicalDevice);
    const Vec3 bg = makeColor(0x11, 0x18, 0x27, srgb);

    vk::RenderPass renderPass = createRenderPass(
        device, chosenFormat.format, depthFormat, msaaSamples, vk::ImageLayout::ePresentSrcKHR);
    PipelineResources pipeline = createGraphicsPipeline(device, renderPass, msaaSamples);
    PipelineResources linePipeline = createGraphicsPipeline(
        device, renderPass, msaaSamples, vk::PrimitiveTopology::eLineList);

    int currentSamples = computeAdaptiveSamples(opts.cameraDist);
    const SceneGeometry maxGeo = buildSceneGeometry(srgb, 128);
    const SceneGeometry geo = buildSceneGeometry(srgb, currentSamples);
    uint32_t currentLineIndexCount = static_cast<uint32_t>(geo.lineIndices.size());

    BufferResource vertexBuffer = createHostBuffer(
        physicalDevice,
        device,
        sizeof(Vertex) * maxGeo.vertices.size(),
        vk::BufferUsageFlagBits::eVertexBuffer,
        nullptr);
    BufferResource indexBuffer = createHostBuffer(
        physicalDevice,
        device,
        sizeof(uint32_t) * geo.indices.size(),
        vk::BufferUsageFlagBits::eIndexBuffer,
        geo.indices.data());
    BufferResource lineIndexBuffer = createHostBuffer(
        physicalDevice,
        device,
        sizeof(uint32_t) * maxGeo.lineIndices.size(),
        vk::BufferUsageFlagBits::eIndexBuffer,
        nullptr);

    auto uploadAdaptiveGeo = [&](const SceneGeometry& g) {
        void* vData = device.mapMemory(vertexBuffer.memory, 0, sizeof(Vertex) * g.vertices.size());
        std::memcpy(vData, g.vertices.data(), sizeof(Vertex) * g.vertices.size());
        device.unmapMemory(vertexBuffer.memory);

        void* lData = device.mapMemory(lineIndexBuffer.memory, 0, sizeof(uint32_t) * g.lineIndices.size());
        std::memcpy(lData, g.lineIndices.data(), sizeof(uint32_t) * g.lineIndices.size());
        device.unmapMemory(lineIndexBuffer.memory);
        currentLineIndexCount = static_cast<uint32_t>(g.lineIndices.size());
    };
    uploadAdaptiveGeo(geo);

    constexpr size_t kMaxHudVerts = 512;
    constexpr size_t kMaxHudIndices = 512;
    BufferResource hudVertexBuffer = createHostBuffer(
        physicalDevice,
        device,
        sizeof(Vertex) * kMaxHudVerts,
        vk::BufferUsageFlagBits::eVertexBuffer,
        nullptr);
    BufferResource hudIndexBuffer = createHostBuffer(
        physicalDevice,
        device,
        sizeof(uint32_t) * kMaxHudIndices,
        vk::BufferUsageFlagBits::eIndexBuffer,
        nullptr);
    const Vec3 hudColor = makeColor(0xff, 0xff, 0xff, srgb);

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
        ImageResource depthImage;
        std::vector<vk::Framebuffer> framebuffers;
        std::vector<vk::Semaphore> renderFinishedSemaphores;

        void cleanup(vk::Device dev) {
            for (auto fb : framebuffers) {
                dev.destroyFramebuffer(fb);
            }
            framebuffers.clear();
            depthImage.destroy(dev);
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
                vk::ImageAspectFlagBits::eColor,
                vk::MemoryPropertyFlagBits::eDeviceLocal);
        }

        sc.depthImage = createImageAndView(
            physicalDevice,
            device,
            extent.width,
            extent.height,
            depthFormat,
            msaaSamples,
            vk::ImageTiling::eOptimal,
            vk::ImageUsageFlagBits::eDepthStencilAttachment,
            vk::ImageAspectFlagBits::eDepth,
            vk::MemoryPropertyFlagBits::eDeviceLocal);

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
                attachments.push_back(sc.depthImage.view);
                attachments.push_back(view);
            } else {
                attachments.push_back(view);
                attachments.push_back(sc.depthImage.view);
            }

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
        inFlightFences[i] =
            device.createFence(vk::FenceCreateInfo(vk::FenceCreateFlagBits::eSignaled));
    }

    uint32_t currentWidth = opts.width;
    uint32_t currentHeight = opts.height;
    bool needsRecreate = false;
    bool running = true;
    int currentFrame = 0;

    Quat rotation = initialRotationFromOptions(opts);
    float cameraDist = std::clamp(opts.cameraDist, 0.25f, 30.0f);
    bool rotating = false;
    bool rolling = false;
    bool zooming = false;
    int lastMouseX = 0;
    int lastMouseY = 0;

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
                } else if (key == XK_r || key == XK_R || key == XK_space) {
                    rotation = initialRotationFromOptions(opts);
                    cameraDist = std::clamp(opts.cameraDist, 0.25f, 30.0f);
                }
            } else if (event.type == ButtonPress) {
                lastMouseX = event.xbutton.x;
                lastMouseY = event.xbutton.y;
                if (event.xbutton.button == Button1) {
                    if (event.xbutton.state & ShiftMask) {
                        rolling = true;
                    } else {
                        rotating = true;
                    }
                } else if (event.xbutton.button == Button2) {
                    rolling = true;
                } else if (event.xbutton.button == Button3) {
                    zooming = true;
                } else if (event.xbutton.button == Button4) {
                    cameraDist = std::clamp(cameraDist * 0.90f, 0.25f, 30.0f);
                } else if (event.xbutton.button == Button5) {
                    cameraDist = std::clamp(cameraDist / 0.90f, 0.25f, 30.0f);
                }
            } else if (event.type == ButtonRelease) {
                if (event.xbutton.button == Button1) {
                    rotating = false;
                    rolling = false;
                } else if (event.xbutton.button == Button2) {
                    rolling = false;
                } else if (event.xbutton.button == Button3) {
                    zooming = false;
                }
            } else if (event.type == MotionNotify) {
                const int dx = event.xmotion.x - lastMouseX;
                const int dy = event.xmotion.y - lastMouseY;
                lastMouseX = event.xmotion.x;
                lastMouseY = event.xmotion.y;

                constexpr float kRotSensitivity = 0.007f;
                constexpr float kZoomSensitivity = 0.006f;

                if (rotating) {
                    const Quat qYaw = Quat::fromAxisAngle(
                        {0.0f, 1.0f, 0.0f}, static_cast<float>(dx) * kRotSensitivity);
                    const Quat qPitch = Quat::fromAxisAngle(
                        {1.0f, 0.0f, 0.0f}, static_cast<float>(dy) * kRotSensitivity);
                    rotation = (qYaw * qPitch * rotation).normalized();
                }
                if (rolling) {
                    const Quat qRoll = Quat::fromAxisAngle(
                        {0.0f, 0.0f, 1.0f}, static_cast<float>(-dx) * kRotSensitivity);
                    rotation = (qRoll * rotation).normalized();
                }
                if (zooming) {
                    cameraDist = std::clamp(
                        cameraDist * std::exp(static_cast<float>(dy) * kZoomSensitivity),
                        0.85f,
                        12.0f);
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

        const int targetSamples = computeAdaptiveSamples(cameraDist);
        if (targetSamples != currentSamples) {
            device.waitIdle();
            uploadAdaptiveGeo(buildSceneGeometry(srgb, targetSamples));
            currentSamples = targetSamples;
        }

        const PushConstants pc =
            computeTransforms(sc.extent.width, sc.extent.height, rotation, cameraDist);
        const PushConstants hudPc = {
            Mat4::orthoVulkan(
                0.0f,
                static_cast<float>(sc.extent.width),
                0.0f,
                static_cast<float>(sc.extent.height),
                1.0f,
                -1.0f),
            Mat4::identity()
        };

        std::vector<Vertex> hudVertices;
        std::vector<uint32_t> hudIndices;
        appendVectorText(
            hudVertices,
            hudIndices,
            classifyJoseph(geo, pc.mvp),
            {20.0f, 20.0f, 0.99f},
            24.0f,
            hudColor);
        if (!hudVertices.empty() && hudVertices.size() <= kMaxHudVerts && hudIndices.size() <= kMaxHudIndices) {
            void* hv = device.mapMemory(hudVertexBuffer.memory, 0, sizeof(Vertex) * hudVertices.size());
            std::memcpy(hv, hudVertices.data(), sizeof(Vertex) * hudVertices.size());
            device.unmapMemory(hudVertexBuffer.memory);

            void* hi = device.mapMemory(hudIndexBuffer.memory, 0, sizeof(uint32_t) * hudIndices.size());
            std::memcpy(hi, hudIndices.data(), sizeof(uint32_t) * hudIndices.size());
            device.unmapMemory(hudIndexBuffer.memory);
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
            linePipeline.pipeline,
            pipeline.layout,
            vertexBuffer.buffer,
            indexBuffer.buffer,
            static_cast<uint32_t>(geo.indices.size()),
            lineIndexBuffer.buffer,
            currentLineIndexCount,
            hudVertexBuffer.buffer,
            hudIndexBuffer.buffer,
            static_cast<uint32_t>(hudIndices.size()),
            bg,
            pc,
            hudPc);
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
    hudIndexBuffer.destroy(device);
    hudVertexBuffer.destroy(device);
    lineIndexBuffer.destroy(device);
    indexBuffer.destroy(device);
    vertexBuffer.destroy(device);
    linePipeline.destroy(device);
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
              << "  --output <file.ppm>  Output PPM file path (implies --headless; default: hello-nurbs.ppm)\n"
              << "  --width <px>         Viewport width in pixels (default: " << kDefaultWidth << ")\n"
              << "  --height <px>        Viewport height in pixels (default: " << kDefaultHeight << ")\n"
              << "  --yaw <deg>          Initial Y-axis rotation in degrees (default: 0)\n"
              << "  --pitch <deg>        Initial X-axis rotation in degrees (default: 0)\n"
              << "  --roll <deg>         Initial Z-axis rotation in degrees (default: 0)\n"
              << "  --zoom <dist>        Initial camera distance (default: 2.65)\n"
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
        } else if (arg == "--yaw" && i + 1 < argc) {
            opts.yawDeg = std::strtof(argv[++i], nullptr);
        } else if (arg == "--pitch" && i + 1 < argc) {
            opts.pitchDeg = std::strtof(argv[++i], nullptr);
        } else if (arg == "--roll" && i + 1 < argc) {
            opts.rollDeg = std::strtof(argv[++i], nullptr);
        } else if (arg == "--zoom" && i + 1 < argc) {
            opts.cameraDist = std::clamp(std::strtof(argv[++i], nullptr), 0.25f, 30.0f);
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
