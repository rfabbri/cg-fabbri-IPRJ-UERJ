# Especificações de Hardware da Máquina Local (`specshome.md`)

Este documento reúne as métricas coletadas nesta máquina por dois caminhos complementares:
1. **Apenas via Vulkan**, usando o programa [hello-specs.cpp](file:///home/michel/faculdade/cg2026/MICHELCG2026/vk/basics/cmd/hello-specs.cpp);
2. **Via sistema operacional Linux** (`procfs`, `sysfs`, `udevadm`, `lscpu`, `lspci`), para obter todos os dados que a API Vulkan **não consegue** fornecer.

---

## 1. Resumo Consolidado das Métricas

### Sistema (Host / CPU / RAM)

| Métrica | Valor obtido | Possível via Vulkan? | Como foi obtido |
| :--- | :--- | :--- | :--- |
| **Modelo da CPU** | `AMD Ryzen 7 5700U with Radeon Graphics` | **Não** | `/proc/cpuinfo` (`model name`) e `lscpu` (`Model name`). |
| **Número de cores da CPU** | `8` núcleos físicos / `16` threads (`1` socket, `2` threads/core) | **Não** | `LC_ALL=C lscpu` (`Core(s) per socket`, `Thread(s) per core`, `CPU(s)`). |
| **Memória RAM (física instalada)** | `8.00 GiB` (`8192 MiB`: 2x `4 GiB` DDR4) | **Não** | `udevadm info --export-db` (atributos SMBIOS/DMI `MEMORY_DEVICE_0_SIZE` e `MEMORY_DEVICE_1_SIZE`). |
| **Memória RAM (visível ao SO)** | `5.13 GiB` (`5374884 kB` / `5248.91 MiB`) | **Não** | `/proc/meminfo` (`MemTotal`), menor que `8 GiB` porque `2.00 GiB` são reservados para a VRAM da APU + reservas de firmware. |
| **Velocidade da RAM** | `DDR4` a `3200 MT/s` (`1600 MHz` de clock real) | **Não** | `udevadm info --export-db` (`MEMORY_DEVICE_*_TYPE=DDR4`, `SPEED_MTS=3200`, `CONFIGURED_SPEED_MTS=3200`). |

### GPU 0 — `AMD Radeon Graphics (RADV RENOIR)`

| Métrica | Valor obtido | Possível via Vulkan? | Como foi obtido |
| :--- | :--- | :--- | :--- |
| **Modelo da GPU** | `AMD Radeon Graphics (RADV RENOIR)` (`Lucienne`, PCI `0x1002:0x164c`, `0000:03:00.0`) | **Sim (Core)** | Vulkan Core (`getProperties2()` -> `deviceName`, `vendorID`, `deviceID`, `deviceType`) + `VK_EXT_pci_bus_info` + driver `radv (Mesa 26.0.8-1ubuntu0.3)`. Nome da placa PCI complementado via `lspci -nn -s 03:00.0`. |
| **Quantidade de VRAM** | `3.04 GiB (3115 MiB)` via Vulkan (`DEVICE_LOCAL`, orçamento `2.63 GiB`) / `2.00 GiB (2048 MiB)` dedicada no hardware | **Parcial (Core + Extensão)** | **Vulkan:** soma dos heaps `DEVICE_LOCAL` + `VK_EXT_memory_budget` (em APU, inclui memória compartilhada).<br>**Dedicada real:** `/sys/bus/pci/devices/0000:03:00.0/mem_info_vram_total` (`2147483648` bytes). GTT adicional: `mem_info_gtt_total` (`2751938560` bytes / `2.56 GiB`). |
| **Velocidade da VRAM** | `1333 MHz` (máximo DPM `mclk` do controlador `amdgpu`; usando RAM `DDR4-3200 MT/s`) | **Não** | `/sys/bus/pci/devices/0000:03:00.0/pp_dpm_mclk` (`400`, `800`, `1200`, `1333 MHz`). |
| **Número de cores (Compute Units)** | `8` CUs (`1 SE x 1 SA/SE x 8 CU/SA`, `wavefront=64`) | **Apenas extensão AMD** | Extensões `VK_AMD_shader_core_properties` e `VK_AMD_shader_core_properties2` no `hello-specs.cpp`. Não existe no Vulkan Core. |
| **Unidades SIMD** | `32` (`8 CUs x 4 SIMDs/CU`) | **Apenas extensão AMD** | `cuCount * simdPerComputeUnit` via `VK_AMD_shader_core_properties` no `hello-specs.cpp`. |
| **ALUs de ponto flutuante (FP32)** | `512` ALUs FP32 (`8 CUs x 4 SIMDs/CU x 16 ALUs/SIMD`) | **Não diretamente** | O Vulkan fornece apenas `8` CUs e `4` SIMDs/CU (via extensão AMD), mas **não** informa quantas ALUs existem por SIMD. O fator `16 ALUs FP32/SIMD` foi determinado identificando o chip `Lucienne` (`0x1002:0x164c`, arquitetura GCN 5 / Vega) via `lspci`. |
| **Clock da GPU (GHz)** | `1.90 GHz` (`1900 MHz` máx.; `400 MHz` em repouso) | **Não** | `/sys/bus/pci/devices/0000:03:00.0/pp_dpm_sclk` (`200`, `400`, `1900 MHz`) e `hwmon/hwmon4/freq1_input` (`400000000` Hz). |
| **Watts máximos (TDP / Cap)** | Teto máximo indisponível no `sysfs`; consumo instantâneo atual `3.00 W` (`PPT`) | **Não** | Vulkan não expõe energia. No Linux, `hwmon4/power1_input` (`3000000` µW) expõe apenas o PPT instantâneo; os nós `power1_cap`, `power1_cap_max`, `power1_max` e `intel-rapl:0/constraint_*` não estão presentes nesta APU móvel. |

### Dispositivo Vulkan 1 — `llvmpipe (LLVM 21.1.8, 256 bits)` (Software / CPU)

- **Tipo:** `Software / CPU (Rasterizador)` (`0x10005:0x0000`), API Vulkan `1.4.335`, driver `llvmpipe (Mesa 26.0.8-1ubuntu0.3 (LLVM 21.1.8))`.
- **Memória reportada via Vulkan:** `5.13 GiB (5249 MiB)` no heap `DEVICE_LOCAL` (na prática, RAM do host usada pelo rasterizador em software).
- **Cores / SIMDs / ALUs / Clocks / Watts:** indisponíveis via Vulkan (dispositivo não expõe extensões de topologia de GPU).

---

## 2. O que o Vulkan consegue vs. o que o Vulkan **não** consegue fazer

A API Vulkan é uma interface de programação para envio de trabalho à GPU e gerenciamento explícito de memória. **Ela não é uma API de inventário do sistema nem de telemetria física.**

### O que é possível com o Vulkan (implementado em `hello-specs.cpp`)
1. **Identificação básica da GPU (Vulkan Core):** `enumeratePhysicalDevices()` + `getProperties2()` fornecem `deviceName`, `vendorID`, `deviceID`, `deviceType`, `apiVersion` e (em Vulkan 1.2+) `vk::PhysicalDeviceDriverProperties` (`driverName`, `driverInfo`).
2. **Localização PCI (extensão `VK_EXT_pci_bus_info`):** `vk::PhysicalDevicePCIBusInfoPropertiesEXT` expõe `pciDomain:pciBus:pciDevice.pciFunction` (`0000:03:00.0`), útil apenas para localizar o dispositivo fora do Vulkan.
3. **Heaps de memória da GPU (Core + `VK_EXT_memory_budget`):** `getMemoryProperties2()` expõe os heaps `DEVICE_LOCAL` (`3.04 GiB`) e não-`DEVICE_LOCAL` (`1.52 GiB`), além de `heapBudget` (`2.63 GiB`). Porém, em APUs como esta, o Vulkan mistura VRAM dedicada com memória compartilhada alocável no heap `DEVICE_LOCAL`.
4. **Topologia parcial de shaders (somente extensões de fabricante):**
   - **AMD (`VK_AMD_shader_core_properties` e `2`):** expõem `shaderEngineCount` (`1`), `shaderArraysPerEngineCount` (`1`), `computeUnitsPerShaderArray` (`8`), `activeComputeUnitCount` (`8`), `simdPerComputeUnit` (`4`) e `wavefrontSize` (`64`).
   - **NVIDIA (`VK_NV_shader_sm_builtins`):** expõe apenas `shaderSMCount` e `shaderWarpsPerSM`.

### O que **não** é possível com o Vulkan (em hipótese alguma no programa Vulkan-only)
- **CPU e núcleos da CPU:** Vulkan não possui nenhuma struct ou extensão para consultar modelo da CPU ou contagem de núcleos/threads. Mesmo quando `llvmpipe` aparece como `eCpu`, `deviceName` descreve o driver de software, não o processador físico.
- **RAM total e velocidade da RAM:** heaps não-`DEVICE_LOCAL` refletem apenas a porção de memória do host que o driver permite mapear para a GPU (`1.52 GiB` no `radv`), nunca a RAM física instalada (`8 GiB`) nem o tipo/frequência (`DDR4-3200 MT/s`).
- **Velocidade da VRAM (MHz / MT/s):** não existe struct ou extensão Vulkan para frequência ou largura de banda de memória de vídeo.
- **Quantidade exata de ALUs FP32:** mesmo com `VK_AMD_shader_core_properties`, o Vulkan não informa quantas unidades aritméticas físicas existem dentro de cada SIMD (por exemplo, `16` ALUs/SIMD em GCN/Vega vs. `32` em RDNA1/2).
- **Frequência da GPU (GHz):** não há extensão Vulkan para clock dos shaders; `limits.timestampPeriod` (`10.00 ns` no `radv`) refere-se apenas à resolução do contador de timestamps da fila de comandos.
- **Watts máximos (TDP / power cap):** não há API nem extensão Vulkan para leitura de energia ou limites térmicos/elétricos.

---

## 3. Como os dados faltantes foram adquiridos fora do Vulkan

Todos os dados indisponíveis no Vulkan foram obtidos sem privilégios de `root`, lendo diretamente interfaces expostas pelo kernel Linux e ferramentas padrão:

1. **Modelo e núcleos da CPU:**
   - Leitura de `/proc/cpuinfo` (`grep -m 1 "model name" /proc/cpuinfo`) e `LC_ALL=C lscpu` (`Model name`, `Core(s) per socket: 8`, `Thread(s) per core: 2`, `CPU(s): 16`).
2. **RAM física instalada, módulos e velocidade (MT/s):**
   - Consulta ao banco do `udev` (`udevadm info --export-db | grep "MEMORY_"`), que expõe os registros SMBIOS/DMI sem necessidade de `sudo dmidecode`:
     - `MEMORY_DEVICE_0`: `4294967296` bytes (`4 GiB`), `SODIMM`, `P0 CHANNEL A`, `DDR4`, `3200 MT/s` (`SMART Brazil`, `SMS4WEC3C0K0446SCG`);
     - `MEMORY_DEVICE_1`: `4294967296` bytes (`4 GiB`), `Row Of Chips`, `P0 CHANNEL B`, `DDR4`, `3200 MT/s` (`A-DATA Technology`, `4JQA-0622AD`).
   - Confirmação da RAM utilizável pelo SO em `/proc/meminfo` (`MemTotal: 5374884 kB`).
3. **VRAM dedicada da APU, GTT e clocks da GPU/VRAM:**
   - Usando o endereço PCI `0000:03:00.0` localizado via `VK_EXT_pci_bus_info` (e confirmado com `lspci -nn -s 03:00.0`):
     - **VRAM dedicada:** `/sys/bus/pci/devices/0000:03:00.0/mem_info_vram_total` -> `2147483648` bytes (`2.00 GiB`).
     - **GTT (memória de sistema mapeada para GPU):** `/sys/bus/pci/devices/0000:03:00.0/mem_info_gtt_total` -> `2751938560` bytes (`2.56 GiB`).
     - **Clock da VRAM (`mclk`):** `/sys/bus/pci/devices/0000:03:00.0/pp_dpm_mclk` -> `0: 400Mhz *`, `1: 800Mhz`, `2: 1200Mhz`, `3: 1333Mhz` (`1333 MHz` máx.).
     - **Clock da GPU (`sclk`):** `/sys/bus/pci/devices/0000:03:00.0/pp_dpm_sclk` -> `0: 200Mhz`, `1: 400Mhz *`, `2: 1900Mhz` (`1.90 GHz` máx.), além de `/sys/bus/pci/devices/0000:03:00.0/hwmon/hwmon4/freq1_input` (`400000000` Hz no momento da leitura).
4. **ALUs FP32:**
   - Combinando os `8` CUs e `4` SIMDs/CU obtidos via `VK_AMD_shader_core_properties` com a identificação do dispositivo PCI `0x1002:0x164c` (`Lucienne`, arquitetura GCN 5 / Vega, na qual cada SIMD possui `16` ALUs vetoriais FP32): `8 × 4 × 16 = 512` ALUs FP32.
5. **Consumo / Watts máximos:**
   - Verificação de `/sys/bus/pci/devices/0000:03:00.0/hwmon/hwmon4/power1_input` (`3000000` µW = `3.00 W`, rótulo `PPT`) e inspeção de `/sys/class/powercap/intel-rapl:0/`. O driver `amdgpu` desta APU móvel não expõe arquivos de limite máximo (`power1_cap`, `power1_cap_max`, `power1_max`), nem o `powercap` expõe `constraint_*` neste ambiente sem acesso privilegiado/módulos adicionais.
