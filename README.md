# STM32 GPDMA LLI Library (`v2.0.0`)

[![CI](https://github.com/Kojima-Hiroki-asdfghjkl/stm32-gpdma-lli/actions/workflows/ci.yml/badge.svg)](https://github.com/Kojima-Hiroki-asdfghjkl/stm32-gpdma-lli/actions/workflows/ci.yml)

[English](README.en.md) | 日本語

STM32 GPDMA のリンクドリスト（LLI）を **C++20 の `consteval` / `constexpr` と型システムで静的に構築・検証し、ELF リロケーションでアドレス解決まで完結させるベアメタル向けヘッダオンリーライブラリ** です。

## このプロジェクトについて

汎用ライブラリの開発を出発点としたのではなく、手作業では間違いやすいLLI構築を安全にし、異種LLIやループを扱い、構築と検証をコンパイル時へ移すという実際の開発課題から生まれました。現在も作者自身のプロジェクトで使用しています。

- **STM32 HAL / LL 非依存**: GPDMA レジスタを直接操作する設計（チャネル初期化・有効化やペリフェラル制御は利用側の責務）。
- **`consteval` による構築時検証**: トポロジー構築・配線・確定 API はコンパイル時専用で、実行時 `__builtin_trap()` パスは存在しません。
- **動的初期化子ゼロ**: `constinit` と ELF リロケーションにより、`_GLOBAL__sub_I_*` を生成せず ROM ロードイメージを完成できます。
- **自己書き換え Descriptor Dispatcher 対応**: 固定スロット配列（Mode A）および可変サイズパックチェーン（Mode B）により、CPU 介在なしの転送切替・動的ディスパッチに対応します。
- **実機動作確認済み MCU**: **STM32U575**（Cortex-M33）、**STM32H7S3**（Cortex-M7）。
- **開発体制**: 作者の設計・実機検証のもと、C++20 実装の多くを AI との協働で構築しています（詳細は [開発体制・AI の利用について](#開発体制ai-の利用について)）。

## このライブラリが解決すること

手作業で間違いやすい `CLLR` 生成、ROOT 内オフセット計算、アラインメント管理、リンク構造・設定整合性の確認をコンパイル時へ移しつつ、GPDMA レジスタを直接制御する柔軟性を保ちます。

## 目次

- [設計方針](#設計方針)
- [本ライブラリの責務範囲](#本ライブラリの責務範囲)
- [必要条件](#必要条件)
- [導入方法（CMake）](#導入方法cmake)
- [ヘッダ構成](#ヘッダ構成)
- [基本モデルと推奨アドレス記述](#基本モデルと推奨アドレス記述)
- [使い方クイックスタート](#使い方クイックスタート)
- [API 早見表](#api-早見表)
- [Descriptor Dispatcher（Mode A / Mode B）](#descriptor-dispatchermode-a--mode-b)
- [配置ルール（64 KiB 境界・Flash vs SRAM・Cortex-M7 キャッシュ）](#配置ルール64-kib-境界flash-vs-sramcortex-m7-キャッシュ)
- [サンプル (`examples/`)](#サンプル-examples)
- [実行時の生成コード・ELF 抜粋](#実行時の生成コードelf-抜粋)
- [`v1.1.0` → `v2.0.0` 移行ガイド](#v110--v200-移行ガイド)
- [検証状況](#検証状況)
- [開発体制・AI の利用について](#開発体制ai-の利用について)
- [ライセンス範囲](#ライセンス範囲)

---

## 設計方針

本ライブラリは、以下の設計方針に基づいて実装されています。

- **構築・検証のコンパイル時完結**: LLI の構造・配線・オフセット・設定整合性を C++20 の型システムと `consteval` で検証し、実行時のトポロジー構築やフォールバック経路を持たない。
- **静的初期化と ELF リロケーション**: `constinit` とポインタメンバによりアドレス解決をリンカへ委ね、起動時コンストラクタ（`_GLOBAL__sub_I_*`）を生成しない。
- **最小限の実行時処理**: 静的シーケンスの起動に必要な実行時処理は開始ノードの `load()` と DMA 有効化のみとする（実行時の動的切替が必要な場合のみ、`connect_selector()` や `set_next()` 等の軽量な書き換え API を提供する）。

※ Flash 上の完成済み `.SRAM2` ロードイメージをスタートアップ時に SRAM へコピーする処理は、通常の `.data` セクション初期化と同じ「完成済みバイナリイメージの配置」であり、ノードグラフの実行時構築とは区別して扱います。

---

## 本ライブラリの責務範囲

本ライブラリは **LLI の静的構築・検証・ロード** に責務を限定しています。DMA チャネルやペリフェラルのライフサイクル制御はアプリケーション側の責務です。

| 本ライブラリが担当する範囲 | アプリケーション側の責務（担当しない範囲） |
|---|---|
| LLI / Chain / Group / 確定 ROOT の静的構築 | DMA チャネルの初期化・開始（`CCR.EN`）・停止・リセット、および `CCR.EN == 0` での `load()` 呼び出し保証 |
| `CLLR` 生成と静的オフセット・リンク解決 | 周辺回路（SPI / TIM / GPIO 等）の設定・DMA 要求線（`CTR2.REQSEL`）・データ幅・トリガ条件の選定 |
| `gpdma::check::*` によるリンク構造・設定整合性の静的検証 | `RCC` クロック有効化、`SECCFGR` / `PRIVCFGR` 設定、完了・エラー監視（`IDLEF` / `DTEF` / `ULEF` / `USEF`）と NVIC 設定 |
| `load<Entry>()` による `CLBAR` / `CLLR` のロード | 64 KiB 境界セクション配置（`.ld`）および SRAM 配置 ROOT の ROM → SRAM 初期コピー（`Reset_Handler`） |
| Descriptor Dispatcher の構築および事前定義済みリンク切替（`connect_selector` / `set_next` / `set_end`） | 転送バッファの寿命管理、DMA 到達可能領域の確保（Cortex-M7 の DTCM/ITCM 非対応等）、D-Cache 整合 |
| — | 2D ノード使用時（`check::uses_2d() == true`）の 2D 対応 GPDMA チャネル選択 |
| — | 実行時 `LLIn+1`（`UB1 = 1`）の `CBR1.BNDT > 0` 保証（RM0456 `USEF` 回避） |

> **構築時 `BNDT == 0` の扱いと実行時制約**: `check::settings()` は、実行時書き換え用のプレースホルダ（`make_dispatch_pair()` の初期 Executor 等）を許すため構築時の `CBR1.BNDT == 0` を許容します。一方、実行時にリンクドリストからロードされる LLI（`LLIn+1`, `UB1 = 1`）は必ず **`CBR1.BNDT > 0`** とすること（RM0456 仕様により、`UB1 = 1` かつ `BNDT == 0` の LLI ロードは `USEF` となります。`BNDT == 0` の null 転送は `CCR.EN` 直前の LLI0 のみ許可されます）。

---

## 必要条件

- C++20 対応コンパイラ（`concepts`, `consteval`, `constinit`）
- 32-bit アドレス空間（`sizeof(void*) == 4`、STM32 Cortex-M 前提）
- CMake 3.22 以降（CMake ターゲット利用時）
- STM32 HAL / LL 非依存のベアメタル構成
- 1 つの確定 ROOT サイズは **64 KiB 以下**（`CLBAR` ウィンドウ制約）
- 検証済みコンパイラ: `arm-none-eabi-g++` / GCC / Clang（`IAR` / `MSVC` 等は未検証）

---

## 導入方法（CMake）

本ライブラリはヘッダオンリー `INTERFACE` ターゲット `stm32_gpdma_lli::stm32_gpdma_lli` を提供します。

### `FetchContent` を使用する場合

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

### `add_subdirectory` を使用する場合

```cmake
add_subdirectory(external/stm32-gpdma-lli)

target_link_libraries(your_firmware PRIVATE
    stm32_gpdma_lli::stm32_gpdma_lli
)
```

※ サブディレクトリや `FetchContent` から利用する場合は `STM32_GPDMA_LLI_BUILD_TESTS` が自動的に `OFF` になり、テストターゲットは登録されません。

### テストの実行

```bash
# ARM GCC クロスビルド例
cmake -S . -B build-arm -G Ninja \
  -DCMAKE_SYSTEM_NAME=Generic \
  -DCMAKE_CXX_COMPILER=arm-none-eabi-g++ \
  -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY \
  -DSTM32_GPDMA_LLI_BUILD_TESTS=ON \
  -DSTM32_GPDMA_LLI_TEST_EXTRA_CXX_FLAGS="-mcpu=cortex-m33 -mfpu=fpv5-sp-d16 -mfloat-abi=hard"
ctest --test-dir build-arm --output-on-failure
```

ホスト 32-bit 環境では `-DSTM32_GPDMA_LLI_TEST_EXTRA_CXX_FLAGS="-m32"` を指定して CTest を実行できます。

---

## ヘッダ構成

すべての公開型・コンセプト・関数は `namespace gpdma` に配置され、静的検査フリー関数群は `namespace gpdma::check` に集約されています。内部実装ヘルパーは `namespace gpdma::detail` に隔離されており、直接インクルードしないでください。

- **アンブレラヘッダ**: `include/gpdma_lli.hpp`
- **公開モジュール (`include/gpdma/`)**:
  - `lli_t.hpp` / `registers.hpp` / `chain.hpp` / `types.hpp` / `group.hpp` / `check.hpp` / `step.hpp` / `dispatch.hpp` / `loader.hpp`
- **内部実装 (`include/gpdma/detail/`、直接 include 禁止)**:
  - `diagnostics.hpp` / `layout_traits.hpp` / `step_nodes.hpp` / `group_meta.hpp` / `group_wiring.hpp` / `check_impl.hpp` / `dispatch_meta.hpp` / `dispatch_impl.hpp`

---

## 基本モデルと推奨アドレス記述

```text
Group (group: 部品・未確定ROOT / finalized_group: 確定ROOT)
└─ List  [タグ: GroupTag, ListTag]
   └─ Node  (Chain: GPDMA LLIレジスタ像の並び)
```

| 要素 | 意味 | 実行時に ROOT へ格納されるもの |
|---|---|---|
| Node | 1 個の GPDMA LLI レジスタ像 | Node 本体 |
| Chain | `make_chain()` で作る物理 Node チェーン | Node の並びのみ |
| List | `GroupTag` と `ListTag` を付けた Chain | Chain のみ |
| Group / ROOT | 平坦化された LLI イメージ（`group` / `finalized_group`） | Chain の並びのみ |

### `LLI_*` / `DESC_*` 構造体の命名規則

各構造体のサフィックスは、含まれる GPDMA レジスタの組み合わせを表します。

- `1` = `CTR1`, `2` = `CTR2`, `B` = `CBR1`, `S` = `CSAR`, `D` = `CDAR`, `3` = `CTR3`, `B2` = `CBR2`
- `LLI_*`: 末尾に `CLLR` を含む通常のハードウェア LLI 構造体（例: `LLI_12BSD_t`, `LLI_12BSD_3B2_t`）
- `DESC_*`: `CLLR` を含まない Descriptor Dispatcher 更新用ペイロード（例: `DESC_12BS_t`）

### アドレス記述の推奨イディオム

`CSAR` / `CDAR` を持つ全 `LLI_*` / `DESC_*` 構造体は、以下の無名 `union` を備えています。

- `CSAR`: `uint32_t CSAR;` / `const volatile void* CSAR_pointer;`
- `CDAR`: `uint32_t CDAR;` / `volatile void* CDAR_pointer;`

そのため、用途に応じて以下を使い分けることを推奨します。

```cpp
constexpr gpdma::LLI_12BSD_t node = {
    .CTR1 = 0x0002'4002UL,
    .CTR2 = 0x0000'0200UL,
    .CBR1 = 4UL,
    // 1. 静的変数 / RAM バッファ / volatile 変数へのアドレスはポインタメンバを使用
    .CSAR_pointer = &source_value,
    // 2. constexpr 固定のペリフェラルレジスタアドレスは整数メンバ + offsetof を使用
    .CDAR = GPIOC_BASE + offsetof(GPIO_TypeDef, BSRR)
};
```

> `CSAR_pointer` / `CDAR_pointer` は `volatile` 修飾を許容するため、`volatile` なバッファやオブジェクトのアドレスもキャストなしで代入できます。一方、`GPIOC->BSRR` のような `reinterpret_cast` を含む CMSIS マクロ式は `constexpr` 初期化できないため、ペリフェラルレジスタには `PERIPH_BASE + offsetof(...)` を推奨します。

---

## 使い方クイックスタート

以下は、ワンショットの初期化シーケンス（`Init`: ノード `0 → 1`）から自動接続でループ本体（`Loop`: ノード `2 → 3`）へ遷移し、`jump` によって `2 → 3 → 2 → ...` を繰り返す最小構成です。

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
        make_gpio_write(GPIO_LOW_C,  GPIOC_BSRR)  // 1: PC6 Low（次リスト Loop へ自動接続）
    )
);
constexpr auto loopList = gpdma::make_list<AppGroup, Loop>(
    gpdma::make_chain(
        make_gpio_write(GPIO_HIGH_D, GPIOD_BSRR), // 2: PD11 High
        make_gpio_write(GPIO_LOW_D,  GPIOD_BSRR)  // 3: PD11 Low
    )
);

[[gnu::section(".lli_data_0")]] // 64 KiB アラインセクションへ配置（後述「配置ルール」参照）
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

// 実行時（GPDMA 停止中、null LLI0 準備後にロードして開始）
GPDMA1_Channel0->CCR |= DMA_CCR_RESET;
while ((GPDMA1_Channel0->CCR & DMA_CCR_RESET) != 0U) {}
GPDMA1_Channel0->CBR1 = 0U;
gpdma::load<Entry>(*GPDMA1_Channel0, ROOT);
GPDMA1_Channel0->CCR |= DMA_CCR_EN;
```

![Logic analyzer waveform](docs/logic_analyzer.png)

> 実機波形例（STM32U575）：初期化シーケンス（`0 → 1 → 2`）からループ本体（`2 → 3 → 2 → ...`）へ CPU 介在なしで遷移しています。

### 静的検査 API（`namespace gpdma::check`）

すべての公開静的検査は `namespace gpdma::check` に一本化されています（`descriptor_dispatch_layout` の旧検証メンバ関数は公開 API から削除されました）。

- 通常チェーン推奨セット: `gpdma::check::group<Entry>(root)`
- Dispatcher 推奨セット: `gpdma::check::dispatcher<Entry, DispatchLayout>(image, execution_root, steps)`
- 個別検査: `check::links`, `check::settings`, `check::entry_init`, `check::selector_preserved`, `check::no_empty_loops`, `check::acyclic`, `check::uses_2d`, `check::nodes_reachable`, `check::steps_reachable`, `check::all_reachable`

> 複数の独立した `GroupTag` エントリポイントを 1 つの確定 ROOT に同居させる場合（例: `examples/mode_b_and_2d_selftest/user_main.cpp`）は、`check::dispatcher` が ROOT 全体の到達性（`all_reachable`）を含むため、個別 `check::*` を組み合わせて検査してください。

### 実行時操作ポリシー

| 操作の種類 | サポート方針 | 手段 |
|---|---|---|
| トポロジー新規構築（ノード追加・削除・型変更） | **非対応**（`consteval` 専用） | `make_group()` / `finalize_group()` |
| データ・制御レジスタ書き換え | **公式サポート** | GPDMA 停止中または安全区間に SRAM 上の `CSAR`/`CDAR`/`CBR1.BNDT`/`CTR2` 等を更新 |
| 事前定義済みリンク変更 | **公式サポート** | `connect_selector()`、`start_cllr<Pos>(root)`、`set_next()` / `set_end()` |

---

## API 早見表

| カテゴリ | API | 役割 |
|---|---|---|
| **構築・配線（`consteval`）** | `make_chain(n0, n1, ...)` | 物理 Node 列（Chain）を作成 |
| | `make_list<G, L>(chain)` | `GroupTag` / `ListTag` 付きの List を作成 |
| | `make_group(items...)` | List・サブ Group・配線宣言から未確定 `group` を構築 |
| | `instantiate<InstanceTag>(group)` | 既存 `group` を `instanced_tag<InstanceTag, OrigG>` でラップして再利用・複製 |
| | `jump<From, To>{}` | 宣言的リンク接続（`From` → `To`） |
| | `end_list(list)` / `end_node<Pos>{}` | 終端（`CLLR = 0`）を指定（`end_list` は List を包む `consteval` 関数） |
| | `finalize_group(group)` | ROOT を確定（`finalized_group` 化、`load()` 可能） |
| **名前付き位置** | `list_entry<G, L>` / `list_tail<G, L>` / `node_at<G, L, N>` | List の先頭・末尾・任意位置 `N` を指定 |
| **Descriptor Dispatcher** | `make_dispatch_pair<ExecutorLLI>(selector)` / `make_dispatch_pair(selector, initial_exec)` | 隣接する Selector + Executor ペアを構築 |
| | `descriptor_dispatch_layout<Sel, Exe, Root>` | Dispatcher レイアウト型を定義 |
| | `plan_fixed_steps(...)` / `plan_fixed_step_ring(...)` → `.bind(steps, exec_root)`（および `make_steps` / `make_step_ring` / `make_step`） | Mode A（固定スロット配列・12B ヘッダ）構築 |
| | `plan_steps(...)` / `plan_step_ring(...)` → `.bind(steps, exec_root)` | Mode B（可変サイズパックチェーン・16B ヘッダ）構築 |
| | `set_next<From, To>(steps, exec_root)` / `set_next(steps, from, to, exec_root)` / `set_end<Idx>(steps)` / `set_end(steps, idx)` | Mode A / Mode B 両対応の実行時リンク書き換え |
| | `initialize_selector(root, exec_root, steps, start_at<I>{})` | 起動前の Selector 初期化 |
| | `connect_selector(exec_root, steps, idx, policy)` | 実行時インデックス切替（`auto_dispatch{}` / `literal_dispatch{}` / `table_dispatch{}`） |
| **静的検査（`gpdma::check`）** | `check::group<Entry>(root)` / `check::dispatcher<Entry, Layout>(...)` | 推奨複合チェック |
| | `check::links`, `check::settings`, `check::entry_init`, `check::selector_preserved`, `check::no_empty_loops`, `check::acyclic`, `check::uses_2d`, `check::nodes_reachable`, `check::steps_reachable`, `check::all_reachable` | 個別静的チェック |
| **実行時ロード・補助** | `load<Entry>(ch, root)` | 停止中チャネルへ `CLBAR` / `CLLR` をロード |
| | `start_cllr<Pos>(root)` | 指定位置へのジャンプ用 `CLLR` 値をコンパイル時算出 |

---

## Descriptor Dispatcher（Mode A / Mode B）

自己書き換えによって単一チャネル上で複数転送パターンを高速に切り替えるための仕組みです。

- **Mode A（固定スロット配列 / 12B ヘッダ）**: `descriptor_step<ExecutorImage>` / `fixed_descriptor_step_chain` を用い、`CSAR` / `CDAR` / `CLLR` を更新します。全 127 種 `DESC_*` / 全 128 種 `LLI_*` をサポートします。
- **Mode B（可変サイズパックチェーン / 16B ヘッダ）**: `descriptor_step_chain` を用い、`CBR1` / `CSAR` / `CDAR` / `CLLR` を更新し、異なる型の `DESC_*` / `LLI_*` を隙間なく連結できます。
- **実行時 `connect_selector()` ポリシー**: `auto_dispatch{}`（デフォルト：`N <= 6` で `literal_dispatch`、`N > 6` で `table_dispatch`）、`literal_dispatch{}`（`.rodata` 0B 即値展開）、`table_dispatch{}`（`N × 8B` テーブル＋分岐なし O(1)）を選択できます。

### Mode A 最小例（固定スロット配列）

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

// 固定長ステップをリング状に構築（2 段階: plan_fixed_step_ring -> bind）
constexpr auto PLAN_A = layout_t::plan_fixed_step_ring(
    DESC_12BSD_t{ .CTR1 = kCtr1, .CTR2 = kCtr2, .CBR1 = kLen, .CSAR_pointer = src0, .CDAR = kDst },
    DESC_12BSD_t{ .CTR1 = kCtr1, .CTR2 = kCtr2, .CBR1 = kLen, .CSAR_pointer = src1, .CDAR = kDst }
);
constexpr decltype(PLAN_A)::type STEPS_A = PLAN_A.bind(STEPS_A, EXEC_ROOT);

// SRAM2 初期イメージ構築時（または実行時）
layout_t::initialize_selector(img, EXEC_ROOT, STEPS_A, start_at<0>{});
layout_t::connect_selector(EXEC_ROOT, STEPS_A, idx); // auto_dispatch{}
```

### Mode B 最小例（可変サイズパックチェーン）

```cpp
// 異なる型の LLI_* / DESC_* を隙間なく連結（2 段階: plan_steps -> bind）
constexpr auto PLAN_B = layout_t::plan_steps(
    LLI_12BSD_t{ .CTR1 = kCtr1, .CTR2 = kCtr2, .CBR1 = 8, .CSAR_pointer = src0, .CDAR_pointer = dst0, .CLLR = start_cllr<Sel>(ROOT) },
    LLI_BSD_t  { .CBR1 = 12, .CSAR_pointer = src1, .CDAR_pointer = dst1, .CLLR = 0U }
);
using root_t = std::remove_cv_t<decltype(ROOT)>;
extern root_t EXEC_ROOT;
constexpr decltype(PLAN_B)::type STEPS_B = PLAN_B.bind(STEPS_B, EXEC_ROOT);

// 実行時の開始ステップ切替（STEPS_B が Flash .rodata のままでも動作）
layout_t::connect_selector(EXEC_ROOT, STEPS_B, idx, table_dispatch{});
// Mode A / Mode B ともに RAM 配置時は以下で個別ステップのリンク変更が可能:
//   layout_t::set_next(steps, from_idx, to_idx, EXEC_ROOT);
//   layout_t::set_end(steps, idx);
```

実装例は [examples/spi_descriptor_dispatch/user_main.cpp](examples/spi_descriptor_dispatch/user_main.cpp)（Mode A）および [examples/mode_b_and_2d_selftest/user_main.cpp](examples/mode_b_and_2d_selftest/user_main.cpp)（Mode B＋実行時 `connect_selector`＋2D）を参照してください。なお、過去の開発スナップショットは `v2.0.0-rc.1` タグに残してあります。

---

## 配置ルール（64 KiB 境界・Flash vs SRAM・Cortex-M7 キャッシュ）

- **1 つの 64 KiB セクションにつき 1 確定 ROOT**: 先頭アドレスの下位 16 bit が `0x0000` である必要があります。複数の独立シーケンスを同居させたい場合は、異なる `GroupTag` で 1 つの確定 ROOT にまとめ、`gpdma::load<Entry>()` で切り替えてください。
- **Flash 直置き vs SRAM 配置**: 実行時書き換えや Descriptor Dispatcher を使わない純粋な静的 ROOT であれば、64 KiB アラインした Flash セクション（例: `examples/tim_gpio_toggle/user_main.cpp` の `.lli_data_0`）に `constexpr` で直置きできます。Dispatcher や実行時パッチを行う ROOT は `.SRAM2` 等の SRAM セクションに `constinit` 配置し、`Reset_Handler` で ROM からコピーしてください。
- **Cortex-M7（STM32H7S3 等）での注意**: D-Cache 有効時は、書き換える LLI 領域や DMA バッファを MPU で Non-Cacheable にするか、起動前に `SCB_CleanDCache_by_Addr()` でキャッシュ整合をとってください。DTCM / ITCM は GPDMA からアクセスできません。

SRAM2 実行イメージ配置用のリンカスクリプト例:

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

`Reset_Handler` 側で `SystemInit()` 直後・`.data`/`.bss` 初期化前に `_sram2_load` から `_sram2_start`〜`_sram2_end` へコピーしてください。

---

## サンプル (`examples/`)

- [examples/constexpr_example.cpp](examples/constexpr_example.cpp): 最小のコンパイル時検証サンプル（CI で GCC / Clang / `arm-none-eabi-g++` 構文検査済み）
- [examples/tim_gpio_toggle/user_main.cpp](examples/tim_gpio_toggle/user_main.cpp): STM32U575 `LPTIM2` + `GPIOA` ループ DMA サンプル
- [examples/spi_descriptor_dispatch/user_main.cpp](examples/spi_descriptor_dispatch/user_main.cpp): STM32U575 Mode A Descriptor Dispatch（GPIOD 2 回トグル → SPI 送信ループ）サンプル
- [examples/mode_b_and_2d_selftest/user_main.cpp](examples/mode_b_and_2d_selftest/user_main.cpp): STM32U575 Mode B（7 ステップ異種パックチェーン＋動的 `CLLR` 分岐）・実行時 `connect_selector` 全ポリシー・2D 矩形転送のセルフテスト（`GPDMA1_Channel12`）

※ `examples/*/user_main.cpp` は既存の STM32CubeMX / ベアメタルプロジェクト（`user_main.h` および `stm32u575xx.h` を提供）へ組み込むスニペットです。正式パッケージの `examples/` には STMicroelectronics 由来ファイル（`.s` / `.ld`）は同梱していません。

### SPI Descriptor Dispatch 実機波形例（STM32U575）

`examples/spi_descriptor_dispatch/user_main.cpp` 相当の動作波形です（`PD11` のトグル後に、CPU 介在なしで定期的な SPI バースト転送へ遷移します）。

![SPI Descriptor Dispatch overview](docs/spi_descriptor_dispatch_overview.png)

| バースト | 時刻 (s) | 送信バイト列 (10 B, MOSI) | 対応ステップ |
|---|---|---|---|
| #1 | `1.830832` | `10, 11, 12, 13, 14, 15, 16, 17, 18, 19` | Step 0 |
| #2 | `1.831830` | `0, 1, 2, 3, 4, 5, 6, 7, 8, 9` | Step 1 |
| #3 | `1.832829` | `40, 41, 42, 43, 44, 45, 46, 47, 48, 49` | Step 2 |
| #4 | `1.833827` | `12, 13, 14, 15, 16, 17, 18, 19, 20, 21` | Step 3 |
| #5 | `1.834825` | `10, 11, 12, 13, 14, 15, 16, 17, 18, 19` | Step 0（循環） |

元データ: [spi_descriptor_dispatch_capture.csv](docs/spi_descriptor_dispatch_capture.csv)

<details>
<summary>SPI デコード拡大表示（10–19 → 0–9 → 40–49 → 12–21 の循環）</summary>

![SPI Descriptor Dispatch decode](docs/spi_descriptor_dispatch_decode.png)

</details>

---

## 実行時の生成コード・ELF 抜粋

`examples/mode_b_and_2d_selftest`（STM32U575, `arm-none-eabi-g++ -Og`）のビルド結果です。

### 1. `gpdma::load<Entry>()` と起動（`arm-none-eabi-objdump -d`）

オフセット計算や `CLLR` 構築はすべてコンパイル時に畳み込まれ、実行時は `CLBAR` / `CLLR` への書き込み（4 命令）と `CCR.EN` のセットのみになります。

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

; リテラルプール
 8000b74: 20030000      .word  0x20030000       @ EXEC_ROOT (SRAM2 64 KiB 境界)
 8000b78: f8010000      .word  0xf8010000       @ DispatchSelector CLLR
```

### 2. セクション配置と動的初期化子ゼロ（`readelf -S` / `nm`）

```text
# arm-none-eabi-readelf -S
  [Nr] Name      Type      Addr     Off    Size   ES Flg Lk Inf Al
  [ 3] .rodata   PROGBITS  08001280 002280 0004a8 00   A  0   0  4
  [14] .SRAM2    PROGBITS  20030000 003000 000070 00  WA  0   0  4

# arm-none-eabi-nm -C -S
20030000 0000006c D selftest_lli::EXEC_ROOT     (108 B, .SRAM2 静的配置)
0800155c 000000f8 r selftest_lli::MODE_B_STEPS  (248 B, .rodata 静的配置)

# _GLOBAL__sub_I_* (動的初期化子): 0 件
```

---

## `v1.1.0` → `v2.0.0` 移行ガイド

| `v1.1.0` | `v2.0.0` | 備考 |
|---|---|---|
| グローバル名前空間 | `namespace gpdma` / `gpdma::check` | 内部実装は `gpdma::detail` へ隔離 |
| `include/gpdma_lli_t.hpp` | `include/gpdma/lli_t.hpp` | アンブレラ `#include "gpdma_lli.hpp"` は維持 |
| `make_lli(...)` | `make_chain(...)` | `lli` は単体ハードウェア LLI 型・ヘルパーのみに限定 |
| `make_lli_group(...)` | `make_list(...)` + `make_group(...)` + `finalize_group(...)` | `consteval` 化、finalize 前後を型で分離 |
| `patch_jump<From, To>(root)` | `jump<From, To>{}`（`make_group` 引数） | 宣言的配線へ一本化、`__builtin_trap()` 廃止 |
| `validate_root(root)` | `gpdma::check::group<Entry>(root)` | 静的検査を `namespace gpdma::check` へ集約 |
| `load_lli<Pos>(ch, root)` | `gpdma::load<Pos>(ch, root)` | `finalized_group` のみ受け付け |
| `CSAR` / `CDAR`（`uint32_t` のみ） | `CSAR_pointer` / `CDAR_pointer` 追加 | `const volatile void*` / `volatile void*` |

`v2.0.0-rc.1` からの主な変更点:
- `descriptor_dispatch_layout` の旧 `public` 検証メンバ（`validate` / `is_acyclic` 等）を削除し、`gpdma::check::*` に一本化。
- `CSAR_pointer` / `CDAR_pointer` を `const volatile void*` / `volatile void*` に変更。
- CMake ターゲット名を `stm32_gpdma_lli::stm32_gpdma_lli` に統一。

---

## 検証状況

### 実機確認済み
- **STM32U575**（Cortex-M33）:
  - Mode A Descriptor Dispatch ループ（GPIOD 2 回トグル後の SPI 送信連続動作、電源断からのコールドブート）
  - Mode B（`descriptor_step_chain` 16B ヘッダ可変サイズ 7 ステップ異種パックチェーン・動的 `CLLR` 分岐）、実行時 `connect_selector(..., idx, policy)`（`auto_dispatch` / `literal_dispatch` / `table_dispatch` / OOB）、2D 矩形転送（`LLI_12BSD_3B2_t`, `GPDMA1_Channel12`）のセルフテスト（14/14 ALL PASS）
  - `LPTIM2` + `GPIOA` ループ DMA
- **STM32H7S3**（Cortex-M7）:
  - 実アプリケーション（ディスプレイ向け SPI GPDMA 転送）

### 自動テスト（CTest）
- コンパイル・負の診断テスト 35 件（`-std=c++20 -Wall -Wextra -Wno-missing-field-initializers -Wpedantic`）
- 大規模チェーン検証（640 ノード、デフォルトコンパイラ制限下）
- 全 18 ヘッダ単体自己完結検査（`-Wall -Wextra -Wpedantic -Werror`）
- ARM Cortex-M33 実リンク ELF レイアウト・リロケーション・`_GLOBAL__sub_I_*` 不在検証（`-O0`/`-Og`/`-O2`/`-O3`/`-Os`/`-O2 -flto`/`-Os -flto` の 7 構成）
- Clang 19 C++20 pedantic 互換検査
- GitHub Actions CI（`arm-none-eabi` / `host-gcc-m32` / `host-clang-m32` の 3 ジョブ）で全 CTest および `examples/constexpr_example.cpp` 構文検査を自動実行

---

## 開発体制・AI の利用について

本ライブラリの `v2.0.0` は、作者の設計・検証のもと、C++20 テンプレートメタプログラミング実装の多くを AI との協働で構築しています。

- **作者が担当した領域**: コアとなる仕組みの設計（標準レイアウト構造体と `offsetof` による静的オフセット解決・リロケーション完結のアーキテクチャ）、実課題に基づく要件定義、逆アセンブル／ELF 出力の確認、STM32U575 / STM32H7S3 実機およびロジックアナライザによる動作検証、最終的な設計判断。
- **AI を活用した領域**: C++20 テンプレートメタプログラミングの実装、自動テストスイートおよびドキュメントの作成・整理。

---

## ライセンス範囲

本リポジトリ全体（`include/`・`tests/`・`examples/`・`docs/`・`CMakeLists.txt`・`.github/`・ドキュメント）は MIT License（[LICENSE](LICENSE)）の下で提供されています。

※ `v2.0.0-rc.1` 以前の開発スナップショット（実験ディレクトリ等）は `v2.0.0-rc.1` タグに履歴として保持されています。
