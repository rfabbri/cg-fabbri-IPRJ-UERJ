#define VK_USE_PLATFORM_XLIB_KHR
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>

// Avoid collisions with X11 macros
#ifdef None
#undef None
#endif
#ifdef Status
#undef Status
#endif
#ifdef Success
#undef Success
#endif
#ifdef Bool
#undef Bool
#endif

#include <vulkan/vulkan.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

constexpr uint32_t kInitialWidth = 800;
constexpr uint32_t kInitialHeight = 600;
constexpr uint32_t kMaxFramesInFlight = 2;
constexpr float kPi = 3.14159265358979323846f;
constexpr float kCameraDistance = 3.2f;
constexpr float kBaseFovYRad = 45.0f * (kPi / 180.0f);
constexpr float kMinZoom = 0.20f;
constexpr float kMaxZoom = 500.0f;
constexpr uint32_t kMaxDynamicVertices = 200000;
constexpr int kMaxAdaptiveDepth = 12;
constexpr int kFixedSegmentsPerSpan = 4;

volatile std::sig_atomic_t gStopRequested = 0;

void handleSignal(int) {
    gStopRequested = 1;
}

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
};

float dot(const Vec3& a, const Vec3& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

Vec3 cross(const Vec3& a, const Vec3& b) {
    return {
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x,
    };
}

Vec3 normalize(const Vec3& v) {
    const float len = std::sqrt(dot(v, v));
    if (len < 1e-8f) {
        return {0.0f, 0.0f, 0.0f};
    }
    return v * (1.0f / len);
}

struct Mat4 {
    float m[16]{};

    static Mat4 identity() {
        Mat4 r{};
        r.m[0] = 1.0f;
        r.m[5] = 1.0f;
        r.m[10] = 1.0f;
        r.m[15] = 1.0f;
        return r;
    }

    static Mat4 multiply(const Mat4& a, const Mat4& b) {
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

    static Mat4 perspectiveVulkan(float fovYRad, float aspect, float nearZ, float farZ, float zoom) {
        Mat4 r{};
        const float f = zoom / std::tan(fovYRad * 0.5f);
        r.m[0] = f / std::max(aspect, 1e-4f);
        r.m[5] = -f; // Flip Y for Vulkan NDC (+Y down)
        r.m[10] = farZ / (nearZ - farZ);
        r.m[11] = -1.0f;
        r.m[14] = (nearZ * farZ) / (nearZ - farZ);
        return r;
    }

    static Mat4 lookAt(const Vec3& eye, const Vec3& center, const Vec3& up) {
        const Vec3 f = normalize(center - eye);
        const Vec3 s = normalize(cross(f, up));
        const Vec3 u = cross(s, f);

        Mat4 r = identity();
        r.m[0] = s.x;
        r.m[4] = s.y;
        r.m[8] = s.z;

        r.m[1] = u.x;
        r.m[5] = u.y;
        r.m[9] = u.z;

        r.m[2] = -f.x;
        r.m[6] = -f.y;
        r.m[10] = -f.z;

        r.m[12] = -dot(s, eye);
        r.m[13] = -dot(u, eye);
        r.m[14] = dot(f, eye);
        return r;
    }
};

struct Vertex {
    float pos[3];
    float color[4];
};

struct PushConstants {
    float mvp[16];
    float pointSize;
};

void vkCheck(VkResult result, const char* context) {
    if (result != VK_SUCCESS) {
        throw std::runtime_error(std::string(context) + " failed (VkResult=" + std::to_string(result) + ")");
    }
}

std::vector<char> readShaderFile(const std::string& filename) {
    std::vector<std::string> candidates = {
        filename,
        std::string("shaders/") + filename,
    };
#ifdef HELLO_OCCLUSION_SHADER_DIR
    candidates.push_back(std::string(HELLO_OCCLUSION_SHADER_DIR) + "/" + filename);
#endif

    for (const auto& path : candidates) {
        std::ifstream file(path, std::ios::ate | std::ios::binary);
        if (file.is_open()) {
            const std::streamsize fileSize = file.tellg();
            if (fileSize <= 0) {
                continue;
            }
            std::vector<char> buffer(static_cast<size_t>(fileSize));
            file.seekg(0);
            file.read(buffer.data(), fileSize);
            return buffer;
        }
    }

    throw std::runtime_error("Failed to open SPIR-V shader: " + filename);
}

bool hasLayer(const char* layerName) {
    uint32_t count = 0;
    vkEnumerateInstanceLayerProperties(&count, nullptr);
    std::vector<VkLayerProperties> layers(count);
    vkEnumerateInstanceLayerProperties(&count, layers.data());
    for (const auto& layer : layers) {
        if (std::strcmp(layer.layerName, layerName) == 0) {
            return true;
        }
    }
    return false;
}

bool hasDeviceExtension(VkPhysicalDevice device, const char* extName) {
    uint32_t count = 0;
    vkEnumerateDeviceExtensionProperties(device, nullptr, &count, nullptr);
    std::vector<VkExtensionProperties> extensions(count);
    vkEnumerateDeviceExtensionProperties(device, nullptr, &count, extensions.data());
    for (const auto& ext : extensions) {
        if (std::strcmp(ext.extensionName, extName) == 0) {
            return true;
        }
    }
    return false;
}

struct NurbsCurve {
    int degree = 2;
    std::vector<Vec3> controlPoints;
    std::vector<float> weights;
    std::vector<float> knots;
    std::array<float, 4> color{1.0f, 1.0f, 1.0f, 1.0f};

    float domainMin() const {
        return knots[static_cast<size_t>(degree)];
    }

    float domainMax() const {
        return knots[controlPoints.size()];
    }

    std::vector<std::pair<float, float>> uniqueSpans() const {
        std::vector<std::pair<float, float>> spans;
        const size_t startIdx = static_cast<size_t>(degree);
        const size_t endIdx = controlPoints.size();
        for (size_t i = startIdx; i < endIdx; ++i) {
            if (knots[i + 1] > knots[i] + 1e-6f) {
                spans.emplace_back(knots[i], knots[i + 1]);
            }
        }
        return spans;
    }

    // Evaluates the rational B-spline (NURBS) at parameter u using the Cox-de Boor algorithm
    // (Piegl & Tiller, The NURBS Book, Algorithm A2.2 / A4.1).
    Vec3 evaluate(float u) const {
        const int n = static_cast<int>(controlPoints.size()) - 1;
        const int p = degree;
        const float uMin = knots[static_cast<size_t>(p)];
        const float uMax = knots[static_cast<size_t>(n + 1)];

        if (u <= uMin) {
            return controlPoints.front();
        }
        if (u >= uMax) {
            return controlPoints.back();
        }

        // Binary search for knot span: knots[span] <= u < knots[span + 1]
        int low = p;
        int high = n + 1;
        int span = (low + high) / 2;
        while (u < knots[static_cast<size_t>(span)] || u >= knots[static_cast<size_t>(span + 1)]) {
            if (u < knots[static_cast<size_t>(span)]) {
                high = span;
            } else {
                low = span;
            }
            span = (low + high) / 2;
        }

        // Compute non-zero B-spline basis functions N_{span-p..span, p}(u)
        std::array<float, 8> N{};
        std::array<float, 8> left{};
        std::array<float, 8> right{};
        N[0] = 1.0f;

        for (int j = 1; j <= p; ++j) {
            left[static_cast<size_t>(j)] = u - knots[static_cast<size_t>(span + 1 - j)];
            right[static_cast<size_t>(j)] = knots[static_cast<size_t>(span + j)] - u;
            float saved = 0.0f;
            for (int r = 0; r < j; ++r) {
                const float denom =
                    right[static_cast<size_t>(r + 1)] + left[static_cast<size_t>(j - r)];
                const float temp = (denom > 1e-12f) ? (N[static_cast<size_t>(r)] / denom) : 0.0f;
                N[static_cast<size_t>(r)] = saved + right[static_cast<size_t>(r + 1)] * temp;
                saved = left[static_cast<size_t>(j - r)] * temp;
            }
            N[static_cast<size_t>(j)] = saved;
        }

        // Homogeneous rational combination
        Vec3 weightedSum{0.0f, 0.0f, 0.0f};
        float weightTotal = 0.0f;
        for (int j = 0; j <= p; ++j) {
            const size_t idx = static_cast<size_t>(span - p + j);
            const float basisWeight = N[static_cast<size_t>(j)] * weights[idx];
            weightedSum = weightedSum + controlPoints[idx] * basisWeight;
            weightTotal += basisWeight;
        }
        return weightedSum * (1.0f / std::max(weightTotal, 1e-12f));
    }
};

std::vector<float> makeClampedUniformKnots(size_t numControlPoints, int degree) {
    const size_t knotCount = numControlPoints + static_cast<size_t>(degree) + 1;
    std::vector<float> knots(knotCount, 0.0f);
    const size_t interiorCount = numControlPoints - static_cast<size_t>(degree) - 1;
    for (size_t i = 0; i <= static_cast<size_t>(degree); ++i) {
        knots[i] = 0.0f;
        knots[knotCount - 1 - i] = 1.0f;
    }
    for (size_t i = 1; i <= interiorCount; ++i) {
        knots[static_cast<size_t>(degree) + i] =
            static_cast<float>(i) / static_cast<float>(interiorCount + 1);
    }
    return knots;
}

// Constructs an exact circular arc as a rational quadratic (degree 2) NURBS curve.
NurbsCurve makeExactNurbsCircularArc(
    float cx, float cy, float z, float radius,
    float startAngleRad, float endAngleRad, int spanCount,
    const std::array<float, 4>& color) {
    NurbsCurve curve{};
    curve.degree = 2;
    curve.color = color;

    const float totalSweep = endAngleRad - startAngleRad;
    const float spanSweep = totalSweep / static_cast<float>(spanCount);
    const float halfSweep = spanSweep * 0.5f;
    const float midWeight = std::cos(halfSweep);
    const float tangentRadius = radius / midWeight;

    curve.controlPoints.reserve(static_cast<size_t>(2 * spanCount + 1));
    curve.weights.reserve(static_cast<size_t>(2 * spanCount + 1));

    for (int s = 0; s < spanCount; ++s) {
        const float a0 = startAngleRad + static_cast<float>(s) * spanSweep;
        const float aMid = a0 + halfSweep;
        if (s == 0) {
            curve.controlPoints.push_back({cx + radius * std::cos(a0), cy + radius * std::sin(a0), z});
            curve.weights.push_back(1.0f);
        }
        curve.controlPoints.push_back(
            {cx + tangentRadius * std::cos(aMid), cy + tangentRadius * std::sin(aMid), z});
        curve.weights.push_back(midWeight);

        const float a1 = a0 + spanSweep;
        curve.controlPoints.push_back({cx + radius * std::cos(a1), cy + radius * std::sin(a1), z});
        curve.weights.push_back(1.0f);
    }

    curve.knots.reserve(static_cast<size_t>(2 * spanCount + 4));
    curve.knots.push_back(0.0f);
    curve.knots.push_back(0.0f);
    curve.knots.push_back(0.0f);
    for (int s = 1; s < spanCount; ++s) {
        const float u = static_cast<float>(s) / static_cast<float>(spanCount);
        curve.knots.push_back(u);
        curve.knots.push_back(u);
    }
    curve.knots.push_back(1.0f);
    curve.knots.push_back(1.0f);
    curve.knots.push_back(1.0f);

    return curve;
}

// Stage 4: Builds letter 'C' entirely as exact rational NURBS curves (outer arc, inner arc,
// and G1-continuous semicircular rounded end-caps).
std::vector<NurbsCurve> buildNurbsLetterC() {
    const float cx = -0.06f;
    const float cy = 0.00f;
    const float z = -0.18f;
    const float rOut = 0.52f;
    const float rIn = 0.33f;
    const float rMid = 0.5f * (rOut + rIn);
    const float rCap = 0.5f * (rOut - rIn);

    const float startAngle = 42.0f * (kPi / 180.0f);
    const float endAngle = 318.0f * (kPi / 180.0f);
    const std::array<float, 4> gold = {1.0f, 0.90f, 0.18f, 1.0f};

    std::vector<NurbsCurve> curves;
    curves.push_back(makeExactNurbsCircularArc(cx, cy, z, rOut, startAngle, endAngle, 3, gold));
    curves.push_back(makeExactNurbsCircularArc(cx, cy, z, rIn, startAngle, endAngle, 3, gold));

    // Top rounded cap (G1-smooth semicircular NURBS arc closing outer to inner)
    const float topCapX = cx + rMid * std::cos(startAngle);
    const float topCapY = cy + rMid * std::sin(startAngle);
    curves.push_back(
        makeExactNurbsCircularArc(topCapX, topCapY, z, rCap, startAngle, startAngle - kPi, 2, gold));

    // Bottom rounded cap (G1-smooth semicircular NURBS arc closing outer to inner)
    const float botCapX = cx + rMid * std::cos(endAngle);
    const float botCapY = cy + rMid * std::sin(endAngle);
    curves.push_back(
        makeExactNurbsCircularArc(botCapX, botCapY, z, rCap, endAngle, endAngle + kPi, 2, gold));

    return curves;
}

// Stage 3 & 4: Letter 'V' defined with exactly 3 control vertices (top-left, bottom apex,
// top-right) as a single rational quadratic (degree 2) NURBS curve (hyperbolic blend).
std::vector<NurbsCurve> buildNurbsLetterV() {
    const float vx = 0.96f;
    const float z = -0.18f;
    const std::array<float, 4> cyan = {0.20f, 0.92f, 1.00f, 1.00f};

    NurbsCurve vCurve{};
    vCurve.degree = 2;
    vCurve.color = cyan;
    vCurve.controlPoints = {
        {vx - 0.42f,  0.52f, z}, // Top-left vertex
        {vx + 0.00f, -0.75f, z}, // Bottom apex vertex
        {vx + 0.42f,  0.52f, z}, // Top-right vertex
    };
    vCurve.weights = {1.0f, 4.0f, 1.0f};
    vCurve.knots = makeClampedUniformKnots(vCurve.controlPoints.size(), vCurve.degree);

    return {std::move(vCurve)};
}

Vertex makeVertex(const Vec3& p, const std::array<float, 4>& color) {
    Vertex v{};
    v.pos[0] = p.x;
    v.pos[1] = p.y;
    v.pos[2] = p.z;
    v.color[0] = color[0];
    v.color[1] = color[1];
    v.color[2] = color[2];
    v.color[3] = color[3];
    return v;
}

struct ScreenPoint {
    float x = 0.0f;
    float y = 0.0f;
    bool valid = false;
};

ScreenPoint projectToScreen(const Vec3& p, const Mat4& mvp, float width, float height) {
    const float cx = mvp.m[0] * p.x + mvp.m[4] * p.y + mvp.m[8] * p.z + mvp.m[12];
    const float cy = mvp.m[1] * p.x + mvp.m[5] * p.y + mvp.m[9] * p.z + mvp.m[13];
    const float cw = mvp.m[3] * p.x + mvp.m[7] * p.y + mvp.m[11] * p.z + mvp.m[15];
    if (cw <= 1e-4f) {
        return {0.0f, 0.0f, false};
    }
    const float invW = 1.0f / cw;
    const float ndcX = cx * invW;
    const float ndcY = cy * invW;
    return {
        (ndcX * 0.5f + 0.5f) * width,
        (ndcY * 0.5f + 0.5f) * height,
        true,
    };
}

float pointToSegmentDistSq2D(const ScreenPoint& p, const ScreenPoint& a, const ScreenPoint& b) {
    const float vx = b.x - a.x;
    const float vy = b.y - a.y;
    const float wx = p.x - a.x;
    const float wy = p.y - a.y;
    const float lenSq = vx * vx + vy * vy;
    float t = 0.0f;
    if (lenSq > 1e-8f) {
        t = std::clamp((wx * vx + wy * vy) / lenSq, 0.0f, 1.0f);
    }
    const float dx = p.x - (a.x + t * vx);
    const float dy = p.y - (a.y + t * vy);
    return dx * dx + dy * dy;
}

// Stage 5: Recursive view-dependent adaptive NURBS subdivision driven by screen-space
// chordal deviation (in pixels), curvature, and conservative viewport frustum culling.
void subdivideNurbsSpanAdaptive(
    const NurbsCurve& curve,
    float u0, float u1,
    const Vec3& p0, const Vec3& p1,
    const ScreenPoint& s0, const ScreenPoint& s1,
    int depth,
    const Mat4& mvp, float width, float height,
    float tolSqPx,
    uint32_t maxLineVertices,
    std::vector<Vertex>& outLines,
    std::vector<Vertex>* outMarkers) {

    const float um = 0.5f * (u0 + u1);
    const Vec3 pm = curve.evaluate(um);
    const ScreenPoint sm = projectToScreen(pm, mvp, width, height);

    bool needSplit = false;
    if (depth < kMaxAdaptiveDepth && (outLines.size() + 4 <= maxLineVertices)) {
        const Vec3 pq1 = curve.evaluate(0.75f * u0 + 0.25f * u1);
        const Vec3 pq3 = curve.evaluate(0.25f * u0 + 0.75f * u1);
        const ScreenPoint sq1 = projectToScreen(pq1, mvp, width, height);
        const ScreenPoint sq3 = projectToScreen(pq3, mvp, width, height);

        const std::array<ScreenPoint, 5> pts = {s0, s1, sm, sq1, sq3};
        bool anyValid = false;
        for (const auto& sp : pts) {
            if (sp.valid) {
                anyValid = true;
                break;
            }
        }

        // Conservative off-screen frustum culling after depth >= 2 so zoomed-in regions
        // refine heavily while off-screen spans remain coarse.
        bool allOutsideSameSide = false;
        if (depth >= 2 && anyValid) {
            constexpr float kMargin = 120.0f;
            bool allLeft = true, allRight = true, allTop = true, allBottom = true;
            for (const auto& sp : pts) {
                if (!sp.valid) {
                    continue;
                }
                if (sp.x >= -kMargin) allLeft = false;
                if (sp.x <= width + kMargin) allRight = false;
                if (sp.y >= -kMargin) allTop = false;
                if (sp.y <= height + kMargin) allBottom = false;
            }
            allOutsideSameSide = allLeft || allRight || allTop || allBottom;
        }

        if (anyValid && !allOutsideSameSide) {
            if (depth < 1) {
                // Force at least one split per knot span to catch symmetric S-curves / arcs
                needSplit = true;
            } else if (s0.valid && s1.valid && sm.valid && sq1.valid && sq3.valid) {
                const float errMid = pointToSegmentDistSq2D(sm, s0, s1);
                const float errQ1 = pointToSegmentDistSq2D(sq1, s0, s1);
                const float errQ3 = pointToSegmentDistSq2D(sq3, s0, s1);
                const float maxErrSq = std::max({errMid, errQ1, errQ3});
                needSplit = (maxErrSq > tolSqPx);
            } else {
                // Straddling the near plane: refine modestly
                needSplit = (depth < 4);
            }
        }
    }

    if (needSplit) {
        subdivideNurbsSpanAdaptive(
            curve, u0, um, p0, pm, s0, sm, depth + 1,
            mvp, width, height, tolSqPx, maxLineVertices, outLines, outMarkers);
        subdivideNurbsSpanAdaptive(
            curve, um, u1, pm, p1, sm, s1, depth + 1,
            mvp, width, height, tolSqPx, maxLineVertices, outLines, outMarkers);
    } else if (outLines.size() + 2 <= maxLineVertices) {
        outLines.push_back(makeVertex(p0, curve.color));
        outLines.push_back(makeVertex(p1, curve.color));
        if (outMarkers != nullptr) {
            const std::array<float, 4> markerColor = {1.0f, 1.0f, 1.0f, 1.0f};
            outMarkers->push_back(makeVertex(p0, markerColor));
        }
    }
}

uint32_t tessellateNurbsCurves(
    const std::vector<NurbsCurve>& curves,
    bool adaptive,
    const Mat4& mvp,
    float width,
    float height,
    float pixelTolerance,
    uint32_t maxLineVertices,
    std::vector<Vertex>& outLines,
    std::vector<Vertex>* outMarkers) {

    const size_t beforeCount = outLines.size();
    const float tolSq = pixelTolerance * pixelTolerance;

    for (const auto& curve : curves) {
        const auto spans = curve.uniqueSpans();
        for (const auto& [u0, u1] : spans) {
            if (adaptive) {
                const Vec3 p0 = curve.evaluate(u0);
                const Vec3 p1 = curve.evaluate(u1);
                const ScreenPoint s0 = projectToScreen(p0, mvp, width, height);
                const ScreenPoint s1 = projectToScreen(p1, mvp, width, height);
                subdivideNurbsSpanAdaptive(
                    curve, u0, u1, p0, p1, s0, s1, 0,
                    mvp, width, height, tolSq, maxLineVertices, outLines, outMarkers);
                if (outMarkers != nullptr) {
                    outMarkers->push_back(makeVertex(p1, {1.0f, 1.0f, 1.0f, 1.0f}));
                }
            } else {
                Vec3 prev = curve.evaluate(u0);
                if (outMarkers != nullptr) {
                    outMarkers->push_back(makeVertex(prev, {1.0f, 1.0f, 1.0f, 1.0f}));
                }
                for (int i = 1; i <= kFixedSegmentsPerSpan; ++i) {
                    const float t = static_cast<float>(i) / static_cast<float>(kFixedSegmentsPerSpan);
                    const Vec3 curr = curve.evaluate(u0 + t * (u1 - u0));
                    if (outLines.size() + 2 <= maxLineVertices) {
                        outLines.push_back(makeVertex(prev, curve.color));
                        outLines.push_back(makeVertex(curr, curve.color));
                    }
                    if (outMarkers != nullptr) {
                        outMarkers->push_back(makeVertex(curr, {1.0f, 1.0f, 1.0f, 1.0f}));
                    }
                    prev = curr;
                }
            }
        }
    }

    return static_cast<uint32_t>((outLines.size() - beforeCount) / 2);
}

void appendControlPolygon(
    const std::vector<NurbsCurve>& curves,
    std::vector<Vertex>& outLines,
    std::vector<Vertex>& outPoints) {
    const std::array<float, 4> polyColor = {0.85f, 0.45f, 0.95f, 0.70f};
    const std::array<float, 4> ptColor = {1.00f, 0.35f, 0.75f, 1.00f};
    for (const auto& curve : curves) {
        for (size_t i = 0; i < curve.controlPoints.size(); ++i) {
            outPoints.push_back(makeVertex(curve.controlPoints[i], ptColor));
            if (i + 1 < curve.controlPoints.size()) {
                outLines.push_back(makeVertex(curve.controlPoints[i], polyColor));
                outLines.push_back(makeVertex(curve.controlPoints[i + 1], polyColor));
            }
        }
    }
}

enum class OcclusionRelation {
    Outside,
    InFront,
    Behind,
    Coplanar,
};

struct OcclusionResult {
    OcclusionRelation relation = OcclusionRelation::Outside;
    bool overlapsTriangle2D = false;
    bool inFrontOfCamera = true;
    float ndcDepthA = 0.0f;
    float zBufTrianglePlane = 1.0f;
    float gpuDepthAtA = 1.0f;
    bool gpuDepthValid = false;
};

struct ProjectedDepthPoint {
    float sx = 0.0f;
    float sy = 0.0f;
    float ndcZ = 1.0f;
    float clipW = 0.0f;
    bool valid = false;
};

ProjectedDepthPoint projectWithDepth(const Vec3& p, const Mat4& mvp, float width, float height) {
    const float cx = mvp.m[0] * p.x + mvp.m[4] * p.y + mvp.m[8] * p.z + mvp.m[12];
    const float cy = mvp.m[1] * p.x + mvp.m[5] * p.y + mvp.m[9] * p.z + mvp.m[13];
    const float cz = mvp.m[2] * p.x + mvp.m[6] * p.y + mvp.m[10] * p.z + mvp.m[14];
    const float cw = mvp.m[3] * p.x + mvp.m[7] * p.y + mvp.m[11] * p.z + mvp.m[15];
    if (cw <= 1e-4f) {
        return {0.0f, 0.0f, 1.0f, cw, false};
    }
    const float invW = 1.0f / cw;
    return {
        (cx * invW * 0.5f + 0.5f) * width,
        (cy * invW * 0.5f + 0.5f) * height,
        cz * invW,
        cw,
        true,
    };
}

float edgeDepth2D(const ProjectedDepthPoint& a, const ProjectedDepthPoint& b, const ProjectedDepthPoint& p) {
    return (p.sx - a.sx) * (b.sy - a.sy) - (p.sy - a.sy) * (b.sx - a.sx);
}

// Version 2 (WITH Z-buffer): Evaluates occlusion in Vulkan's [0, 1] Z-buffer depth space.
// Uses the exact screen-space affine Z-buffer interpolator of the triangle (z_ZBuf(sx, sy) =
// l0*z0 + l1*z1 + l2*z2) and pairs it with live GPU D32_SFLOAT depth-buffer readback.
OcclusionResult zBufferOcclusionOfA(
    const Vec3& pointA,
    const std::vector<Vertex>& tri,
    const Mat4& mvp,
    float width,
    float height,
    float gpuDepthAtA,
    bool gpuDepthValid) {
    OcclusionResult res{};
    res.gpuDepthAtA = gpuDepthAtA;
    res.gpuDepthValid = gpuDepthValid;
    if (tri.size() < 3) {
        return res;
    }

    const Vec3 t0{tri[0].pos[0], tri[0].pos[1], tri[0].pos[2]};
    const Vec3 t1{tri[1].pos[0], tri[1].pos[1], tri[1].pos[2]};
    const Vec3 t2{tri[2].pos[0], tri[2].pos[1], tri[2].pos[2]};

    const ProjectedDepthPoint pA = projectWithDepth(pointA, mvp, width, height);
    const ProjectedDepthPoint p0 = projectWithDepth(t0, mvp, width, height);
    const ProjectedDepthPoint p1 = projectWithDepth(t1, mvp, width, height);
    const ProjectedDepthPoint p2 = projectWithDepth(t2, mvp, width, height);

    res.inFrontOfCamera = pA.valid;
    res.ndcDepthA = pA.ndcZ;

    if (!pA.valid || !p0.valid || !p1.valid || !p2.valid) {
        res.relation = OcclusionRelation::Outside;
        return res;
    }

    const float area = edgeDepth2D(p0, p1, p2);
    if (std::abs(area) < 1e-2f) {
        res.relation = OcclusionRelation::Outside;
        res.zBufTrianglePlane = pA.ndcZ;
        return res;
    }

    const float l0 = edgeDepth2D(p1, p2, pA) / area;
    const float l1 = edgeDepth2D(p2, p0, pA) / area;
    const float l2 = edgeDepth2D(p0, p1, pA) / area;
    res.overlapsTriangle2D = (l0 >= 0.0f && l1 >= 0.0f && l2 >= 0.0f);

    // Affine Z-buffer interpolation on the triangle's plane in Vulkan NDC depth [0, 1]
    const float invWPlane = l0 / p0.clipW + l1 / p1.clipW + l2 / p2.clipW;
    const float zTriPlane = l0 * p0.ndcZ + l1 * p1.ndcZ + l2 * p2.ndcZ;
    res.zBufTrianglePlane = zTriPlane;

    if (!res.overlapsTriangle2D) {
        res.relation = OcclusionRelation::Outside;
    } else if (invWPlane <= 1e-6f) {
        res.relation = OcclusionRelation::InFront;
    } else if (std::abs(pA.ndcZ - zTriPlane) < 1e-5f) {
        res.relation = OcclusionRelation::Coplanar;
    } else if (pA.ndcZ < zTriPlane) {
        // Smaller Z in Vulkan [0, 1] Z-buffer => closer to camera => IN FRONT in current POV
        res.relation = OcclusionRelation::InFront;
    } else {
        // Larger Z in Vulkan [0, 1] Z-buffer => occluded by triangle in current POV => BEHIND
        res.relation = OcclusionRelation::Behind;
    }

    return res;
}

// Minimal built-in 2D vector stroke font (normalized [0,1]x[0,1], +Y down in Vulkan NDC)
// so status text is rendered directly onto the Vulkan framebuffer without external font deps.
void appendHudGlyph(
    char ch,
    float xPx, float yPx,
    float charW, float charH,
    float viewW, float viewH,
    const std::array<float, 4>& color,
    std::vector<Vertex>& outLines) {
    struct Seg {
        float x0, y0, x1, y1;
    };

    auto emit = [&](std::initializer_list<Seg> segs) {
        for (const auto& s : segs) {
            const float px0 = xPx + s.x0 * charW;
            const float py0 = yPx + s.y0 * charH;
            const float px1 = xPx + s.x1 * charW;
            const float py1 = yPx + s.y1 * charH;
            const Vec3 ndc0{(px0 / viewW) * 2.0f - 1.0f, (py0 / viewH) * 2.0f - 1.0f, 0.0f};
            const Vec3 ndc1{(px1 / viewW) * 2.0f - 1.0f, (py1 / viewH) * 2.0f - 1.0f, 0.0f};
            outLines.push_back(makeVertex(ndc0, color));
            outLines.push_back(makeVertex(ndc1, color));
        }
    };

    if (ch >= 'a' && ch <= 'z') {
        ch = static_cast<char>(ch - 'a' + 'A');
    }

    switch (ch) {
        case 'A': emit({{0,1,0.5f,0},{0.5f,0,1,1},{0.2f,0.62f,0.8f,0.62f}}); break;
        case 'B': emit({{0,0,0,1},{0,0,0.75f,0},{0.75f,0,0.95f,0.22f},{0.95f,0.22f,0.75f,0.48f},{0,0.48f,0.8f,0.48f},{0.8f,0.48f,1,0.72f},{1,0.72f,0.78f,1},{0,1,0.78f,1}}); break;
        case 'C': emit({{1,0.18f,0.72f,0},{0.72f,0,0.25f,0},{0.25f,0,0,0.25f},{0,0.25f,0,0.75f},{0,0.75f,0.25f,1},{0.25f,1,0.72f,1},{0.72f,1,1,0.82f}}); break;
        case 'D': emit({{0,0,0,1},{0,0,0.68f,0},{0.68f,0,1,0.28f},{1,0.28f,1,0.72f},{1,0.72f,0.68f,1},{0,1,0.68f,1}}); break;
        case 'E': emit({{0,0,0,1},{0,0,1,0},{0,0.5f,0.78f,0.5f},{0,1,1,1}}); break;
        case 'F': emit({{0,0,0,1},{0,0,1,0},{0,0.5f,0.78f,0.5f}}); break;
        case 'G': emit({{1,0.18f,0.72f,0},{0.72f,0,0.25f,0},{0.25f,0,0,0.25f},{0,0.25f,0,0.75f},{0,0.75f,0.25f,1},{0.25f,1,0.85f,1},{0.85f,1,1,0.78f},{1,0.78f,1,0.52f},{0.52f,0.52f,1,0.52f}}); break;
        case 'H': emit({{0,0,0,1},{1,0,1,1},{0,0.5f,1,0.5f}}); break;
        case 'I': emit({{0.2f,0,0.8f,0},{0.5f,0,0.5f,1},{0.2f,1,0.8f,1}}); break;
        case 'J': emit({{0.2f,0,1,0},{0.75f,0,0.75f,0.78f},{0.75f,0.78f,0.5f,1},{0.5f,1,0.18f,1},{0.18f,1,0,0.78f}}); break;
        case 'K': emit({{0,0,0,1},{1,0,0,0.52f},{0.25f,0.4f,1,1}}); break;
        case 'L': emit({{0,0,0,1},{0,1,1,1}}); break;
        case 'M': emit({{0,1,0,0},{0,0,0.5f,0.55f},{0.5f,0.55f,1,0},{1,0,1,1}}); break;
        case 'N': emit({{0,1,0,0},{0,0,1,1},{1,1,1,0}}); break;
        case 'O': emit({{0.22f,0,0.78f,0},{0.78f,0,1,0.22f},{1,0.22f,1,0.78f},{1,0.78f,0.78f,1},{0.78f,1,0.22f,1},{0.22f,1,0,0.78f},{0,0.78f,0,0.22f},{0,0.22f,0.22f,0}}); break;
        case 'P': emit({{0,0,0,1},{0,0,0.75f,0},{0.75f,0,1,0.22f},{1,0.22f,1,0.35f},{1,0.35f,0.75f,0.55f},{0,0.55f,0.75f,0.55f}}); break;
        case 'Q': emit({{0.22f,0,0.78f,0},{0.78f,0,1,0.22f},{1,0.22f,1,0.78f},{1,0.78f,0.78f,1},{0.78f,1,0.22f,1},{0.22f,1,0,0.78f},{0,0.78f,0,0.22f},{0,0.22f,0.22f,0},{0.58f,0.68f,1,1}}); break;
        case 'R': emit({{0,0,0,1},{0,0,0.75f,0},{0.75f,0,1,0.22f},{1,0.22f,1,0.35f},{1,0.35f,0.75f,0.52f},{0,0.52f,0.75f,0.52f},{0.52f,0.52f,1,1}}); break;
        case 'S': emit({{1,0.18f,0.78f,0},{0.78f,0,0.22f,0},{0.22f,0,0,0.2f},{0,0.2f,0.18f,0.45f},{0.18f,0.45f,0.82f,0.55f},{0.82f,0.55f,1,0.78f},{1,0.78f,0.78f,1},{0.78f,1,0.22f,1},{0.22f,1,0,0.82f}}); break;
        case 'T': emit({{0,0,1,0},{0.5f,0,0.5f,1}}); break;
        case 'U': emit({{0,0,0,0.78f},{0,0.78f,0.22f,1},{0.22f,1,0.78f,1},{0.78f,1,1,0.78f},{1,0.78f,1,0}}); break;
        case 'V': emit({{0,0,0.5f,1},{0.5f,1,1,0}}); break;
        case 'W': emit({{0,0,0.2f,1},{0.2f,1,0.5f,0.45f},{0.5f,0.45f,0.8f,1},{0.8f,1,1,0}}); break;
        case 'X': emit({{0,0,1,1},{1,0,0,1}}); break;
        case 'Y': emit({{0,0,0.5f,0.5f},{1,0,0.5f,0.5f},{0.5f,0.5f,0.5f,1}}); break;
        case 'Z': emit({{0,0,1,0},{1,0,0,1},{0,1,1,1}}); break;
        case '0': emit({{0.2f,0,0.8f,0},{0.8f,0,1,0.2f},{1,0.2f,1,0.8f},{1,0.8f,0.8f,1},{0.8f,1,0.2f,1},{0.2f,1,0,0.8f},{0,0.8f,0,0.2f},{0,0.2f,0.2f,0},{0.15f,0.85f,0.85f,0.15f}}); break;
        case '1': emit({{0.25f,0.22f,0.55f,0},{0.55f,0,0.55f,1},{0.2f,1,0.85f,1}}); break;
        case '2': emit({{0,0.25f,0.25f,0},{0.25f,0,0.78f,0},{0.78f,0,1,0.22f},{1,0.22f,0,1},{0,1,1,1}}); break;
        case '3': emit({{0,0.18f,0.25f,0},{0.25f,0,0.78f,0},{0.78f,0,1,0.22f},{1,0.22f,0.72f,0.48f},{0.35f,0.48f,0.72f,0.48f},{0.72f,0.48f,1,0.75f},{1,0.75f,0.78f,1},{0.78f,1,0.22f,1},{0.22f,1,0,0.82f}}); break;
        case '4': emit({{0.75f,1,0.75f,0},{0.75f,0,0,0.65f},{0,0.65f,1,0.65f}}); break;
        case '5': emit({{1,0,0,0},{0,0,0,0.48f},{0,0.48f,0.78f,0.48f},{0.78f,0.48f,1,0.72f},{1,0.72f,0.78f,1},{0.78f,1,0.22f,1},{0.22f,1,0,0.82f}}); break;
        case '6': emit({{0.85f,0,0.25f,0},{0.25f,0,0,0.28f},{0,0.28f,0,0.78f},{0,0.78f,0.25f,1},{0.25f,1,0.78f,1},{0.78f,1,1,0.75f},{1,0.75f,0.78f,0.5f},{0.78f,0.5f,0,0.5f}}); break;
        case '7': emit({{0,0,1,0},{1,0,0.35f,1}}); break;
        case '8': emit({{0.22f,0,0.78f,0},{0.78f,0,1,0.22f},{1,0.22f,0.78f,0.48f},{0.78f,0.48f,0.22f,0.48f},{0.22f,0.48f,0,0.22f},{0,0.22f,0.22f,0},{0.22f,0.48f,0,0.75f},{0,0.75f,0.22f,1},{0.22f,1,0.78f,1},{0.78f,1,1,0.75f},{1,0.75f,0.78f,0.48f}}); break;
        case '9': emit({{1,0.5f,0.22f,0.5f},{0.22f,0.5f,0,0.25f},{0,0.25f,0.22f,0},{0.22f,0,0.78f,0},{0.78f,0,1,0.25f},{1,0.25f,1,0.75f},{1,0.75f,0.75f,1},{0.75f,1,0.18f,1}}); break;
        case ':': emit({{0.45f,0.25f,0.55f,0.35f},{0.45f,0.72f,0.55f,0.82f}}); break;
        case '.': emit({{0.42f,0.90f,0.58f,1.00f}}); break;
        case '-': emit({{0.15f,0.5f,0.85f,0.5f}}); break;
        case '+': emit({{0.15f,0.5f,0.85f,0.5f},{0.5f,0.18f,0.5f,0.82f}}); break;
        case '=': emit({{0.15f,0.35f,0.85f,0.35f},{0.15f,0.65f,0.85f,0.65f}}); break;
        case '/': emit({{0.15f,1.0f,0.85f,0.0f}}); break;
        case '|': emit({{0.5f,0.0f,0.5f,1.0f}}); break;
        case '(': emit({{0.75f,0.0f,0.32f,0.3f},{0.32f,0.3f,0.32f,0.7f},{0.32f,0.7f,0.75f,1.0f}}); break;
        case ')': emit({{0.25f,0.0f,0.68f,0.3f},{0.68f,0.3f,0.68f,0.7f},{0.68f,0.7f,0.25f,1.0f}}); break;
        default: break;
    }
}

void appendHudText(
    const std::string& text,
    float startXPx, float startYPx,
    float charW, float charH,
    float viewW, float viewH,
    const std::array<float, 4>& color,
    std::vector<Vertex>& outLines) {
    float cursorX = startXPx;
    const float advance = charW * 1.42f;
    for (char ch : text) {
        appendHudGlyph(ch, cursorX, startYPx, charW, charH, viewW, viewH, color, outLines);
        cursorX += advance;
    }
}

void appendHudQuad(
    float x0Px, float y0Px, float x1Px, float y1Px,
    float viewW, float viewH,
    const std::array<float, 4>& color,
    std::vector<Vertex>& outTris) {
    const float nx0 = (x0Px / viewW) * 2.0f - 1.0f;
    const float ny0 = (y0Px / viewH) * 2.0f - 1.0f;
    const float nx1 = (x1Px / viewW) * 2.0f - 1.0f;
    const float ny1 = (y1Px / viewH) * 2.0f - 1.0f;

    const Vertex v0 = makeVertex({nx0, ny0, 0.0f}, color);
    const Vertex v1 = makeVertex({nx1, ny0, 0.0f}, color);
    const Vertex v2 = makeVertex({nx1, ny1, 0.0f}, color);
    const Vertex v3 = makeVertex({nx0, ny1, 0.0f}, color);

    outTris.push_back(v0);
    outTris.push_back(v1);
    outTris.push_back(v2);
    outTris.push_back(v0);
    outTris.push_back(v2);
    outTris.push_back(v3);
}

// Builds a triangle at 95% opacity (alpha = 0.95) in front of the letters (z = +0.18).
std::vector<Vertex> buildTriangle() {
    const float z = 0.18f;
    const float alpha = 0.95f;
    return {
        {{-0.68f,  0.58f, z}, {1.00f, 0.22f, 0.28f, alpha}}, // Top (red)
        {{-1.32f, -0.56f, z}, {0.18f, 0.90f, 0.42f, alpha}}, // Bottom-left (green)
        {{-0.04f, -0.56f, z}, {0.22f, 0.52f, 1.00f, alpha}}, // Bottom-right (blue)
    };
}

class HelloOcclusionApp {
public:
    void run() {
        initWindow();
        initVulkan();
        mainLoop();
        cleanup();
    }

private:
    // X11 windowing state
    Display* display_ = nullptr;
    Window window_ = 0;
    Atom wmDeleteMessage_ = 0;
    uint32_t windowWidth_ = kInitialWidth;
    uint32_t windowHeight_ = kInitialHeight;
    bool framebufferResized_ = false;

    // Interactive orbit / zoom / pan camera state
    float yaw_ = 0.0f;
    float pitch_ = 0.0f;
    float zoom_ = 1.0f;
    Vec3 target_{0.0f, 0.0f, 0.0f};
    bool leftDragging_ = false;
    bool rightDragging_ = false;
    int lastMouseX_ = 0;
    int lastMouseY_ = 0;

    // Vulkan core objects
    VkInstance instance_ = VK_NULL_HANDLE;
    VkSurfaceKHR surface_ = VK_NULL_HANDLE;
    VkPhysicalDevice physicalDevice_ = VK_NULL_HANDLE;
    VkDevice device_ = VK_NULL_HANDLE;
    VkQueue graphicsQueue_ = VK_NULL_HANDLE;
    VkQueue presentQueue_ = VK_NULL_HANDLE;
    uint32_t graphicsFamily_ = 0;
    uint32_t presentFamily_ = 0;
    bool wideLinesSupported_ = false;
    bool fillModeNonSolidSupported_ = false;
    bool largePointsSupported_ = false;

    // Swapchain and depth resources
    VkSwapchainKHR swapchain_ = VK_NULL_HANDLE;
    VkFormat swapchainImageFormat_ = VK_FORMAT_UNDEFINED;
    VkExtent2D swapchainExtent_{0, 0};
    std::vector<VkImage> swapchainImages_;
    std::vector<VkImageView> swapchainImageViews_;

    VkFormat depthFormat_ = VK_FORMAT_UNDEFINED;
    VkImage depthImage_ = VK_NULL_HANDLE;
    VkDeviceMemory depthImageMemory_ = VK_NULL_HANDLE;
    VkImageView depthImageView_ = VK_NULL_HANDLE;
    bool depthReadbackSupported_ = false;
    std::array<VkBuffer, kMaxFramesInFlight> depthReadbackBuffers_{};
    std::array<VkDeviceMemory, kMaxFramesInFlight> depthReadbackMemories_{};
    std::array<float*, kMaxFramesInFlight> depthReadbackMapped_{};
    std::array<bool, kMaxFramesInFlight> depthReadbackSubmitted_{false, false};
    float lastGpuDepthAtA_ = 1.0f;
    bool hasGpuDepthSample_ = false;

    // Pipelines and per-frame dynamic vertex buffers
    VkPipelineLayout pipelineLayout_ = VK_NULL_HANDLE;
    VkPipeline wireframePipeline_ = VK_NULL_HANDLE;
    VkPipeline controlPolygonPipeline_ = VK_NULL_HANDLE;
    VkPipeline pointPipeline_ = VK_NULL_HANDLE;
    VkPipeline trianglePipeline_ = VK_NULL_HANDLE;
    VkPipeline hudQuadPipeline_ = VK_NULL_HANDLE;
    VkPipeline hudLinePipeline_ = VK_NULL_HANDLE;

    std::array<VkBuffer, kMaxFramesInFlight> dynamicVertexBuffers_{};
    std::array<VkDeviceMemory, kMaxFramesInFlight> dynamicVertexMemories_{};
    std::array<Vertex*, kMaxFramesInFlight> dynamicVertexMapped_{};

    // Scene geometry, adaptive NURBS state, and vertex A occlusion state
    std::vector<NurbsCurve> nurbsLetterC_;
    std::vector<NurbsCurve> nurbsLetterV_;
    std::vector<Vertex> triangleVertices_;
    Vec3 vertexA_{0.0f, 0.0f, 0.0f};
    OcclusionResult lastOcclusion_{};
    std::string lastInteractionLabel_ = "INICIAL";

    bool adaptiveMode_ = true;
    float pixelTolerance_ = 0.75f;
    bool showControlPolygon_ = false;
    bool showSampleMarkers_ = false;

    uint64_t geometryVersion_ = 1;
    uint64_t cachedCpuVersion_ = 0;
    std::array<uint64_t, kMaxFramesInFlight> uploadedVersions_{0, 0};

    std::vector<Vertex> cpuAllVertices_;
    uint32_t curveLineOffset_ = 0;
    uint32_t curveLineCount_ = 0;
    uint32_t controlLineOffset_ = 0;
    uint32_t controlLineCount_ = 0;
    uint32_t pointOffset_ = 0;
    uint32_t pointCount_ = 0;
    uint32_t triangleVertexOffset_ = 0;
    uint32_t triangleVertexCount_ = 0;
    uint32_t hudQuadOffset_ = 0;
    uint32_t hudQuadCount_ = 0;
    uint32_t hudLineOffset_ = 0;
    uint32_t hudLineCount_ = 0;
    uint32_t lastSegmentsC_ = 0;
    uint32_t lastSegmentsV_ = 0;
    std::string lastWindowTitle_;

    // Commands & sync
    VkCommandPool commandPool_ = VK_NULL_HANDLE;
    std::vector<VkCommandBuffer> commandBuffers_;
    std::vector<VkSemaphore> imageAvailableSemaphores_;
    std::vector<VkSemaphore> renderFinishedSemaphores_;
    std::vector<VkFence> inFlightFences_;
    uint32_t currentFrame_ = 0;

    void initWindow() {
        display_ = XOpenDisplay(nullptr);
        if (!display_) {
            throw std::runtime_error("Failed to open X11 display (check DISPLAY environment variable)");
        }

        const int screen = DefaultScreen(display_);
        Window root = RootWindow(display_, screen);

        window_ = XCreateSimpleWindow(
            display_, root,
            100, 100,
            windowWidth_, windowHeight_,
            1,
            BlackPixel(display_, screen),
            BlackPixel(display_, screen));

        XStoreName(display_, window_, "Vulkan 1.4 - Hello Occlusion V2 (Com Z-buffer)");

        XSelectInput(display_, window_,
                     ExposureMask | KeyPressMask | StructureNotifyMask |
                     ButtonPressMask | ButtonReleaseMask | PointerMotionMask);

        wmDeleteMessage_ = XInternAtom(display_, "WM_DELETE_WINDOW", False);
        XSetWMProtocols(display_, window_, &wmDeleteMessage_, 1);

        XMapWindow(display_, window_);
        XFlush(display_);
    }

    void initVulkan() {
        nurbsLetterC_ = buildNurbsLetterC();
        nurbsLetterV_ = buildNurbsLetterV();
        triangleVertices_ = buildTriangle();
        // Vertex A = top-left vertex of the 3-vertex letter 'V'
        vertexA_ = nurbsLetterV_.front().controlPoints[0];

        createInstance();
        createSurface();
        pickPhysicalDevice();
        createLogicalDevice();
        createSwapchain();
        createDepthResources();
        createDepthReadbackBuffers();
        createPipelines();
        createDynamicVertexBuffers();
        createCommandPoolAndBuffers();
        createSyncObjects();

        std::cout << "=== VERSAO 2: COM Z-BUFFER (GPU Depth Buffer D32_SFLOAT) ===\n"
                  << "Vertice A escolhido na letra V (topo esquerdo): ("
                  << vertexA_.x << ", " << vertexA_.y << ", " << vertexA_.z << ")\n"
                  << "Controls:\n"
                  << "  Left-drag / Arrows / WASD : Rotate 3D (prints occlusion of A)\n"
                  << "  Mouse wheel / + / -       : Zoom in / out (prints occlusion of A)\n"
                  << "  Right-drag                : Pan camera\n"
                  << "  Space / T                 : Toggle Adaptive vs Fixed NURBS tessellation\n"
                  << "  [ / ]                     : Decrease / increase pixel error tolerance\n"
                  << "  P                         : Toggle NURBS control polygon & points\n"
                  << "  M                         : Toggle adaptive spline vertex markers\n"
                  << "  R                         : Reset view\n"
                  << "  Q / Esc                   : Quit\n";
        reportOcclusionStatus("INICIAL");
    }

    void createInstance() {
        uint32_t loaderVersion = VK_API_VERSION_1_0;
        vkEnumerateInstanceVersion(&loaderVersion);
        if (loaderVersion < VK_API_VERSION_1_4) {
            throw std::runtime_error("Vulkan 1.4 or later is required by this project");
        }

        VkApplicationInfo appInfo{};
        appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
        appInfo.pApplicationName = "Hello Occlusion V2 (With GPU Z-Buffer)";
        appInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
        appInfo.pEngineName = "No Engine";
        appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
        appInfo.apiVersion = VK_API_VERSION_1_4;

        std::vector<const char*> extensions = {
            VK_KHR_SURFACE_EXTENSION_NAME,
            VK_KHR_XLIB_SURFACE_EXTENSION_NAME,
        };

        std::vector<const char*> layers;
        const char* envValidation = std::getenv("VK_VALIDATION");
        const bool enableValidation =
            (envValidation != nullptr && std::strcmp(envValidation, "1") == 0);
        if (enableValidation && hasLayer("VK_LAYER_KHRONOS_validation")) {
            layers.push_back("VK_LAYER_KHRONOS_validation");
        }

        VkInstanceCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
        createInfo.pApplicationInfo = &appInfo;
        createInfo.enabledLayerCount = static_cast<uint32_t>(layers.size());
        createInfo.ppEnabledLayerNames = layers.data();
        createInfo.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
        createInfo.ppEnabledExtensionNames = extensions.data();

        vkCheck(vkCreateInstance(&createInfo, nullptr, &instance_), "vkCreateInstance");
    }

    void createSurface() {
        VkXlibSurfaceCreateInfoKHR createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR;
        createInfo.dpy = display_;
        createInfo.window = window_;

        vkCheck(vkCreateXlibSurfaceKHR(instance_, &createInfo, nullptr, &surface_), "vkCreateXlibSurfaceKHR");
    }

    bool findQueueFamilies(VkPhysicalDevice device, uint32_t& outGraphics, uint32_t& outPresent) const {
        uint32_t count = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(device, &count, nullptr);
        std::vector<VkQueueFamilyProperties> families(count);
        vkGetPhysicalDeviceQueueFamilyProperties(device, &count, families.data());

        bool foundGraphics = false;
        bool foundPresent = false;
        for (uint32_t i = 0; i < count; ++i) {
            if (families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) {
                outGraphics = i;
                foundGraphics = true;
            }
            VkBool32 presentSupport = VK_FALSE;
            vkGetPhysicalDeviceSurfaceSupportKHR(device, i, surface_, &presentSupport);
            if (presentSupport == VK_TRUE) {
                outPresent = i;
                foundPresent = true;
            }
            if (foundGraphics && foundPresent && outGraphics == outPresent) {
                return true;
            }
        }
        return foundGraphics && foundPresent;
    }

    void pickPhysicalDevice() {
        uint32_t deviceCount = 0;
        vkEnumeratePhysicalDevices(instance_, &deviceCount, nullptr);
        if (deviceCount == 0) {
            throw std::runtime_error("No Vulkan physical devices found");
        }

        std::vector<VkPhysicalDevice> devices(deviceCount);
        vkEnumeratePhysicalDevices(instance_, &deviceCount, devices.data());

        int bestScore = -1;
        for (VkPhysicalDevice dev : devices) {
            VkPhysicalDeviceProperties props{};
            vkGetPhysicalDeviceProperties(dev, &props);

            if (props.apiVersion < VK_API_VERSION_1_4) {
                continue;
            }
            if (!hasDeviceExtension(dev, VK_KHR_SWAPCHAIN_EXTENSION_NAME)) {
                continue;
            }

            uint32_t gFam = 0;
            uint32_t pFam = 0;
            if (!findQueueFamilies(dev, gFam, pFam)) {
                continue;
            }

            uint32_t formatCount = 0;
            uint32_t presentModeCount = 0;
            vkGetPhysicalDeviceSurfaceFormatsKHR(dev, surface_, &formatCount, nullptr);
            vkGetPhysicalDeviceSurfacePresentModesKHR(dev, surface_, &presentModeCount, nullptr);
            if (formatCount == 0 || presentModeCount == 0) {
                continue;
            }

            VkPhysicalDeviceVulkan13Features vk13{};
            vk13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
            VkPhysicalDeviceFeatures2 features2{};
            features2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
            features2.pNext = &vk13;
            vkGetPhysicalDeviceFeatures2(dev, &features2);

            if (!vk13.dynamicRendering || !vk13.synchronization2) {
                continue;
            }

            int score = 1;
            if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) {
                score = 100;
            } else if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU) {
                score = 50;
            }

            if (score > bestScore) {
                bestScore = score;
                physicalDevice_ = dev;
                graphicsFamily_ = gFam;
                presentFamily_ = pFam;
                wideLinesSupported_ = (features2.features.wideLines == VK_TRUE);
                fillModeNonSolidSupported_ = (features2.features.fillModeNonSolid == VK_TRUE);
                largePointsSupported_ = (features2.features.largePoints == VK_TRUE);
            }
        }

        if (physicalDevice_ == VK_NULL_HANDLE) {
            throw std::runtime_error("No suitable Vulkan 1.4 GPU with swapchain, dynamicRendering, and synchronization2 found");
        }

        VkPhysicalDeviceProperties props{};
        vkGetPhysicalDeviceProperties(physicalDevice_, &props);
        std::cout << "Using Vulkan "
                  << VK_VERSION_MAJOR(props.apiVersion) << "."
                  << VK_VERSION_MINOR(props.apiVersion) << "."
                  << VK_VERSION_PATCH(props.apiVersion)
                  << " on " << props.deviceName << "\n";
    }

    void createLogicalDevice() {
        std::vector<uint32_t> uniqueFamilies = {graphicsFamily_};
        if (presentFamily_ != graphicsFamily_) {
            uniqueFamilies.push_back(presentFamily_);
        }

        const float queuePriority = 1.0f;
        std::vector<VkDeviceQueueCreateInfo> queueInfos;
        for (uint32_t family : uniqueFamilies) {
            VkDeviceQueueCreateInfo qInfo{};
            qInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
            qInfo.queueFamilyIndex = family;
            qInfo.queueCount = 1;
            qInfo.pQueuePriorities = &queuePriority;
            queueInfos.push_back(qInfo);
        }

        VkPhysicalDeviceVulkan13Features vk13Features{};
        vk13Features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
        vk13Features.dynamicRendering = VK_TRUE;
        vk13Features.synchronization2 = VK_TRUE;

        VkPhysicalDeviceFeatures2 deviceFeatures2{};
        deviceFeatures2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
        deviceFeatures2.pNext = &vk13Features;
        deviceFeatures2.features.wideLines = wideLinesSupported_ ? VK_TRUE : VK_FALSE;
        deviceFeatures2.features.fillModeNonSolid = fillModeNonSolidSupported_ ? VK_TRUE : VK_FALSE;
        deviceFeatures2.features.largePoints = largePointsSupported_ ? VK_TRUE : VK_FALSE;

        const char* deviceExtensions[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};

        VkDeviceCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
        createInfo.pNext = &deviceFeatures2;
        createInfo.queueCreateInfoCount = static_cast<uint32_t>(queueInfos.size());
        createInfo.pQueueCreateInfos = queueInfos.data();
        createInfo.enabledExtensionCount = 1;
        createInfo.ppEnabledExtensionNames = deviceExtensions;

        vkCheck(vkCreateDevice(physicalDevice_, &createInfo, nullptr, &device_), "vkCreateDevice");

        vkGetDeviceQueue(device_, graphicsFamily_, 0, &graphicsQueue_);
        vkGetDeviceQueue(device_, presentFamily_, 0, &presentQueue_);
    }

    VkSurfaceFormatKHR chooseSurfaceFormat() const {
        uint32_t count = 0;
        vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice_, surface_, &count, nullptr);
        std::vector<VkSurfaceFormatKHR> formats(count);
        vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice_, surface_, &count, formats.data());

        for (const auto& fmt : formats) {
            if (fmt.format == VK_FORMAT_B8G8R8A8_SRGB && fmt.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
                return fmt;
            }
        }
        return formats[0];
    }

    VkPresentModeKHR choosePresentMode() const {
        uint32_t count = 0;
        vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice_, surface_, &count, nullptr);
        std::vector<VkPresentModeKHR> modes(count);
        vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice_, surface_, &count, modes.data());

        for (VkPresentModeKHR mode : modes) {
            if (mode == VK_PRESENT_MODE_MAILBOX_KHR) {
                return mode;
            }
        }
        return VK_PRESENT_MODE_FIFO_KHR;
    }

    VkExtent2D chooseExtent(const VkSurfaceCapabilitiesKHR& caps) const {
        if (caps.currentExtent.width != std::numeric_limits<uint32_t>::max()) {
            return caps.currentExtent;
        }
        VkExtent2D extent{};
        extent.width = std::clamp(windowWidth_, caps.minImageExtent.width, caps.maxImageExtent.width);
        extent.height = std::clamp(windowHeight_, caps.minImageExtent.height, caps.maxImageExtent.height);
        return extent;
    }

    void createSwapchain() {
        VkSurfaceCapabilitiesKHR caps{};
        vkCheck(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice_, surface_, &caps),
                "vkGetPhysicalDeviceSurfaceCapabilitiesKHR");

        const VkSurfaceFormatKHR surfaceFormat = chooseSurfaceFormat();
        const VkPresentModeKHR presentMode = choosePresentMode();
        const VkExtent2D extent = chooseExtent(caps);

        uint32_t imageCount = caps.minImageCount + 1;
        if (caps.maxImageCount > 0 && imageCount > caps.maxImageCount) {
            imageCount = caps.maxImageCount;
        }

        VkSwapchainCreateInfoKHR createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
        createInfo.surface = surface_;
        createInfo.minImageCount = imageCount;
        createInfo.imageFormat = surfaceFormat.format;
        createInfo.imageColorSpace = surfaceFormat.colorSpace;
        createInfo.imageExtent = extent;
        createInfo.imageArrayLayers = 1;
        createInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;

        uint32_t queueFamilyIndices[] = {graphicsFamily_, presentFamily_};
        if (graphicsFamily_ != presentFamily_) {
            createInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
            createInfo.queueFamilyIndexCount = 2;
            createInfo.pQueueFamilyIndices = queueFamilyIndices;
        } else {
            createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        }

        createInfo.preTransform = caps.currentTransform;
        createInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        createInfo.presentMode = presentMode;
        createInfo.clipped = VK_TRUE;
        createInfo.oldSwapchain = VK_NULL_HANDLE;

        vkCheck(vkCreateSwapchainKHR(device_, &createInfo, nullptr, &swapchain_), "vkCreateSwapchainKHR");

        uint32_t actualCount = 0;
        vkGetSwapchainImagesKHR(device_, swapchain_, &actualCount, nullptr);
        swapchainImages_.resize(actualCount);
        vkGetSwapchainImagesKHR(device_, swapchain_, &actualCount, swapchainImages_.data());

        swapchainImageFormat_ = surfaceFormat.format;
        swapchainExtent_ = extent;

        swapchainImageViews_.resize(swapchainImages_.size());
        for (size_t i = 0; i < swapchainImages_.size(); ++i) {
            VkImageViewCreateInfo viewInfo{};
            viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
            viewInfo.image = swapchainImages_[i];
            viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
            viewInfo.format = swapchainImageFormat_;
            viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            viewInfo.subresourceRange.baseMipLevel = 0;
            viewInfo.subresourceRange.levelCount = 1;
            viewInfo.subresourceRange.baseArrayLayer = 0;
            viewInfo.subresourceRange.layerCount = 1;

            vkCheck(vkCreateImageView(device_, &viewInfo, nullptr, &swapchainImageViews_[i]), "vkCreateImageView");
        }
    }

    uint32_t findMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags properties) const {
        VkPhysicalDeviceMemoryProperties memProps{};
        vkGetPhysicalDeviceMemoryProperties(physicalDevice_, &memProps);
        for (uint32_t i = 0; i < memProps.memoryTypeCount; ++i) {
            if ((typeFilter & (1u << i)) &&
                (memProps.memoryTypes[i].propertyFlags & properties) == properties) {
                return i;
            }
        }
        throw std::runtime_error("Failed to find suitable Vulkan memory type");
    }

    VkFormat chooseDepthFormat() {
        VkFormatProperties d32Props{};
        vkGetPhysicalDeviceFormatProperties(physicalDevice_, VK_FORMAT_D32_SFLOAT, &d32Props);
        const VkFormatFeatureFlags requiredReadback =
            VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_FORMAT_FEATURE_TRANSFER_SRC_BIT;
        if ((d32Props.optimalTilingFeatures & requiredReadback) == requiredReadback) {
            depthReadbackSupported_ = true;
            return VK_FORMAT_D32_SFLOAT;
        }

        depthReadbackSupported_ = false;
        const std::array<VkFormat, 3> candidates = {
            VK_FORMAT_D32_SFLOAT,
            VK_FORMAT_D32_SFLOAT_S8_UINT,
            VK_FORMAT_D24_UNORM_S8_UINT,
        };
        for (VkFormat fmt : candidates) {
            VkFormatProperties props{};
            vkGetPhysicalDeviceFormatProperties(physicalDevice_, fmt, &props);
            if ((props.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) != 0) {
                return fmt;
            }
        }
        throw std::runtime_error("Failed to find supported depth format");
    }

    void createDepthResources() {
        depthFormat_ = chooseDepthFormat();

        VkImageCreateInfo imageInfo{};
        imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
        imageInfo.imageType = VK_IMAGE_TYPE_2D;
        imageInfo.format = depthFormat_;
        imageInfo.extent.width = swapchainExtent_.width;
        imageInfo.extent.height = swapchainExtent_.height;
        imageInfo.extent.depth = 1;
        imageInfo.mipLevels = 1;
        imageInfo.arrayLayers = 1;
        imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
        imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
        imageInfo.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
                          (depthReadbackSupported_ ? VK_IMAGE_USAGE_TRANSFER_SRC_BIT : 0);
        imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

        vkCheck(vkCreateImage(device_, &imageInfo, nullptr, &depthImage_), "vkCreateImage(depth)");

        VkMemoryRequirements memReqs{};
        vkGetImageMemoryRequirements(device_, depthImage_, &memReqs);

        VkMemoryAllocateInfo allocInfo{};
        allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        allocInfo.allocationSize = memReqs.size;
        allocInfo.memoryTypeIndex = findMemoryType(memReqs.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);

        vkCheck(vkAllocateMemory(device_, &allocInfo, nullptr, &depthImageMemory_), "vkAllocateMemory(depth)");
        vkCheck(vkBindImageMemory(device_, depthImage_, depthImageMemory_, 0), "vkBindImageMemory(depth)");

        VkImageViewCreateInfo viewInfo{};
        viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        viewInfo.image = depthImage_;
        viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        viewInfo.format = depthFormat_;
        viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
        viewInfo.subresourceRange.baseMipLevel = 0;
        viewInfo.subresourceRange.levelCount = 1;
        viewInfo.subresourceRange.baseArrayLayer = 0;
        viewInfo.subresourceRange.layerCount = 1;

        vkCheck(vkCreateImageView(device_, &viewInfo, nullptr, &depthImageView_), "vkCreateImageView(depth)");
    }

    void createDepthReadbackBuffers() {
        if (!depthReadbackSupported_) {
            return;
        }
        const VkDeviceSize size = sizeof(float);
        for (uint32_t i = 0; i < kMaxFramesInFlight; ++i) {
            VkBufferCreateInfo bufInfo{};
            bufInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
            bufInfo.size = size;
            bufInfo.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
            bufInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

            vkCheck(vkCreateBuffer(device_, &bufInfo, nullptr, &depthReadbackBuffers_[i]),
                    "vkCreateBuffer(depthReadback)");

            VkMemoryRequirements memReqs{};
            vkGetBufferMemoryRequirements(device_, depthReadbackBuffers_[i], &memReqs);

            VkMemoryAllocateInfo allocInfo{};
            allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
            allocInfo.allocationSize = memReqs.size;
            allocInfo.memoryTypeIndex = findMemoryType(
                memReqs.memoryTypeBits,
                VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

            vkCheck(vkAllocateMemory(device_, &allocInfo, nullptr, &depthReadbackMemories_[i]),
                    "vkAllocateMemory(depthReadback)");
            vkCheck(vkBindBufferMemory(device_, depthReadbackBuffers_[i], depthReadbackMemories_[i], 0),
                    "vkBindBufferMemory(depthReadback)");

            void* mapped = nullptr;
            vkCheck(vkMapMemory(device_, depthReadbackMemories_[i], 0, size, 0, &mapped),
                    "vkMapMemory(depthReadback)");
            depthReadbackMapped_[i] = static_cast<float*>(mapped);
            *depthReadbackMapped_[i] = 1.0f;
            depthReadbackSubmitted_[i] = false;
        }
    }

    VkShaderModule createShaderModule(const std::vector<char>& code) const {
        VkShaderModuleCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        createInfo.codeSize = code.size();
        createInfo.pCode = reinterpret_cast<const uint32_t*>(code.data());

        VkShaderModule module = VK_NULL_HANDLE;
        vkCheck(vkCreateShaderModule(device_, &createInfo, nullptr, &module), "vkCreateShaderModule");
        return module;
    }

    void createPipelines() {
        const auto vertCode = readShaderFile("hello-occlusion.vert.spv");
        const auto fragCode = readShaderFile("hello-occlusion.frag.spv");

        VkShaderModule vertModule = createShaderModule(vertCode);
        VkShaderModule fragModule = createShaderModule(fragCode);

        VkPipelineShaderStageCreateInfo vertStage{};
        vertStage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        vertStage.stage = VK_SHADER_STAGE_VERTEX_BIT;
        vertStage.module = vertModule;
        vertStage.pName = "main";

        VkPipelineShaderStageCreateInfo fragStage{};
        fragStage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        fragStage.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
        fragStage.module = fragModule;
        fragStage.pName = "main";

        VkPipelineShaderStageCreateInfo shaderStages[] = {vertStage, fragStage};

        VkVertexInputBindingDescription bindingDesc{};
        bindingDesc.binding = 0;
        bindingDesc.stride = sizeof(Vertex);
        bindingDesc.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

        std::array<VkVertexInputAttributeDescription, 2> attrDescs{};
        attrDescs[0].location = 0;
        attrDescs[0].binding = 0;
        attrDescs[0].format = VK_FORMAT_R32G32B32_SFLOAT;
        attrDescs[0].offset = static_cast<uint32_t>(offsetof(Vertex, pos));

        attrDescs[1].location = 1;
        attrDescs[1].binding = 0;
        attrDescs[1].format = VK_FORMAT_R32G32B32A32_SFLOAT;
        attrDescs[1].offset = static_cast<uint32_t>(offsetof(Vertex, color));

        VkPipelineVertexInputStateCreateInfo vertexInput{};
        vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
        vertexInput.vertexBindingDescriptionCount = 1;
        vertexInput.pVertexBindingDescriptions = &bindingDesc;
        vertexInput.vertexAttributeDescriptionCount = static_cast<uint32_t>(attrDescs.size());
        vertexInput.pVertexAttributeDescriptions = attrDescs.data();

        VkPipelineViewportStateCreateInfo viewportState{};
        viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
        viewportState.viewportCount = 1;
        viewportState.scissorCount = 1;

        VkPipelineMultisampleStateCreateInfo multisampling{};
        multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
        multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

        std::array<VkDynamicState, 2> dynamicStates = {
            VK_DYNAMIC_STATE_VIEWPORT,
            VK_DYNAMIC_STATE_SCISSOR,
        };
        VkPipelineDynamicStateCreateInfo dynamicState{};
        dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
        dynamicState.dynamicStateCount = static_cast<uint32_t>(dynamicStates.size());
        dynamicState.pDynamicStates = dynamicStates.data();

        VkPushConstantRange pushRange{};
        pushRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
        pushRange.offset = 0;
        pushRange.size = sizeof(PushConstants);

        VkPipelineLayoutCreateInfo layoutInfo{};
        layoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        layoutInfo.pushConstantRangeCount = 1;
        layoutInfo.pPushConstantRanges = &pushRange;

        vkCheck(vkCreatePipelineLayout(device_, &layoutInfo, nullptr, &pipelineLayout_), "vkCreatePipelineLayout");

        VkPipelineRenderingCreateInfo renderingInfo{};
        renderingInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
        renderingInfo.colorAttachmentCount = 1;
        renderingInfo.pColorAttachmentFormats = &swapchainImageFormat_;
        renderingInfo.depthAttachmentFormat = depthFormat_;

        // Pipeline 1: NURBS wireframe letters 'C' and 'V' (pure LINE_LIST, opaque, writes depth)
        {
            VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
            inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
            inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_LINE_LIST;
            inputAssembly.primitiveRestartEnable = VK_FALSE;

            VkPipelineRasterizationStateCreateInfo rasterizer{};
            rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
            rasterizer.polygonMode = fillModeNonSolidSupported_ ? VK_POLYGON_MODE_LINE : VK_POLYGON_MODE_FILL;
            rasterizer.cullMode = VK_CULL_MODE_NONE;
            rasterizer.frontFace = VK_FRONT_FACE_CLOCKWISE;
            rasterizer.lineWidth = wideLinesSupported_ ? 2.5f : 1.0f;

            VkPipelineDepthStencilStateCreateInfo depthStencil{};
            depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
            depthStencil.depthTestEnable = VK_TRUE;
            depthStencil.depthWriteEnable = VK_TRUE;
            depthStencil.depthCompareOp = VK_COMPARE_OP_LESS;

            VkPipelineColorBlendAttachmentState colorBlendAttachment{};
            colorBlendAttachment.colorWriteMask =
                VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
            colorBlendAttachment.blendEnable = VK_FALSE;

            VkPipelineColorBlendStateCreateInfo colorBlending{};
            colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
            colorBlending.attachmentCount = 1;
            colorBlending.pAttachments = &colorBlendAttachment;

            VkGraphicsPipelineCreateInfo pipelineInfo{};
            pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
            pipelineInfo.pNext = &renderingInfo;
            pipelineInfo.stageCount = 2;
            pipelineInfo.pStages = shaderStages;
            pipelineInfo.pVertexInputState = &vertexInput;
            pipelineInfo.pInputAssemblyState = &inputAssembly;
            pipelineInfo.pViewportState = &viewportState;
            pipelineInfo.pRasterizationState = &rasterizer;
            pipelineInfo.pMultisampleState = &multisampling;
            pipelineInfo.pDepthStencilState = &depthStencil;
            pipelineInfo.pColorBlendState = &colorBlending;
            pipelineInfo.pDynamicState = &dynamicState;
            pipelineInfo.layout = pipelineLayout_;
            pipelineInfo.renderPass = VK_NULL_HANDLE;

            vkCheck(vkCreateGraphicsPipelines(device_, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &wireframePipeline_),
                    "vkCreateGraphicsPipelines(wireframe)");
        }

        // Pipeline 2: Thin translucent lines for NURBS control polygon overlay
        {
            VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
            inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
            inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_LINE_LIST;
            inputAssembly.primitiveRestartEnable = VK_FALSE;

            VkPipelineRasterizationStateCreateInfo rasterizer{};
            rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
            rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
            rasterizer.cullMode = VK_CULL_MODE_NONE;
            rasterizer.frontFace = VK_FRONT_FACE_CLOCKWISE;
            rasterizer.lineWidth = 1.0f;

            VkPipelineDepthStencilStateCreateInfo depthStencil{};
            depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
            depthStencil.depthTestEnable = VK_TRUE;
            depthStencil.depthWriteEnable = VK_FALSE;
            depthStencil.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;

            VkPipelineColorBlendAttachmentState colorBlendAttachment{};
            colorBlendAttachment.colorWriteMask =
                VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
            colorBlendAttachment.blendEnable = VK_TRUE;
            colorBlendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
            colorBlendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            colorBlendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
            colorBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            colorBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
            colorBlendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;

            VkPipelineColorBlendStateCreateInfo colorBlending{};
            colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
            colorBlending.attachmentCount = 1;
            colorBlending.pAttachments = &colorBlendAttachment;

            VkGraphicsPipelineCreateInfo pipelineInfo{};
            pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
            pipelineInfo.pNext = &renderingInfo;
            pipelineInfo.stageCount = 2;
            pipelineInfo.pStages = shaderStages;
            pipelineInfo.pVertexInputState = &vertexInput;
            pipelineInfo.pInputAssemblyState = &inputAssembly;
            pipelineInfo.pViewportState = &viewportState;
            pipelineInfo.pRasterizationState = &rasterizer;
            pipelineInfo.pMultisampleState = &multisampling;
            pipelineInfo.pDepthStencilState = &depthStencil;
            pipelineInfo.pColorBlendState = &colorBlending;
            pipelineInfo.pDynamicState = &dynamicState;
            pipelineInfo.layout = pipelineLayout_;
            pipelineInfo.renderPass = VK_NULL_HANDLE;

            vkCheck(vkCreateGraphicsPipelines(device_, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &controlPolygonPipeline_),
                    "vkCreateGraphicsPipelines(controlPolygon)");
        }

        // Pipeline 3: Point markers for adaptive spline vertices & control points
        {
            VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
            inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
            inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_POINT_LIST;
            inputAssembly.primitiveRestartEnable = VK_FALSE;

            VkPipelineRasterizationStateCreateInfo rasterizer{};
            rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
            rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
            rasterizer.cullMode = VK_CULL_MODE_NONE;
            rasterizer.frontFace = VK_FRONT_FACE_CLOCKWISE;
            rasterizer.lineWidth = 1.0f;

            VkPipelineDepthStencilStateCreateInfo depthStencil{};
            depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
            depthStencil.depthTestEnable = VK_TRUE;
            depthStencil.depthWriteEnable = VK_TRUE;
            depthStencil.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;

            VkPipelineColorBlendAttachmentState colorBlendAttachment{};
            colorBlendAttachment.colorWriteMask =
                VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
            colorBlendAttachment.blendEnable = VK_FALSE;

            VkPipelineColorBlendStateCreateInfo colorBlending{};
            colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
            colorBlending.attachmentCount = 1;
            colorBlending.pAttachments = &colorBlendAttachment;

            VkGraphicsPipelineCreateInfo pipelineInfo{};
            pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
            pipelineInfo.pNext = &renderingInfo;
            pipelineInfo.stageCount = 2;
            pipelineInfo.pStages = shaderStages;
            pipelineInfo.pVertexInputState = &vertexInput;
            pipelineInfo.pInputAssemblyState = &inputAssembly;
            pipelineInfo.pViewportState = &viewportState;
            pipelineInfo.pRasterizationState = &rasterizer;
            pipelineInfo.pMultisampleState = &multisampling;
            pipelineInfo.pDepthStencilState = &depthStencil;
            pipelineInfo.pColorBlendState = &colorBlending;
            pipelineInfo.pDynamicState = &dynamicState;
            pipelineInfo.layout = pipelineLayout_;
            pipelineInfo.renderPass = VK_NULL_HANDLE;

            vkCheck(vkCreateGraphicsPipelines(device_, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &pointPipeline_),
                    "vkCreateGraphicsPipelines(points)");
        }

        // Pipeline 4: 95% opaque triangle (alpha = 0.95, in front of letters, alpha blended)
        {
            VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
            inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
            inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
            inputAssembly.primitiveRestartEnable = VK_FALSE;

            VkPipelineRasterizationStateCreateInfo rasterizer{};
            rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
            rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
            rasterizer.cullMode = VK_CULL_MODE_NONE;
            rasterizer.frontFace = VK_FRONT_FACE_CLOCKWISE;
            rasterizer.lineWidth = 1.0f;

            VkPipelineDepthStencilStateCreateInfo depthStencil{};
            depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
            depthStencil.depthTestEnable = VK_TRUE;
            depthStencil.depthWriteEnable = VK_TRUE; // Writes triangle depth into GPU Z-buffer!
            depthStencil.depthCompareOp = VK_COMPARE_OP_LESS;

            VkPipelineColorBlendAttachmentState colorBlendAttachment{};
            colorBlendAttachment.colorWriteMask =
                VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
            colorBlendAttachment.blendEnable = VK_TRUE;
            colorBlendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
            colorBlendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            colorBlendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
            colorBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            colorBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
            colorBlendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;

            VkPipelineColorBlendStateCreateInfo colorBlending{};
            colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
            colorBlending.attachmentCount = 1;
            colorBlending.pAttachments = &colorBlendAttachment;

            VkGraphicsPipelineCreateInfo pipelineInfo{};
            pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
            pipelineInfo.pNext = &renderingInfo;
            pipelineInfo.stageCount = 2;
            pipelineInfo.pStages = shaderStages;
            pipelineInfo.pVertexInputState = &vertexInput;
            pipelineInfo.pInputAssemblyState = &inputAssembly;
            pipelineInfo.pViewportState = &viewportState;
            pipelineInfo.pRasterizationState = &rasterizer;
            pipelineInfo.pMultisampleState = &multisampling;
            pipelineInfo.pDepthStencilState = &depthStencil;
            pipelineInfo.pColorBlendState = &colorBlending;
            pipelineInfo.pDynamicState = &dynamicState;
            pipelineInfo.layout = pipelineLayout_;
            pipelineInfo.renderPass = VK_NULL_HANDLE;

            vkCheck(vkCreateGraphicsPipelines(device_, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &trianglePipeline_),
                    "vkCreateGraphicsPipelines(triangle)");
        }

        // Pipeline 5: Translucent 2D HUD backdrop quads (NDC space, no depth test)
        {
            VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
            inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
            inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
            inputAssembly.primitiveRestartEnable = VK_FALSE;

            VkPipelineRasterizationStateCreateInfo rasterizer{};
            rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
            rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
            rasterizer.cullMode = VK_CULL_MODE_NONE;
            rasterizer.frontFace = VK_FRONT_FACE_CLOCKWISE;
            rasterizer.lineWidth = 1.0f;

            VkPipelineDepthStencilStateCreateInfo depthStencil{};
            depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
            depthStencil.depthTestEnable = VK_FALSE;
            depthStencil.depthWriteEnable = VK_FALSE;
            depthStencil.depthCompareOp = VK_COMPARE_OP_ALWAYS;

            VkPipelineColorBlendAttachmentState colorBlendAttachment{};
            colorBlendAttachment.colorWriteMask =
                VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
            colorBlendAttachment.blendEnable = VK_TRUE;
            colorBlendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
            colorBlendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            colorBlendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
            colorBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            colorBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
            colorBlendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;

            VkPipelineColorBlendStateCreateInfo colorBlending{};
            colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
            colorBlending.attachmentCount = 1;
            colorBlending.pAttachments = &colorBlendAttachment;

            VkGraphicsPipelineCreateInfo pipelineInfo{};
            pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
            pipelineInfo.pNext = &renderingInfo;
            pipelineInfo.stageCount = 2;
            pipelineInfo.pStages = shaderStages;
            pipelineInfo.pVertexInputState = &vertexInput;
            pipelineInfo.pInputAssemblyState = &inputAssembly;
            pipelineInfo.pViewportState = &viewportState;
            pipelineInfo.pRasterizationState = &rasterizer;
            pipelineInfo.pMultisampleState = &multisampling;
            pipelineInfo.pDepthStencilState = &depthStencil;
            pipelineInfo.pColorBlendState = &colorBlending;
            pipelineInfo.pDynamicState = &dynamicState;
            pipelineInfo.layout = pipelineLayout_;
            pipelineInfo.renderPass = VK_NULL_HANDLE;

            vkCheck(vkCreateGraphicsPipelines(device_, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &hudQuadPipeline_),
                    "vkCreateGraphicsPipelines(hudQuad)");
        }

        // Pipeline 6: Crisp 2D HUD vector text & vertex A label (NDC space, no depth test)
        {
            VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
            inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
            inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_LINE_LIST;
            inputAssembly.primitiveRestartEnable = VK_FALSE;

            VkPipelineRasterizationStateCreateInfo rasterizer{};
            rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
            rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
            rasterizer.cullMode = VK_CULL_MODE_NONE;
            rasterizer.frontFace = VK_FRONT_FACE_CLOCKWISE;
            rasterizer.lineWidth = wideLinesSupported_ ? 2.0f : 1.0f;

            VkPipelineDepthStencilStateCreateInfo depthStencil{};
            depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
            depthStencil.depthTestEnable = VK_FALSE;
            depthStencil.depthWriteEnable = VK_FALSE;
            depthStencil.depthCompareOp = VK_COMPARE_OP_ALWAYS;

            VkPipelineColorBlendAttachmentState colorBlendAttachment{};
            colorBlendAttachment.colorWriteMask =
                VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
            colorBlendAttachment.blendEnable = VK_FALSE;

            VkPipelineColorBlendStateCreateInfo colorBlending{};
            colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
            colorBlending.attachmentCount = 1;
            colorBlending.pAttachments = &colorBlendAttachment;

            VkGraphicsPipelineCreateInfo pipelineInfo{};
            pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
            pipelineInfo.pNext = &renderingInfo;
            pipelineInfo.stageCount = 2;
            pipelineInfo.pStages = shaderStages;
            pipelineInfo.pVertexInputState = &vertexInput;
            pipelineInfo.pInputAssemblyState = &inputAssembly;
            pipelineInfo.pViewportState = &viewportState;
            pipelineInfo.pRasterizationState = &rasterizer;
            pipelineInfo.pMultisampleState = &multisampling;
            pipelineInfo.pDepthStencilState = &depthStencil;
            pipelineInfo.pColorBlendState = &colorBlending;
            pipelineInfo.pDynamicState = &dynamicState;
            pipelineInfo.layout = pipelineLayout_;
            pipelineInfo.renderPass = VK_NULL_HANDLE;

            vkCheck(vkCreateGraphicsPipelines(device_, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &hudLinePipeline_),
                    "vkCreateGraphicsPipelines(hudLine)");
        }

        vkDestroyShaderModule(device_, fragModule, nullptr);
        vkDestroyShaderModule(device_, vertModule, nullptr);
    }

    void createDynamicVertexBuffers() {
        const VkDeviceSize bufferSize = sizeof(Vertex) * kMaxDynamicVertices;

        for (uint32_t i = 0; i < kMaxFramesInFlight; ++i) {
            VkBufferCreateInfo bufferInfo{};
            bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
            bufferInfo.size = bufferSize;
            bufferInfo.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
            bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

            vkCheck(vkCreateBuffer(device_, &bufferInfo, nullptr, &dynamicVertexBuffers_[i]),
                    "vkCreateBuffer(dynamic)");

            VkMemoryRequirements memReqs{};
            vkGetBufferMemoryRequirements(device_, dynamicVertexBuffers_[i], &memReqs);

            VkMemoryAllocateInfo allocInfo{};
            allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
            allocInfo.allocationSize = memReqs.size;
            allocInfo.memoryTypeIndex = findMemoryType(
                memReqs.memoryTypeBits,
                VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

            vkCheck(vkAllocateMemory(device_, &allocInfo, nullptr, &dynamicVertexMemories_[i]),
                    "vkAllocateMemory(dynamic)");
            vkCheck(vkBindBufferMemory(device_, dynamicVertexBuffers_[i], dynamicVertexMemories_[i], 0),
                    "vkBindBufferMemory(dynamic)");

            void* mapped = nullptr;
            vkCheck(vkMapMemory(device_, dynamicVertexMemories_[i], 0, bufferSize, 0, &mapped),
                    "vkMapMemory(dynamic)");
            dynamicVertexMapped_[i] = static_cast<Vertex*>(mapped);
        }
    }

    void markGeometryDirty() {
        ++geometryVersion_;
    }

    const char* occlusionLabelShort(OcclusionRelation rel) const {
        switch (rel) {
            case OcclusionRelation::Outside:  return "FORA DO TRIANGULO";
            case OcclusionRelation::InFront:  return "NA FRENTE DO TRIANGULO";
            case OcclusionRelation::Behind:   return "ATRAS DO TRIANGULO (OCLUIDO)";
            case OcclusionRelation::Coplanar: return "NO PLANO DO TRIANGULO";
        }
        return "FORA DO TRIANGULO";
    }

    std::array<float, 4> occlusionColor(OcclusionRelation rel) const {
        switch (rel) {
            case OcclusionRelation::Outside:  return {0.40f, 0.85f, 1.00f, 1.0f};
            case OcclusionRelation::InFront:  return {0.22f, 1.00f, 0.45f, 1.0f};
            case OcclusionRelation::Behind:   return {1.00f, 0.35f, 0.25f, 1.0f};
            case OcclusionRelation::Coplanar: return {1.00f, 0.92f, 0.25f, 1.0f};
        }
        return {0.40f, 0.85f, 1.00f, 1.0f};
    }

    void reportOcclusionStatus(const char* actionLabel) {
        const float w = static_cast<float>(std::max(swapchainExtent_.width, 1u));
        const float h = static_cast<float>(std::max(swapchainExtent_.height, 1u));
        const Mat4 mvp = computeMvpMatrix(w, h);
        lastOcclusion_ = zBufferOcclusionOfA(
            vertexA_, triangleVertices_, mvp, w, h, lastGpuDepthAtA_, hasGpuDepthSample_);
        lastInteractionLabel_ = actionLabel;

        const float yawDeg = yaw_ * (180.0f / kPi);
        const float pitchDeg = pitch_ * (180.0f / kPi);

        std::cout << std::fixed << std::setprecision(4)
                  << "[V2 Z-BUFFER | " << actionLabel << "] Vertice A esta "
                  << occlusionLabelShort(lastOcclusion_.relation)
                  << " | z_NDC(A)=" << lastOcclusion_.ndcDepthA
                  << " | z_ZBuf(tri)=" << lastOcclusion_.zBufTrianglePlane;
        if (hasGpuDepthSample_) {
            std::cout << " | z_GPU(px)=" << lastGpuDepthAtA_;
        }
        std::cout << std::setprecision(2)
                  << " | zoom=" << zoom_ << "x"
                  << " | yaw=" << yawDeg << " deg"
                  << " | pitch=" << pitchDeg << " deg\n" << std::flush;
    }

    void updateWindowTitle() {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(2);
        oss << "Vulkan 1.4 - V2 Com Z-Buffer | A: "
            << occlusionLabelShort(lastOcclusion_.relation)
            << " | Zoom: " << zoom_ << "x";

        const std::string title = oss.str();
        if (title != lastWindowTitle_) {
            lastWindowTitle_ = title;
            XStoreName(display_, window_, title.c_str());
        }
    }

    void updateAdaptiveGeometryIfNeeded(uint32_t frameIndex, const Mat4& mvp, float width, float height) {
        if (uploadedVersions_[frameIndex] == geometryVersion_) {
            return;
        }

        if (cachedCpuVersion_ != geometryVersion_) {
            lastOcclusion_ = zBufferOcclusionOfA(
                vertexA_, triangleVertices_, mvp, width, height, lastGpuDepthAtA_, hasGpuDepthSample_);

            std::vector<Vertex> curveLines;
            std::vector<Vertex> controlLines;
            std::vector<Vertex> pointMarkers;
            std::vector<Vertex> hudQuads;
            std::vector<Vertex> hudLines;
            curveLines.reserve(4096);

            const uint32_t maxCurveVertices = kMaxDynamicVertices - 16384;
            std::vector<Vertex>* markerSink = showSampleMarkers_ ? &pointMarkers : nullptr;

            lastSegmentsC_ = tessellateNurbsCurves(
                nurbsLetterC_, adaptiveMode_, mvp, width, height, pixelTolerance_,
                maxCurveVertices / 2, curveLines, markerSink);

            lastSegmentsV_ = tessellateNurbsCurves(
                nurbsLetterV_, adaptiveMode_, mvp, width, height, pixelTolerance_,
                maxCurveVertices, curveLines, markerSink);

            if (showControlPolygon_) {
                appendControlPolygon(nurbsLetterC_, controlLines, pointMarkers);
                appendControlPolygon(nurbsLetterV_, controlLines, pointMarkers);
            }

            const std::array<float, 4> aColor = occlusionColor(lastOcclusion_.relation);
            pointMarkers.push_back(makeVertex(vertexA_, aColor));

            const std::string modeLine = "V2: COM Z-BUFFER (GPU D32 SFLOAT)";
            const std::string statusLine = std::string("VERTICE A: ") + occlusionLabelShort(lastOcclusion_.relation);

            std::ostringstream detailOss;
            detailOss << std::fixed << std::setprecision(4)
                      << "ACAO: " << lastInteractionLabel_
                      << " | ZA: " << lastOcclusion_.ndcDepthA
                      << " | ZTRI: " << lastOcclusion_.zBufTrianglePlane;
            if (hasGpuDepthSample_) {
                detailOss << " | ZGPU: " << lastGpuDepthAtA_;
            }
            detailOss << " | ZOOM: " << std::setprecision(2) << zoom_ << "X";
            const std::string detailLine = detailOss.str();

            const float padX = 14.0f;
            const float padY = 10.0f;
            const float modeW = 7.0f, modeH = 11.0f;
            const float titleW = 10.0f, titleH = 16.0f;
            const float subW = 6.5f, subH = 11.0f;
            const float maxCharsW = std::max({
                static_cast<float>(modeLine.size()) * modeW * 1.42f,
                static_cast<float>(statusLine.size()) * titleW * 1.42f,
                static_cast<float>(detailLine.size()) * subW * 1.42f,
            });
            const float boxW = std::min(width - 20.0f, maxCharsW + padX * 2.0f);
            const float boxH = padY * 2.0f + modeH + 8.0f + titleH + 8.0f + subH;

            appendHudQuad(10.0f, 10.0f, 10.0f + boxW, 10.0f + boxH,
                          width, height, {0.03f, 0.04f, 0.08f, 0.82f}, hudQuads);
            appendHudText(modeLine, 10.0f + padX, 10.0f + padY,
                          modeW, modeH, width, height, {0.35f, 0.85f, 1.00f, 1.0f}, hudLines);
            appendHudText(statusLine, 10.0f + padX, 10.0f + padY + modeH + 8.0f,
                          titleW, titleH, width, height, aColor, hudLines);
            appendHudText(detailLine, 10.0f + padX, 10.0f + padY + modeH + 8.0f + titleH + 8.0f,
                          subW, subH, width, height, {0.82f, 0.90f, 0.98f, 1.0f}, hudLines);

            const ScreenPoint sA = projectToScreen(vertexA_, mvp, width, height);
            if (sA.valid && sA.x >= -20.0f && sA.x <= width + 20.0f &&
                sA.y >= -20.0f && sA.y <= height + 20.0f) {
                const float rPx = 7.0f;
                const auto pushScreenSeg = [&](float x0, float y0, float x1, float y1) {
                    const Vec3 n0{(x0 / width) * 2.0f - 1.0f, (y0 / height) * 2.0f - 1.0f, 0.0f};
                    const Vec3 n1{(x1 / width) * 2.0f - 1.0f, (y1 / height) * 2.0f - 1.0f, 0.0f};
                    hudLines.push_back(makeVertex(n0, aColor));
                    hudLines.push_back(makeVertex(n1, aColor));
                };
                pushScreenSeg(sA.x, sA.y - rPx, sA.x + rPx, sA.y);
                pushScreenSeg(sA.x + rPx, sA.y, sA.x, sA.y + rPx);
                pushScreenSeg(sA.x, sA.y + rPx, sA.x - rPx, sA.y);
                pushScreenSeg(sA.x - rPx, sA.y, sA.x, sA.y - rPx);
                appendHudText("A", sA.x + 11.0f, sA.y - 16.0f, 9.0f, 14.0f, width, height, aColor, hudLines);
            }

            cpuAllVertices_.clear();
            cpuAllVertices_.reserve(
                curveLines.size() + controlLines.size() + pointMarkers.size() +
                triangleVertices_.size() + hudQuads.size() + hudLines.size());

            curveLineOffset_ = 0;
            curveLineCount_ = static_cast<uint32_t>(curveLines.size());
            cpuAllVertices_.insert(cpuAllVertices_.end(), curveLines.begin(), curveLines.end());

            controlLineOffset_ = static_cast<uint32_t>(cpuAllVertices_.size());
            controlLineCount_ = static_cast<uint32_t>(controlLines.size());
            cpuAllVertices_.insert(cpuAllVertices_.end(), controlLines.begin(), controlLines.end());

            pointOffset_ = static_cast<uint32_t>(cpuAllVertices_.size());
            const size_t reservedTail = triangleVertices_.size() + hudQuads.size() + hudLines.size();
            const size_t remainingForPoints =
                (cpuAllVertices_.size() + reservedTail < kMaxDynamicVertices)
                    ? (kMaxDynamicVertices - cpuAllVertices_.size() - reservedTail)
                    : 0;
            const size_t clampedPoints = std::min(pointMarkers.size(), remainingForPoints);
            pointCount_ = static_cast<uint32_t>(clampedPoints);
            cpuAllVertices_.insert(
                cpuAllVertices_.end(),
                pointMarkers.begin(),
                pointMarkers.begin() + static_cast<std::ptrdiff_t>(clampedPoints));

            triangleVertexOffset_ = static_cast<uint32_t>(cpuAllVertices_.size());
            triangleVertexCount_ = static_cast<uint32_t>(triangleVertices_.size());
            cpuAllVertices_.insert(
                cpuAllVertices_.end(), triangleVertices_.begin(), triangleVertices_.end());

            hudQuadOffset_ = static_cast<uint32_t>(cpuAllVertices_.size());
            hudQuadCount_ = static_cast<uint32_t>(hudQuads.size());
            cpuAllVertices_.insert(cpuAllVertices_.end(), hudQuads.begin(), hudQuads.end());

            hudLineOffset_ = static_cast<uint32_t>(cpuAllVertices_.size());
            hudLineCount_ = static_cast<uint32_t>(hudLines.size());
            cpuAllVertices_.insert(cpuAllVertices_.end(), hudLines.begin(), hudLines.end());

            cachedCpuVersion_ = geometryVersion_;
            updateWindowTitle();
        }

        if (!cpuAllVertices_.empty()) {
            std::memcpy(
                dynamicVertexMapped_[frameIndex],
                cpuAllVertices_.data(),
                sizeof(Vertex) * cpuAllVertices_.size());
        }
        uploadedVersions_[frameIndex] = geometryVersion_;
    }

    void createCommandPoolAndBuffers() {
        VkCommandPoolCreateInfo poolInfo{};
        poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        poolInfo.queueFamilyIndex = graphicsFamily_;

        vkCheck(vkCreateCommandPool(device_, &poolInfo, nullptr, &commandPool_), "vkCreateCommandPool");

        commandBuffers_.resize(kMaxFramesInFlight);
        VkCommandBufferAllocateInfo allocInfo{};
        allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        allocInfo.commandPool = commandPool_;
        allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocInfo.commandBufferCount = kMaxFramesInFlight;

        vkCheck(vkAllocateCommandBuffers(device_, &allocInfo, commandBuffers_.data()), "vkAllocateCommandBuffers");
    }

    void createSyncObjects() {
        imageAvailableSemaphores_.resize(kMaxFramesInFlight);
        inFlightFences_.resize(kMaxFramesInFlight);

        VkSemaphoreCreateInfo semInfo{};
        semInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

        VkFenceCreateInfo fenceInfo{};
        fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

        for (uint32_t i = 0; i < kMaxFramesInFlight; ++i) {
            vkCheck(vkCreateSemaphore(device_, &semInfo, nullptr, &imageAvailableSemaphores_[i]), "vkCreateSemaphore");
            vkCheck(vkCreateFence(device_, &fenceInfo, nullptr, &inFlightFences_[i]), "vkCreateFence");
        }

        createRenderFinishedSemaphores();
    }

    void createRenderFinishedSemaphores() {
        VkSemaphoreCreateInfo semInfo{};
        semInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

        renderFinishedSemaphores_.resize(swapchainImages_.size());
        for (size_t i = 0; i < swapchainImages_.size(); ++i) {
            vkCheck(vkCreateSemaphore(device_, &semInfo, nullptr, &renderFinishedSemaphores_[i]),
                    "vkCreateSemaphore(renderFinished)");
        }
    }

    void cleanupSwapchainAndDepth() {
        if (depthImageView_ != VK_NULL_HANDLE) {
            vkDestroyImageView(device_, depthImageView_, nullptr);
            depthImageView_ = VK_NULL_HANDLE;
        }
        if (depthImage_ != VK_NULL_HANDLE) {
            vkDestroyImage(device_, depthImage_, nullptr);
            depthImage_ = VK_NULL_HANDLE;
        }
        if (depthImageMemory_ != VK_NULL_HANDLE) {
            vkFreeMemory(device_, depthImageMemory_, nullptr);
            depthImageMemory_ = VK_NULL_HANDLE;
        }

        for (VkImageView view : swapchainImageViews_) {
            vkDestroyImageView(device_, view, nullptr);
        }
        swapchainImageViews_.clear();

        if (swapchain_ != VK_NULL_HANDLE) {
            vkDestroySwapchainKHR(device_, swapchain_, nullptr);
            swapchain_ = VK_NULL_HANDLE;
        }
    }

    void recreateSwapchain() {
        if (windowWidth_ == 0 || windowHeight_ == 0) {
            return;
        }

        vkDeviceWaitIdle(device_);

        for (VkSemaphore sem : renderFinishedSemaphores_) {
            vkDestroySemaphore(device_, sem, nullptr);
        }
        renderFinishedSemaphores_.clear();

        cleanupSwapchainAndDepth();
        createSwapchain();
        createDepthResources();
        createRenderFinishedSemaphores();
        depthReadbackSubmitted_ = {false, false};
        markGeometryDirty();
    }

    Vec3 computeCameraEye() const {
        const float cosP = std::cos(pitch_);
        const float sinP = std::sin(pitch_);
        const float cosY = std::cos(yaw_);
        const float sinY = std::sin(yaw_);

        const Vec3 camOffset{
            kCameraDistance * cosP * sinY,
            kCameraDistance * sinP,
            kCameraDistance * cosP * cosY,
        };
        return target_ + camOffset;
    }

    Mat4 computeMvpMatrix(float width, float height) const {
        const Vec3 eye = computeCameraEye();
        const Mat4 view = Mat4::lookAt(eye, target_, {0.0f, 1.0f, 0.0f});
        const Mat4 proj = Mat4::perspectiveVulkan(
            kBaseFovYRad, width / std::max(height, 1.0f), 0.05f, 50.0f, zoom_);
        return Mat4::multiply(proj, view);
    }

    void panCamera(int dx, int dy) {
        const float cosP = std::cos(pitch_);
        const float sinP = std::sin(pitch_);
        const float cosY = std::cos(yaw_);
        const float sinY = std::sin(yaw_);

        const Vec3 forward = normalize(Vec3{-cosP * sinY, -sinP, -cosP * cosY});
        const Vec3 right = normalize(cross(forward, {0.0f, 1.0f, 0.0f}));
        const Vec3 up = cross(right, forward);

        const float worldPerPixel =
            (2.0f * kCameraDistance * std::tan(kBaseFovYRad * 0.5f)) /
            (std::max(static_cast<float>(windowHeight_), 1.0f) * zoom_);
        target_ = target_ - right * (static_cast<float>(dx) * worldPerPixel)
                          + up * (static_cast<float>(dy) * worldPerPixel);
    }

    void recordCommandBuffer(VkCommandBuffer cmd, uint32_t imageIndex, uint32_t frameIndex, const Mat4& mvp) {
        VkCommandBufferBeginInfo beginInfo{};
        beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        vkCheck(vkBeginCommandBuffer(cmd, &beginInfo), "vkBeginCommandBuffer");

        // Synchronization2: transition swapchain color image & depth image for dynamic rendering
        VkImageMemoryBarrier2 barriers[2]{};

        barriers[0].sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
        barriers[0].srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        barriers[0].srcAccessMask = 0;
        barriers[0].dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        barriers[0].dstAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
        barriers[0].oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        barriers[0].newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        barriers[0].srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barriers[0].dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barriers[0].image = swapchainImages_[imageIndex];
        barriers[0].subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        barriers[0].subresourceRange.levelCount = 1;
        barriers[0].subresourceRange.layerCount = 1;

        barriers[1].sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
        barriers[1].srcStageMask =
            VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT |
            VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT |
            VK_PIPELINE_STAGE_2_COPY_BIT;
        barriers[1].srcAccessMask = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        barriers[1].dstStageMask = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
        barriers[1].dstAccessMask =
            VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        barriers[1].oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        barriers[1].newLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
        barriers[1].srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barriers[1].dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barriers[1].image = depthImage_;
        barriers[1].subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
        barriers[1].subresourceRange.levelCount = 1;
        barriers[1].subresourceRange.layerCount = 1;

        VkDependencyInfo depInfo{};
        depInfo.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
        depInfo.imageMemoryBarrierCount = 2;
        depInfo.pImageMemoryBarriers = barriers;
        vkCmdPipelineBarrier2(cmd, &depInfo);

        // Dynamic rendering attachments (Vulkan 1.3/1.4 core — no VkRenderPass / VkFramebuffer)
        VkRenderingAttachmentInfo colorAttachment{};
        colorAttachment.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        colorAttachment.imageView = swapchainImageViews_[imageIndex];
        colorAttachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        colorAttachment.clearValue.color = {{0.07f, 0.08f, 0.12f, 1.0f}};

        VkRenderingAttachmentInfo depthAttachment{};
        depthAttachment.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        depthAttachment.imageView = depthImageView_;
        depthAttachment.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
        depthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        depthAttachment.storeOp = depthReadbackSupported_ ? VK_ATTACHMENT_STORE_OP_STORE : VK_ATTACHMENT_STORE_OP_DONT_CARE;
        depthAttachment.clearValue.depthStencil = {1.0f, 0};

        VkRenderingInfo renderingInfo{};
        renderingInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
        renderingInfo.renderArea.offset = {0, 0};
        renderingInfo.renderArea.extent = swapchainExtent_;
        renderingInfo.layerCount = 1;
        renderingInfo.colorAttachmentCount = 1;
        renderingInfo.pColorAttachments = &colorAttachment;
        renderingInfo.pDepthAttachment = &depthAttachment;

        vkCmdBeginRendering(cmd, &renderingInfo);

        VkViewport viewport{};
        viewport.x = 0.0f;
        viewport.y = 0.0f;
        viewport.width = static_cast<float>(swapchainExtent_.width);
        viewport.height = static_cast<float>(swapchainExtent_.height);
        viewport.minDepth = 0.0f;
        viewport.maxDepth = 1.0f;
        vkCmdSetViewport(cmd, 0, 1, &viewport);

        VkRect2D scissor{};
        scissor.offset = {0, 0};
        scissor.extent = swapchainExtent_;
        vkCmdSetScissor(cmd, 0, 1, &scissor);

        // Push 3D orbital MVP matrix (rotation, zoom, pan, aspect ratio)
        PushConstants pc{};
        std::memcpy(pc.mvp, mvp.m, sizeof(pc.mvp));
        pc.pointSize = largePointsSupported_ ? 5.5f : 1.0f;
        vkCmdPushConstants(cmd, pipelineLayout_, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(PushConstants), &pc);

        VkDeviceSize vertexOffset = 0;
        vkCmdBindVertexBuffers(cmd, 0, 1, &dynamicVertexBuffers_[frameIndex], &vertexOffset);

        // 1. Draw opaque adaptive NURBS wireframe letters 'C' and 'V' (z = -0.18)
        if (curveLineCount_ > 0) {
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, wireframePipeline_);
            vkCmdDraw(cmd, curveLineCount_, 1, curveLineOffset_, 0);
        }

        // 2. Optional NURBS control polygon overlay (toggle with 'P')
        if (controlLineCount_ > 0) {
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, controlPolygonPipeline_);
            vkCmdDraw(cmd, controlLineCount_, 1, controlLineOffset_, 0);
        }

        // 3. Optional adaptive sample vertices / control points (toggle with 'M' / 'P')
        if (pointCount_ > 0) {
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pointPipeline_);
            vkCmdDraw(cmd, pointCount_, 1, pointOffset_, 0);
        }

        // 4. Draw 95% opaque triangle last in 3D (z = +0.18, alpha blended over letters behind it)
        if (triangleVertexCount_ > 0) {
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, trianglePipeline_);
            vkCmdDraw(cmd, triangleVertexCount_, 1, triangleVertexOffset_, 0);
        }

        // 5. Draw 2D screen-space HUD (occlusion status of vertex A + label "A")
        if (hudQuadCount_ > 0 || hudLineCount_ > 0) {
            const Mat4 id = Mat4::identity();
            PushConstants hudPc{};
            std::memcpy(hudPc.mvp, id.m, sizeof(hudPc.mvp));
            hudPc.pointSize = 1.0f;
            vkCmdPushConstants(cmd, pipelineLayout_, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(PushConstants), &hudPc);

            if (hudQuadCount_ > 0) {
                vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, hudQuadPipeline_);
                vkCmdDraw(cmd, hudQuadCount_, 1, hudQuadOffset_, 0);
            }
            if (hudLineCount_ > 0) {
                vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, hudLinePipeline_);
                vkCmdDraw(cmd, hudLineCount_, 1, hudLineOffset_, 0);
            }
        }

        vkCmdEndRendering(cmd);

        // Live GPU Z-buffer 1x1 texel readback at vertex A's screen pixel
        if (depthReadbackSupported_ && swapchainExtent_.width > 0 && swapchainExtent_.height > 0) {
            const float w = static_cast<float>(swapchainExtent_.width);
            const float h = static_cast<float>(swapchainExtent_.height);
            const ScreenPoint sA = projectToScreen(vertexA_, mvp, w, h);
            const int32_t maxX = static_cast<int32_t>(swapchainExtent_.width - 1);
            const int32_t maxY = static_cast<int32_t>(swapchainExtent_.height - 1);
            const int32_t pxX = sA.valid ? std::clamp(static_cast<int32_t>(std::lround(sA.x)), 0, maxX) : 0;
            const int32_t pxY = sA.valid ? std::clamp(static_cast<int32_t>(std::lround(sA.y)), 0, maxY) : 0;

            VkImageMemoryBarrier2 depthCopyBarrier{};
            depthCopyBarrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
            depthCopyBarrier.srcStageMask =
                VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
            depthCopyBarrier.srcAccessMask = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
            depthCopyBarrier.dstStageMask = VK_PIPELINE_STAGE_2_COPY_BIT;
            depthCopyBarrier.dstAccessMask = VK_ACCESS_2_TRANSFER_READ_BIT;
            depthCopyBarrier.oldLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
            depthCopyBarrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
            depthCopyBarrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            depthCopyBarrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            depthCopyBarrier.image = depthImage_;
            depthCopyBarrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
            depthCopyBarrier.subresourceRange.levelCount = 1;
            depthCopyBarrier.subresourceRange.layerCount = 1;

            VkDependencyInfo depthCopyDep{};
            depthCopyDep.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
            depthCopyDep.imageMemoryBarrierCount = 1;
            depthCopyDep.pImageMemoryBarriers = &depthCopyBarrier;
            vkCmdPipelineBarrier2(cmd, &depthCopyDep);

            VkBufferImageCopy copyRegion{};
            copyRegion.bufferOffset = 0;
            copyRegion.bufferRowLength = 0;
            copyRegion.bufferImageHeight = 0;
            copyRegion.imageSubresource.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
            copyRegion.imageSubresource.mipLevel = 0;
            copyRegion.imageSubresource.baseArrayLayer = 0;
            copyRegion.imageSubresource.layerCount = 1;
            copyRegion.imageOffset = {pxX, pxY, 0};
            copyRegion.imageExtent = {1, 1, 1};

            vkCmdCopyImageToBuffer(
                cmd, depthImage_, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                depthReadbackBuffers_[frameIndex], 1, &copyRegion);

            VkMemoryBarrier2 hostBarrier{};
            hostBarrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
            hostBarrier.srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT;
            hostBarrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
            hostBarrier.dstStageMask = VK_PIPELINE_STAGE_2_HOST_BIT;
            hostBarrier.dstAccessMask = VK_ACCESS_2_HOST_READ_BIT;

            VkDependencyInfo hostDep{};
            hostDep.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
            hostDep.memoryBarrierCount = 1;
            hostDep.pMemoryBarriers = &hostBarrier;
            vkCmdPipelineBarrier2(cmd, &hostDep);

            depthReadbackSubmitted_[frameIndex] = true;
        }

        // Transition swapchain image to PRESENT_SRC_KHR
        VkImageMemoryBarrier2 presentBarrier{};
        presentBarrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
        presentBarrier.srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        presentBarrier.srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
        presentBarrier.dstStageMask = VK_PIPELINE_STAGE_2_NONE;
        presentBarrier.dstAccessMask = 0;
        presentBarrier.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        presentBarrier.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        presentBarrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        presentBarrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        presentBarrier.image = swapchainImages_[imageIndex];
        presentBarrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        presentBarrier.subresourceRange.levelCount = 1;
        presentBarrier.subresourceRange.layerCount = 1;

        VkDependencyInfo presentDep{};
        presentDep.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
        presentDep.imageMemoryBarrierCount = 1;
        presentDep.pImageMemoryBarriers = &presentBarrier;
        vkCmdPipelineBarrier2(cmd, &presentDep);

        vkCheck(vkEndCommandBuffer(cmd), "vkEndCommandBuffer");
    }

    void drawFrame() {
        vkCheck(vkWaitForFences(device_, 1, &inFlightFences_[currentFrame_], VK_TRUE, UINT64_MAX),
                "vkWaitForFences");

        if (depthReadbackSupported_ && depthReadbackSubmitted_[currentFrame_] &&
            depthReadbackMapped_[currentFrame_] != nullptr) {
            const float sampled = *depthReadbackMapped_[currentFrame_];
            if (!hasGpuDepthSample_ || std::abs(sampled - lastGpuDepthAtA_) > 1e-4f) {
                lastGpuDepthAtA_ = sampled;
                hasGpuDepthSample_ = true;
                markGeometryDirty();
            }
        }

        uint32_t imageIndex = 0;
        VkResult acquireResult = vkAcquireNextImageKHR(
            device_, swapchain_, UINT64_MAX,
            imageAvailableSemaphores_[currentFrame_], VK_NULL_HANDLE, &imageIndex);

        if (acquireResult == VK_ERROR_OUT_OF_DATE_KHR) {
            recreateSwapchain();
            return;
        }
        if (acquireResult != VK_SUCCESS && acquireResult != VK_SUBOPTIMAL_KHR) {
            throw std::runtime_error("vkAcquireNextImageKHR failed");
        }

        vkCheck(vkResetFences(device_, 1, &inFlightFences_[currentFrame_]), "vkResetFences");

        const float w = static_cast<float>(swapchainExtent_.width);
        const float h = static_cast<float>(swapchainExtent_.height);
        const Mat4 mvp = computeMvpMatrix(w, h);
        updateAdaptiveGeometryIfNeeded(currentFrame_, mvp, w, h);

        VkCommandBuffer cmd = commandBuffers_[currentFrame_];
        vkCheck(vkResetCommandBuffer(cmd, 0), "vkResetCommandBuffer");
        recordCommandBuffer(cmd, imageIndex, currentFrame_, mvp);

        VkSemaphoreSubmitInfo waitSem{};
        waitSem.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
        waitSem.semaphore = imageAvailableSemaphores_[currentFrame_];
        waitSem.stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;

        VkCommandBufferSubmitInfo cmdInfo{};
        cmdInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
        cmdInfo.commandBuffer = cmd;

        VkSemaphoreSubmitInfo signalSem{};
        signalSem.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
        signalSem.semaphore = renderFinishedSemaphores_[imageIndex];
        signalSem.stageMask = VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT;

        VkSubmitInfo2 submitInfo{};
        submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
        submitInfo.waitSemaphoreInfoCount = 1;
        submitInfo.pWaitSemaphoreInfos = &waitSem;
        submitInfo.commandBufferInfoCount = 1;
        submitInfo.pCommandBufferInfos = &cmdInfo;
        submitInfo.signalSemaphoreInfoCount = 1;
        submitInfo.pSignalSemaphoreInfos = &signalSem;

        vkCheck(vkQueueSubmit2(graphicsQueue_, 1, &submitInfo, inFlightFences_[currentFrame_]), "vkQueueSubmit2");

        VkPresentInfoKHR presentInfo{};
        presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
        presentInfo.waitSemaphoreCount = 1;
        presentInfo.pWaitSemaphores = &renderFinishedSemaphores_[imageIndex];
        presentInfo.swapchainCount = 1;
        presentInfo.pSwapchains = &swapchain_;
        presentInfo.pImageIndices = &imageIndex;

        VkResult presentResult = vkQueuePresentKHR(presentQueue_, &presentInfo);
        if (presentResult == VK_ERROR_OUT_OF_DATE_KHR ||
            presentResult == VK_SUBOPTIMAL_KHR ||
            framebufferResized_) {
            framebufferResized_ = false;
            recreateSwapchain();
        } else if (presentResult != VK_SUCCESS) {
            throw std::runtime_error("vkQueuePresentKHR failed");
        }

        currentFrame_ = (currentFrame_ + 1) % kMaxFramesInFlight;
    }

    void mainLoop() {
        bool running = true;
        while (running && !gStopRequested) {
            while (XPending(display_) > 0) {
                XEvent event{};
                XNextEvent(display_, &event);
                switch (event.type) {
                    case ClientMessage:
                        if (static_cast<Atom>(event.xclient.data.l[0]) == wmDeleteMessage_) {
                            running = false;
                        }
                        break;
                    case KeyPress: {
                        const KeySym sym = XLookupKeysym(&event.xkey, 0);
                        if (sym == XK_Escape || sym == XK_q || sym == XK_Q) {
                            running = false;
                        } else if (sym == XK_Left || sym == XK_a || sym == XK_A) {
                            yaw_ += 0.08f;
                            markGeometryDirty();
                            reportOcclusionStatus("GIRO");
                        } else if (sym == XK_Right || sym == XK_d || sym == XK_D) {
                            yaw_ -= 0.08f;
                            markGeometryDirty();
                            reportOcclusionStatus("GIRO");
                        } else if (sym == XK_Up || sym == XK_w || sym == XK_W) {
                            pitch_ = std::clamp(pitch_ + 0.08f, -1.48f, 1.48f);
                            markGeometryDirty();
                            reportOcclusionStatus("GIRO");
                        } else if (sym == XK_Down || sym == XK_s || sym == XK_S) {
                            pitch_ = std::clamp(pitch_ - 0.08f, -1.48f, 1.48f);
                            markGeometryDirty();
                            reportOcclusionStatus("GIRO");
                        } else if (sym == XK_plus || sym == XK_equal || sym == XK_KP_Add) {
                            zoom_ = std::clamp(zoom_ * 1.18f, kMinZoom, kMaxZoom);
                            markGeometryDirty();
                            reportOcclusionStatus("ZOOM");
                        } else if (sym == XK_minus || sym == XK_underscore || sym == XK_KP_Subtract) {
                            zoom_ = std::clamp(zoom_ / 1.18f, kMinZoom, kMaxZoom);
                            markGeometryDirty();
                            reportOcclusionStatus("ZOOM");
                        } else if (sym == XK_space || sym == XK_t || sym == XK_T) {
                            adaptiveMode_ = !adaptiveMode_;
                            markGeometryDirty();
                        } else if (sym == XK_bracketleft) {
                            pixelTolerance_ = std::clamp(pixelTolerance_ * 0.75f, 0.20f, 8.0f);
                            markGeometryDirty();
                        } else if (sym == XK_bracketright) {
                            pixelTolerance_ = std::clamp(pixelTolerance_ * 1.33f, 0.20f, 8.0f);
                            markGeometryDirty();
                        } else if (sym == XK_p || sym == XK_P) {
                            showControlPolygon_ = !showControlPolygon_;
                            markGeometryDirty();
                        } else if (sym == XK_m || sym == XK_M) {
                            showSampleMarkers_ = !showSampleMarkers_;
                            markGeometryDirty();
                        } else if (sym == XK_r || sym == XK_R) {
                            yaw_ = 0.0f;
                            pitch_ = 0.0f;
                            zoom_ = 1.0f;
                            target_ = {0.0f, 0.0f, 0.0f};
                            markGeometryDirty();
                            reportOcclusionStatus("RESET");
                        }
                        break;
                    }
                    case ButtonPress: {
                        if (event.xbutton.button == Button1) {
                            leftDragging_ = true;
                            lastMouseX_ = event.xbutton.x;
                            lastMouseY_ = event.xbutton.y;
                        } else if (event.xbutton.button == Button3 || event.xbutton.button == Button2) {
                            rightDragging_ = true;
                            lastMouseX_ = event.xbutton.x;
                            lastMouseY_ = event.xbutton.y;
                        } else if (event.xbutton.button == Button4) {
                            zoom_ = std::clamp(zoom_ * 1.15f, kMinZoom, kMaxZoom);
                            markGeometryDirty();
                            reportOcclusionStatus("ZOOM");
                        } else if (event.xbutton.button == Button5) {
                            zoom_ = std::clamp(zoom_ / 1.15f, kMinZoom, kMaxZoom);
                            markGeometryDirty();
                            reportOcclusionStatus("ZOOM");
                        }
                        break;
                    }
                    case ButtonRelease: {
                        if (event.xbutton.button == Button1) {
                            leftDragging_ = false;
                        } else if (event.xbutton.button == Button3 || event.xbutton.button == Button2) {
                            rightDragging_ = false;
                        }
                        break;
                    }
                    case MotionNotify: {
                        const int dx = event.xmotion.x - lastMouseX_;
                        const int dy = event.xmotion.y - lastMouseY_;
                        lastMouseX_ = event.xmotion.x;
                        lastMouseY_ = event.xmotion.y;
                        if (leftDragging_ && (dx != 0 || dy != 0)) {
                            yaw_ -= static_cast<float>(dx) * 0.008f;
                            pitch_ = std::clamp(pitch_ + static_cast<float>(dy) * 0.008f, -1.48f, 1.48f);
                            markGeometryDirty();
                            reportOcclusionStatus("GIRO");
                        } else if (rightDragging_ && (dx != 0 || dy != 0)) {
                            panCamera(dx, dy);
                            markGeometryDirty();
                        }
                        break;
                    }
                    case ConfigureNotify: {
                        const uint32_t newW = static_cast<uint32_t>(event.xconfigure.width);
                        const uint32_t newH = static_cast<uint32_t>(event.xconfigure.height);
                        if (newW != windowWidth_ || newH != windowHeight_) {
                            windowWidth_ = newW;
                            windowHeight_ = newH;
                            framebufferResized_ = true;
                        }
                        break;
                    }
                    default:
                        break;
                }
            }

            if (running && windowWidth_ > 0 && windowHeight_ > 0) {
                drawFrame();
            }
        }
        vkDeviceWaitIdle(device_);
    }

    void cleanup() {
        if (device_ != VK_NULL_HANDLE) {
            vkDeviceWaitIdle(device_);

            for (VkSemaphore sem : renderFinishedSemaphores_) {
                vkDestroySemaphore(device_, sem, nullptr);
            }
            for (VkSemaphore sem : imageAvailableSemaphores_) {
                vkDestroySemaphore(device_, sem, nullptr);
            }
            for (VkFence fence : inFlightFences_) {
                vkDestroyFence(device_, fence, nullptr);
            }

            if (commandPool_ != VK_NULL_HANDLE) {
                vkDestroyCommandPool(device_, commandPool_, nullptr);
            }
            for (uint32_t i = 0; i < kMaxFramesInFlight; ++i) {
                if (depthReadbackMapped_[i] != nullptr && depthReadbackMemories_[i] != VK_NULL_HANDLE) {
                    vkUnmapMemory(device_, depthReadbackMemories_[i]);
                    depthReadbackMapped_[i] = nullptr;
                }
                if (depthReadbackBuffers_[i] != VK_NULL_HANDLE) {
                    vkDestroyBuffer(device_, depthReadbackBuffers_[i], nullptr);
                }
                if (depthReadbackMemories_[i] != VK_NULL_HANDLE) {
                    vkFreeMemory(device_, depthReadbackMemories_[i], nullptr);
                }
            }
            for (uint32_t i = 0; i < kMaxFramesInFlight; ++i) {
                if (dynamicVertexMapped_[i] != nullptr && dynamicVertexMemories_[i] != VK_NULL_HANDLE) {
                    vkUnmapMemory(device_, dynamicVertexMemories_[i]);
                    dynamicVertexMapped_[i] = nullptr;
                }
                if (dynamicVertexBuffers_[i] != VK_NULL_HANDLE) {
                    vkDestroyBuffer(device_, dynamicVertexBuffers_[i], nullptr);
                }
                if (dynamicVertexMemories_[i] != VK_NULL_HANDLE) {
                    vkFreeMemory(device_, dynamicVertexMemories_[i], nullptr);
                }
            }
            if (hudLinePipeline_ != VK_NULL_HANDLE) {
                vkDestroyPipeline(device_, hudLinePipeline_, nullptr);
            }
            if (hudQuadPipeline_ != VK_NULL_HANDLE) {
                vkDestroyPipeline(device_, hudQuadPipeline_, nullptr);
            }
            if (trianglePipeline_ != VK_NULL_HANDLE) {
                vkDestroyPipeline(device_, trianglePipeline_, nullptr);
            }
            if (pointPipeline_ != VK_NULL_HANDLE) {
                vkDestroyPipeline(device_, pointPipeline_, nullptr);
            }
            if (controlPolygonPipeline_ != VK_NULL_HANDLE) {
                vkDestroyPipeline(device_, controlPolygonPipeline_, nullptr);
            }
            if (wireframePipeline_ != VK_NULL_HANDLE) {
                vkDestroyPipeline(device_, wireframePipeline_, nullptr);
            }
            if (pipelineLayout_ != VK_NULL_HANDLE) {
                vkDestroyPipelineLayout(device_, pipelineLayout_, nullptr);
            }

            cleanupSwapchainAndDepth();
            vkDestroyDevice(device_, nullptr);
        }

        if (surface_ != VK_NULL_HANDLE) {
            vkDestroySurfaceKHR(instance_, surface_, nullptr);
        }
        if (instance_ != VK_NULL_HANDLE) {
            vkDestroyInstance(instance_, nullptr);
        }

        if (display_ != nullptr) {
            if (window_ != 0) {
                XDestroyWindow(display_, window_);
            }
            XCloseDisplay(display_);
        }
    }
};

} // namespace

int main() {
    std::signal(SIGINT, handleSignal);
    std::signal(SIGTERM, handleSignal);

    try {
        HelloOcclusionApp app;
        app.run();
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
