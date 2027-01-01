# STM32 GPDMA LLI Library (`v2.0.0`)

[![CI](https://github.com/Kojima-Hiroki-asdfghjkl/stm32-gpdma-lli/actions/workflows/ci.yml/badge.svg)](https://github.com/Kojima-Hiroki-asdfghjkl/stm32-gpdma-lli/actions/workflows/ci.yml)

English | [日本語](README.md)

A bare-metal, header-only **C++20 library** that builds and validates STM32 GPDMA Linked-List Items (LLIs) at compile time using `consteval` / `constexpr` and the type system, resolving addresses via ELF relocation.

## About This Project

Rather than starting out as a general-purpose framework, this library grew out of real development needs: making error-prone manual LLI construction safe, supporting heterogeneous LLIs and loops, and moving construction and verification to compile time. It continues to be used in the author's own projects.

- **No STM32 HAL / LL dependency**: Operates directly on GPDMA registers (channel setup/enable and peripheral control remain the application's responsibility).
- **Compile-time topology verification**: Construction, wiring, and finalization APIs are `consteval`-only; there is no runtime `__builtin_trap()` path.
- **Zero dynamic initializers**: Using `constinit` and ELF relocations produces ROM load images with zero `_GLOBAL__sub_I_*` static constructors.
- **Self-modifying Descriptor Dispatcher**: Supports Mode A (fixed-slot array) and Mode B (variable-size packed chain) for CPU-free transfer switching and dynamic dispatch.
- **Hardware-verified MCUs**: **STM32U575** (Cortex-M33), **STM32H7S3** (Cortex-M7).
- **Development**: Designed and hardware-verified by the author, with much of the C++20 implementation built in collaboration with AI (see [Development & AI Usage](#development--ai-usage)).

## What This Library Solves

It moves error-prone `CLLR` generation, intra-ROOT offset calculation, alignment management, and link/setting consistency checks to compile time while preserving full register-level control over GPDMA.

## Table of Contents

- [Design Principles](#design-principles)
- [Scope & Responsibilities](#scope--responsibilities)
- [Requirements](#requirements)
- [Integration (CMake)](#integration-cmake)
- [Header Layout](#header-layout)
- [Core Model & Address Idioms](#core-model--address-idioms)
- [Quick Start](#quick-start)
- [API Quick Reference](#api-quick-reference)
- [Descriptor Dispatcher (Mode A / Mode B)](#descriptor-dispatcher-mode-a--mode-b)
- [Placement Rules (64 KiB Alignment, Flash vs SRAM, Cortex-M7 Cache)](#placement-rules-64-kib-alignment-flash-vs-sram-cortex-m7-cache)
- [Examples (`examples/`)](#examples-examples)
- [Generated Code & ELF Excerpt](#generated-code--elf-excerpt)
- [Migration Guide (`v1.1.0` → `v2.0.0`)](#migration-guide-v110--v200)
- [Verification Status](#verification-status)
- [Development & AI Usage](#development--ai-usage)
- [License Scope](#license-scope)

---

## Design Principles

This library is built around the following design principles:

- **Compile-time construction and verification**: LLI layout, wiring, offsets, and register settings are checked via C++20 types and `consteval`, with no runtime topology builder or fallback path.
- **Static initialization & ELF relocation**: `constinit` and pointer union members delegate address resolution to the linker, emitting zero static constructors (`_GLOBAL__sub_I_*`).
- **Minimal runtime overhead**: Starting a static sequence only requires `load()` and enabling the DMA channel (lightweight link-patching APIs such as `connect_selector()` and `set_next()` are provided only when dynamic switching is needed).

> Copying a finalized `.SRAM2` load image from Flash to SRAM during startup is identical to standard `.data` initialization ("placing a pre-built binary image") and is distinct from constructing a node graph at runtime.

---

## Scope & Responsibilities

This library scopes itself strictly to **static LLI construction, validation, and loading**. DMA channel and peripheral lifecycle management remain the application's responsibility.

| Library Responsibilities | Application Responsibilities (Out of Scope) |
|---|---|
| Static construction of LLI / Chain / Group / finalized ROOT | DMA channel init, start (`CCR.EN`), stop, reset, and ensuring `CCR.EN == 0` before `load()` |
| `CLLR` generation and static offset/link resolution | Peripheral setup (SPI / TIM / GPIO, etc.), DMA request line (`CTR2.REQSEL`), transfer widths, and triggers |
| Compile-time link and setting checks via `gpdma::check::*` | `RCC` clock enable, `SECCFGR` / `PRIVCFGR` setup, completion/error handling (`IDLEF` / `DTEF` / `ULEF` / `USEF`), and NVIC |
| Loading `CLBAR` / `CLLR` via `load<Entry>()` | 64 KiB-aligned linker sections (`.ld`) and startup ROM → SRAM copy (`Reset_Handler`) |
| Descriptor Dispatcher construction & predefined link switching (`connect_selector` / `set_next` / `set_end`) | Buffer lifetime management, DMA-accessible memory placement (avoiding DTCM/ITCM on Cortex-M7), and D-Cache coherency |
| — | Selecting a 2D-capable GPDMA channel when `check::uses_2d() == true` |
| — | Ensuring runtime `LLIn+1` (`UB1 = 1`) has `CBR1.BNDT > 0` (RM0456 `USEF` rule) |

> **Build-time `BNDT == 0` vs runtime requirement**: `check::settings()` allows `CBR1.BNDT == 0` at build time for runtime-patched placeholders (such as `make_dispatch_pair()`'s initial executor). At runtime, however, every linked-list item (`LLIn+1`, `UB1 = 1`) must have **`CBR1.BNDT > 0`** (per RM0456, loading an LLI with `UB1 = 1` and `BNDT == 0` triggers `USEF`; null transfers with `BNDT == 0` are only permitted in initial channel register file LLI0 before `CCR.EN`).

---

## Requirements

- C++20 compiler (`concepts`, `consteval`, `constinit`)
- 32-bit address space (`sizeof(void*) == 4`, STM32 Cortex-M)
- CMake 3.22+ (when consuming as a CMake target)
- Bare-metal project (no HAL / LL DMA dependency)
- Each finalized ROOT must fit within **64 KiB** (`CLBAR` window limit)
- Verified compilers: `arm-none-eabi-g++` / GCC / Clang (`IAR` / `MSVC`, etc. are untested)

---

## Integration (CMake)

This library provides the header-only `INTERFACE` target `stm32_gpdma_lli::stm32_gpdma_lli`.

### Using `FetchContent`

```cmake
include(FetchContent)

FetchContent_Declare(
    stm32_gpdma_lli
    GIT_REPOSITORY https://github.com/Kojima-Hiroki-asdfghjkl/stm32-gpdma-lli.git
    GIT_TAG v2.0.0
)
FetchContent_MakeAvailable(stm32_gpdma_lli)

target_link_libraries(your_firmware PRIVATE
    stm32_gpdma_lli::stm32_gpdma_lli
)
```

### Using `add_subdirectory`

```cmake
add_subdirectory(external/stm32-gpdma-lli)

target_link_libraries(your_firmware PRIVATE
    stm32_gpdma_lli::stm32_gpdma_lli
)
```

When included as a subproject, `STM32_GPDMA_LLI_BUILD_TESTS` defaults to `OFF`.

### Running Tests

```bash
# ARM GCC cross-compile test suite
cmake -S . -B build-arm -G Ninja \
  -DCMAKE_SYSTEM_NAME=Generic \
  -DCMAKE_CXX_COMPILER=arm-none-eabi-g++ \
  -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY \
  -DSTM32_GPDMA_LLI_BUILD_TESTS=ON \
  -DSTM32_GPDMA_LLI_TEST_EXTRA_CXX_FLAGS="-mcpu=cortex-m33 -mfpu=fpv5-sp-d16 -mfloat-abi=hard"
ctest --test-dir build-arm --output-on-failure
```

On a host 32-bit multilib toolchain, pass `-DSTM32_GPDMA_LLI_TEST_EXTRA_CXX_FLAGS="-m32"`.

---

## Header Layout

All public types, concepts, and functions live in `namespace gpdma`, and static validation free functions live in `namespace gpdma::check`. Internal helpers are isolated in `namespace gpdma::detail` and must not be included directly.

- **Umbrella header**: `include/gpdma_lli.hpp`
- **Public modules (`include/gpdma/`)**:
  - `lli_t.hpp` / `registers.hpp` / `chain.hpp` / `types.hpp` / `group.hpp` / `check.hpp` / `step.hpp` / `dispatch.hpp` / `loader.hpp`
- **Internal implementation (`include/gpdma/detail/`, do not include directly)**:
  - `diagnostics.hpp` / `layout_traits.hpp` / `step_nodes.hpp` / `group_meta.hpp` / `group_wiring.hpp` / `check_impl.hpp` / `dispatch_meta.hpp` / `dispatch_impl.hpp`

---

## Core Model & Address Idioms

```text
Group (group: composable / unfinalized ROOT, finalized_group: finalized ROOT)
└─ List  [tags: GroupTag, ListTag]
   └─ Node  (Chain: sequence of GPDMA LLI register images)
```

| Concept | Meaning | Stored in ROOT at runtime |
|---|---|---|
| Node | Single GPDMA LLI register image | Node bytes only |
| Chain | Physical node sequence created by `make_chain()` | Nodes only |
| List | Chain tagged with `GroupTag` and `ListTag` | Chain only |
| Group / ROOT | Flattened LLI image (`group` / `finalized_group`) | Chains only |

### `LLI_*` / `DESC_*` Naming Convention

Each struct suffix encodes the included GPDMA registers:

- `1` = `CTR1`, `2` = `CTR2`, `B` = `CBR1`, `S` = `CSAR`, `D` = `CDAR`, `3` = `CTR3`, `B2` = `CBR2`
- `LLI_*`: Standard hardware LLI struct with trailing `CLLR` (e.g., `LLI_12BSD_t`, `LLI_12BSD_3B2_t`)
- `DESC_*`: Descriptor Dispatcher update payload without `CLLR` (e.g., `DESC_12BS_t`)

### Recommended Address Idioms

Every `LLI_*` / `DESC_*` struct with `CSAR` / `CDAR` exposes anonymous unions:

- `CSAR`: `uint32_t CSAR;` / `const volatile void* CSAR_pointer;`
- `CDAR`: `uint32_t CDAR;` / `volatile void* CDAR_pointer;`

```cpp
constexpr gpdma::LLI_12BSD_t node = {
    .CTR1 = 0x0002'4002UL,
    .CTR2 = 0x0000'0200UL,
    .CBR1 = 4UL,
    // 1. Use pointer members for static/RAM/volatile objects
    .CSAR_pointer = &source_value,
    // 2. Use integer members + offsetof for constexpr peripheral register addresses
    .CDAR = GPIOC_BASE + offsetof(GPIO_TypeDef, BSRR)
};
```

> `CSAR_pointer` / `CDAR_pointer` accept `volatile`-qualified pointers without casts. CMSIS macros like `GPIOC->BSRR` expand to `reinterpret_cast`, which is not valid in `constexpr`, so use `PERIPH_BASE + offsetof(...)` for peripheral registers.

---

## Quick Start

A minimal sequence that runs a one-shot initialization (`Init`: nodes `0 → 1`), automatically links into a loop body (`Loop`: nodes `2 → 3`), and uses `jump` to repeat `2 → 3 → 2 → ...`:

```cpp
#include "gpdma_lli.hpp"

struct AppGroup;
struct Init;
struct Loop;

constexpr uint32_t GPIO_HIGH_C = 1UL << 6;         // PC6 High
constexpr uint32_t GPIO_LOW_C  = 1UL << (6 + 16);  // PC6 Low
constexpr uint32_t GPIO_HIGH_D = 1UL << 11;        // PD11 High
constexpr uint32_t GPIO_LOW_D  = 1UL << (11 + 16); // PD11 Low
constexpr uint32_t GPIOC_BSRR  = GPIOC_BASE + offsetof(GPIO_TypeDef, BSRR);
constexpr uint32_t GPIOD_BSRR  = GPIOD_BASE + offsetof(GPIO_TypeDef, BSRR);

constexpr gpdma::LLI_12BSD_t make_gpio_write(const uint32_t& val, uint32_t bsrr)
{
    return {
        .CTR1 = 0x0002'4002UL,
        .CTR2 = 0x010B'0200UL,
        .CBR1 = 4UL,
        .CSAR_pointer = &val,
        .CDAR = bsrr
    };
}

constexpr auto initList = gpdma::make_list<AppGroup, Init>(
    gpdma::make_chain(
        make_gpio_write(GPIO_HIGH_C, GPIOC_BSRR), // 0: PC6 High
        make_gpio_write(GPIO_LOW_C,  GPIOC_BSRR)  // 1: PC6 Low (auto-links to Loop)
    )
);
constexpr auto loopList = gpdma::make_list<AppGroup, Loop>(
    gpdma::make_chain(
        make_gpio_write(GPIO_HIGH_D, GPIOD_BSRR), // 2: PD11 High
        make_gpio_write(GPIO_LOW_D,  GPIOD_BSRR)  // 3: PD11 Low
    )
);

[[gnu::section(".lli_data_0")]] // Place in a 64 KiB-aligned section (see Placement Rules)
constexpr auto ROOT = gpdma::finalize_group(
    gpdma::make_group(
        initList,
        loopList,
        gpdma::jump<gpdma::list_tail<AppGroup, Loop>, gpdma::list_entry<AppGroup, Loop>>{} // 3 -> 2
    )
);

using Entry = gpdma::list_entry<AppGroup, Init>;

static_assert(gpdma::is_finalized_group_v<decltype(ROOT)>);
static_assert(gpdma::check::group<Entry>(ROOT));
static_assert(gpdma::check::settings(ROOT));
static_assert(gpdma::check::nodes_reachable<Entry>(ROOT));
static_assert(!gpdma::check::uses_2d(ROOT));

// Runtime (while GPDMA channel is disabled, after preparing null LLI0)
GPDMA1_Channel0->CCR |= DMA_CCR_RESET;
while ((GPDMA1_Channel0->CCR & DMA_CCR_RESET) != 0U) {}
GPDMA1_Channel0->CBR1 = 0U;
gpdma::load<Entry>(*GPDMA1_Channel0, ROOT);
GPDMA1_Channel0->CCR |= DMA_CCR_EN;
```

![Logic analyzer waveform](docs/logic_analyzer.png)

> Hardware capture example (STM32U575): transitions from the initialization sequence (`0 → 1 → 2`) into the loop body (`2 → 3 → 2 → ...`) with zero CPU intervention.

### Static Validation API (`namespace gpdma::check`)

All public static validators are unified under `namespace gpdma::check` (legacy validator member functions on `descriptor_dispatch_layout` have been removed).

- Chain preset: `gpdma::check::group<Entry>(root)`
- Dispatcher preset: `gpdma::check::dispatcher<Entry, DispatchLayout>(image, execution_root, steps)`
- Individual checks: `check::links`, `check::settings`, `check::entry_init`, `check::selector_preserved`, `check::no_empty_loops`, `check::acyclic`, `check::uses_2d`, `check::nodes_reachable`, `check::steps_reachable`, `check::all_reachable`

> When hosting multiple independent `GroupTag` entry points inside one finalized ROOT (as in `examples/mode_b_and_2d_selftest/user_main.cpp`), run the individual `check::*` checks instead of `check::dispatcher`, because `check::dispatcher` includes whole-ROOT reachability (`all_reachable`).

### Runtime Modification Policy

| Operation | Support | Mechanism |
|---|---|---|
| Building/changing topology (add/remove/retype nodes) | **Not supported** (`consteval`-only) | `make_group()` / `finalize_group()` |
| Updating data/control registers | **Supported** | Write `CSAR`/`CDAR`/`CBR1.BNDT`/`CTR2` in SRAM while GPDMA is stopped or in a safe window |
| Re-linking predefined nodes/steps | **Supported** | `connect_selector()`, `start_cllr<Pos>(root)`, `set_next()` / `set_end()` |

---

## API Quick Reference

| Category | API | Purpose |
|---|---|---|
| **Build & Wire (`consteval`)** | `make_chain(n0, n1, ...)` | Build a physical node sequence (Chain) |
| | `make_list<G, L>(chain)` | Tag a Chain with `GroupTag` / `ListTag` |
| | `make_group(items...)` | Compose Lists, subgroups, and wiring declarations into a `group` |
| | `instantiate<InstanceTag>(group)` | Reuse/clone an existing `group` wrapped in `instanced_tag<InstanceTag, OrigG>` |
| | `jump<From, To>{}` | Declarative link wiring (`From` → `To`) |
| | `end_list(list)` / `end_node<Pos>{}` | Declare explicit termination (`CLLR = 0`; `end_list` is a `consteval` wrapper function) |
| | `finalize_group(group)` | Finalize into `finalized_group` (required by `load()`) |
| **Named Positions** | `list_entry<G, L>` / `list_tail<G, L>` / `node_at<G, L, N>` | Address a List's entry, tail, or `N`-th node |
| **Descriptor Dispatcher** | `make_dispatch_pair<ExecutorLLI>(selector)` / `make_dispatch_pair(selector, initial_exec)` | Build adjacent Selector + Executor pair |
| | `descriptor_dispatch_layout<Sel, Exe, Root>` | Define dispatcher layout traits |
| | `plan_fixed_steps(...)` / `plan_fixed_step_ring(...)` → `.bind(steps, exec_root)` (also `make_steps` / `make_step_ring` / `make_step`) | Build Mode A (fixed-slot array, 12B header) |
| | `plan_steps(...)` / `plan_step_ring(...)` → `.bind(steps, exec_root)` | Build Mode B (variable-size packed chain, 16B header) |
| | `set_next<From, To>(steps, exec_root)` / `set_next(steps, from, to, exec_root)` / `set_end<Idx>(steps)` / `set_end(steps, idx)` | Runtime link patching (Mode A & Mode B) |
| | `initialize_selector(root, exec_root, steps, start_at<I>{})` | Initialize Selector before enabling DMA |
| | `connect_selector(exec_root, steps, idx, policy)` | Runtime index switch (`auto_dispatch{}` / `literal_dispatch{}` / `table_dispatch{}`) |
| **Static Checks (`gpdma::check`)** | `check::group<Entry>(root)` / `check::dispatcher<Entry, Layout>(...)` | Recommended composite checks |
| | `check::links`, `check::settings`, `check::entry_init`, `check::selector_preserved`, `check::no_empty_loops`, `check::acyclic`, `check::uses_2d`, `check::nodes_reachable`, `check::steps_reachable`, `check::all_reachable` | Individual static checks |
| **Runtime Load & Helpers** | `load<Entry>(ch, root)` | Load `CLBAR` / `CLLR` into a disabled channel |
| | `start_cllr<Pos>(root)` | Compute compile-time `CLLR` jump value for `Pos` |

---

## Descriptor Dispatcher (Mode A / Mode B)

Allows a single channel to switch between transfer descriptors using self-modifying LLIs:

- **Mode A (fixed-slot array, 12B header)**: `descriptor_step<ExecutorImage>` / `fixed_descriptor_step_chain` updating `CSAR` / `CDAR` / `CLLR`. Supports all 127 `DESC_*` and all 128 `LLI_*` types.
- **Mode B (variable-size packed chain, 16B header)**: `descriptor_step_chain` updating `CBR1` / `CSAR` / `CDAR` / `CLLR` to pack heterogeneous `DESC_*` / `LLI_*` steps tightly.
- **Runtime `connect_selector()` policies**: `auto_dispatch{}` (default: `literal_dispatch` for `N <= 6`, `table_dispatch` for `N > 6`), `literal_dispatch{}` (0B `.rodata`), and `table_dispatch{}` (`N × 8B` table, branchless O(1)).

### Minimal Mode A Example (Fixed-Slot Array)

```cpp
using namespace gpdma;
struct App; struct Dispatch;
using Sel = list_entry<App, Dispatch>;
using Exe = list_tail<App, Dispatch>;

constexpr auto ROOT = finalize_group(make_group(
    make_list<App, Dispatch>(make_dispatch_pair<LLI_12BSD_t>(
        LLI_12BSD_t{ .CTR1 = kCtr1, .CTR2 = kCtr2 }
    ))
));
using root_t = std::remove_cv_t<decltype(ROOT)>;
using layout_t = descriptor_dispatch_layout<Sel, Exe, root_t>;
extern root_t EXEC_ROOT;

// Build a ring of fixed-size steps (2-stage: plan_fixed_step_ring -> bind)
constexpr auto PLAN_A = layout_t::plan_fixed_step_ring(
    DESC_12BSD_t{ .CTR1 = kCtr1, .CTR2 = kCtr2, .CBR1 = kLen, .CSAR_pointer = src0, .CDAR = kDst },
    DESC_12BSD_t{ .CTR1 = kCtr1, .CTR2 = kCtr2, .CBR1 = kLen, .CSAR_pointer = src1, .CDAR = kDst }
);
constexpr decltype(PLAN_A)::type STEPS_A = PLAN_A.bind(STEPS_A, EXEC_ROOT);

// During SRAM2 image init (or at runtime)
layout_t::initialize_selector(img, EXEC_ROOT, STEPS_A, start_at<0>{});
layout_t::connect_selector(EXEC_ROOT, STEPS_A, idx); // auto_dispatch{}
```

### Minimal Mode B Example (Variable-Size Packed Chain)

```cpp
// Pack heterogeneous LLI_* / DESC_* steps tightly (2-stage: plan_steps -> bind)
constexpr auto PLAN_B = layout_t::plan_steps(
    LLI_12BSD_t{ .CTR1 = kCtr1, .CTR2 = kCtr2, .CBR1 = 8, .CSAR_pointer = src0, .CDAR_pointer = dst0, .CLLR = start_cllr<Sel>(ROOT) },
    LLI_BSD_t  { .CBR1 = 12, .CSAR_pointer = src1, .CDAR_pointer = dst1, .CLLR = 0U }
);
using root_t = std::remove_cv_t<decltype(ROOT)>;
extern root_t EXEC_ROOT;
constexpr decltype(PLAN_B)::type STEPS_B = PLAN_B.bind(STEPS_B, EXEC_ROOT);

// Runtime start-step switch (works even when STEPS_B is in Flash .rodata)
layout_t::connect_selector(EXEC_ROOT, STEPS_B, idx, table_dispatch{});
// Both Mode A and Mode B support runtime link patching when steps are in RAM:
//   layout_t::set_next(steps, from_idx, to_idx, EXEC_ROOT);
//   layout_t::set_end(steps, idx);
```

See [examples/spi_descriptor_dispatch/user_main.cpp](examples/spi_descriptor_dispatch/user_main.cpp) (Mode A) and [examples/mode_b_and_2d_selftest/user_main.cpp](examples/mode_b_and_2d_selftest/user_main.cpp) (Mode B + runtime `connect_selector` + 2D) for complete examples. Earlier development snapshots remain preserved on the `v2.0.0-rc.1` Git tag.

---

## Placement Rules (64 KiB Alignment, Flash vs SRAM, Cortex-M7 Cache)

- **One finalized ROOT per 64 KiB section**: The section base address must have its lower 16 bits equal to `0x0000`. To host multiple independent sequences in one window, combine them under distinct `GroupTag`s in a single finalized ROOT and switch with `gpdma::load<Entry>()`.
- **Flash direct placement vs SRAM placement**: Purely static ROOTs that do not use Descriptor Dispatcher or runtime patching can be placed directly in a 64 KiB-aligned Flash section with `constexpr` (e.g., `.lli_data_0` in `examples/tim_gpio_toggle/user_main.cpp`). ROOTs modified at runtime or used by a Dispatcher must be placed in SRAM (e.g., `.SRAM2`) with `constinit` and copied from ROM in `Reset_Handler`.
- **Cortex-M7 (e.g., STM32H7S3) D-Cache note**: When D-Cache is enabled, mark writable LLI regions and DMA buffers as Non-Cacheable via the MPU or call `SCB_CleanDCache_by_Addr()` before starting DMA. DTCM and ITCM are not accessible by GPDMA.

Example linker section snippet for SRAM2 execution ROOT:

```ld
.SRAM2 :
{
    . = ALIGN(4);
    _sram2_start = .;
    KEEP(*(.SRAM2))
    KEEP(*(.SRAM2.*))
    . = ALIGN(4);
    _sram2_end = .;
} > SRAM2 AT > ROM

_sram2_load = LOADADDR(.SRAM2);
ASSERT((_sram2_load & 3) == 0, "Error: _sram2_load must be 4-byte aligned!");
ASSERT((ADDR(.SRAM2) & 0xFFFF) == 0, "Error: .SRAM2 must be 64 KiB aligned!");
ASSERT(SIZEOF(.SRAM2) <= 0x10000, "Error: .SRAM2 exceeds 64 KiB!");
ASSERT(((_sram2_end - _sram2_start) & 3) == 0, "Error: .SRAM2 size must be 4-byte aligned!");
```

Copy `_sram2_load` into `_sram2_start.._sram2_end` inside `Reset_Handler` after `SystemInit()` and before `.data`/`.bss` initialization.

---

## Examples (`examples/`)

- [examples/constexpr_example.cpp](examples/constexpr_example.cpp): Minimal compile-time verification example (syntax-checked in CI on GCC, Clang, and `arm-none-eabi-g++`)
- [examples/tim_gpio_toggle/user_main.cpp](examples/tim_gpio_toggle/user_main.cpp): STM32U575 `LPTIM2` + `GPIOA` loop DMA example
- [examples/spi_descriptor_dispatch/user_main.cpp](examples/spi_descriptor_dispatch/user_main.cpp): STM32U575 Mode A Descriptor Dispatch (GPIOD double toggle → SPI TX loop)
- [examples/mode_b_and_2d_selftest/user_main.cpp](examples/mode_b_and_2d_selftest/user_main.cpp): STM32U575 Mode B (heterogeneous 7-step packed chain + dynamic `CLLR` branch), runtime `connect_selector` policies, and 2D rectangle copy self-test (`GPDMA1_Channel12`)

`examples/*/user_main.cpp` are integration snippets intended to be dropped into an existing STM32CubeMX / bare-metal project (providing `user_main.h` and `stm32u575xx.h`). STMicroelectronics-derived files (`.s` / `.ld`) are intentionally excluded from `examples/`.

### SPI Descriptor Dispatch Capture Example (STM32U575)

Hardware capture corresponding to `examples/spi_descriptor_dispatch/user_main.cpp` (transitions from `PD11` toggle pulses into periodic SPI burst transfers without CPU intervention).

![SPI Descriptor Dispatch overview](docs/spi_descriptor_dispatch_overview.png)

| Burst | Time (s) | Transmitted bytes (10 B, MOSI) | Step |
|---|---|---|---|
| #1 | `1.830832` | `10, 11, 12, 13, 14, 15, 16, 17, 18, 19` | Step 0 |
| #2 | `1.831830` | `0, 1, 2, 3, 4, 5, 6, 7, 8, 9` | Step 1 |
| #3 | `1.832829` | `40, 41, 42, 43, 44, 45, 46, 47, 48, 49` | Step 2 |
| #4 | `1.833827` | `12, 13, 14, 15, 16, 17, 18, 19, 20, 21` | Step 3 |
| #5 | `1.834825` | `10, 11, 12, 13, 14, 15, 16, 17, 18, 19` | Step 0 (loop) |

Source data: [spi_descriptor_dispatch_capture.csv](docs/spi_descriptor_dispatch_capture.csv)

<details>
<summary>Zoomed SPI decode (10–19 → 0–9 → 40–49 → 12–21 loop)</summary>

![SPI Descriptor Dispatch decode](docs/spi_descriptor_dispatch_decode.png)

</details>

---

## Generated Code & ELF Excerpt

Build output from `examples/mode_b_and_2d_selftest` (STM32U575, `arm-none-eabi-g++ -Og`):

### 1. `gpdma::load<Entry>()` and start (`arm-none-eabi-objdump -d`)

All offset calculations and `CLLR` encoding are folded at compile time, reducing runtime execution to four instructions writing `CLBAR` / `CLLR` plus setting `CCR.EN`.

```asm
; ch.CBR1 = 0U;
 8000a76: 2200          movs   r2, #0
 8000a78: f8c3 2098     str.w  r2, [r3, #152]   @ CBR1 (0x98)

; gpdma::load<DispatchSelector>(ch, EXEC_ROOT);
 8000a7c: 4a3d          ldr    r2, [pc, #244]   @ 0x20030000 (EXEC_ROOT -> CLBAR)
 8000a7e: 651a          str    r2, [r3, #80]    @ CLBAR (0x50)
 8000a80: 4a3d          ldr    r2, [pc, #244]   @ 0xf8010000 (start_cllr -> CLLR)
 8000a82: f8c3 20cc     str.w  r2, [r3, #204]   @ CLLR  (0xcc)

; ch.CCR |= DMA_CCR_EN;
 8000a86: 6e5a          ldr    r2, [r3, #100]   @ CCR   (0x64)
 8000a88: f042 0201     orr.w  r2, r2, #1
 8000a8c: 665a          str    r2, [r3, #100]   @ CCR   (0x64)

; Literal pool
 8000b74: 20030000      .word  0x20030000       @ EXEC_ROOT (SRAM2 64 KiB aligned)
 8000b78: f8010000      .word  0xf8010000       @ DispatchSelector CLLR
```

### 2. Section placement & zero dynamic initializers (`readelf -S` / `nm`)

```text
# arm-none-eabi-readelf -S
  [Nr] Name      Type      Addr     Off    Size   ES Flg Lk Inf Al
  [ 3] .rodata   PROGBITS  08001280 002280 0004a8 00   A  0   0  4
  [14] .SRAM2    PROGBITS  20030000 003000 000070 00  WA  0   0  4

# arm-none-eabi-nm -C -S
20030000 0000006c D selftest_lli::EXEC_ROOT     (108 B, static in .SRAM2)
0800155c 000000f8 r selftest_lli::MODE_B_STEPS  (248 B, static in .rodata)

# _GLOBAL__sub_I_* (dynamic initializers): 0
```

---

## Migration Guide (`v1.1.0` → `v2.0.0`)

| `v1.1.0` | `v2.0.0` | Notes |
|---|---|---|
| Global namespace | `namespace gpdma` / `gpdma::check` | Internals isolated in `gpdma::detail` |
| `include/gpdma_lli_t.hpp` | `include/gpdma/lli_t.hpp` | Umbrella `#include "gpdma_lli.hpp"` remains |
| `make_lli(...)` | `make_chain(...)` | `lli` reserved for hardware LLI types/helpers |
| `make_lli_group(...)` | `make_list(...)` + `make_group(...)` + `finalize_group(...)` | `consteval`-only, type-enforced finalization |
| `patch_jump<From, To>(root)` | `jump<From, To>{}` in `make_group(...)` | Declarative wiring, no `__builtin_trap()` |
| `validate_root(root)` | `gpdma::check::group<Entry>(root)` | Unified under `namespace gpdma::check` |
| `load_lli<Pos>(ch, root)` | `gpdma::load<Pos>(ch, root)` | Requires `finalized_group` |
| `CSAR` / `CDAR` (`uint32_t` only) | Added `CSAR_pointer` / `CDAR_pointer` | `const volatile void*` / `volatile void*` |

Key changes since `v2.0.0-rc.1`:
- Removed legacy public validator member functions from `descriptor_dispatch_layout`; use `gpdma::check::*` exclusively.
- Changed `CSAR_pointer` / `CDAR_pointer` to `const volatile void*` / `volatile void*`.
- Standardized CMake target name to `stm32_gpdma_lli::stm32_gpdma_lli`.

---

## Verification Status

### Hardware Verified
- **STM32U575** (Cortex-M33):
  - Mode A Descriptor Dispatch loop (GPIOD double toggle followed by SPI TX loop, including cold boot)
  - Self-test (14/14 ALL PASS) covering Mode B (`descriptor_step_chain` 16B header, heterogeneous 7-step packed chain & dynamic `CLLR` branch), runtime `connect_selector(..., idx, policy)` (`auto_dispatch` / `literal_dispatch` / `table_dispatch` / OOB), and 2D rectangle copy (`LLI_12BSD_3B2_t`, `GPDMA1_Channel12`)
  - `LPTIM2` + `GPIOA` loop DMA
- **STM32H7S3** (Cortex-M7):
  - Production application SPI GPDMA transfer

### Automated Tests (CTest)
- 35 compile / negative-diagnostic tests (`-std=c++20 -Wall -Wextra -Wno-missing-field-initializers -Wpedantic`)
- Large-chain stress test (640 nodes under default compiler limits)
- Standalone self-contained check for all 18 headers (`-Wall -Wextra -Wpedantic -Werror`)
- Linked ARM Cortex-M33 ELF layout, relocation, and zero-`_GLOBAL__sub_I_*` checks across 7 optimization/LTO configs (`-O0`/`-Og`/`-O2`/`-O3`/`-Os`/`-O2 -flto`/`-Os -flto`)
- Clang 19 C++20 pedantic compatibility check
- Automated via GitHub Actions CI across 3 jobs (`arm-none-eabi`, `host-gcc-m32`, `host-clang-m32`), running all CTest cases and `examples/constexpr_example.cpp` syntax check

---

## Development & AI Usage

`v2.0.0` was designed and verified by the author in collaboration with AI for much of the C++20 template metaprogramming implementation:

- **Author**: Core architecture (standard-layout structs, `offsetof`-based static offset resolution, relocation-complete design), real-world requirements, disassembly/ELF inspection, STM32U575/STM32H7S3 hardware and logic analyzer verification, and final design decisions.
- **AI assistance**: C++20 template metaprogramming implementation, automated test suite, and documentation drafting.

---

## License Scope

This entire repository (`include/`, `tests/`, `examples/`, `docs/`, `CMakeLists.txt`, `.github/`, and documentation) is provided under the MIT License ([LICENSE](LICENSE)).

> Earlier development snapshots (`v2.0.0-rc.1` and prior) remain preserved in history on the `v2.0.0-rc.1` Git tag.
