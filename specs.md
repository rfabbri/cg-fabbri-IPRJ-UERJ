# Especificações de Hardware (`hello-specs`)

Informações coletadas automaticamente via [hello-specs.cpp](file:///home/aluno/.cg-michelsilva/cg2026/MICHELCG2026/vk/basics/cmd/hello-specs.cpp):

## Sistema

- **Modelo da CPU:** AMD Ryzen 5 4600G with Radeon Graphics
- **Memória (RAM):** 7.15 GiB (7322 MiB)

## GPU 0

- **Modelo da GPU:** AMD Radeon Graphics (RADV RENOIR)
- **Quantidade de VRAM:** 0.50 GiB (512 MiB) (dedicada) / 2.72 GiB (2782 MiB) (Vulkan `DEVICE_LOCAL`)
- **Velocidade da VRAM:** 1600 MHz
- **Unidades SIMD:** 28
- **ALUs de Ponto Flutuante:** 448 (`7 CUs x 4 SIMDs/CU x 16 ALUs/SIMD`)
- **Clock da GPU (GHz):** 1.90 GHz
- **Watts Máximos:** Indisponível via Vulkan/sysfs

## Acesso via Vulkan: o que é direto, o que não é e como é obtido

A API Vulkan foca na abstração de comandos e memória da GPU, não na exposição de inventário completo do sistema ou telemetria física de hardware. Por isso, o [hello-specs.cpp](file:///home/aluno/.cg-michelsilva/cg2026/MICHELCG2026/vk/basics/cmd/hello-specs.cpp) combina chamadas Vulkan (core e extensões) com interfaces do Linux (`procfs` e `sysfs`).

### Resumo por especificação

| Especificação | Acesso direto via Vulkan? | Como o acesso é feito no `hello-specs.cpp` |
| --- | --- | --- |
| **Modelo da CPU** | **Não** | Leitura de `/proc/cpuinfo` (chave `model name`, com fallback para `Model`, `cpu model` ou `Hardware`). |
| **Memória (RAM)** | **Não** | Leitura de `/proc/meminfo` (`MemTotal` em KiB convertido para bytes) e tentativa de leitura do tipo/rótulo via `/sys/devices/system/edac/mc/mc*/(dimm*\|rank*)/dimm_mem_type`. |
| **Modelo da GPU** | **Sim (Core)** | `instance.enumeratePhysicalDevices()` (filtrando `eCpu`) + `physDevice.getProperties2(&props2)` lendo `properties.deviceName`. |
| **Quantidade de VRAM** | **Parcial (Core) + sysfs** | **Vulkan:** soma os heaps com flag `vk::MemoryHeapFlagBits::eDeviceLocal` via `physDevice.getMemoryProperties()` (`2.72 GiB`, incluindo memória compartilhada alocável na APU).<br>**Dedicada (`0.50 GiB`):** leitura de `mem_info_vram_total` no `sysfs` do dispositivo PCI (`amdgpu`). |
| **Velocidade da VRAM** | **Não** | Leitura de `pp_dpm_mclk` no `sysfs` do dispositivo PCI (`amdgpu`, maior clock DPM). Fallbacks no código: `hwmon/hwmon*/freq2_input` ou `nvidia-smi` (`clocks.max.memory`). |
| **Unidades SIMD** | **Não no Core (Extensão AMD)** | Via extensões `VK_AMD_shader_core_properties` e `VK_AMD_shader_core_properties2` encadeadas em `vk::PhysicalDeviceProperties2`: `activeComputeUnitCount * simdPerComputeUnit` (`7 * 4 = 28`). Em NVIDIA, `VK_NV_shader_sm_builtins` expõe apenas `shaderSMCount` (sem SIMDs). |
| **ALUs de Ponto Flutuante** | **Não (Derivado via extensão AMD)** | Calculado como `totalSimds * alusPerSimd`, usando `simdPerComputeUnit` das extensões AMD (`4` SIMDs/CU -> `16` ALUs/SIMD na arquitetura GCN, ou `2` -> `32` em RDNA, senão `wavefrontSize`): `7 CUs x 4 SIMDs/CU x 16 ALUs/SIMD = 448`. |
| **Clock da GPU (GHz)** | **Não** | Leitura de `pp_dpm_sclk` no `sysfs` do dispositivo PCI (`amdgpu`, maior clock DPM em MHz / 1000). Fallbacks no código: Intel DRM (`drm/card*/gt_max_freq_mhz`, `gt_RP0_freq_mhz`, `device/tile0/gt0/freq0/max_freq`), `hwmon/hwmon*/freq1_input` ou `nvidia-smi` (`clocks.max.graphics`). |
| **Watts Máximos** | **Não** | Leitura de `hwmon/hwmon*/power1_cap_max`, `power1_cap` ou `power1_max` (µW -> W) no `sysfs` PCI (ou `nvidia-smi` `power.max_limit`/`power.default_limit` em NVIDIA). Indisponível neste sistema porque a APU não expõe esses nós no `hwmon`. |

### Como os dois mundos são conectados

1. **O que o Vulkan fornece diretamente:**
   - **API Core:** lista de dispositivos físicos (`enumeratePhysicalDevices()`), nome e IDs do dispositivo (`deviceName`, `vendorID`, `deviceID`, `deviceType` em `getProperties2()`) e heaps de memória visíveis ao driver (`getMemoryProperties()` com `DEVICE_LOCAL`).
   - **Extensões de dispositivo:**
     - `VK_EXT_pci_bus_info` (`vk::PhysicalDevicePCIBusInfoPropertiesEXT`): fornece domínio, barramento, dispositivo e função PCI (`pciDomain:pciBus:pciDevice.pciFunction`), permitindo localizar exatamente a GPU no Linux.
     - `VK_AMD_shader_core_properties` e `VK_AMD_shader_core_properties2`: expõem a topologia de shader cores da AMD (`activeComputeUnitCount`, `simdPerComputeUnit`, `wavefrontSize`), usada para calcular SIMDs e inferir ALUs FP32.
     - `VK_NV_shader_sm_builtins` (quando presente em NVIDIA): expõe apenas a contagem de SMs (`shaderSMCount`).

2. **O que o Vulkan não acessa (e como é contornado):**
   - **Sistema operacional e CPU/RAM:** o Vulkan não enxerga CPU nem memória RAM total do host; o programa lê `/proc/cpuinfo`, `/proc/meminfo` e `/sys/devices/system/edac/mc`.
   - **Métricas físicas e de energia/clock da GPU:** o Vulkan não expõe clocks de núcleo/memória, VRAM estritamente dedicada em APUs nem limites de potência (Watts). Para obter esses dados, `findPciDeviceDir()` mapeia a GPU para `/sys/bus/pci/devices/<dom>:<bus>:<dev>.<fn>` (via `VK_EXT_pci_bus_info` ou fallback por `vendor`/`device` IDs) e consulta os arquivos expostos pelo driver do kernel no `sysfs` (`mem_info_vram_total`, `pp_dpm_sclk`, `pp_dpm_mclk`, `drm/card*`, `hwmon/hwmon*`) — ou executa `nvidia-smi` em GPUs NVIDIA proprietárias.
