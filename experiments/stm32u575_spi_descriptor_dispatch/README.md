# STM32 GPDMA LLI Library (`v2.0.0-rc.1`)

[English](README.en.md) | 日本語

> **ステータス: `v2.0.0-rc.1` 公開スナップショット（Feature Freeze）**
>
> このディレクトリは `v2.0.0-rc.1` の公開スナップショットです。`STM32U5-GPDMA-LLI-Library` のルート `include/` は `v2.0.0` 正式リリースまで `v1.1.0` を維持します。
> 英語版は [README.en.md](README.en.md) を参照してください。

## 目次

- [1. 概要・ステータス](#1-概要ステータス)
- [2. ヘッダ構成](#2-ヘッダ構成)
- [3. 使い方ガイド](#3-使い方ガイド)
  - [3.1 基本モデル](#31-基本モデル)
  - [3.2 Node・Chain・List を作る](#32-nodechainlist-を作る)
  - [3.3 名前付き位置](#33-名前付き位置)
  - [3.4 Group と確定 ROOT](#34-group-と確定-root)
  - [3.5 自動接続・ジャンプ・終端](#35-自動接続ジャンプ終端)
  - [3.6 再利用と合成](#36-再利用と合成)
  - [3.7 Descriptor Dispatcher（Mode A / Mode B）](#37-descriptor-dispatchermode-a--mode-b)
  - [3.8 ROOT のロード・起動・配置ルール](#38-root-のロード起動配置ルール)
- [4. API 早見表](#4-api-早見表)
- [5. 完全な構築例](#5-完全な構築例)
- [6. `v2.0.0-beta.4` からの主な変更点 & 移行ガイド](#6-v200-beta4-からの主な変更点--移行ガイド)
- [7. 検証状況・ハードウェア前提・残作業](#7-検証状況ハードウェア前提残作業)

---

## 1. 概要・ステータス

本ライブラリは、STM32 GPDMA のリンクドリスト（LLI）を **C++20 の `consteval` / `constexpr` と型システムで静的に構築・検証し、ELF リロケーションでアドレス解決まで完結させるベアメタル向けヘッダオンリーライブラリ** です。

手作業で間違いやすい `CLLR` 生成、ROOT 内オフセット計算、アラインメント管理、リンク構造・設定整合性の確認をコンパイル時へ移しつつ、GPDMA レジスタを直接制御する柔軟性を保ちます。

- **STM32 HAL / LL 非依存**: GPDMA レジスタを直接操作する設計（チャネル初期化・有効化やペリフェラル制御は利用側の責務）。
- **`consteval` による構築時検証**: トポロジー構築・配線・確定 API はコンパイル時専用で、実行時 `__builtin_trap()` パスは存在しません。
- **動的初期化子ゼロ**: `constinit` と ELF リロケーションにより、`_GLOBAL__sub_I_*` を生成せず ROM ロードイメージを完成できます。
- **自己書き換え Descriptor Dispatcher 対応**: 固定スロット配列（Mode A）および可変サイズパックチェーン（Mode B）により、CPU 介在なしの転送切替・動的ディスパッチに対応します。
- **実機動作確認済み MCU**: **STM32U575**（Cortex-M33）、**STM32H7S3**（Cortex-M7）。

**必要条件**

- C++20 対応コンパイラ（`concepts`, `consteval`, `constinit`）
- 32-bit アドレス空間（`sizeof(void*) == 4`、STM32 Cortex-M 前提）
- STM32 HAL / LL 非依存のベアメタル構成
- 1 つの確定 ROOT サイズは **64 KiB 以下**（`CLBAR` ウィンドウ制約）

### 開発体制・AI の利用について

本ライブラリの `v2.0.0` は、作者の設計・検証のもと、C++20 テンプレートメタプログラミング実装の多くを AI との協働で構築しています。

- **作者が担当した領域**: コアとなる仕組みの設計（標準レイアウト構造体と `offsetof` による静的オフセット解決・リロケーション完結のアーキテクチャ）、実課題に基づく要件定義、逆アセンブル／ELF 出力の確認（動的初期化子ゼロ・想定外の実行時コード混入がないことの検証）、STM32U575 / STM32H7S3 実機およびロジックアナライザによる動作検証、最終的な設計判断。
- **AI を活用した領域**: C++20 テンプレートメタプログラミング（糖衣構文・平衡二分木チェーン・静的検査群）の実装、自動テストスイートおよびドキュメントの作成・整理。

内部実装の複雑さは、全 47 件の自動テスト・複数最適化レベルでの ARM ELF リンク検証・実機動作確認によって契約（出力バイナリと動作）を担保しています。

---

## 2. ヘッダ構成

すべての公開型・コンセプト・関数は `namespace gpdma` に配置され、静的検査フリー関数群は `namespace gpdma::check` に集約されています。内部実装ヘルパーは `namespace gpdma::detail` に隔離されており、直接インクルードしないでください。

- **アンブレラヘッダ**: `include/gpdma_lli.hpp`
- **公開モジュール (`include/gpdma/`)**:
  - `lli_t.hpp` / `registers.hpp` / `chain.hpp` / `types.hpp` / `group.hpp` / `check.hpp` / `step.hpp` / `dispatch.hpp` / `loader.hpp`
- **内部実装 (`include/gpdma/detail/`、直接 include 禁止)**:
  - `diagnostics.hpp` / `layout_traits.hpp` / `step_nodes.hpp` / `group_meta.hpp` / `group_wiring.hpp` / `check_impl.hpp` / `dispatch_meta.hpp` / `dispatch_impl.hpp`

手軽に利用する場合は `#include "gpdma_lli.hpp"` を使用し、必要に応じて `gpdma::` で修飾するか、シーケンス定義用の名前空間内で `using namespace gpdma;` を使用してください。

---

## 3. 使い方ガイド

### 3.1 基本モデル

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

`GroupTag` と `ListTag` はコンパイル時の型情報です。ROOT イメージへ文字列・ポインタ・タグ用フィールドは追加されません。

### 3.2 Node・Chain・List を作る

Node は `LLI_12BSD_t` などのレジスタ像です。`CSAR` / `CDAR` を持つ全 `LLI_*` / `DESC_*` 構造体は無名 `union` メンバ `CSAR_pointer` / `CDAR_pointer` を備えるため、`reinterpret_cast` なしで `constexpr` / `constinit` 初期化できます。

```cpp
constexpr LLI_12BSD_t GPIO_HIGH_NODE = {
    .CTR1 = 0x0002'4002,
    .CTR2 = 0x0000'0200,
    .CBR1 = 4,
    .CSAR_pointer = &GPIO_HIGH_VALUE,
    .CDAR = GPIOC_BASE + offsetof(GPIO_TypeDef, BSRR)
};
```

> 静的変数／RAM バッファのアドレスには `CSAR_pointer` / `CDAR_pointer` を、ペリフェラルレジスタのような `volatile` 固定アドレスには整数メンバ `CSAR` / `CDAR` を使い分けてください（`CDAR_pointer` は非 `volatile` の `void*`）。

`make_chain()` で物理 Node チェーンを作り、`make_list()` でタグを付けます。

```cpp
struct MainGroup;
struct GpioPulse;

constexpr auto gpioChain = make_chain(
    GPIO_HIGH_NODE, // Node 0
    GPIO_LOW_NODE   // Node 1
);

constexpr auto gpioList = make_list<MainGroup, GpioPulse>(gpioChain);
```

使用できる `make_list()` 形式は次の 3 つです。

```cpp
make_list<GroupTag, ListTag>(chain); // Group/List タグを明示
make_list<ListTag>(chain);           // default_group_tag を使用
make_list(chain);                    // 匿名 List（直列用途のみ）
```

匿名形式は、宣言順どおりに実行し、名前付き entry・ジャンプ先・dispatcher 位置・Group タグ境界を必要としない場合のみ使用してください。

### 3.3 名前付き位置

物理 List 番号ではなく論理位置で指定します。

```cpp
using PulseHigh  = node_at<MainGroup, GpioPulse, 0>;
using PulseLow   = node_at<MainGroup, GpioPulse, 1>;
using PulseEntry = list_entry<MainGroup, GpioPulse>;
using PulseTail  = list_tail<MainGroup, GpioPulse>;
```

- Node 番号は指定した List 内の 0 始まり番号です。
- 公開 entry / exit には `list_entry` と `list_tail` を優先すると、List の先頭や末尾へ Node を追加しても位置名を変更せずに済みます。
- 同一 ROOT 内で `GroupTag + ListTag` の組み合わせは一意である必要があります（匿名 List は名前付き検索の対象外）。

### 3.4 Group と確定 ROOT

部品となるサブ Group も全体の ROOT も `make_group()` で構築し、最後に `finalize_group()` で確定します。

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

- トポロジー構築・確定 API（`make_chain()`, `make_list()`, `end_list()`, `make_group()`, `instantiate()`, `finalize_group()`, `make_dispatch_pair()`）はすべて **`consteval` 専用** であり、実行時 `__builtin_trap()` パスは存在しません。
- `make_group()` は List と未 finalize サブ Group を平坦化し、ROOT 相対 `CLLR` を再計算し、同一 `GroupTag` の隣接 List を自動接続し、内側→外側の順に配線ルール（`jump` / `end_node`）を適用します。
- 1 回の `make_group()` 呼び出し内で同じ出発ノードへ競合する配線ルールを指定すると `static_assert` で拒否されます（外側から内側サブ Group のルールを上書きする合成は引き続き可能です）。
- `finalize_group()` は実行時サイズを変えずに配線ルール型を外し、`descriptor_dispatch_layout` や `load()` へ渡せる `finalized_group` を返します（finalize 後の `make_group()` / `instantiate()` はコンパイル時に拒否されます）。

### 3.5 自動接続・ジャンプ・終端

同一 `GroupTag` を持つ隣接 List は、前の List を `end_list()` で包まない限り自動接続されます。

```cpp
constexpr auto group = make_group(
    end_list(make_list<MainGroup, Setup>(setupChain)),
    make_list<MainGroup, Transfer>(transferChain)
);
```

異なる `GroupTag` の境界は既定で終端されます。ループや Group 間遷移は `jump<From, To>{}`、特定 Node の明示終端は `end_node<Position>{}` で宣言します。

```cpp
constexpr auto group = make_group(
    make_list<MainGroup, Transfer>(transferChain),
    end_node<node_at<MainGroup, Transfer, 1>>{}
);
```

### 3.6 再利用と合成

同じ未 finalize Group テンプレートを 1 つの ROOT 内で複数回使う場合は、`instantiate<InstanceTag>()` で異なるインスタンスタグを付けます。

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

- `instantiate<InstanceTag>()` は各 List と内部 `jump` / `end_node` ルールの `GroupTag` を `instanced_tag<InstanceTag, GroupTag>` へ変換した新しい `group` を返します。
- 未 finalize の Group 同士の結合もそのまま `make_group(subGroup, otherGroup, jump<...>{})` で行います。

### 3.7 Descriptor Dispatcher（Mode A / Mode B）

Dispatcher は `selector → executor → 後続 List` の 2 段構成で動作します。

- **Selector 型**: 1D の `LLI_12BSD_t` / `LLI_1BSD_t` / `LLI_2BSD_t` / `LLI_BSD_t` の 4 種に対応。`selector.CBR1` / `selector.CLLR` は自動導出され、ハードウェア必須ビット（`SINC=1`, `DINC=1`, Word 幅, `PAM==0`, `PFREQ==0`, `TRIGPOL!=0b11`）のみを検証するため、`SWREQ=0` のハードウェアトリガ起動 Selector も利用可能です。
- **Executor 型**: `DESC__t` を除く全 127 種の `DESC_*` および全 128 種の `LLI_*`（`CLLR` による動的分岐を含む）に対応。
- **ペア構築ヘルパー**: `make_dispatch_pair<ExecutorLLI>(selector)` または 2 引数 `make_dispatch_pair(selector, initial_executor)` で隣接 Selector + Executor ペアを簡潔に構築できます。
- **Mode A（12B ヘッダ・固定スロット配列）**: `descriptor_step<ExecutorImage>`（`CSAR`/`CDAR`/`CLLR` ヘッダ）を C 配列 / `std::array` / `fixed_descriptor_step_chain` で使用（`make_step()`, `make_step_ring()`, `make_steps()`, `plan_fixed_step_ring()`, `plan_fixed_steps()`, `DESC_*` 先頭プレフィックス短縮対応）。
- **Mode B（16B ヘッダ・可変サイズパックチェーン）**: `variable_descriptor_step<ExecutorImage>` / `descriptor_step_chain<StepImages...>`（`CBR1`/`CSAR`/`CDAR`/`CLLR` ヘッダ）で異種ステップを隙間なく連結（`plan_step_ring()`, `plan_steps()`, `make_step_ring()`, `make_steps()`, 実行時 `set_next<From, To>()` / `set_end<Idx>()`）。
- **Selector 直後の制約**: 実効 `BNDT > 0` の Executor は `CSAR` と `CDAR` の両方（`*SD*` 型）を更新する必要があります。0 バイト動的分岐やプリロード用途で `CSAR` / `CDAR` を更新しない場合は `CBR1 = 0`（例: `LLI_B_t{ .CBR1 = 0, .CLLR = target }`）を明示してください。

3 引数版 `descriptor_dispatch_layout` を確定済み ROOT 型から生成します。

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

実行時に selector を接続・切り替える場合は `connect_selector()` を使用します。

- **コンパイル時固定ステップ (`start_at<N>{}`)**: 定数ストアのみを生成（`.rodata` テーブル 0 B・分岐なし）。
- **実行時インデックス (`start_index`)**: `connect_selector(root, steps, start_index, policy = auto_dispatch{})` または `connect_selector<Policy>(root, steps, start_index)` を使用し、範囲外時は `false` を返します。
  - `auto_dispatch{}`（既定）: Mode B では `N <= 6`（`auto_dispatch::literal_threshold`）で `literal_dispatch{}`、`N > 6` で `table_dispatch{}` を自動選択。
  - `literal_dispatch{}`: fold 展開による即値ストア（`.rodata` テーブル 0 B）。
  - `table_dispatch{}`: Mode B でコンパクトな `N × 8 B` オフセットテーブル（64 KiB 以下は `uint16_t`、超過時は `std::size_t` フォールバック）＋分岐なし $O(1)$ ルックアップ。Mode A は常に配列への直接 $O(1)$ 参照を行い、全ポリシータグを受け付けます。

### 3.8 ROOT のロード・起動・配置ルール

`load()` は `CLBAR` と `CLLR` のみを書き込みます。チャネルの停止・RESET・有効化は呼び出し側の責務です。

```cpp
channel.CCR |= 0x0000'0002u; // RESET
channel.CBR1 = 0;             // null LLI0（CCR.RESET は CBR1/CSAR/CDAR をクリアしない）

load<Entry>(channel, EXECUTION_ROOT);

channel.CCR |= 0x0000'0001u; // EN
```

> **配置ルール（1 つの 64 KiB セクションにつき 1 確定 ROOT）:**
> 確定 ROOT 内の全 `CLLR` は ROOT 先頭を `0` としたオフセットで計算され、GPDMA の `CLBAR` は上位 16 bit（64 KiB 境界）のみを保持します。64 KiB アラインされた 1 つのセクションに配置できる確定 ROOT は **1 つだけ**（先頭アドレスの下位 16 bit が `0x0000`）です。同じ 64 KiB 領域に複数の独立シーケンスを同居させる場合は、1 つの確定 ROOT 内に別々の `GroupTag` でまとめ、`load<開始位置>()` で切り替えてください。

> **Flash 直置き vs SRAM 配置:**
> Descriptor Dispatcher や実行時書き換えを使わない純粋な静的 ROOT であれば、SRAM へコピーせず **Flash（`.rodata`）上の 64 KiB アラインセクションに `constexpr` のまま配置** できます。

#### リンカスクリプト（`.ld`）とスタートアップ設定例

書き換え可能 ROOT（`constinit`）を SRAM 上で実行する場合、ROM ロードイメージから起動時に SRAM へコピーするセクションをリンカスクリプトとスタートアップへ定義します（[example/STM32U575xx_FLASH.ld](example/STM32U575xx_FLASH.ld) / [example/startup_stm32u575xx.s](example/startup_stm32u575xx.s) より抜粋）。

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

スタートアップ（`Reset_Handler`）では、`SystemInit()` 直後・`.data` / `.bss` 初期化前に `__sram2_load__` から `__sram2_start__ .. __sram2_end__` へ 4 バイト単位でコピーします（[example/startup_stm32u575xx.s](example/startup_stm32u575xx.s) の `LoopCopySram2Init` 参照）。

> **Cortex-M7（STM32H7S3 等）利用時の注意:**
> D-Cache を有効化している場合は、ROOT・descriptor step を配置する SRAM 領域を MPU で Non-Cacheable に設定するか、DMA 開始・書き換え前にキャッシュクリーン（`SCB_CleanDCache_by_Addr` 等）を行ってください。

---

## 4. API 早見表

| 目的 | API |
|---|---|
| 1 つの物理 Node チェーンを作る | `make_chain()` |
| チェーンへ Group/List タグを付ける | `make_list()` |
| 同一 GroupTag 内の自動接続を止める | `end_list()` |
| 再利用可能な Group・未確定 ROOT の作成／結合 | `make_group()` |
| 未 finalize の Group を複数回使う | `instantiate()` |
| 構築時にジャンプ配線／終端を宣言する | `jump<From, To>{}`, `end_node<Position>{}` |
| ROOT を実行可能状態へ確定する | `finalize_group()` |
| Selector + Executor ペアを作る | `make_dispatch_pair()` |
| descriptor layout を定義する | `descriptor_dispatch_layout` |
| Mode A / Mode B の step を作る・繋ぐ | `make_step()`, `make_step_ring()`, `make_steps()`, `plan_step_ring()`, `plan_steps()`, `plan_fixed_step_ring()`, `plan_fixed_steps()`, `set_next()`, `set_end()` |
| 初期 descriptor 選択 / 実行時 selector 接続 | `start_at<N>`, `connect_selector()` (`auto_dispatch`, `literal_dispatch`, `table_dispatch`) |
| 推奨複合静的検査 | `check::group()`, `check::dispatcher()` |
| Group の `CLLR` / Dispatcher 結線検査 | `check::links()` |
| 初期化・`USEF`・2D・Selector 保持検査 | `check::entry_init()`, `check::settings()`, `check::uses_2d()`, `check::selector_preserved()` |
| 到達性・非巡回・空回りループ検査 | `check::nodes_reachable()`, `check::steps_reachable()`, `check::all_reachable()`, `check::acyclic()`, `check::no_empty_loops()` |
| 名前付き entry をロードする | `load<Position>()` |

---

## 5. 完全な構築例

同梱サンプル [example/v2_0_0_rc_1_user_main.cpp](example/v2_0_0_rc_1_user_main.cpp) は、STM32U575 上で自己書き換え GPDMA リンクドリストを実行するデモです。CPU がチャネルレジスタを初期化し、名前付きエントリを `load()` して `GPDMA1_Channel0` を有効化した後は、2 回の `GpioDSequence` パルス（`Instance1` → `Instance2`）に続き、CPU によるディスクリプタ選択なしで SPI の descriptor-dispatch ループを繰り返します。

1. Flash `.rodata` 上の descriptor ring から descriptor を 1 件読み込む。
2. selector を次の descriptor へ進める。
3. 選択された SPI 転送内容で executor ノードを書き換える。
4. SPI 転送を実行する。
5. 転送完了後に SPI を無効化する。
6. GPIO 制御信号を更新する。
7. selector へ戻り、次の descriptor を処理する。

実機検証で観測される転送シーケンスは次のとおりです（Descriptor 3 の完了後は Descriptor 0 へ戻ります）。

| Descriptor | Source offset | Length | 観測 MOSI データ |
|---:|---:|---:|---|
| 0 | `DUMMY + 10` | 10 bytes | `10-19` |
| 1 | `DUMMY + 0` | 10 bytes | `0-9` |
| 2 | `DUMMY + 40` | 10 bytes | `40-49` |
| 3 | `DUMMY + 12` | 10 bytes | `12-21` |

構築コード抜粋：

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

## 6. `v2.0.0-beta.4` からの主な変更点 & 移行ガイド

### 6.1 公開 API・型名・トレイト／コンセプト統一と `gpdma::check` 集約（破壊的変更）

- `namespace gpdma` 配下で冗長だった `lli` を抽象レイヤー（`chain` / `list` / `group`）から撤去し、単体ハードウェア LLI 構造体・ヘルパー（`LLI_*_t`, `LLIType`, `valid_lli_layout`, `lli_flags`, `lli_offset`）のみに残すルールへ統一しました。
- 冗長だった旧 `append_lli_group()` ラッパーを廃止し、`make_group()` に一本化しました。
- 静的検査フリー関数をすべて `namespace gpdma::check` に集約し、ヘッダを `gpdma/check.hpp`（内部 `gpdma/detail/check_impl.hpp`）へ整理しました。
- `v2.0.0` 正式リリース前の RC 段階のため、`[[deprecated]]` エイリアスは残さず完全置換しています。

| 旧名 (`v2.0.0-beta.4`) | 新名 (`v2.0.0-rc.1`) | 主なヘッダ |
|---|---|---|
| `make_lli(...)` | `make_chain(...)` | `gpdma/chain.hpp`, `gpdma/dispatch.hpp` |
| `make_lli_group(...)` | `make_group(...)` | `gpdma/group.hpp` |
| `finalize_lli_group(...)` | `finalize_group(...)` | `gpdma/group.hpp` |
| `append_lli_group(...)` | （廃止、`make_group(...)` に一本化） | `gpdma/group.hpp` |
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

**移行イメージ（Before / After）**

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

### 6.2 大規模チェーンにおける `constexpr` 制限問題の解消

- `gpdma::chain<Ts...>` を標準レイアウト・バイト配置不変の **平衡二分木**（`left` / `right`）に変更し、テンプレート／`constexpr` 再帰深さを $O(N) \to O(\log N)$ に削減。
- 従来の $O(N^2)$ リンク検証を撤去し、サマリー配列と二分探索（$O(\log N)$）に統合。
- `fixup_chain` / `collect_chain_node_summaries` / `chain_settings_valid_impl` / `chain_type_uses_2d_impl` を二分再帰化し、二重走査を解消。

### 6.3 実行時インデックス `connect_selector` のディスパッチポリシー追加

- Mode A / Mode B 双方に `RuntimeDispatchPolicy`（`auto_dispatch`, `literal_dispatch`, `table_dispatch`）を追加（詳細は [3.7 節](#37-descriptor-dispatchermode-a--mode-b)）。

### 6.4 Clang 19 C++20 pedantic 互換修正と Mode B 3 引数検証修正

- Mode B の静的記憶域自己バインド（`plan.bind(chain, exec_root)`）における `[basic.life]` 違反を `detail::step_node_ref<Index>()` で解消し、`-std=c++20 -Wall -Wextra -Wpedantic -Werror` 下の警告を修正。
- Mode B `descriptor_step_chain` で `image` と `execution_root` が別オブジェクトとなる場合の 3 引数 `check::dispatcher(image, execution_root, steps)` において、内部グラフ検証（`check::steps_reachable()` / `check::all_reachable()` / `check::acyclic()` / `check::no_empty_loops()` 相当）が `image` の内部 `CDAR` 整合性を検査し、`check::links()` が `&execution_root` バインドを検査するよう Mode A と整合。

---

## 7. 検証状況・ハードウェア前提・残作業

### 検証状況

- **自動テスト**: **47/47 件パス**
  - **コンパイル・負の診断テスト（35/35）**: `-std=c++20 -Wall -Wextra -Wno-missing-field-initializers -Wpedantic` 有効。
  - **大規模チェーン検証（1/1）**: 320 ノード × 2 リスト（計 **640 ノード**）をデフォルトのコンパイラ制限下で静的検証（約 0.5 秒で通過）。
  - **全 18 ヘッダ単体自己完結検査（1/1）**: `-std=c++20 -Wall -Wextra -Wpedantic -Werror`。
  - **ARM Cortex-M33 実リンク ELF 検証（7/7）**: `-O0` / `-Og` / `-O2` / `-O3` / `-Os` / `-O2 -flto` / `-Os -flto` の全 7 構成で `_GLOBAL__sub_I_*` = 0、`.init_array` = 0 B、`RWE` セグメント = 0、Mode A / Mode B 実メモリワード一致を確認。
  - **Clang 19 C++20 pedantic 互換検査（1/1）**・**ホスト 32bit GCC `-m32` pedantic 検査（2/2）**。
- **ファームウェア確認（6 最適化/LTO プリセット）**:
  - `.SRAM2` = **280 B**（`0x000118` @ `0x20030000`、`SPI_GPIO_EXECUTION_ROOT`）
  - `descList` = **128 B**（`0x80`、Flash `.rodata`）
  - `LOAD segment with RWX permissions` 警告 **0 件**、`_GLOBAL__sub_I_*` **0 件**。
- **実機確認**:
  - **STM32U575**（Cortex-M33）: GPIOD 2 回トグル後の SPI descriptor-dispatch ループ連続動作、および電源断からのコールドブート成功を確認済み。
  - **STM32H7S3**（Cortex-M7）: 実アプリケーション（ディスプレイ向け SPI GPDMA 転送）での動作を確認済み。

### ハードウェア・実行時統合の前提と制限

- **SRAM2 実行イメージと起動時コピー**: `SPI_GPIO_EXECUTION_ROOT` は `.SRAM2`（`> SRAM2 AT > ROM`）へ配置し、`Reset_Handler` が `SystemInit()` 直後・`.data`/`.bss` 初期化前に ROM ロードイメージを SRAM2 へコピーします（設定例は [3.8 節](#38-root-のロード起動配置ルール)）。
- **実行時書き換えの安全境界**: トポロジー構築は `consteval` 専用です。実行時は GPDMA 停止中（または安全区間）に SRAM 上の `CSAR`/`CDAR`/`CBR1.BNDT`/`CTR2` 等を書き換えるか、`connect_selector()`、`start_cllr<Pos>(root)`、Mode B の `set_next()` / `set_end()` を使用してください。
- **サンプルの実機構成**: STM32U575（80 MHz、SPI1 HSI16）、GPDMA1 Channel 0、SPI1 単方向送信（`PA5` SCK, `PA7` MOSI）、`PC6` 制御出力、`PD11` GPIOD トグル出力、`LPTIM1` 1 kHz トリガー。
- **デモ固有のペリフェラル挙動**: サンプルの SPI 無効化トリガーには、単方向送信有効化直後の TXC 付近で観測された仕様書未記載の SPI RX DMA 要求を利用しています。これはデモ（[example/v2_0_0_rc_1_user_main.cpp](example/v2_0_0_rc_1_user_main.cpp)）固有のペリフェラル制御であり、**本ライブラリの責務・依存ではありません**（別 MCU・リビジョン・SPI 設定・クロックでは再検証が必要です）。
- **リンカスクリプト**: [example/STM32U575xx_FLASH.ld](example/STM32U575xx_FLASH.ld) の SRAM 領域属性 `(rw)` 指定等により RWX 警告は解消済みです。

#### ライブラリ／`check::*` が保証しない範囲（呼び出し側責務）

- `CSAR` / `CDAR` が指すオブジェクトの **寿命**（スタック変数を指さないこと）と、**DMA から到達可能なメモリ領域** であること（Cortex-M7 の DTCM / ITCM 等の非対応領域に置かないこと）。
- ペリフェラル側の初期化・DMA 要求線（`CTR2.REQSEL`）・データ幅・トリガ条件の妥当性。
- `CCR.EN == 1` のチャネルに対する `load()` 呼び出し禁止（`CLBAR` / `CLLR` がロックされ、`load()` 側では実行時チェックしません）。
- 2D 転送ノードを含む場合（`check::uses_2d() == true`）、ターゲット MCU の **2D 対応 GPDMA チャネル** を選択すること。

### `v2.0.0` までの残作業

`v2.0.0-rc.1` をもって **機能凍結（Feature Freeze）** となります。残作業は以下のとおりです。

- 実アプリケーションでの最終確認（ドッグフーディング）。
- ルート `include/` および CMake `INTERFACE` ターゲット（`stm32u5_gpdma_lli::stm32u5_gpdma_lli`）の昇格、`v2.0.0` 正式リリース・公開 API 完全凍結。

### Logic capture / 関連アーカイブ

動作シーケンスおよび出力波形は `v2.0.0-beta.3` と同一です。キャプチャ記録は `capture/` を参照してください。

- `capture/v2_0_0_beta_3_capture.sal` / `capture/v2_0_0_beta_3_capture.csv`
- `capture/v2_0_0_beta_3_capture_1.png` / `capture/v2_0_0_beta_3_capture_2.png`
- 過去バージョンの記録: `archive/`（[README_v2.0.0-beta.4.md](archive/README_v2.0.0-beta.4.md)、[gpdma_lli_v2_development_status.md](archive/gpdma_lli_v2_development_status.md) ほか）

### ライセンス範囲

本ディレクトリのライブラリ本体（`include/gpdma_lli.hpp`、`include/gpdma/**`）および自作サンプル（`example/v2_0_0_rc_1_user_main.cpp`）には、リポジトリルートの MIT License（[../../LICENSE](../../LICENSE)）を適用します。

`example/STM32U575xx_FLASH.ld`（BSD 3-Clause）および `example/startup_stm32u575xx.s` などの STMicroelectronics 由来ファイル、ならびにその他のサードパーティファイルは MIT License の対象外であり、各ファイルに記載された原著作権・ライセンスに従います。
