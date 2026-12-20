# STM32 GPDMA LLI Library (`v2.0.0-rc.1`)

English | [日本語](README.md)

> **Status: `v2.0.0-rc.1` public snapshot (Feature Freeze)**
>
> This directory is the public `v2.0.0-rc.1` release snapshot. The root `include/` directory in `STM32U5-GPDMA-LLI-Library` remains at `v1.1.0` until the `v2.0.0` release.
> For the Japanese version, see [README.md](README.md).

## Contents

- [1. Overview & Status](#1-overview--status)
- [2. Header Layout](#2-header-layout)
- [3. Usage Guide](#3-usage-guide)
  - [3.1 Mental Model](#31-mental-model)
  - [3.2 Build Nodes, Chains, and Lists](#32-build-nodes-chains-and-lists)
  - [3.3 Named Positions](#33-named-positions)
  - [3.4 Groups and Finalized ROOTs](#34-groups-and-finalized-roots)
  - [3.5 Automatic Links, Jumps, and Termination](#35-automatic-links-jumps-and-termination)
  - [3.6 Reuse and Composition](#36-reuse-and-composition)
  - [3.7 Descriptor Dispatcher (Mode A / Mode B)](#37-descriptor-dispatcher-mode-a--mode-b)
  - [3.8 Load, Start, and Placement Rules](#38-load-start-and-placement-rules)
- [4. API Reference](#4-api-reference)
- [5. Complete Build-Time Example](#5-complete-build-time-example)
- [6. Changes from `v2.0.0-beta.4` & Migration Guide](#6-changes-from-v200-beta4--migration-guide)
- [7. Validation Status, Hardware Notes & Remaining Work](#7-validation-status-hardware-notes--remaining-work)

---

## 1. Overview & Status

This library is a **bare-metal, header-only C++20 library** that builds and validates STM32 GPDMA linked lists (LLIs) at compile time using `consteval` / `constexpr` and the type system, completing final address resolution through ELF relocations.

It moves error-prone manual `CLLR` generation, ROOT-relative offset calculations, alignment checks, and link/register validation to compile time while keeping direct control over GPDMA registers.

- **No STM32 HAL / LL dependency**: Operates directly on GPDMA registers (channel setup, enabling, and peripheral control remain caller responsibilities).
- **`consteval` build-time validation**: Topology construction, wiring, and finalization APIs are compile-time-only with zero runtime `__builtin_trap()` paths.
- **Zero dynamic initializers**: `constinit` plus ELF relocations produce a complete ROM load image with no `_GLOBAL__sub_I_*` constructors.
- **Self-modifying Descriptor Dispatcher**: Supports fixed-slot arrays (Mode A) and variable-size packed chains (Mode B) for CPU-free transfer switching and dynamic dispatch.
- **Hardware-verified MCUs**: **STM32U575** (Cortex-M33) and **STM32H7S3** (Cortex-M7).

**Requirements**

- C++20 compiler (`concepts`, `consteval`, `constinit`)
- 32-bit address space (`sizeof(void*) == 4`, STM32 Cortex-M targets)
- Bare-metal setup with no STM32 HAL / LL dependency
- Each finalized ROOT must fit within **64 KiB** (`CLBAR` window limit)

### Development & AI Usage

The `v2.0.0` release was built in collaboration with AI for much of the C++20 template metaprogramming implementation, under the author's design and verification.

- **Author-owned areas**: Core architecture design (static offset resolution and relocation-complete layout using standard-layout structs and `offsetof`), requirements derived from real-world issues, disassembly/ELF output audits (verifying zero dynamic initializers and zero unintended runtime code), hardware validation on STM32U575 / STM32H7S3 with logic analyzer captures, and final design decisions.
- **AI-assisted areas**: C++20 template metaprogramming implementation (declarative builder APIs, balanced binary tree chains, and static check suites), automated test suite generation, and documentation authoring/organization.

The internal implementation complexity is backed by 47 automated tests, ARM ELF link/relocation verification across optimization levels, and real hardware validation to guarantee the contract (output binary and runtime behavior).

---

## 2. Header Layout

All public types, concepts, and functions live in `namespace gpdma`, with static check free functions grouped under `namespace gpdma::check`. Internal helpers reside in `namespace gpdma::detail` and must not be included directly.

- **Umbrella header**: `include/gpdma_lli.hpp`
- **Public modules (`include/gpdma/`)**:
  - `lli_t.hpp`, `registers.hpp`, `chain.hpp`, `types.hpp`, `group.hpp`, `check.hpp`, `step.hpp`, `dispatch.hpp`, `loader.hpp`
- **Internal implementation (`include/gpdma/detail/`, do not include directly)**:
  - `diagnostics.hpp`, `layout_traits.hpp`, `step_nodes.hpp`, `group_meta.hpp`, `group_wiring.hpp`, `check_impl.hpp`, `dispatch_meta.hpp`, `dispatch_impl.hpp`

Include `#include "gpdma_lli.hpp"` for convenience, and either qualify symbols with `gpdma::` or write `using namespace gpdma;` inside a local/sequence namespace.

---

## 3. Usage Guide

### 3.1 Mental Model

```text
Group (group: mutable component / finalized_group: finalized ROOT)
└─ List  [tags: GroupTag, ListTag]
   └─ Node  (Chain: GPDMA LLI register images)
```

| Element | Meaning | Runtime storage in ROOT |
|---|---|---|
| Node | One GPDMA LLI register image | Yes |
| Chain | Ordered Node sequence built by `make_chain()` | Nodes only |
| List | One Chain labeled with `GroupTag` and `ListTag` | Chain only |
| Group / ROOT | Flattened LLI sequence (`group` / `finalized_group`) | Chains only |

`GroupTag` and `ListTag` are compile-time type tags. They add zero strings, pointers, or tag fields to the ROOT image.

### 3.2 Build Nodes, Chains, and Lists

A Node is a register image such as `LLI_12BSD_t`. All `LLI_*` and `DESC_*` types containing `CSAR` or `CDAR` provide anonymous union members `CSAR_pointer` / `CDAR_pointer` for `constexpr` / `constinit` initialization without `reinterpret_cast`.

```cpp
constexpr LLI_12BSD_t GPIO_HIGH_NODE = {
    .CTR1 = 0x0002'4002,
    .CTR2 = 0x0000'0200,
    .CBR1 = 4,
    .CSAR_pointer = &GPIO_HIGH_VALUE,
    .CDAR = GPIOC_BASE + offsetof(GPIO_TypeDef, BSRR)
};
```

> Use `CSAR_pointer` / `CDAR_pointer` for static variables or RAM buffers, and the integer `CSAR` / `CDAR` members for fixed `volatile` peripheral register addresses (`CDAR_pointer` is non-`volatile` `void*`).

Build a physical Node chain with `make_chain()` and label it with `make_list()`:

```cpp
struct MainGroup;
struct GpioPulse;

constexpr auto gpioChain = make_chain(
    GPIO_HIGH_NODE, // Node 0
    GPIO_LOW_NODE   // Node 1
);

constexpr auto gpioList = make_list<MainGroup, GpioPulse>(gpioChain);
```

Supported `make_list()` forms:

```cpp
make_list<GroupTag, ListTag>(chain); // full named hierarchy
make_list<ListTag>(chain);           // uses default_group_tag
make_list(chain);                    // anonymous, sequential use only
```

Use the anonymous form only when the List runs in declaration order and does not require a named entry, jump target, dispatcher position, or Group-tag boundary.

### 3.3 Named Positions

Reference nodes by logical position rather than physical List index:

```cpp
using PulseHigh  = node_at<MainGroup, GpioPulse, 0>;
using PulseLow   = node_at<MainGroup, GpioPulse, 1>;
using PulseEntry = list_entry<MainGroup, GpioPulse>;
using PulseTail  = list_tail<MainGroup, GpioPulse>;
```

- Node indices are 0-based within the selected List.
- Prefer `list_entry` and `list_tail` for public entry/exit aliases so adding Nodes to either end of a List does not break callers.
- The `GroupTag + ListTag` pair must be unique within one ROOT (anonymous Lists are excluded from named lookup).

### 3.4 Groups and Finalized ROOTs

Build both reusable sub-Groups and full ROOTs with `make_group()`, then finalize with `finalize_group()`.

```cpp
constexpr auto mainGroup = make_group(
    make_list<MainGroup, Setup>(make_chain(SETUP_NODE)),
    make_list<MainGroup, Transfer>(make_chain(TX_NODE_0, TX_NODE_1))
);

constexpr auto ROOT = finalize_group(
    make_group(
        mainGroup,
        errorGroup,
        jump<
            list_tail<MainGroup, Transfer>,
            list_entry<ErrorGroup, Stop>
        >{}
    )
);

static_assert(check::group<list_entry<MainGroup, Setup>>(ROOT));
static_assert(check::links(ROOT));
```

- All topology-building and finalization APIs (`make_chain()`, `make_list()`, `end_list()`, `make_group()`, `instantiate()`, `finalize_group()`, `make_dispatch_pair()`) are **`consteval`-only** with no runtime `__builtin_trap()` paths.
- `make_group()` flattens Lists and unfinalized sub-Groups, recalculates ROOT-relative `CLLR` links, auto-connects adjacent Lists sharing the same `GroupTag`, and applies wiring rules (`jump` / `end_node`) from inner to outer.
- Conflicting wiring rules targeting the same source node inside one `make_group()` call are rejected by `static_assert` (while outer rules may still override inner sub-Group rules).
- `finalize_group()` strips the compile-time wiring-rule type parameters with zero runtime size change and returns a `finalized_group` ready for `descriptor_dispatch_layout` and `load()` (further `make_group()` / `instantiate()` calls on a finalized ROOT fail at compile time).

### 3.5 Automatic Links, Jumps, and Termination

Adjacent Lists sharing the same `GroupTag` connect automatically unless the preceding List is wrapped in `end_list()`.

```cpp
constexpr auto group = make_group(
    end_list(make_list<MainGroup, Setup>(setupChain)),
    make_list<MainGroup, Transfer>(transferChain)
);
```

Boundaries between different `GroupTag`s terminate by default. Declare explicit transitions with `jump<From, To>{}` and explicit node termination with `end_node<Position>{}`:

```cpp
constexpr auto group = make_group(
    make_list<MainGroup, Transfer>(transferChain),
    end_node<node_at<MainGroup, Transfer, 1>>{}
);
```

### 3.6 Reuse and Composition

Use `instantiate<InstanceTag>()` to place an unfinalized Group template more than once in the same ROOT:

```cpp
struct InstanceA;
struct InstanceB;

constexpr auto subGroup = make_group(
    instantiate<InstanceA>(groupTemplate),
    instantiate<InstanceB>(groupTemplate),
    jump<
        list_tail<instanced_tag<InstanceA, OrigGroupTag>, Step>,
        list_entry<instanced_tag<InstanceB, OrigGroupTag>, Step>
    >{}
);
```

- `instantiate<InstanceTag>()` rewrites `GroupTag` in both Lists and internal `jump` / `end_node` rules to `instanced_tag<InstanceTag, GroupTag>` and returns a new `group`.
- Combine unfinalized Groups directly with `make_group(subGroup, otherGroup, jump<...>{})`.

### 3.7 Descriptor Dispatcher (Mode A / Mode B)

A dispatcher executes as `selector → executor → following List`:

- **Selector types**: All 4 1D selector types (`LLI_12BSD_t`, `LLI_1BSD_t`, `LLI_2BSD_t`, `LLI_BSD_t`). `selector.CBR1` and `selector.CLLR` are derived automatically, and `CTR1` / `CTR2` validate only hardware-mandatory bits (`SINC=1`, `DINC=1`, Word width, `PAM==0`, `PFREQ==0`, `TRIGPOL!=0b11`), supporting both software-triggered and hardware-triggered (`SWREQ=0`) selectors.
- **Executor types**: All 127 `DESC_*` types (excluding `DESC__t`) and all 128 `LLI_*` types (including `CLLR`-based dynamic branching).
- **Pair helper**: Use `make_dispatch_pair<ExecutorLLI>(selector)` or `make_dispatch_pair(selector, initial_executor)` to build adjacent Selector + Executor pairs.
- **Mode A (12B header, fixed-slot array)**: `descriptor_step<ExecutorImage>` (`CSAR`/`CDAR`/`CLLR` header) with C arrays, `std::array`, or `fixed_descriptor_step_chain` (`make_step()`, `make_step_ring()`, `make_steps()`, `plan_fixed_step_ring()`, `plan_fixed_steps()`, prefix-shortened `DESC_*` support).
- **Mode B (16B header, variable-size packed chain)**: `variable_descriptor_step<ExecutorImage>` / `descriptor_step_chain<StepImages...>` (`CBR1`/`CSAR`/`CDAR`/`CLLR` header) for heterogeneous packed steps (`plan_step_ring()`, `plan_steps()`, `make_step_ring()`, `make_steps()`, runtime `set_next<From, To>()` / `set_end<Idx>()`).
- **Post-Selector rule**: Any Executor with effective `BNDT > 0` must update both `CSAR` and `CDAR` (`*SD*` types); 0-byte branches or preloads without `CSAR`+`CDAR` must explicitly set `CBR1 = 0` (e.g. `LLI_B_t{ .CBR1 = 0, .CLLR = target }`).

Create the 3-argument `descriptor_dispatch_layout` from the finalized ROOT type:

```cpp
using root_t = std::remove_cv_t<decltype(ROOT)>;
using dispatcher_t = descriptor_dispatch_layout<
    SpiSequence::DispatchSelector,
    SpiSequence::DispatchExecutor,
    root_t
>;

extern root_t EXECUTION_ROOT;

constinit const dispatcher_t::step_for<DESC_12BSD_t> steps[4] = {
    dispatcher_t::make_step(&steps[1], EXECUTION_ROOT, transfer0),
    dispatcher_t::make_step(&steps[2], EXECUTION_ROOT, transfer1),
    dispatcher_t::make_step(&steps[3], EXECUTION_ROOT, transfer2),
    dispatcher_t::make_step(&steps[0], EXECUTION_ROOT, transfer3)
};

[[gnu::used]]
[[gnu::section(".SRAM2")]]
constinit root_t EXECUTION_ROOT = [] {
    auto root = ROOT;
    dispatcher_t::initialize_selector(root, EXECUTION_ROOT, steps, start_at<0>{});
    return root;
}();
```

For runtime selector connection or switching, use `connect_selector()`:

- **Compile-time fixed step (`start_at<N>{}`)**: Emits constant stores only (`0 B` `.rodata` table, zero branching).
- **Runtime index (`start_index`)**: `connect_selector(root, steps, start_index, policy = auto_dispatch{})` or `connect_selector<Policy>(root, steps, start_index)` returns `bool` (`false` if out of range).
  - `auto_dispatch{}` (default): In Mode B, selects `literal_dispatch{}` for `N <= 6` (`auto_dispatch::literal_threshold`) and `table_dispatch{}` for `N > 6`.
  - `literal_dispatch{}`: Emits fold-expanded immediate stores (`0 B` `.rodata` table).
  - `table_dispatch{}`: In Mode B, emits a compact `N × 8 B` offset table (`uint16_t` up to 64 KiB, `std::size_t` fallback above) for branchless `O(1)` lookup. Mode A always uses direct `O(1)` array indexing and accepts all policy tags.

### 3.8 Load, Start, and Placement Rules

`load()` writes only `CLBAR` and `CLLR`. Stopping, resetting, and enabling the channel remain caller responsibilities.

```cpp
channel.CCR |= 0x0000'0002u; // RESET
channel.CBR1 = 0;             // null LLI0 (CCR.RESET does not clear CBR1/CSAR/CDAR)

load<Entry>(channel, EXECUTION_ROOT);

channel.CCR |= 0x0000'0001u; // EN
```

> **Placement rule (one finalized ROOT per 64 KiB section):**
> Every `CLLR` inside a finalized ROOT is computed as an offset starting from `0` at the beginning of that ROOT, and GPDMA `CLBAR` holds only the upper 16 bits (64 KiB boundary). Place **at most one finalized ROOT** per 64 KiB-aligned section (lower 16 bits `0x0000`). To host multiple independent sequences in one 64 KiB window, combine them into a single finalized ROOT under distinct `GroupTag`s and select the entry via `load<EntryPosition>()`.

> **Flash vs. SRAM placement:**
> For a purely static ROOT that does not use the Descriptor Dispatcher or runtime patching, you can place it directly in **Flash (`.rodata`) in a 64 KiB-aligned section as `constexpr`** without copying it to SRAM.

#### Linker Script (`.ld`) and Startup Copy Example

When executing a writable (`constinit`) ROOT from SRAM, define a dedicated section in your linker script and copy its ROM load image to SRAM at startup (excerpted from [example/STM32U575xx_FLASH.ld](example/STM32U575xx_FLASH.ld) and [example/startup_stm32u575xx.s](example/startup_stm32u575xx.s)):

```ld
MEMORY
{
  SRAM2 (rw) : ORIGIN = 0x20030000, LENGTH = 64K
}

SECTIONS
{
  .SRAM2 :
  {
    . = ALIGN(8);
    __sram2_start__ = .;
    KEEP(*(.SRAM2))
    KEEP(*(.SRAM2.*))
    . = ALIGN(8);
    __sram2_end__ = .;
  } > SRAM2 AT > ROM

  __sram2_load__ = LOADADDR(.SRAM2);
  __sram2_size__ = SIZEOF(.SRAM2);

  ASSERT((ADDR(.SRAM2) & 0xFFFF) == 0, "Error: .SRAM2 is not 64 KiB aligned!")
  ASSERT(__sram2_size__ <= 0x10000, "Error: .SRAM2 exceeds 64 KiB!")
  ASSERT((__sram2_size__ & 3) == 0, "Error: .SRAM2 size is not a multiple of 4!")
  ASSERT((__sram2_start__ & 3) == 0 && (__sram2_load__ & 3) == 0,
         "Error: .SRAM2 addresses must be 4-byte aligned!")
}
```

In `Reset_Handler`, copy `__sram2_load__` to `__sram2_start__ .. __sram2_end__` in 4-byte words immediately after `SystemInit()` and before `.data` / `.bss` initialization (see `LoopCopySram2Init` in [example/startup_stm32u575xx.s](example/startup_stm32u575xx.s)).

> **Note for Cortex-M7 (e.g., STM32H7S3):**
> When D-Cache is enabled, mark the SRAM region holding the ROOT / descriptor steps as Non-Cacheable in the MPU, or clean the D-Cache (`SCB_CleanDCache_by_Addr`, etc.) before starting or updating DMA.

---

## 4. API Reference

| Goal | API |
|---|---|
| Build one physical Node chain | `make_chain()` |
| Label a Chain with Group/List tags | `make_list()` |
| Stop automatic same-GroupTag linking | `end_list()` |
| Build or combine a Group / mutable ROOT | `make_group()` |
| Reuse an unfinalized Group more than once | `instantiate()` |
| Declare a jump or node termination at build time | `jump<From, To>{}`, `end_node<Position>{}` |
| Finalize a ROOT for execution | `finalize_group()` |
| Build a Selector + Executor pair | `make_dispatch_pair()` |
| Define descriptor dispatch layout | `descriptor_dispatch_layout` |
| Build or link Mode A / Mode B steps | `make_step()`, `make_step_ring()`, `make_steps()`, `plan_step_ring()`, `plan_steps()`, `plan_fixed_step_ring()`, `plan_fixed_steps()`, `set_next()`, `set_end()` |
| Select initial step / connect selector at runtime | `start_at<N>`, `connect_selector()` (`auto_dispatch`, `literal_dispatch`, `table_dispatch`) |
| Recommended composite static checks | `check::group()`, `check::dispatcher()` |
| Validate Group `CLLR` links or Dispatcher binding | `check::links()` |
| Validate entry init / `USEF` / 2D / Selector preservation | `check::entry_init()`, `check::settings()`, `check::uses_2d()`, `check::selector_preserved()` |
| Validate reachability / acyclicity / empty loops | `check::nodes_reachable()`, `check::steps_reachable()`, `check::all_reachable()`, `check::acyclic()`, `check::no_empty_loops()` |
| Load a named entry | `load<Position>()` |

---

## 5. Complete Build-Time Example

The bundled sample [example/v2_0_0_rc_1_user_main.cpp](example/v2_0_0_rc_1_user_main.cpp) demonstrates a self-modifying GPDMA linked-list sequence on STM32U575. After the CPU initializes the channel register file, calls `load()` with a named entry point, and enables `GPDMA1_Channel0`, GPDMA executes two `GpioDSequence` pulses (`Instance1` → `Instance2`) and then repeatedly runs the SPI descriptor-dispatch loop without further CPU descriptor selection:

1. Reads one descriptor from a Flash `.rodata` descriptor ring.
2. Advances the selector state to the next descriptor.
3. Rewrites the executor node with the selected SPI transfer.
4. Executes the SPI transfer.
5. Disables SPI after the transfer completes.
6. Updates the GPIO control signal.
7. Returns to the selector and repeats.

Observed hardware transfer sequence (after descriptor 3, the ring wraps back to descriptor 0):

| Descriptor | Source offset | Length | Observed MOSI data |
|---:|---:|---:|---|
| 0 | `DUMMY + 10` | 10 bytes | `10-19` |
| 1 | `DUMMY + 0` | 10 bytes | `0-9` |
| 2 | `DUMMY + 40` | 10 bytes | `40-49` |
| 3 | `DUMMY + 12` | 10 bytes | `12-21` |

Build-time code excerpt:

```cpp
constexpr auto DESC_SEL_EXE = gpdma::make_dispatch_pair<gpdma::LLI_12BSD_t>(
    gpdma::LLI_12BSD_t{
        .CTR1 = 0x000A'400A,
        .CTR2 = 0x0000'0200
    }
);

namespace SpiGpioSequence
{
    using namespace gpdma;

    struct Group;
    struct Initial;
    struct LoopSetup;
    struct Dispatch;
    struct Finish;

    using Entry = list_entry<Group, Initial>;
    using DispatchSelector = list_entry<Group, Dispatch>;
    using DispatchExecutor = list_tail<Group, Dispatch>;

    constexpr auto group = make_group(
        make_list<Group, Initial>(...),
        make_list<Group, LoopSetup>(...),
        make_list<Group, Dispatch>(DESC_SEL_EXE),
        make_list<Group, Finish>(...),
        jump<list_tail<Group, Initial>, DispatchSelector>{},
        jump<list_tail<Group, Finish>, list_entry<Group, LoopSetup>>{}
    );
}

constexpr auto SPI_GPIO_ROOT = gpdma::finalize_group(
    gpdma::make_group(
        GpioDSequence::group,
        SpiGpioSequence::group,
        gpdma::jump<GpioDSequence::Exit, SpiGpioSequence::Entry>{}
    )
);

static_assert(gpdma::check::group<GpioDSequence::Entry>(SPI_GPIO_ROOT));
static_assert(gpdma::check::settings(SPI_GPIO_ROOT));
static_assert(gpdma::check::nodes_reachable<GpioDSequence::Entry>(SPI_GPIO_ROOT));
static_assert(!gpdma::check::uses_2d(SPI_GPIO_ROOT));
static_assert(gpdma::is_finalized_group_v<decltype(SPI_GPIO_ROOT)>);

using root_t = std::remove_cv_t<decltype(SPI_GPIO_ROOT)>;
using descriptor_dispatch_t = gpdma::descriptor_dispatch_layout<
    SpiGpioSequence::DispatchSelector,
    SpiGpioSequence::DispatchExecutor,
    root_t
>;

extern root_t SPI_GPIO_EXECUTION_ROOT;

constexpr descriptor_step_t descList[4] = {
    descriptor_dispatch_t::make_step(&descList[1], SPI_GPIO_EXECUTION_ROOT, test_spi_dat1),
    descriptor_dispatch_t::make_step(&descList[2], SPI_GPIO_EXECUTION_ROOT, test_spi_dat2),
    descriptor_dispatch_t::make_step(&descList[3], SPI_GPIO_EXECUTION_ROOT, test_spi_dat3),
    descriptor_dispatch_t::make_step(&descList[0], SPI_GPIO_EXECUTION_ROOT, test_spi_dat4)
};

constexpr auto make_execution_root_image()
{
    auto root = SPI_GPIO_ROOT;
    descriptor_dispatch_t::initialize_selector(
        root, SPI_GPIO_EXECUTION_ROOT, descList, gpdma::start_at<0>{}
    );
    return root;
}

static_assert(gpdma::check::dispatcher<GpioDSequence::Entry, descriptor_dispatch_t>(
    make_execution_root_image(),
    SPI_GPIO_EXECUTION_ROOT,
    descList
));
static_assert(!gpdma::check::uses_2d(descList));

[[gnu::used]]
[[gnu::section(".SRAM2")]]
constinit root_t SPI_GPIO_EXECUTION_ROOT = make_execution_root_image();
```

---

## 6. Changes from `v2.0.0-beta.4` & Migration Guide

### 6.1 Public API, Type, Trait/Concept Naming Cleanup & `namespace gpdma::check` (breaking change)

- Removed redundant `lli` prefixes from the `chain` / `list` / `group` layers under `namespace gpdma`, keeping `lli` strictly for single hardware LLI types/helpers (`LLI_*_t`, `LLIType`, `valid_lli_layout`, `lli_flags`, `lli_offset`).
- Removed the redundant `append_lli_group()` wrapper and unified unfinalized group composition under `make_group()`.
- Moved all static check free functions into `namespace gpdma::check` (`gpdma/check.hpp`, internal `gpdma/detail/check_impl.hpp`).
- No `[[deprecated]]` aliases are kept prior to `v2.0.0`.

| Old (`v2.0.0-beta.4`) | New (`v2.0.0-rc.1`) | Primary header |
|---|---|---|
| `make_lli(...)` | `make_chain(...)` | `gpdma/chain.hpp`, `gpdma/dispatch.hpp` |
| `make_lli_group(...)` | `make_group(...)` | `gpdma/group.hpp` |
| `finalize_lli_group(...)` | `finalize_group(...)` | `gpdma/group.hpp` |
| `append_lli_group(...)` | (removed; use `make_group(...)`) | `gpdma/group.hpp` |
| `make_raw_lli_group(...)` | `make_raw_group(...)` | `gpdma/types.hpp` |
| `validate_chain<Entry>(...)` | `check::group<Entry>(...)` | `gpdma/check.hpp` |
| `validate_root(...)` | `check::links(...)` | `gpdma/check.hpp` |
| `validate_dispatch<L>(...)` | `check::links<L>(...)` | `gpdma/dispatch.hpp` |
| `validate_dispatcher<Entry, L>(...)` | `check::dispatcher<Entry, L>(...)` | `gpdma/dispatch.hpp` |
| `validate_entry_init<Entry>(...)` | `check::entry_init<Entry>(...)` | `gpdma/check.hpp` |
| `validate_node_settings(...)` | `check::settings(...)` | `gpdma/check.hpp` |
| `validate_step_settings(...)` | `check::settings(...)` | `gpdma/dispatch.hpp` |
| `validate_selector_preserved<L>(...)` | `check::selector_preserved<L>(...)` | `gpdma/dispatch.hpp` |
| `validate_no_empty_loops<...>(...)` | `check::no_empty_loops<...>(...)` | `gpdma/check.hpp`, `gpdma/dispatch.hpp` |
| `is_acyclic<...>(...)` | `check::acyclic<...>(...)` | `gpdma/check.hpp`, `gpdma/dispatch.hpp` |
| `uses_2d_registers(...)` | `check::uses_2d(...)` | `gpdma/check.hpp`, `gpdma/dispatch.hpp` |
| `all_nodes_reachable<Entry>(...)` | `check::nodes_reachable<Entry>(...)` | `gpdma/check.hpp` |
| `all_steps_reachable<L>(...)` | `check::steps_reachable<L>(...)` | `gpdma/dispatch.hpp` |
| `all_dispatch_reachable<Entry, L>(...)` | `check::all_reachable<Entry, L>(...)` | `gpdma/dispatch.hpp` |
| `load_lli<Entry>(ch, root)` | `load<Entry>(ch, root)` | `gpdma/loader.hpp` |
| `is_finalized_lli_group<T>` / `_v` | `is_finalized_group<T>` / `_v` | `gpdma/group.hpp` |
| `MutableLliGroup` / `FinalizedLliGroup` | `MutableGroup` / `FinalizedGroup` | `gpdma/group.hpp` |
| `LLIChainType` | `ChainType` | `gpdma/chain.hpp` |
| `LLI_Node<Ts...>` | `chain<Ts...>` | `gpdma/chain.hpp` |
| `lli_list<...>` / `lli_group<...>` / `finalized_lli_group<...>` | `list<...>` / `group<...>` / `finalized_group<...>` | `gpdma/types.hpp` |

**Before / After**

```cpp
// Before (v2.0.0-beta.4)
constexpr auto ch   = gpdma::make_lli(n0, n1, n2);
constexpr auto ls   = gpdma::make_list<Grp, List>(ch);
constexpr auto grp  = gpdma::make_lli_group(ls, gpdma::end_node<...>{});
constexpr auto root = gpdma::finalize_lli_group(grp);

static_assert(gpdma::validate_chain<Entry>(root));
static_assert(gpdma::is_finalized_lli_group_v<decltype(root)>);
gpdma::load_lli<Entry>(*GPDMA1_Channel0, root);
```

```cpp
// After (v2.0.0-rc.1)
constexpr auto ch   = gpdma::make_chain(n0, n1, n2);
constexpr auto ls   = gpdma::make_list<Grp, List>(ch);
constexpr auto grp  = gpdma::make_group(ls, gpdma::end_node<...>{});
constexpr auto root = gpdma::finalize_group(grp);

static_assert(gpdma::check::group<Entry>(root));
static_assert(gpdma::is_finalized_group_v<decltype(root)>);
gpdma::load<Entry>(*GPDMA1_Channel0, root);
```

### 6.2 Large-Chain `constexpr` Limit Resolution

- Converted `gpdma::chain<Ts...>` to a standard-layout **balanced binary tree** (`left` / `right`) with identical byte layout, reducing recursion depth from $O(N)$ to $O(\log N)$.
- Replaced $O(N^2)$ link validation with summary-array validation and $O(\log N)$ binary search.
- Converted `fixup_chain`, `collect_chain_node_summaries`, `chain_settings_valid_impl`, and `chain_type_uses_2d_impl` to binary recursion and eliminated duplicate root summary passes.

### 6.3 Runtime-Index `connect_selector` Dispatch Policies

- Added `RuntimeDispatchPolicy` tags (`auto_dispatch`, `literal_dispatch`, `table_dispatch`) for both Mode A and Mode B (see [Section 3.7](#37-descriptor-dispatcher-mode-a--mode-b)).

### 6.4 Clang 19 C++20 Pedantic Compatibility & Mode B 3-Arg Validation Fixes

- Replaced pre-lifetime member calls in Mode B static-storage self-binding (`plan.bind(chain, exec_root)`) with `detail::step_node_ref<Index>()` for strict C++20 `[basic.life]` compliance and resolved warnings under `-std=c++20 -Wall -Wextra -Wpedantic -Werror`.
- Fixed 3-argument `check::dispatcher(image, execution_root, steps)` on Mode B `descriptor_step_chain` when `image` and `execution_root` are distinct objects so graph checks inspect internal `CDAR` consistency on `image` while `check::links()` enforces `&execution_root` binding, matching Mode A.

---

## 7. Validation Status, Hardware Notes & Remaining Work

### Validation Status

- **Automated test suite**: **47/47 passed**
  - **Compile & negative diagnostic tests (35/35)** under `-std=c++20 -Wall -Wextra -Wno-missing-field-initializers -Wpedantic`.
  - **Large-chain stress test (1/1)**: 320 nodes × 2 lists (**640 nodes**) statically validated under default compiler limits (~0.5 s).
  - **Standalone self-contained header check (1/1)**: all 18 headers under `-std=c++20 -Wall -Wextra -Wpedantic -Werror`.
  - **ARM Cortex-M33 linked ELF layout & relocation tests (7/7)**: `-O0`, `-Og`, `-O2`, `-O3`, `-Os`, `-O2 -flto`, and `-Os -flto` (`_GLOBAL__sub_I_*` = 0, `.init_array` = 0 B, `RWE` segments = 0, exact Mode A / Mode B relocated words).
  - **Clang 19 C++20 pedantic check (1/1)** and **host 32-bit GCC `-m32` pedantic checks (2/2)**.
- **Firmware checks (6 optimization/LTO presets)**:
  - `.SRAM2` = **280 B** (`0x000118` at `0x20030000`, `SPI_GPIO_EXECUTION_ROOT`)
  - `descList` = **128 B** (`0x80`, Flash `.rodata`)
  - Zero `LOAD segment with RWX permissions` warnings and zero `_GLOBAL__sub_I_*` dynamic initializers.
- **Hardware validation**:
  - **STM32U575** (Cortex-M33): Confirmed two GPIOD pulses followed by continuous SPI descriptor-dispatch transfers, including cold boot from Flash.
  - **STM32H7S3** (Cortex-M7): Confirmed operation in a real-world application (SPI GPDMA display transfers).

### Hardware & Runtime Integration Notes

- **SRAM2 execution image & startup copy**: `SPI_GPIO_EXECUTION_ROOT` is placed in `.SRAM2` (`> SRAM2 AT > ROM`), copied by `Reset_Handler` immediately after `SystemInit()` and before `.data`/`.bss` initialization (see [Section 3.8](#38-load-start-and-placement-rules)).
- **Runtime update safety**: Topology construction is `consteval`-only. At runtime, update data/control registers (`CSAR`, `CDAR`, `CBR1.BNDT`, `CTR2`, etc.) while GPDMA is stopped (or in a safe interval), or switch pre-defined links via `connect_selector()`, `start_cllr<Pos>(root)`, and Mode B `set_next()` / `set_end()`.
- **Sample hardware setup**: STM32U575 (80 MHz, HSI16 for SPI1), GPDMA1 Channel 0, SPI1 unidirectional TX (`PA5` SCK, `PA7` MOSI), `PC6` control output, `PD11` GPIOD toggle output, `LPTIM1` 1 kHz trigger.
- **Demo-specific peripheral behavior**: SPI1 disable in the sample uses an observed undocumented SPI RX DMA request near TXC after enabling unidirectional TX. This is specific to the demo ([example/v2_0_0_rc_1_user_main.cpp](example/v2_0_0_rc_1_user_main.cpp)) and is **not a responsibility or dependency of this library** (revalidate on other MCUs, silicon revisions, SPI configurations, or clocks).
- **Linker script**: [example/STM32U575xx_FLASH.ld](example/STM32U575xx_FLASH.ld) marks SRAM regions `(rw)` to eliminate RWX segment warnings.

#### Out of Scope for Library & `check::*` (Caller Responsibilities)

- **Lifetime** of objects referenced by `CSAR` / `CDAR` (do not point to stack variables) and placement in **DMA-accessible memory** (do not place them in inaccessible regions such as Cortex-M7 DTCM / ITCM).
- Validity of peripheral setup, DMA request routing (`CTR2.REQSEL`), data width, and trigger configuration.
- Never call `load()` while `CCR.EN == 1` (`CLBAR` / `CLLR` are locked, and `load()` performs no runtime check).
- When a sequence uses 2D transfer nodes (`check::uses_2d() == true`), select a **2D-capable GPDMA channel** on the target MCU.

### Remaining Work Before `v2.0.0`

`v2.0.0-rc.1` establishes **Feature Freeze**. Remaining steps before `v2.0.0`:

- Final validation (dogfooding) in real-world applications.
- Promote v2 headers and the CMake `INTERFACE` target (`stm32u5_gpdma_lli::stm32u5_gpdma_lli`) to root `include/` and `CMakeLists.txt`, and freeze the public API.

### Logic Capture & Archive

The runtime DMA sequence and waveforms are identical to `v2.0.0-beta.3`. See `capture/` for captures and `archive/` for previous snapshots:

- `capture/v2_0_0_beta_3_capture.sal`, `capture/v2_0_0_beta_3_capture.csv`
- `capture/v2_0_0_beta_3_capture_1.png`, `capture/v2_0_0_beta_3_capture_2.png`
- Previous snapshots: `archive/` ([README_v2.0.0-beta.4.md](archive/README_v2.0.0-beta.4.md), [gpdma_lli_v2_development_status.md](archive/gpdma_lli_v2_development_status.md), etc.)

### License Scope

The library files in this directory (`include/gpdma_lli.hpp`, `include/gpdma/**`) and the author's sample (`example/v2_0_0_rc_1_user_main.cpp`) are covered by the repository root MIT License ([../../LICENSE](../../LICENSE)).

STMicroelectronics-derived files such as `example/STM32U575xx_FLASH.ld` (BSD 3-Clause) and `example/startup_stm32u575xx.s`, as well as any other third-party files, are outside the scope of the MIT License and remain subject to their respective original copyright notices and license terms.
