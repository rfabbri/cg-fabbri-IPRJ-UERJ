# `hello-specs.cpp` — Pure-Vulkan Hardware, ALU, Cache & RAM Bandwidth Inspector

## 1. Overview
[`hello-specs.cpp`](hello-specs.cpp) uses **only the Vulkan API** (`<vulkan/vulkan.h>` linked against `libvulkan.so.1`, with no `/proc`, `/sys`, or OS hardware probes) to inspect every Vulkan physical device on the machine and benchmark ALU and memory/cache performance.

### Build & Run
```bash
g++ -std=c++17 -O2 -Wall -Wextra -I/home/aluno/vulkan/1.4.363.1/x86_64/include /home/aluno/cg-shadrique/hello-specs/hello-specs.cpp -l:libvulkan.so.1 -o /home/aluno/cg-shadrique/hello-specs/hello-specs
/home/aluno/cg-shadrique/hello-specs/hello-specs
```

---

## 2. Code Architecture (How It Works)

1. **Instance & Device Discovery (`VulkanInstance`)**
   - Queries the Vulkan loader version (`vkEnumerateInstanceVersion`), initializes `VkInstance`, and enumerates `VkPhysicalDevice` handles via `vkEnumeratePhysicalDevices`.

2. **Extensible Hardware Queries (`pNext` Chaining in `printDeviceSpecs`)**
   - Chains structs onto `vkGetPhysicalDeviceProperties2`:
     - `VkPhysicalDeviceDriverProperties` (driver name and version info)
     - `VkPhysicalDeviceSubgroupProperties` and `VkPhysicalDeviceSubgroupSizeControlProperties` (`subgroupSize` = SIMT lockstep lane width)
     - `VkPhysicalDeviceShaderCorePropertiesAMD` and `VkPhysicalDeviceShaderCoreProperties2AMD` (Shader Engines, active Compute Units, SIMDs/CU, wavefront size, SGPR/VGPR counts)
     - `VkPhysicalDevicePCIBusInfoPropertiesEXT` (PCI domain, bus, device, function)
   - Chains `VkPhysicalDeviceVulkan12Features` and `VkPhysicalDeviceVulkan13Features` onto `vkGetPhysicalDeviceFeatures2` to check supported ALU operand types (`FP64`, `FP16`, `INT64`, `INT16`, `INT8`, `shaderIntegerDotProduct`, `VK_KHR_shader_fma`).
   - Queries `vkGetPhysicalDeviceMemoryProperties2` (plus `VK_EXT_memory_budget`) for heap sizes, budgets, and memory cache flags (`HOST_CACHED`, `DEVICE_UNCACHED_AMD`).

3. **Reusable Logical Device Context (`VulkanDeviceContext`)**
   - RAII wrapper around `VkDevice`, a `COMPUTE | TRANSFER` `VkQueue`, `VkCommandPool`, `VkCommandBuffer`, a 2-slot `VkQueryPool` (`VK_QUERY_TYPE_TIMESTAMP`), and a `VkFence`.
   - Provides `submitAndTimeSeconds(...)`, converting GPU timestamp counter ticks into seconds using `limits.timestampPeriod * 1e-9`.

4. **Empirical ALU Benchmark (`benchmarkAluThroughput` + `kAluBenchSpv`)**
   - Embeds a compiled SPIR-V compute shader (`local_size_x = 64`) running 4 independent `fma(x, b, c)` dependency chains per iteration (`8 FLOPs/iter/thread`) across `1024` workgroups × `1024` iterations, computing FP32 throughput via `GFLOP/s = totalFlops / seconds / 10^9`.

5. **Empirical RAM & Cache Working-Set Sweep (`benchmarkCopyBandwidth`)**
   - Allocates `src` and `dst` `VkBuffer`s, runs 2 warmup `vkCmdCopyBuffer` passes plus a `vkCmdPipelineBarrier`, then times repeated copies across `256 KiB`, `1 MiB`, `4 MiB`, `16 MiB`, and `64 MiB` (as well as `Host-Visible RAM`), reporting both copy payload GB/s and total R+W DRAM traffic (`2 × payload`).

6. **Terminal UI (`Ui`)**
   - Uses UTF-8 box drawing, column-aware line wrapping (`displayColumns`), ANSI colors on interactive TTYs (`isatty` + `NO_COLOR`), and proportional `█░` bandwidth bars.

---

## 3. Measured Results on This Machine (Vulkan Loader `1.3.275`)

### Device #0 — `AMD Radeon Graphics (RADV RENOIR)` (`Integrated GPU`, `0x1002:0x1636`, `radv` / Mesa `25.2.8`)
- **SIMD / Topology:** `1` SE, `1` Array/SE, `7` active CUs, `28` SIMD units (`4`/CU, max `10` waves/SIMD), `64` lanes/wavefront.
- **ALU Types & Throughput:** `FP32, FP64, FP16, INT32, INT64, INT16, INT8`, `IntDotProduct=yes`; **`822.66 GFLOP/s`** (`0.653 ms`).
- **Cache / SRAM / Coherency:** `64 KiB` LDS/workgroup; `800` SGPRs (`3200 B`) and `256` VGPRs (`65536 B`) per SIMD; `64 B` `nonCoherentAtomSize`; `11` memory types (`3` `HOST_CACHED`, `4` `DEVICE_UNCACHED_AMD`).
- **Memory Heaps:** `1.36 GiB` `[HOST / SYSTEM]` + `2.72 GiB` `[DEVICE_LOCAL]`.
- **Bandwidth Sweep (`vkCmdCopyBuffer`):**
  - Host-Visible RAM: `18.53 GB/s` payload (`37.07 GB/s` R+W)
  - Working Set `256 KiB`: `110.72 GB/s` payload (`221.43 GB/s` R+W)
  - Working Set `1 MiB`: `21.21 GB/s` payload (`42.42 GB/s` R+W)
  - Working Set `4 MiB`: `21.16 GB/s` payload (`42.32 GB/s` R+W)
  - Working Set `16 MiB`: `21.17 GB/s` payload (`42.33 GB/s` R+W)
  - Working Set `64 MiB`: `17.82 GB/s` payload (`35.65 GB/s` R+W)

### Device #1 — `llvmpipe (LLVM 20.1.2, 256 bits)` (`CPU (Software Rasterizer)`)
- **Subgroup / ALU:** `8` lanes/subgroup; **`28.63 GFLOP/s`** (`18.751 ms`).
- **Memory / Cache:** `32 KiB` Shared Memory; `7.15 GiB` heap.
- **Bandwidth Sweep (`vkCmdCopyBuffer`):**
  - Host-Visible RAM: `12.45 GB/s` payload (`24.90 GB/s` R+W)
  - Working Set `256 KiB`: `28.15 GB/s` payload (`56.31 GB/s` R+W)
  - Working Set `1 MiB`: `51.67 GB/s` payload (`103.34 GB/s` R+W)
  - Working Set `4 MiB`: `23.58 GB/s` payload (`47.17 GB/s` R+W)
  - Working Set `16 MiB`: `15.38 GB/s` payload (`30.75 GB/s` R+W)
  - Working Set `64 MiB`: `12.95 GB/s` payload (`25.91 GB/s` R+W)

---

## 4. Vulkan API Boundaries
Using Vulkan alone cannot query:
- Physical host CPU specs (model, cores, CPU clocks, AVX flags)
- Shader/core clock frequencies in MHz (`timestampPeriod` is timer resolution, not core clock)
- Static L1/L2/L3 cache sizes in KB
- Max wattage / TDP
- Static DDR MT/s and bus width
