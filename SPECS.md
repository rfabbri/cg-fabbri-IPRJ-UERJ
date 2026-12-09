# Especificações de Hardware (CPU, Memória e GPU)

Documento gerado com base na inspeção direta do hardware desta máquina (Positivo Master D4300 — placa-mãe `POS-RAA320EI`, Linux `x86_64`) via `/sys/class/kfd`, `/sys/class/drm`, `/sys/class/hwmon` e `lscpu`, complementado pelas especificações arquiteturais oficiais da AMD para a APU **Ryzen 5 4600G (Renoir)**.

---

## Resumo Geral

| Componente | Modelo | Memória (RAM / VRAM) | Velocidade da Memória | Núcleos / CUs | Unidades SIMD | Largura SIMD (FP32) | Total de ALUs FP32 | Clock Máximo | Potência Máxima |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **CPU** | AMD Ryzen 5 4600G (Zen 2, 7 nm) | 8 GiB RAM físicos (~7,2 GiB SO + 512 MiB iGPU) | DDR4-3200 (3200 MT/s, 1600 MHz real) | 6 cores / 12 threads | 12 unidades FMA (2 por núcleo) | 256 bits (8 × FP32) | 96 pistas FP32 (AVX2 + FMA) | 4,2 GHz (base 3,7 GHz) | 65 W TDP / 88 W PPT (APU) |
| **GPU (iGPU)** | AMD Radeon Graphics — Vega 7 (GCN 5.1 / `gfx90c`) | 512 MiB VRAM dedicada (UMA) + ~3,58 GiB GTT compartilhada | 3200 MT/s (1600 MHz `MCLK` — compartilhada com RAM) | 7 Compute Units (CUs) | **28 unidades SIMD** (4 por CU) | 512 bits (**16 × FP32** por ciclo; Wave64 em 4 ciclos) | **448 ALUs FP32** (Shading Units) | **1,9 GHz** (1900 MHz) | Compartilhado na APU: **65 W TDP** / **88 W PPT** |

---

## 1. CPU (Processador)

- **Modelo:** AMD Ryzen 5 4600G with Radeon Graphics
- **Arquitetura:** AMD Zen 2 (7 nm, codinome *Renoir*, Família 23, Modelo 96, Soquete AM4)
- **Número de núcleos (cores):** **6 núcleos físicos / 12 threads** (SMT: 2 threads por núcleo)
- **Frequência (Clock):**
  - Mínimo: **1,4 GHz** (`1400 MHz`)
  - Base: **3,7 GHz** (`3700 MHz`)
  - Boost máximo: **até 4,2 GHz** (registrado ~4,23 GHz em `/proc/cpuinfo`)
- **Caches:**
  - L1 Dados: 192 KiB (6 × 32 KiB)
  - L1 Instruções: 192 KiB (6 × 32 KiB)
  - L2: 3 MiB (6 × 512 KiB)
  - L3: 8 MiB (2 × 4 MiB)
- **Unidades SIMD de Ponto Flutuante (FPU):**
  - **Instruções vetoriais suportadas:** SSE, SSE2, SSE3, SSSE3, SSE4.1, SSE4.2, SSE4a, AVX, **AVX2**, FMA3, F16C.
  - **Tamanho (largura) das unidades SIMD:** **256 bits** nativos por unidade (equivalente a **8 valores FP32** de 32 bits ou **4 valores FP64** de 64 bits por operação).
  - **Quantidade de unidades SIMD:** **2 unidades FMA de 256 bits por núcleo** → **12 unidades FMA SIMD de 256 bits** no total dos 6 núcleos.
  - **Total de ALUs/pistas FP32 na CPU:**
    - $6\text{ núcleos} \times 2\text{ unidades FMA} \times 8\text{ pistas FP32} = \mathbf{96\text{ pistas FP32}}$ (capacidade de pico de até **192 FLOPs/ciclo** em FP32 usando FMA = multiplicação + adição).
- **Potência Máxima:**
  - **TDP (Thermal Design Power):** **65 W** (cTDP configurável de 45 W a 65 W).
  - **PPT (Package Power Tracking — limite elétrico de pico no soquete AM4):** **88 W** (compartilhado entre CPU e GPU integrada).

---

## 2. Memória RAM (Sistema)

- **Capacidade instalada:** **8 GiB (8192 MiB)** físicos no total:
  - **~7,2 GiB (7680 MiB)** visíveis/utilizáveis pelo sistema operacional (`free -h`: `7,2Gi`; `lshw`: `7680MiB`).
  - **512 MiB** reservados pela BIOS/firmware para a GPU integrada (UMA Frame Buffer).
- **Tipo:** **DDR4**
- **Velocidade da RAM:** **3200 MT/s** (DDR4-3200, clock real de **1600 MHz** — confirmado por `/sys/class/kfd/kfd/topology/nodes/0/mem_banks/0/properties`: `mem_clk_max 3200` e `pp_dpm_mclk`/`pp_dpm_fclk` em `1600 MHz`).
- **Largura de barramento e banda teórica:**
  - O controlador DDR4 da APU suporta até 2 canais (128 bits). O banco de memória do nó de CPU reporta largura de 64 bits no KFD (`width 64`), enquanto o nó da GPU reporta 128 bits (`width 128`).
  - Em **Single Channel (64 bits):** $\frac{3200 \times 64}{8} = \mathbf{25{,}6\text{ GB/s}}$.
  - Em **Dual Channel (128 bits):** $\frac{3200 \times 128}{8} = \mathbf{51{,}2\text{ GB/s}}$.
  - *(Nota: a leitura detalhada dos módulos DIMM via `dmidecode -t memory` requer privilégios de `root` para confirmar se há 1×8 GiB ou 2×4 GiB instalados.)*

---

## 3. GPU (Placa de Vídeo Integrada — iGPU)

- **Modelo:** **AMD Radeon Graphics (Vega 7)** integrada à APU Ryzen 5 4600G
  - **Arquitetura:** GCN 5.1 / Vega (*Renoir*, alvo `gfx90c`, PCI ID `1002:1636` rev `c9`).
  - *Observação sobre o nome no `lspci`:* o banco de IDs PCI do Linux exibe o rótulo genérico `Radeon RX Vega 6 (Ryzen 4000/5000 Mobile Series)` para o ID `1002:1636`, porém a topologia real exposta pelo driver do kernel (`/sys/class/kfd/kfd/topology/nodes/1/properties`) confirma **28 SIMDs = 7 Compute Units (Vega 7)**, correspondente ao Ryzen 5 4600G desktop.
- **Quantidade de VRAM:**
  - **VRAM dedicada (UMA Frame Buffer reservada na RAM):** **512 MiB** (`536.870.912 bytes`, via `mem_info_vram_total`).
  - **Memória compartilhada dinâmica (GTT — Graphics Translation Table):** **~3,58 GiB** (`3.838.894.080 bytes`, via `mem_info_gtt_total`).
  - **Total endereçável pela GPU (VRAM + GTT):** **~4,08 GiB**.
- **Velocidade da VRAM:**
  - Por ser uma GPU integrada com arquitetura de memória unificada (UMA), a VRAM **utiliza a própria RAM DDR4 do sistema**.
  - **Velocidade efetiva:** **3200 MT/s** (clock real de memória `MCLK` = **1600 MHz**, conforme `/sys/class/drm/card1/device/pp_dpm_mclk`: estados `400 MHz` e `1600 MHz`).
  - **Largura de banda teórica:** **25,6 GB/s** (Single Channel, 64 bits) ou **51,2 GB/s** (Dual Channel, 128 bits), compartilhada com a CPU.
- **Núcleos Gráficos (Compute Units — CUs):** **7 Compute Units (CUs)** ativos (1 Shader Engine, 1 Shader Array, 64 KiB de LDS por CU, 1 MiB de cache L2 compartilhado).
- **Quantidade de Unidades SIMD:** **28 unidades SIMD vetoriais**
  - Confirmado diretamente pelo kernel (`simd_count = 28`, `simd_per_cu = 4` → $7\text{ CUs} \times 4\text{ SIMDs/CU} = 28\text{ SIMDs}$).
- **Tamanho (largura) das Unidades SIMD de Ponto Flutuante:**
  - **16 pistas (lanes) FP32 por unidade SIMD** → largura de execução de **512 bits por ciclo** ($16 \times 32\text{ bits}$).
  - **Tamanho de Wavefront:** **64 threads** (`wave_front_size = 64`), executadas em **4 ciclos de clock** por unidade SIMD ($64 / 16 = 4$ ciclos).
  - Máximo de **10 wavefronts por SIMD** (`max_waves_per_simd = 10`).
- **Quantidade Total de ALUs de Ponto Flutuante (FP32 / Shading Units / Stream Processors):**
  - **448 ALUs de ponto flutuante FP32**:
    $$7\text{ CUs} \times 4\text{ SIMDs/CU} \times 16\text{ ALUs FP32/SIMD} = 28\text{ SIMDs} \times 16 = \mathbf{448\text{ ALUs FP32}}$$
  - **Desempenho teórico de pico em FP32:**
    $$448\text{ ALUs} \times 2\text{ FLOPs/ciclo (FMA)} \times 1{,}9\text{ GHz} = \mathbf{1702{,}4\text{ GFLOPS} \approx 1{,}70\text{ TFLOPS}}$$
  - *(Em FP16 com Rapid Packed Math da arquitetura Vega: até **~3,40 TFLOPS**.)*
- **Clock da GPU (GHz):**
  - **Máximo:** **1,9 GHz** (**1900 MHz**), confirmado por `pp_dpm_sclk` (`200 MHz`, `700 MHz`, `1900 MHz`) e `max_engine_clk_fcompute = 1900`.
- **Potência Máxima (Watts):**
  - Por ser integrada na mesma pastilha (APU), a GPU **não tem TDP independente**: compartilha o limite de potência da APU **Ryzen 5 4600G**:
    - **TDP da APU (CPU + GPU):** **65 W** (cTDP 45 W – 65 W).
    - **PPT máximo (pico do pacote AM4):** **88 W**.
    - Sob carga gráfica, o bloco de GPU (GFX) opera tipicamente na faixa de **15 W a 35 W** dentro do orçamento total do pacote.

---

## Fontes dos Dados Coletados na Máquina

- **CPU:** `lscpu`, `/proc/cpuinfo`, `/sys/devices/system/cpu/cpu0/cpufreq/`
- **Memória:** `free -h`, `lshw -C memory`, `/sys/class/kfd/kfd/topology/nodes/*/mem_banks/0/properties`
- **GPU (topologia, clocks, VRAM e energia):**
  - `/sys/class/kfd/kfd/topology/nodes/1/properties` (`simd_count=28`, `simd_per_cu=4`, `wave_front_size=64`, `max_engine_clk_fcompute=1900`, `gfx_target_version=90012`)
  - `/sys/class/drm/card1/device/mem_info_vram_total` (`512 MiB`) e `mem_info_gtt_total` (`~3,58 GiB`)
  - `/sys/class/drm/card1/device/pp_dpm_sclk` (`1900 MHz`) e `pp_dpm_mclk` (`1600 MHz`)
  - `/sys/class/hwmon/hwmon1/` (`amdgpu` PPT/clock/tensão)
