# Especificações de Hardware

Levantamento das especificações de hardware da máquina local (coletado via `lscpu`, `free -h`, `lspci`, `/proc/meminfo` e interfaces `sysfs`/`hwmon` do driver `amdgpu`).

## CPU

- **Modelo:** AMD Ryzen 5 4600G with Radeon Graphics
- **Arquitetura:** `x86_64`
- **Núcleos / Threads:** 6 núcleos físicos / 12 threads (2 threads por núcleo, 1 socket)
- **Frequência:** 1400 MHz (mín.) – 3700 MHz (máx., com boost habilitado)
- **Cache:**
  - **L1d:** 192 KiB (6 instâncias)
  - **L1i:** 192 KiB (6 instâncias)
  - **L2:** 3 MiB (6 instâncias)
  - **L3:** 8 MiB (2 instâncias)
- **Virtualização:** AMD-V

## Memória RAM

- **Total utilizável pelo sistema:** 7,2 GiB (`7.497.844 kB`)
- **Swap:** 4,0 GiB
- **Observação:** ~512 MiB da RAM física são reservados como VRAM dedicada da GPU integrada.
- **Velocidade (clock de memória):**
  - Clock real reportado (`MCLK` / `FCLK` via `amdgpu`): **1600 MHz** (estado ativo; estado mínimo de `400 MHz`)
  - Taxa efetiva equivalente (inferida para memória DDR): **3200 MT/s** (DDR4-3200)
  - *Nota:* Para confirmar número de módulos e configuração de canais (*single* vs. *dual channel*), execute `sudo dmidecode -t memory`.

## GPU

- **Modelo:** AMD/ATI Renoir — Radeon RX Vega 6 (gráficos integrados da APU Ryzen, PCI `1002:1636`, slot `0000:07:00.0`)
- **Driver em uso:** `amdgpu`
- **GPU dedicada:** Nenhuma detectada (não há GPU NVIDIA ou outra placa VGA listada no barramento PCI)
- **Frequências (`SCLK` via `amdgpu`):**
  - **Máxima:** **1,9 GHz** (`1900 MHz`)
  - **Mínima (ociosa):** **0,2 GHz** (`200 MHz`)
  - **Estado ocioso observado na coleta:** **0,4 GHz** (`400 MHz`)

## VRAM

- **VRAM dedicada (reservada da RAM para a iGPU):** **512 MiB** (`536.870.912` bytes)
- **Memória compartilhada (GTT):** **~3,58 GiB** (`3.838.894.080` bytes)
- **Velocidade da VRAM:** Por ser uma GPU integrada, compartilha a própria memória RAM do sistema (`MCLK`/`FCLK` em **1600 MHz** no estado ativo, equivalente a **3200 MT/s** DDR4 inferido).

## Energia / Potência (Watts)

- **Leitura direta no sistema (`hwmon` / `amdgpu`):**
  - Como é uma GPU integrada (APU), o driver **não** expõe `power1_cap` nem `power1_cap_max` exclusivos para a GPU.
  - O único sensor de potência exposto é o **PPT** (*Package Power Tracking*, consumo total compartilhado entre CPU + GPU no pacote), que registrou **34 W** (`34.000.000` µW) no momento da coleta.
- **Especificação oficial da APU AMD Ryzen 5 4600G (CPU + GPU juntos):**
  - **TDP padrão:** **65 W** (cTDP configurável de 45 W a 65 W conforme placa-mãe/BIOS)
  - **Limite padrão de pacote AM4 (PPT):** **88 W** compartilhados entre os núcleos de CPU e a GPU integrada

## Programa em C++ (`hello-specs.cpp`)

O arquivo [hello-specs.cpp](hello-specs.cpp) consulta em tempo real `/proc/cpuinfo`, `/proc/meminfo` e `/sys/class/drm` (além de exibir a referência de arquitetura/TDP da APU) usando apenas a biblioteca padrão C++17.

Para compilar e executar:

```bash
g++ -std=c++17 -Wall -Wextra -pedantic hello-specs.cpp -o hello-specs
./hello-specs
```
