# Especificações de Hardware da Máquina

Documento gerado com base nas consultas diretas ao sistema operacional Linux (`lscpu`, `free -h`, `/proc/meminfo`, `lspci`, `sysfs/drm`) e à API Vulkan através do programa [hello-specs.cpp](hello-specs.cpp).

---

## 1. CPU

- **Modelo:** `AMD Ryzen 5 4600G with Radeon Graphics`
- **Arquitetura:** `x86_64` (32-bit / 64-bit, *Little Endian*, 48 bits de endereçamento físico e virtual)
- **Fabricante / Família:** `AuthenticAMD` (Family `23`, Model `96`, Stepping `1`)
- **Núcleos e Threads:** 6 núcleos físicos, 2 threads por núcleo (**12 CPUs lógicas**, `0-11`), 1 socket
- **Frequência (`lscpu`):**
  - Mínima: `1400 MHz` (`1,4 GHz`)
  - Máxima base reportada: `3700 MHz` (`3,7 GHz`)
  - *Frequency boost:* habilitado (`enabled`)
- **Memória Cache (soma de todas as instâncias):**
  - **L1d:** `192 KiB` (6 instâncias)
  - **L1i:** `192 KiB` (6 instâncias)
  - **L2:** `3 MiB` (6 instâncias)
  - **L3:** `8 MiB` (2 instâncias)
- **Virtualização:** `AMD-V`
- **NUMA:** 1 nó (`node0`, CPUs `0-11`)

---

## 2. Memória RAM e Swap

*(Valores observados no momento da coleta via `free -h` e `/proc/meminfo`)*

- **RAM total visível ao sistema (`MemTotal`):** `7,2 GiB` (`7.501.664 kB`; parte da RAM física instalada fica reservada para a GPU integrada)
- **Uso / Disponibilidade no momento da coleta:**
  - Usada: `3,6 GiB`
  - Livre (`free`): `289 MiB`
  - Buffers/cache: `3,5 GiB`
  - Compartilhada (`shared`): `116 MiB`
  - Disponível (`MemAvailable`): `3,6 GiB` (`3.680.568 kB`)
- **Swap (`SwapTotal`):** `4,0 GiB` (`4.194.300 kB`)

---

## 3. GPU e VRAM (Visão do Kernel Linux / DRM)

- **Controlador VGA (`lspci` `07:00.0`):** `Advanced Micro Devices, Inc. [AMD/ATI] Renoir [Radeon RX Vega 6 (Ryzen 4000/5000 Mobile Series)] [1002:1636] (rev c9)`
- **Controlador de Áudio (`07:00.1`):** `Advanced Micro Devices, Inc. [AMD/ATI] Renoir Radeon High Definition Audio Controller [1002:1637]`
- **Driver / Módulo do kernel:** `amdgpu`
- **VRAM dedicada (UMA reservada — `/sys/class/drm/card1/device/mem_info_vram_total`):** `512 MiB` (`536.870.912` bytes; `447.438.848` bytes / ~`426,7 MiB` em uso no momento da coleta)
- **Memória compartilhada GTT (`/sys/class/drm/card1/device/mem_info_gtt_total`):** ~`3,58 GiB` (`3.840.851.968` bytes; `310.493.184` bytes / ~`296,1 MiB` em uso no momento da coleta)

---

## 4. Especificações via API Vulkan (`hello-specs.cpp`)

**Loader Vulkan API:** `1.3.275` — **2 dispositivos físicos** encontrados.

### Dispositivo #0 — `AMD Radeon Graphics (RADV RENOIR)`

- **Modelo (`deviceName`):** `AMD Radeon Graphics (RADV RENOIR)`
- **Tipo (`deviceType`):** GPU Integrada (`IntegratedGpu`)
- **Vendor / Device ID:** `0x1002` / `0x1636`
- **API Vulkan suportada pelo dispositivo:** `1.4.318`
- **Driver:** `radv (Mesa 25.2.8-0ubuntu0.24.04.2)`
- **Memória `DEVICE_LOCAL` (Heap `#1`):** `2,72 GiB` (`2783 MiB`)
  - Orçamento disponível (`VK_EXT_memory_budget`): `2,34 GiB` (`2391 MiB`)
  - Em uso pelo processo na medição: `0,00 MiB`
  - *Observação:* por ser GPU integrada (APU), o heap `DEVICE_LOCAL` exposto pelo driver inclui memória compartilhada além dos `512 MiB` de carveout dedicado.
- **Unidades SIMD (via `VK_AMD_shader_core_properties` e `VK_AMD_shader_core_properties2`):**
  - Shader Engines: `1`
  - Shader Arrays / Engine: `1`
  - Compute Units / Shader Array: `7`
  - Compute Units ativos: `7`
  - Unidades SIMD / Compute Unit: `4`
  - **Total de unidades SIMD:** `28`
  - Wavefronts / SIMD: `10`
  - Tamanho do Wavefront (`wavefrontSize`): `64`
  - Threads / invocações residentes teóricas (AMD): `17.920`
- **Métricas portáteis de computação (Vulkan Core):**
  - `subgroupSize`: `64` threads por subgrupo
  - `maxComputeWorkGroupInvocations`: `1024`
  - `maxComputeWorkGroupSize`: `(1024, 1024, 1024)`
  - `maxComputeSharedMemorySize`: `65.536` bytes
  - Suporte a `shaderFloat64` (FP64): Sim
  - `timestampPeriod`: `10` ns por tick

### Dispositivo #1 — `llvmpipe (LLVM 20.1.2, 256 bits)`

- **Modelo (`deviceName`):** `llvmpipe (LLVM 20.1.2, 256 bits)`
- **Tipo (`deviceType`):** CPU / Rasterizador por Software (`Cpu`)
- **Vendor / Device ID:** `0x10005` / `0x0000`
- **API Vulkan suportada:** `1.4.318`
- **Driver:** `llvmpipe (Mesa 25.2.8-0ubuntu0.24.04.2 (LLVM 20.1.2))`
- **Memória `DEVICE_LOCAL` (Heap `#0`):** `7,15 GiB` (`7325 MiB`) | Orçamento disponível: `7,15 GiB` (`7325 MiB`) | Em uso na medição: `4,03 GiB` (`4124 MiB`)
- **Métricas portáteis de computação:**
  - `subgroupSize`: `8` threads por subgrupo
  - `maxComputeWorkGroupInvocations`: `1024`
  - `maxComputeWorkGroupSize`: `(1024, 1024, 1024)`
  - `maxComputeSharedMemorySize`: `32.768` bytes
  - Suporte a `shaderFloat64` (FP64): Sim
  - `timestampPeriod`: `1` ns por tick

---

## 5. Métricas não expostas diretamente pela API Vulkan

As métricas abaixo **não** são disponibilizadas diretamente pela especificação Vulkan (nem pelo driver nesta máquina), sendo apresentadas apenas as métricas de alto nível equivalentes:

- **Velocidade da VRAM (MHz / GB/s):** indisponível no Vulkan. *Alternativa:* consultar propriedades de `memoryTypes` (`DEVICE_LOCAL`, `HOST_VISIBLE`, `HOST_CACHED`) ou medir largura de banda empírica via cópia de buffers com timestamps Vulkan.
- **Quantidade física exata de ALUs de ponto flutuante:** indisponível de forma portátil no Vulkan (depende da largura física das ALUs na microarquitetura). *Alternativas:* `wavefrontSize` (`64`), `subgroupSize` (`64`), `maxComputeWorkGroupInvocations` (`1024`), `shaderFloat64`, e threads residentes teóricas via extensão AMD (`17.920`).
- **Clock da GPU (GHz):** indisponível no Vulkan. *Alternativa:* `timestampPeriod` (`10 ns` por tick no RADV), usado para medir tempo real de execução em GPU.
- **Potência máxima (TDP / Watts):** indisponível no Vulkan (não há telemetria de energia na API). *Alternativa:* `deviceType` (`IntegratedGpu` para a GPU principal).
