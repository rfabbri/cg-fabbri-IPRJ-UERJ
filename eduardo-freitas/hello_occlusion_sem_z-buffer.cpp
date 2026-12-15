#define VK_USE_PLATFORM_XLIB_KHR
#include <vulkan/vulkan.hpp>

#include <X11/Xutil.h>
#include <X11/keysym.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <limits>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

constexpr uint32_t kWindowWidth = 900;
constexpr uint32_t kWindowHeight = 720;
constexpr int kMaxFramesInFlight = 2;
constexpr std::size_t kMaxDynamicCurveVertices = 16384;

// GLSL Vertex Shader (nurbs.vert) compilado para SPIR-V com glslc:
//
//   #version 450
//   layout(push_constant) uniform PushConstants {
//       mat4 mvp;
//       float alphaScale;
//   } pc;
//   layout(location = 0) in vec3 inPosition;
//   layout(location = 1) in vec4 inColor;
//   layout(location = 0) out vec4 fragColor;
//   void main() {
//       gl_Position = pc.mvp * vec4(inPosition, 1.0);
//       fragColor = inColor;
//   }
constexpr uint32_t kVertexShaderSpirv[] = {
    0x07230203, 0x00010000, 0x000d000b, 0x00000027, 0x00000000, 0x00020011,
    0x00000001, 0x0006000b, 0x00000001, 0x4c534c47, 0x6474732e, 0x3035342e,
    0x00000000, 0x0003000e, 0x00000000, 0x00000001, 0x0009000f, 0x00000000,
    0x00000004, 0x6e69616d, 0x00000000, 0x0000000d, 0x00000019, 0x00000023,
    0x00000025, 0x00030003, 0x00000002, 0x000001c2, 0x000a0004, 0x475f4c47,
    0x4c474f4f, 0x70635f45, 0x74735f70, 0x5f656c79, 0x656e696c, 0x7269645f,
    0x69746365, 0x00006576, 0x00080004, 0x475f4c47, 0x4c474f4f, 0x6e695f45,
    0x64756c63, 0x69645f65, 0x74636572, 0x00657669, 0x00040005, 0x00000004,
    0x6e69616d, 0x00000000, 0x00060005, 0x0000000b, 0x505f6c67, 0x65567265,
    0x78657472, 0x00000000, 0x00060006, 0x0000000b, 0x00000000, 0x505f6c67,
    0x7469736f, 0x006e6f69, 0x00070006, 0x0000000b, 0x00000001, 0x505f6c67,
    0x746e696f, 0x657a6953, 0x00000000, 0x00070006, 0x0000000b, 0x00000002,
    0x435f6c67, 0x4470696c, 0x61747369, 0x0065636e, 0x00070006, 0x0000000b,
    0x00000003, 0x435f6c67, 0x446c6c75, 0x61747369, 0x0065636e, 0x00030005,
    0x0000000d, 0x00000000, 0x00060005, 0x00000011, 0x68737550, 0x736e6f43,
    0x746e6174, 0x00000073, 0x00040006, 0x00000011, 0x00000000, 0x0070766d,
    0x00060006, 0x00000011, 0x00000001, 0x68706c61, 0x61635361, 0x0000656c,
    0x00030005, 0x00000013, 0x00006370, 0x00050005, 0x00000019, 0x6f506e69,
    0x69746973, 0x00006e6f, 0x00050005, 0x00000023, 0x67617266, 0x6f6c6f43,
    0x00000072, 0x00040005, 0x00000025, 0x6f436e69, 0x00726f6c, 0x00030047,
    0x0000000b, 0x00000002, 0x00050048, 0x0000000b, 0x00000000, 0x0000000b,
    0x00000000, 0x00050048, 0x0000000b, 0x00000001, 0x0000000b, 0x00000001,
    0x00050048, 0x0000000b, 0x00000002, 0x0000000b, 0x00000003, 0x00050048,
    0x0000000b, 0x00000003, 0x0000000b, 0x00000004, 0x00030047, 0x00000011,
    0x00000002, 0x00040048, 0x00000011, 0x00000000, 0x00000005, 0x00050048,
    0x00000011, 0x00000000, 0x00000007, 0x00000010, 0x00050048, 0x00000011,
    0x00000000, 0x00000023, 0x00000000, 0x00050048, 0x00000011, 0x00000001,
    0x00000023, 0x00000040, 0x00040047, 0x00000019, 0x0000001e, 0x00000000,
    0x00040047, 0x00000023, 0x0000001e, 0x00000000, 0x00040047, 0x00000025,
    0x0000001e, 0x00000001, 0x00020013, 0x00000002, 0x00030021, 0x00000003,
    0x00000002, 0x00030016, 0x00000006, 0x00000020, 0x00040017, 0x00000007,
    0x00000006, 0x00000004, 0x00040015, 0x00000008, 0x00000020, 0x00000000,
    0x0004002b, 0x00000008, 0x00000009, 0x00000001, 0x0004001c, 0x0000000a,
    0x00000006, 0x00000009, 0x0006001e, 0x0000000b, 0x00000007, 0x00000006,
    0x0000000a, 0x0000000a, 0x00040020, 0x0000000c, 0x00000003, 0x0000000b,
    0x0004003b, 0x0000000c, 0x0000000d, 0x00000003, 0x00040015, 0x0000000e,
    0x00000020, 0x00000001, 0x0004002b, 0x0000000e, 0x0000000f, 0x00000000,
    0x00040018, 0x00000010, 0x00000007, 0x00000004, 0x0004001e, 0x00000011,
    0x00000010, 0x00000006, 0x00040020, 0x00000012, 0x00000009, 0x00000011,
    0x0004003b, 0x00000012, 0x00000013, 0x00000009, 0x00040020, 0x00000014,
    0x00000009, 0x00000010, 0x00040017, 0x00000017, 0x00000006, 0x00000003,
    0x00040020, 0x00000018, 0x00000001, 0x00000017, 0x0004003b, 0x00000018,
    0x00000019, 0x00000001, 0x0004002b, 0x00000006, 0x0000001b, 0x3f800000,
    0x00040020, 0x00000021, 0x00000003, 0x00000007, 0x0004003b, 0x00000021,
    0x00000023, 0x00000003, 0x00040020, 0x00000024, 0x00000001, 0x00000007,
    0x0004003b, 0x00000024, 0x00000025, 0x00000001, 0x00050036, 0x00000002,
    0x00000004, 0x00000000, 0x00000003, 0x000200f8, 0x00000005, 0x00050041,
    0x00000014, 0x00000015, 0x00000013, 0x0000000f, 0x0004003d, 0x00000010,
    0x00000016, 0x00000015, 0x0004003d, 0x00000017, 0x0000001a, 0x00000019,
    0x00050051, 0x00000006, 0x0000001c, 0x0000001a, 0x00000000, 0x00050051,
    0x00000006, 0x0000001d, 0x0000001a, 0x00000001, 0x00050051, 0x00000006,
    0x0000001e, 0x0000001a, 0x00000002, 0x00070050, 0x00000007, 0x0000001f,
    0x0000001c, 0x0000001d, 0x0000001e, 0x0000001b, 0x00050091, 0x00000007,
    0x00000020, 0x00000016, 0x0000001f, 0x00050041, 0x00000021, 0x00000022,
    0x0000000d, 0x0000000f, 0x0003003e, 0x00000022, 0x00000020, 0x0004003d,
    0x00000007, 0x00000026, 0x00000025, 0x0003003e, 0x00000023, 0x00000026,
    0x000100fd, 0x00010038
};

// GLSL Fragment Shader (nurbs.frag) compilado para SPIR-V com glslc:
//
//   #version 450
//   layout(push_constant) uniform PushConstants {
//       mat4 mvp;
//       float alphaScale;
//   } pc;
//   layout(location = 0) in vec4 fragColor;
//   layout(location = 0) out vec4 outColor;
//   void main() {
//       outColor = vec4(fragColor.rgb, fragColor.a * pc.alphaScale);
//   }
constexpr uint32_t kFragmentShaderSpirv[] = {
    0x07230203, 0x00010000, 0x000d000b, 0x00000022, 0x00000000, 0x00020011,
    0x00000001, 0x0006000b, 0x00000001, 0x4c534c47, 0x6474732e, 0x3035342e,
    0x00000000, 0x0003000e, 0x00000000, 0x00000001, 0x0007000f, 0x00000004,
    0x00000004, 0x6e69616d, 0x00000000, 0x00000009, 0x0000000b, 0x00030010,
    0x00000004, 0x00000007, 0x00030003, 0x00000002, 0x000001c2, 0x000a0004,
    0x475f4c47, 0x4c474f4f, 0x70635f45, 0x74735f70, 0x5f656c79, 0x656e696c,
    0x7269645f, 0x69746365, 0x00006576, 0x00080004, 0x475f4c47, 0x4c474f4f,
    0x6e695f45, 0x64756c63, 0x69645f65, 0x74636572, 0x00657669, 0x00040005,
    0x00000004, 0x6e69616d, 0x00000000, 0x00050005, 0x00000009, 0x4374756f,
    0x726f6c6f, 0x00000000, 0x00050005, 0x0000000b, 0x67617266, 0x6f6c6f43,
    0x00000072, 0x00060005, 0x00000015, 0x68737550, 0x736e6f43, 0x746e6174,
    0x00000073, 0x00040006, 0x00000015, 0x00000000, 0x0070766d, 0x00060006,
    0x00000015, 0x00000001, 0x68706c61, 0x61635361, 0x0000656c, 0x00030005,
    0x00000017, 0x00006370, 0x00040047, 0x00000009, 0x0000001e, 0x00000000,
    0x00040047, 0x0000000b, 0x0000001e, 0x00000000, 0x00030047, 0x00000015,
    0x00000002, 0x00040048, 0x00000015, 0x00000000, 0x00000005, 0x00050048,
    0x00000015, 0x00000000, 0x00000007, 0x00000010, 0x00050048, 0x00000015,
    0x00000000, 0x00000023, 0x00000000, 0x00050048, 0x00000015, 0x00000001,
    0x00000023, 0x00000040, 0x00020013, 0x00000002, 0x00030021, 0x00000003,
    0x00000002, 0x00030016, 0x00000006, 0x00000020, 0x00040017, 0x00000007,
    0x00000006, 0x00000004, 0x00040020, 0x00000008, 0x00000003, 0x00000007,
    0x0004003b, 0x00000008, 0x00000009, 0x00000003, 0x00040020, 0x0000000a,
    0x00000001, 0x00000007, 0x0004003b, 0x0000000a, 0x0000000b, 0x00000001,
    0x00040017, 0x0000000c, 0x00000006, 0x00000003, 0x00040015, 0x0000000f,
    0x00000020, 0x00000000, 0x0004002b, 0x0000000f, 0x00000010, 0x00000003,
    0x00040020, 0x00000011, 0x00000001, 0x00000006, 0x00040018, 0x00000014,
    0x00000007, 0x00000004, 0x0004001e, 0x00000015, 0x00000014, 0x00000006,
    0x00040020, 0x00000016, 0x00000009, 0x00000015, 0x0004003b, 0x00000016,
    0x00000017, 0x00000009, 0x00040015, 0x00000018, 0x00000020, 0x00000001,
    0x0004002b, 0x00000018, 0x00000019, 0x00000001, 0x00040020, 0x0000001a,
    0x00000009, 0x00000006, 0x00050036, 0x00000002, 0x00000004, 0x00000000,
    0x00000003, 0x000200f8, 0x00000005, 0x0004003d, 0x00000007, 0x0000000d,
    0x0000000b, 0x0008004f, 0x0000000c, 0x0000000e, 0x0000000d, 0x0000000d,
    0x00000000, 0x00000001, 0x00000002, 0x00050041, 0x00000011, 0x00000012,
    0x0000000b, 0x00000010, 0x0004003d, 0x00000006, 0x00000013, 0x00000012,
    0x00050041, 0x0000001a, 0x0000001b, 0x00000017, 0x00000019, 0x0004003d,
    0x00000006, 0x0000001c, 0x0000001b, 0x00050085, 0x00000006, 0x0000001d,
    0x00000013, 0x0000001c, 0x00050051, 0x00000006, 0x0000001e, 0x0000000e,
    0x00000000, 0x00050051, 0x00000006, 0x0000001f, 0x0000000e, 0x00000001,
    0x00050051, 0x00000006, 0x00000020, 0x0000000e, 0x00000002, 0x00070050,
    0x00000007, 0x00000021, 0x0000001e, 0x0000001f, 0x00000020, 0x0000001d,
    0x0003003e, 0x00000009, 0x00000021, 0x000100fd, 0x00010038
};

// -----------------------------------------------------------------------------
// Matematica 3D em double (para zoom infinito sem perda de precisao)
// -----------------------------------------------------------------------------
struct Vec3d {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
};

struct Vec2d {
    double x = 0.0;
    double y = 0.0;
};

struct Mat4d {
    std::array<double, 16> m{};

    static Mat4d identity() {
        Mat4d out{};
        out.m[0] = 1.0;
        out.m[5] = 1.0;
        out.m[10] = 1.0;
        out.m[15] = 1.0;
        return out;
    }

    static Mat4d translate(double tx, double ty, double tz) {
        Mat4d out = identity();
        out.m[12] = tx;
        out.m[13] = ty;
        out.m[14] = tz;
        return out;
    }

    static Mat4d rotateX(double rad) {
        Mat4d out = identity();
        const double c = std::cos(rad);
        const double s = std::sin(rad);
        out.m[5] = c;
        out.m[6] = s;
        out.m[9] = -s;
        out.m[10] = c;
        return out;
    }

    static Mat4d rotateY(double rad) {
        Mat4d out = identity();
        const double c = std::cos(rad);
        const double s = std::sin(rad);
        out.m[0] = c;
        out.m[2] = -s;
        out.m[8] = s;
        out.m[10] = c;
        return out;
    }

    static Mat4d perspectiveZoomVulkan(double fovYRad, double zoom, double aspect, double nearZ, double farZ) {
        Mat4d out{};
        const double f = zoom / std::tan(fovYRad * 0.5);
        out.m[0] = f / aspect;
        out.m[5] = -f; // Vulkan NDC possui +Y para baixo
        out.m[10] = farZ / (nearZ - farZ);
        out.m[11] = -1.0;
        out.m[14] = (nearZ * farZ) / (nearZ - farZ);
        return out;
    }

    Mat4d operator*(const Mat4d& rhs) const {
        Mat4d out{};
        for (int col = 0; col < 4; ++col) {
            for (int row = 0; row < 4; ++row) {
                double sum = 0.0;
                for (int k = 0; k < 4; ++k) {
                    sum += m[k * 4 + row] * rhs.m[col * 4 + k];
                }
                out.m[col * 4 + row] = sum;
            }
        }
        return out;
    }

    Vec3d transformPoint(const Vec3d& p) const {
        return Vec3d{
            m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12],
            m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13],
            m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14]
        };
    }

    std::array<float, 16> toFloatArray() const {
        std::array<float, 16> out{};
        for (std::size_t i = 0; i < 16; ++i) {
            out[i] = static_cast<float>(m[i]);
        }
        return out;
    }
};

struct PushConstants {
    std::array<float, 16> mvp;
    float alphaScale;
};
static_assert(sizeof(PushConstants) == 68, "PushConstants precisa ter 68 bytes.");

// Projeta um ponto ja centralizado na camera para coordenadas de pixel na tela.
std::optional<Vec2d> projectToScreen(const Mat4d& viewProj, const Vec3d& p, uint32_t width, uint32_t height) {
    const double cx = viewProj.m[0] * p.x + viewProj.m[4] * p.y + viewProj.m[8] * p.z + viewProj.m[12];
    const double cy = viewProj.m[1] * p.x + viewProj.m[5] * p.y + viewProj.m[9] * p.z + viewProj.m[13];
    const double cw = viewProj.m[3] * p.x + viewProj.m[7] * p.y + viewProj.m[11] * p.z + viewProj.m[15];
    if (cw <= 1e-6) {
        return std::nullopt;
    }
    const double ndcX = cx / cw;
    const double ndcY = cy / cw;
    return Vec2d{
        (ndcX * 0.5 + 0.5) * static_cast<double>(width),
        (ndcY * 0.5 + 0.5) * static_cast<double>(height)
    };
}

double pointToSegmentDistPx(const Vec2d& p, const Vec2d& a, const Vec2d& b) {
    const double vx = b.x - a.x;
    const double vy = b.y - a.y;
    const double lenSq = vx * vx + vy * vy;
    if (lenSq < 1e-12) {
        return std::hypot(p.x - a.x, p.y - a.y);
    }
    const double t = std::clamp(((p.x - a.x) * vx + (p.y - a.y) * vy) / lenSq, 0.0, 1.0);
    const double px = a.x + t * vx;
    const double py = a.y + t * vy;
    return std::hypot(p.x - px, p.y - py);
}

// -----------------------------------------------------------------------------
// NURBS (Non-Uniform Rational B-Splines) + Tesselacao Adaptativa
// -----------------------------------------------------------------------------
struct NurbsCurve {
    int degree = 3;
    std::vector<Vec3d> controlPoints;
    std::vector<double> weights;
    std::vector<double> knots;
    std::array<float, 4> color{};
};

std::vector<double> makeClampedUniformKnots(std::size_t numCtrlPts, int degree) {
    const std::size_t m = numCtrlPts + static_cast<std::size_t>(degree) + 1;
    std::vector<double> knots(m, 0.0);
    const int n = static_cast<int>(numCtrlPts) - 1;
    const int interiorCount = n - degree;

    for (int i = 0; i <= degree; ++i) {
        knots[static_cast<std::size_t>(i)] = 0.0;
    }
    for (int j = 1; j <= interiorCount; ++j) {
        knots[static_cast<std::size_t>(degree + j)] =
            static_cast<double>(j) / static_cast<double>(interiorCount + 1);
    }
    for (std::size_t i = numCtrlPts; i < m; ++i) {
        knots[i] = 1.0;
    }
    return knots;
}

// Avaliacao de Cox-de Boor em double para curva NURBS no parametro u in [0, 1].
Vec3d evaluateNurbs(const NurbsCurve& curve, double u) {
    const std::size_t nPts = curve.controlPoints.size();
    if (u <= curve.knots.front()) {
        return curve.controlPoints.front();
    }
    if (u >= curve.knots.back()) {
        return curve.controlPoints.back();
    }

    const int p = curve.degree;
    const int n = static_cast<int>(nPts) - 1;
    std::vector<double> basis(nPts, 0.0);

    for (int i = 0; i <= n; ++i) {
        const double ui = curve.knots[static_cast<std::size_t>(i)];
        const double ui1 = curve.knots[static_cast<std::size_t>(i + 1)];
        if (u >= ui && u < ui1) {
            basis[static_cast<std::size_t>(i)] = 1.0;
        }
    }

    for (int d = 1; d <= p; ++d) {
        std::vector<double> nextBasis(nPts, 0.0);
        for (int i = 0; i <= n; ++i) {
            const double u_i = curve.knots[static_cast<std::size_t>(i)];
            const double u_id = curve.knots[static_cast<std::size_t>(i + d)];
            const double u_i1 = curve.knots[static_cast<std::size_t>(i + 1)];
            const double u_id1 = curve.knots[static_cast<std::size_t>(i + d + 1)];

            double left = 0.0;
            const double denomLeft = u_id - u_i;
            if (denomLeft > 1e-12) {
                left = ((u - u_i) / denomLeft) * basis[static_cast<std::size_t>(i)];
            }

            double right = 0.0;
            const double denomRight = u_id1 - u_i1;
            if (denomRight > 1e-12 && i + 1 <= n) {
                right = ((u_id1 - u) / denomRight) * basis[static_cast<std::size_t>(i + 1)];
            }
            nextBasis[static_cast<std::size_t>(i)] = left + right;
        }
        basis = std::move(nextBasis);
    }

    Vec3d num{};
    double denom = 0.0;
    for (std::size_t i = 0; i < nPts; ++i) {
        const double w = basis[i] * curve.weights[i];
        num.x += w * curve.controlPoints[i].x;
        num.y += w * curve.controlPoints[i].y;
        num.z += w * curve.controlPoints[i].z;
        denom += w;
    }

    if (denom <= 1e-12) {
        return curve.controlPoints.back();
    }
    return Vec3d{num.x / denom, num.y / denom, num.z / denom};
}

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

void appendSegment(std::vector<Vertex>& out,
                   const Vec3d& a,
                   const Vec3d& b,
                   const std::array<float, 4>& color) {
    if (out.size() + 2 > kMaxDynamicCurveVertices) {
        return;
    }
    out.push_back({{static_cast<float>(a.x), static_cast<float>(a.y), static_cast<float>(a.z)}, color});
    out.push_back({{static_cast<float>(b.x), static_cast<float>(b.y), static_cast<float>(b.z)}, color});
}

Vec3d toCentered(const Mat4d& modelRot, const Vec3d& worldPt, double panX, double panY) {
    Vec3d r = modelRot.transformPoint(worldPt);
    r.x -= panX;
    r.y -= panY;
    return r;
}

void subdivideNurbsAdaptive(const NurbsCurve& curve,
                            double ua,
                            double ub,
                            const Vec3d& ca,
                            const Vec3d& cb,
                            const Mat4d& modelRot,
                            const Mat4d& viewProj,
                            double panX,
                            double panY,
                            uint32_t winW,
                            uint32_t winH,
                            double pixelTolerance,
                            int depth,
                            std::vector<Vertex>& outVertices,
                            uint32_t& segmentCount) {
    constexpr int kMinDepth = 3;
    constexpr int kMaxDepth = 26;

    const double um = 0.5 * (ua + ub);
    const Vec3d pm = evaluateNurbs(curve, um);
    const Vec3d cm = toCentered(modelRot, pm, panX, panY);

    const auto sa = projectToScreen(viewProj, ca, winW, winH);
    const auto sb = projectToScreen(viewProj, cb, winW, winH);
    const auto sm = projectToScreen(viewProj, cm, winW, winH);

    // Descarte de trechos totalmente fora da tela em profundidade suficiente (fundamental no zoom infinito).
    if (depth >= 4 && sa.has_value() && sb.has_value() && sm.has_value()) {
        constexpr double kMargin = 200.0;
        const double minX = std::min({sa->x, sb->x, sm->x});
        const double maxX = std::max({sa->x, sb->x, sm->x});
        const double minY = std::min({sa->y, sb->y, sm->y});
        const double maxY = std::max({sa->y, sb->y, sm->y});
        if (maxX < -kMargin || minX > static_cast<double>(winW) + kMargin ||
            maxY < -kMargin || minY > static_cast<double>(winH) + kMargin) {
            return;
        }
    }

    bool needSplit = (depth < kMinDepth);
    if (!needSplit && depth < kMaxDepth) {
        if (sa.has_value() && sb.has_value() && sm.has_value()) {
            const double perpDist = pointToSegmentDistPx(*sm, *sa, *sb);
            const Vec2d chordMid{0.5 * (sa->x + sb->x), 0.5 * (sa->y + sb->y)};
            const double midDist = std::hypot(sm->x - chordMid.x, sm->y - chordMid.y);
            const double errorPx = std::max(perpDist, 0.25 * midDist);
            needSplit = (errorPx > pixelTolerance);
        } else {
            needSplit = (depth < 6);
        }
    }

    if (needSplit) {
        subdivideNurbsAdaptive(
            curve, ua, um, ca, cm, modelRot, viewProj, panX, panY,
            winW, winH, pixelTolerance, depth + 1, outVertices, segmentCount);
        subdivideNurbsAdaptive(
            curve, um, ub, cm, cb, modelRot, viewProj, panX, panY,
            winW, winH, pixelTolerance, depth + 1, outVertices, segmentCount);
    } else {
        appendSegment(outVertices, ca, cb, curve.color);
        ++segmentCount;
    }
}

void tessellateNurbsUniform(const NurbsCurve& curve,
                            int steps,
                            const Mat4d& modelRot,
                            double panX,
                            double panY,
                            std::vector<Vertex>& outVertices,
                            uint32_t& segmentCount) {
    Vec3d prev = toCentered(modelRot, evaluateNurbs(curve, 0.0), panX, panY);
    for (int i = 1; i <= steps; ++i) {
        const double u = static_cast<double>(i) / static_cast<double>(steps);
        const Vec3d curr = toCentered(modelRot, evaluateNurbs(curve, u), panX, panY);
        appendSegment(outVertices, prev, curr, curve.color);
        ++segmentCount;
        prev = curr;
    }
}

std::vector<NurbsCurve> buildLetterCurves() {
    std::vector<NurbsCurve> curves;
    constexpr float zLetters = -0.22f;

    // 2.3: Letra "E" transformada em curvas NURBS cubicas (arco externo + haste central curva).
    {
        NurbsCurve eOuter;
        eOuter.degree = 3;
        eOuter.controlPoints = {
            { 0.16f,  0.34f, zLetters},
            { 0.02f,  0.48f, zLetters},
            {-0.26f,  0.44f, zLetters},
            {-0.32f,  0.16f, zLetters},
            {-0.24f,  0.00f, zLetters},
            {-0.32f, -0.16f, zLetters},
            {-0.26f, -0.44f, zLetters},
            { 0.02f, -0.48f, zLetters},
            { 0.16f, -0.34f, zLetters}
        };
        eOuter.weights = {1.0f, 1.2f, 1.5f, 1.0f, 1.2f, 1.0f, 1.5f, 1.2f, 1.0f};
        eOuter.knots = makeClampedUniformKnots(eOuter.controlPoints.size(), eOuter.degree);
        eOuter.color = {1.0f, 0.85f, 0.15f, 1.0f}; // Amarelo-ouro
        curves.push_back(std::move(eOuter));

        NurbsCurve eMiddle;
        eMiddle.degree = 3;
        eMiddle.controlPoints = {
            {-0.24f,  0.00f, zLetters},
            {-0.10f,  0.08f, zLetters},
            { 0.04f, -0.06f, zLetters},
            { 0.16f,  0.02f, zLetters}
        };
        eMiddle.weights = {1.0f, 1.3f, 1.3f, 1.0f};
        eMiddle.knots = makeClampedUniformKnots(eMiddle.controlPoints.size(), eMiddle.degree);
        eMiddle.color = {1.0f, 0.85f, 0.15f, 1.0f};
        curves.push_back(std::move(eMiddle));
    }

    // 2.2 e 2.3: Letra "V" ao lado da letra "E", tambem em curva NURBS cubica racional.
    {
        NurbsCurve vCurve;
        vCurve.degree = 3;
        vCurve.controlPoints = {
            { 0.30f,  0.42f, zLetters},
            { 0.42f,  0.36f, zLetters},
            { 0.47f,  0.02f, zLetters},
            { 0.58f, -0.44f, zLetters}, // Peso maior (2.8) puxa o vertice inferior formando um V suave
            { 0.70f,  0.02f, zLetters},
            { 0.77f,  0.36f, zLetters},
            { 0.90f,  0.42f, zLetters}
        };
        vCurve.weights = {1.0f, 1.0f, 1.0f, 2.8f, 1.0f, 1.0f, 1.0f};
        vCurve.knots = makeClampedUniformKnots(vCurve.controlPoints.size(), vCurve.degree);
        vCurve.color = {0.20f, 0.92f, 1.00f, 1.0f}; // Ciano brilhante
        curves.push_back(std::move(vCurve));
    }

    return curves;
}

struct TrianglePoint {
    Vec3d pos;
    std::array<float, 4> color;
};

std::vector<TrianglePoint> buildTriangleTemplate() {
    // 2.1: Triangulo na frente (z = +0.22), transparente por padrao (alpha = 0.55)
    // para revelar as curvas das letras E e V atras dele.
    constexpr double zTriangle = 0.22;
    return {
        {{-0.28,  0.58, zTriangle}, {1.00f, 0.22f, 0.25f, 1.0f}},
        {{ 0.26, -0.52, zTriangle}, {0.15f, 0.55f, 1.00f, 1.0f}},
        {{-0.82, -0.52, zTriangle}, {0.18f, 0.90f, 0.42f, 1.0f}}
    };
}

struct CameraState {
    double yaw = 0.22;
    double pitch = -0.10;
    double zoom = 1.0;        // Sem limite maximo (zoom infinito!)
    double panX = 0.0;
    double panY = 0.0;
    double distance = 2.35;   // Distancia fixa para evitar clipping em nearZ no zoom profundo

    static constexpr double kBaseFovY = 0.85;

    Mat4d buildModelRotation() const {
        return Mat4d::rotateX(pitch) * Mat4d::rotateY(yaw);
    }

    Mat4d buildViewProj(uint32_t width, uint32_t height) const {
        const double aspect = (height > 0)
            ? static_cast<double>(width) / static_cast<double>(height)
            : 1.0;
        const Mat4d proj = Mat4d::perspectiveZoomVulkan(kBaseFovY, zoom, aspect, 0.1, 50.0);
        const Mat4d view = Mat4d::translate(0.0, 0.0, -distance);
        return proj * view;
    }

    double planeDepthAtPixel(int mouseX, int mouseY, uint32_t width, uint32_t height, double worldZ = -0.22) const {
        const double aspect = (height > 0)
            ? static_cast<double>(width) / static_cast<double>(height)
            : 1.0;
        const double ndcX = (static_cast<double>(mouseX) / static_cast<double>(std::max(1u, width))) * 2.0 - 1.0;
        const double ndcY = (static_cast<double>(mouseY) / static_cast<double>(std::max(1u, height))) * 2.0 - 1.0;
        const double f = zoom / std::tan(kBaseFovY * 0.5);
        const double rx = ndcX * aspect / f;
        const double ry = -ndcY / f;

        const Mat4d modelRot = buildModelRotation();
        const Vec3d n = modelRot.transformPoint(Vec3d{0.0, 0.0, 1.0});
        const double denom = n.x * rx + n.y * ry - n.z;
        if (std::abs(denom) <= 1e-4) {
            return distance;
        }
        const double rhs = worldZ - (n.x * panX + n.y * panY + n.z * distance);
        const double t = rhs / denom;
        return (t > 0.1 && t < 50.0) ? t : distance;
    }

    void zoomAtPixel(double factor, int mouseX, int mouseY, uint32_t width, uint32_t height) {
        const double aspect = (height > 0)
            ? static_cast<double>(width) / static_cast<double>(height)
            : 1.0;
        const double ndcX = (static_cast<double>(mouseX) / static_cast<double>(std::max(1u, width))) * 2.0 - 1.0;
        const double ndcY = (static_cast<double>(mouseY) / static_cast<double>(std::max(1u, height))) * 2.0 - 1.0;
        const double fOld = zoom / std::tan(kBaseFovY * 0.5);
        const double tDepth = planeDepthAtPixel(mouseX, mouseY, width, height);
        const double worldOffsetX = tDepth * ndcX * aspect / fOld;
        const double worldOffsetY = -tDepth * ndcY / fOld;

        const double newZoom = std::max(0.05, zoom * factor);
        const double actualFactor = newZoom / zoom;
        zoom = newZoom;
        panX += worldOffsetX * (1.0 - 1.0 / actualFactor);
        panY += worldOffsetY * (1.0 - 1.0 / actualFactor);
    }
};

struct RenderOptions {
    float triangleAlpha = 0.55f;
    bool adaptiveMode = true;
    double pixelTolerance = 0.60;
    bool showControlPolygon = false;
};

struct X11Window {
    Display* display = nullptr;
    Window window = 0;
    Atom wmDeleteMessage = 0;
    uint32_t width = kWindowWidth;
    uint32_t height = kWindowHeight;
    bool shouldClose = false;
    bool resized = false;
    bool draggingRotate = false;
    bool draggingPan = false;
    int lastMouseX = 0;
    int lastMouseY = 0;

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
        XSelectInput(
            display, window,
            ExposureMask | KeyPressMask | StructureNotifyMask |
            ButtonPressMask | ButtonReleaseMask | PointerMotionMask);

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

    void pollEvents(CameraState& cam, RenderOptions& opts, bool& viewChanged) {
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
                case ButtonPress:
                    if (event.xbutton.button == Button1) {
                        if (event.xbutton.state & ShiftMask) {
                            draggingPan = true;
                        } else {
                            draggingRotate = true;
                        }
                        lastMouseX = event.xbutton.x;
                        lastMouseY = event.xbutton.y;
                    } else if (event.xbutton.button == Button3) {
                        draggingPan = true;
                        lastMouseX = event.xbutton.x;
                        lastMouseY = event.xbutton.y;
                    } else if (event.xbutton.button == Button4) {
                        cam.zoomAtPixel(1.18, event.xbutton.x, event.xbutton.y, width, height);
                        viewChanged = true;
                    } else if (event.xbutton.button == Button5) {
                        cam.zoomAtPixel(1.0 / 1.18, event.xbutton.x, event.xbutton.y, width, height);
                        viewChanged = true;
                    }
                    break;
                case ButtonRelease:
                    if (event.xbutton.button == Button1) {
                        draggingRotate = false;
                        draggingPan = false;
                    } else if (event.xbutton.button == Button3) {
                        draggingPan = false;
                    }
                    break;
                case MotionNotify: {
                    const int dx = event.xmotion.x - lastMouseX;
                    const int dy = event.xmotion.y - lastMouseY;
                    lastMouseX = event.xmotion.x;
                    lastMouseY = event.xmotion.y;
                    if (draggingPan) {
                        const double f = cam.zoom / std::tan(CameraState::kBaseFovY * 0.5);
                        const double tDepth = cam.planeDepthAtPixel(lastMouseX, lastMouseY, width, height);
                        const double worldPerPx = (2.0 * tDepth) / (static_cast<double>(std::max(1u, height)) * f);
                        cam.panX -= static_cast<double>(dx) * worldPerPx;
                        cam.panY += static_cast<double>(dy) * worldPerPx;
                        viewChanged = true;
                    } else if (draggingRotate) {
                        cam.yaw += static_cast<double>(dx) * 0.008;
                        cam.pitch = std::clamp(cam.pitch + static_cast<double>(dy) * 0.008, -1.45, 1.45);
                        viewChanged = true;
                    }
                    break;
                }
                case KeyPress: {
                    lastMouseX = event.xkey.x;
                    lastMouseY = event.xkey.y;
                    const KeySym key = XLookupKeysym(&event.xkey, 0);
                    if (key == XK_Escape || key == XK_q) {
                        shouldClose = true;
                    } else if (key == XK_Left || key == XK_a) {
                        cam.yaw -= 0.08;
                        viewChanged = true;
                    } else if (key == XK_Right || key == XK_d) {
                        cam.yaw += 0.08;
                        viewChanged = true;
                    } else if (key == XK_Up || key == XK_w) {
                        cam.pitch = std::clamp(cam.pitch - 0.08, -1.45, 1.45);
                        viewChanged = true;
                    } else if (key == XK_Down || key == XK_s) {
                        cam.pitch = std::clamp(cam.pitch + 0.08, -1.45, 1.45);
                        viewChanged = true;
                    } else if (key == XK_plus || key == XK_equal || key == XK_z) {
                        cam.zoomAtPixel(1.18, lastMouseX, lastMouseY, width, height);
                        viewChanged = true;
                    } else if (key == XK_minus || key == XK_x) {
                        cam.zoomAtPixel(1.0 / 1.18, lastMouseX, lastMouseY, width, height);
                        viewChanged = true;
                    } else if (key == XK_r) {
                        cam = CameraState{};
                        viewChanged = true;
                    } else if (key == XK_space) {
                        opts.adaptiveMode = !opts.adaptiveMode;
                    } else if (key == XK_c) {
                        opts.showControlPolygon = !opts.showControlPolygon;
                    } else if (key == XK_bracketleft) {
                        opts.pixelTolerance = std::max(0.10, opts.pixelTolerance * 0.65);
                    } else if (key == XK_bracketright) {
                        opts.pixelTolerance = std::min(20.0, opts.pixelTolerance / 0.65);
                    } else if (key == XK_1 || key == XK_t) {
                        opts.triangleAlpha = 0.25f;
                    } else if (key == XK_2 || key == XK_m) {
                        opts.triangleAlpha = 0.55f;
                    } else if (key == XK_3 || key == XK_o) {
                        opts.triangleAlpha = 0.95f;
                    } else if (key == XK_4) {
                        opts.triangleAlpha = 1.00f;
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

    // Z-buffer desativado: sem teste nem escrita de profundidade
    const vk::PipelineDepthStencilStateCreateInfo depthStencil(
        {},
        VK_FALSE,
        VK_FALSE,
        vk::CompareOp::eAlways,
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

struct HostVisibleBuffer {
    vk::UniqueBuffer buffer;
    vk::UniqueDeviceMemory memory;
    void* mapped = nullptr;
};

HostVisibleBuffer createHostVisibleBuffer(vk::PhysicalDevice physDevice,
                                          vk::Device device,
                                          vk::DeviceSize size) {
    HostVisibleBuffer out;
    out.buffer = device.createBufferUnique(vk::BufferCreateInfo(
        {}, size, vk::BufferUsageFlagBits::eVertexBuffer, vk::SharingMode::eExclusive));
    const auto memReqs = device.getBufferMemoryRequirements(*out.buffer);
    const uint32_t memType = findMemoryType(
        physDevice,
        memReqs.memoryTypeBits,
        vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
    out.memory = device.allocateMemoryUnique(vk::MemoryAllocateInfo(memReqs.size, memType));
    device.bindBufferMemory(*out.buffer, *out.memory, 0);
    out.mapped = device.mapMemory(*out.memory, 0, size);
    return out;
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
    return 0.55f;
}

std::string formatZoom(double zoom) {
    std::ostringstream oss;
    if (zoom >= 10000.0) {
        oss << std::scientific << std::setprecision(2) << zoom << "x";
    } else if (zoom >= 100.0) {
        oss << std::fixed << std::setprecision(0) << zoom << "x";
    } else {
        oss << std::fixed << std::setprecision(1) << zoom << "x";
    }
    return oss.str();
}

std::optional<Vec3d> projectNdc(const Mat4d& viewProj, const Vec3d& p) {
    const double cx = viewProj.m[0] * p.x + viewProj.m[4] * p.y + viewProj.m[8] * p.z + viewProj.m[12];
    const double cy = viewProj.m[1] * p.x + viewProj.m[5] * p.y + viewProj.m[9] * p.z + viewProj.m[13];
    const double cz = viewProj.m[2] * p.x + viewProj.m[6] * p.y + viewProj.m[10] * p.z + viewProj.m[14];
    const double cw = viewProj.m[3] * p.x + viewProj.m[7] * p.y + viewProj.m[11] * p.z + viewProj.m[15];
    if (cw <= 1e-6) {
        return std::nullopt;
    }
    return Vec3d{cx / cw, cy / cw, cz / cw};
}

// Classifica o vertice A (topo esquerdo do V) em relacao ao triangulo em 3D/NDC:
// "fora" (nao sobrepoe o triangulo na projecao), "frente" (mais perto) ou "tras" (mais longe).
std::string classifyVertexA(const Vec3d& vertexAWorld,
                            const std::vector<TrianglePoint>& tri,
                            const Mat4d& modelRot,
                            const Mat4d& viewProj,
                            double panX,
                            double panY) {
    const auto ndcA = projectNdc(viewProj, toCentered(modelRot, vertexAWorld, panX, panY));
    const auto ndc0 = projectNdc(viewProj, toCentered(modelRot, tri[0].pos, panX, panY));
    const auto ndc1 = projectNdc(viewProj, toCentered(modelRot, tri[1].pos, panX, panY));
    const auto ndc2 = projectNdc(viewProj, toCentered(modelRot, tri[2].pos, panX, panY));
    if (!ndcA.has_value() || !ndc0.has_value() || !ndc1.has_value() || !ndc2.has_value()) {
        return "fora";
    }

    const double area = (ndc1->x - ndc0->x) * (ndc2->y - ndc0->y) -
                        (ndc2->x - ndc0->x) * (ndc1->y - ndc0->y);
    if (std::abs(area) <= 1e-12) {
        return "fora";
    }

    const double w0 = ((ndc1->x - ndcA->x) * (ndc2->y - ndcA->y) -
                       (ndc2->x - ndcA->x) * (ndc1->y - ndcA->y)) / area;
    const double w1 = ((ndc2->x - ndcA->x) * (ndc0->y - ndcA->y) -
                       (ndc0->x - ndcA->x) * (ndc2->y - ndcA->y)) / area;
    const double w2 = 1.0 - w0 - w1;

    if (w0 < -1e-6 || w1 < -1e-6 || w2 < -1e-6) {
        return "fora";
    }

    const double zTri = w0 * ndc0->z + w1 * ndc1->z + w2 * ndc2->z;
    return (ndcA->z < zTri - 1e-6) ? "frente" : "trás";
}

std::string makeWindowTitle(const RenderOptions& opts,
                            const CameraState& cam,
                            uint32_t segCount,
                            const std::string& vertexAState) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);
    oss << "Vulkan SEM Z-Buffer | Vertice A: " << vertexAState
        << " | " << (opts.adaptiveMode ? "Adaptativa" : "Uniforme")
        << " (" << segCount << " segs)"
        << " | Triangulo " << static_cast<int>(opts.triangleAlpha * 100.0f + 0.5f) << "% opaco"
        << " | Zoom: " << formatZoom(cam.zoom);
    return oss.str();
}

} // namespace

int main(int argc, char** argv) {
    try {
        const std::optional<uint64_t> maxFrames = parseMaxFramesArg(argc, argv);
        RenderOptions opts;
        opts.triangleAlpha = parseAlphaArg(argc, argv);
        CameraState cam;

        // 1. Criar janela X11
        X11Window window(kWindowWidth, kWindowHeight, "Vulkan NURBS: Triangulo + E + V");

        // 2. Criar instancia Vulkan com extensoes de superficie X11
        vk::ApplicationInfo appInfo("HelloNurbs", 1, "CG-IPRJ", 1, VK_API_VERSION_1_1);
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
        std::cout << "GPU selecionada: " << selected.physicalDevice.getProperties().deviceName << "\n"
                  << "Controles:\n"
                  << "  Botao esquerdo / Setas / WASD : Girar 3D\n"
                  << "  Botao direito / Shift+Arrastar: Mover (Pan)\n"
                  << "  Scroll / + / -                : Zoom infinito\n"
                  << "  R                             : Resetar camera\n"
                  << "  Espaco                        : Alternar Spline Adaptativa vs Uniforme\n"
                  << "  [ / ]                         : Ajustar tolerancia adaptativa (px)\n"
                  << "  C                             : Mostrar/ocultar poligono de controle NURBS\n"
                  << "  1 / 2 / 3 / 4                 : Opacidade do triangulo (25%, 55%, 95%, 100%)\n"
                  << "  ESC / Q                       : Sair\n";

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
        const float splineLineWidth = hasWideLines ? 2.8f : 1.0f;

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

        // 5. Configurar render pass, shaders, push constants e pipelines
        const vk::Format colorFormat =
            chooseSurfaceFormat(selected.physicalDevice.getSurfaceFormatsKHR(*surface)).format;
        const vk::Format depthFormat = findDepthFormat(selected.physicalDevice);

        vk::UniqueRenderPass renderPass = createRenderPass(*device, colorFormat, depthFormat);

        vk::UniqueShaderModule vertModule = device->createShaderModuleUnique(
            vk::ShaderModuleCreateInfo({}, sizeof(kVertexShaderSpirv), kVertexShaderSpirv));
        vk::UniqueShaderModule fragModule = device->createShaderModuleUnique(
            vk::ShaderModuleCreateInfo({}, sizeof(kFragmentShaderSpirv), kFragmentShaderSpirv));

        const vk::PushConstantRange pushRange(
            vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment,
            0,
            sizeof(PushConstants)
        );
        vk::UniquePipelineLayout pipelineLayout = device->createPipelineLayoutUnique(
            vk::PipelineLayoutCreateInfo({}, 0, nullptr, 1, &pushRange));

        vk::UniquePipeline splinePipeline = createGraphicsPipeline(
            *device, *pipelineLayout, *renderPass, *vertModule, *fragModule,
            vk::PrimitiveTopology::eLineList, splineLineWidth, false);
        vk::UniquePipeline controlPolygonPipeline = createGraphicsPipeline(
            *device, *pipelineLayout, *renderPass, *vertModule, *fragModule,
            vk::PrimitiveTopology::eLineList, 1.0f, false);
        vk::UniquePipeline transparentTrianglePipeline = createGraphicsPipeline(
            *device, *pipelineLayout, *renderPass, *vertModule, *fragModule,
            vk::PrimitiveTopology::eTriangleList, 1.0f, true);

        SwapchainResources swap = createSwapchainResources(
            selected.physicalDevice, *device, *surface, *renderPass, depthFormat,
            selected.queues, window.width, window.height);

        // 6. Buffers dinamicos por frame para o triangulo e para as splines NURBS
        const std::vector<TrianglePoint> triangleTemplate = buildTriangleTemplate();
        std::vector<HostVisibleBuffer> triangleBuffers;
        triangleBuffers.reserve(kMaxFramesInFlight);
        for (int i = 0; i < kMaxFramesInFlight; ++i) {
            triangleBuffers.push_back(createHostVisibleBuffer(
                selected.physicalDevice, *device, triangleTemplate.size() * sizeof(Vertex)));
        }

        std::vector<HostVisibleBuffer> curveBuffers;
        curveBuffers.reserve(kMaxFramesInFlight);
        for (int i = 0; i < kMaxFramesInFlight; ++i) {
            curveBuffers.push_back(createHostVisibleBuffer(
                selected.physicalDevice, *device, kMaxDynamicCurveVertices * sizeof(Vertex)));
        }

        const std::vector<NurbsCurve> letterCurves = buildLetterCurves();
        // Vertice A = vertice superior esquerdo da letra V
        const Vec3d vertexAWorld = letterCurves.back().controlPoints.front();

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
        std::string lastTitle;
        bool printOcclusionStatus = true;
        std::vector<Vertex> dynamicVertices;
        dynamicVertices.reserve(2048);

        while (!window.shouldClose) {
            window.pollEvents(cam, opts, printOcclusionStatus);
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

            // Calcula rotacao/pan em double e tesselacao adaptativa com descarte fora da tela
            const Mat4d modelRot = cam.buildModelRotation();
            const Mat4d viewProj = cam.buildViewProj(swap.extent.width, swap.extent.height);
            const std::array<float, 16> viewProjFloat = viewProj.toFloatArray();

            std::array<Vertex, 3> triVerts{};
            for (std::size_t i = 0; i < 3; ++i) {
                const Vec3d c = toCentered(modelRot, triangleTemplate[i].pos, cam.panX, cam.panY);
                triVerts[i] = Vertex{
                    {static_cast<float>(c.x), static_cast<float>(c.y), static_cast<float>(c.z)},
                    triangleTemplate[i].color
                };
            }
            std::memcpy(triangleBuffers[currentFrame].mapped, triVerts.data(), sizeof(triVerts));

            dynamicVertices.clear();
            uint32_t curveSegmentCount = 0;

            for (const auto& curve : letterCurves) {
                if (opts.adaptiveMode) {
                    const Vec3d c0 = toCentered(modelRot, evaluateNurbs(curve, 0.0), cam.panX, cam.panY);
                    const Vec3d c1 = toCentered(modelRot, evaluateNurbs(curve, 1.0), cam.panX, cam.panY);
                    subdivideNurbsAdaptive(
                        curve, 0.0, 1.0, c0, c1,
                        modelRot, viewProj, cam.panX, cam.panY,
                        swap.extent.width, swap.extent.height,
                        opts.pixelTolerance, 0,
                        dynamicVertices, curveSegmentCount);
                } else {
                    tessellateNurbsUniform(
                        curve, 6, modelRot, cam.panX, cam.panY,
                        dynamicVertices, curveSegmentCount);
                }
            }
            // Marcador losango no vertice A (topo esquerdo do V) com tamanho proporcional ao zoom
            {
                const double markerSize = 0.025 / std::max(0.05, cam.zoom);
                const Vec3d ca = toCentered(modelRot, vertexAWorld, cam.panX, cam.panY);
                constexpr std::array<float, 4> kColorA = {1.0f, 0.25f, 0.90f, 1.0f};
                const Vec3d up{ca.x, ca.y + markerSize, ca.z};
                const Vec3d dn{ca.x, ca.y - markerSize, ca.z};
                const Vec3d lf{ca.x - markerSize, ca.y, ca.z};
                const Vec3d rt{ca.x + markerSize, ca.y, ca.z};
                appendSegment(dynamicVertices, up, rt, kColorA);
                appendSegment(dynamicVertices, rt, dn, kColorA);
                appendSegment(dynamicVertices, dn, lf, kColorA);
                appendSegment(dynamicVertices, lf, up, kColorA);
            }
            const uint32_t splineVertexCount = static_cast<uint32_t>(dynamicVertices.size());

            const std::string vertexAState = classifyVertexA(
                vertexAWorld, triangleTemplate, modelRot, viewProj, cam.panX, cam.panY);
            if (printOcclusionStatus) {
                std::cout << vertexAState << std::endl;
                printOcclusionStatus = false;
            }

            if (opts.showControlPolygon) {
                constexpr std::array<float, 4> kCtrlColor = {0.55f, 0.55f, 0.65f, 1.0f};
                for (const auto& curve : letterCurves) {
                    for (std::size_t i = 0; i + 1 < curve.controlPoints.size(); ++i) {
                        const Vec3d ca = toCentered(modelRot, curve.controlPoints[i], cam.panX, cam.panY);
                        const Vec3d cb = toCentered(modelRot, curve.controlPoints[i + 1], cam.panX, cam.panY);
                        appendSegment(dynamicVertices, ca, cb, kCtrlColor);
                    }
                }
            }
            const uint32_t ctrlVertexOffset = splineVertexCount;
            const uint32_t ctrlVertexCount = static_cast<uint32_t>(dynamicVertices.size()) - ctrlVertexOffset;

            if (!dynamicVertices.empty()) {
                std::memcpy(
                    curveBuffers[currentFrame].mapped,
                    dynamicVertices.data(),
                    dynamicVertices.size() * sizeof(Vertex));
            }

            const std::string title = makeWindowTitle(opts, cam, curveSegmentCount, vertexAState);
            if (title != lastTitle) {
                lastTitle = title;
                window.setTitle(title);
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

            // Passo 1: desenhar as curvas NURBS de E e V (atras em z = -0.22)
            const vk::Buffer curveVb = *curveBuffers[currentFrame].buffer;
            cmd.bindVertexBuffers(0, 1, &curveVb, &offset);

            const PushConstants opaquePush{viewProjFloat, 1.0f};
            cmd.pushConstants<PushConstants>(
                *pipelineLayout,
                vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment,
                0,
                opaquePush);

            if (splineVertexCount > 0) {
                cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, *splinePipeline);
                cmd.draw(splineVertexCount, 1, 0, 0);
            }
            if (ctrlVertexCount > 0) {
                cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, *controlPolygonPipeline);
                cmd.draw(ctrlVertexCount, 1, ctrlVertexOffset, 0);
            }

            // Passo 2: desenhar o triangulo transparente (na frente em z = +0.22)
            const vk::Buffer triVb = *triangleBuffers[currentFrame].buffer;
            cmd.bindVertexBuffers(0, 1, &triVb, &offset);

            const PushConstants triPush{viewProjFloat, opts.triangleAlpha};
            cmd.pushConstants<PushConstants>(
                *pipelineLayout,
                vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment,
                0,
                triPush);
            cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, *transparentTrianglePipeline);
            cmd.draw(static_cast<uint32_t>(triangleTemplate.size()), 1, 0, 0);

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
