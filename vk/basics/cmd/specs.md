# Especificações Vulkan do Computador

Dados coletados através do programa [hello-specs.cpp](file:///home/aluno/.cg_Javier_Cadima/Materia_cg/vk/basics/cmd/hello-specs.cpp).

## Instância Vulkan

- **Versão da API da Instância:** `1.4.363`
- **Extensões de Instância Suportadas:** `24`
- **Layers de Instância Disponíveis (`12`):**
  - `VK_LAYER_MESA_device_select` (spec `1.4.303`, impl `1`)
  - `VK_LAYER_LUNARG_screenshot` (spec `1.4.363`, impl `1`)
  - `VK_LAYER_KHRONOS_shader_object` (spec `1.4.363`, impl `1`)
  - `VK_LAYER_LUNARG_monitor` (spec `1.4.363`, impl `1`)
  - `VK_LAYER_LUNARG_crash_diagnostic` (spec `1.4.360`, impl `1`)
  - `VK_LAYER_KHRONOS_validation` (spec `1.4.363`, impl `1`)
  - `VK_LAYER_KHRONOS_synchronization2` (spec `1.4.363`, impl `1`)
  - `VK_LAYER_LUNARG_api_dump` (spec `1.4.363`, impl `2`)
  - `VK_LAYER_LUNARG_gfxreconstruct` (spec `1.4.363`, impl `4194309`)
  - `VK_LAYER_KHRONOS_profiles` (spec `1.4.363`, impl `1`)
  - `VK_LAYER_MESA_overlay` (spec `1.4.303`, impl `1`)
  - `VK_LAYER_INTEL_nullhw` (spec `1.1.73`, impl `1`)

---

## Dispositivos Físicos Encontrados (`2`)

### Dispositivo 0: AMD Radeon Graphics (RADV RENOIR)

| Propriedade | Valor |
|---|---|
| **Tipo** | Integrated GPU |
| **API Version** | `1.4.318` |
| **Driver Version** | `25.2.8` (`0x6402008`) |
| **Vendor ID** | `0x1002` |
| **Device ID** | `0x1636` |
| **Extensões Suportadas** | `197` |

#### Heaps de Memória
- **Heap 0:** `1391.0 MB` `[Host]`
- **Heap 1:** `2782.0 MB` `[Device Local]`

#### Famílias de Filas (Queue Families)
- **Family 0** (`count=1`): `Graphics`, `Compute`, `Transfer`, `SparseBinding`
- **Family 1** (`count=4`): `Compute`, `Transfer`, `SparseBinding`
- **Family 2** (`count=1`): `SparseBinding`

#### Limites Principais
- `maxImageDimension2D`: `16384`
- `maxImageDimension3D`: `2048`
- `maxComputeWorkGroupCount`: `[4294967295, 65535, 65535]`
- `maxComputeWorkGroupSize`: `[1024, 1024, 1024]`
- `maxComputeWorkGroupInvocations`: `1024`
- `maxPushConstantsSize`: `256 bytes`
- `maxBoundDescriptorSets`: `32`
- `maxSamplerAnisotropy`: `16.0`

#### Recursos Principais (Features)
- `geometryShader`: Sim
- `tessellationShader`: Sim
- `multiDrawIndirect`: Sim
- `samplerAnisotropy`: Sim
- `shaderFloat64`: Sim
- `shaderInt64`: Sim

---

### Dispositivo 1: llvmpipe (LLVM 20.1.2, 256 bits)

| Propriedade | Valor |
|---|---|
| **Tipo** | CPU |
| **API Version** | `1.4.318` |
| **Driver Version** | `25.2.8` (`0x6402008`) |
| **Vendor ID** | `0x10005` |
| **Device ID** | `0x0` |
| **Extensões Suportadas** | `161` |

#### Heaps de Memória
- **Heap 0:** `7322.1 MB` `[Device Local]`

#### Famílias de Filas (Queue Families)
- **Family 0** (`count=1`): `Graphics`, `Compute`, `Transfer`, `SparseBinding`

#### Limites Principais
- `maxImageDimension2D`: `16384`
- `maxImageDimension3D`: `4096`
- `maxComputeWorkGroupCount`: `[65535, 65535, 65535]`
- `maxComputeWorkGroupSize`: `[1024, 1024, 1024]`
- `maxComputeWorkGroupInvocations`: `1024`
- `maxPushConstantsSize`: `256 bytes`
- `maxBoundDescriptorSets`: `8`
- `maxSamplerAnisotropy`: `16.0`

#### Recursos Principais (Features)
- `geometryShader`: Sim
- `tessellationShader`: Sim
- `multiDrawIndirect`: Sim
- `samplerAnisotropy`: Sim
- `shaderFloat64`: Sim
- `shaderInt64`: Sim
