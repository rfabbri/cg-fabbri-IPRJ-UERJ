// hello-nurbs.cpp
// Renderiza um triangulo curvo (96% de opacidade inicial) com a letra "M" e a
// letra "V" em curvas NURBS (splines cubicas racionais) posicionadas ao lado e
// atras desse triangulo, com renderizacao adaptativa em espaco de tela e zoom
// infinito (precisao dupla centrada na vista + clipping homogeneo) usando
// C++17 e a API Vulkan 1.4
// (Dynamic Rendering + Synchronization2 + Depth Buffer + Alpha Blending sobre XCB).
//
// Controles (Rotacao 3D + Zoom Infinito + Splines Adaptativas):
//   - Mouse (arrastar botao esquerdo)       : rotacao 3D livre (trackball: yaw / pitch)
//   - Shift + arrastar botao esquerdo       : pan 2D na vista
//   - Mouse (arrastar botao direito)        : zoom infinito suave no ponto clicado
//   - Mouse (scroll) ou + / -               : zoom in / zoom out infinito no cursor
//   - Ctrl + scroll ou [ / ] ou Z / X       : altera opacidade do triangulo
//   - Mouse (botao do meio) ou R            : reseta rotacao 3D, zoom, pan, opacidade e cor
//   - Setas Esq. / Dir.                     : diminui / aumenta magnitude da refracao (px)
//   - Setas Cima / Baixo ou W/A/S/D         : rotacao 3D suave (pitch / yaw)
//   - Q / E                                 : rotacao no eixo Z (roll anti-horario / horario)
//   - Espaco                                : liga / desliga rotacao 3D automatica
//   - F                                     : alterna modo preenchido / wireframe
//   - T                                     : alterna subdivisao adaptativa / fixa (comparacao)
//   - P                                     : exibe / oculta poligono de controle NURBS
//   - C                                     : alterna esquema de cores (rotacao de matiz)
//   - Esc                                   : fecha a janela
//
// Shaders GLSL equivalentes (compilados com `glslc --target-env=vulkan1.4 -O`):
//
// Vertex Shader:
//   #version 450
//   layout(push_constant) uniform PushConstants {
//       mat4 mvp;
//       float alphaOverride;
//       float highlight;
//       float hueShift;
//       float offsetNdcX;
//       vec4 colorOverride;
//   } pc;
//   layout(location = 0) in vec3 inPos;
//   layout(location = 1) in vec4 inColor;
//   layout(location = 0) out vec4 fragColor;
//   void main() {
//       vec4 pos = pc.mvp * vec4(inPos, 1.0);
//       pos.x += pc.offsetNdcX * pos.w;
//       gl_Position = pos;
//       fragColor = inColor;
//   }
//
// Fragment Shader:
//   #version 450
//   layout(push_constant) uniform PushConstants {
//       mat4 mvp;
//       float alphaOverride;
//       float highlight;
//       float hueShift;
//       float offsetNdcX;
//       vec4 colorOverride;
//   } pc;
//   layout(location = 0) in vec4 fragColor;
//   layout(location = 0) out vec4 outColor;
//   vec3 rotateHue(vec3 col, float angle) {
//       const vec3 k = vec3(0.57735026919);
//       float cosAngle = cos(angle);
//       return col * cosAngle + cross(k, col) * sin(angle) + k * dot(k, col) * (1.0 - cosAngle);
//   }
//   void main() {
//       vec3 rgb = (pc.colorOverride.a > 0.0) ? pc.colorOverride.rgb : fragColor.rgb;
//       if (pc.hueShift != 0.0) {
//           rgb = clamp(rotateHue(rgb, pc.hueShift), 0.0, 1.0);
//       }
//       rgb = mix(rgb, vec3(1.0), clamp(pc.highlight, 0.0, 1.0));
//       float alpha = (pc.alphaOverride >= 0.0) ? pc.alphaOverride : fragColor.a;
//       outColor = vec4(rgb, clamp(alpha, 0.0, 1.0));
//   }

#define VK_USE_PLATFORM_XCB_KHR
#include <vulkan/vulkan.hpp>
#include <xcb/xcb.h>
#include <X11/keysym.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdint>
#include <cstdio>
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
    0x07230203, 0x00010600, 0x000d000b, 0x0000003c, 0x00000000, 0x00020011,
    0x00000001, 0x0006000b, 0x00000001, 0x4c534c47, 0x6474732e, 0x3035342e,
    0x00000000, 0x0003000e, 0x00000000, 0x00000001, 0x000a000f, 0x00000000,
    0x00000004, 0x6e69616d, 0x00000000, 0x0000000d, 0x00000015, 0x00000030,
    0x00000034, 0x00000036, 0x00030047, 0x0000000b, 0x00000002, 0x00040048,
    0x0000000b, 0x00000000, 0x00000005, 0x00050048, 0x0000000b, 0x00000000,
    0x00000007, 0x00000010, 0x00050048, 0x0000000b, 0x00000000, 0x00000023,
    0x00000000, 0x00050048, 0x0000000b, 0x00000001, 0x00000023, 0x00000040,
    0x00050048, 0x0000000b, 0x00000002, 0x00000023, 0x00000044, 0x00050048,
    0x0000000b, 0x00000003, 0x00000023, 0x00000048, 0x00050048, 0x0000000b,
    0x00000004, 0x00000023, 0x0000004c, 0x00050048, 0x0000000b, 0x00000005,
    0x00000023, 0x00000050, 0x00040047, 0x00000015, 0x0000001e, 0x00000000,
    0x00030047, 0x0000002e, 0x00000002, 0x00050048, 0x0000002e, 0x00000000,
    0x0000000b, 0x00000000, 0x00050048, 0x0000002e, 0x00000001, 0x0000000b,
    0x00000001, 0x00050048, 0x0000002e, 0x00000002, 0x0000000b, 0x00000003,
    0x00050048, 0x0000002e, 0x00000003, 0x0000000b, 0x00000004, 0x00040047,
    0x00000034, 0x0000001e, 0x00000000, 0x00040047, 0x00000036, 0x0000001e,
    0x00000001, 0x00020013, 0x00000002, 0x00030021, 0x00000003, 0x00000002,
    0x00030016, 0x00000006, 0x00000020, 0x00040017, 0x00000007, 0x00000006,
    0x00000004, 0x00040018, 0x0000000a, 0x00000007, 0x00000004, 0x0008001e,
    0x0000000b, 0x0000000a, 0x00000006, 0x00000006, 0x00000006, 0x00000006,
    0x00000007, 0x00040020, 0x0000000c, 0x00000009, 0x0000000b, 0x0004003b,
    0x0000000c, 0x0000000d, 0x00000009, 0x00040015, 0x0000000e, 0x00000020,
    0x00000001, 0x0004002b, 0x0000000e, 0x0000000f, 0x00000000, 0x00040020,
    0x00000010, 0x00000009, 0x0000000a, 0x00040017, 0x00000013, 0x00000006,
    0x00000003, 0x00040020, 0x00000014, 0x00000001, 0x00000013, 0x0004003b,
    0x00000014, 0x00000015, 0x00000001, 0x0004002b, 0x00000006, 0x00000017,
    0x3f800000, 0x0004002b, 0x0000000e, 0x0000001d, 0x00000004, 0x00040020,
    0x0000001e, 0x00000009, 0x00000006, 0x00040015, 0x00000021, 0x00000020,
    0x00000000, 0x0004002b, 0x00000021, 0x0000002c, 0x00000001, 0x0004001c,
    0x0000002d, 0x00000006, 0x0000002c, 0x0006001e, 0x0000002e, 0x00000007,
    0x00000006, 0x0000002d, 0x0000002d, 0x00040020, 0x0000002f, 0x00000003,
    0x0000002e, 0x0004003b, 0x0000002f, 0x00000030, 0x00000003, 0x00040020,
    0x00000032, 0x00000003, 0x00000007, 0x0004003b, 0x00000032, 0x00000034,
    0x00000003, 0x00040020, 0x00000035, 0x00000001, 0x00000007, 0x0004003b,
    0x00000035, 0x00000036, 0x00000001, 0x00050036, 0x00000002, 0x00000004,
    0x00000000, 0x00000003, 0x000200f8, 0x00000005, 0x00050041, 0x00000010,
    0x00000011, 0x0000000d, 0x0000000f, 0x0004003d, 0x0000000a, 0x00000012,
    0x00000011, 0x0004003d, 0x00000013, 0x00000016, 0x00000015, 0x00050051,
    0x00000006, 0x00000018, 0x00000016, 0x00000000, 0x00050051, 0x00000006,
    0x00000019, 0x00000016, 0x00000001, 0x00050051, 0x00000006, 0x0000001a,
    0x00000016, 0x00000002, 0x00070050, 0x00000007, 0x0000001b, 0x00000018,
    0x00000019, 0x0000001a, 0x00000017, 0x00050091, 0x00000007, 0x0000001c,
    0x00000012, 0x0000001b, 0x00050041, 0x0000001e, 0x0000001f, 0x0000000d,
    0x0000001d, 0x0004003d, 0x00000006, 0x00000020, 0x0000001f, 0x00050051,
    0x00000006, 0x00000025, 0x0000001c, 0x00000003, 0x00050085, 0x00000006,
    0x00000026, 0x00000020, 0x00000025, 0x00050051, 0x00000006, 0x00000029,
    0x0000001c, 0x00000000, 0x00050081, 0x00000006, 0x0000002a, 0x00000029,
    0x00000026, 0x00060052, 0x00000007, 0x0000003b, 0x0000002a, 0x0000001c,
    0x00000000, 0x00050041, 0x00000032, 0x00000033, 0x00000030, 0x0000000f,
    0x0003003e, 0x00000033, 0x0000003b, 0x0004003d, 0x00000007, 0x00000037,
    0x00000036, 0x0003003e, 0x00000034, 0x00000037, 0x000100fd, 0x00010038
};

// SPIR-V (Vulkan 1.4 / SPIR-V 1.6) gerado a partir do fragment shader GLSL acima.
const std::vector<uint32_t> kFragmentShaderSpirv = {
    0x07230203, 0x00010600, 0x000d000b, 0x0000008d, 0x00000000, 0x00020011,
    0x00000001, 0x0006000b, 0x00000001, 0x4c534c47, 0x6474732e, 0x3035342e,
    0x00000000, 0x0003000e, 0x00000000, 0x00000001, 0x0008000f, 0x00000004,
    0x00000004, 0x6e69616d, 0x00000000, 0x0000002c, 0x00000040, 0x0000006b,
    0x00030010, 0x00000004, 0x00000007, 0x00030047, 0x0000002a, 0x00000002,
    0x00040048, 0x0000002a, 0x00000000, 0x00000005, 0x00050048, 0x0000002a,
    0x00000000, 0x00000007, 0x00000010, 0x00050048, 0x0000002a, 0x00000000,
    0x00000023, 0x00000000, 0x00050048, 0x0000002a, 0x00000001, 0x00000023,
    0x00000040, 0x00050048, 0x0000002a, 0x00000002, 0x00000023, 0x00000044,
    0x00050048, 0x0000002a, 0x00000003, 0x00000023, 0x00000048, 0x00050048,
    0x0000002a, 0x00000004, 0x00000023, 0x0000004c, 0x00050048, 0x0000002a,
    0x00000005, 0x00000023, 0x00000050, 0x00040047, 0x00000040, 0x0000001e,
    0x00000000, 0x00040047, 0x0000006b, 0x0000001e, 0x00000000, 0x00020013,
    0x00000002, 0x00030021, 0x00000003, 0x00000002, 0x00030016, 0x00000006,
    0x00000020, 0x00040017, 0x00000007, 0x00000006, 0x00000003, 0x0004002b,
    0x00000006, 0x00000015, 0x3f13cd3a, 0x0006002c, 0x00000007, 0x00000016,
    0x00000015, 0x00000015, 0x00000015, 0x0004002b, 0x00000006, 0x00000020,
    0x3f800000, 0x00040017, 0x00000028, 0x00000006, 0x00000004, 0x00040018,
    0x00000029, 0x00000028, 0x00000004, 0x0008001e, 0x0000002a, 0x00000029,
    0x00000006, 0x00000006, 0x00000006, 0x00000006, 0x00000028, 0x00040020,
    0x0000002b, 0x00000009, 0x0000002a, 0x0004003b, 0x0000002b, 0x0000002c,
    0x00000009, 0x00040015, 0x0000002d, 0x00000020, 0x00000001, 0x0004002b,
    0x0000002d, 0x0000002e, 0x00000005, 0x00040015, 0x0000002f, 0x00000020,
    0x00000000, 0x0004002b, 0x0000002f, 0x00000030, 0x00000003, 0x00040020,
    0x00000031, 0x00000009, 0x00000006, 0x0004002b, 0x00000006, 0x00000034,
    0x00000000, 0x00020014, 0x00000035, 0x00040020, 0x0000003a, 0x00000009,
    0x00000028, 0x00040020, 0x0000003f, 0x00000001, 0x00000028, 0x0004003b,
    0x0000003f, 0x00000040, 0x00000001, 0x0004002b, 0x0000002d, 0x00000044,
    0x00000003, 0x0006002c, 0x00000007, 0x00000054, 0x00000020, 0x00000020,
    0x00000020, 0x0004002b, 0x0000002d, 0x00000055, 0x00000002, 0x0004002b,
    0x0000002d, 0x0000005c, 0x00000001, 0x00040020, 0x00000066, 0x00000001,
    0x00000006, 0x00040020, 0x0000006a, 0x00000003, 0x00000028, 0x0004003b,
    0x0000006a, 0x0000006b, 0x00000003, 0x0006002c, 0x00000007, 0x0000008c,
    0x00000034, 0x00000034, 0x00000034, 0x00050036, 0x00000002, 0x00000004,
    0x00000000, 0x00000003, 0x000200f8, 0x00000005, 0x00060041, 0x00000031,
    0x00000032, 0x0000002c, 0x0000002e, 0x00000030, 0x0004003d, 0x00000006,
    0x00000033, 0x00000032, 0x000500ba, 0x00000035, 0x00000036, 0x00000033,
    0x00000034, 0x000300f7, 0x00000039, 0x00000000, 0x000400fa, 0x00000036,
    0x00000038, 0x0000003e, 0x000200f8, 0x00000038, 0x00050041, 0x0000003a,
    0x0000003b, 0x0000002c, 0x0000002e, 0x0004003d, 0x00000028, 0x0000003c,
    0x0000003b, 0x0008004f, 0x00000007, 0x0000003d, 0x0000003c, 0x0000003c,
    0x00000000, 0x00000001, 0x00000002, 0x000200f9, 0x00000039, 0x000200f8,
    0x0000003e, 0x0004003d, 0x00000028, 0x00000041, 0x00000040, 0x0008004f,
    0x00000007, 0x00000042, 0x00000041, 0x00000041, 0x00000000, 0x00000001,
    0x00000002, 0x000200f9, 0x00000039, 0x000200f8, 0x00000039, 0x000700f5,
    0x00000007, 0x00000088, 0x0000003d, 0x00000038, 0x00000042, 0x0000003e,
    0x00050041, 0x00000031, 0x00000045, 0x0000002c, 0x00000044, 0x0004003d,
    0x00000006, 0x00000046, 0x00000045, 0x000500b7, 0x00000035, 0x00000047,
    0x00000046, 0x00000034, 0x000300f7, 0x00000049, 0x00000000, 0x000400fa,
    0x00000047, 0x00000048, 0x00000049, 0x000200f8, 0x00000048, 0x0006000c,
    0x00000006, 0x00000077, 0x00000001, 0x0000000e, 0x00000046, 0x0005008e,
    0x00000007, 0x0000007a, 0x00000088, 0x00000077, 0x0007000c, 0x00000007,
    0x0000007c, 0x00000001, 0x00000044, 0x00000016, 0x00000088, 0x0006000c,
    0x00000006, 0x0000007e, 0x00000001, 0x0000000d, 0x00000046, 0x0005008e,
    0x00000007, 0x0000007f, 0x0000007c, 0x0000007e, 0x00050081, 0x00000007,
    0x00000080, 0x0000007a, 0x0000007f, 0x00050094, 0x00000006, 0x00000082,
    0x00000016, 0x00000088, 0x0005008e, 0x00000007, 0x00000083, 0x00000016,
    0x00000082, 0x00050083, 0x00000006, 0x00000085, 0x00000020, 0x00000077,
    0x0005008e, 0x00000007, 0x00000086, 0x00000083, 0x00000085, 0x00050081,
    0x00000007, 0x00000087, 0x00000080, 0x00000086, 0x0008000c, 0x00000007,
    0x00000052, 0x00000001, 0x0000002b, 0x00000087, 0x0000008c, 0x00000054,
    0x000200f9, 0x00000049, 0x000200f8, 0x00000049, 0x000700f5, 0x00000007,
    0x00000089, 0x00000088, 0x00000039, 0x00000052, 0x00000048, 0x00050041,
    0x00000031, 0x00000056, 0x0000002c, 0x00000055, 0x0004003d, 0x00000006,
    0x00000057, 0x00000056, 0x0008000c, 0x00000006, 0x00000058, 0x00000001,
    0x0000002b, 0x00000057, 0x00000034, 0x00000020, 0x00060050, 0x00000007,
    0x00000059, 0x00000058, 0x00000058, 0x00000058, 0x0008000c, 0x00000007,
    0x0000005a, 0x00000001, 0x0000002e, 0x00000089, 0x00000054, 0x00000059,
    0x00050041, 0x00000031, 0x0000005d, 0x0000002c, 0x0000005c, 0x0004003d,
    0x00000006, 0x0000005e, 0x0000005d, 0x000500be, 0x00000035, 0x0000005f,
    0x0000005e, 0x00000034, 0x000300f7, 0x00000062, 0x00000000, 0x000400fa,
    0x0000005f, 0x00000061, 0x00000065, 0x000200f8, 0x00000061, 0x000200f9,
    0x00000062, 0x000200f8, 0x00000065, 0x00050041, 0x00000066, 0x00000067,
    0x00000040, 0x00000030, 0x0004003d, 0x00000006, 0x00000068, 0x00000067,
    0x000200f9, 0x00000062, 0x000200f8, 0x00000062, 0x000700f5, 0x00000006,
    0x0000008a, 0x0000005e, 0x00000061, 0x00000068, 0x00000065, 0x0008000c,
    0x00000006, 0x0000006e, 0x00000001, 0x0000002b, 0x0000008a, 0x00000034,
    0x00000020, 0x00050051, 0x00000006, 0x0000006f, 0x0000005a, 0x00000000,
    0x00050051, 0x00000006, 0x00000070, 0x0000005a, 0x00000001, 0x00050051,
    0x00000006, 0x00000071, 0x0000005a, 0x00000002, 0x00070050, 0x00000028,
    0x00000072, 0x0000006f, 0x00000070, 0x00000071, 0x0000006e, 0x0003003e,
    0x0000006b, 0x00000072, 0x000100fd, 0x00010038
};

struct Vec2d {
    double x = 0.0;
    double y = 0.0;
};

struct Vec3d {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
};

struct Vec4d {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
    double w = 0.0;
};

Vec3d operator+(Vec3d a, Vec3d b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec3d operator-(Vec3d a, Vec3d b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec3d operator*(Vec3d a, double s) { return {a.x * s, a.y * s, a.z * s}; }

Vec4d operator+(Vec4d a, Vec4d b) { return {a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w}; }
Vec4d operator*(Vec4d a, double s) { return {a.x * s, a.y * s, a.z * s, a.w * s}; }

Vec4d lerpVec4d(Vec4d a, Vec4d b, double t) {
    return a * (1.0 - t) + b * t;
}

Vec3d lerpVec3d(Vec3d a, Vec3d b, double t) {
    return a * (1.0 - t) + b * t;
}

struct Quat {
    double w = 1.0;
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
};

Quat normalizeQuat(Quat q) {
    const double len = std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
    if (len <= 1e-12) {
        return Quat{};
    }
    const double inv = 1.0 / len;
    return Quat{q.w * inv, q.x * inv, q.y * inv, q.z * inv};
}

Quat mulQuat(Quat a, Quat b) {
    return Quat{
        a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,
        a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
        a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
        a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w
    };
}

Quat quatFromAxisAngle(double ax, double ay, double az, double angleRad) {
    const double len = std::sqrt(ax * ax + ay * ay + az * az);
    if (len <= 1e-12) {
        return Quat{};
    }
    const double inv = 1.0 / len;
    const double half = 0.5 * angleRad;
    const double s = std::sin(half);
    return Quat{std::cos(half), ax * inv * s, ay * inv * s, az * inv * s};
}

struct Mat3d {
    std::array<double, 9> m{};
};

Mat3d mat3FromQuat(Quat q) {
    q = normalizeQuat(q);
    const double xx = q.x * q.x;
    const double yy = q.y * q.y;
    const double zz = q.z * q.z;
    const double xy = q.x * q.y;
    const double xz = q.x * q.z;
    const double yz = q.y * q.z;
    const double wx = q.w * q.x;
    const double wy = q.w * q.y;
    const double wz = q.w * q.z;

    // Column-major 3x3 rotation matrix
    Mat3d r;
    r.m = {{
        1.0 - 2.0 * (yy + zz), 2.0 * (xy + wz),        2.0 * (xz - wy),
        2.0 * (xy - wz),       1.0 - 2.0 * (xx + zz),  2.0 * (yz + wx),
        2.0 * (xz + wy),       2.0 * (yz - wx),        1.0 - 2.0 * (xx + yy)
    }};
    return r;
}

Vec3d mat3MulVec(const Mat3d& m, Vec3d v) {
    return Vec3d{
        m.m[0] * v.x + m.m[3] * v.y + m.m[6] * v.z,
        m.m[1] * v.x + m.m[4] * v.y + m.m[7] * v.z,
        m.m[2] * v.x + m.m[5] * v.y + m.m[8] * v.z
    };
}

struct Mat4 {
    std::array<float, 16> m{};
};

Mat4 mat4PerspectiveTranslateZ(double fx, double fy, double nearZ, double farZ, double camDist) {
    const double q = farZ / (farZ - nearZ);
    const double tz = q * (camDist - nearZ);
    Mat4 r;
    r.m = {{
        static_cast<float>(fx),   0.0f, 0.0f,                    0.0f,
        0.0f, static_cast<float>(fy),   0.0f,                    0.0f,
        0.0f, 0.0f,                     static_cast<float>(q),   1.0f,
        0.0f, 0.0f,                     static_cast<float>(tz),  static_cast<float>(camDist)
    }};
    return r;
}

constexpr double kNearZ = 0.20;
constexpr double kFarZ = 30.0;

struct ProjectionParams {
    double baseFocal;
    double aspectX;
    double aspectY;
    double camDist;
    double fx;
    double fy;
    double q;
    double scaleX; // Unidades NDC por unidade em view space no plano z_rot = 0
    double scaleY;

    Vec4d projectViewRel(Vec3d p) const {
        const double w = p.z + camDist;
        return Vec4d{
            fx * p.x,
            fy * p.y,
            q * (w - kNearZ),
            w
        };
    }
};

ProjectionParams computeProjectionParams(uint32_t width, uint32_t height, double zoom) {
    constexpr double kBaseFovYRad = 45.0 * (3.14159265358979323846 / 180.0);
    constexpr double kBaseDist = 2.60;
    constexpr double kMinCamDist = 2.20;
    constexpr double kMaxCamDist = 14.0;

    const double w = static_cast<double>(std::max(1u, width));
    const double h = static_cast<double>(std::max(1u, height));
    const double aspectX = std::min(1.0, h / w);
    const double aspectY = std::min(1.0, w / h);
    const double baseFocal = 1.0 / std::tan(0.5 * kBaseFovYRad);

    const double camDist = std::clamp(kBaseDist / zoom, kMinCamDist, kMaxCamDist);
    const double zoomScale = zoom * (camDist / kBaseDist);
    const double fx = baseFocal * zoomScale * aspectX;
    const double fy = baseFocal * zoomScale * aspectY;
    const double q = kFarZ / (kFarZ - kNearZ);
    return ProjectionParams{
        baseFocal,
        aspectX,
        aspectY,
        camDist,
        fx,
        fy,
        q,
        fx / camDist,
        fy / camDist
    };
}

struct Vertex {
    float pos[3];
    float color[4];
};

struct PushConstants {
    std::array<float, 16> mvp{};
    float alphaOverride;
    float highlight;
    float hueShift;
    float offsetNdcX;
    std::array<float, 4> colorOverride{};
};
static_assert(sizeof(PushConstants) == 96, "PushConstants layout inesperado");

struct InputState {
    float mouseX = 0.0f;
    float mouseY = 0.0f;
    bool mouseInside = false;
    bool leftDown = false;
    bool rightDown = false;
    bool leftPressed = false;
    bool rightPressed = false;
    bool middlePressed = false;
    int scrollDelta = 0;
    bool ctrlDown = false;
    bool shiftDown = false;

    bool yawLeft = false;
    bool yawRight = false;
    bool pitchUp = false;
    bool pitchDown = false;
    bool rollCCW = false;
    bool rollCW = false;
    bool zoomIn = false;
    bool zoomOut = false;
    bool alphaUp = false;
    bool alphaDown = false;
    int refractionDelta = 0;

    bool toggleAutoRotate = false;
    bool toggleWireframe = false;
    bool toggleAdaptive = false;
    bool toggleControlPoly = false;
    bool cycleColor = false;
    bool resetView = false;
};

struct QueueFamilyIndices {
    std::optional<uint32_t> graphics;
    std::optional<uint32_t> present;

    bool isComplete() const {
        return graphics.has_value() && present.has_value();
    }
};

struct NurbsControlPoint {
    Vec3d pos;
    double weight = 1.0;
    Vec4d color;
};

struct NurbsCurve {
    int degree = 3;
    std::vector<NurbsControlPoint> controlPoints;
    std::vector<double> knots;
};

struct HomogeneousPoint {
    Vec4d posW;   // (w*x, w*y, w*z, w)
    Vec4d colorW; // (w*r, w*g, w*b, w*a)
};

HomogeneousPoint lerpHomogeneous(const HomogeneousPoint& a, const HomogeneousPoint& b, double t) {
    return HomogeneousPoint{
        lerpVec4d(a.posW, b.posW, t),
        lerpVec4d(a.colorW, b.colorW, t)
    };
}

struct RationalBezierSpan {
    std::array<HomogeneousPoint, 4> ctrl;
};

// Decompoe uma curva NURBS cubica (degree = 3) em spans de Bezier cubicos racionais
// exatos via insercao de nos (algoritmo de Bohm).
std::vector<RationalBezierSpan> extractRationalBezierSpans(const NurbsCurve& curve) {
    constexpr int p = 3;
    if (curve.degree != p || curve.controlPoints.size() < static_cast<size_t>(p + 1)) {
        return {};
    }

    std::vector<HomogeneousPoint> ctrl;
    ctrl.reserve(curve.controlPoints.size());
    for (const auto& cp : curve.controlPoints) {
        const double w = std::max(1e-6, cp.weight);
        ctrl.push_back(HomogeneousPoint{
            Vec4d{cp.pos.x * w, cp.pos.y * w, cp.pos.z * w, w},
            Vec4d{cp.color.x * w, cp.color.y * w, cp.color.z * w, cp.color.w * w}
        });
    }
    std::vector<double> knots = curve.knots;

    const double uMin = knots[p];
    const double uMax = knots[ctrl.size()];

    // Coleta nos internos distintos
    std::vector<double> interiorKnots;
    for (size_t i = p + 1; i < ctrl.size(); ++i) {
        if (knots[i] > uMin + 1e-12 && knots[i] < uMax - 1e-12) {
            if (interiorKnots.empty() || std::abs(knots[i] - interiorKnots.back()) > 1e-12) {
                interiorKnots.push_back(knots[i]);
            }
        }
    }

    // Insere cada no interno ate atingir multiplicidade p
    for (double uVal : interiorKnots) {
        int mult = 0;
        int k = -1;
        for (size_t i = 0; i < knots.size(); ++i) {
            if (std::abs(knots[i] - uVal) <= 1e-12) {
                ++mult;
                k = static_cast<int>(i);
            }
        }
        while (mult < p && k >= p) {
            std::vector<HomogeneousPoint> nextCtrl(ctrl.size() + 1);
            for (int i = 0; i <= k - p; ++i) {
                nextCtrl[i] = ctrl[i];
            }
            for (int i = k - p + 1; i <= k; ++i) {
                const double denom = knots[i + p] - knots[i];
                const double alpha = (denom > 1e-14) ? ((uVal - knots[i]) / denom) : 0.0;
                nextCtrl[i] = lerpHomogeneous(ctrl[i - 1], ctrl[i], alpha);
            }
            for (size_t i = static_cast<size_t>(k + 1); i < nextCtrl.size(); ++i) {
                nextCtrl[i] = ctrl[i - 1];
            }
            ctrl.swap(nextCtrl);
            knots.insert(knots.begin() + k + 1, uVal);
            ++k;
            ++mult;
        }
    }

    std::vector<RationalBezierSpan> spans;
    for (size_t k = p; k < ctrl.size(); ++k) {
        if (knots[k + 1] - knots[k] > 1e-12) {
            RationalBezierSpan span;
            for (int j = 0; j <= p; ++j) {
                span.ctrl[j] = ctrl[k - p + j];
            }
            spans.push_back(span);
        }
    }
    return spans;
}

NurbsCurve makeCurvedM() {
    constexpr double kDepthM = 0.25;
    constexpr double kCenterX = 0.31;
    constexpr double kCenterY = 0.19;
    constexpr double kWidth = 0.82;
    constexpr double kHeight = 0.82;
    constexpr Vec4d kColorMTop = {1.00, 0.88, 0.18, 1.00};
    constexpr Vec4d kColorMBot = {0.96, 0.56, 0.04, 1.00};

    constexpr double kJoinV = -0.50 + 0.74 * (0.16 / 0.44);
    const std::array<Vec2d, 13> corners = {{
        {-0.50,  0.50},
        {-0.50, -0.50},
        {-0.34, -0.50},
        { 0.00, -0.02},
        { 0.34, -0.50},
        { 0.50, -0.50},
        { 0.50,  0.50},
        { 0.34,  0.50},
        { 0.34,  kJoinV},
        { 0.06,  0.24},
        {-0.06,  0.24},
        {-0.34,  kJoinV},
        {-0.34,  0.50}
    }};

    // Curvatura (em unidades UV, ao longo da normal externa) para cada uma das 13 arestas.
    const std::array<double, 13> bends = {{
        +0.060, // haste esquerda externa
        +0.026, // topo esquerdo
        -0.045, // diagonal superior esquerda do V
        -0.045, // diagonal superior direita do V
        +0.026, // topo direito
        +0.060, // haste direita externa
        +0.026, // base direita
        -0.030, // haste direita interna
        +0.040, // diagonal inferior direita do V
        +0.022, // vale central inferior
        +0.040, // diagonal inferior esquerda do V
        -0.030, // haste esquerda interna
        +0.026  // base esquerda
    }};

    auto uvToControl = [&](Vec2d uv, double weight) {
        const double t = std::clamp(uv.y + 0.5, 0.0, 1.0);
        return NurbsControlPoint{
            Vec3d{kCenterX + uv.x * kWidth, kCenterY + uv.y * kHeight, kDepthM},
            weight,
            lerpVec4d(kColorMTop, kColorMBot, t)
        };
    };

    NurbsCurve curve;
    curve.degree = 3;
    const size_t nEdges = corners.size();
    curve.knots = {0.0, 0.0, 0.0, 0.0};

    for (size_t i = 0; i < nEdges; ++i) {
        const Vec2d a = corners[i];
        const Vec2d b = corners[(i + 1) % nEdges];
        const double dx = b.x - a.x;
        const double dy = b.y - a.y;
        const double len = std::sqrt(dx * dx + dy * dy);
        const Vec2d nOut = {dy / len, -dx / len};
        const double bend = bends[i];

        const Vec2d p1{
            a.x + dx / 3.0 + nOut.x * bend,
            a.y + dy / 3.0 + nOut.y * bend
        };
        const Vec2d p2{
            a.x + 2.0 * dx / 3.0 + nOut.x * bend,
            a.y + 2.0 * dy / 3.0 + nOut.y * bend
        };

        if (i == 0) {
            curve.controlPoints.push_back(uvToControl(a, 1.0));
        }
        curve.controlPoints.push_back(uvToControl(p1, 1.25));
        curve.controlPoints.push_back(uvToControl(p2, 1.25));
        curve.controlPoints.push_back(uvToControl(b, 1.0));

        const double knotVal = static_cast<double>(i + 1);
        const int mult = (i + 1 < nEdges) ? 3 : 4;
        for (int m = 0; m < mult; ++m) {
            curve.knots.push_back(knotVal);
        }
    }

    return curve;
}

NurbsCurve makeCurvedV() {
    constexpr double kDepthM = 0.25;
    constexpr Vec4d kColorVTop = {0.22, 0.92, 1.00, 1.00};
    constexpr Vec4d kColorVBot = {0.14, 0.56, 1.00, 1.00};

    auto makeVPoint = [&](double x, double y, double w, double colorT) {
        return NurbsControlPoint{
            Vec3d{x, y, kDepthM},
            w,
            lerpVec4d(kColorVTop, kColorVBot, colorT)
        };
    };

    NurbsCurve curve;
    curve.degree = 3;
    curve.controlPoints = {
        makeVPoint(0.81, -0.22, 1.00, 0.00),
        makeVPoint(0.84,  0.08, 1.15, 0.30),
        makeVPoint(0.97,  0.40, 1.05, 0.72),
        makeVPoint(1.14,  0.65, 2.20, 1.00),
        makeVPoint(1.31,  0.40, 1.05, 0.72),
        makeVPoint(1.44,  0.08, 1.15, 0.30),
        makeVPoint(1.47, -0.22, 1.00, 0.00)
    };
    curve.knots = {0.0, 0.0, 0.0, 0.0, 0.25, 0.50, 0.75, 1.0, 1.0, 1.0, 1.0};
    return curve;
}

struct CurvedTriangleData {
    NurbsCurve boundaryCurve;
    Vec3d centroid;
    Vec4d centroidColor;
};

CurvedTriangleData makeCurvedTriangle() {
    constexpr double kDepthTri = -0.25;
    constexpr double kAlphaTri = 0.96;
    const std::array<NurbsControlPoint, 3> corners = {{
        {{-0.20, -0.62, kDepthTri}, 1.0, {0.0, 0.0, 0.0, kAlphaTri}},
        {{-0.82,  0.56, kDepthTri}, 1.0, {0.0, 0.0, 0.0, kAlphaTri}},
        {{ 0.42,  0.56, kDepthTri}, 1.0, {0.0, 0.0, 0.0, kAlphaTri}}
    }};

    const Vec3d centroid{
        (corners[0].pos.x + corners[1].pos.x + corners[2].pos.x) / 3.0,
        (corners[0].pos.y + corners[1].pos.y + corners[2].pos.y) / 3.0,
        kDepthTri
    };
    const Vec4d centroidColor{
        (corners[0].color.x + corners[1].color.x + corners[2].color.x) / 3.0,
        (corners[0].color.y + corners[1].color.y + corners[2].color.y) / 3.0,
        (corners[0].color.z + corners[1].color.z + corners[2].color.z) / 3.0,
        kAlphaTri
    };

    // Curva fechada de 3 spans cubicos racionais com bordas retas
    NurbsCurve curve;
    curve.degree = 3;
    curve.knots = {0.0, 0.0, 0.0, 0.0};

    for (size_t i = 0; i < 3; ++i) {
        const auto& a = corners[i];
        const auto& b = corners[(i + 1) % 3];
        const double dx = b.pos.x - a.pos.x;
        const double dy = b.pos.y - a.pos.y;

        const NurbsControlPoint p1{
            Vec3d{
                a.pos.x + dx / 3.0,
                a.pos.y + dy / 3.0,
                kDepthTri
            },
            1.0,
            lerpVec4d(a.color, b.color, 1.0 / 3.0)
        };
        const NurbsControlPoint p2{
            Vec3d{
                a.pos.x + 2.0 * dx / 3.0,
                a.pos.y + 2.0 * dy / 3.0,
                kDepthTri
            },
            1.0,
            lerpVec4d(a.color, b.color, 2.0 / 3.0)
        };

        if (i == 0) {
            curve.controlPoints.push_back(a);
        }
        curve.controlPoints.push_back(p1);
        curve.controlPoints.push_back(p2);
        curve.controlPoints.push_back(b);

        const double knotVal = static_cast<double>(i + 1);
        const int mult = (i < 2) ? 3 : 4;
        for (int m = 0; m < mult; ++m) {
            curve.knots.push_back(knotVal);
        }
    }

    return CurvedTriangleData{std::move(curve), centroid, centroidColor};
}

struct SceneNurbsModel {
    std::vector<RationalBezierSpan> mSpans;
    std::vector<RationalBezierSpan> vSpans;
    std::vector<RationalBezierSpan> triSpans;
    NurbsCurve mCurve;
    NurbsCurve vCurve;
    NurbsCurve triCurve;
    Vec3d triCentroid;
    Vec4d triCentroidColor;
    std::array<Vec3d, 3> triCorners{};
    Vec3d vertexA{}; // Vertice mais a esquerda da letra "V"
};

SceneNurbsModel buildSceneNurbsModel() {
    SceneNurbsModel model;
    model.mCurve = makeCurvedM();
    model.vCurve = makeCurvedV();
    CurvedTriangleData tri = makeCurvedTriangle();
    model.triCurve = std::move(tri.boundaryCurve);
    model.triCentroid = tri.centroid;
    model.triCentroidColor = tri.centroidColor;
    model.triCorners = {
        model.triCurve.controlPoints[0].pos,
        model.triCurve.controlPoints[3].pos,
        model.triCurve.controlPoints[6].pos
    };
    // Primeiro ponto de controle da letra "V" (x = 0.81, y = -0.22, z = 0.25)
    model.vertexA = model.vCurve.controlPoints.front().pos;

    model.mSpans = extractRationalBezierSpans(model.mCurve);
    model.vSpans = extractRationalBezierSpans(model.vCurve);
    model.triSpans = extractRationalBezierSpans(model.triCurve);
    return model;
}

struct ViewPoint {
    Vec3d pos;
    Vec4d color;
    Vec4d clip;
};

ViewPoint makeViewPoint(Vec3d modelPos,
                        Vec4d color,
                        const Mat3d& rot,
                        double panX,
                        double panY,
                        const ProjectionParams& proj) {
    Vec3d p = mat3MulVec(rot, modelPos);
    p.x += panX;
    p.y += panY;
    return ViewPoint{p, color, proj.projectViewRel(p)};
}

enum class VertexAOcclusionState {
    Outside,
    InFront,
    Behind
};

// Avalia a oclusao do vertice A (mais a esquerda da letra V) em relacao ao triangulo
// sem usar z-buffer: projeta em 2D (NDC) para testar pertinencia via coordenadas
// baricentricas e compara a profundidade projetada.
VertexAOcclusionState evaluateVertexAOcclusion(const SceneNurbsModel& model,
                                               const Quat& orientation,
                                               double panX,
                                               double panY,
                                               double zoom,
                                               uint32_t width,
                                               uint32_t height) {
    const Mat3d rot = mat3FromQuat(orientation);
    const ProjectionParams proj = computeProjectionParams(width, height, zoom);

    const ViewPoint t0 = makeViewPoint(model.triCorners[0], Vec4d{}, rot, panX, panY, proj);
    const ViewPoint t1 = makeViewPoint(model.triCorners[1], Vec4d{}, rot, panX, panY, proj);
    const ViewPoint t2 = makeViewPoint(model.triCorners[2], Vec4d{}, rot, panX, panY, proj);
    const ViewPoint vpA = makeViewPoint(model.vertexA, Vec4d{}, rot, panX, panY, proj);

    if (vpA.clip.w <= 1e-9 || t0.clip.w <= 1e-9 || t1.clip.w <= 1e-9 || t2.clip.w <= 1e-9) {
        return VertexAOcclusionState::Outside;
    }

    const double x0 = t0.clip.x / t0.clip.w;
    const double y0 = t0.clip.y / t0.clip.w;
    const double x1 = t1.clip.x / t1.clip.w;
    const double y1 = t1.clip.y / t1.clip.w;
    const double x2 = t2.clip.x / t2.clip.w;
    const double y2 = t2.clip.y / t2.clip.w;
    const double ax = vpA.clip.x / vpA.clip.w;
    const double ay = vpA.clip.y / vpA.clip.w;

    const double denom = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2);
    if (std::abs(denom) < 1e-12) {
        return VertexAOcclusionState::Outside;
    }

    const double b0 = ((y1 - y2) * (ax - x2) + (x2 - x1) * (ay - y2)) / denom;
    const double b1 = ((y2 - y0) * (ax - x2) + (x0 - x2) * (ay - y2)) / denom;
    const double b2 = 1.0 - b0 - b1;

    if (b0 < 0.0 || b1 < 0.0 || b2 < 0.0) {
        return VertexAOcclusionState::Outside;
    }

    const double z0 = t0.clip.z / t0.clip.w;
    const double z1 = t1.clip.z / t1.clip.w;
    const double z2 = t2.clip.z / t2.clip.w;
    const double triZ = b0 * z0 + b1 * z1 + b2 * z2;
    const double aZ = vpA.clip.z / vpA.clip.w;

    return (aZ < triZ) ? VertexAOcclusionState::InFront : VertexAOcclusionState::Behind;
}

ViewPoint makeViewPointFromHomog(const HomogeneousPoint& hp,
                                 const Mat3d& rot,
                                 double panX,
                                 double panY,
                                 const ProjectionParams& proj) {
    const double invW = 1.0 / hp.posW.w;
    const Vec3d modelPos{hp.posW.x * invW, hp.posW.y * invW, hp.posW.z * invW};
    const Vec4d color{
        hp.colorW.x * invW,
        hp.colorW.y * invW,
        hp.colorW.z * invW,
        hp.colorW.w * invW
    };
    return makeViewPoint(modelPos, color, rot, panX, panY, proj);
}

ViewPoint lerpViewPoint(const ViewPoint& a, const ViewPoint& b, double t) {
    return ViewPoint{
        lerpVec3d(a.pos, b.pos, t),
        lerpVec4d(a.color, b.color, t),
        lerpVec4d(a.clip, b.clip, t)
    };
}

Vertex toGpuVertex(const ViewPoint& vp, float alphaOverride = -1.0f) {
    const float a = (alphaOverride >= 0.0f) ? alphaOverride : static_cast<float>(vp.color.w);
    return Vertex{
        {static_cast<float>(vp.pos.x), static_cast<float>(vp.pos.y), static_cast<float>(vp.pos.z)},
        {static_cast<float>(vp.color.x), static_cast<float>(vp.color.y), static_cast<float>(vp.color.z), a}
    };
}

bool isBezierOutsideFrustum(const std::array<ViewPoint, 4>& pts) {
    constexpr double kMargin = 1.02;
    auto allLess = [&](auto pred) {
        return pred(pts[0].clip) && pred(pts[1].clip) && pred(pts[2].clip) && pred(pts[3].clip);
    };
    if (allLess([](const Vec4d& c) { return c.x < -kMargin * c.w; })) return true;
    if (allLess([](const Vec4d& c) { return c.x >  kMargin * c.w; })) return true;
    if (allLess([](const Vec4d& c) { return c.y < -kMargin * c.w; })) return true;
    if (allLess([](const Vec4d& c) { return c.y >  kMargin * c.w; })) return true;
    if (allLess([](const Vec4d& c) { return c.z < 0.0; })) return true;
    if (allLess([](const Vec4d& c) { return c.z > c.w; })) return true;
    return false;
}

void emitClippedLine(const ViewPoint& a,
                     const ViewPoint& b,
                     std::vector<Vertex>& out,
                     float alphaOverride = -1.0f) {
    constexpr double kMargin = 1.02;
    double t0 = 0.0;
    double t1 = 1.0;

    auto clipPlane = [&](double dA, double dB) -> bool {
        if (dA < 0.0 && dB < 0.0) {
            return false;
        }
        if (dA < 0.0) {
            t0 = std::max(t0, dA / (dA - dB));
        } else if (dB < 0.0) {
            t1 = std::min(t1, dA / (dA - dB));
        }
        return t0 <= t1;
    };

    const Vec4d ca = a.clip;
    const Vec4d cb = b.clip;
    if (!clipPlane(ca.x + kMargin * ca.w, cb.x + kMargin * cb.w)) return;
    if (!clipPlane(kMargin * ca.w - ca.x, kMargin * cb.w - cb.x)) return;
    if (!clipPlane(ca.y + kMargin * ca.w, cb.y + kMargin * cb.w)) return;
    if (!clipPlane(kMargin * ca.w - ca.y, kMargin * cb.w - cb.y)) return;
    if (!clipPlane(ca.z, cb.z)) return;
    if (!clipPlane(ca.w - ca.z, cb.w - cb.z)) return;

    const ViewPoint p0 = (t0 > 0.0) ? lerpViewPoint(a, b, t0) : a;
    const ViewPoint p1 = (t1 < 1.0) ? lerpViewPoint(a, b, t1) : b;
    out.push_back(toGpuVertex(p0, alphaOverride));
    out.push_back(toGpuVertex(p1, alphaOverride));
}

void emitClippedTriangle(const ViewPoint& v0,
                         const ViewPoint& v1,
                         const ViewPoint& v2,
                         std::vector<Vertex>& out) {
    constexpr double kMargin = 1.02;
    std::array<ViewPoint, 16> bufA{};
    std::array<ViewPoint, 16> bufB{};
    bufA[0] = v0;
    bufA[1] = v1;
    bufA[2] = v2;
    size_t count = 3;

    auto clipAgainst = [&](auto evalPlane) {
        if (count < 3) {
            count = 0;
            return;
        }
        size_t nextCount = 0;
        ViewPoint prev = bufA[count - 1];
        double dPrev = evalPlane(prev.clip);
        for (size_t i = 0; i < count; ++i) {
            const ViewPoint& curr = bufA[i];
            const double dCurr = evalPlane(curr.clip);
            if (dCurr >= 0.0) {
                if (dPrev < 0.0 && nextCount < bufB.size()) {
                    const double t = dPrev / (dPrev - dCurr);
                    bufB[nextCount++] = lerpViewPoint(prev, curr, t);
                }
                if (nextCount < bufB.size()) {
                    bufB[nextCount++] = curr;
                }
            } else if (dPrev >= 0.0 && nextCount < bufB.size()) {
                const double t = dPrev / (dPrev - dCurr);
                bufB[nextCount++] = lerpViewPoint(prev, curr, t);
            }
            prev = curr;
            dPrev = dCurr;
        }
        for (size_t i = 0; i < nextCount; ++i) {
            bufA[i] = bufB[i];
        }
        count = nextCount;
    };

    clipAgainst([](const Vec4d& c) { return c.x + kMargin * c.w; });
    clipAgainst([](const Vec4d& c) { return kMargin * c.w - c.x; });
    clipAgainst([](const Vec4d& c) { return c.y + kMargin * c.w; });
    clipAgainst([](const Vec4d& c) { return kMargin * c.w - c.y; });
    clipAgainst([](const Vec4d& c) { return c.z; });
    clipAgainst([](const Vec4d& c) { return c.w - c.z; });

    for (size_t i = 1; i + 1 < count; ++i) {
        out.push_back(toGpuVertex(bufA[0]));
        out.push_back(toGpuVertex(bufA[i]));
        out.push_back(toGpuVertex(bufA[i + 1]));
    }
}

double computeBezierScreenErrorPx(const std::array<ViewPoint, 4>& pts,
                                  uint32_t width,
                                  uint32_t height) {
    for (int i = 0; i < 4; ++i) {
        if (pts[i].clip.w <= 1e-6) {
            return 1e9;
        }
    }

    const double w = static_cast<double>(std::max(1u, width));
    const double h = static_cast<double>(std::max(1u, height));
    std::array<Vec2d, 4> s{};
    for (int i = 0; i < 4; ++i) {
        const double invW = 1.0 / pts[i].clip.w;
        s[i].x = 0.5 * (pts[i].clip.x * invW + 1.0) * w;
        s[i].y = 0.5 * (pts[i].clip.y * invW + 1.0) * h;
    }

    const double dx = s[3].x - s[0].x;
    const double dy = s[3].y - s[0].y;
    const double lenSq = dx * dx + dy * dy;

    double maxErr = 0.0;
    if (lenSq < 1e-8) {
        for (int k = 1; k <= 2; ++k) {
            const double ex = s[k].x - s[0].x;
            const double ey = s[k].y - s[0].y;
            maxErr = std::max(maxErr, std::sqrt(ex * ex + ey * ey));
        }
        return maxErr;
    }

    const double len = std::sqrt(lenSq);
    for (int k = 1; k <= 2; ++k) {
        const double vx = s[k].x - s[0].x;
        const double vy = s[k].y - s[0].y;
        const double perp = std::abs(dx * vy - dy * vx) / len;
        maxErr = std::max(maxErr, perp);

        // Se o ponto de controle dobrar para fora do segmento, garante subdivisao
        const double proj = (vx * dx + vy * dy) / lenSq;
        if (proj < -0.05) {
            maxErr = std::max(maxErr, std::sqrt(vx * vx + vy * vy));
        } else if (proj > 1.05) {
            const double rx = s[k].x - s[3].x;
            const double ry = s[k].y - s[3].y;
            maxErr = std::max(maxErr, std::sqrt(rx * rx + ry * ry));
        }
    }
    return maxErr;
}

void splitRationalBezier(const RationalBezierSpan& span,
                         RationalBezierSpan& left,
                         RationalBezierSpan& right) {
    const HomogeneousPoint& b0 = span.ctrl[0];
    const HomogeneousPoint& b1 = span.ctrl[1];
    const HomogeneousPoint& b2 = span.ctrl[2];
    const HomogeneousPoint& b3 = span.ctrl[3];

    const HomogeneousPoint q0 = lerpHomogeneous(b0, b1, 0.5);
    const HomogeneousPoint q1 = lerpHomogeneous(b1, b2, 0.5);
    const HomogeneousPoint q2 = lerpHomogeneous(b2, b3, 0.5);

    const HomogeneousPoint r0 = lerpHomogeneous(q0, q1, 0.5);
    const HomogeneousPoint r1 = lerpHomogeneous(q1, q2, 0.5);
    const HomogeneousPoint mid = lerpHomogeneous(r0, r1, 0.5);

    left.ctrl = {b0, q0, r0, mid};
    right.ctrl = {mid, r1, q2, b3};
}

struct TessellationContext {
    Mat3d rot;
    double panX = 0.0;
    double panY = 0.0;
    ProjectionParams proj{};
    uint32_t width = 1;
    uint32_t height = 1;
    bool adaptive = true;
    double pixelTolerance = 0.35;
    int maxDepth = 46;
    uint32_t segmentCount = 0;
};

void tessellateBezierLineRecursive(const RationalBezierSpan& span,
                                  TessellationContext& ctx,
                                  int depth,
                                  std::vector<Vertex>& out) {
    const std::array<ViewPoint, 4> pts = {
        makeViewPointFromHomog(span.ctrl[0], ctx.rot, ctx.panX, ctx.panY, ctx.proj),
        makeViewPointFromHomog(span.ctrl[1], ctx.rot, ctx.panX, ctx.panY, ctx.proj),
        makeViewPointFromHomog(span.ctrl[2], ctx.rot, ctx.panX, ctx.panY, ctx.proj),
        makeViewPointFromHomog(span.ctrl[3], ctx.rot, ctx.panX, ctx.panY, ctx.proj)
    };

    if (isBezierOutsideFrustum(pts)) {
        return;
    }

    if (ctx.adaptive) {
        const double err = computeBezierScreenErrorPx(pts, ctx.width, ctx.height);
        if (err <= ctx.pixelTolerance || depth >= ctx.maxDepth) {
            emitClippedLine(pts[0], pts[3], out);
            ++ctx.segmentCount;
            return;
        }
    } else {
        if (depth >= 4) { // 2^4 = 16 segmentos fixos por span
            emitClippedLine(pts[0], pts[3], out);
            ++ctx.segmentCount;
            return;
        }
    }

    RationalBezierSpan left, right;
    splitRationalBezier(span, left, right);
    tessellateBezierLineRecursive(left, ctx, depth + 1, out);
    tessellateBezierLineRecursive(right, ctx, depth + 1, out);
}

void tessellateBezierFilledFanRecursive(const RationalBezierSpan& span,
                                       const ViewPoint& centroidVp,
                                       TessellationContext& ctx,
                                       int depth,
                                       std::vector<Vertex>& out) {
    const std::array<ViewPoint, 4> pts = {
        makeViewPointFromHomog(span.ctrl[0], ctx.rot, ctx.panX, ctx.panY, ctx.proj),
        makeViewPointFromHomog(span.ctrl[1], ctx.rot, ctx.panX, ctx.panY, ctx.proj),
        makeViewPointFromHomog(span.ctrl[2], ctx.rot, ctx.panX, ctx.panY, ctx.proj),
        makeViewPointFromHomog(span.ctrl[3], ctx.rot, ctx.panX, ctx.panY, ctx.proj)
    };

    if (isBezierOutsideFrustum(pts)) {
        // Borda fora da tela: emite apenas 1 triangulo grosseiro com o centroide
        // para preservar o preenchimento interno quando o zoom foca no interior.
        emitClippedTriangle(centroidVp, pts[0], pts[3], out);
        return;
    }

    if (ctx.adaptive) {
        const double err = computeBezierScreenErrorPx(pts, ctx.width, ctx.height);
        if (err <= ctx.pixelTolerance || depth >= ctx.maxDepth) {
            emitClippedTriangle(centroidVp, pts[0], pts[3], out);
            ++ctx.segmentCount;
            return;
        }
    } else {
        if (depth >= 4) {
            emitClippedTriangle(centroidVp, pts[0], pts[3], out);
            ++ctx.segmentCount;
            return;
        }
    }

    RationalBezierSpan left, right;
    splitRationalBezier(span, left, right);
    tessellateBezierFilledFanRecursive(left, centroidVp, ctx, depth + 1, out);
    tessellateBezierFilledFanRecursive(right, centroidVp, ctx, depth + 1, out);
}

struct TessellatedFrameGeometry {
    std::vector<Vertex> vertices;
    uint32_t mvFirstVertex = 0;
    uint32_t mvVertexCount = 0;
    uint32_t triFirstVertex = 0;
    uint32_t triVertexCount = 0;
    uint32_t ctrlFirstVertex = 0;
    uint32_t ctrlVertexCount = 0;
    uint32_t markerFirstVertex = 0;
    uint32_t markerVertexCount = 0;
    uint32_t hudFirstVertex = 0;
    uint32_t hudVertexCount = 0;
    uint32_t curveSegmentCount = 0;
    bool vertexABehind = false;
};

bool appendVertexAMarker(const SceneNurbsModel& model,
                         const Quat& orientation,
                         const TessellationContext& ctx,
                         double zoom,
                         std::vector<Vertex>& out) {
    const ViewPoint vpA = makeViewPoint(
        model.vertexA, Vec4d{}, ctx.rot, ctx.panX, ctx.panY, ctx.proj
    );
    if (vpA.clip.w <= 1e-9) {
        return false;
    }

    const VertexAOcclusionState state = evaluateVertexAOcclusion(
        model, orientation, ctx.panX, ctx.panY, zoom, ctx.width, ctx.height
    );

    double radiusPx = 6.0;
    std::array<float, 4> color{0.65f, 0.68f, 0.72f, 1.0f}; // cinza (fora)
    if (state == VertexAOcclusionState::InFront) {
        radiusPx = 14.0;
        color = {0.15f, 0.95f, 0.25f, 1.0f}; // circulo maior verde (na frente)
    } else if (state == VertexAOcclusionState::Behind) {
        radiusPx = 6.0;
        color = {0.98f, 0.18f, 0.18f, 1.0f}; // ponto vermelho (atras)
    }

    const double rx = (2.0 * radiusPx / static_cast<double>(ctx.width)) * (vpA.clip.w / ctx.proj.fx);
    const double ry = (2.0 * radiusPx / static_cast<double>(ctx.height)) * (vpA.clip.w / ctx.proj.fy);

    const float cx = static_cast<float>(vpA.pos.x);
    const float cy = static_cast<float>(vpA.pos.y);
    const float cz = static_cast<float>(vpA.pos.z);

    constexpr int kSegments = 32;
    constexpr double kTwoPi = 6.28318530717958647692;
    for (int i = 0; i < kSegments; ++i) {
        const double a0 = (kTwoPi * static_cast<double>(i)) / static_cast<double>(kSegments);
        const double a1 = (kTwoPi * static_cast<double>(i + 1)) / static_cast<double>(kSegments);
        out.push_back(Vertex{{cx, cy, cz}, {color[0], color[1], color[2], color[3]}});
        out.push_back(Vertex{
            {cx + static_cast<float>(rx * std::cos(a0)), cy + static_cast<float>(ry * std::sin(a0)), cz},
            {color[0], color[1], color[2], color[3]}
        });
        out.push_back(Vertex{
            {cx + static_cast<float>(rx * std::cos(a1)), cy + static_cast<float>(ry * std::sin(a1)), cz},
            {color[0], color[1], color[2], color[3]}
        });
    }
    return state == VertexAOcclusionState::Behind;
}

void appendControlPolygon(const NurbsCurve& curve,
                          const Mat3d& rot,
                          double panX,
                          double panY,
                          const ProjectionParams& proj,
                          std::vector<Vertex>& out) {
    for (size_t i = 0; i + 1 < curve.controlPoints.size(); ++i) {
        const ViewPoint a = makeViewPoint(
            curve.controlPoints[i].pos,
            Vec4d{0.78, 0.84, 0.94, 1.0},
            rot, panX, panY, proj
        );
        const ViewPoint b = makeViewPoint(
            curve.controlPoints[i + 1].pos,
            Vec4d{0.78, 0.84, 0.94, 1.0},
            rot, panX, panY, proj
        );
        emitClippedLine(a, b, out, 1.0f);
    }
}

struct HudSegment {
    float x0;
    float y0;
    float x1;
    float y1;
};

void appendHudGlyph(char ch,
                    float x,
                    float y,
                    float w,
                    float h,
                    uint32_t vpW,
                    uint32_t vpH,
                    const std::array<float, 4>& color,
                    std::vector<Vertex>& out) {
    static constexpr HudSegment kSegs0[] = {{0,0,1,0}, {1,0,1,1}, {1,1,0,1}, {0,1,0,0}};
    static constexpr HudSegment kSegs1[] = {{0.55f,0,0.55f,1}, {0.25f,0.18f,0.55f,0}, {0.25f,1,0.85f,1}};
    static constexpr HudSegment kSegs2[] = {{0,0,1,0}, {1,0,1,0.5f}, {1,0.5f,0,0.5f}, {0,0.5f,0,1}, {0,1,1,1}};
    static constexpr HudSegment kSegs3[] = {{0,0,1,0}, {1,0,1,1}, {0,0.5f,1,0.5f}, {0,1,1,1}};
    static constexpr HudSegment kSegs4[] = {{0,0,0,0.5f}, {0,0.5f,1,0.5f}, {1,0,1,1}};
    static constexpr HudSegment kSegs5[] = {{1,0,0,0}, {0,0,0,0.5f}, {0,0.5f,1,0.5f}, {1,0.5f,1,1}, {1,1,0,1}};
    static constexpr HudSegment kSegs6[] = {{1,0,0,0}, {0,0,0,1}, {0,1,1,1}, {1,1,1,0.5f}, {1,0.5f,0,0.5f}};
    static constexpr HudSegment kSegs7[] = {{0,0,1,0}, {1,0,0.4f,1}};
    static constexpr HudSegment kSegs8[] = {{0,0,1,0}, {1,0,1,1}, {1,1,0,1}, {0,1,0,0}, {0,0.5f,1,0.5f}};
    static constexpr HudSegment kSegs9[] = {{0,1,1,1}, {1,1,1,0}, {1,0,0,0}, {0,0,0,0.5f}, {0,0.5f,1,0.5f}};
    static constexpr HudSegment kSegsR[] = {{0,1,0,0}, {0,0,1,0}, {1,0,1,0.5f}, {1,0.5f,0,0.5f}, {0.35f,0.5f,1,1}};
    static constexpr HudSegment kSegsE[] = {{1,0,0,0}, {0,0,0,1}, {0,1,1,1}, {0,0.5f,0.8f,0.5f}};
    static constexpr HudSegment kSegsF[] = {{1,0,0,0}, {0,0,0,1}, {0,0.5f,0.8f,0.5f}};
    static constexpr HudSegment kSegsP[] = {{0,1,0,0}, {0,0,1,0}, {1,0,1,0.5f}, {1,0.5f,0,0.5f}};
    static constexpr HudSegment kSegsX[] = {{0,0,1,1}, {1,0,0,1}};
    static constexpr HudSegment kSegsColon[] = {{0.5f,0.22f,0.5f,0.34f}, {0.5f,0.66f,0.5f,0.78f}};

    const HudSegment* segs = nullptr;
    size_t count = 0;
    switch (ch) {
        case '0': segs = kSegs0; count = sizeof(kSegs0) / sizeof(kSegs0[0]); break;
        case '1': segs = kSegs1; count = sizeof(kSegs1) / sizeof(kSegs1[0]); break;
        case '2': segs = kSegs2; count = sizeof(kSegs2) / sizeof(kSegs2[0]); break;
        case '3': segs = kSegs3; count = sizeof(kSegs3) / sizeof(kSegs3[0]); break;
        case '4': segs = kSegs4; count = sizeof(kSegs4) / sizeof(kSegs4[0]); break;
        case '5': segs = kSegs5; count = sizeof(kSegs5) / sizeof(kSegs5[0]); break;
        case '6': segs = kSegs6; count = sizeof(kSegs6) / sizeof(kSegs6[0]); break;
        case '7': segs = kSegs7; count = sizeof(kSegs7) / sizeof(kSegs7[0]); break;
        case '8': segs = kSegs8; count = sizeof(kSegs8) / sizeof(kSegs8[0]); break;
        case '9': segs = kSegs9; count = sizeof(kSegs9) / sizeof(kSegs9[0]); break;
        case 'R': segs = kSegsR; count = sizeof(kSegsR) / sizeof(kSegsR[0]); break;
        case 'E': segs = kSegsE; count = sizeof(kSegsE) / sizeof(kSegsE[0]); break;
        case 'F': segs = kSegsF; count = sizeof(kSegsF) / sizeof(kSegsF[0]); break;
        case 'P': segs = kSegsP; count = sizeof(kSegsP) / sizeof(kSegsP[0]); break;
        case 'X': segs = kSegsX; count = sizeof(kSegsX) / sizeof(kSegsX[0]); break;
        case ':': segs = kSegsColon; count = sizeof(kSegsColon) / sizeof(kSegsColon[0]); break;
        default: return;
    }

    const float invW = 2.0f / static_cast<float>(std::max(1u, vpW));
    const float invH = 2.0f / static_cast<float>(std::max(1u, vpH));
    for (size_t i = 0; i < count; ++i) {
        const float px0 = x + segs[i].x0 * w;
        const float py0 = y + segs[i].y0 * h;
        const float px1 = x + segs[i].x1 * w;
        const float py1 = y + segs[i].y1 * h;
        out.push_back(Vertex{
            {px0 * invW - 1.0f, py0 * invH - 1.0f, 0.0f},
            {color[0], color[1], color[2], color[3]}
        });
        out.push_back(Vertex{
            {px1 * invW - 1.0f, py1 * invH - 1.0f, 0.0f},
            {color[0], color[1], color[2], color[3]}
        });
    }
}

void appendRefractionHud(TessellatedFrameGeometry& geom,
                         uint32_t vpW,
                         uint32_t vpH,
                         int refractionPixels) {
    if (vpW < 120u || vpH < 40u) {
        return;
    }
    geom.hudFirstVertex = static_cast<uint32_t>(geom.vertices.size());

    char text[32];
    std::snprintf(text, sizeof(text), "REFR: %d PX", refractionPixels);

    const float glyphW = 6.0f;
    const float glyphH = 10.0f;
    const float advance = 9.0f;
    float cursorX = 14.0f;
    const float topY = static_cast<float>(vpH) - 22.0f;
    const std::array<float, 4> color = {0.78f, 0.84f, 0.92f, 0.65f};

    for (size_t i = 0; text[i] != '\0'; ++i) {
        appendHudGlyph(text[i], cursorX, topY, glyphW, glyphH, vpW, vpH, color, geom.vertices);
        cursorX += (text[i] == ':') ? (advance * 0.65f) : advance;
    }

    geom.hudVertexCount = static_cast<uint32_t>(geom.vertices.size()) - geom.hudFirstVertex;
}

TessellatedFrameGeometry tessellateScene(const SceneNurbsModel& model,
                                         Quat orientation,
                                         double panX,
                                         double panY,
                                         double zoom,
                                         uint32_t width,
                                         uint32_t height,
                                         bool wireframe,
                                         bool adaptive,
                                         bool showControlPolygon) {
    TessellationContext ctx;
    ctx.rot = mat3FromQuat(orientation);
    ctx.panX = panX;
    ctx.panY = panY;
    ctx.proj = computeProjectionParams(width, height, zoom);
    ctx.width = std::max(1u, width);
    ctx.height = std::max(1u, height);
    ctx.adaptive = adaptive;

    TessellatedFrameGeometry geom;
    geom.vertices.reserve(2048);

    // 1. Curvas NURBS das letras "M" e "V" (z = +0.25)
    geom.mvFirstVertex = 0;
    for (const auto& span : model.mSpans) {
        tessellateBezierLineRecursive(span, ctx, 0, geom.vertices);
    }
    for (const auto& span : model.vSpans) {
        tessellateBezierLineRecursive(span, ctx, 0, geom.vertices);
    }
    geom.mvVertexCount = static_cast<uint32_t>(geom.vertices.size());

    // 2. Triangulo curvo NURBS a frente (z = -0.25)
    geom.triFirstVertex = static_cast<uint32_t>(geom.vertices.size());
    if (wireframe) {
        for (const auto& span : model.triSpans) {
            tessellateBezierLineRecursive(span, ctx, 0, geom.vertices);
        }
    } else {
        const ViewPoint centroidVp = makeViewPoint(
            model.triCentroid, model.triCentroidColor,
            ctx.rot, ctx.panX, ctx.panY, ctx.proj
        );
        for (const auto& span : model.triSpans) {
            tessellateBezierFilledFanRecursive(span, centroidVp, ctx, 0, geom.vertices);
        }
    }
    geom.triVertexCount = static_cast<uint32_t>(geom.vertices.size()) - geom.triFirstVertex;

    // 3. Poligono de controle NURBS opcional (tecla P)
    geom.ctrlFirstVertex = static_cast<uint32_t>(geom.vertices.size());
    if (showControlPolygon) {
        appendControlPolygon(model.mCurve, ctx.rot, ctx.panX, ctx.panY, ctx.proj, geom.vertices);
        appendControlPolygon(model.vCurve, ctx.rot, ctx.panX, ctx.panY, ctx.proj, geom.vertices);
        appendControlPolygon(model.triCurve, ctx.rot, ctx.panX, ctx.panY, ctx.proj, geom.vertices);
    }
    geom.ctrlVertexCount = static_cast<uint32_t>(geom.vertices.size()) - geom.ctrlFirstVertex;

    // 4. Indicador grafico do vertice A da letra "V"
    geom.markerFirstVertex = static_cast<uint32_t>(geom.vertices.size());
    geom.vertexABehind = appendVertexAMarker(model, orientation, ctx, zoom, geom.vertices);
    geom.markerVertexCount = static_cast<uint32_t>(geom.vertices.size()) - geom.markerFirstVertex;

    geom.curveSegmentCount = ctx.segmentCount;
    return geom;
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
        minKeycode_ = setup->min_keycode;
        maxKeycode_ = setup->max_keycode;
        refreshKeyboardMapping();

        xcb_screen_iterator_t iter = xcb_setup_roots_iterator(setup);
        for (int i = 0; i < screenIdx; ++i) {
            xcb_screen_next(&iter);
        }
        xcb_screen_t* screen = iter.data;

        window_ = xcb_generate_id(connection_);
        const uint32_t valueMask = XCB_CW_BACK_PIXEL | XCB_CW_EVENT_MASK;
        const uint32_t valueList[] = {
            screen->black_pixel,
            XCB_EVENT_MASK_EXPOSURE |
                XCB_EVENT_MASK_STRUCTURE_NOTIFY |
                XCB_EVENT_MASK_KEY_PRESS |
                XCB_EVENT_MASK_KEY_RELEASE |
                XCB_EVENT_MASK_BUTTON_PRESS |
                XCB_EVENT_MASK_BUTTON_RELEASE |
                XCB_EVENT_MASK_POINTER_MOTION |
                XCB_EVENT_MASK_ENTER_WINDOW |
                XCB_EVENT_MASK_LEAVE_WINDOW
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

        setTitle(title);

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

    void setTitle(const std::string& title) {
        if (title == currentTitle_) {
            return;
        }
        currentTitle_ = title;
        xcb_change_property(
            connection_,
            XCB_PROP_MODE_REPLACE,
            window_,
            XCB_ATOM_WM_NAME,
            XCB_ATOM_STRING,
            8,
            static_cast<uint32_t>(title.size()),
            title.c_str()
        );
        xcb_flush(connection_);
    }

    void pollEvents() {
        input_.leftPressed = false;
        input_.rightPressed = false;
        input_.middlePressed = false;
        input_.scrollDelta = 0;
        input_.refractionDelta = 0;
        input_.toggleAutoRotate = false;
        input_.toggleWireframe = false;
        input_.toggleAdaptive = false;
        input_.toggleControlPoly = false;
        input_.cycleColor = false;
        input_.resetView = false;

        std::vector<xcb_generic_event_t*> events;
        while (xcb_generic_event_t* event = xcb_poll_for_event(connection_)) {
            events.push_back(event);
        }

        for (size_t i = 0; i < events.size(); ++i) {
            xcb_generic_event_t* event = events[i];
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
                case XCB_MAPPING_NOTIFY: {
                    auto* mn = reinterpret_cast<xcb_mapping_notify_event_t*>(event);
                    if (mn->request == XCB_MAPPING_KEYBOARD) {
                        refreshKeyboardMapping();
                    }
                    break;
                }
                case XCB_MOTION_NOTIFY: {
                    auto* motion = reinterpret_cast<xcb_motion_notify_event_t*>(event);
                    input_.mouseX = static_cast<float>(motion->event_x);
                    input_.mouseY = static_cast<float>(motion->event_y);
                    input_.mouseInside = true;
                    input_.ctrlDown = (motion->state & XCB_MOD_MASK_CONTROL) != 0;
                    input_.shiftDown = (motion->state & XCB_MOD_MASK_SHIFT) != 0;
                    break;
                }
                case XCB_ENTER_NOTIFY: {
                    auto* enter = reinterpret_cast<xcb_enter_notify_event_t*>(event);
                    input_.mouseX = static_cast<float>(enter->event_x);
                    input_.mouseY = static_cast<float>(enter->event_y);
                    input_.mouseInside = true;
                    input_.ctrlDown = (enter->state & XCB_MOD_MASK_CONTROL) != 0;
                    input_.shiftDown = (enter->state & XCB_MOD_MASK_SHIFT) != 0;
                    break;
                }
                case XCB_LEAVE_NOTIFY: {
                    input_.mouseInside = false;
                    break;
                }
                case XCB_BUTTON_PRESS: {
                    auto* bp = reinterpret_cast<xcb_button_press_event_t*>(event);
                    input_.mouseX = static_cast<float>(bp->event_x);
                    input_.mouseY = static_cast<float>(bp->event_y);
                    input_.mouseInside = true;
                    input_.ctrlDown = (bp->state & XCB_MOD_MASK_CONTROL) != 0;
                    input_.shiftDown = (bp->state & XCB_MOD_MASK_SHIFT) != 0;
                    if (bp->detail == 1) {
                        if (!input_.leftDown) {
                            input_.leftPressed = true;
                        }
                        input_.leftDown = true;
                    } else if (bp->detail == 2) {
                        input_.middlePressed = true;
                    } else if (bp->detail == 3) {
                        if (!input_.rightDown) {
                            input_.rightPressed = true;
                        }
                        input_.rightDown = true;
                    } else if (bp->detail == 4) {
                        input_.scrollDelta += 1;
                    } else if (bp->detail == 5) {
                        input_.scrollDelta -= 1;
                    }
                    break;
                }
                case XCB_BUTTON_RELEASE: {
                    auto* br = reinterpret_cast<xcb_button_release_event_t*>(event);
                    input_.ctrlDown = (br->state & XCB_MOD_MASK_CONTROL) != 0;
                    input_.shiftDown = (br->state & XCB_MOD_MASK_SHIFT) != 0;
                    if (br->detail == 1) {
                        input_.leftDown = false;
                    } else if (br->detail == 3) {
                        input_.rightDown = false;
                    }
                    break;
                }
                case XCB_KEY_PRESS:
                case XCB_KEY_RELEASE: {
                    auto* keyEv = reinterpret_cast<xcb_key_press_event_t*>(event);
                    const bool isPress = (type == XCB_KEY_PRESS);

                    // Ignora par KeyRelease/KeyPress de auto-repeat do X11.
                    bool isAutoRepeat = false;
                    if (!isPress && i + 1 < events.size()) {
                        const uint8_t nextType = events[i + 1]->response_type & ~0x80;
                        if (nextType == XCB_KEY_PRESS) {
                            auto* nextKey = reinterpret_cast<xcb_key_press_event_t*>(events[i + 1]);
                            if (nextKey->detail == keyEv->detail && nextKey->time == keyEv->time) {
                                break;
                            }
                        }
                    } else if (isPress && i > 0) {
                        const uint8_t prevType = events[i - 1]->response_type & ~0x80;
                        if (prevType == XCB_KEY_RELEASE) {
                            auto* prevKey = reinterpret_cast<xcb_key_release_event_t*>(events[i - 1]);
                            if (prevKey->detail == keyEv->detail && prevKey->time == keyEv->time) {
                                isAutoRepeat = true;
                            }
                        }
                    }

                    input_.ctrlDown = (keyEv->state & XCB_MOD_MASK_CONTROL) != 0;
                    input_.shiftDown = (keyEv->state & XCB_MOD_MASK_SHIFT) != 0;
                    handleKeyEvent(keyEv->detail, keyEv->state, isPress, isAutoRepeat);
                    break;
                }
                default:
                    break;
            }
        }

        for (xcb_generic_event_t* event : events) {
            std::free(event);
        }
    }

    xcb_connection_t* connection() const { return connection_; }
    xcb_window_t handle() const { return window_; }
    uint32_t width() const { return width_; }
    uint32_t height() const { return height_; }
    const InputState& input() const { return input_; }
    bool shouldClose() const { return shouldClose_ || gShouldQuit != 0; }
    bool consumeResized() {
        const bool was = resized_;
        resized_ = false;
        return was;
    }

private:
    void refreshKeyboardMapping() {
        if (maxKeycode_ < minKeycode_) {
            return;
        }
        const uint8_t count = static_cast<uint8_t>(maxKeycode_ - minKeycode_ + 1);
        const xcb_get_keyboard_mapping_cookie_t cookie =
            xcb_get_keyboard_mapping(connection_, minKeycode_, count);
        xcb_get_keyboard_mapping_reply_t* reply =
            xcb_get_keyboard_mapping_reply(connection_, cookie, nullptr);
        if (!reply) {
            return;
        }
        keysymsPerKeycode_ = reply->keysyms_per_keycode;
        const xcb_keysym_t* syms = xcb_get_keyboard_mapping_keysyms(reply);
        keysyms_.assign(syms, syms + static_cast<size_t>(count) * keysymsPerKeycode_);
        std::free(reply);
    }

    xcb_keysym_t keycodeToKeysym(xcb_keycode_t keycode, uint16_t state) const {
        if (keysyms_.empty() || keysymsPerKeycode_ == 0 ||
            keycode < minKeycode_ || keycode > maxKeycode_) {
            return XCB_NO_SYMBOL;
        }
        const size_t base =
            static_cast<size_t>(keycode - minKeycode_) * keysymsPerKeycode_;
        const bool shifted = (state & XCB_MOD_MASK_SHIFT) != 0;
        xcb_keysym_t sym = XCB_NO_SYMBOL;
        if (shifted && keysymsPerKeycode_ > 1) {
            sym = keysyms_[base + 1];
        }
        if (sym == XCB_NO_SYMBOL) {
            sym = keysyms_[base];
        }
        if (sym >= XK_A && sym <= XK_Z) {
            sym = sym - XK_A + XK_a;
        }
        return sym;
    }

    void handleKeyEvent(xcb_keycode_t keycode, uint16_t state, bool isPress, bool isAutoRepeat) {
        const xcb_keysym_t sym = keycodeToKeysym(keycode, state);
        if (sym == XK_Escape || keycode == 9) {
            if (isPress) {
                shouldClose_ = true;
            }
            return;
        }

        switch (sym) {
            case XK_Left:
                if (isPress) {
                    input_.refractionDelta -= 1;
                }
                break;
            case XK_a:
                input_.yawLeft = isPress;
                break;
            case XK_Right:
                if (isPress) {
                    input_.refractionDelta += 1;
                }
                break;
            case XK_d:
                input_.yawRight = isPress;
                break;
            case XK_Up:
            case XK_w:
                input_.pitchUp = isPress;
                break;
            case XK_Down:
            case XK_s:
                input_.pitchDown = isPress;
                break;
            case XK_q:
                input_.rollCCW = isPress;
                break;
            case XK_e:
                input_.rollCW = isPress;
                break;
            case XK_plus:
            case XK_equal:
            case XK_KP_Add:
                input_.zoomIn = isPress;
                break;
            case XK_minus:
            case XK_underscore:
            case XK_KP_Subtract:
                input_.zoomOut = isPress;
                break;
            case XK_bracketright:
            case XK_braceright:
            case XK_x:
                input_.alphaUp = isPress;
                break;
            case XK_bracketleft:
            case XK_braceleft:
            case XK_z:
                input_.alphaDown = isPress;
                break;
            case XK_space:
                if (isPress && !isAutoRepeat) {
                    input_.toggleAutoRotate = true;
                }
                break;
            case XK_f:
                if (isPress && !isAutoRepeat) {
                    input_.toggleWireframe = true;
                }
                break;
            case XK_t:
                if (isPress && !isAutoRepeat) {
                    input_.toggleAdaptive = true;
                }
                break;
            case XK_p:
                if (isPress && !isAutoRepeat) {
                    input_.toggleControlPoly = true;
                }
                break;
            case XK_Shift_L:
            case XK_Shift_R:
                input_.shiftDown = isPress;
                break;
            case XK_c:
                if (isPress && !isAutoRepeat) {
                    input_.cycleColor = true;
                }
                break;
            case XK_r:
                if (isPress && !isAutoRepeat) {
                    input_.resetView = true;
                }
                break;
            default:
                break;
        }
    }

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
    xcb_keycode_t minKeycode_ = 8;
    xcb_keycode_t maxKeycode_ = 255;
    uint8_t keysymsPerKeycode_ = 0;
    std::vector<xcb_keysym_t> keysyms_;
    uint32_t width_ = 0;
    uint32_t height_ = 0;
    bool shouldClose_ = false;
    bool resized_ = false;
    std::string currentTitle_;
    InputState input_{};
};

class HelloTriangleApp {
public:
    void run() {
        window_ = std::make_unique<XcbWindow>(
            kInitialWidth, kInitialHeight, "Vulkan 1.4 - Hello NURBS (Triangulo, M & V)");
        printControls();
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
        {
            PipelineOptions lineOpts;
            lineOpts.topology = vk::PrimitiveTopology::eLineList;
            lineOpts.lineWidth = lineWidth_;
            linePipeline_ = createGraphicsPipeline(lineOpts);
        }
        {
            PipelineOptions mvOutOpts;
            mvOutOpts.topology = vk::PrimitiveTopology::eLineList;
            mvOutOpts.depthTest = true;
            mvOutOpts.depthWrite = false;
            mvOutOpts.depthCompareOp = vk::CompareOp::eLess;
            mvOutOpts.lineWidth = thickLineWidth_;
            mvOutsideLinePipeline_ = createGraphicsPipeline(mvOutOpts);
        }
        {
            PipelineOptions mvBehindOpts;
            mvBehindOpts.topology = vk::PrimitiveTopology::eLineList;
            mvBehindOpts.depthTest = true;
            mvBehindOpts.depthWrite = false;
            mvBehindOpts.depthCompareOp = vk::CompareOp::eGreaterOrEqual;
            mvBehindOpts.stencilTest = true;
            mvBehindOpts.stencilCompareOp = vk::CompareOp::eEqual;
            mvBehindOpts.stencilPassOp = vk::StencilOp::eKeep;
            mvBehindOpts.stencilReference = 1;
            mvBehindOpts.stencilWriteMask = 0x00;
            mvBehindOpts.lineWidth = lineWidth_;
            mvBehindLinePipeline_ = createGraphicsPipeline(mvBehindOpts);
        }
        {
            PipelineOptions triOpts;
            triOpts.transparent = true;
            triOpts.topology = vk::PrimitiveTopology::eTriangleList;
            triOpts.depthTest = true;
            triOpts.depthWrite = true;
            triOpts.depthCompareOp = vk::CompareOp::eLess;
            triOpts.stencilTest = true;
            triOpts.stencilCompareOp = vk::CompareOp::eAlways;
            triOpts.stencilPassOp = vk::StencilOp::eReplace;
            triOpts.stencilReference = 1;
            triOpts.stencilWriteMask = 0xFF;
            triOpts.lineWidth = lineWidth_;
            trianglePipeline_ = createGraphicsPipeline(triOpts);
        }
        {
            PipelineOptions markerOpts;
            markerOpts.topology = vk::PrimitiveTopology::eTriangleList;
            markerOpts.depthTest = false;
            markerOpts.depthWrite = false;
            markerOpts.lineWidth = lineWidth_;
            markerPipeline_ = createGraphicsPipeline(markerOpts);
        }
        {
            PipelineOptions hudOpts;
            hudOpts.transparent = true;
            hudOpts.topology = vk::PrimitiveTopology::eLineList;
            hudOpts.depthTest = false;
            hudOpts.depthWrite = false;
            hudOpts.lineWidth = 1.0f;
            hudLinePipeline_ = createGraphicsPipeline(hudOpts);
        }
        sceneModel_ = buildSceneNurbsModel();
        initDynamicVertexBuffers();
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
                2.5f,
                physProps.limits.lineWidthRange[0],
                physProps.limits.lineWidthRange[1]
            );
            thickLineWidth_ = std::clamp(
                6.0f,
                physProps.limits.lineWidthRange[0],
                physProps.limits.lineWidthRange[1]
            );
        } else {
            lineWidth_ = 1.0f;
            thickLineWidth_ = 1.0f;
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
            vk::Format::eD32SfloatS8Uint,
            vk::Format::eD24UnormS8Uint,
            vk::Format::eD16UnormS8Uint
        };
        for (vk::Format fmt : candidates) {
            const auto props = physicalDevice_.getFormatProperties(fmt);
            if ((props.optimalTilingFeatures & vk::FormatFeatureFlagBits::eDepthStencilAttachment) ==
                vk::FormatFeatureFlagBits::eDepthStencilAttachment) {
                return fmt;
            }
        }
        throw std::runtime_error("Nenhum formato de depth+stencil buffer suportado encontrado.");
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
            vk::ImageSubresourceRange(
                vk::ImageAspectFlagBits::eDepth | vk::ImageAspectFlagBits::eStencil,
                0, 1, 0, 1
            )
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
            vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment,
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

    struct PipelineOptions {
        bool transparent = false;
        vk::PrimitiveTopology topology = vk::PrimitiveTopology::eTriangleList;
        bool depthTest = true;
        bool depthWrite = true;
        vk::CompareOp depthCompareOp = vk::CompareOp::eLess;
        bool stencilTest = false;
        vk::CompareOp stencilCompareOp = vk::CompareOp::eAlways;
        vk::StencilOp stencilPassOp = vk::StencilOp::eKeep;
        uint32_t stencilReference = 0;
        uint32_t stencilCompareMask = 0xFF;
        uint32_t stencilWriteMask = 0xFF;
        float lineWidth = 1.0f;
    };

    vk::Pipeline createGraphicsPipeline(const PipelineOptions& opts) {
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
            {}, opts.topology, VK_FALSE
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
            opts.lineWidth
        );

        vk::PipelineMultisampleStateCreateInfo multisampling({}, vk::SampleCountFlagBits::e1);

        vk::StencilOpState stencilState(
            vk::StencilOp::eKeep,
            opts.stencilPassOp,
            vk::StencilOp::eKeep,
            opts.stencilCompareOp,
            opts.stencilCompareMask,
            opts.stencilWriteMask,
            opts.stencilReference
        );

        vk::PipelineDepthStencilStateCreateInfo depthStencil(
            {},
            opts.depthTest ? VK_TRUE : VK_FALSE,
            opts.depthWrite ? VK_TRUE : VK_FALSE,
            opts.depthCompareOp,
            VK_FALSE,
            opts.stencilTest ? VK_TRUE : VK_FALSE,
            stencilState,
            stencilState
        );

        vk::PipelineColorBlendAttachmentState colorBlendAttachment;
        colorBlendAttachment.setColorWriteMask(
            vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG |
            vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA
        );
        if (opts.transparent) {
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
            0, 1, &swapchainFormat_, depthFormat_, depthFormat_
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

    void initDynamicVertexBuffers() {
        vertexBuffers_.resize(kMaxFramesInFlight);
        vertexBufferMemories_.resize(kMaxFramesInFlight);
        vertexBufferMapped_.resize(kMaxFramesInFlight, nullptr);
        vertexBufferCapacities_.resize(kMaxFramesInFlight, 0);
        constexpr vk::DeviceSize kInitialBytes = 4096 * sizeof(Vertex);
        for (uint32_t i = 0; i < kMaxFramesInFlight; ++i) {
            ensureVertexBufferCapacity(i, kInitialBytes);
        }
    }

    void destroyFrameVertexBuffer(uint32_t frameIndex) {
        if (vertexBufferMapped_[frameIndex]) {
            device_.unmapMemory(vertexBufferMemories_[frameIndex]);
            vertexBufferMapped_[frameIndex] = nullptr;
        }
        if (vertexBuffers_[frameIndex]) {
            device_.destroyBuffer(vertexBuffers_[frameIndex]);
            vertexBuffers_[frameIndex] = nullptr;
        }
        if (vertexBufferMemories_[frameIndex]) {
            device_.freeMemory(vertexBufferMemories_[frameIndex]);
            vertexBufferMemories_[frameIndex] = nullptr;
        }
        vertexBufferCapacities_[frameIndex] = 0;
    }

    void ensureVertexBufferCapacity(uint32_t frameIndex, vk::DeviceSize requiredBytes) {
        if (requiredBytes <= vertexBufferCapacities_[frameIndex]) {
            return;
        }
        destroyFrameVertexBuffer(frameIndex);

        const vk::DeviceSize allocBytes = std::max(
            requiredBytes,
            std::max<vk::DeviceSize>(4096 * sizeof(Vertex), requiredBytes * 2)
        );
        vk::BufferCreateInfo bufferInfo(
            {}, allocBytes, vk::BufferUsageFlagBits::eVertexBuffer, vk::SharingMode::eExclusive
        );
        vertexBuffers_[frameIndex] = device_.createBuffer(bufferInfo);

        const auto memReq = device_.getBufferMemoryRequirements(vertexBuffers_[frameIndex]);
        vk::MemoryAllocateInfo allocInfo(
            memReq.size,
            findMemoryType(
                memReq.memoryTypeBits,
                vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent
            )
        );
        vertexBufferMemories_[frameIndex] = device_.allocateMemory(allocInfo);
        device_.bindBufferMemory(vertexBuffers_[frameIndex], vertexBufferMemories_[frameIndex], 0);
        vertexBufferMapped_[frameIndex] = device_.mapMemory(vertexBufferMemories_[frameIndex], 0, allocBytes);
        vertexBufferCapacities_[frameIndex] = allocBytes;
    }

    void uploadFrameVertices(uint32_t frameIndex, const std::vector<Vertex>& vertices) {
        if (vertices.empty()) {
            return;
        }
        const vk::DeviceSize bytes = vertices.size() * sizeof(Vertex);
        ensureVertexBufferCapacity(frameIndex, bytes);
        std::memcpy(vertexBufferMapped_[frameIndex], vertices.data(), static_cast<size_t>(bytes));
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

    struct ViewportRenderData {
        vk::Rect2D rect{};
        TessellatedFrameGeometry geom{};
        uint32_t baseVertex = 0;
        Mat4 mvp{};
        bool clearSubBackground = false;
    };

    std::array<vk::Rect2D, 4> computeViewportRects() const {
        const uint32_t totalW = std::max(1u, swapchainExtent_.width);
        const uint32_t totalH = std::max(1u, swapchainExtent_.height);
        const uint32_t gap = (totalW > 20u && totalH > 20u) ? 2u : 0u;

        const uint32_t mainW = std::max(1u, (totalW * 72u) / 100u);
        const uint32_t sideX = std::min(totalW - 1u, mainW + gap);
        const uint32_t sideW = std::max(1u, totalW - sideX);

        const uint32_t availH = (totalH > 2u * gap) ? (totalH - 2u * gap) : totalH;
        const uint32_t cellH = std::max(1u, availH / 3u);
        const uint32_t y1 = std::min(totalH - 1u, cellH + gap);
        const uint32_t y2 = std::min(totalH - 1u, 2u * (cellH + gap));
        const uint32_t lastH = std::max(1u, totalH - y2);

        return {{
            vk::Rect2D({0, 0}, {mainW, totalH}),
            vk::Rect2D({static_cast<int32_t>(sideX), 0}, {sideW, cellH}),
            vk::Rect2D({static_cast<int32_t>(sideX), static_cast<int32_t>(y1)}, {sideW, cellH}),
            vk::Rect2D({static_cast<int32_t>(sideX), static_cast<int32_t>(y2)}, {sideW, lastH})
        }};
    }

    Mat4 buildMvpMatrix(uint32_t width, uint32_t height) const {
        const ProjectionParams projParams = computeProjectionParams(
            width, height, view_.zoom
        );
        return mat4PerspectiveTranslateZ(
            projParams.fx, projParams.fy, kNearZ, kFarZ, projParams.camDist
        );
    }

    void recordCommandBuffer(vk::CommandBuffer cmd,
                             uint32_t imageIndex,
                             uint32_t frameIndex,
                             const std::array<ViewportRenderData, 4>& views,
                             bool hasVertices) const {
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
            vk::ImageAspectFlagBits::eDepth | vk::ImageAspectFlagBits::eStencil,
            vk::PipelineStageFlagBits2::eEarlyFragmentTests | vk::PipelineStageFlagBits2::eLateFragmentTests,
            vk::AccessFlagBits2::eNone,
            vk::PipelineStageFlagBits2::eEarlyFragmentTests | vk::PipelineStageFlagBits2::eLateFragmentTests,
            vk::AccessFlagBits2::eDepthStencilAttachmentRead | vk::AccessFlagBits2::eDepthStencilAttachmentWrite,
            vk::ImageLayout::eUndefined,
            vk::ImageLayout::eDepthStencilAttachmentOptimal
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
            .setImageLayout(vk::ImageLayout::eDepthStencilAttachmentOptimal)
            .setLoadOp(vk::AttachmentLoadOp::eClear)
            .setStoreOp(vk::AttachmentStoreOp::eDontCare)
            .setClearValue(vk::ClearDepthStencilValue(1.0f, 0));

        vk::RenderingAttachmentInfo stencilAttachment;
        stencilAttachment
            .setImageView(depthImageView_)
            .setImageLayout(vk::ImageLayout::eDepthStencilAttachmentOptimal)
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
            &stencilAttachment
        );

        cmd.beginRendering(renderingInfo);

        const vk::ShaderStageFlags pushStages =
            vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment;

        if (hasVertices) {
            const vk::DeviceSize offset = 0;
            cmd.bindVertexBuffers(0, 1, &vertexBuffers_[frameIndex], &offset);
        }

        for (const auto& vpData : views) {
            if (vpData.clearSubBackground) {
                vk::ClearAttachment clearColor(
                    vk::ImageAspectFlagBits::eColor,
                    0,
                    vk::ClearColorValue(0.036f, 0.045f, 0.075f, 1.0f)
                );
                vk::ClearRect clearRect(vpData.rect, 0, 1);
                cmd.clearAttachments(1, &clearColor, 1, &clearRect);
            }

            vk::Viewport viewport(
                static_cast<float>(vpData.rect.offset.x),
                static_cast<float>(vpData.rect.offset.y),
                static_cast<float>(vpData.rect.extent.width),
                static_cast<float>(vpData.rect.extent.height),
                0.0f, 1.0f
            );
            cmd.setViewport(0, 1, &viewport);
            cmd.setScissor(0, 1, &vpData.rect);

            const auto& geom = vpData.geom;
            const uint32_t base = vpData.baseVertex;

            PushConstants basePc{};
            basePc.mvp = vpData.mvp.m;
            basePc.alphaOverride = -1.0f;
            basePc.highlight = 0.0f;
            basePc.hueShift = 0.0f;
            basePc.offsetNdcX = 0.0f;
            basePc.colorOverride = {0.0f, 0.0f, 0.0f, 0.0f};

            // 1. Triangulo curvo NURBS como lente NPR de vidro fume (z = -0.25 no espaco do modelo)
            //    Grava profundidade e stencil = 1 para mascarar as partes das letras atras da lente.
            if (geom.triVertexCount > 0) {
                PushConstants triPc{};
                triPc.mvp = vpData.mvp.m;
                triPc.alphaOverride = view_.alpha;
                triPc.highlight = 0.0f;
                triPc.hueShift = 0.0f;
                triPc.offsetNdcX = 0.0f;
                triPc.colorOverride = {0.0f, 0.0f, 0.0f, 0.0f};
                cmd.pushConstants(pipelineLayout_, pushStages, 0, sizeof(PushConstants), &triPc);

                cmd.bindPipeline(
                    vk::PipelineBindPoint::eGraphics,
                    view_.wireframe ? linePipeline_ : trianglePipeline_
                );
                cmd.draw(geom.triVertexCount, 1, base + geom.triFirstVertex, 0);
            }

            // 2. Curvas NURBS das letras "M" e "V" (z = +0.25 no espaco do modelo)
            //    2a. Partes NAO atras do triangulo (fora ou na frente): linha mais grossa, cor original.
            if (geom.mvVertexCount > 0) {
                cmd.pushConstants(pipelineLayout_, pushStages, 0, sizeof(PushConstants), &basePc);
                cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, mvOutsideLinePipeline_);
                cmd.draw(geom.mvVertexCount, 1, base + geom.mvFirstVertex, 0);

                // 2b. Partes ATRAS do triangulo (stencil == 1 e depth >= z_tri):
                //     azul escuro, deslocadas N pixels para a esquerda, linha normal.
                if (!view_.wireframe) {
                    PushConstants behindPc = basePc;
                    behindPc.offsetNdcX = -2.0f * static_cast<float>(view_.refractionPixels) /
                        static_cast<float>(std::max(1u, vpData.rect.extent.width));
                    behindPc.colorOverride = {0.07f, 0.20f, 0.58f, 1.0f};
                    cmd.pushConstants(pipelineLayout_, pushStages, 0, sizeof(PushConstants), &behindPc);
                    cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, mvBehindLinePipeline_);
                    cmd.draw(geom.mvVertexCount, 1, base + geom.mvFirstVertex, 0);
                }
            }

            // 3. Poligono de controle NURBS opcional (tecla P)
            if (geom.ctrlVertexCount > 0) {
                cmd.pushConstants(pipelineLayout_, pushStages, 0, sizeof(PushConstants), &basePc);
                cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, linePipeline_);
                cmd.draw(geom.ctrlVertexCount, 1, base + geom.ctrlFirstVertex, 0);
            }

            // 4. Indicador grafico do vertice A
            if (geom.markerVertexCount > 0) {
                PushConstants markerPc = basePc;
                if (!view_.wireframe && geom.vertexABehind) {
                    markerPc.offsetNdcX = -2.0f * static_cast<float>(view_.refractionPixels) /
                        static_cast<float>(std::max(1u, vpData.rect.extent.width));
                }
                cmd.pushConstants(pipelineLayout_, pushStages, 0, sizeof(PushConstants), &markerPc);
                cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, markerPipeline_);
                cmd.draw(geom.markerVertexCount, 1, base + geom.markerFirstVertex, 0);
            }

            // 5. Indicador discreto na tela da magnitude da refracao (em pixels)
            if (geom.hudVertexCount > 0) {
                PushConstants hudPc{};
                hudPc.mvp = {{
                    1.0f, 0.0f, 0.0f, 0.0f,
                    0.0f, 1.0f, 0.0f, 0.0f,
                    0.0f, 0.0f, 1.0f, 0.0f,
                    0.0f, 0.0f, 0.0f, 1.0f
                }};
                hudPc.alphaOverride = -1.0f;
                hudPc.highlight = 0.0f;
                hudPc.hueShift = 0.0f;
                hudPc.offsetNdcX = 0.0f;
                hudPc.colorOverride = {0.0f, 0.0f, 0.0f, 0.0f};
                cmd.pushConstants(pipelineLayout_, pushStages, 0, sizeof(PushConstants), &hudPc);
                cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, hudLinePipeline_);
                cmd.draw(geom.hudVertexCount, 1, base + geom.hudFirstVertex, 0);
            }
        }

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

        constexpr double kPi = 3.14159265358979323846;
        constexpr double kHalfPi = 0.5 * kPi;
        const std::array<Quat, 4> viewOffsets = {{
            Quat{},                                                   // Principal
            quatFromAxisAngle(1.0, 0.0, 0.0, kHalfPi),                // Top view
            quatFromAxisAngle(0.0, 1.0, 0.0, kPi),                    // Back view
            quatFromAxisAngle(0.0, 1.0, 0.0, kHalfPi)                 // Side view (right)
        }};
        const std::array<vk::Rect2D, 4> rects = computeViewportRects();
        std::array<ViewportRenderData, 4> views{};
        std::vector<Vertex> allVertices;

        for (size_t i = 0; i < 4; ++i) {
            views[i].rect = rects[i];
            views[i].clearSubBackground = (i > 0);
            views[i].baseVertex = static_cast<uint32_t>(allVertices.size());

            const Quat viewOrientation = normalizeQuat(mulQuat(viewOffsets[i], view_.orientation));
            views[i].geom = tessellateScene(
                sceneModel_,
                viewOrientation,
                view_.panX,
                view_.panY,
                view_.zoom,
                rects[i].extent.width,
                rects[i].extent.height,
                view_.wireframe,
                view_.adaptive,
                view_.showControlPolygon
            );
            views[i].mvp = buildMvpMatrix(rects[i].extent.width, rects[i].extent.height);
            if (i == 0) {
                appendRefractionHud(
                    views[i].geom,
                    rects[i].extent.width,
                    rects[i].extent.height,
                    view_.refractionPixels
                );
            }
            allVertices.insert(
                allVertices.end(),
                views[i].geom.vertices.begin(),
                views[i].geom.vertices.end()
            );
        }

        lastCurveSegmentCount_ = views[0].geom.curveSegmentCount;
        uploadFrameVertices(currentFrame_, allVertices);

        const vk::CommandBuffer cmd = commandBuffers_[currentFrame_];
        cmd.reset();
        recordCommandBuffer(cmd, imageIndex, currentFrame_, views, !allVertices.empty());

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

    static void printControls() {
        std::cout
            << "Controles (Rotacao 3D + Zoom Infinito + Splines NURBS Adaptativas):\n"
            << "  Mouse (arrastar esq.)        : rotacao 3D livre (trackball: yaw / pitch)\n"
            << "  Shift + arrastar esq.        : pan 2D na vista\n"
            << "  Mouse (arrastar dir.)        : zoom infinito suave no ponto clicado\n"
            << "  Mouse (scroll) ou + / -      : zoom in / zoom out infinito no cursor\n"
            << "  Ctrl + scroll / [ ] ou Z / X : altera opacidade do triangulo\n"
            << "  Mouse (meio) ou R            : reseta rotacao 3D, zoom, pan, opacidade e cor\n"
            << "  Setas Esq. / Dir.            : diminui / aumenta refracao (px)\n"
            << "  Setas Cima / Baixo ou W/A/S/D: rotacao 3D suave (pitch / yaw)\n"
            << "  Q / E                        : rotacao no eixo Z (roll)\n"
            << "  Espaco                       : liga / desliga rotacao 3D automatica\n"
            << "  F                            : alterna preenchido / wireframe\n"
            << "  T                            : alterna subdivisao adaptativa / fixa\n"
            << "  P                            : exibe / oculta poligono de controle NURBS\n"
            << "  C                            : alterna esquema de cores\n"
            << "  Esc                          : sair\n";
    }

    void resetViewState() {
        view_ = ViewState{};
    }

    void applyTrackballRotation(float yawRad, float pitchRad, float rollRad) {
        if (yawRad != 0.0f) {
            view_.orientation = mulQuat(quatFromAxisAngle(0.0f, 1.0f, 0.0f, yawRad), view_.orientation);
        }
        if (pitchRad != 0.0f) {
            view_.orientation = mulQuat(quatFromAxisAngle(1.0f, 0.0f, 0.0f, pitchRad), view_.orientation);
        }
        if (rollRad != 0.0f) {
            view_.orientation = mulQuat(quatFromAxisAngle(0.0f, 0.0f, 1.0f, rollRad), view_.orientation);
        }
        view_.orientation = normalizeQuat(view_.orientation);
    }

    void applyZoomAtPoint(double factor, float mouseX, float mouseY, bool atCursor) {
        if (!std::isfinite(factor) || factor <= 0.0) {
            return;
        }
        const double oldZoom = view_.zoom;
        const double newZoom = std::clamp(oldZoom * factor, 1e-6, 1e14);
        if (!std::isfinite(newZoom) || newZoom == oldZoom) {
            return;
        }

        if (atCursor) {
            const uint32_t winW = std::max(1u, window_->width());
            const uint32_t w = std::max(1u, (winW * 72u) / 100u);
            const uint32_t h = std::max(1u, window_->height());
            const double ndcX = (2.0 * static_cast<double>(mouseX) / static_cast<double>(w)) - 1.0;
            const double ndcY = (2.0 * static_cast<double>(mouseY) / static_cast<double>(h)) - 1.0;

            const ProjectionParams oldP = computeProjectionParams(w, h, oldZoom);
            const ProjectionParams newP = computeProjectionParams(w, h, newZoom);
            view_.panX += ndcX * (1.0 / newP.scaleX - 1.0 / oldP.scaleX);
            view_.panY += ndcY * (1.0 / newP.scaleY - 1.0 / oldP.scaleY);
        }

        view_.zoom = newZoom;
    }

    void updateInteraction(float dt) {
        const InputState& in = window_->input();
        const Quat prevOrientation = view_.orientation;
        const double prevZoom = view_.zoom;

        if (in.leftPressed) {
            if (in.shiftDown) {
                view_.draggingPan = true;
                view_.draggingRotate = false;
                view_.panPrevMouseX = in.mouseX;
                view_.panPrevMouseY = in.mouseY;
            } else {
                view_.draggingRotate = true;
                view_.draggingPan = false;
                view_.rotPrevMouseX = in.mouseX;
                view_.rotPrevMouseY = in.mouseY;
            }
        }
        if (!in.leftDown) {
            view_.draggingRotate = false;
            view_.draggingPan = false;
        }
        if (view_.draggingPan) {
            const float dx = in.mouseX - view_.panPrevMouseX;
            const float dy = in.mouseY - view_.panPrevMouseY;
            view_.panPrevMouseX = in.mouseX;
            view_.panPrevMouseY = in.mouseY;

            const uint32_t winW = std::max(1u, window_->width());
            const uint32_t w = std::max(1u, (winW * 72u) / 100u);
            const uint32_t h = std::max(1u, window_->height());
            const double ndcDx = 2.0 * static_cast<double>(dx) / static_cast<double>(w);
            const double ndcDy = 2.0 * static_cast<double>(dy) / static_cast<double>(h);
            const ProjectionParams p = computeProjectionParams(w, h, view_.zoom);
            view_.panX += ndcDx / p.scaleX;
            view_.panY += ndcDy / p.scaleY;
        } else if (view_.draggingRotate) {
            const float dx = in.mouseX - view_.rotPrevMouseX;
            const float dy = in.mouseY - view_.rotPrevMouseY;
            view_.rotPrevMouseX = in.mouseX;
            view_.rotPrevMouseY = in.mouseY;

            const uint32_t winW = std::max(1u, window_->width());
            const uint32_t mainW = std::max(1u, (winW * 72u) / 100u);
            const float minDim = static_cast<float>(std::max(1u, std::min(mainW, window_->height())));
            const float sensitivity = 3.2f / minDim;
            applyTrackballRotation(-dx * sensitivity, dy * sensitivity, 0.0f);
        }

        if (in.rightPressed) {
            view_.draggingZoom = true;
            view_.zoomPrevMouseY = in.mouseY;
            view_.zoomAnchorX = in.mouseX;
            view_.zoomAnchorY = in.mouseY;
        }
        if (!in.rightDown) {
            view_.draggingZoom = false;
        }
        if (view_.draggingZoom) {
            const float dy = in.mouseY - view_.zoomPrevMouseY;
            view_.zoomPrevMouseY = in.mouseY;
            const double factor = std::exp(-static_cast<double>(dy) * 0.008);
            applyZoomAtPoint(factor, view_.zoomAnchorX, view_.zoomAnchorY, true);
        }

        if (in.scrollDelta != 0) {
            if (in.ctrlDown) {
                view_.alpha = std::clamp(
                    view_.alpha + static_cast<float>(in.scrollDelta) * 0.04f,
                    0.05f,
                    1.0f
                );
            } else {
                const double factor = std::pow(1.12, static_cast<double>(in.scrollDelta));
                applyZoomAtPoint(factor, in.mouseX, in.mouseY, in.mouseInside);
            }
        }

        if (in.toggleAutoRotate) {
            view_.autoRotate = !view_.autoRotate;
        }
        if (in.toggleWireframe) {
            view_.wireframe = !view_.wireframe;
        }
        if (in.toggleAdaptive) {
            view_.adaptive = !view_.adaptive;
        }
        if (in.toggleControlPoly) {
            view_.showControlPolygon = !view_.showControlPolygon;
        }
        if (in.cycleColor) {
            view_.colorPreset = (view_.colorPreset + 1) % 6;
        }
        if (in.resetView || in.middlePressed) {
            resetViewState();
        }

        const float rotSpeed = 1.80f * dt;
        float keyYaw = 0.0f;
        float keyPitch = 0.0f;
        float keyRoll = 0.0f;
        if (in.yawLeft)   keyYaw += rotSpeed;
        if (in.yawRight)  keyYaw -= rotSpeed;
        if (in.pitchUp)   keyPitch -= rotSpeed;
        if (in.pitchDown) keyPitch += rotSpeed;
        if (in.rollCCW)   keyRoll -= rotSpeed;
        if (in.rollCW)    keyRoll += rotSpeed;
        if (view_.autoRotate && !view_.draggingRotate) {
            keyYaw -= 0.75f * dt;
            keyPitch += 0.22f * dt;
        }
        applyTrackballRotation(keyYaw, keyPitch, keyRoll);

        if (in.zoomIn) {
            applyZoomAtPoint(std::pow(2.0, static_cast<double>(dt)), in.mouseX, in.mouseY, in.mouseInside);
        }
        if (in.zoomOut) {
            applyZoomAtPoint(std::pow(0.5, static_cast<double>(dt)), in.mouseX, in.mouseY, in.mouseInside);
        }

        if (in.alphaUp) {
            view_.alpha = std::clamp(view_.alpha + 0.60f * dt, 0.05f, 1.0f);
        }
        if (in.alphaDown) {
            view_.alpha = std::clamp(view_.alpha - 0.60f * dt, 0.05f, 1.0f);
        }
        if (in.refractionDelta != 0) {
            view_.refractionPixels = std::clamp(view_.refractionPixels + in.refractionDelta, 0, 100);
        }

        const bool orientationChanged =
            view_.orientation.w != prevOrientation.w ||
            view_.orientation.x != prevOrientation.x ||
            view_.orientation.y != prevOrientation.y ||
            view_.orientation.z != prevOrientation.z;
        const bool zoomChanged = (view_.zoom != prevZoom);
        (void)orientationChanged;
        (void)zoomChanged;

        char zoomBuf[32];
        if (view_.zoom >= 1000.0 || view_.zoom < 0.01) {
            std::snprintf(zoomBuf, sizeof(zoomBuf), "%.2ex", view_.zoom);
        } else {
            std::snprintf(zoomBuf, sizeof(zoomBuf), "%.2fx", view_.zoom);
        }

        char titleBuf[220];
        std::snprintf(
            titleBuf,
            sizeof(titleBuf),
            "Vulkan 1.4 - Occlusion v3 (Z-Buffer) | Zoom: %s | %s (%u segs) | Opac: %d%% | Refr: %d px%s%s%s",
            zoomBuf,
            view_.adaptive ? "Adaptativa" : "Fixa",
            lastCurveSegmentCount_,
            static_cast<int>(std::lround(view_.alpha * 100.0f)),
            view_.refractionPixels,
            view_.wireframe ? " | Wireframe" : "",
            view_.showControlPolygon ? " | CtrlPoly" : "",
            view_.draggingRotate ? " | Girando" : (view_.draggingPan ? " | Pan" : (view_.draggingZoom ? " | Zoom" : ""))
        );
        window_->setTitle(titleBuf);
    }

    void mainLoop() {
        auto lastTime = std::chrono::steady_clock::now();
        while (!window_->shouldClose()) {
            const auto now = std::chrono::steady_clock::now();
            const float dt = std::min(
                0.05f,
                std::chrono::duration<float>(now - lastTime).count()
            );
            lastTime = now;

            window_->pollEvents();
            if (window_->consumeResized()) {
                recreateSwapchain();
            }
            updateInteraction(dt);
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

            for (uint32_t i = 0; i < static_cast<uint32_t>(vertexBuffers_.size()); ++i) {
                destroyFrameVertexBuffer(i);
            }
            if (linePipeline_) {
                device_.destroyPipeline(linePipeline_);
            }
            if (mvOutsideLinePipeline_) {
                device_.destroyPipeline(mvOutsideLinePipeline_);
            }
            if (mvBehindLinePipeline_) {
                device_.destroyPipeline(mvBehindLinePipeline_);
            }
            if (trianglePipeline_) {
                device_.destroyPipeline(trianglePipeline_);
            }
            if (markerPipeline_) {
                device_.destroyPipeline(markerPipeline_);
            }
            if (hudLinePipeline_) {
                device_.destroyPipeline(hudLinePipeline_);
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
    vk::Pipeline mvOutsideLinePipeline_;
    vk::Pipeline mvBehindLinePipeline_;
    vk::Pipeline trianglePipeline_;
    vk::Pipeline markerPipeline_;
    vk::Pipeline hudLinePipeline_;
    float lineWidth_ = 1.0f;
    float thickLineWidth_ = 1.0f;

    struct ViewState {
        Quat orientation{};
        double zoom = 1.0;
        double panX = 0.0;
        double panY = 0.0;
        float alpha = 0.96f;
        int refractionPixels = 3;
        int colorPreset = 0;
        bool wireframe = false;
        bool adaptive = true;
        bool showControlPolygon = false;
        bool autoRotate = false;
        bool draggingRotate = false;
        bool draggingPan = false;
        bool draggingZoom = false;
        float rotPrevMouseX = 0.0f;
        float rotPrevMouseY = 0.0f;
        float panPrevMouseX = 0.0f;
        float panPrevMouseY = 0.0f;
        float zoomPrevMouseY = 0.0f;
        float zoomAnchorX = 0.0f;
        float zoomAnchorY = 0.0f;
    };

    SceneNurbsModel sceneModel_;
    std::vector<vk::Buffer> vertexBuffers_;
    std::vector<vk::DeviceMemory> vertexBufferMemories_;
    std::vector<void*> vertexBufferMapped_;
    std::vector<vk::DeviceSize> vertexBufferCapacities_;
    uint32_t lastCurveSegmentCount_ = 0;
    ViewState view_{};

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
