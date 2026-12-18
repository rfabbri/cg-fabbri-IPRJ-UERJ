/*
 * hello-npr3.cpp - Vulkan 1.4 Lente NPR (5 Viewports) + Curvas NURBS 'F' e 'V' (Xlib / X11)
 *
 * Baseado em hello-npr2.cpp, modificado para diferenciar visualmente partes ocluidas e
 * nao-ocluidas das curvas NURBS ('F' e 'V'):
 *   - Partes ocluidas (vistas atras da lente triangular) : cor azul escuro (refratadas pela lente)
 *   - Partes nao-ocluidas (fora ou na frente da lente)   : traco branco mais grosso
 *   - Triangulo como lente NPR estilizada (tinta, Fresnel, cel-shading, reflexos e halftone)
 *   - 5 viewports simultaneas (principal + 4 angulos) e marcadores NPR no vertice A
 *
 * Compilar:
 *   g++ -std=c++17 -O2 -Wall -Wextra -pedantic hello-npr3.cpp -o hello-npr3 \
 *       -I"$VULKAN_SDK/include" -L"$VULKAN_SDK/lib/VulkanLoader/lib" -lvulkan -lX11
 *
 * Executar:
 *   ./hello-npr3
 */

#if __has_include(<X11/Xlib.h>)
#define HELLO_OCCLUSION_HAS_X11_HEADERS 1
#define VK_USE_PLATFORM_XLIB_KHR
#include <vulkan/vulkan.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#else
#define HELLO_OCCLUSION_HAS_X11_HEADERS 0
#include <vulkan/vulkan.h>
#include <dlfcn.h>
#endif

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <limits>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#if !HELLO_OCCLUSION_HAS_X11_HEADERS
// Definicoes minimas compativeis com a ABI da libX11.so.6 caso libx11-dev nao esteja instalado
extern "C" {
struct Display;
using Window = unsigned long;
using VisualID = unsigned long;
using Atom = unsigned long;
using KeySym = unsigned long;
using Time = unsigned long;
using Bool = int;

constexpr Bool False = 0;
constexpr long NoEventMask = 0L;
constexpr long KeyPressMask = (1L << 0);
constexpr long ButtonPressMask = (1L << 2);
constexpr long ButtonReleaseMask = (1L << 3);
constexpr long PointerMotionMask = (1L << 6);
constexpr long ExposureMask = (1L << 15);
constexpr long StructureNotifyMask = (1L << 17);

constexpr int KeyPress = 2;
constexpr int ButtonPress = 4;
constexpr int ButtonRelease = 5;
constexpr int MotionNotify = 6;
constexpr int ConfigureNotify = 22;
constexpr int ClientMessage = 33;

constexpr unsigned int Button1 = 1;
constexpr unsigned int Button2 = 2;
constexpr unsigned int Button3 = 3;
constexpr unsigned int Button4 = 4;
constexpr unsigned int Button5 = 5;

constexpr KeySym XK_space = 0x0020;
constexpr KeySym XK_plus = 0x002b;
constexpr KeySym XK_minus = 0x002d;
constexpr KeySym XK_equal = 0x003d;
constexpr KeySym XK_A = 0x0041;
constexpr KeySym XK_D = 0x0044;
constexpr KeySym XK_E = 0x0045;
constexpr KeySym XK_Q = 0x0051;
constexpr KeySym XK_R = 0x0052;
constexpr KeySym XK_S = 0x0053;
constexpr KeySym XK_W = 0x0057;
constexpr KeySym XK_underscore = 0x005f;
constexpr KeySym XK_a = 0x0061;
constexpr KeySym XK_d = 0x0064;
constexpr KeySym XK_e = 0x0065;
constexpr KeySym XK_q = 0x0071;
constexpr KeySym XK_r = 0x0072;
constexpr KeySym XK_s = 0x0073;
constexpr KeySym XK_w = 0x0077;
constexpr KeySym XK_Escape = 0xff1b;
constexpr KeySym XK_Left = 0xff51;
constexpr KeySym XK_Up = 0xff52;
constexpr KeySym XK_Right = 0xff53;
constexpr KeySym XK_Down = 0xff54;
constexpr KeySym XK_KP_Add = 0xffab;
constexpr KeySym XK_KP_Subtract = 0xffad;

struct XKeyEvent {
    int type;
    unsigned long serial;
    Bool send_event;
    Display* display;
    Window window;
    Window root;
    Window subwindow;
    Time time;
    int x, y;
    int x_root, y_root;
    unsigned int state;
    unsigned int keycode;
    Bool same_screen;
};

struct XButtonEvent {
    int type;
    unsigned long serial;
    Bool send_event;
    Display* display;
    Window window;
    Window root;
    Window subwindow;
    Time time;
    int x, y;
    int x_root, y_root;
    unsigned int state;
    unsigned int button;
    Bool same_screen;
};

struct XMotionEvent {
    int type;
    unsigned long serial;
    Bool send_event;
    Display* display;
    Window window;
    Window root;
    Window subwindow;
    Time time;
    int x, y;
    int x_root, y_root;
    unsigned int state;
    char is_hint;
    Bool same_screen;
};

struct XConfigureEvent {
    int type;
    unsigned long serial;
    Bool send_event;
    Display* display;
    Window event;
    Window window;
    int x, y;
    int width, height;
    int border_width;
    Window above;
    Bool override_redirect;
};

struct XClientMessageEvent {
    int type;
    unsigned long serial;
    Bool send_event;
    Display* display;
    Window window;
    Atom message_type;
    int format;
    union {
        char b[20];
        short s[10];
        long l[5];
    } data;
};

union XEvent {
    int type;
    XKeyEvent xkey;
    XButtonEvent xbutton;
    XMotionEvent xmotion;
    XConfigureEvent xconfigure;
    XClientMessageEvent xclient;
    long pad[24];
};
}  // extern "C"

#include <vulkan/vulkan_xlib.h>

namespace x11dyn {
struct LibX11 {
    void* handle = nullptr;
    Display* (*openDisplay)(const char*) = nullptr;
    int (*defaultScreen)(Display*) = nullptr;
    Window (*rootWindow)(Display*, int) = nullptr;
    unsigned long (*blackPixel)(Display*, int) = nullptr;
    Window (*createSimpleWindow)(Display*, Window, int, int, unsigned int, unsigned int, unsigned int, unsigned long, unsigned long) = nullptr;
    int (*storeName)(Display*, Window, const char*) = nullptr;
    int (*selectInput)(Display*, Window, long) = nullptr;
    Atom (*internAtom)(Display*, const char*, Bool) = nullptr;
    int (*setWMProtocols)(Display*, Window, Atom*, int) = nullptr;
    int (*mapWindow)(Display*, Window) = nullptr;
    int (*flush)(Display*) = nullptr;
    int (*pending)(Display*) = nullptr;
    int (*nextEvent)(Display*, XEvent*) = nullptr;
    KeySym (*lookupKeysym)(XKeyEvent*, int) = nullptr;
    int (*destroyWindow)(Display*, Window) = nullptr;
    int (*closeDisplay)(Display*) = nullptr;

    template <typename Fn>
    static void loadSym(void* h, const char* name, Fn& fn) {
        fn = reinterpret_cast<Fn>(dlsym(h, name));
        if (!fn) {
            throw std::runtime_error(std::string("Falha ao carregar simbolo X11: ") + name);
        }
    }

    void load() {
        if (handle) {
            return;
        }
        handle = dlopen("libX11.so.6", RTLD_LAZY);
        if (!handle) {
            handle = dlopen("libX11.so", RTLD_LAZY);
        }
        if (!handle) {
            throw std::runtime_error("Falha ao carregar libX11.so.6");
        }
        loadSym(handle, "XOpenDisplay", openDisplay);
        loadSym(handle, "XDefaultScreen", defaultScreen);
        loadSym(handle, "XRootWindow", rootWindow);
        loadSym(handle, "XBlackPixel", blackPixel);
        loadSym(handle, "XCreateSimpleWindow", createSimpleWindow);
        loadSym(handle, "XStoreName", storeName);
        loadSym(handle, "XSelectInput", selectInput);
        loadSym(handle, "XInternAtom", internAtom);
        loadSym(handle, "XSetWMProtocols", setWMProtocols);
        loadSym(handle, "XMapWindow", mapWindow);
        loadSym(handle, "XFlush", flush);
        loadSym(handle, "XPending", pending);
        loadSym(handle, "XNextEvent", nextEvent);
        loadSym(handle, "XLookupKeysym", lookupKeysym);
        loadSym(handle, "XDestroyWindow", destroyWindow);
        loadSym(handle, "XCloseDisplay", closeDisplay);
    }

    ~LibX11() {
        if (handle) {
            dlclose(handle);
            handle = nullptr;
        }
    }
};

inline LibX11& api() {
    static LibX11 instance;
    return instance;
}
}  // namespace x11dyn

#define XOpenDisplay(n) (x11dyn::api().load(), x11dyn::api().openDisplay(n))
#define DefaultScreen(d) (x11dyn::api().defaultScreen(d))
#define RootWindow(d, s) (x11dyn::api().rootWindow((d), (s)))
#define BlackPixel(d, s) (x11dyn::api().blackPixel((d), (s)))
#define XCreateSimpleWindow(d, p, x, y, w, h, bw, b, bg) (x11dyn::api().createSimpleWindow((d), (p), (x), (y), (w), (h), (bw), (b), (bg)))
#define XStoreName(d, w, n) (x11dyn::api().storeName((d), (w), (n)))
#define XSelectInput(d, w, m) (x11dyn::api().selectInput((d), (w), (m)))
#define XInternAtom(d, n, o) (x11dyn::api().internAtom((d), (n), (o)))
#define XSetWMProtocols(d, w, p, c) (x11dyn::api().setWMProtocols((d), (w), (p), (c)))
#define XMapWindow(d, w) (x11dyn::api().mapWindow((d), (w)))
#define XFlush(d) (x11dyn::api().flush(d))
#define XPending(d) (x11dyn::api().pending(d))
#define XNextEvent(d, e) (x11dyn::api().nextEvent((d), (e)))
#define XLookupKeysym(e, i) (x11dyn::api().lookupKeysym((e), (i)))
#define XDestroyWindow(d, w) (x11dyn::api().destroyWindow((d), (w)))
#define XCloseDisplay(d) (x11dyn::api().closeDisplay(d))
#endif

namespace {

constexpr uint32_t kInitialWidth = 1280;
constexpr uint32_t kInitialHeight = 720;
constexpr int kMaxFramesInFlight = 2;
constexpr size_t kViewportCount = 5;

constexpr double kBaseCameraDistance = 3.2;
constexpr double kMinZoom = 1e-12;
constexpr double kMaxZoom = 1e12;
constexpr double kPi = 3.14159265358979323846;
constexpr double kFovYRadians = 45.0 * kPi / 180.0;
constexpr double kZNear = 0.05;
constexpr double kZFar = 100.0;
constexpr double kAdaptivePixelTolerance = 0.35;
constexpr double kAdaptiveMaxSegmentPx = 28.0;
constexpr int kMaxAdaptiveDepth = 44;
constexpr size_t kMaxVertexBufferCapacity = 262144;
constexpr double kOccludedLeftShiftPx = 3.0;

#ifdef NDEBUG
constexpr bool kEnableValidationLayers = false;
#else
constexpr bool kEnableValidationLayers = true;
#endif

constexpr const char* kValidationLayerName = "VK_LAYER_KHRONOS_validation";

const std::vector<const char*> kDeviceExtensions = {
    VK_KHR_SWAPCHAIN_EXTENSION_NAME,
};

const std::vector<uint32_t> kVertSpv = {
    0x07230203, 0x00010000, 0x000d000b, 0x00000018, 0x00000000, 0x00020011, 0x00000001, 0x0006000b,
    0x00000001, 0x4c534c47, 0x6474732e, 0x3035342e, 0x00000000, 0x0003000e, 0x00000000, 0x00000001,
    0x0009000f, 0x00000000, 0x00000004, 0x6e69616d, 0x00000000, 0x0000000d, 0x00000011, 0x00000015,
    0x00000016, 0x00030003, 0x00000002, 0x000001c2, 0x000a0004, 0x475f4c47, 0x4c474f4f, 0x70635f45,
    0x74735f70, 0x5f656c79, 0x656e696c, 0x7269645f, 0x69746365, 0x00006576, 0x00080004, 0x475f4c47,
    0x4c474f4f, 0x6e695f45, 0x64756c63, 0x69645f65, 0x74636572, 0x00657669, 0x00040005, 0x00000004,
    0x6e69616d, 0x00000000, 0x00060005, 0x0000000b, 0x505f6c67, 0x65567265, 0x78657472, 0x00000000,
    0x00060006, 0x0000000b, 0x00000000, 0x505f6c67, 0x7469736f, 0x006e6f69, 0x00070006, 0x0000000b,
    0x00000001, 0x505f6c67, 0x746e696f, 0x657a6953, 0x00000000, 0x00070006, 0x0000000b, 0x00000002,
    0x435f6c67, 0x4470696c, 0x61747369, 0x0065636e, 0x00070006, 0x0000000b, 0x00000003, 0x435f6c67,
    0x446c6c75, 0x61747369, 0x0065636e, 0x00030005, 0x0000000d, 0x00000000, 0x00050005, 0x00000011,
    0x6f506e69, 0x69746973, 0x00006e6f, 0x00050005, 0x00000015, 0x67617266, 0x6f6c6f43, 0x00000072,
    0x00040005, 0x00000016, 0x6f436e69, 0x00726f6c, 0x00030047, 0x0000000b, 0x00000002, 0x00050048,
    0x0000000b, 0x00000000, 0x0000000b, 0x00000000, 0x00050048, 0x0000000b, 0x00000001, 0x0000000b,
    0x00000001, 0x00050048, 0x0000000b, 0x00000002, 0x0000000b, 0x00000003, 0x00050048, 0x0000000b,
    0x00000003, 0x0000000b, 0x00000004, 0x00040047, 0x00000011, 0x0000001e, 0x00000000, 0x00040047,
    0x00000015, 0x0000001e, 0x00000000, 0x00040047, 0x00000016, 0x0000001e, 0x00000001, 0x00020013,
    0x00000002, 0x00030021, 0x00000003, 0x00000002, 0x00030016, 0x00000006, 0x00000020, 0x00040017,
    0x00000007, 0x00000006, 0x00000004, 0x00040015, 0x00000008, 0x00000020, 0x00000000, 0x0004002b,
    0x00000008, 0x00000009, 0x00000001, 0x0004001c, 0x0000000a, 0x00000006, 0x00000009, 0x0006001e,
    0x0000000b, 0x00000007, 0x00000006, 0x0000000a, 0x0000000a, 0x00040020, 0x0000000c, 0x00000003,
    0x0000000b, 0x0004003b, 0x0000000c, 0x0000000d, 0x00000003, 0x00040015, 0x0000000e, 0x00000020,
    0x00000001, 0x0004002b, 0x0000000e, 0x0000000f, 0x00000000, 0x00040020, 0x00000010, 0x00000001,
    0x00000007, 0x0004003b, 0x00000010, 0x00000011, 0x00000001, 0x00040020, 0x00000013, 0x00000003,
    0x00000007, 0x0004003b, 0x00000013, 0x00000015, 0x00000003, 0x0004003b, 0x00000010, 0x00000016,
    0x00000001, 0x00050036, 0x00000002, 0x00000004, 0x00000000, 0x00000003, 0x000200f8, 0x00000005,
    0x0004003d, 0x00000007, 0x00000012, 0x00000011, 0x00050041, 0x00000013, 0x00000014, 0x0000000d,
    0x0000000f, 0x0003003e, 0x00000014, 0x00000012, 0x0004003d, 0x00000007, 0x00000017, 0x00000016,
    0x0003003e, 0x00000015, 0x00000017, 0x000100fd, 0x00010038,
};

const std::vector<uint32_t> kFragSpv = {
    0x07230203, 0x00010000, 0x000d000b, 0x0000000d, 0x00000000, 0x00020011, 0x00000001, 0x0006000b,
    0x00000001, 0x4c534c47, 0x6474732e, 0x3035342e, 0x00000000, 0x0003000e, 0x00000000, 0x00000001,
    0x0007000f, 0x00000004, 0x00000004, 0x6e69616d, 0x00000000, 0x00000009, 0x0000000b, 0x00030010,
    0x00000004, 0x00000007, 0x00030003, 0x00000002, 0x000001c2, 0x000a0004, 0x475f4c47, 0x4c474f4f,
    0x70635f45, 0x74735f70, 0x5f656c79, 0x656e696c, 0x7269645f, 0x69746365, 0x00006576, 0x00080004,
    0x475f4c47, 0x4c474f4f, 0x6e695f45, 0x64756c63, 0x69645f65, 0x74636572, 0x00657669, 0x00040005,
    0x00000004, 0x6e69616d, 0x00000000, 0x00050005, 0x00000009, 0x4374756f, 0x726f6c6f, 0x00000000,
    0x00050005, 0x0000000b, 0x67617266, 0x6f6c6f43, 0x00000072, 0x00040047, 0x00000009, 0x0000001e,
    0x00000000, 0x00040047, 0x0000000b, 0x0000001e, 0x00000000, 0x00020013, 0x00000002, 0x00030021,
    0x00000003, 0x00000002, 0x00030016, 0x00000006, 0x00000020, 0x00040017, 0x00000007, 0x00000006,
    0x00000004, 0x00040020, 0x00000008, 0x00000003, 0x00000007, 0x0004003b, 0x00000008, 0x00000009,
    0x00000003, 0x00040020, 0x0000000a, 0x00000001, 0x00000007, 0x0004003b, 0x0000000a, 0x0000000b,
    0x00000001, 0x00050036, 0x00000002, 0x00000004, 0x00000000, 0x00000003, 0x000200f8, 0x00000005,
    0x0004003d, 0x00000007, 0x0000000c, 0x0000000b, 0x0003003e, 0x00000009, 0x0000000c, 0x000100fd,
    0x00010038
};

// Fragment shader NPR para o triangulo como lente estilizada (contorno em tinta,
// borda Fresnel, cel-shading radial, brilho especular diagonal e halftone)
const std::vector<uint32_t> kLensFragSpv = {
    0x07230203,0x00010000,0x000d000b,0x000000be,
    0x00000000,0x00020011,0x00000001,0x0006000b,
    0x00000001,0x4c534c47,0x6474732e,0x3035342e,
    0x00000000,0x0003000e,0x00000000,0x00000001,
    0x0008000f,0x00000004,0x00000004,0x6e69616d,
    0x00000000,0x0000000c,0x0000003b,0x000000a0,
    0x00030010,0x00000004,0x00000007,0x00030003,
    0x00000002,0x000001c2,0x000a0004,0x475f4c47,
    0x4c474f4f,0x70635f45,0x74735f70,0x5f656c79,
    0x656e696c,0x7269645f,0x69746365,0x00006576,
    0x00080004,0x475f4c47,0x4c474f4f,0x6e695f45,
    0x64756c63,0x69645f65,0x74636572,0x00657669,
    0x00040005,0x00000004,0x6e69616d,0x00000000,
    0x00040005,0x00000009,0x79726162,0x00000000,
    0x00050005,0x0000000c,0x67617266,0x6f6c6f43,
    0x00000072,0x00050005,0x00000013,0x65676465,
    0x74736944,0x00000000,0x00030005,0x00000020,
    0x00007766,0x00050005,0x00000025,0x746e6563,
    0x69447265,0x00007473,0x00050005,0x0000002d,
    0x576b6e69,0x68746469,0x00000000,0x00050005,
    0x0000003b,0x4374756f,0x726f6c6f,0x00000000,
    0x00050005,0x00000042,0x576d6972,0x68746469,
    0x00000000,0x00040005,0x00000053,0x426c6563,
    0x00646e61,0x00050005,0x0000005f,0x73616c67,
    0x73614273,0x00000065,0x00050005,0x0000006c,
    0x73697270,0x6e69486d,0x00000074,0x00040005,
    0x00000070,0x6f6c6f63,0x00000072,0x00040005,
    0x00000074,0x68706c61,0x00000061,0x00040005,
    0x00000078,0x67616964,0x00000000,0x00040005,
    0x0000009f,0x6c6c6563,0x00000000,0x00060005,
    0x000000a0,0x465f6c67,0x43676172,0x64726f6f,
    0x00000000,0x00040047,0x0000000c,0x0000001e,
    0x00000000,0x00040047,0x0000003b,0x0000001e,
    0x00000000,0x00040047,0x000000a0,0x0000000b,
    0x0000000f,0x00020013,0x00000002,0x00030021,
    0x00000003,0x00000002,0x00030016,0x00000006,
    0x00000020,0x00040017,0x00000007,0x00000006,
    0x00000003,0x00040020,0x00000008,0x00000007,
    0x00000007,0x00040017,0x0000000a,0x00000006,
    0x00000004,0x00040020,0x0000000b,0x00000001,
    0x0000000a,0x0004003b,0x0000000b,0x0000000c,
    0x00000001,0x0004002b,0x00000006,0x0000000f,
    0x00000000,0x0006002c,0x00000007,0x00000010,
    0x0000000f,0x0000000f,0x0000000f,0x00040020,
    0x00000012,0x00000007,0x00000006,0x00040015,
    0x00000014,0x00000020,0x00000000,0x0004002b,
    0x00000014,0x00000015,0x00000000,0x0004002b,
    0x00000014,0x00000018,0x00000001,0x0004002b,
    0x00000014,0x0000001b,0x00000002,0x0004002b,
    0x00000006,0x00000023,0x3727c5ac,0x0004002b,
    0x00000006,0x00000027,0x3eaaaaab,0x0006002c,
    0x00000007,0x00000028,0x00000027,0x00000027,
    0x00000027,0x0004002b,0x00000006,0x0000002b,
    0x3f5105eb,0x0004002b,0x00000006,0x0000002f,
    0x40000000,0x0004002b,0x00000006,0x00000031,
    0x3ba3d70a,0x0004002b,0x00000006,0x00000032,
    0x3cf5c28f,0x00020014,0x00000036,0x00040020,
    0x0000003a,0x00000003,0x0000000a,0x0004003b,
    0x0000003a,0x0000003b,0x00000003,0x0004002b,
    0x00000006,0x0000003c,0x3d23d70a,0x0004002b,
    0x00000006,0x0000003d,0x3e0f5c29,0x0004002b,
    0x00000006,0x0000003e,0x3e6147ae,0x0004002b,
    0x00000006,0x0000003f,0x3f75c28f,0x0007002c,
    0x0000000a,0x00000040,0x0000003c,0x0000003d,
    0x0000003e,0x0000003f,0x0004002b,0x00000006,
    0x00000044,0x4099999a,0x0004002b,0x00000006,
    0x00000046,0x3c75c28f,0x0004002b,0x00000006,
    0x00000047,0x3d851eb8,0x0004002b,0x00000006,
    0x0000004e,0x3f2e147b,0x0004002b,0x00000006,
    0x0000004f,0x3f800000,0x0004002b,0x00000006,
    0x00000050,0x3f0f5c29,0x0007002c,0x0000000a,
    0x00000051,0x0000004e,0x0000003f,0x0000004f,
    0x00000050,0x0004002b,0x00000006,0x00000055,
    0x3e8f5c29,0x0004002b,0x00000006,0x00000060,
    0x3f147ae1,0x0004002b,0x00000006,0x00000061,
    0x3f666666,0x0006002c,0x00000007,0x00000062,
    0x00000060,0x00000061,0x0000004f,0x0004002b,
    0x00000006,0x00000063,0x3e23d70a,0x0004002b,
    0x00000006,0x00000064,0x3ee147ae,0x0004002b,
    0x00000006,0x00000065,0x3f3851ec,0x0006002c,
    0x00000007,0x00000066,0x00000063,0x00000064,
    0x00000065,0x0004002b,0x00000006,0x00000068,
    0x3ee66666,0x0004002b,0x00000006,0x0000006e,
    0x3e3851ec,0x0004002b,0x00000006,0x0000007b,
    0x3f733333,0x0004002b,0x00000006,0x0000007f,
    0x3f266666,0x0004002b,0x00000006,0x00000085,
    0x3e800000,0x0004002b,0x00000006,0x0000008c,
    0x3e99999a,0x0004002b,0x00000006,0x0000008f,
    0x3eae147b,0x0004002b,0x00000006,0x00000095,
    0x3f6b851f,0x0004002b,0x00000006,0x00000096,
    0x3f7ae148,0x0006002c,0x00000007,0x00000097,
    0x00000095,0x00000096,0x0000004f,0x0004002b,
    0x00000006,0x00000098,0x3eeb851f,0x00040017,
    0x0000009d,0x00000006,0x00000002,0x00040020,
    0x0000009e,0x00000007,0x0000009d,0x0004003b,
    0x0000000b,0x000000a0,0x00000001,0x0004002b,
    0x00000006,0x000000a3,0x40c00000,0x0005002c,
    0x0000009d,0x000000a4,0x000000a3,0x000000a3,
    0x0004002b,0x00000006,0x000000a6,0x40400000,
    0x0005002c,0x0000009d,0x000000a7,0x000000a6,
    0x000000a6,0x0004002b,0x00000006,0x000000ac,
    0x3fc00000,0x0004002b,0x00000006,0x000000b0,
    0x3f4ccccd,0x0004002b,0x00000006,0x000000b3,
    0x3ecccccd,0x0004002b,0x00000006,0x000000b5,
    0x3da3d70a,0x00050036,0x00000002,0x00000004,
    0x00000000,0x00000003,0x000200f8,0x00000005,
    0x0004003b,0x00000008,0x00000009,0x00000007,
    0x0004003b,0x00000012,0x00000013,0x00000007,
    0x0004003b,0x00000012,0x00000020,0x00000007,
    0x0004003b,0x00000012,0x00000025,0x00000007,
    0x0004003b,0x00000012,0x0000002d,0x00000007,
    0x0004003b,0x00000012,0x00000042,0x00000007,
    0x0004003b,0x00000012,0x00000053,0x00000007,
    0x0004003b,0x00000008,0x0000005f,0x00000007,
    0x0004003b,0x00000008,0x0000006c,0x00000007,
    0x0004003b,0x00000008,0x00000070,0x00000007,
    0x0004003b,0x00000012,0x00000074,0x00000007,
    0x0004003b,0x00000012,0x00000078,0x00000007,
    0x0004003b,0x0000009e,0x0000009f,0x00000007,
    0x0004003d,0x0000000a,0x0000000d,0x0000000c,
    0x0008004f,0x00000007,0x0000000e,0x0000000d,
    0x0000000d,0x00000000,0x00000001,0x00000002,
    0x0007000c,0x00000007,0x00000011,0x00000001,
    0x00000028,0x0000000e,0x00000010,0x0003003e,
    0x00000009,0x00000011,0x00050041,0x00000012,
    0x00000016,0x00000009,0x00000015,0x0004003d,
    0x00000006,0x00000017,0x00000016,0x00050041,
    0x00000012,0x00000019,0x00000009,0x00000018,
    0x0004003d,0x00000006,0x0000001a,0x00000019,
    0x00050041,0x00000012,0x0000001c,0x00000009,
    0x0000001b,0x0004003d,0x00000006,0x0000001d,
    0x0000001c,0x0007000c,0x00000006,0x0000001e,
    0x00000001,0x00000025,0x0000001a,0x0000001d,
    0x0007000c,0x00000006,0x0000001f,0x00000001,
    0x00000025,0x00000017,0x0000001e,0x0003003e,
    0x00000013,0x0000001f,0x0004003d,0x00000006,
    0x00000021,0x00000013,0x000400d1,0x00000006,
    0x00000022,0x00000021,0x0007000c,0x00000006,
    0x00000024,0x00000001,0x00000028,0x00000022,
    0x00000023,0x0003003e,0x00000020,0x00000024,
    0x0004003d,0x00000007,0x00000026,0x00000009,
    0x00050083,0x00000007,0x00000029,0x00000026,
    0x00000028,0x0006000c,0x00000006,0x0000002a,
    0x00000001,0x00000042,0x00000029,0x00050088,
    0x00000006,0x0000002c,0x0000002a,0x0000002b,
    0x0003003e,0x00000025,0x0000002c,0x0004003d,
    0x00000006,0x0000002e,0x00000020,0x00050085,
    0x00000006,0x00000030,0x0000002e,0x0000002f,
    0x0008000c,0x00000006,0x00000033,0x00000001,
    0x0000002b,0x00000030,0x00000031,0x00000032,
    0x0003003e,0x0000002d,0x00000033,0x0004003d,
    0x00000006,0x00000034,0x00000013,0x0004003d,
    0x00000006,0x00000035,0x0000002d,0x000500b8,
    0x00000036,0x00000037,0x00000034,0x00000035,
    0x000300f7,0x00000039,0x00000000,0x000400fa,
    0x00000037,0x00000038,0x00000039,0x000200f8,
    0x00000038,0x0003003e,0x0000003b,0x00000040,
    0x000100fd,0x000200f8,0x00000039,0x0004003d,
    0x00000006,0x00000043,0x00000020,0x00050085,
    0x00000006,0x00000045,0x00000043,0x00000044,
    0x0008000c,0x00000006,0x00000048,0x00000001,
    0x0000002b,0x00000045,0x00000046,0x00000047,
    0x0003003e,0x00000042,0x00000048,0x0004003d,
    0x00000006,0x00000049,0x00000013,0x0004003d,
    0x00000006,0x0000004a,0x00000042,0x000500b8,
    0x00000036,0x0000004b,0x00000049,0x0000004a,
    0x000300f7,0x0000004d,0x00000000,0x000400fa,
    0x0000004b,0x0000004c,0x0000004d,0x000200f8,
    0x0000004c,0x0003003e,0x0000003b,0x00000051,
    0x000100fd,0x000200f8,0x0000004d,0x0003003e,
    0x00000053,0x0000000f,0x0004003d,0x00000006,
    0x00000054,0x00000025,0x000500b8,0x00000036,
    0x00000056,0x00000054,0x00000055,0x000300f7,
    0x00000058,0x00000000,0x000400fa,0x00000056,
    0x00000057,0x00000059,0x000200f8,0x00000057,
    0x0003003e,0x00000053,0x0000000f,0x000200f9,
    0x00000058,0x000200f8,0x00000059,0x0004003d,
    0x00000006,0x0000005a,0x00000025,0x000500b8,
    0x00000036,0x0000005b,0x0000005a,0x00000050,
    0x000300f7,0x0000005d,0x00000000,0x000400fa,
    0x0000005b,0x0000005c,0x0000005e,0x000200f8,
    0x0000005c,0x0003003e,0x00000053,0x0000004f,
    0x000200f9,0x0000005d,0x000200f8,0x0000005e,
    0x0003003e,0x00000053,0x0000002f,0x000200f9,
    0x0000005d,0x000200f8,0x0000005d,0x000200f9,
    0x00000058,0x000200f8,0x00000058,0x0004003d,
    0x00000006,0x00000067,0x00000053,0x00050085,
    0x00000006,0x00000069,0x00000067,0x00000068,
    0x00060050,0x00000007,0x0000006a,0x00000069,
    0x00000069,0x00000069,0x0008000c,0x00000007,
    0x0000006b,0x00000001,0x0000002e,0x00000062,
    0x00000066,0x0000006a,0x0003003e,0x0000005f,
    0x0000006b,0x0004003d,0x00000007,0x0000006d,
    0x00000009,0x0005008e,0x00000007,0x0000006f,
    0x0000006d,0x0000006e,0x0003003e,0x0000006c,
    0x0000006f,0x0004003d,0x00000007,0x00000071,
    0x0000005f,0x0004003d,0x00000007,0x00000072,
    0x0000006c,0x00050081,0x00000007,0x00000073,
    0x00000071,0x00000072,0x0003003e,0x00000070,
    0x00000073,0x0004003d,0x00000006,0x00000075,
    0x00000053,0x00050085,0x00000006,0x00000076,
    0x00000075,0x00000047,0x00050081,0x00000006,
    0x00000077,0x0000003d,0x00000076,0x0003003e,
    0x00000074,0x00000077,0x00050041,0x00000012,
    0x00000079,0x00000009,0x00000015,0x0004003d,
    0x00000006,0x0000007a,0x00000079,0x00050085,
    0x00000006,0x0000007c,0x0000007a,0x0000007b,
    0x00050041,0x00000012,0x0000007d,0x00000009,
    0x00000018,0x0004003d,0x00000006,0x0000007e,
    0x0000007d,0x00050085,0x00000006,0x00000080,
    0x0000007e,0x0000007f,0x00050083,0x00000006,
    0x00000081,0x0000007c,0x00000080,0x0003003e,
    0x00000078,0x00000081,0x0004003d,0x00000006,
    0x00000082,0x00000078,0x000500ba,0x00000036,
    0x00000083,0x00000082,0x0000006e,0x0004003d,
    0x00000006,0x00000084,0x00000078,0x000500b8,
    0x00000036,0x00000086,0x00000084,0x00000085,
    0x000500a7,0x00000036,0x00000087,0x00000083,
    0x00000086,0x000400a8,0x00000036,0x00000088,
    0x00000087,0x000300f7,0x0000008a,0x00000000,
    0x000400fa,0x00000088,0x00000089,0x0000008a,
    0x000200f8,0x00000089,0x0004003d,0x00000006,
    0x0000008b,0x00000078,0x000500ba,0x00000036,
    0x0000008d,0x0000008b,0x0000008c,0x0004003d,
    0x00000006,0x0000008e,0x00000078,0x000500b8,
    0x00000036,0x00000090,0x0000008e,0x0000008f,
    0x000500a7,0x00000036,0x00000091,0x0000008d,
    0x00000090,0x000200f9,0x0000008a,0x000200f8,
    0x0000008a,0x000700f5,0x00000036,0x00000092,
    0x00000087,0x00000058,0x00000091,0x00000089,
    0x000300f7,0x00000094,0x00000000,0x000400fa,
    0x00000092,0x00000093,0x00000094,0x000200f8,
    0x00000093,0x0003003e,0x00000070,0x00000097,
    0x0003003e,0x00000074,0x00000098,0x000200f9,
    0x00000094,0x000200f8,0x00000094,0x0004003d,
    0x00000006,0x00000099,0x00000053,0x000500be,
    0x00000036,0x0000009a,0x00000099,0x0000002f,
    0x000300f7,0x0000009c,0x00000000,0x000400fa,
    0x0000009a,0x0000009b,0x0000009c,0x000200f8,
    0x0000009b,0x0004003d,0x0000000a,0x000000a1,
    0x000000a0,0x0007004f,0x0000009d,0x000000a2,
    0x000000a1,0x000000a1,0x00000000,0x00000001,
    0x0005008d,0x0000009d,0x000000a5,0x000000a2,
    0x000000a4,0x00050083,0x0000009d,0x000000a8,
    0x000000a5,0x000000a7,0x0003003e,0x0000009f,
    0x000000a8,0x0004003d,0x0000009d,0x000000a9,
    0x0000009f,0x0004003d,0x0000009d,0x000000aa,
    0x0000009f,0x00050094,0x00000006,0x000000ab,
    0x000000a9,0x000000aa,0x000500b8,0x00000036,
    0x000000ad,0x000000ab,0x000000ac,0x000300f7,
    0x000000af,0x00000000,0x000400fa,0x000000ad,
    0x000000ae,0x000000af,0x000200f8,0x000000ae,
    0x0004003d,0x00000007,0x000000b1,0x00000070,
    0x0005008e,0x00000007,0x000000b2,0x000000b1,
    0x000000b0,0x0003003e,0x00000070,0x000000b2,
    0x0004003d,0x00000006,0x000000b4,0x00000074,
    0x00050081,0x00000006,0x000000b6,0x000000b4,
    0x000000b5,0x0007000c,0x00000006,0x000000b7,
    0x00000001,0x00000025,0x000000b3,0x000000b6,
    0x0003003e,0x00000074,0x000000b7,0x000200f9,
    0x000000af,0x000200f8,0x000000af,0x000200f9,
    0x0000009c,0x000200f8,0x0000009c,0x0004003d,
    0x00000007,0x000000b8,0x00000070,0x0004003d,
    0x00000006,0x000000b9,0x00000074,0x00050051,
    0x00000006,0x000000ba,0x000000b8,0x00000000,
    0x00050051,0x00000006,0x000000bb,0x000000b8,
    0x00000001,0x00050051,0x00000006,0x000000bc,
    0x000000b8,0x00000002,0x00070050,0x0000000a,
    0x000000bd,0x000000ba,0x000000bb,0x000000bc,
    0x000000b9,0x0003003e,0x0000003b,0x000000bd,
    0x000100fd,0x00010038
};

struct Vec2 {
    double x;
    double y;
};

struct Vec3 {
    double x;
    double y;
    double z;
};

struct Quat {
    double w;
    double x;
    double y;
    double z;

    static Quat identity() {
        return {1.0, 0.0, 0.0, 0.0};
    }

    static Quat fromAxisAngle(Vec3 axis, double angleRad) {
        const double len = std::sqrt(axis.x * axis.x + axis.y * axis.y + axis.z * axis.z);
        if (len < 1e-12) {
            return identity();
        }
        const double invLen = 1.0 / len;
        const double half = angleRad * 0.5;
        const double s = std::sin(half);
        return {
            std::cos(half),
            axis.x * invLen * s,
            axis.y * invLen * s,
            axis.z * invLen * s,
        };
    }

    static Quat multiply(const Quat& a, const Quat& b) {
        return {
            a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,
            a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
            a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
        };
    }

    static Quat normalize(const Quat& q) {
        const double len = std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
        if (len < 1e-12) {
            return identity();
        }
        const double invLen = 1.0 / len;
        return {q.w * invLen, q.x * invLen, q.y * invLen, q.z * invLen};
    }
};

struct Mat4d {
    std::array<double, 16> m{};

    static Mat4d identity() {
        Mat4d r{};
        r.m[0] = 1.0;
        r.m[5] = 1.0;
        r.m[10] = 1.0;
        r.m[15] = 1.0;
        return r;
    }

    static Mat4d translation(double tx, double ty, double tz) {
        Mat4d r = identity();
        r.m[12] = tx;
        r.m[13] = ty;
        r.m[14] = tz;
        return r;
    }

    static Mat4d fromQuat(const Quat& q) {
        const double xx = q.x * q.x;
        const double yy = q.y * q.y;
        const double zz = q.z * q.z;
        const double xy = q.x * q.y;
        const double xz = q.x * q.z;
        const double yz = q.y * q.z;
        const double wx = q.w * q.x;
        const double wy = q.w * q.y;
        const double wz = q.w * q.z;

        Mat4d r{};
        r.m[0] = 1.0 - 2.0 * (yy + zz);
        r.m[1] = 2.0 * (xy + wz);
        r.m[2] = 2.0 * (xz - wy);
        r.m[3] = 0.0;

        r.m[4] = 2.0 * (xy - wz);
        r.m[5] = 1.0 - 2.0 * (xx + zz);
        r.m[6] = 2.0 * (yz + wx);
        r.m[7] = 0.0;

        r.m[8] = 2.0 * (xz + wy);
        r.m[9] = 2.0 * (yz - wx);
        r.m[10] = 1.0 - 2.0 * (xx + yy);
        r.m[11] = 0.0;

        r.m[12] = 0.0;
        r.m[13] = 0.0;
        r.m[14] = 0.0;
        r.m[15] = 1.0;
        return r;
    }

    static Mat4d perspectiveVulkan(double fovYRad, double aspect, double zNear, double zFar) {
        const double f = 1.0 / std::tan(fovYRad * 0.5);
        const double a = zFar / (zFar - zNear);
        const double b = -(zFar * zNear) / (zFar - zNear);

        Mat4d r{};
        r.m[0] = f / aspect;
        r.m[5] = f;
        r.m[10] = a;
        r.m[11] = 1.0;
        r.m[14] = b;
        return r;
    }

    static Mat4d multiply(const Mat4d& a, const Mat4d& b) {
        Mat4d r{};
        for (int col = 0; col < 4; ++col) {
            for (int row = 0; row < 4; ++row) {
                double sum = 0.0;
                for (int k = 0; k < 4; ++k) {
                    sum += a.m[k * 4 + row] * b.m[col * 4 + k];
                }
                r.m[col * 4 + row] = sum;
            }
        }
        return r;
    }
};

struct Vertex {
    float pos[4];
    float color[4];

    static VkVertexInputBindingDescription bindingDescription() {
        VkVertexInputBindingDescription binding{};
        binding.binding = 0;
        binding.stride = sizeof(Vertex);
        binding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
        return binding;
    }

    static std::array<VkVertexInputAttributeDescription, 2> attributeDescriptions() {
        std::array<VkVertexInputAttributeDescription, 2> attrs{};
        attrs[0].binding = 0;
        attrs[0].location = 0;
        attrs[0].format = VK_FORMAT_R32G32B32A32_SFLOAT;
        attrs[0].offset = offsetof(Vertex, pos);

        attrs[1].binding = 0;
        attrs[1].location = 1;
        attrs[1].format = VK_FORMAT_R32G32B32A32_SFLOAT;
        attrs[1].offset = offsetof(Vertex, color);
        return attrs;
    }
};

struct ClipVertex {
    double x;
    double y;
    double z;
    double w;
    double r;
    double g;
    double b;
    double a;
};

struct ViewProjection {
    Mat4d baseMvp;
    double zoom;
    double panX;
    double panY;
    double halfWidthPx;
    double halfHeightPx;

    ClipVertex project(double x, double y, double z, double r, double g, double b, double a) const {
        const double xb = baseMvp.m[0] * x + baseMvp.m[4] * y + baseMvp.m[8] * z + baseMvp.m[12];
        const double yb = baseMvp.m[1] * x + baseMvp.m[5] * y + baseMvp.m[9] * z + baseMvp.m[13];
        const double zb = baseMvp.m[2] * x + baseMvp.m[6] * y + baseMvp.m[10] * z + baseMvp.m[14];
        const double wb = baseMvp.m[3] * x + baseMvp.m[7] * y + baseMvp.m[11] * z + baseMvp.m[15];

        return {
            zoom * xb + panX * wb,
            zoom * yb + panY * wb,
            zb,
            wb,
            r, g, b, a,
        };
    }
};

struct ProjectedSample {
    ClipVertex clip;
    double ndcX;
    double ndcY;
};

// Triangulo RGB semitransparente (z = 0.20)
struct TriangleVertexDef {
    Vec3 pos;
    double r;
    double g;
    double b;
    double a;
};

constexpr double kTriangleZ = 0.20;
constexpr double kTriangleAlpha = 0.90;
const std::array<TriangleVertexDef, 3> kTriangleVertices = {{
    {{ 0.00, -0.55, kTriangleZ}, 1.00, 0.15, 0.15, kTriangleAlpha},
    {{ 0.50,  0.55, kTriangleZ}, 0.15, 1.00, 0.15, kTriangleAlpha},
    {{-0.50,  0.55, kTriangleZ}, 0.15, 0.35, 1.00, kTriangleAlpha},
}};

// Vertice A: ponta direita da letra V (x = 1.38, y = -0.40, z = 0.80)
constexpr double kLettersZ = 0.80;
constexpr Vec3 kVertexA = {1.38, -0.40, kLettersZ};

enum class OcclusionStatus {
    Tras,
    Frente,
    Fora,
};

struct LensTriangleNdc {
    bool valid = false;
    std::array<Vec3, 3> ndc{};
    double cx = 0.0;
    double cy = 0.0;
    double denom = 0.0;

    bool barycentric(double x, double y, double& l0, double& l1, double& l2) const {
        if (!valid) {
            return false;
        }
        const double x0 = ndc[0].x, y0 = ndc[0].y;
        const double x1 = ndc[1].x, y1 = ndc[1].y;
        const double x2 = ndc[2].x, y2 = ndc[2].y;
        l0 = ((y1 - y2) * (x - x2) + (x2 - x1) * (y - y2)) / denom;
        l1 = ((y2 - y0) * (x - x2) + (x0 - x2) * (y - y2)) / denom;
        l2 = 1.0 - l0 - l1;
        return true;
    }

    double evalDepthAtBary(double l0, double l1, double l2) const {
        return l0 * ndc[0].z + l1 * ndc[1].z + l2 * ndc[2].z;
    }

    void warpNdc(double x, double y, double& outX, double& outY) const {
        double l0 = 0.0;
        double l1 = 0.0;
        double l2 = 0.0;
        if (!barycentric(x, y, l0, l1, l2)) {
            outX = x;
            outY = y;
            return;
        }
        const double edgeMin = std::max(0.0, std::min({l0, l1, l2}));
        // Ampliacao convexa da lente NPR confinada ao triangulo (1.0x nas arestas -> 1.80x no centro)
        const double mag = 1.0 + 2.4 * edgeMin;
        outX = cx + (x - cx) * mag;
        outY = cy + (y - cy) * mag;
    }
};

LensTriangleNdc buildLensTriangleNdc(const ViewProjection& vp) {
    LensTriangleNdc lens;
    for (size_t i = 0; i < 3; ++i) {
        const auto& tv = kTriangleVertices[i];
        const ClipVertex c = vp.project(tv.pos.x, tv.pos.y, tv.pos.z, tv.r, tv.g, tv.b, tv.a);
        if (c.w <= 1e-9) {
            return lens;
        }
        const double invW = 1.0 / c.w;
        lens.ndc[i] = {c.x * invW, c.y * invW, c.z * invW};
    }

    const double x0 = lens.ndc[0].x, y0 = lens.ndc[0].y;
    const double x1 = lens.ndc[1].x, y1 = lens.ndc[1].y;
    const double x2 = lens.ndc[2].x, y2 = lens.ndc[2].y;
    const double e0x = x1 - x0;
    const double e0y = y1 - y0;
    const double e1x = x2 - x0;
    const double e1y = y2 - y0;
    const double scaleSq = (e0x * e0x + e0y * e0y) + (e1x * e1x + e1y * e1y);
    const double denom = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2);
    if (scaleSq <= 0.0 || std::abs(denom) <= 1e-12 * scaleSq) {
        return lens;
    }

    lens.valid = true;
    lens.cx = (x0 + x1 + x2) / 3.0;
    lens.cy = (y0 + y1 + y2) / 3.0;
    lens.denom = denom;
    return lens;
}

// Classificacao da situacao do vertice A usando o Z-buffer (profundidade NDC z/w interpolada em tela)
OcclusionStatus classifyVertexAByZBuffer(const ViewProjection& vp, const LensTriangleNdc& lens) {
    if (!lens.valid) {
        return OcclusionStatus::Fora;
    }
    const ClipVertex clipA = vp.project(kVertexA.x, kVertexA.y, kVertexA.z, 1.0, 1.0, 1.0, 1.0);
    if (clipA.w <= 1e-9) {
        return OcclusionStatus::Fora;
    }

    const double invWA = 1.0 / clipA.w;
    const double ax = clipA.x * invWA;
    const double ay = clipA.y * invWA;
    const double zBufferA = clipA.z * invWA;

    double l0 = 0.0;
    double l1 = 0.0;
    double l2 = 0.0;
    if (!lens.barycentric(ax, ay, l0, l1, l2) || l0 < 0.0 || l1 < 0.0 || l2 < 0.0) {
        return OcclusionStatus::Fora;
    }

    // Profundidade do Z-buffer do triangulo na projecao (ax, ay)
    const double zBufferTri = lens.evalDepthAtBary(l0, l1, l2);
    constexpr double kDepthEps = 1e-12;
    if (zBufferTri < zBufferA - kDepthEps) {
        // Projecao do triangulo esta na frente de A (menor Z no Z-buffer) -> A esta atras ("Trás")
        return OcclusionStatus::Tras;
    }
    if (zBufferTri > zBufferA + kDepthEps) {
        // Projecao do triangulo esta atras de A (maior Z no Z-buffer) -> A esta na frente ("Frente")
        return OcclusionStatus::Frente;
    }
    return OcclusionStatus::Fora;
}

double bsplineBasis(size_t i, size_t degree, double u, const std::vector<double>& knots) {
    if (degree == 0) {
        if (u >= knots[i] && u < knots[i + 1]) {
            return 1.0;
        }
        const double uMax = knots.back();
        if (std::abs(u - uMax) < 1e-12 &&
            std::abs(knots[i + 1] - uMax) < 1e-12 &&
            knots[i] < uMax) {
            return 1.0;
        }
        return 0.0;
    }

    double value = 0.0;
    const double denom1 = knots[i + degree] - knots[i];
    if (denom1 > 0.0) {
        value += ((u - knots[i]) / denom1) * bsplineBasis(i, degree - 1, u, knots);
    }
    const double denom2 = knots[i + degree + 1] - knots[i + 1];
    if (denom2 > 0.0) {
        value += ((knots[i + degree + 1] - u) / denom2) * bsplineBasis(i + 1, degree - 1, u, knots);
    }
    return value;
}

struct NurbsCurveDef {
    std::vector<Vec2> controlPoints;
    std::vector<double> weights;
    std::vector<double> knots;
    size_t degree = 3;
    double z = kLettersZ;
    std::vector<std::pair<double, double>> initialSpans;
};

ProjectedSample evaluateNurbsAndProject(
    const NurbsCurveDef& curve,
    double u,
    const ViewProjection& vp) {
    double sumX = 0.0;
    double sumY = 0.0;
    double sumW = 0.0;
    for (size_t i = 0; i < curve.controlPoints.size(); ++i) {
        const double bw = bsplineBasis(i, curve.degree, u, curve.knots) * curve.weights[i];
        sumX += bw * curve.controlPoints[i].x;
        sumY += bw * curve.controlPoints[i].y;
        sumW += bw;
    }

    const double px = (sumW > 0.0) ? (sumX / sumW) : 0.0;
    const double py = (sumW > 0.0) ? (sumY / sumW) : 0.0;
    const ClipVertex clip = vp.project(px, py, curve.z, 1.0, 1.0, 1.0, 1.0);
    const double invW = 1.0 / clip.w;
    return {clip, clip.x * invW, clip.y * invW};
}

bool segmentIntersectsBox(
    double x0, double y0,
    double x1, double y1,
    double minX, double minY,
    double maxX, double maxY) {
    double t0 = 0.0;
    double t1 = 1.0;
    const double dx = x1 - x0;
    const double dy = y1 - y0;
    const double p[4] = {-dx, dx, -dy, dy};
    const double q[4] = {x0 - minX, maxX - x0, y0 - minY, maxY - y0};

    for (int i = 0; i < 4; ++i) {
        if (p[i] == 0.0) {
            if (q[i] < 0.0) {
                return false;
            }
        } else {
            const double t = q[i] / p[i];
            if (p[i] < 0.0) {
                if (t > t1) {
                    return false;
                }
                if (t > t0) {
                    t0 = t;
                }
            } else {
                if (t < t0) {
                    return false;
                }
                if (t < t1) {
                    t1 = t;
                }
            }
        }
    }
    return t0 <= t1;
}

double pointToSegmentDistancePx(
    const ProjectedSample& pt,
    const ProjectedSample& a,
    const ProjectedSample& b,
    double halfW,
    double halfH) {
    const double ax = a.ndcX * halfW;
    const double ay = a.ndcY * halfH;
    const double bx = b.ndcX * halfW;
    const double by = b.ndcY * halfH;
    const double px = pt.ndcX * halfW;
    const double py = pt.ndcY * halfH;

    const double abx = bx - ax;
    const double aby = by - ay;
    const double abLenSq = abx * abx + aby * aby;
    if (abLenSq <= 1e-12) {
        return std::hypot(px - ax, py - ay);
    }

    const double t = std::clamp(((px - ax) * abx + (py - ay) * aby) / abLenSq, 0.0, 1.0);
    const double cx = ax + t * abx;
    const double cy = ay + t * aby;
    return std::hypot(px - cx, py - cy);
}

ClipVertex lerpClipVertex(const ClipVertex& a, const ClipVertex& b, double t) {
    return {
        a.x + (b.x - a.x) * t,
        a.y + (b.y - a.y) * t,
        a.z + (b.z - a.z) * t,
        a.w + (b.w - a.w) * t,
        a.r + (b.r - a.r) * t,
        a.g + (b.g - a.g) * t,
        a.b + (b.b - a.b) * t,
        a.a + (b.a - a.a) * t,
    };
}

Vertex toGpuVertex(const ClipVertex& cv, double invScaleW) {
    return {
        {
            static_cast<float>(cv.x * invScaleW),
            static_cast<float>(cv.y * invScaleW),
            static_cast<float>(cv.z * invScaleW),
            static_cast<float>(cv.w * invScaleW),
        },
        {
            static_cast<float>(cv.r),
            static_cast<float>(cv.g),
            static_cast<float>(cv.b),
            static_cast<float>(cv.a),
        },
    };
}

void appendThickLineQuadNdc(
    std::vector<Vertex>& out,
    double x0, double y0, double z0,
    double x1, double y1, double z1,
    const ViewProjection& vp,
    double halfWidthPx,
    bool extendStart,
    bool extendEnd,
    const std::array<float, 4>& color,
    size_t maxVertices) {
    if (out.size() + 6 > maxVertices) {
        return;
    }

    const double dxPx = (x1 - x0) * vp.halfWidthPx;
    const double dyPx = (y1 - y0) * vp.halfHeightPx;
    const double lenPx = std::hypot(dxPx, dyPx);
    if (lenPx <= 1e-6) {
        return;
    }

    const double uxPx = dxPx / lenPx;
    const double uyPx = dyPx / lenPx;
    const double nxPx = -uyPx;
    const double nyPx = uxPx;

    const double ox = (nxPx * halfWidthPx) / std::max(1.0, vp.halfWidthPx);
    const double oy = (nyPx * halfWidthPx) / std::max(1.0, vp.halfHeightPx);
    const double tx = (uxPx * 0.45 * halfWidthPx) / std::max(1.0, vp.halfWidthPx);
    const double ty = (uyPx * 0.45 * halfWidthPx) / std::max(1.0, vp.halfHeightPx);

    const double sx0 = extendStart ? (x0 - tx) : x0;
    const double sy0 = extendStart ? (y0 - ty) : y0;
    const double sx1 = extendEnd ? (x1 + tx) : x1;
    const double sy1 = extendEnd ? (y1 + ty) : y1;

    const float fz0 = static_cast<float>(std::clamp(z0, 0.0, 1.0));
    const float fz1 = static_cast<float>(std::clamp(z1, 0.0, 1.0));

    const Vertex aNeg = {{static_cast<float>(sx0 - ox), static_cast<float>(sy0 - oy), fz0, 1.0f}, {color[0], color[1], color[2], color[3]}};
    const Vertex aPos = {{static_cast<float>(sx0 + ox), static_cast<float>(sy0 + oy), fz0, 1.0f}, {color[0], color[1], color[2], color[3]}};
    const Vertex bPos = {{static_cast<float>(sx1 + ox), static_cast<float>(sy1 + oy), fz1, 1.0f}, {color[0], color[1], color[2], color[3]}};
    const Vertex bNeg = {{static_cast<float>(sx1 - ox), static_cast<float>(sy1 - oy), fz1, 1.0f}, {color[0], color[1], color[2], color[3]}};

    out.push_back(aNeg);
    out.push_back(aPos);
    out.push_back(bPos);
    out.push_back(aNeg);
    out.push_back(bPos);
    out.push_back(bNeg);
}

void emitLensClippedLineSegment(
    std::vector<Vertex>& occludedOut,
    std::vector<Vertex>& thickOut,
    const ClipVertex& a,
    const ClipVertex& b,
    const ViewProjection& vp,
    const LensTriangleNdc& lens,
    size_t maxTotalCurveVertices) {
    auto remainingBudget = [&]() -> size_t {
        const size_t used = occludedOut.size() + thickOut.size();
        return (used < maxTotalCurveVertices) ? (maxTotalCurveVertices - used) : 0;
    };

    if (remainingBudget() < 2) {
        return;
    }

    // Primeiro recorta contra o frustum em espaco clip
    double t0 = 0.0;
    double t1 = 1.0;
    const double dx = b.x - a.x;
    const double dy = b.y - a.y;
    const double dz = b.z - a.z;
    const double dw = b.w - a.w;
    const double p[6] = {-(dx + dw), -(dw - dx), -(dy + dw), -(dw - dy), -dz, -(dw - dz)};
    const double q[6] = {a.x + a.w, a.w - a.x, a.y + a.w, a.w - a.y, a.z, a.w - a.z};

    for (int i = 0; i < 6; ++i) {
        if (p[i] == 0.0) {
            if (q[i] < 0.0) {
                return;
            }
        } else {
            const double t = q[i] / p[i];
            if (p[i] < 0.0) {
                if (t > t1) return;
                if (t > t0) t0 = t;
            } else {
                if (t < t0) return;
                if (t < t1) t1 = t;
            }
        }
    }
    if (t0 > t1) {
        return;
    }

    const ClipVertex ca = lerpClipVertex(a, b, t0);
    const ClipVertex cb = lerpClipVertex(a, b, t1);
    const double invWa = 1.0 / ca.w;
    const double invWb = 1.0 / cb.w;
    const Vec3 p0 = {ca.x * invWa, ca.y * invWa, ca.z * invWa};
    const Vec3 p1 = {cb.x * invWb, cb.y * invWb, cb.z * invWb};

    constexpr double kThickHalfWidthPx = 2.1;
    const std::array<float, 4> kNonOccludedColor = {1.00f, 1.00f, 1.00f, 1.0f};
    const std::array<float, 4> kOccludedDarkBlue = {0.006f, 0.030f, 0.26f, 1.0f};

    if (!lens.valid) {
        if (remainingBudget() >= 6) {
            appendThickLineQuadNdc(
                thickOut,
                p0.x, p0.y, p0.z,
                p1.x, p1.y, p1.z,
                vp, kThickHalfWidthPx, true, true,
                kNonOccludedColor, thickOut.size() + remainingBudget());
        }
        return;
    }

    double a0 = 0.0, a1 = 0.0, a2 = 0.0;
    double b0 = 0.0, b1 = 0.0, b2 = 0.0;
    lens.barycentric(p0.x, p0.y, a0, a1, a2);
    lens.barycentric(p1.x, p1.y, b0, b1, b2);

    std::array<double, 6> splits{};
    size_t splitCount = 0;
    splits[splitCount++] = 0.0;

    auto addRoot = [&](double v0, double v1) {
        const double dv = v1 - v0;
        if (std::abs(dv) > 1e-12) {
            const double s = -v0 / dv;
            if (s > 1e-6 && s < 1.0 - 1e-6) {
                splits[splitCount++] = s;
            }
        }
    };
    addRoot(a0, b0);
    addRoot(a1, b1);
    addRoot(a2, b2);

    const double dz0 = p0.z - lens.evalDepthAtBary(a0, a1, a2);
    const double dz1 = p1.z - lens.evalDepthAtBary(b0, b1, b2);
    addRoot(dz0, dz1);

    splits[splitCount++] = 1.0;
    for (size_t i = 1; i < splitCount; ++i) {
        const double key = splits[i];
        size_t j = i;
        while (j > 0 && splits[j - 1] > key) {
            splits[j] = splits[j - 1];
            --j;
        }
        splits[j] = key;
    }

    for (size_t i = 0; i + 1 < splitCount; ++i) {
        const double sA = splits[i];
        const double sB = splits[i + 1];
        if (sB - sA <= 1e-7) {
            continue;
        }
        if (remainingBudget() < 2) {
            break;
        }

        const double sMid = 0.5 * (sA + sB);
        const Vec3 pMid = {
            p0.x + (p1.x - p0.x) * sMid,
            p0.y + (p1.y - p0.y) * sMid,
            p0.z + (p1.z - p0.z) * sMid,
        };
        double l0 = 0.0, l1 = 0.0, l2 = 0.0;
        lens.barycentric(pMid.x, pMid.y, l0, l1, l2);
        const double zTriMid = lens.evalDepthAtBary(l0, l1, l2);
        const bool occludedByLens =
            (l0 >= -1e-6 && l1 >= -1e-6 && l2 >= -1e-6 && pMid.z > zTriMid + 1e-7);

        if (!occludedByLens) {
            // Parte nao-ocluida: mais grossa (quad espesso) em branco
            if (remainingBudget() < 6) {
                break;
            }
            const double xA = p0.x + (p1.x - p0.x) * sA;
            const double yA = p0.y + (p1.y - p0.y) * sA;
            const double zA = p0.z + (p1.z - p0.z) * sA;
            const double xB = p0.x + (p1.x - p0.x) * sB;
            const double yB = p0.y + (p1.y - p0.y) * sB;
            const double zB = p0.z + (p1.z - p0.z) * sB;
            appendThickLineQuadNdc(
                thickOut,
                xA, yA, zA,
                xB, yB, zB,
                vp, kThickHalfWidthPx,
                (i == 0), (i + 2 == splitCount),
                kNonOccludedColor,
                thickOut.size() + remainingBudget());
            continue;
        }

        // Parte ocluida pela lente: cor azul escuro + refracao da lente NPR + deslocamento de 3 px para esquerda
        const double leftShiftNdc = kOccludedLeftShiftPx / std::max(1.0, vp.halfWidthPx);
        constexpr int kLensSubsteps = 4;
        for (int k = 0; k < kLensSubsteps; ++k) {
            if (remainingBudget() < 2) {
                break;
            }
            const double uA = sA + (sB - sA) * (static_cast<double>(k) / static_cast<double>(kLensSubsteps));
            const double uB = sA + (sB - sA) * (static_cast<double>(k + 1) / static_cast<double>(kLensSubsteps));
            const double xA = p0.x + (p1.x - p0.x) * uA;
            const double yA = p0.y + (p1.y - p0.y) * uA;
            const double zA = p0.z + (p1.z - p0.z) * uA;
            const double xB = p0.x + (p1.x - p0.x) * uB;
            const double yB = p0.y + (p1.y - p0.y) * uB;
            const double zB = p0.z + (p1.z - p0.z) * uB;

            double wxA = 0.0, wyA = 0.0, wxB = 0.0, wyB = 0.0;
            lens.warpNdc(xA, yA, wxA, wyA);
            lens.warpNdc(xB, yB, wxB, wyB);
            wxA -= leftShiftNdc;
            wxB -= leftShiftNdc;

            const float fzA = static_cast<float>(std::clamp(zA, 0.0, 1.0));
            const float fzB = static_cast<float>(std::clamp(zB, 0.0, 1.0));
            occludedOut.push_back({{static_cast<float>(wxA), static_cast<float>(wyA), fzA, 1.0f}, {kOccludedDarkBlue[0], kOccludedDarkBlue[1], kOccludedDarkBlue[2], kOccludedDarkBlue[3]}});
            occludedOut.push_back({{static_cast<float>(wxB), static_cast<float>(wyB), fzB, 1.0f}, {kOccludedDarkBlue[0], kOccludedDarkBlue[1], kOccludedDarkBlue[2], kOccludedDarkBlue[3]}});
        }
    }
}

void subdivideAdaptiveSpan(
    std::vector<Vertex>& occludedOut,
    std::vector<Vertex>& thickOut,
    const NurbsCurveDef& curve,
    const ViewProjection& vp,
    const LensTriangleNdc& lens,
    double u0,
    const ProjectedSample& s0,
    double u1,
    const ProjectedSample& s1,
    int depth,
    size_t maxTotalCurveVertices) {
    if (occludedOut.size() + thickOut.size() + 2 > maxTotalCurveVertices) {
        return;
    }

    const double chordNdc = std::hypot(s1.ndcX - s0.ndcX, s1.ndcY - s0.ndcY);
    const double pad = 0.5 * chordNdc + 0.15;
    if (!segmentIntersectsBox(
            s0.ndcX, s0.ndcY, s1.ndcX, s1.ndcY,
            -1.0 - pad, -1.0 - pad, 1.0 + pad, 1.0 + pad)) {
        return;
    }

    const double uMid = 0.5 * (u0 + u1);
    const double uQ1 = 0.75 * u0 + 0.25 * u1;
    const double uQ3 = 0.25 * u0 + 0.75 * u1;

    const ProjectedSample sMid = evaluateNurbsAndProject(curve, uMid, vp);
    const ProjectedSample sQ1 = evaluateNurbsAndProject(curve, uQ1, vp);
    const ProjectedSample sQ3 = evaluateNurbsAndProject(curve, uQ3, vp);

    const double errPx = std::max({
        pointToSegmentDistancePx(sQ1, s0, s1, vp.halfWidthPx, vp.halfHeightPx),
        pointToSegmentDistancePx(sMid, s0, s1, vp.halfWidthPx, vp.halfHeightPx),
        pointToSegmentDistancePx(sQ3, s0, s1, vp.halfWidthPx, vp.halfHeightPx),
    });

    const double segLenPx = std::hypot(
        (s1.ndcX - s0.ndcX) * vp.halfWidthPx,
        (s1.ndcY - s0.ndcY) * vp.halfHeightPx);

    if (depth >= kMaxAdaptiveDepth ||
        (depth >= 2 && errPx <= kAdaptivePixelTolerance && segLenPx <= kAdaptiveMaxSegmentPx)) {
        emitLensClippedLineSegment(occludedOut, thickOut, s0.clip, s1.clip, vp, lens, maxTotalCurveVertices);
        return;
    }

    subdivideAdaptiveSpan(occludedOut, thickOut, curve, vp, lens, u0, s0, uMid, sMid, depth + 1, maxTotalCurveVertices);
    subdivideAdaptiveSpan(occludedOut, thickOut, curve, vp, lens, uMid, sMid, u1, s1, depth + 1, maxTotalCurveVertices);
}

void appendAdaptiveNurbsCurve(
    std::vector<Vertex>& occludedOut,
    std::vector<Vertex>& thickOut,
    const NurbsCurveDef& curve,
    const ViewProjection& vp,
    const LensTriangleNdc& lens,
    size_t maxTotalCurveVertices) {
    for (const auto& span : curve.initialSpans) {
        const ProjectedSample s0 = evaluateNurbsAndProject(curve, span.first, vp);
        const ProjectedSample s1 = evaluateNurbsAndProject(curve, span.second, vp);
        subdivideAdaptiveSpan(occludedOut, thickOut, curve, vp, lens, span.first, s0, span.second, s1, 0, maxTotalCurveVertices);
    }
}

std::vector<NurbsCurveDef> createLetterNurbsDefinitions() {
    constexpr size_t kDegree = 3;
    constexpr double yT = -0.40;
    constexpr double yB = 0.45;

    // Letra F: x in [0.05, 0.62] (B-spline cubica periodica fechada pelos 10 pontos de controle)
    constexpr double fLeft = 0.05;
    constexpr double fStem = 0.19;
    constexpr double fMid = 0.50;
    constexpr double fRight = 0.62;
    constexpr double fTop2 = -0.26;
    constexpr double fMid1 = -0.08;
    constexpr double fMid2 = 0.06;

    const std::vector<Vec2> baseControlF = {
        {fLeft, yT},
        {fRight, yT},
        {fRight, fTop2},
        {fStem, fTop2},
        {fStem, fMid1},
        {fMid, fMid1},
        {fMid, fMid2},
        {fStem, fMid2},
        {fStem, yB},
        {fLeft, yB},
    };

    NurbsCurveDef curveF;
    curveF.controlPoints = baseControlF;
    for (size_t i = 0; i < kDegree; ++i) {
        curveF.controlPoints.push_back(baseControlF[i]);
    }
    curveF.weights.assign(curveF.controlPoints.size(), 1.0);
    curveF.knots.resize(curveF.controlPoints.size() + kDegree + 1);
    for (size_t i = 0; i < curveF.knots.size(); ++i) {
        curveF.knots[i] = static_cast<double>(i);
    }
    curveF.degree = kDegree;
    curveF.z = kLettersZ;
    for (size_t i = 0; i < baseControlF.size(); ++i) {
        const double u0 = static_cast<double>(kDegree + i);
        curveF.initialSpans.emplace_back(u0, u0 + 1.0);
    }

    // Letra V: x in [0.78, 1.38] (ponta direita = vertice A em (1.38, -0.40, 0.80))
    constexpr double vLeft = 0.78;
    constexpr double vCenter = 1.08;
    constexpr double vRight = kVertexA.x;

    NurbsCurveDef curveV;
    curveV.controlPoints = {
        {vLeft, yT},
        {0.87, -0.10},
        {vCenter, 0.67},
        {1.29, -0.10},
        {vRight, yT},
    };
    curveV.weights = {1.0, 1.0, 2.2, 1.0, 1.0};
    curveV.knots = {0.0, 0.0, 0.0, 0.0, 0.5, 1.0, 1.0, 1.0, 1.0};
    curveV.degree = kDegree;
    curveV.z = kLettersZ;
    curveV.initialSpans = {
        {0.0, 0.25},
        {0.25, 0.5},
        {0.5, 0.75},
        {0.75, 1.0},
    };

    return {curveF, curveV};
}

double evalClipPlane(const ClipVertex& v, int planeIndex) {
    switch (planeIndex) {
        case 0: return v.x + v.w;
        case 1: return v.w - v.x;
        case 2: return v.y + v.w;
        case 3: return v.w - v.y;
        case 4: return v.z;
        case 5: return v.w - v.z;
        default: return 1.0;
    }
}

void appendClippedTransparentTriangle(std::vector<Vertex>& out, const ViewProjection& vp) {
    std::vector<ClipVertex> poly;
    poly.reserve(3);
    // Passa coordenadas baricentricas (1,0,0), (0,1,0), (0,0,1) para o shader da lente NPR
    for (size_t i = 0; i < kTriangleVertices.size(); ++i) {
        const auto& tv = kTriangleVertices[i];
        poly.push_back(vp.project(
            tv.pos.x, tv.pos.y, tv.pos.z,
            (i == 0) ? 1.0 : 0.0,
            (i == 1) ? 1.0 : 0.0,
            (i == 2) ? 1.0 : 0.0,
            1.0));
    }

    for (int plane = 0; plane < 6; ++plane) {
        if (poly.empty()) {
            return;
        }
        std::vector<ClipVertex> nextPoly;
        nextPoly.reserve(poly.size() + 2);

        ClipVertex prev = poly.back();
        double prevEval = evalClipPlane(prev, plane);
        for (const ClipVertex& curr : poly) {
            const double currEval = evalClipPlane(curr, plane);
            const bool prevInside = (prevEval >= 0.0);
            const bool currInside = (currEval >= 0.0);

            if (currInside) {
                if (!prevInside) {
                    const double denom = prevEval - currEval;
                    const double t = (std::abs(denom) > 1e-18) ? (prevEval / denom) : 0.0;
                    nextPoly.push_back(lerpClipVertex(prev, curr, t));
                }
                nextPoly.push_back(curr);
            } else if (prevInside) {
                const double denom = prevEval - currEval;
                const double t = (std::abs(denom) > 1e-18) ? (prevEval / denom) : 0.0;
                nextPoly.push_back(lerpClipVertex(prev, curr, t));
            }
            prev = curr;
            prevEval = currEval;
        }
        poly = std::move(nextPoly);
    }

    if (poly.size() < 3) {
        return;
    }

    double sumW = 0.0;
    for (const ClipVertex& v : poly) {
        sumW += v.w;
    }
    const double invAvgW = (sumW > 0.0) ? (static_cast<double>(poly.size()) / sumW) : 1.0;

    for (size_t i = 1; i + 1 < poly.size(); ++i) {
        out.push_back(toGpuVertex(poly[0], invAvgW));
        out.push_back(toGpuVertex(poly[i], invAvgW));
        out.push_back(toGpuVertex(poly[i + 1], invAvgW));
    }
}

// Fonte bitmap 5x9 (5 colunas x 9 linhas, linha 0 reservada para acento agudo)
std::array<uint8_t, 9> lookupGlyph5x9(uint32_t codepoint) {
    switch (codepoint) {
        case 'A': return {0x00, 0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11, 0x00};
        case 'F': return {0x00, 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10, 0x00};
        case 'T': return {0x00, 0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x00};
        case 'a': return {0x00, 0x00, 0x00, 0x0E, 0x01, 0x0F, 0x11, 0x0F, 0x00};
        case 0x00E1: return {0x02, 0x04, 0x00, 0x0E, 0x01, 0x0F, 0x11, 0x0F, 0x00}; // 'á'
        case 'e': return {0x00, 0x00, 0x00, 0x0E, 0x11, 0x1F, 0x10, 0x0F, 0x00};
        case 'n': return {0x00, 0x00, 0x00, 0x1E, 0x11, 0x11, 0x11, 0x11, 0x00};
        case 'o': return {0x00, 0x00, 0x00, 0x0E, 0x11, 0x11, 0x11, 0x0E, 0x00};
        case 'r': return {0x00, 0x00, 0x00, 0x16, 0x19, 0x10, 0x10, 0x10, 0x00};
        case 's': return {0x00, 0x00, 0x00, 0x0F, 0x10, 0x0E, 0x01, 0x1E, 0x00};
        case 't': return {0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x04, 0x03, 0x00};
        case ':': return {0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x04, 0x00, 0x00};
        case ' ':
        default:  return {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    }
}

std::vector<uint32_t> decodeUtf8(const std::string& text) {
    std::vector<uint32_t> cps;
    for (size_t i = 0; i < text.size();) {
        const uint8_t b0 = static_cast<uint8_t>(text[i]);
        if ((b0 & 0x80u) == 0) {
            cps.push_back(b0);
            ++i;
        } else if ((b0 & 0xE0u) == 0xC0u && i + 1 < text.size()) {
            const uint8_t b1 = static_cast<uint8_t>(text[i + 1]);
            cps.push_back((static_cast<uint32_t>(b0 & 0x1Fu) << 6) | static_cast<uint32_t>(b1 & 0x3Fu));
            i += 2;
        } else {
            ++i;
        }
    }
    return cps;
}

void appendScreenQuadPx(
    std::vector<Vertex>& out,
    double x0Px, double y0Px,
    double x1Px, double y1Px,
    double widthPx, double heightPx,
    const std::array<float, 4>& color,
    size_t maxVertices) {
    if (out.size() + 6 > maxVertices) {
        return;
    }
    const float ndcX0 = static_cast<float>(2.0 * (x0Px / widthPx) - 1.0);
    const float ndcX1 = static_cast<float>(2.0 * (x1Px / widthPx) - 1.0);
    const float ndcY0 = static_cast<float>(2.0 * (y0Px / heightPx) - 1.0);
    const float ndcY1 = static_cast<float>(2.0 * (y1Px / heightPx) - 1.0);

    const Vertex tl = {{ndcX0, ndcY0, 0.5f, 1.0f}, {color[0], color[1], color[2], color[3]}};
    const Vertex tr = {{ndcX1, ndcY0, 0.5f, 1.0f}, {color[0], color[1], color[2], color[3]}};
    const Vertex br = {{ndcX1, ndcY1, 0.5f, 1.0f}, {color[0], color[1], color[2], color[3]}};
    const Vertex bl = {{ndcX0, ndcY1, 0.5f, 1.0f}, {color[0], color[1], color[2], color[3]}};

    out.push_back(tl);
    out.push_back(tr);
    out.push_back(br);
    out.push_back(tl);
    out.push_back(br);
    out.push_back(bl);
}

void appendScreenTextPx(
    std::vector<Vertex>& out,
    const std::string& text,
    double startXPx,
    double startYPx,
    double pixelScale,
    double widthPx,
    double heightPx,
    const std::array<float, 4>& color,
    size_t maxVertices) {
    const std::vector<uint32_t> cps = decodeUtf8(text);
    double cursorX = startXPx;
    const double advance = 6.0 * pixelScale;

    for (uint32_t cp : cps) {
        const auto rows = lookupGlyph5x9(cp);
        for (int r = 0; r < 9; ++r) {
            const uint8_t bits = rows[static_cast<size_t>(r)];
            int c = 0;
            while (c < 5) {
                if (((bits >> (4 - c)) & 1u) == 0) {
                    ++c;
                    continue;
                }
                const int cStart = c;
                while (c < 5 && (((bits >> (4 - c)) & 1u) != 0)) {
                    ++c;
                }
                appendScreenQuadPx(
                    out,
                    cursorX + static_cast<double>(cStart) * pixelScale,
                    startYPx + static_cast<double>(r) * pixelScale,
                    cursorX + static_cast<double>(c) * pixelScale,
                    startYPx + static_cast<double>(r + 1) * pixelScale,
                    widthPx,
                    heightPx,
                    color,
                    maxVertices);
            }
        }
        cursorX += advance;
    }
}

void appendScreenCirclePx(
    std::vector<Vertex>& out,
    double centerXPx,
    double centerYPx,
    double radiusPx,
    double widthPx,
    double heightPx,
    const std::array<float, 4>& color,
    size_t maxVertices) {
    constexpr int kSegments = 48;
    if (out.size() + static_cast<size_t>(kSegments) * 3 > maxVertices) {
        return;
    }

    const float cNdcX = static_cast<float>(2.0 * (centerXPx / widthPx) - 1.0);
    const float cNdcY = static_cast<float>(2.0 * (centerYPx / heightPx) - 1.0);
    const Vertex centerV = {{cNdcX, cNdcY, 0.5f, 1.0f}, {color[0], color[1], color[2], color[3]}};

    for (int i = 0; i < kSegments; ++i) {
        const double a0 = (2.0 * kPi * static_cast<double>(i)) / static_cast<double>(kSegments);
        const double a1 = (2.0 * kPi * static_cast<double>(i + 1)) / static_cast<double>(kSegments);

        const double x0Px = centerXPx + radiusPx * std::cos(a0);
        const double y0Px = centerYPx + radiusPx * std::sin(a0);
        const double x1Px = centerXPx + radiusPx * std::cos(a1);
        const double y1Px = centerYPx + radiusPx * std::sin(a1);

        const Vertex v0 = {
            {
                static_cast<float>(2.0 * (x0Px / widthPx) - 1.0),
                static_cast<float>(2.0 * (y0Px / heightPx) - 1.0),
                0.5f,
                1.0f,
            },
            {color[0], color[1], color[2], color[3]},
        };
        const Vertex v1 = {
            {
                static_cast<float>(2.0 * (x1Px / widthPx) - 1.0),
                static_cast<float>(2.0 * (y1Px / heightPx) - 1.0),
                0.5f,
                1.0f,
            },
            {color[0], color[1], color[2], color[3]},
        };

        out.push_back(centerV);
        out.push_back(v0);
        out.push_back(v1);
    }
}

void appendHudOverlay(
    std::vector<Vertex>& out,
    OcclusionStatus status,
    const ViewProjection& vp,
    const LensTriangleNdc& lens,
    bool isMainViewport,
    size_t maxVertices) {
    const double widthPx = std::max(1.0, 2.0 * vp.halfWidthPx);
    const double heightPx = std::max(1.0, 2.0 * vp.halfHeightPx);

    // Moldura sutil para separar visualmente cada viewport
    const double borderPx = isMainViewport ? 2.0 : 1.5;
    const std::array<float, 4> borderColor = isMainViewport
        ? std::array<float, 4>{0.35f, 0.45f, 0.65f, 1.0f}
        : std::array<float, 4>{0.20f, 0.23f, 0.30f, 1.0f};
    appendScreenQuadPx(out, 0.0, 0.0, widthPx, borderPx, widthPx, heightPx, borderColor, maxVertices);
    appendScreenQuadPx(out, 0.0, heightPx - borderPx, widthPx, heightPx, widthPx, heightPx, borderColor, maxVertices);
    appendScreenQuadPx(out, 0.0, 0.0, borderPx, heightPx, widthPx, heightPx, borderColor, maxVertices);
    appendScreenQuadPx(out, widthPx - borderPx, 0.0, widthPx, heightPx, widthPx, heightPx, borderColor, maxVertices);

    // Marcador NPR no vertice A conforme sua situacao de oclusao:
    //   - Frente : circulo verde grande no vertice A
    //   - Trás   : ponto vermelho no vertice A (refratado pela lente NPR)
    //   - Fora   : ponto cinza no vertice A
    const ClipVertex clipA = vp.project(kVertexA.x, kVertexA.y, kVertexA.z, 1.0, 1.0, 1.0, 1.0);
    if (clipA.w > 1e-9 && clipA.z >= 0.0 && clipA.z <= clipA.w) {
        double ndcX = clipA.x / clipA.w;
        double ndcY = clipA.y / clipA.w;
        if (status == OcclusionStatus::Tras && lens.valid) {
            lens.warpNdc(ndcX, ndcY, ndcX, ndcY);
        }
        if (ndcX >= -1.25 && ndcX <= 1.25 && ndcY >= -1.25 && ndcY <= 1.25) {
            double px = (ndcX * 0.5 + 0.5) * widthPx;
            if (status == OcclusionStatus::Tras && lens.valid) {
                px -= kOccludedLeftShiftPx;
            }
            const double py = (ndcY * 0.5 + 0.5) * heightPx;
            const double sizeScale = std::clamp(std::min(widthPx, heightPx) / 600.0, 0.65, 1.25);

            double radiusPx = 6.0 * sizeScale;
            std::array<float, 4> markerColor{0.60f, 0.62f, 0.66f, 1.0f}; // Fora: ponto cinza
            if (status == OcclusionStatus::Frente) {
                radiusPx = 22.0 * sizeScale;
                markerColor = {0.15f, 0.92f, 0.30f, 0.95f}; // Frente: circulo verde grande
            } else if (status == OcclusionStatus::Tras) {
                radiusPx = 6.0 * sizeScale;
                markerColor = {0.95f, 0.15f, 0.15f, 1.0f}; // Tras: ponto vermelho
            }

            appendScreenCirclePx(
                out,
                px,
                py,
                radiusPx,
                widthPx,
                heightPx,
                markerColor,
                maxVertices);

            // Rotulo "A" proximo ao marcador do vertice A
            const double textScale = std::clamp(2.0 * sizeScale, 1.4, 2.2);
            appendScreenTextPx(
                out,
                "A",
                std::clamp(px + radiusPx + 5.0, 4.0, std::max(4.0, widthPx - 16.0)),
                std::clamp(py - radiusPx - 9.0, 4.0, std::max(4.0, heightPx - 20.0)),
                textScale,
                widthPx,
                heightPx,
                {1.00f, 0.92f, 0.25f, 1.0f},
                maxVertices);
        }
    }
}

struct ViewportRect {
    uint32_t x = 0;
    uint32_t y = 0;
    uint32_t width = 1;
    uint32_t height = 1;
};

struct ViewportDrawSlice {
    uint32_t firstVertex = 0;
    uint32_t occludedLetterCount = 0;
    uint32_t thickLetterCount = 0;
    uint32_t triangleCount = 0;
    uint32_t hudCount = 0;
};

struct AngleOffsetDeg {
    double yawDeg;
    double pitchDeg;
};

constexpr std::array<AngleOffsetDeg, kViewportCount - 1> kExtraViewportAngles = {{
    {120.0, -45.0},   // Angulo 1: vertice A na frente do triangulo (Frente)
    {-60.0, -35.0},   // Angulo 2: vertice A atras do triangulo (Tras)
    {40.0, 25.0},     // Angulo 3: vista superior-direita (Fora)
    {-140.0, 20.0},   // Angulo 4: vista posterior-esquerda (Fora)
}};

Quat makeRotationOffset(double yawDeg, double pitchDeg) {
    const double degToRad = kPi / 180.0;
    const Quat qYaw = Quat::fromAxisAngle({0.0, 1.0, 0.0}, yawDeg * degToRad);
    const Quat qPitch = Quat::fromAxisAngle({1.0, 0.0, 0.0}, pitchDeg * degToRad);
    return Quat::normalize(Quat::multiply(qYaw, qPitch));
}

void vkCheck(VkResult result, const char* what) {
    if (result != VK_SUCCESS) {
        throw std::runtime_error(std::string(what) + " failed (VkResult=" + std::to_string(result) + ")");
    }
}

struct QueueFamilyIndices {
    std::optional<uint32_t> graphicsFamily;
    std::optional<uint32_t> presentFamily;

    bool isComplete() const {
        return graphicsFamily.has_value() && presentFamily.has_value();
    }
};

struct SwapChainSupportDetails {
    VkSurfaceCapabilitiesKHR capabilities{};
    std::vector<VkSurfaceFormatKHR> formats;
    std::vector<VkPresentModeKHR> presentModes;
};

VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(
    VkDebugUtilsMessageSeverityFlagBitsEXT severity,
    VkDebugUtilsMessageTypeFlagsEXT /*type*/,
    const VkDebugUtilsMessengerCallbackDataEXT* callbackData,
    void* /*userData*/) {
    if (severity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) {
        std::cerr << "[Vulkan] " << callbackData->pMessage << "\n";
    }
    return VK_FALSE;
}

class HelloNpr3App {
public:
    void run() {
        initWindow();
        initVulkan();
        printControls();
        mainLoop();
        cleanup();
    }

private:
    Display* display_ = nullptr;
    Window window_ = 0;
    Atom wmDeleteMessage_ = 0;
    uint32_t width_ = kInitialWidth;
    uint32_t height_ = kInitialHeight;
    bool framebufferResized_ = false;
    bool running_ = true;

    Quat rotation_ = Quat::identity();
    double zoom_ = 1.0;
    double panX_ = 0.0;
    double panY_ = 0.0;
    bool draggingRotate_ = false;
    bool draggingZoom_ = false;
    bool draggingPan_ = false;
    int lastMouseX_ = static_cast<int>(kInitialWidth / 2);
    int lastMouseY_ = static_cast<int>(kInitialHeight / 2);
    int zoomAnchorX_ = static_cast<int>(kInitialWidth / 2);
    int zoomAnchorY_ = static_cast<int>(kInitialHeight / 2);

    std::vector<NurbsCurveDef> letterCurves_;
    std::vector<Vertex> cachedVertices_;
    std::array<ViewportDrawSlice, kViewportCount> cachedSlices_{};
    bool viewDirty_ = true;
    uint64_t sceneGeneration_ = 0;

    bool validationEnabled_ = false;
    VkInstance instance_ = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT debugMessenger_ = VK_NULL_HANDLE;
    VkSurfaceKHR surface_ = VK_NULL_HANDLE;
    VkPhysicalDevice physicalDevice_ = VK_NULL_HANDLE;
    VkDevice device_ = VK_NULL_HANDLE;
    VkQueue graphicsQueue_ = VK_NULL_HANDLE;
    VkQueue presentQueue_ = VK_NULL_HANDLE;

    VkSwapchainKHR swapChain_ = VK_NULL_HANDLE;
    std::vector<VkImage> swapChainImages_;
    VkFormat swapChainImageFormat_ = VK_FORMAT_UNDEFINED;
    VkExtent2D swapChainExtent_{};
    std::vector<VkImageView> swapChainImageViews_;

    VkFormat depthFormat_ = VK_FORMAT_UNDEFINED;
    VkImage depthImage_ = VK_NULL_HANDLE;
    VkDeviceMemory depthImageMemory_ = VK_NULL_HANDLE;
    VkImageView depthImageView_ = VK_NULL_HANDLE;

    VkPipelineLayout pipelineLayout_ = VK_NULL_HANDLE;
    VkPipeline wireframePipeline_ = VK_NULL_HANDLE;
    VkPipeline thickLinePipeline_ = VK_NULL_HANDLE;
    VkPipeline trianglePipeline_ = VK_NULL_HANDLE;
    VkPipeline hudPipeline_ = VK_NULL_HANDLE;

    std::vector<VkBuffer> vertexBuffers_;
    std::vector<VkDeviceMemory> vertexBufferMemories_;
    std::vector<void*> vertexBufferMapped_;
    std::vector<std::array<ViewportDrawSlice, kViewportCount>> frameSlices_;
    std::vector<uint64_t> frameUploadGenerations_;

    VkCommandPool commandPool_ = VK_NULL_HANDLE;
    std::vector<VkCommandBuffer> commandBuffers_;

    std::vector<VkSemaphore> imageAvailableSemaphores_;
    std::vector<VkSemaphore> renderFinishedSemaphores_;
    std::vector<VkFence> inFlightFences_;
    size_t currentFrame_ = 0;

    static void printControls() {
        std::cout
            << "hello-npr3 controles (Lente NPR + 5 Viewports):\n"
            << "  Botao esquerdo + arrastar : Girar em 3D\n"
            << "  Scroll do mouse           : Zoom infinito na direcao do ponteiro\n"
            << "  Botao direito + arrastar  : Zoom continuo na direcao do ponteiro\n"
            << "  Botao do meio + arrastar  : Mover (pan)\n"
            << "  Setas / W A S D           : Girar em 3D\n"
            << "  Q / E                     : Girar no eixo Z\n"
            << "  + / -                     : Zoom in / out (no ponteiro)\n"
            << "  R / Espaco                : Resetar camera\n"
            << "  Esc                       : Sair\n";
    }

    void rotateByScreenDelta(double yawDeltaRad, double pitchDeltaRad) {
        const Quat qYaw = Quat::fromAxisAngle({0.0, 1.0, 0.0}, -yawDeltaRad);
        const Quat qPitch = Quat::fromAxisAngle({1.0, 0.0, 0.0}, pitchDeltaRad);
        rotation_ = Quat::normalize(Quat::multiply(Quat::multiply(qYaw, qPitch), rotation_));
        viewDirty_ = true;
    }

    void rollByAngle(double rollDeltaRad) {
        const Quat qRoll = Quat::fromAxisAngle({0.0, 0.0, 1.0}, rollDeltaRad);
        rotation_ = Quat::normalize(Quat::multiply(qRoll, rotation_));
        viewDirty_ = true;
    }

    static ViewportRect getViewportRect(size_t vpIdx, uint32_t totalW, uint32_t totalH) {
        const uint32_t w = std::max(4u, totalW);
        const uint32_t h = std::max(4u, totalH);
        const uint32_t mainW = std::max(2u, w / 2);
        const uint32_t sideW = std::max(2u, w - mainW);
        const uint32_t col1W = std::max(1u, sideW / 2);
        const uint32_t col2W = std::max(1u, sideW - col1W);
        const uint32_t row1H = std::max(1u, h / 2);
        const uint32_t row2H = std::max(1u, h - row1H);

        switch (vpIdx) {
            case 0: return {0, 0, mainW, h}; // Viewport atual (principal)
            case 1: return {mainW, 0, col1W, row1H};
            case 2: return {mainW + col1W, 0, col2W, row1H};
            case 3: return {mainW, row1H, col1W, row2H};
            case 4: return {mainW + col1W, row1H, col2W, row2H};
            default: return {0, 0, mainW, h};
        }
    }

    void zoomAtPixel(double zoomFactor, int pixelX, int pixelY) {
        if (width_ == 0 || height_ == 0 || zoomFactor <= 0.0 || !std::isfinite(zoomFactor)) {
            return;
        }
        const double nextZoom = std::clamp(zoom_ * zoomFactor, kMinZoom, kMaxZoom);
        const double appliedFactor = nextZoom / zoom_;
        if (std::abs(appliedFactor - 1.0) < 1e-15) {
            return;
        }

        const ViewportRect mainVp = getViewportRect(0, width_, height_);
        const double localX = static_cast<double>(pixelX) - static_cast<double>(mainVp.x);
        const double localY = static_cast<double>(pixelY) - static_cast<double>(mainVp.y);
        const double targetNdcX = 2.0 * (localX / static_cast<double>(mainVp.width)) - 1.0;
        const double targetNdcY = 2.0 * (localY / static_cast<double>(mainVp.height)) - 1.0;

        panX_ = targetNdcX - appliedFactor * (targetNdcX - panX_);
        panY_ = targetNdcY - appliedFactor * (targetNdcY - panY_);
        zoom_ = nextZoom;
        viewDirty_ = true;
    }

    void panByPixels(int dx, int dy) {
        if (width_ == 0 || height_ == 0) {
            return;
        }
        const ViewportRect mainVp = getViewportRect(0, width_, height_);
        panX_ += 2.0 * static_cast<double>(dx) / static_cast<double>(mainVp.width);
        panY_ += 2.0 * static_cast<double>(dy) / static_cast<double>(mainVp.height);
        viewDirty_ = true;
    }

    void resetView() {
        rotation_ = Quat::identity();
        zoom_ = 1.0;
        panX_ = 0.0;
        panY_ = 0.0;
        viewDirty_ = true;
    }

    ViewProjection buildViewProjection(size_t vpIdx, const ViewportRect& rect) const {
        const double w = static_cast<double>(std::max(1u, rect.width));
        const double h = static_cast<double>(std::max(1u, rect.height));
        const double aspect = w / h;

        Quat vpRot = rotation_;
        double vpZoom = zoom_;
        double vpPanX = panX_;
        double vpPanY = panY_;
        if (vpIdx > 0 && vpIdx <= kExtraViewportAngles.size()) {
            const AngleOffsetDeg& ang = kExtraViewportAngles[vpIdx - 1];
            vpRot = Quat::normalize(
                Quat::multiply(makeRotationOffset(ang.yawDeg, ang.pitchDeg), rotation_));
            vpZoom = 1.0;
            vpPanX = 0.0;
            vpPanY = 0.0;
        }

        const Mat4d centerPivot = Mat4d::translation(-0.30, 0.0, -0.50);
        const Mat4d rot = Mat4d::fromQuat(vpRot);
        const Mat4d model = Mat4d::multiply(rot, centerPivot);
        const Mat4d view = Mat4d::translation(0.0, 0.0, kBaseCameraDistance);
        const Mat4d proj = Mat4d::perspectiveVulkan(kFovYRadians, aspect, kZNear, kZFar);

        return {
            Mat4d::multiply(proj, Mat4d::multiply(view, model)),
            vpZoom,
            vpPanX,
            vpPanY,
            0.5 * w,
            0.5 * h,
        };
    }

    void updateAdaptiveSceneIfNeeded() {
        if (!viewDirty_) {
            return;
        }

        if (letterCurves_.empty()) {
            letterCurves_ = createLetterNurbsDefinitions();
        }

        cachedVertices_.clear();
        constexpr size_t kMaxVerticesPerViewport = kMaxVertexBufferCapacity / kViewportCount;
        constexpr size_t kReservedTriangleAndHud = 4096;
        std::vector<Vertex> occludedBuf;
        std::vector<Vertex> thickBuf;

        for (size_t vpIdx = 0; vpIdx < kViewportCount; ++vpIdx) {
            const ViewportRect rect = getViewportRect(
                vpIdx, swapChainExtent_.width, swapChainExtent_.height);
            const ViewProjection vp = buildViewProjection(vpIdx, rect);
            const LensTriangleNdc lens = buildLensTriangleNdc(vp);
            const OcclusionStatus status = classifyVertexAByZBuffer(vp, lens);

            const size_t vpStart = cachedVertices_.size();
            const size_t vpTotalLimit = std::min(
                kMaxVertexBufferCapacity, vpStart + kMaxVerticesPerViewport);
            const size_t vpCurveBudget = (vpTotalLimit > vpStart + kReservedTriangleAndHud)
                ? (vpTotalLimit - vpStart - kReservedTriangleAndHud)
                : 0;

            occludedBuf.clear();
            thickBuf.clear();
            for (const auto& curve : letterCurves_) {
                appendAdaptiveNurbsCurve(occludedBuf, thickBuf, curve, vp, lens, vpCurveBudget);
            }

            ViewportDrawSlice slice{};
            slice.firstVertex = static_cast<uint32_t>(vpStart);

            cachedVertices_.insert(cachedVertices_.end(), occludedBuf.begin(), occludedBuf.end());
            slice.occludedLetterCount = static_cast<uint32_t>(occludedBuf.size());

            cachedVertices_.insert(cachedVertices_.end(), thickBuf.begin(), thickBuf.end());
            slice.thickLetterCount = static_cast<uint32_t>(thickBuf.size());

            const size_t beforeTri = cachedVertices_.size();
            if (beforeTri + 27 <= vpTotalLimit) {
                appendClippedTransparentTriangle(cachedVertices_, vp);
            }
            slice.triangleCount = static_cast<uint32_t>(cachedVertices_.size() - beforeTri);

            const size_t beforeHud = cachedVertices_.size();
            appendHudOverlay(cachedVertices_, status, vp, lens, vpIdx == 0, vpTotalLimit);
            slice.hudCount = static_cast<uint32_t>(cachedVertices_.size() - beforeHud);

            cachedSlices_[vpIdx] = slice;
        }

        ++sceneGeneration_;
        viewDirty_ = false;
    }

    void initWindow() {
        display_ = XOpenDisplay(nullptr);
        if (!display_) {
            throw std::runtime_error("Falha ao abrir display X11 (verifique DISPLAY)");
        }

        const int screen = DefaultScreen(display_);
        const Window root = RootWindow(display_, screen);

        window_ = XCreateSimpleWindow(
            display_, root,
            100, 100, width_, height_, 1,
            BlackPixel(display_, screen),
            BlackPixel(display_, screen));

        XStoreName(display_, window_, "Vulkan 1.4 - Hello NPR 3 (Lente NPR + 5 Viewports)");
        XSelectInput(
            display_, window_,
            ExposureMask | KeyPressMask | ButtonPressMask | ButtonReleaseMask |
            PointerMotionMask | StructureNotifyMask);

        wmDeleteMessage_ = XInternAtom(display_, "WM_DELETE_WINDOW", False);
        XSetWMProtocols(display_, window_, &wmDeleteMessage_, 1);

        XMapWindow(display_, window_);
        XFlush(display_);
    }

    void initVulkan() {
        createInstance();
        setupDebugMessenger();
        createSurface();
        pickPhysicalDevice();
        createLogicalDevice();
        createSwapChain();
        createImageViews();
        createDepthResources();
        viewDirty_ = true;
        createPipelines();
        createVertexBuffer();
        createCommandPool();
        createCommandBuffers();
        createSyncObjects();
    }

    bool hasValidationLayerSupport() const {
        uint32_t layerCount = 0;
        vkEnumerateInstanceLayerProperties(&layerCount, nullptr);
        std::vector<VkLayerProperties> availableLayers(layerCount);
        vkEnumerateInstanceLayerProperties(&layerCount, availableLayers.data());

        for (const auto& layer : availableLayers) {
            if (std::strcmp(kValidationLayerName, layer.layerName) == 0) {
                return true;
            }
        }
        return false;
    }

    static VkDebugUtilsMessengerCreateInfoEXT makeDebugMessengerCreateInfo() {
        VkDebugUtilsMessengerCreateInfoEXT info{};
        info.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
        info.messageSeverity =
            VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
            VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
        info.messageType =
            VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
            VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
            VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
        info.pfnUserCallback = debugCallback;
        return info;
    }

    void createInstance() {
        validationEnabled_ = kEnableValidationLayers && hasValidationLayerSupport();

        VkApplicationInfo appInfo{};
        appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
        appInfo.pApplicationName = "Hello NPR 3";
        appInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
        appInfo.pEngineName = "No Engine";
        appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
        appInfo.apiVersion = VK_API_VERSION_1_4;

        std::vector<const char*> extensions = {
            VK_KHR_SURFACE_EXTENSION_NAME,
            VK_KHR_XLIB_SURFACE_EXTENSION_NAME,
        };
        if (validationEnabled_) {
            extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
        }

        VkInstanceCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
        createInfo.pApplicationInfo = &appInfo;
        createInfo.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
        createInfo.ppEnabledExtensionNames = extensions.data();

        VkDebugUtilsMessengerCreateInfoEXT debugCreateInfo = makeDebugMessengerCreateInfo();
        if (validationEnabled_) {
            createInfo.enabledLayerCount = 1;
            createInfo.ppEnabledLayerNames = &kValidationLayerName;
            createInfo.pNext = &debugCreateInfo;
        }

        vkCheck(vkCreateInstance(&createInfo, nullptr, &instance_), "vkCreateInstance");
    }

    void setupDebugMessenger() {
        if (!validationEnabled_) {
            return;
        }
        auto func = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
            vkGetInstanceProcAddr(instance_, "vkCreateDebugUtilsMessengerEXT"));
        if (func) {
            VkDebugUtilsMessengerCreateInfoEXT info = makeDebugMessengerCreateInfo();
            vkCheck(func(instance_, &info, nullptr, &debugMessenger_), "vkCreateDebugUtilsMessengerEXT");
        }
    }

    void createSurface() {
        VkXlibSurfaceCreateInfoKHR createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR;
        createInfo.dpy = display_;
        createInfo.window = window_;
        auto createXlibSurface = reinterpret_cast<PFN_vkCreateXlibSurfaceKHR>(
            vkGetInstanceProcAddr(instance_, "vkCreateXlibSurfaceKHR"));
        if (!createXlibSurface) {
            throw std::runtime_error("vkCreateXlibSurfaceKHR nao disponivel");
        }
        vkCheck(createXlibSurface(instance_, &createInfo, nullptr, &surface_), "vkCreateXlibSurfaceKHR");
    }

    QueueFamilyIndices findQueueFamilies(VkPhysicalDevice device) const {
        QueueFamilyIndices indices;
        uint32_t queueFamilyCount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, nullptr);
        std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
        vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, queueFamilies.data());

        for (uint32_t i = 0; i < queueFamilyCount; ++i) {
            if (queueFamilies[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) {
                indices.graphicsFamily = i;
            }
            VkBool32 presentSupport = VK_FALSE;
            vkGetPhysicalDeviceSurfaceSupportKHR(device, i, surface_, &presentSupport);
            if (presentSupport) {
                indices.presentFamily = i;
            }
            if (indices.isComplete()) {
                break;
            }
        }
        return indices;
    }

    bool checkDeviceExtensionSupport(VkPhysicalDevice device) const {
        uint32_t extensionCount = 0;
        vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, nullptr);
        std::vector<VkExtensionProperties> availableExtensions(extensionCount);
        vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, availableExtensions.data());

        std::set<std::string> required(kDeviceExtensions.begin(), kDeviceExtensions.end());
        for (const auto& ext : availableExtensions) {
            required.erase(ext.extensionName);
        }
        return required.empty();
    }

    SwapChainSupportDetails querySwapChainSupport(VkPhysicalDevice device) const {
        SwapChainSupportDetails details;
        vkGetPhysicalDeviceSurfaceCapabilitiesKHR(device, surface_, &details.capabilities);

        uint32_t formatCount = 0;
        vkGetPhysicalDeviceSurfaceFormatsKHR(device, surface_, &formatCount, nullptr);
        if (formatCount > 0) {
            details.formats.resize(formatCount);
            vkGetPhysicalDeviceSurfaceFormatsKHR(device, surface_, &formatCount, details.formats.data());
        }

        uint32_t presentModeCount = 0;
        vkGetPhysicalDeviceSurfacePresentModesKHR(device, surface_, &presentModeCount, nullptr);
        if (presentModeCount > 0) {
            details.presentModes.resize(presentModeCount);
            vkGetPhysicalDeviceSurfacePresentModesKHR(
                device, surface_, &presentModeCount, details.presentModes.data());
        }
        return details;
    }

    int scorePhysicalDevice(VkPhysicalDevice device) const {
        QueueFamilyIndices indices = findQueueFamilies(device);
        if (!indices.isComplete() || !checkDeviceExtensionSupport(device)) {
            return -1;
        }
        SwapChainSupportDetails swapChainSupport = querySwapChainSupport(device);
        if (swapChainSupport.formats.empty() || swapChainSupport.presentModes.empty()) {
            return -1;
        }

        VkPhysicalDeviceVulkan13Features vulkan13Features{};
        vulkan13Features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
        VkPhysicalDeviceFeatures2 features2{};
        features2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
        features2.pNext = &vulkan13Features;
        vkGetPhysicalDeviceFeatures2(device, &features2);

        if (!vulkan13Features.dynamicRendering || !vulkan13Features.synchronization2) {
            return -1;
        }

        VkPhysicalDeviceProperties props{};
        vkGetPhysicalDeviceProperties(device, &props);
        if (props.apiVersion < VK_API_VERSION_1_3) {
            return -1;
        }

        if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) {
            return 1000;
        }
        if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU) {
            return 500;
        }
        return 100;
    }

    void pickPhysicalDevice() {
        uint32_t deviceCount = 0;
        vkEnumeratePhysicalDevices(instance_, &deviceCount, nullptr);
        if (deviceCount == 0) {
            throw std::runtime_error("Nenhuma GPU com suporte a Vulkan encontrada");
        }
        std::vector<VkPhysicalDevice> devices(deviceCount);
        vkEnumeratePhysicalDevices(instance_, &deviceCount, devices.data());

        int bestScore = -1;
        for (VkPhysicalDevice device : devices) {
            int score = scorePhysicalDevice(device);
            if (score > bestScore) {
                bestScore = score;
                physicalDevice_ = device;
            }
        }
        if (physicalDevice_ == VK_NULL_HANDLE) {
            throw std::runtime_error("Nenhuma GPU adequada com Vulkan 1.3+/1.4 (dynamicRendering & synchronization2)");
        }
    }

    void createLogicalDevice() {
        QueueFamilyIndices indices = findQueueFamilies(physicalDevice_);
        std::set<uint32_t> uniqueQueueFamilies = {
            indices.graphicsFamily.value(),
            indices.presentFamily.value(),
        };

        float queuePriority = 1.0f;
        std::vector<VkDeviceQueueCreateInfo> queueCreateInfos;
        for (uint32_t queueFamily : uniqueQueueFamilies) {
            VkDeviceQueueCreateInfo queueCreateInfo{};
            queueCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
            queueCreateInfo.queueFamilyIndex = queueFamily;
            queueCreateInfo.queueCount = 1;
            queueCreateInfo.pQueuePriorities = &queuePriority;
            queueCreateInfos.push_back(queueCreateInfo);
        }

        VkPhysicalDeviceVulkan13Features vulkan13Features{};
        vulkan13Features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
        vulkan13Features.dynamicRendering = VK_TRUE;
        vulkan13Features.synchronization2 = VK_TRUE;

        VkPhysicalDeviceFeatures deviceFeatures{};

        VkDeviceCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
        createInfo.pNext = &vulkan13Features;
        createInfo.queueCreateInfoCount = static_cast<uint32_t>(queueCreateInfos.size());
        createInfo.pQueueCreateInfos = queueCreateInfos.data();
        createInfo.pEnabledFeatures = &deviceFeatures;
        createInfo.enabledExtensionCount = static_cast<uint32_t>(kDeviceExtensions.size());
        createInfo.ppEnabledExtensionNames = kDeviceExtensions.data();

        vkCheck(vkCreateDevice(physicalDevice_, &createInfo, nullptr, &device_), "vkCreateDevice");

        vkGetDeviceQueue(device_, indices.graphicsFamily.value(), 0, &graphicsQueue_);
        vkGetDeviceQueue(device_, indices.presentFamily.value(), 0, &presentQueue_);
    }

    uint32_t findMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags properties) const {
        VkPhysicalDeviceMemoryProperties memProperties{};
        vkGetPhysicalDeviceMemoryProperties(physicalDevice_, &memProperties);

        for (uint32_t i = 0; i < memProperties.memoryTypeCount; ++i) {
            if ((typeFilter & (1u << i)) &&
                (memProperties.memoryTypes[i].propertyFlags & properties) == properties) {
                return i;
            }
        }
        throw std::runtime_error("Falha ao encontrar tipo de memoria adequado");
    }

    VkFormat findDepthFormat() const {
        const std::array<VkFormat, 3> candidates = {
            VK_FORMAT_D32_SFLOAT,
            VK_FORMAT_D32_SFLOAT_S8_UINT,
            VK_FORMAT_D24_UNORM_S8_UINT,
        };
        for (VkFormat format : candidates) {
            VkFormatProperties props{};
            vkGetPhysicalDeviceFormatProperties(physicalDevice_, format, &props);
            if (props.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) {
                return format;
            }
        }
        throw std::runtime_error("Nenhum formato de depth buffer suportado");
    }

    static bool hasStencilComponent(VkFormat format) {
        return format == VK_FORMAT_D32_SFLOAT_S8_UINT || format == VK_FORMAT_D24_UNORM_S8_UINT;
    }

    VkSurfaceFormatKHR chooseSwapSurfaceFormat(const std::vector<VkSurfaceFormatKHR>& formats) const {
        for (const auto& available : formats) {
            if (available.format == VK_FORMAT_B8G8R8A8_SRGB &&
                available.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
                return available;
            }
        }
        return formats[0];
    }

    VkPresentModeKHR chooseSwapPresentMode(const std::vector<VkPresentModeKHR>& presentModes) const {
        for (VkPresentModeKHR mode : presentModes) {
            if (mode == VK_PRESENT_MODE_MAILBOX_KHR) {
                return mode;
            }
        }
        return VK_PRESENT_MODE_FIFO_KHR;
    }

    VkExtent2D chooseSwapExtent(const VkSurfaceCapabilitiesKHR& capabilities) const {
        if (capabilities.currentExtent.width != std::numeric_limits<uint32_t>::max()) {
            return capabilities.currentExtent;
        }
        VkExtent2D actualExtent = {width_, height_};
        actualExtent.width = std::clamp(
            actualExtent.width,
            capabilities.minImageExtent.width,
            capabilities.maxImageExtent.width);
        actualExtent.height = std::clamp(
            actualExtent.height,
            capabilities.minImageExtent.height,
            capabilities.maxImageExtent.height);
        return actualExtent;
    }

    void createSwapChain() {
        SwapChainSupportDetails support = querySwapChainSupport(physicalDevice_);
        VkSurfaceFormatKHR surfaceFormat = chooseSwapSurfaceFormat(support.formats);
        VkPresentModeKHR presentMode = chooseSwapPresentMode(support.presentModes);
        VkExtent2D extent = chooseSwapExtent(support.capabilities);

        uint32_t imageCount = support.capabilities.minImageCount + 1;
        if (support.capabilities.maxImageCount > 0 &&
            imageCount > support.capabilities.maxImageCount) {
            imageCount = support.capabilities.maxImageCount;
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

        QueueFamilyIndices indices = findQueueFamilies(physicalDevice_);
        std::array<uint32_t, 2> queueFamilyIndices = {
            indices.graphicsFamily.value(),
            indices.presentFamily.value(),
        };
        if (indices.graphicsFamily != indices.presentFamily) {
            createInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
            createInfo.queueFamilyIndexCount = 2;
            createInfo.pQueueFamilyIndices = queueFamilyIndices.data();
        } else {
            createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        }

        createInfo.preTransform = support.capabilities.currentTransform;
        createInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        createInfo.presentMode = presentMode;
        createInfo.clipped = VK_TRUE;
        createInfo.oldSwapchain = VK_NULL_HANDLE;

        vkCheck(vkCreateSwapchainKHR(device_, &createInfo, nullptr, &swapChain_), "vkCreateSwapchainKHR");

        vkGetSwapchainImagesKHR(device_, swapChain_, &imageCount, nullptr);
        swapChainImages_.resize(imageCount);
        vkGetSwapchainImagesKHR(device_, swapChain_, &imageCount, swapChainImages_.data());

        swapChainImageFormat_ = surfaceFormat.format;
        swapChainExtent_ = extent;
    }

    VkImageView createImageView(VkImage image, VkFormat format, VkImageAspectFlags aspectFlags) const {
        VkImageViewCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        createInfo.image = image;
        createInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        createInfo.format = format;
        createInfo.subresourceRange.aspectMask = aspectFlags;
        createInfo.subresourceRange.baseMipLevel = 0;
        createInfo.subresourceRange.levelCount = 1;
        createInfo.subresourceRange.baseArrayLayer = 0;
        createInfo.subresourceRange.layerCount = 1;

        VkImageView imageView = VK_NULL_HANDLE;
        vkCheck(vkCreateImageView(device_, &createInfo, nullptr, &imageView), "vkCreateImageView");
        return imageView;
    }

    void createImageViews() {
        swapChainImageViews_.resize(swapChainImages_.size());
        for (size_t i = 0; i < swapChainImages_.size(); ++i) {
            swapChainImageViews_[i] = createImageView(
                swapChainImages_[i], swapChainImageFormat_, VK_IMAGE_ASPECT_COLOR_BIT);
        }
    }

    void createDepthResources() {
        depthFormat_ = findDepthFormat();

        VkImageCreateInfo imageInfo{};
        imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
        imageInfo.imageType = VK_IMAGE_TYPE_2D;
        imageInfo.extent.width = swapChainExtent_.width;
        imageInfo.extent.height = swapChainExtent_.height;
        imageInfo.extent.depth = 1;
        imageInfo.mipLevels = 1;
        imageInfo.arrayLayers = 1;
        imageInfo.format = depthFormat_;
        imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
        imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        imageInfo.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
        imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
        imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

        vkCheck(vkCreateImage(device_, &imageInfo, nullptr, &depthImage_), "vkCreateImage(depth)");

        VkMemoryRequirements memRequirements{};
        vkGetImageMemoryRequirements(device_, depthImage_, &memRequirements);

        VkMemoryAllocateInfo allocInfo{};
        allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        allocInfo.allocationSize = memRequirements.size;
        allocInfo.memoryTypeIndex = findMemoryType(
            memRequirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);

        vkCheck(vkAllocateMemory(device_, &allocInfo, nullptr, &depthImageMemory_), "vkAllocateMemory(depth)");
        vkCheck(vkBindImageMemory(device_, depthImage_, depthImageMemory_, 0), "vkBindImageMemory(depth)");

        depthImageView_ = createImageView(depthImage_, depthFormat_, VK_IMAGE_ASPECT_DEPTH_BIT);
    }

    VkShaderModule createShaderModule(const std::vector<uint32_t>& code) const {
        VkShaderModuleCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        createInfo.codeSize = code.size() * sizeof(uint32_t);
        createInfo.pCode = code.data();

        VkShaderModule shaderModule = VK_NULL_HANDLE;
        vkCheck(vkCreateShaderModule(device_, &createInfo, nullptr, &shaderModule), "vkCreateShaderModule");
        return shaderModule;
    }

    VkPipeline createGraphicsPipeline(
        VkShaderModule vertShaderModule,
        VkShaderModule fragShaderModule,
        VkPrimitiveTopology topology,
        bool enableBlending,
        bool depthTestEnable,
        bool depthWriteEnable) const {
        VkPipelineShaderStageCreateInfo vertStage{};
        vertStage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        vertStage.stage = VK_SHADER_STAGE_VERTEX_BIT;
        vertStage.module = vertShaderModule;
        vertStage.pName = "main";

        VkPipelineShaderStageCreateInfo fragStage{};
        fragStage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        fragStage.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
        fragStage.module = fragShaderModule;
        fragStage.pName = "main";

        std::array<VkPipelineShaderStageCreateInfo, 2> shaderStages = {vertStage, fragStage};

        auto bindingDesc = Vertex::bindingDescription();
        auto attrDescs = Vertex::attributeDescriptions();

        VkPipelineVertexInputStateCreateInfo vertexInputInfo{};
        vertexInputInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
        vertexInputInfo.vertexBindingDescriptionCount = 1;
        vertexInputInfo.pVertexBindingDescriptions = &bindingDesc;
        vertexInputInfo.vertexAttributeDescriptionCount = static_cast<uint32_t>(attrDescs.size());
        vertexInputInfo.pVertexAttributeDescriptions = attrDescs.data();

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
        rasterizer.depthClampEnable = VK_FALSE;
        rasterizer.rasterizerDiscardEnable = VK_FALSE;
        rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
        rasterizer.lineWidth = 1.0f;
        rasterizer.cullMode = VK_CULL_MODE_NONE;
        rasterizer.frontFace = VK_FRONT_FACE_CLOCKWISE;
        rasterizer.depthBiasEnable = VK_FALSE;

        VkPipelineMultisampleStateCreateInfo multisampling{};
        multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
        multisampling.sampleShadingEnable = VK_FALSE;
        multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

        VkPipelineDepthStencilStateCreateInfo depthStencil{};
        depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
        depthStencil.depthTestEnable = depthTestEnable ? VK_TRUE : VK_FALSE;
        depthStencil.depthWriteEnable = depthWriteEnable ? VK_TRUE : VK_FALSE;
        depthStencil.depthCompareOp = VK_COMPARE_OP_LESS;
        depthStencil.depthBoundsTestEnable = VK_FALSE;
        depthStencil.stencilTestEnable = VK_FALSE;

        VkPipelineColorBlendAttachmentState colorBlendAttachment{};
        colorBlendAttachment.colorWriteMask =
            VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
            VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
        if (enableBlending) {
            colorBlendAttachment.blendEnable = VK_TRUE;
            colorBlendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
            colorBlendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            colorBlendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
            colorBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            colorBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
            colorBlendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;
        } else {
            colorBlendAttachment.blendEnable = VK_FALSE;
        }

        VkPipelineColorBlendStateCreateInfo colorBlending{};
        colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        colorBlending.logicOpEnable = VK_FALSE;
        colorBlending.attachmentCount = 1;
        colorBlending.pAttachments = &colorBlendAttachment;

        std::array<VkDynamicState, 2> dynamicStates = {
            VK_DYNAMIC_STATE_VIEWPORT,
            VK_DYNAMIC_STATE_SCISSOR,
        };
        VkPipelineDynamicStateCreateInfo dynamicState{};
        dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
        dynamicState.dynamicStateCount = static_cast<uint32_t>(dynamicStates.size());
        dynamicState.pDynamicStates = dynamicStates.data();

        VkPipelineRenderingCreateInfo renderingInfo{};
        renderingInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
        renderingInfo.colorAttachmentCount = 1;
        renderingInfo.pColorAttachmentFormats = &swapChainImageFormat_;
        renderingInfo.depthAttachmentFormat = depthFormat_;

        VkGraphicsPipelineCreateInfo pipelineInfo{};
        pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        pipelineInfo.pNext = &renderingInfo;
        pipelineInfo.stageCount = static_cast<uint32_t>(shaderStages.size());
        pipelineInfo.pStages = shaderStages.data();
        pipelineInfo.pVertexInputState = &vertexInputInfo;
        pipelineInfo.pInputAssemblyState = &inputAssembly;
        pipelineInfo.pViewportState = &viewportState;
        pipelineInfo.pRasterizationState = &rasterizer;
        pipelineInfo.pMultisampleState = &multisampling;
        pipelineInfo.pDepthStencilState = &depthStencil;
        pipelineInfo.pColorBlendState = &colorBlending;
        pipelineInfo.pDynamicState = &dynamicState;
        pipelineInfo.layout = pipelineLayout_;
        pipelineInfo.renderPass = VK_NULL_HANDLE;

        VkPipeline pipeline = VK_NULL_HANDLE;
        vkCheck(
            vkCreateGraphicsPipelines(
                device_, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &pipeline),
            "vkCreateGraphicsPipelines");
        return pipeline;
    }

    void createPipelines() {
        VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
        pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        vkCheck(
            vkCreatePipelineLayout(device_, &pipelineLayoutInfo, nullptr, &pipelineLayout_),
            "vkCreatePipelineLayout");

        VkShaderModule vertShaderModule = createShaderModule(kVertSpv);
        VkShaderModule fragShaderModule = createShaderModule(kFragSpv);
        VkShaderModule lensFragShaderModule = createShaderModule(kLensFragSpv);

        // Pipeline 1a: partes ocluidas das letras (linhas azul escuro atras da lente, gravando no Z-buffer)
        wireframePipeline_ = createGraphicsPipeline(
            vertShaderModule,
            fragShaderModule,
            VK_PRIMITIVE_TOPOLOGY_LINE_LIST,
            false,
            true,
            true);

        // Pipeline 1b: partes nao-ocluidas das letras (tracos mais grossos em TRIANGLE_LIST, gravando no Z-buffer)
        thickLinePipeline_ = createGraphicsPipeline(
            vertShaderModule,
            fragShaderModule,
            VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
            false,
            true,
            true);

        // Pipeline 2: triangulo como lente NPR estilizada (alpha blending, le o Z-buffer)
        trianglePipeline_ = createGraphicsPipeline(
            vertShaderModule,
            lensFragShaderModule,
            VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
            true,
            true,
            false);

        // Pipeline 3: marcador NPR de A e bordas das viewports (sem depth test)
        hudPipeline_ = createGraphicsPipeline(
            vertShaderModule,
            fragShaderModule,
            VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
            true,
            false,
            false);

        vkDestroyShaderModule(device_, lensFragShaderModule, nullptr);
        vkDestroyShaderModule(device_, fragShaderModule, nullptr);
        vkDestroyShaderModule(device_, vertShaderModule, nullptr);
    }

    void createVertexBuffer() {
        letterCurves_ = createLetterNurbsDefinitions();

        vertexBuffers_.resize(kMaxFramesInFlight, VK_NULL_HANDLE);
        vertexBufferMemories_.resize(kMaxFramesInFlight, VK_NULL_HANDLE);
        vertexBufferMapped_.resize(kMaxFramesInFlight, nullptr);
        frameSlices_.resize(kMaxFramesInFlight);
        frameUploadGenerations_.assign(kMaxFramesInFlight, 0);

        const VkDeviceSize bufferSize = sizeof(Vertex) * kMaxVertexBufferCapacity;

        for (int i = 0; i < kMaxFramesInFlight; ++i) {
            VkBufferCreateInfo bufferInfo{};
            bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
            bufferInfo.size = bufferSize;
            bufferInfo.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
            bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

            vkCheck(vkCreateBuffer(device_, &bufferInfo, nullptr, &vertexBuffers_[i]), "vkCreateBuffer");

            VkMemoryRequirements memRequirements{};
            vkGetBufferMemoryRequirements(device_, vertexBuffers_[i], &memRequirements);

            VkMemoryAllocateInfo allocInfo{};
            allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
            allocInfo.allocationSize = memRequirements.size;
            allocInfo.memoryTypeIndex = findMemoryType(
                memRequirements.memoryTypeBits,
                VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

            vkCheck(
                vkAllocateMemory(device_, &allocInfo, nullptr, &vertexBufferMemories_[i]),
                "vkAllocateMemory(vertex)");
            vkCheck(
                vkBindBufferMemory(device_, vertexBuffers_[i], vertexBufferMemories_[i], 0),
                "vkBindBufferMemory(vertex)");
            vkCheck(
                vkMapMemory(device_, vertexBufferMemories_[i], 0, bufferSize, 0, &vertexBufferMapped_[i]),
                "vkMapMemory(vertex)");
        }

        viewDirty_ = true;
    }

    void createCommandPool() {
        QueueFamilyIndices queueFamilyIndices = findQueueFamilies(physicalDevice_);

        VkCommandPoolCreateInfo poolInfo{};
        poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        poolInfo.queueFamilyIndex = queueFamilyIndices.graphicsFamily.value();

        vkCheck(vkCreateCommandPool(device_, &poolInfo, nullptr, &commandPool_), "vkCreateCommandPool");
    }

    void createCommandBuffers() {
        commandBuffers_.resize(kMaxFramesInFlight);

        VkCommandBufferAllocateInfo allocInfo{};
        allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        allocInfo.commandPool = commandPool_;
        allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocInfo.commandBufferCount = static_cast<uint32_t>(commandBuffers_.size());

        vkCheck(
            vkAllocateCommandBuffers(device_, &allocInfo, commandBuffers_.data()),
            "vkAllocateCommandBuffers");
    }

    void createSyncObjects() {
        imageAvailableSemaphores_.resize(kMaxFramesInFlight);
        inFlightFences_.resize(kMaxFramesInFlight);
        renderFinishedSemaphores_.resize(swapChainImages_.size());

        VkSemaphoreCreateInfo semaphoreInfo{};
        semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

        VkFenceCreateInfo fenceInfo{};
        fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

        for (int i = 0; i < kMaxFramesInFlight; ++i) {
            vkCheck(
                vkCreateSemaphore(device_, &semaphoreInfo, nullptr, &imageAvailableSemaphores_[i]),
                "vkCreateSemaphore(imageAvailable)");
            vkCheck(
                vkCreateFence(device_, &fenceInfo, nullptr, &inFlightFences_[i]),
                "vkCreateFence");
        }

        for (size_t i = 0; i < renderFinishedSemaphores_.size(); ++i) {
            vkCheck(
                vkCreateSemaphore(device_, &semaphoreInfo, nullptr, &renderFinishedSemaphores_[i]),
                "vkCreateSemaphore(renderFinished)");
        }
    }

    void cleanupSwapChain() {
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

        for (VkImageView imageView : swapChainImageViews_) {
            vkDestroyImageView(device_, imageView, nullptr);
        }
        swapChainImageViews_.clear();

        if (swapChain_ != VK_NULL_HANDLE) {
            vkDestroySwapchainKHR(device_, swapChain_, nullptr);
            swapChain_ = VK_NULL_HANDLE;
        }
    }

    void recreateSwapChain() {
        while (width_ == 0 || height_ == 0) {
            XEvent event{};
            XNextEvent(display_, &event);
            handleEvent(event);
            if (!running_) {
                return;
            }
        }

        vkDeviceWaitIdle(device_);
        cleanupSwapChain();

        for (VkSemaphore sem : renderFinishedSemaphores_) {
            vkDestroySemaphore(device_, sem, nullptr);
        }

        createSwapChain();
        createImageViews();
        createDepthResources();
        viewDirty_ = true;

        renderFinishedSemaphores_.resize(swapChainImages_.size());
        VkSemaphoreCreateInfo semaphoreInfo{};
        semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        for (size_t i = 0; i < renderFinishedSemaphores_.size(); ++i) {
            vkCheck(
                vkCreateSemaphore(device_, &semaphoreInfo, nullptr, &renderFinishedSemaphores_[i]),
                "vkCreateSemaphore(renderFinished)");
        }
    }

    void recordCommandBuffer(VkCommandBuffer commandBuffer, uint32_t imageIndex) const {
        VkCommandBufferBeginInfo beginInfo{};
        beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        vkCheck(vkBeginCommandBuffer(commandBuffer, &beginInfo), "vkBeginCommandBuffer");

        const VkImageAspectFlags depthBarrierAspect = hasStencilComponent(depthFormat_)
            ? (VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT)
            : VK_IMAGE_ASPECT_DEPTH_BIT;

        std::array<VkImageMemoryBarrier2, 2> preBarriers{};
        preBarriers[0].sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
        preBarriers[0].srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        preBarriers[0].srcAccessMask = 0;
        preBarriers[0].dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        preBarriers[0].dstAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
        preBarriers[0].oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        preBarriers[0].newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        preBarriers[0].image = swapChainImages_[imageIndex];
        preBarriers[0].subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};

        preBarriers[1].sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
        preBarriers[1].srcStageMask =
            VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
        preBarriers[1].srcAccessMask = 0;
        preBarriers[1].dstStageMask =
            VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
        preBarriers[1].dstAccessMask = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        preBarriers[1].oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        preBarriers[1].newLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
        preBarriers[1].image = depthImage_;
        preBarriers[1].subresourceRange = {depthBarrierAspect, 0, 1, 0, 1};

        VkDependencyInfo preDep{};
        preDep.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
        preDep.imageMemoryBarrierCount = static_cast<uint32_t>(preBarriers.size());
        preDep.pImageMemoryBarriers = preBarriers.data();
        vkCmdPipelineBarrier2(commandBuffer, &preDep);

        VkRenderingAttachmentInfo colorAttachment{};
        colorAttachment.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        colorAttachment.imageView = swapChainImageViews_[imageIndex];
        colorAttachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        colorAttachment.clearValue.color = {{0.05f, 0.05f, 0.08f, 1.0f}};

        VkRenderingAttachmentInfo depthAttachment{};
        depthAttachment.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        depthAttachment.imageView = depthImageView_;
        depthAttachment.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
        depthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        depthAttachment.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        depthAttachment.clearValue.depthStencil = {1.0f, 0};

        VkRenderingInfo renderingInfo{};
        renderingInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
        renderingInfo.renderArea = {{0, 0}, swapChainExtent_};
        renderingInfo.layerCount = 1;
        renderingInfo.colorAttachmentCount = 1;
        renderingInfo.pColorAttachments = &colorAttachment;
        renderingInfo.pDepthAttachment = &depthAttachment;

        vkCmdBeginRendering(commandBuffer, &renderingInfo);

        VkDeviceSize offsets[] = {0};
        vkCmdBindVertexBuffers(commandBuffer, 0, 1, &vertexBuffers_[currentFrame_], offsets);

        for (size_t vpIdx = 0; vpIdx < kViewportCount; ++vpIdx) {
            const ViewportRect rect = getViewportRect(
                vpIdx, swapChainExtent_.width, swapChainExtent_.height);

            VkViewport viewport{};
            viewport.x = static_cast<float>(rect.x);
            viewport.y = static_cast<float>(rect.y);
            viewport.width = static_cast<float>(rect.width);
            viewport.height = static_cast<float>(rect.height);
            viewport.minDepth = 0.0f;
            viewport.maxDepth = 1.0f;
            vkCmdSetViewport(commandBuffer, 0, 1, &viewport);

            VkRect2D scissor{};
            scissor.offset = {static_cast<int32_t>(rect.x), static_cast<int32_t>(rect.y)};
            scissor.extent = {rect.width, rect.height};
            vkCmdSetScissor(commandBuffer, 0, 1, &scissor);

            const ViewportDrawSlice& slice = frameSlices_[currentFrame_][vpIdx];
            uint32_t firstVertex = slice.firstVertex;

            // 1a) Partes ocluidas das curvas (azul escuro atraves da lente) gravando no Z-buffer
            if (slice.occludedLetterCount > 0) {
                vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, wireframePipeline_);
                vkCmdDraw(commandBuffer, slice.occludedLetterCount, 1, firstVertex, 0);
                firstVertex += slice.occludedLetterCount;
            }

            // 1b) Partes nao-ocluidas das curvas (mais grossas) gravando no Z-buffer
            if (slice.thickLetterCount > 0) {
                vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, thickLinePipeline_);
                vkCmdDraw(commandBuffer, slice.thickLetterCount, 1, firstVertex, 0);
                firstVertex += slice.thickLetterCount;
            }

            // 2) Desenha o triangulo semitransparente testando o Z-buffer
            if (slice.triangleCount > 0) {
                vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, trianglePipeline_);
                vkCmdDraw(commandBuffer, slice.triangleCount, 1, firstVertex, 0);
                firstVertex += slice.triangleCount;
            }

            // 3) Marcador NPR no vertice A, rotulo "A" e borda da viewport
            if (slice.hudCount > 0) {
                vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, hudPipeline_);
                vkCmdDraw(commandBuffer, slice.hudCount, 1, firstVertex, 0);
            }
        }

        vkCmdEndRendering(commandBuffer);

        VkImageMemoryBarrier2 postBarrier{};
        postBarrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
        postBarrier.srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        postBarrier.srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
        postBarrier.dstStageMask = VK_PIPELINE_STAGE_2_NONE;
        postBarrier.dstAccessMask = 0;
        postBarrier.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        postBarrier.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        postBarrier.image = swapChainImages_[imageIndex];
        postBarrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};

        VkDependencyInfo postDep{};
        postDep.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
        postDep.imageMemoryBarrierCount = 1;
        postDep.pImageMemoryBarriers = &postBarrier;
        vkCmdPipelineBarrier2(commandBuffer, &postDep);

        vkCheck(vkEndCommandBuffer(commandBuffer), "vkEndCommandBuffer");
    }

    void drawFrame() {
        vkWaitForFences(device_, 1, &inFlightFences_[currentFrame_], VK_TRUE, UINT64_MAX);

        uint32_t imageIndex = 0;
        VkResult result = vkAcquireNextImageKHR(
            device_,
            swapChain_,
            UINT64_MAX,
            imageAvailableSemaphores_[currentFrame_],
            VK_NULL_HANDLE,
            &imageIndex);

        if (result == VK_ERROR_OUT_OF_DATE_KHR) {
            recreateSwapChain();
            return;
        }
        if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR) {
            vkCheck(result, "vkAcquireNextImageKHR");
        }

        vkResetFences(device_, 1, &inFlightFences_[currentFrame_]);

        updateAdaptiveSceneIfNeeded();
        if (frameUploadGenerations_[currentFrame_] != sceneGeneration_) {
            const size_t totalToCopy = std::min(cachedVertices_.size(), kMaxVertexBufferCapacity);
            if (totalToCopy > 0) {
                std::memcpy(
                    vertexBufferMapped_[currentFrame_],
                    cachedVertices_.data(),
                    sizeof(Vertex) * totalToCopy);
            }
            for (size_t vpIdx = 0; vpIdx < kViewportCount; ++vpIdx) {
                const ViewportDrawSlice& src = cachedSlices_[vpIdx];
                ViewportDrawSlice dst{};
                if (src.firstVertex < totalToCopy) {
                    size_t rem = totalToCopy - src.firstVertex;
                    dst.firstVertex = src.firstVertex;
                    dst.occludedLetterCount = static_cast<uint32_t>(std::min<size_t>(src.occludedLetterCount, rem));
                    rem -= dst.occludedLetterCount;
                    dst.thickLetterCount = static_cast<uint32_t>(std::min<size_t>(src.thickLetterCount, rem));
                    rem -= dst.thickLetterCount;
                    dst.triangleCount = static_cast<uint32_t>(std::min<size_t>(src.triangleCount, rem));
                    rem -= dst.triangleCount;
                    dst.hudCount = static_cast<uint32_t>(std::min<size_t>(src.hudCount, rem));
                }
                frameSlices_[currentFrame_][vpIdx] = dst;
            }
            frameUploadGenerations_[currentFrame_] = sceneGeneration_;
        }

        vkResetCommandBuffer(commandBuffers_[currentFrame_], 0);
        recordCommandBuffer(commandBuffers_[currentFrame_], imageIndex);

        VkSemaphoreSubmitInfo waitSemaphoreInfo{};
        waitSemaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
        waitSemaphoreInfo.semaphore = imageAvailableSemaphores_[currentFrame_];
        waitSemaphoreInfo.stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;

        VkCommandBufferSubmitInfo cmdBufferInfo{};
        cmdBufferInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
        cmdBufferInfo.commandBuffer = commandBuffers_[currentFrame_];

        VkSemaphoreSubmitInfo signalSemaphoreInfo{};
        signalSemaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
        signalSemaphoreInfo.semaphore = renderFinishedSemaphores_[imageIndex];
        signalSemaphoreInfo.stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;

        VkSubmitInfo2 submitInfo{};
        submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
        submitInfo.waitSemaphoreInfoCount = 1;
        submitInfo.pWaitSemaphoreInfos = &waitSemaphoreInfo;
        submitInfo.commandBufferInfoCount = 1;
        submitInfo.pCommandBufferInfos = &cmdBufferInfo;
        submitInfo.signalSemaphoreInfoCount = 1;
        submitInfo.pSignalSemaphoreInfos = &signalSemaphoreInfo;

        vkCheck(
            vkQueueSubmit2(graphicsQueue_, 1, &submitInfo, inFlightFences_[currentFrame_]),
            "vkQueueSubmit2");

        VkSemaphore presentWaitSemaphores[] = {renderFinishedSemaphores_[imageIndex]};
        VkSwapchainKHR swapChains[] = {swapChain_};
        VkPresentInfoKHR presentInfo{};
        presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
        presentInfo.waitSemaphoreCount = 1;
        presentInfo.pWaitSemaphores = presentWaitSemaphores;
        presentInfo.swapchainCount = 1;
        presentInfo.pSwapchains = swapChains;
        presentInfo.pImageIndices = &imageIndex;

        result = vkQueuePresentKHR(presentQueue_, &presentInfo);
        if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR || framebufferResized_) {
            framebufferResized_ = false;
            recreateSwapChain();
        } else if (result != VK_SUCCESS) {
            vkCheck(result, "vkQueuePresentKHR");
        }

        currentFrame_ = (currentFrame_ + 1) % kMaxFramesInFlight;
    }

    void handleKeyPress(XKeyEvent& keyEvent) {
        constexpr double kRotateStepRad = 0.08;
        constexpr double kKeyZoomInFactor = 1.15;
        constexpr double kKeyZoomOutFactor = 1.0 / kKeyZoomInFactor;

        KeySym key = XLookupKeysym(&keyEvent, 0);
        switch (key) {
            case XK_Escape:
                running_ = false;
                break;
            case XK_Left:
            case XK_a:
            case XK_A:
                rotateByScreenDelta(-kRotateStepRad, 0.0);
                break;
            case XK_Right:
            case XK_d:
            case XK_D:
                rotateByScreenDelta(kRotateStepRad, 0.0);
                break;
            case XK_Up:
            case XK_w:
            case XK_W:
                rotateByScreenDelta(0.0, -kRotateStepRad);
                break;
            case XK_Down:
            case XK_s:
            case XK_S:
                rotateByScreenDelta(0.0, kRotateStepRad);
                break;
            case XK_q:
            case XK_Q:
                rollByAngle(kRotateStepRad);
                break;
            case XK_e:
            case XK_E:
                rollByAngle(-kRotateStepRad);
                break;
            case XK_plus:
            case XK_equal:
            case XK_KP_Add:
                zoomAtPixel(kKeyZoomInFactor, lastMouseX_, lastMouseY_);
                break;
            case XK_minus:
            case XK_underscore:
            case XK_KP_Subtract:
                zoomAtPixel(kKeyZoomOutFactor, lastMouseX_, lastMouseY_);
                break;
            case XK_r:
            case XK_R:
            case XK_space:
                resetView();
                break;
            default:
                break;
        }
    }

    void handleEvent(XEvent& event) {
        constexpr double kMouseRotateSensitivity = 0.008;
        constexpr double kMouseZoomSensitivity = 0.008;
        constexpr double kWheelZoomInFactor = 1.15;
        constexpr double kWheelZoomOutFactor = 1.0 / kWheelZoomInFactor;

        switch (event.type) {
            case ClientMessage:
                if (static_cast<Atom>(event.xclient.data.l[0]) == wmDeleteMessage_) {
                    running_ = false;
                }
                break;
            case KeyPress:
                handleKeyPress(event.xkey);
                break;
            case ButtonPress:
                lastMouseX_ = event.xbutton.x;
                lastMouseY_ = event.xbutton.y;
                if (event.xbutton.button == Button1) {
                    draggingRotate_ = true;
                } else if (event.xbutton.button == Button2) {
                    draggingPan_ = true;
                } else if (event.xbutton.button == Button3) {
                    draggingZoom_ = true;
                    zoomAnchorX_ = event.xbutton.x;
                    zoomAnchorY_ = event.xbutton.y;
                } else if (event.xbutton.button == Button4) {
                    zoomAtPixel(kWheelZoomInFactor, event.xbutton.x, event.xbutton.y);
                } else if (event.xbutton.button == Button5) {
                    zoomAtPixel(kWheelZoomOutFactor, event.xbutton.x, event.xbutton.y);
                }
                break;
            case ButtonRelease:
                if (event.xbutton.button == Button1) {
                    draggingRotate_ = false;
                } else if (event.xbutton.button == Button2) {
                    draggingPan_ = false;
                } else if (event.xbutton.button == Button3) {
                    draggingZoom_ = false;
                }
                break;
            case MotionNotify: {
                const int dx = event.xmotion.x - lastMouseX_;
                const int dy = event.xmotion.y - lastMouseY_;
                lastMouseX_ = event.xmotion.x;
                lastMouseY_ = event.xmotion.y;

                if (draggingRotate_ && (dx != 0 || dy != 0)) {
                    rotateByScreenDelta(
                        static_cast<double>(dx) * kMouseRotateSensitivity,
                        static_cast<double>(dy) * kMouseRotateSensitivity);
                }
                if (draggingPan_ && (dx != 0 || dy != 0)) {
                    panByPixels(dx, dy);
                }
                if (draggingZoom_ && dy != 0) {
                    zoomAtPixel(
                        std::exp(-static_cast<double>(dy) * kMouseZoomSensitivity),
                        zoomAnchorX_,
                        zoomAnchorY_);
                }
                break;
            }
            case ConfigureNotify: {
                const uint32_t newW = static_cast<uint32_t>(std::max(0, event.xconfigure.width));
                const uint32_t newH = static_cast<uint32_t>(std::max(0, event.xconfigure.height));
                if (newW != width_ || newH != height_) {
                    width_ = newW;
                    height_ = newH;
                    framebufferResized_ = true;
                }
                break;
            }
            default:
                break;
        }
    }

    void mainLoop() {
        while (running_) {
            while (XPending(display_) > 0) {
                XEvent event{};
                XNextEvent(display_, &event);
                handleEvent(event);
            }
            if (!running_) {
                break;
            }
            if (width_ > 0 && height_ > 0) {
                drawFrame();
            }
        }
        vkDeviceWaitIdle(device_);
    }

    void cleanup() {
        cleanupSwapChain();

        for (VkSemaphore sem : renderFinishedSemaphores_) {
            vkDestroySemaphore(device_, sem, nullptr);
        }
        for (VkSemaphore sem : imageAvailableSemaphores_) {
            vkDestroySemaphore(device_, sem, nullptr);
        }
        for (VkFence fence : inFlightFences_) {
            vkDestroyFence(device_, fence, nullptr);
        }

        for (size_t i = 0; i < vertexBuffers_.size(); ++i) {
            if (vertexBufferMapped_[i] != nullptr && vertexBufferMemories_[i] != VK_NULL_HANDLE) {
                vkUnmapMemory(device_, vertexBufferMemories_[i]);
                vertexBufferMapped_[i] = nullptr;
            }
            if (vertexBuffers_[i] != VK_NULL_HANDLE) {
                vkDestroyBuffer(device_, vertexBuffers_[i], nullptr);
                vertexBuffers_[i] = VK_NULL_HANDLE;
            }
            if (vertexBufferMemories_[i] != VK_NULL_HANDLE) {
                vkFreeMemory(device_, vertexBufferMemories_[i], nullptr);
                vertexBufferMemories_[i] = VK_NULL_HANDLE;
            }
        }

        vkDestroyCommandPool(device_, commandPool_, nullptr);
        vkDestroyPipeline(device_, hudPipeline_, nullptr);
        vkDestroyPipeline(device_, trianglePipeline_, nullptr);
        vkDestroyPipeline(device_, thickLinePipeline_, nullptr);
        vkDestroyPipeline(device_, wireframePipeline_, nullptr);
        vkDestroyPipelineLayout(device_, pipelineLayout_, nullptr);

        vkDestroyDevice(device_, nullptr);

        if (validationEnabled_ && debugMessenger_ != VK_NULL_HANDLE) {
            auto func = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(
                vkGetInstanceProcAddr(instance_, "vkDestroyDebugUtilsMessengerEXT"));
            if (func) {
                func(instance_, debugMessenger_, nullptr);
            }
        }

        vkDestroySurfaceKHR(instance_, surface_, nullptr);
        vkDestroyInstance(instance_, nullptr);

        if (display_) {
            XDestroyWindow(display_, window_);
            XCloseDisplay(display_);
        }
    }
};

}  // namespace

int main() {
    try {
        HelloNpr3App app;
        app.run();
    } catch (const std::exception& e) {
        std::cerr << "Erro: " << e.what() << "\n";
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
