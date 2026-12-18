# Especificações do Computador (CPU e GPU)

Este documento reúne todas as informações técnicas de processador (**CPU**), placa de vídeo integrada (**GPU**) e **memória (RAM/VRAM)** deste computador, extraídas diretamente do sistema operacional e dos drivers de hardware.

---

## Resumo Rápido (Fácil de Ler)

> **Para quem quer ir direto ao ponto:** este computador usa um processador **AMD Ryzen 5 4600G** com placa de vídeo integrada (**APU** — CPU e GPU no mesmo chip). Por isso, a GPU utiliza parte da memória RAM do computador como memória de vídeo (VRAM).

### Visão Geral em Tabela Simples

| Item | CPU (Processador) | GPU (Placa de Vídeo Integrada) |
| :--- | :--- | :--- |
| **Modelo** | **AMD Ryzen 5 4600G** | **AMD Radeon Graphics (Renoir / Vega 7)** *(ver nota 1)* |
| **Núcleos (Cores)** | **6 núcleos físicos** (12 threads) | **7 Compute Units (CUs)** *(equivalente a 7 "núcleos" gráficos)* |
| **Velocidade (GHz)** | **3,70 GHz** (base) até **4,30 GHz** (turbo) *(mín. 1,40 GHz)* | **0,20 GHz** (repouso) até **1,90 GHz** (máximo) |
| **Memória (RAM / VRAM)** | **8 GiB de RAM física** (`7,5 GiB` livres após VRAM; `~7,2 GiB` no sistema + `4 GiB` de Swap) | **512 MiB (`0,5 GiB`) de VRAM dedicada** + até **3,58 GiB compartilhados (GTT)** |
| **Velocidade da Memória** | **DDR4-3200 (`3200 MT/s` / clock real de `1,60 GHz` = `1600 MHz`)** | **Mesma memória DDR4-3200 (`1,60 GHz` / `3200 MT/s`, barramento `128 bits`, até `51,2 GB/s`)** |
| **Memória Cache** | **L1:** `384 KiB` (`192 KiB` dados + `192 KiB` instr.)<br>**L2:** `3 MiB`<br>**L3:** `8 MiB` | **Shared/LDS (Vulkan):** `64 KiB` por grupo<br>**Constant RAM:** `32 KiB`<br>**L2:** `4` blocos ativos (`~512 KiB` na arquitetura Vega) |
| **Unidades SIMD (Ponto Flutuante)** | **12 unidades vetoriais de `256 bits`** (`2` pipelines `AVX2/FMA` por núcleo × `6` núcleos) | **28 unidades SIMD** (`7` CUs × `4` SIMDs por CU), cada uma com **largura física de `16` pistas FP32 (`512 bits`)** e wavefront de **`64` threads** |
| **Total de ALUs (Ponto Flutuante)** | **96 pistas FP32** em paralelo por ciclo (`6` núcleos × `2` pipes × `8` valores FP32 por `256 bits`) | **448 ALUs FP32** (Stream Processors: `7` CUs × `4` SIMDs × `16` ALUs/SIMD) |

> **Nota 1 (Nome da GPU no Linux):** O comando `lspci` exibe o texto genérico `Renoir [Radeon RX Vega 6 (Ryzen 4000/5000 Mobile Series)]` porque a AMD reutiliza o mesmo identificador PCI (`0x1002:0x1636`) em vários modelos da família Renoir. Porém, a consulta direta ao driver da GPU (`amdgpu` e extensão Vulkan `VK_AMD_shader_core_properties2`) confirma **7 Compute Units ativos**, que corresponde à **Radeon Vega 7** integrada do Ryzen 5 4600G.

---

## Guia Rápido dos Termos (O que significa cada coisa?)

- **GHz (Gigahertz):** Indica quantos bilhões de ciclos por segundo o chip consegue executar. Quanto maior o GHz, mais rápido cada núcleo trabalha.
- **Núcleos (Cores) e Threads:** Cada *núcleo físico* da CPU é um "cérebro" independente. Com *SMT* (Simultaneous Multithreading), cada núcleo atende 2 fluxos de tarefas ao mesmo tempo (*threads*), somando 12 threads nos 6 núcleos. Na GPU, os equivalentes aos núcleos são os **Compute Units (CUs)**.
- **RAM e VRAM:** A **RAM** é a memória principal de trabalho do computador. A **VRAM** é a memória rápida usada pela GPU para texturas, telas e cálculos gráficos. Como a GPU aqui é integrada ao processador, `512 MiB` da RAM são reservados exclusivamente para a VRAM, e outros `3,58 GiB` podem ser emprestados sob demanda (via GTT).
- **Velocidade da RAM/VRAM (MHz vs. MT/s):** Memórias DDR (*Double Data Rate*) transferem dados duas vezes por ciclo de clock. Por isso, um clock real de **`1600 MHz` (`1,60 GHz`)** resulta em **`3200 MT/s` (DDR4-3200)** — milhões de transferências por segundo. Em canal duplo (*Dual-Channel*, `128 bits`), a taxa teórica máxima chega a **`51,2 GB/s`**.
- **Cache (L1, L2, L3):** Memória ultrarrápida dentro do próprio chip para guardar dados usados com frequência, evitando esperar pela RAM. **L1** é a menor e mais rápida (dentro de cada núcleo); **L2** é intermediária; **L3** é a maior e compartilhada entre vários núcleos.
- **Unidades SIMD (Single Instruction, Multiple Data):** São blocos capazes de aplicar **uma mesma conta matemática a vários números de uma só vez** (cálculo vetorial).
  - Na **CPU**, as instruções **AVX2 / FMA** operam em blocos de **`256 bits`** (o que equivale a **8 números decimais `FP32` de 32 bits** ou **4 números `FP64` de 64 bits** simultâneos por unidade).
  - Na **GPU**, cada Compute Unit possui **4 unidades SIMD**, e cada unidade SIMD possui **16 calculadoras FP32 paralelas (`512 bits`)** que executam blocos de 64 tarefas (*wavefront*) ao longo de 4 ciclos.
- **ALUs de Ponto Flutuante (FP32):** São as "calculadoras" elementares que fazem contas com números decimais (comuns em jogos, renderização 3D, física e IA). Na GPU, cada uma das **448 ALUs** é chamada comercialmente de **Stream Processor** (ou *Shader Core*). Com multiplicação e soma juntas (*FMA* = 2 operações por ciclo), a GPU atinge um pico teórico de **~1,70 TFLOPS** em precisão simples (`FP32`).

---

## 1. Visão Geral do Sistema

| Propriedade | Valor |
| :--- | :--- |
| **Sistema Operacional** | Ubuntu 24.04.4 LTS (Noble Numbat) |
| **Kernel** | Linux `6.8.0-139-generic` (`x86_64`, SMP PREEMPT_DYNAMIC) |
| **Computador / Modelo** | Positivo Tecnologia SA — `D4300` |
| **Placa-mãe** | Positivo Tecnologia SA — `POS-RAA320EI` |
| **BIOS** | Versão `0201.1.XD5.H6.P` (Data: `05/27/2022`) |
| **Memória RAM Total** | `8 GiB` físicos (`7680 MiB` após `512 MiB` de VRAM; `7,2 GiB` utilizáveis pelo kernel; `4,0 GiB` de Swap) |

---

## 2. Detalhes Técnicos da CPU

### 2.1 Identificação, Arquitetura e Núcleos

| Propriedade | Valor |
| :--- | :--- |
| **Modelo** | `AMD Ryzen 5 4600G with Radeon Graphics` |
| **Fabricante (`Vendor ID`)** | `AuthenticAMD` (Advanced Micro Devices) |
| **Arquitetura** | `x86_64` (modos: 32-bit, 64-bit; Little Endian) |
| **Família / Modelo / Stepping** | Família `23` / Modelo `96` / Stepping `1` (`23.96.1`, microarquitetura Zen 2) |
| **Microcode** | `0x860010d` |
| **Soquetes** | `1` (1 nó NUMA: CPUs `0–11`) |
| **Núcleos Físicos** | **`6` cores** |
| **Threads por Núcleo** | `2` (SMT ativo — **`12` threads / CPUs lógicas no total**) |
| **Virtualização** | `AMD-V` (`svm`) |
| **Endereçamento** | `48 bits` físico, `48 bits` virtual |
| **BogoMIPS** | `7400.37` |

Distribuição de threads por núcleo físico (`lscpu -e`):
- **Núcleo 0:** CPUs lógicas `0, 6`
- **Núcleo 1:** CPUs lógicas `1, 7`
- **Núcleo 2:** CPUs lógicas `2, 8`
- **Núcleo 3:** CPUs lógicas `3, 9`
- **Núcleo 4:** CPUs lógicas `4, 10`
- **Núcleo 5:** CPUs lógicas `5, 11`

### 2.2 Frequência (GHz), Boost e Energia

| Propriedade | Valor |
| :--- | :--- |
| **Clock Mínimo** | `1,40 GHz` (`1400 MHz`) |
| **Clock Base Máximo (`cpuinfo_max_freq`)** | `3,70 GHz` (`3700 MHz`) |
| **Turbo / Core Performance Boost (`cpb`)** | Habilitado (`boost = 1`, `cpb = 1`) |
| **Clock em Boost Observado** | Até `4,30 GHz` (`4250–4300 MHz` observados em `scaling_cur_freq` / `lscpu -e`) |
| **Driver / Governador Atual** | `acpi-cpufreq` / `schedutil` |
| **Governadores Disponíveis** | `conservative`, `ondemand`, `userspace`, `powersave`, `performance`, `schedutil` |
| **Temperatura (`hwmon0` / `k10temp`)** | `34,25 °C` (`Tctl` na coleta) |

### 2.3 Memória Cache e TLB da CPU

| Nível | Tipo | Por Instância | Instâncias | Total | Associatividade | Linha | Compartilhamento |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **L1d** | Dados | `32 KiB` | `6` | **`192 KiB`** | 8-way | `64 B` | 1 núcleo (2 threads) |
| **L1i** | Instruções | `32 KiB` | `6` | **`192 KiB`** | 8-way | `64 B` | 1 núcleo (2 threads) |
| **L2** | Unificado | `512 KiB` | `6` | **`3 MiB`** | 8-way | `64 B` | 1 núcleo (2 threads) |
| **L3** | Unificado | `4 MiB` (`4096 KiB`) | `2` | **`8 MiB`** | 16-way | `64 B` | 2 grupos de 3 núcleos (`0-2,6-8` e `3-5,9-11`) |

- **TLB Size (`/proc/cpuinfo`):** `3072` páginas de 4K.

### 2.4 Unidades SIMD e ALUs de Ponto Flutuante da CPU

| Propriedade | Especificação | Observação |
| :--- | :--- | :--- |
| **Extensões SIMD / FPU suportadas** | `FPU`, `MMX`, `SSE`..`SSE4.2`, `SSE4a`, `AVX`, `AVX2`, `FMA`, `F16C` | Confirmado em `/proc/cpuinfo` e `llvmpipe (LLVM 20.1.2, 256 bits)` |
| **Largura máxima da unidade SIMD** | **`256 bits`** (`AVX2` / `FMA`) | Processa `8× FP32` (32 bits) ou `4× FP64` (64 bits) por instrução |
| **Número de unidades SIMD de ponto flutuante** | **`12` unidades (`2` por núcleo × `6` núcleos)** | Arquitetura Zen 2 (Família `23`, Modelo `96`): 2 pipes FMA/FP de 256 bits por núcleo |
| **Total de pistas/ALUs FP32 em paralelo** | **`96` pistas FP32 por ciclo** (`48` em FP64) | `6` núcleos × `2` pipes × `8` lanes FP32 por pipe de 256 bits |

### 2.5 Conjunto de Instruções (Flags) e Mitigações de Segurança

- **Destaques:** `avx`, `avx2`, `fma`, `f16c`, `aes`, `sha_ni`, `pclmulqdq`, `rdrand`, `rdseed`, `bmi1`, `bmi2`, `adx`, `svm` (AMD-V), `npt`, `avic`, `smep`, `smap`, `umip`.
- **Mitigações ativas:** `Spectre v1`, `Spectre v2`, `Spec store bypass`, `Spec rstack overflow`, `Retbleed`, `Vmscape`. Não afetado por `Meltdown`, `L1tf`, `Mds`, `Itlb multihit`, `Srbds`, `Tsa`, `Tsx async abort`.

<details>
<summary>Lista completa de flags da CPU (/proc/cpuinfo)</summary>

`fpu vme de pse tsc msr pae mce cx8 apic sep mtrr pge mca cmov pat pse36 clflush mmx fxsr sse sse2 ht syscall nx mmxext fxsr_opt pdpe1gb rdtscp lm constant_tsc rep_good nopl nonstop_tsc cpuid extd_apicid aperfmperf rapl pni pclmulqdq monitor ssse3 fma cx16 sse4_1 sse4_2 movbe popcnt aes xsave avx f16c rdrand lahf_lm cmp_legacy svm extapic cr8_legacy abm sse4a misalignsse 3dnowprefetch osvw ibs skinit wdt tce topoext perfctr_core perfctr_nb bpext perfctr_llc mwaitx cpb cat_l3 cdp_l3 hw_pstate ssbd mba ibrs ibpb stibp vmmcall fsgsbase bmi1 avx2 smep bmi2 cqm rdt_a rdseed adx smap clflushopt clwb sha_ni xsaveopt xsavec xgetbv1 cqm_llc cqm_occup_llc cqm_mbm_total cqm_mbm_local clzero irperf xsaveerptr rdpru wbnoinvd cppc arat npt lbrv svm_lock nrip_save tsc_scale vmcb_clean flushbyasid decodeassists pausefilter pfthreshold avic v_vmsave_vmload vgif v_spec_ctrl umip rdpid overflow_recov succor smca ibpb_exit_to_user`

</details>

---

## 3. Detalhes Técnicos da GPU

### 3.1 Identificação e Barramento

| Propriedade | Valor |
| :--- | :--- |
| **Nome Vulkan (`RADV`)** | `AMD Radeon Graphics (RADV RENOIR)` |
| **Identificação PCI (`lspci`)** | `Advanced Micro Devices, Inc. [AMD/ATI] Renoir [Radeon RX Vega 6 (Ryzen 4000/5000 Mobile Series)] (rev c9)` |
| **Tipo** | GPU Integrada / APU (`PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU`, família `142`, GC `9.3.0`) |
| **Vendor / Device ID** | `0x1002` / `0x1636` (Subsystem: `0x1002:0x1636`, Revisão: `0xc9`) |
| **Endereço PCI** | `0000:07:00.0` (Áudio HDMI/DP em `0000:07:00.1`) |
| **Link PCIe** | `8.0 GT/s` (Gen 3) × `16` pistas (link interno da APU) |
| **VBIOS** | `113-RENOIR-031` |
| **Nós DRM** | `/dev/dri/card1` (`226:1`), `/dev/dri/renderD128` (`226:128`) |

### 3.2 Núcleos, Unidades SIMD e ALUs de Ponto Flutuante da GPU

Dados obtidos diretamente via driver do kernel (`AMDGPU_INFO_DEV_INFO`) e Vulkan (`VK_AMD_shader_core_properties` / `VK_AMD_shader_core_properties2`):

| Propriedade | Valor | Cálculo / Explicação |
| :--- | :--- | :--- |
| **Shader Engines / Shader Arrays** | `1` / `1` | Organização de topo do chip gráfico |
| **Compute Units (CUs) ativos** | **`7` CUs** | `8` slots físicos por Shader Array (`num_cu_per_sh = 8`), **`7` ativos** (`cu_active_number = 7`) |
| **Render Backends (RB Pipes)** | `2` (`enabled_mask = 0x3`) | Blocos de saída de renderização (CB+DB) |
| **Unidades SIMD por Compute Unit** | **`4` SIMDs / CU** | `simdPerComputeUnit = 4` |
| **Total de Unidades SIMD na GPU** | **`28` unidades SIMD** | `7` CUs × `4` SIMDs por CU |
| **Tamanho de cada Unidade SIMD** | **`16` pistas FP32 (`512 bits`)** por ciclo | Arquitetura GCN/Vega: executa **wavefronts de `64` threads** (`wavefrontSize = 64`) em 4 ciclos (`64 / 4 = 16` ALUs por SIMD) |
| **Wavefronts simultâneos por SIMD** | `10` | `wavefrontsPerSimd = 10` (até `280` wavefronts em voo na GPU) |
| **Registradores por SIMD** | `256` VGPRs (`256 × 64` vetores) / `800` SGPRs | Reportado diretamente por `VK_AMD_shader_core_properties` |
| **Total de ALUs Ponto Flutuante (FP32)** | **`448` ALUs FP32** (*Stream Processors*) | `7` CUs × `4` SIMDs × `16` ALUs/SIMD = **`448`** |
| **Desempenho Pico Teórico (FP32)** | **`~1,70 TFLOPS`** | `448` ALUs × `2` ops (FMA) × `1,90 GHz` = `1.702,4 GFLOPS` |

### 3.3 Memória (VRAM / GTT), Velocidade e Caches da GPU

| Propriedade | Valor | Observação |
| :--- | :--- | :--- |
| **Tipo de Memória** | **DDR4** (`vram_type = 8`) | Compartilhada com a RAM do sistema |
| **Largura do Barramento** | **`128 bits`** (`vram_bit_width = 128`) | Dual-Channel (`2 × 64 bits`) |
| **Clock da Memória (`mclk` / `fclk`)** | **`1,60 GHz` (`1600 MHz`)** máx. (`400 MHz` em repouso) | Equivale a **`3200 MT/s` (DDR4-3200)** |
| **Largura de Banda Teórica Máxima** | **`51,2 GB/s`** | `3200 MT/s × 16 bytes (128 bits)` |
| **VRAM Dedicada (`mem_info_vram_total`)** | **`512 MiB`** (`536.870.912 B`) | 100% visível pela CPU (`mem_info_vis_vram_total = 512 MiB`); `~419,8 MiB` em uso na coleta |
| **Memória GTT Compartilhada (`mem_info_gtt_total`)** | **`~3,58 GiB`** (`3.838.906.368 B`) | Espaço adicional na RAM acessível pela GPU |
| **Heaps Vulkan** | `Heap 1` (`DEVICE_LOCAL`): **`2,72 GiB`**<br>`Heap 0` (Sistema): **`1,36 GiB`** | Reportado pelo driver Vulkan `radv` |
| **Cache / Memória Local na GPU** | Shared/LDS: `64 KiB` por Workgroup<br>Constant RAM: `32 KiB`<br>Blocos L2 (`num_tcc_blocks`): `4` blocos | Na arquitetura Renoir/Vega, 4 blocos TCC equivalem a `512 KiB` de cache L2 (`128 KiB` por bloco) |

### 3.4 Clocks (GHz), Energia, Display e Drivers

| Propriedade | Valor |
| :--- | :--- |
| **Clock de Núcleo da GPU (`sclk`)** | Mín.: **`0,20 GHz`** (`200 MHz`) · Repouso observado: `0,40 GHz` (`400 MHz`) · Máx.: **`1,90 GHz`** (`1900 MHz`) |
| **Clocks Internos DPM (`socclk` / `dcefclk`)** | `socclk`: `400–975 MHz` · `dcefclk`: `400–847 MHz` (`power_dpm_state = performance`) |
| **Sensores (`hwmon1` / `amdgpu`)** | Temperatura `edge`: `32,0 °C` · Consumo PPT: `13,0 W` (ocioso) · `vddgfx`: `1362 mV` · `vddnb`: `949 mV` |
| **Monitor / Conectores** | `DP-1`: conectado em `1920×1080` · `DP-2`: desconectado · `HDMI-A-1`: desconectado |
| **Driver de Kernel / Vídeo** | `amdgpu` (`xserver-xorg-video-amdgpu 23.0.0`) |
| **Driver Vulkan / Mesa** | `radv` — Mesa `25.2.8-0ubuntu0.24.04.2` · API Vulkan `1.4.318` (Conformidade `1.4.0.0`, `197` extensões) |
| **Filas Vulkan (`VkQueueFamilyProperties`)** | Família 0: `1` fila (`Graphics \| Compute \| Transfer \| Sparse`)<br>Família 1: `4` filas (`Compute \| Transfer \| Sparse`)<br>Família 2: `1` fila (`Sparse`) |
| **Limites Vulkan Principais** | Texturas até `16384×16384` (3D: `2048`), MSAA até `8×`, `maxComputeWorkGroupInvocations = 1024`, `maxPushConstantsSize = 256 B`, `subgroupSize = 64` |

> **Observação (`vulkaninfo`):** O sistema também expõe um dispositivo Vulkan por software (`GPU1`): `llvmpipe (LLVM 20.1.2, 256 bits)` rodando na CPU.

<details>
<summary>Versões de Firmware da GPU (/sys/class/drm/card1/device/fw_version)</summary>

| Firmware | Versão |
| :--- | :--- |
| `asd_fw_version` | `0x210000c7` |
| `ce_fw_version` | `0x00000050` |
| `me_fw_version` | `0x000000a7` |
| `mec_fw_version` | `0x000001d7` |
| `mec2_fw_version` | `0x000001d7` |
| `pfp_fw_version` | `0x000000c3` |
| `rlc_fw_version` | `0x0000003c` |
| `rlc_srlc_fw_version` | `0x00000001` |
| `rlc_srlg_fw_version` | `0x00000001` |
| `rlc_srls_fw_version` | `0x00000001` |
| `sdma_fw_version` | `0x00000028` |
| `smc_fw_version` | `0x00374900` |
| `vcn_fw_version` | `0x07115002` |

</details>
