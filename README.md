# frozenchars

文字列連結・繰り返し・数値フォーマットをなるべくコンパイル時に行うための型とヘルパー関数を提供する、ヘッダオンリーの C++ ライブラリです。

## 特徴

- 内部ではstd::arrayで固定長バッファを持つ `FrozenString` クラスを定義し、文字列リテラルや数値などからコンパイル時に文字列を生成できます（C++20 コンパイル時関数 `consteval`）
- 操作関数のほとんどをconstevalで定義しており、コンパイル時に評価されます
- 文字列操作をチェーンできるパイプ演算子も提供しています
- コンパイル時の文字列処理を前提にした応用機能もいくつか用意しています
- HTML エンティティ変換、ワードラップ、UTF-8 コードポイント数計算などの実用関数も提供しています。

## 目次

- [特徴](#特徴)
- [クイックスタート](#クイックスタート)
  - [最小コンパイル例（1コマンド）](#最小コンパイル例1コマンド)
- [モジュール別インクルード（推奨）](#モジュール別インクルード推奨)
  - [移行ガイド](#移行ガイド)
  - [オプション統合（glaze / json）はオプトイン](#オプション統合glaze--jsonはオプトイン)
  - [傘ヘッダについて](#傘ヘッダについて)
- [基本概念](#基本概念)
  - [`FrozenString<N>`](#frozenstringn)
  - [`consteval`（常にコンパイル時）](#consteval常にコンパイル時)
  - [`_fs` リテラル](#_fs-リテラル)
  - [パイプ演算子](#パイプ演算子)
  - [コンパイル時ハッシュ（`fnv1a` / `hash_v` / `_hash`）](#コンパイル時ハッシュfnv1a--hash_v--_hash)
- [要件](#要件)
- [WASI環境対応](#wasi環境対応)
  - [有効化方法](#有効化方法)
  - [例外なしモードの挙動](#例外なしモードの挙動)
  - [vcpkg + cmake で wasm32-wasip1 をビルドする](#vcpkg--cmake-で-wasm32-wasip1-をビルドする)
- [サンプルコード](#サンプルコード)
- [`repeat`（繰り返し）](#repeat繰り返し)
- [`right` / `center`（幅寄せ）](#right--center幅寄せ)
- [`toupper` / `tolower`（大文字・小文字変換）](#toupper--tolower大文字小文字変換)
- [`trim` / `ltrim` / `rtrim`（端の文字を削る）](#trim--ltrim--rtrim端の文字を削る)
- [`strip` / `lstrip` / `rstrip`（文字集合で端の文字を削る）](#strip--lstrip--rstrip文字集合で端の文字を削る)
- [`substr`（部分文字列）](#substr部分文字列)
- [`contains`（部分文字列の有無判定）](#contains部分文字列の有無判定)
- [`starts_with`（接頭辞チェック）](#starts_with接頭辞チェック)
- [`ends_with`（接尾辞チェック）](#ends_with接尾辞チェック)
- [`find`（前方検索）](#find前方検索)
- [`rfind`（後方検索）](#rfind後方検索)
- [`find_first_of` / `find_last_of`（文字集合検索）](#find_first_of--find_last_of文字集合検索)
- [`reverse`（文字列反転）](#reverse文字列反転)
- [`count_substring`（部分文字列出現回数）](#count_substring部分文字列出現回数)
- [`partition`（区切り文字で3分割）](#partition区切り文字で3分割)
- [`shrink_to_fit`（文字列長に合わせて縮小）](#shrink_to_fit文字列長に合わせて縮小)
- [`split`（区切りで分割）](#split区切りで分割)
- [`split_numbers`（区切りで数値列へ変換）](#split_numbers区切りで数値列へ変換)
- [`capitalize`（先頭大文字化）](#capitalize先頭大文字化)
- [`to_snake_case`（スネークケース変換）](#to_snake_caseスネークケース変換)
- [`to_camel_case`（キャメルケース変換）](#to_camel_caseキャメルケース変換)
- [`to_pascal_case`（パスカルケース変換）](#to_pascal_caseパスカルケース変換)
- [`to_kebab_case`（ケバブケース変換）](#to_kebab_caseケバブケース変換)
- [`url_encode`（URLエンコード）](#url_encodeurlエンコード)
- [`url_decode`（URLデコード）](#url_decodeurlデコード)
- [`base64_encode`（Base64エンコード）](#base64_encodebase64エンコード)
- [`base64_decode`（Base64デコード）](#base64_decodebase64デコード)
- [`html_encode` / `html_decode`（HTMLエンティティ変換）](#html_encode--html_decodehtmlエンティティ変換)
- [`escape_c` / `unescape_c`（C エスケープ変換）](#escape_c--unescape_cc-エスケープ変換)
- [`json_escape` / `json_quoted`（JSON 文字列エスケープ）](#json_escape--json_quotedjson-文字列エスケープ)
- [`minify_html` / `minify_xml` / `minify_json` / `minify_yaml` / `minify_sql` / `minify_cypher`（マークアップ / データ / クエリ 縮小）](#minify_html--minify_xml--minify_json--minify_yaml--minify_sql--minify_cypherマークアップ--データ--クエリ-縮小)
- [`json::compress` / `json::decompress` / `json::crush` / `json::uncrush`（JSON 構造圧縮と復元）](#jsoncompress--jsondecompress--jsoncrush--jsonuncrushjson-構造圧縮と復元)
- [`minify_lua`（Lua / Luau 縮小）](#minify_lualua--luau-縮小)
- [`linebreak`（改行表現の相互変換）](#linebreak改行表現の相互変換)
- [`word_wrap`（ワードラップ）](#word_wrapワードラップ)
- [`indent` / `dedent`（行頭インデント追加・削除）](#indent--dedent行頭インデント追加削除)
- [`levenshtein_distance` / `lcp`（編集距離・最長共通接頭辞）](#levenshtein_distance--lcp編集距離最長共通接頭辞)
  - [CLI 誤字サジェスト（`suggest`）](#cli-誤字サジェストsuggest)
- [文字種判定述語（`is_alpha` / `is_digit` / ...）](#文字種判定述語is_alpha--is_digit--)
- [`utf8_length`（UTF-8 コードポイント数）](#utf8_lengthutf-8-コードポイント数)
- [`utf8_to_codepoints` / `codepoints_to_utf8` / `is_valid_utf8`（UTF-8 ↔ Unicode 符号点配列）](#utf8_to_codepoints--codepoints_to_utf8--is_valid_utf8utf-8--unicode-符号点配列)
- [`make_querystring`（クエリ文字列生成）](#make_querystringクエリ文字列生成)
- [`path::dirname` / `basename` / `extension` / `stem` / `join`（パス文字列操作）](#pathdirname--basename--extension--stem--joinパス文字列操作)
- [マルチライン文字列の処理](#マルチライン文字列の処理)
- [パイプ演算子で文字列ヘルパーをつなぐ](#パイプ演算子で文字列ヘルパーをつなぐ)
  - [`_fs` リテラルなしのパイプ](#_fs-リテラルなしのパイプ)
- [`frozen_format`（コンパイル時フォーマット）](#frozen_formatコンパイル時フォーマット)
  - [`frozen_std_format`（`std::format` 委譲版）](#frozen_std_formatstdformat-委譲版)
  - [対応フォーマット指定](#対応フォーマット指定)
- [`freeze` 対応型一覧](#freeze-対応型一覧)
  - [早見表（入力型 → 生成される最大文字数）](#早見表入力型--生成される最大文字数)
  - [サンプル入力 → 出力（ミニ表）](#サンプル入力--出力ミニ表)
  - [変換ルール（文字列系）](#変換ルール文字列系)
  - [非対応入力](#非対応入力)
- [よくある落とし穴](#よくある落とし穴)
- [FrozenStringの応用例](#frozenstringの応用例)
  - [`to_sv`（`std::format` 連携）](#to_svstdformat-連携)
  - [`frozen_map`（固定キーの軽量マップ）](#frozen_map固定キーの軽量マップ)
    - [宣言順の値を braced-init-list で書く](#宣言順の値を-braced-init-list-で書く)
    - [pair-like エントリから作る基本形](#pair-like-エントリから作る基本形)
    - [`to<Result>()` で STL コンテナへ変換する](#toresult-で-stl-コンテナへ変換する)
    - [コンパイル時のキー/値列から作る短縮形](#コンパイル時のキー値列から作る短縮形)
    - [パフォーマンスと最適化](#パフォーマンスと最適化)
    - [`get_value_or` — デフォルト付き取得](#get_value_or--デフォルト付き取得)
    - [`contains_all` — 複数キーの一括存在判定](#contains_all--複数キーの一括存在判定)
    - [`keys_in_declaration_order` — 宣言順キー配列](#keys_in_declaration_order--宣言順キー配列)
    - [`operator==` / `operator!=` — 値ごとの等価比較](#operator--operator--値ごとの等価比較)
  - [`frozen_bimap`（値逆引き付きマップ）](#frozen_bimap値逆引き付きマップ)
  - [`frozen_multimap`（重複キー許容マップ）](#frozen_multimap重複キー許容マップ)
  - [`frozen_trie_map`（圧縮トライ マップ）](#frozen_trie_map圧縮トライ-マップ)
    - [`frozen_trie_map` の特徴](#frozen_trie_map-の特徴)
  - [`frozen_map` / `frozen_trie_map` / STL コンテナの選び方](#frozen_map--frozen_trie_map--stl-コンテナの選び方)
    - [アーキテクチャ比較（マップ系）](#アーキテクチャ比較マップ系)
    - [用途推奨（マップ系）](#用途推奨マップ系)
    - [ベンチマークの再現](#ベンチマークの再現)
- [よくある質問 (FAQ)](#よくある質問-faq)
  - [Q. `consteval` ですが、実行時にも使えますか？](#q-consteval-ですが実行時にも使えますか)
  - [Q. `FrozenString` の最大サイズは?](#q-frozenstring-の最大サイズは)
  - [Q. 実行時の文字列と相互変換できますか?](#q-実行時の文字列と相互変換できますか)
  - [Q. 他のコンパイル時文字列ライブラリとどう違いますか?](#q-他のコンパイル時文字列ライブラリとどう違いますか)
- [`wildcard_match`（ワイルドカードマッチング）](#wildcard_matchワイルドカードマッチング)
  - [`frozen_regex` / `CTRE` / `wildcard_match` / `wildcards` の選び方](#frozen_regex--ctre--wildcard_match--wildcards-の選び方)
    - [アーキテクチャ比較](#アーキテクチャ比較)
    - [用途推奨](#用途推奨)
    - [ベンチマークの再現（マップ系）](#ベンチマークの再現マップ系)
- [`frozen_set`（コンパイル時集合）](#frozen_setコンパイル時集合)
- [`remove_comments` / `remove_comment_lines`（コメント行除去）](#remove_comments--remove_comment_linesコメント行除去)
- [`chrono`（日付・時刻のコンパイル時相互変換）](#chrono日付時刻のコンパイル時相互変換)
  - [パース（文字列 → chrono 型）](#パース文字列--chrono-型)
  - [フォーマット（chrono 型 → 文字列）](#フォーマットchrono-型--文字列)
  - [ラウンドトリップ](#ラウンドトリップ)
- [`log`（コンパイル時ログ）](#logコンパイル時ログ)
  - [constexpr_log（コンパイル時蓄積）](#constexpr_logコンパイル時蓄積)
  - [ログレベル](#ログレベル)
  - [ビルド時タイムスタンプ](#ビルド時タイムスタンプ)
  - [dump（コンパイラ診断への出力）](#dumpコンパイラ診断への出力)
- [ベンチマーク](#ベンチマーク)
  - [ハッシュ高速化の計測結果](#ハッシュ高速化の計測結果)
  - [ARM CRC32 経路の確認方法](#arm-crc32-経路の確認方法)
- [インストール / パッケージ生成](#インストール--パッケージ生成)
  - [ビルド済み環境に組み込む](#ビルド済み環境に組み込む)
  - [インストール](#インストール)
  - [vcpkg](#vcpkg)
- [単一ヘッダ（Wandbox / Compiler Explorer 用）](#単一ヘッダwandbox--compiler-explorer-用)
  - [生成方法](#生成方法)
  - [使い方（Wandbox）](#使い方wandbox)
- [ライセンス](#ライセンス)

## クイックスタート

```cpp
#include "frozenchars.hpp"

auto constexpr msg = frozenchars::concat("answer=", 42, ", hex=0x", frozenchars::Hex(255));
// msg.sv() == "answer=42, hex=0xff"
```

`frozenchars.hpp` は glaze / json を除く全機能を含む便利ヘッダです。コンパイル負荷を抑えたい場合は個別のモジュールヘッダ（`frozenchars/mod/core.hpp` 等）の利用も可能です。詳しくは[モジュール別インクルード（推奨）](#モジュール別インクルード推奨)を参照してください。

### 最小コンパイル例（1コマンド）

`example/example.cpp` を用意したら、次の1コマンドでビルド・実行できます。

```bash
g++ -std=c++23 -O2 -Wall -Wextra -pedantic -I include example/example.cpp && ./a.out
```

> **凡例**: 以下の各節のコード例では、`#include "frozenchars.hpp"` と
> `using namespace frozenchars;` `using namespace frozenchars::literals;` を
> あらかじめ記述したものとします。

## モジュール別インクルード（推奨）

`frozenchars.hpp` は glaze / json を除く全機能をまとめた便利ヘッダですが、
必要のない機能（正規表現・SIMD・コンテナ等）までコンパイル時に引き込むため、
コンパイル負荷を抑えたい場合は**個別のモジュールヘッダ**を利用してください。

### 移行ガイド

既存コードで `frozenchars.hpp` を使用している場合、以下の手順でモジュール別インクルードに移行できます：

1. **使用している機能を特定**: コード内で使用している関数・型を確認
2. **対応するモジュールを選択**: 下記の表から必要なモジュールを選択
3. **インクルードを置換**: `#include "frozenchars.hpp"` を必要なモジュールヘッダに置き換え
4. **ビルド確認**: 必要なヘッダがすべて含まれているか確認

**例: 文字列操作とコンテナのみを使用している場合**
```cpp
// 以前
#include "frozenchars.hpp"

// 移行後
#include "frozenchars/mod/core.hpp"
#include "frozenchars/mod/algorithms.hpp"
#include "frozenchars/mod/containers.hpp"
```

モジュールヘッダは `include/frozenchars/mod/` にあり、いずれも `-I include` のもと
`#include "frozenchars/mod/<名>.hpp"` で利用できます。各モジュールは自己完結しており、
重複 include は `#pragma once` により安全です。

| モジュール | 含まれる主な機能 |
|---|---|
| `frozenchars/mod/core.hpp` | `FrozenString` 型・`_fs` リテラル・`freeze`・数値変換・`std::formatter` |
| `frozenchars/mod/algorithms.hpp` | `concat` 等の基本演算・`case_conv`・`split`・`multiline`・`path`・`minify` |
| `frozenchars/mod/encoding.hpp` | `url_encode`・`make_querystring`・`utf8_to_codepoints` 等 |
| `frozenchars/mod/containers.hpp` | `frozen_map`・`frozen_set`・`trie_*` |
| `frozenchars/mod/regex.hpp` | `frozen_regex`・`wildcard_match`・CTRE 連携 |
| `frozenchars/mod/formatting.hpp` | `frozen_format` |
| `frozenchars/mod/chrono.hpp` | 日付・時刻の相互変換 |
| `frozenchars/mod/ops.hpp` | `ops` 名前空間のパイプ演算子アダプタ |
| `frozenchars/mod/all_basic.hpp` | 上記 8 個を集約（glaze / json を除く） |

```cpp
// 例: 文字列操作だけ使いたい場合
#include "frozenchars/mod/algorithms.hpp"
#include "frozenchars/mod/core.hpp"

using namespace frozenchars;
using namespace frozenchars::literals;

auto constexpr s = concat("a="_fs, 1);
```

### オプション統合（glaze / json）はオプトイン

glaze 連携と JSON 圧縮はデフォルトでは読み込まれません。必要な場合は個別に
インクルードしてください（該当ヘッダが依存ライブラリを引くため、使わない場合は
コンパイルから除外されます）。

```cpp
#include "frozenchars/glaze_frozen_map.hpp"   // glaze 連携（FROZENCHARS_HAS_GLAZE ガード）
#include "frozenchars/json/compress.hpp"      // JSON 圧縮（compress / decompress）
#include "frozenchars/json/crush.hpp"         // JSON クラッシュ圧縮（crush / uncrush）
```

### 傘ヘッダについて

`#include "frozenchars.hpp"` は glaze / json を除く全機能をまとめた便利ヘッダです。
コンパイル負荷が気になる場合はモジュール別インクルードを利用してください。

## 基本概念

### `FrozenString<N>`

全機能の核となる型です。`std::array<char, N>` を内部バッファに持ち、
末尾に `'\0'` を保証する固定長文字列です。
テンプレートパラメータ `N` は **終端の '\0' を含めたバッファ長** です。

- `"abc"_fs` の型は `FrozenString<4>`（`'a','b','c','\0'`）
- 連結結果のサイズはコンパイル時に確定するため、動的メモリ確保が起きません

### `consteval`（常にコンパイル時）

このライブラリの操作関数のほとんどは C++20 の `consteval` で定義されています。
`consteval` 関数は必ずコンパイル時に評価されるため、
ランタイムでのオーバーヘッドがゼロであることが保証されます。
実行時の文字列（`std::string` など）を引数に取ることはできません。

### `_fs` リテラル

文字列リテラルから `FrozenString` を生成するユーザ定義リテラルです。
`frozenchars::literals` 名前空間で定義されています。

```cpp
auto constexpr hello = "Hello"_fs;  // FrozenString<6>
// hello.sv() == "Hello"
```

`.sv()` メンバ関数で `std::string_view` を取り出せます。

### パイプ演算子

`frozenchars::ops` 名前空間の関数と `operator|` を使うと、
文字列操作をチェーンして簡潔に書けます。

```cpp
auto constexpr r = "  Hello, World!  "_fs
    | fops::trim
    | fops::toupper
    | fops::pad_right<20>;
// r.sv() == "       HELLO, WORLD!"
```

左辺は `FrozenString` だけでなく `const char[N]` 文字列リテラルも直接受け付けます（`_fs` リテラルは省略可能）。

詳細は「[パイプ演算子で文字列ヘルパーをつなぐ](#パイプ演算子で文字列ヘルパをつなぐ)」を参照してください。

### コンパイル時ハッシュ（`fnv1a` / `hash_v` / `_hash`）

FNV-1a ハッシュをコンパイル時・実行時の両方で計算できます。結果は
コンパイル時定数なので、文字列 `switch` の `case` ラベルに使えます。
`frozenchars/hash.hpp` 単体でも、`frozenchars/mod/core.hpp` /
`frozenchars.hpp` からでも利用できます。

```cpp
#include "frozenchars/hash.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

static_assert(fnv1a("hello") == fnv1a(std::string_view{"hello"}));
static_assert(hash_v<"hello"> == fnv1a("hello"));
static_assert("hello"_hash != "world"_hash);

// 文字列スイッチ: case ラベルはコンパイラが計算し、実行時は入力のみハッシュする
constexpr int status_for(std::string_view method) {
  switch (fnv1a(method)) {
  case "GET"_hash:    return 200;
  case "POST"_hash:   return 201;
  case "DELETE"_hash: return 204;
  default:            return 405;
  }
}
static_assert(status_for("GET") == 200);

// 複合キー: 複数のハッシュ値を 1 つにまとめる
constexpr auto point_hash = hash_combine(fnv1a("x"), fnv1a("y"));
```

- `fnv1a<std::uint32_t>(...)` とすると 32bit 版になります。
- `constexpr_hash<T>` は `std::hash` 互換のファンクタで、constexpr 文脈でも使えます。

## 要件

- C++23（`consteval`, NTTP, `std::to_chars` など）
- 対応コンパイラ: GCC 14 / 15 / 16、Clang 19〜22、AppleClang、MSVC、Emscripten、wasi-sdk
- テスト環境: Fedora 41 / 43 / 45、macOS、Windows（CI で検証）
- ヘッダオンリー — ビルド済みバイナリ不要

## WASI環境対応

`wasm32-wasip1`（旧 `wasm32-wasi`）環境でも、コア機能はヘッダオンリーかつ `consteval` 主体のため利用できます。ライブラリは既定で例外なしのため、`-fno-exceptions` でそのままビルドできます。特別なフラグは不要です。
frozencharsは `<string>` / `<vector>` / `<map>` 等の hosted ヘッダを必要とするため、真の bare-metal (`wasm32-unknown-unknown` の `--freestanding -nostdlib`) は非対応です。
本ライブラリの WASI 対応は `wasm32-wasip1` + `wasi-sdk` sysroot を想定して提供します（`wasmtime` 等の WASI ランタイムで実行可能）。

`wasm32-wasip2` 環境も対応しています（`wasmtime` で Component Model をサポート）。

### 有効化方法

特別なフラグは不要です。`wasm32-wasip1` + `wasi-sdk` sysroot を指定してそのままビルドしてください（clang での WASI ビルド例は `include/frozenchars/config.hpp` のコメントを参照してください）。

`FROZENCHARS_WASI_MINIMAL` / `ENABLE_WASI_MINIMAL` / `single_include/frozenchars_wasi_minimal.hpp` は廃止しました（frozenchars が既定で例外なしになったため）。移行時はこれらの指定を削除してください。`FROZENCHARS_WASI_MINIMAL` を定義すると `#error` になります。

### 例外なしモードの挙動

ライブラリは既定で例外なし（glaze流儀）です。実行時APIの失敗は `std::expected<T, std::errc>` で返るため、`-fno-exceptions` でビルドできます（例: `if (auto v = parse_number<int>(s)) use(*v);`）。コンパイル時（NTTP）の不正入力は従来どおりコンパイルエラーになります。

| 状況                                                                        | 挙動                                                              |
| --------------------------------------------------------------------------- | ----------------------------------------------------------------- |
| コンパイル時評価での不正入力（`parse_number("x")`、`frozen_regex<"(">` 等） | コンパイルエラー                                                  |
| 実行時の不正入力（`frozen_map::at` 未検出、`parse_number` 実行時パス等）    | `std::expected<T, std::errc>` でエラーを返す                      |
| `FrozenString::front()` / `back()` / `operator[]` の範囲外                  | チェックなし（事前条件。範囲外アクセスは未定義動作）              |
| `json::validate_json` の不正 JSON                                           | `false` を返す                                                    |

数値変換（`freeze(int)` / `parse_number` / `detail::to_dec_chars` 等）は `__STDC_HOSTED__ == 1 && __has_include(<charconv>)` で `<charconv>` の有無を判定し（`include/frozenchars/number_conv.hpp`、`include/frozenchars/detail/number_conv.hpp`）、無い環境では手動実装へフォールバックします。

コンパイル時パス（`parse_number` を定数評価で呼ぶ場合）の浮動小数点変換は、10進文字列を厳密な有理数として解釈して多倍長整数で最近接偶数丸めするため、有限の10進文字列については実行時パス（`std::from_chars`）と結果が一致します。`inf` / `nan` はコンパイル時・実行時とも `std::errc::invalid_argument` を返します。2進浮動小数点型（最大 128 bit 仮数部）に対応します。

実行時パスの浮動小数点変換は通常 `std::from_chars` を使用しますが、`std::from_chars` のオーバーロードが無い `long double` など（libc++ の `long double` 等）や `<charconv>` が無い環境では、実行時にも上記と同じ多倍長整数による厳密変換を実行します。正確な丸めを優先したため、このフォールバック経路は `float` / `double` の `std::from_chars` パスと比べて計算コストが高く、固定長バッファの確保により一時的なスタック使用量も大きくなります（環境や型により数十〜100 KB 程度）。性能が重要な実行時変換では、利用可能な環境で `double` や `std::from_chars` 対応型を選ぶことを検討してください。

`frozen_map` / `frozen_set` / `frozen_trie_map` など `<string>` / `<vector>` を使うコンテナ系は、`wasm32-wasip1` + `wasi-sdk` ではそのままビルドできます。
CI の `linux-wasi-minimal` ジョブ（`.github/workflows/ci.yml`）は `wasi-sdk` の `wasm32-wasip1` で wasm 生成を、`smoke_no_exceptions` テストは hosted で `-fno-exceptions` ビルドを検証しています。

### vcpkg + cmake で wasm32-wasip1 をビルドする

`wasi-sdk`のsysrootを`vcpkg`経由で使う場合はtripletを定義してchainloadします。`catch2`は`signal.h`のWASI未対応で`wasip1`ではビルド失敗するため、サンプル/スモークのビルドまでに留めるのが現実的です。

```bash
# wasi-sdk 34 を ~/vm/wasi-sdk または /opt/wasi-sdk に展開済みとする
# triplet を作成 (リポジトリの triplets/ に置くと --overlay-triplets 無しで使える)
mkdir -p triplets
cat > triplets/wasm32-wasip1.cmake <<'EOF'
set(VCPKG_TARGET_ARCHITECTURE wasm32)
set(VCPKG_CRT_LINKAGE static)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_CMAKE_SYSTEM_NAME WASI)
set(VCPKG_CHAINLOAD_TOOLCHAIN_FILE "$ENV{HOME}/vm/wasi-sdk/share/cmake/wasi-sdk-p1.cmake")
EOF

# vcpkg + cmake
cmake -B build-wasi -S . -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=$HOME/vm/vcpkg/scripts/buildsystems/vcpkg.cmake \
  -DVCPKG_TARGET_TRIPLET=wasm32-wasip1 \
  -DVCPKG_OVERLAY_TRIPLETS=$PWD/triplets
cmake --build build-wasi
file build-wasi/test/smoke_* # WebAssembly
```

`--overlay-triplets`を使わず`$VCPKG_ROOT/triplets/community/wasm32-wasip1.cmake`に置いても同様です。

## サンプルコード

リポジトリには以下のサンプルファイルが用意されています。まずは `example/example.cpp` を動かしてみてください。

| ファイル                                   | 内容                             | 実行コマンド                                                                    |
| ------------------------------------------ | -------------------------------- | ------------------------------------------------------------------------------- |
| `example/example.cpp`                      | 連結・繰り返し・書式など基本操作 | `g++ -std=c++23 -I include example/example.cpp && ./a.out`                      |
| `example/example_split.cpp`                | 文字列分割の応用                 | `g++ -std=c++23 -I include example/example_split.cpp && ./a.out`                |
| `example/example_frozen_map_use_cases.cpp` | コンパイル時マップの利用例       | `g++ -std=c++23 -I include example/example_frozen_map_use_cases.cpp && ./a.out` |

## `repeat`（繰り返し）

`repeat<N>(...)` は、指定した回数だけ文字列を繰り返すスタンドアロン関数です。`FrozenString` と文字列リテラルの両方を受け取ります。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

auto constexpr r1 = repeat<3>("abc"_fs);  // "abcabcabc"
auto constexpr r2 = repeat<2>("xyz");     // "xyzxyz"
```

## `right` / `center`（幅寄せ）

`repeat` と同じく、`FrozenString` と文字列リテラルの両方を受け取るスタンドアロン関数です。

- `right<Width, Fill = ' '>(...)`
- `center<Width, Fill = ' '>(...)`

`Fill` は省略時に半角スペース（`' '`）になります。
`Width` が元文字列長より小さい場合は、切り詰めず元文字列をそのまま返します。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

auto constexpr r1 = right<8>("abc"_fs);      // "     abc"
auto constexpr r2 = right<8, '.'>("abc");    // ".....abc"

auto constexpr c1 = center<7>("abc"_fs);     // "  abc  "
auto constexpr c2 = center<8, '-'>("abc");   // "--abc---"

static_assert(r1.sv() == "     abc");
static_assert(r2.sv() == ".....abc");
static_assert(c1.sv() == "  abc  ");
static_assert(c2.sv() == "--abc---");
```

## `toupper` / `tolower`（大文字・小文字変換）

ASCII の英字を大文字／小文字に変換するスタンドアロン関数です。`FrozenString` と文字列リテラルの両方を受け取ります。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

auto constexpr u = toupper("Hello, World!"_fs);  // "HELLO, WORLD!"
auto constexpr l = tolower("Hello, World!");      // "hello, world!"

static_assert(u.sv() == "HELLO, WORLD!");
static_assert(l.sv() == "hello, world!");
```

## `trim` / `ltrim` / `rtrim`（端の文字を削る）

指定文字を文字列の両端・左端・右端から削るスタンドアロン関数です。`FrozenString`、文字列リテラル、`const char*` を受け取ります。

- `trim<TrimChar = ' '>(...)`
- `ltrim<TrimChar = ' '>(...)`
- `rtrim<TrimChar = ' '>(...)`

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

auto constexpr s1 = trim("  hello  "_fs);      // "hello"
auto constexpr s2 = ltrim<'-'>("---hello");    // "hello"
auto constexpr s3 = rtrim("hello   ");         // "hello"

static_assert(s1.sv() == "hello");
static_assert(s2.sv() == "hello");
static_assert(s3.sv() == "hello");
```

## `strip` / `lstrip` / `rstrip`（文字集合で端の文字を削る）

Python の `str.strip()` / `str.lstrip()` / `str.rstrip()` 相当のスタンドアロン関数です。
`trim` 系とは異なり、**デフォルトで半角スペースに加えてタブ・改行などの全 ASCII 空白文字**を削除し、
削除対象を**文字集合**（NTTP 文字列）で指定できます。

- `strip<Chars = " \t\n\r\f\v">(...)`
- `lstrip<Chars = " \t\n\r\f\v">(...)`
- `rstrip<Chars = " \t\n\r\f\v">(...)`

`FrozenString`、文字列リテラル、`const char*` を受け取ります。`Chars` が空文字列の場合は何も削除しません。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

auto constexpr s1 = strip("  hello  "_fs);          // "hello"（タブや改行も除去される）
auto constexpr s2 = lstrip("\t hello "_fs);         // "hello "
auto constexpr s3 = rstrip("hello  \n");            // "hello"
auto constexpr s4 = strip<",;">(",,a,b;c;;"_fs);    // "a,b;c"（文字集合指定）

static_assert(s1.sv() == "hello");
static_assert(s2.sv() == "hello ");
static_assert(s3.sv() == "hello");
static_assert(s4.sv() == "a,b;c");
```

パイプ演算子では `ops::strip` / `ops::lstrip` / `ops::rstrip`（デフォルト: 全 ASCII 空白）、
`ops::strip_chars<Chars>` / `ops::lstrip_chars<Chars>` / `ops::rstrip_chars<Chars>`（文字集合指定）が使えます。

```cpp
auto constexpr r1 = "  hello  "_fs | ops::strip;          // "hello"
auto constexpr r2 = ",,a,b;c;;"_fs | ops::strip_chars<",;">;  // "a,b;c"
```

## `substr`（部分文字列）

`substr<Pos, Len>(...)` は部分文字列を取り出します。`FrozenString` と文字列リテラルの両方を受け取ります。

- `Pos >= length` の場合は空文字列を返します
- `Len > 0` の場合は、位置 `Pos` から右へ最大 `Len` 文字を返します
- `Len < 0` の場合は、位置 `Pos` の直前から左へ最大 `abs(Len)` 文字を返します
- 取り出し範囲が文字列長をはみ出す場合は、利用可能な範囲に切り詰めます

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

auto constexpr s1 = substr<7, 5>("Hello, World!"_fs);  // "World"
auto constexpr s2 = substr<0, 5>("Hello, World!");     // "Hello"
auto constexpr s3 = substr<5, -5>("Hello, World!");    // "Hello"

static_assert(s1.sv() == "World");
static_assert(s2.sv() == "Hello");
static_assert(s3.sv() == "Hello");
```

## `contains`（部分文字列の有無判定）

`contains<Substr>(str)` は文字列が部分文字列を含むかを判定します。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

// パイプ演算子版
static_assert("hello world"_fs | ops::contains<"world">);
static_assert(!("hello"_fs | ops::contains<"xyz">));

// 直接呼び出し版
constexpr auto str = "hello world"_fs;
static_assert(contains<"world"_fs>(str));

// char[] 版
static_assert(contains<"world">("hello world"));
```

## `starts_with`（接頭辞チェック）

`starts_with<Prefix>(str)` は文字列が指定した接頭辞で始まるかを判定します。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

static_assert("hello"_fs | ops::starts_with<"hel">);
static_assert(!("hello"_fs | ops::starts_with<"llo">));
static_assert("abc"_fs | ops::starts_with<"">);  // 空プレフィックスは常に true
```

## `ends_with`（接尾辞チェック）

`ends_with<Suffix>(str)` は文字列が指定した接尾辞で終わるかを判定します。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

static_assert("hello"_fs | ops::ends_with<"llo">);
static_assert(!("hello"_fs | ops::ends_with<"hel">));
static_assert("abc"_fs | ops::ends_with<"">);  // 空サフィックスは常に true
```

## `find`（前方検索）

`find<Sub>(str)` は文字列中で部分文字列が最初に出現する位置を返します。
見つからない場合は `std::string_view::npos` を返します。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

static_assert(("hello world"_fs | ops::find<"world">) == 6);
static_assert(("hello world"_fs | ops::find<"xyz">) == std::string_view::npos);
static_assert(("abc"_fs | ops::find<"abc">) == 0);
```

## `rfind`（後方検索）

`rfind<Sub>(str)` は文字列中で部分文字列が最後に出現する位置を返します。
見つからない場合は `std::string_view::npos` を返します。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

static_assert(("hello world"_fs | ops::rfind<"o">) == 7);
static_assert(("hello world"_fs | ops::rfind<"xyz">) == std::string_view::npos);
static_assert(("abcabc"_fs | ops::rfind<"abc">) == 3);
```

## `find_first_of` / `find_last_of`（文字集合検索）

`find_first_of<Chars>(str)` は文字集合に含まれる文字が最初に出現する位置を、
`find_last_of<Chars>(str)` は最後に出現する位置を返します。
見つからない場合は `std::string_view::npos` を返します。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

static_assert(("hello world"_fs | ops::find_first_of<"hw">) == 0);
static_assert(("hello world"_fs | ops::find_first_of<"xyz">) == std::string_view::npos);
static_assert(("hello world"_fs | ops::find_last_of<"ld">) == 10);
```

## `reverse`（文字列反転）

`reverse(str)` は文字列を左右反転した新しい `FrozenString` を返します。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

static_assert(("abc"_fs | ops::reverse) == "cba"_fs);
static_assert((""_fs | ops::reverse) == ""_fs);
static_assert(("hello"_fs | ops::reverse) == "olleh"_fs);
```

## `count_substring`（部分文字列出現回数）

`count_substring<Sub>(str)` は文字列中に部分文字列が重なりなしで出現する回数を返します。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

static_assert(("hello hello"_fs | ops::count_substring<"hello">) == 2);
static_assert(("aaaa"_fs | ops::count_substring<"aa">) == 2);  // 重なりなし
static_assert(("abc"_fs | ops::count_substring<"xyz">) == 0);
```

## `partition`（区切り文字で3分割）

`partition<Delim>(str)` は文字列を区切り文字で3分割し、`std::tuple` を返します。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

// パイプ演算子版
auto const [before, delim, after] = "key=value"_fs | ops::partition<"=">;
// constexpr 構造化束縛は C++26 のため、C++23 では式を直接検証する
static_assert(std::get<0>("key=value"_fs | ops::partition<"=">).sv() == "key");
static_assert(std::get<1>("key=value"_fs | ops::partition<"=">).sv() == "=");
static_assert(std::get<2>("key=value"_fs | ops::partition<"=">).sv() == "value");

// 区切り文字が見つからない場合
auto const [b2, d2, a2] = "hello"_fs | ops::partition<"=">;
static_assert(std::get<0>("hello"_fs | ops::partition<"=">).sv() == "hello");
static_assert(std::get<1>("hello"_fs | ops::partition<"=">).sv() == "");
static_assert(std::get<2>("hello"_fs | ops::partition<"=">).sv() == "");

// 複数の区切り文字がある場合は最初のもので分割
auto const [b3, d3, a3] = "a=b=c"_fs | ops::partition<"=">;
static_assert(std::get<0>("a=b=c"_fs | ops::partition<"=">).sv() == "a");
static_assert(std::get<2>("a=b=c"_fs | ops::partition<"=">).sv() == "b=c");
```

## `shrink_to_fit`（文字列長に合わせて縮小）

`shrink_to_fit<Str>()` は、`FrozenString` 値 `Str` の `length` に合わせて
`length + 1` サイズの `FrozenString` を返します。`buffer` を先頭から走査して
最初の `'\0'` を探すことはなく、埋め込み `'\0'` も含めて `length` 文字を保持します。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

auto constexpr raw = [] {
  auto s = FrozenString<8>{};
  s.buffer = {'a', 'b', 'c', '\0', 'x', 'x', 'x', 'x'};
  s.length = 5;
  return s;
}();

auto constexpr shrunk = shrink_to_fit<raw>();
static_assert(shrunk.buffer.size() == 6);
static_assert(shrunk.length == 5);
static_assert(shrunk.sv().size() == 5);
static_assert(shrunk.buffer[3] == '\0');
```

## `split`（区切りで分割）

`split<Count>(...)` は `std::array<FrozenString<N>, Count>` を返します。`Count` の指定は必須で、`Count` を大きくした場合は余りが空文字列になります。分割後のトークン数は `split_count(...)` で別途取得できます。

文字列を NTTP として渡す `split_v<Str, IsDelim>` / `split<Str, IsDelim>()` を使うと、トークン数にちょうど合うサイズの配列になります。

区切り文字の判定はデフォルトで ASCII whitespace（半角スペース、タブ、改行など）です。判定関数を使う場合は `split<Count>(str, is_delim)` のように第2引数で渡します。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

auto constexpr count = split_count("  alpha  beta\tgamma\n");
static_assert(count == 3);

auto constexpr fixed = split<3>("  alpha  beta\tgamma\n"_fs);
static_assert(fixed[0].sv() == "alpha");
static_assert(fixed[1].sv() == "beta");
static_assert(fixed[2].sv() == "gamma");

// NTTP 版はトークン数ちょうどで配列サイズになる
auto constexpr exact = split_v<"  alpha  beta\tgamma\n"_fs>;
static_assert(exact.size() == 3);

// 区切り判定は第2引数で渡す
constexpr bool is_comma(char c) noexcept { return c == ','; }
auto constexpr values = split<3>("alpha,,beta,gamma"_fs, is_comma);
static_assert(values[0].sv() == "alpha");
static_assert(values[2].sv() == "gamma");
```

## `split_numbers`（区切りで数値列へ変換）

`split_numbers(...)` は内部で `split_count(...)` を呼び出し、`std::array<数値型, N>` を返します（未使用要素は `0`）。

`Int` には整数型だけでなく `float` / `double` も指定できます。

数値の解析には `parse_number` と共通の規則を使います。整数は 10 進を既定とし、`0x`/`0X`（16進）、`0b`/`0B`（2進）、`0o`/`0O`（8進）の接頭辞を明示した場合のみ基数を切り替えます（`"010"` は 10、`"0o10"` は 8）。浮動小数点は 10 進のみです。符号なし型では `"-0"` を 0 として受理し、負の非ゼロ値は不正入力になります。

区切り文字判定関数と数値型はテンプレート引数で指定できます。

- `split_numbers(str)` : 既定（空白区切り + `int`）
- `split_numbers<Int>(str)` : 空白区切り + 指定数値型
- `split_numbers<is_delim>(str)` : 指定区切り + `int`
- `split_numbers<is_delim, Int>(str)` : 指定区切り + 指定数値型

数値でないトークンや、指定した数値型の範囲外の値はコンパイルエラーになります（`split_numbers` は `consteval`）。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

auto constexpr count = split_count("10 -20 +30");
static_assert(count == 3);

auto constexpr fixed = split_numbers("10 -20 +30"_fs);
static_assert(fixed[0] == 10);
static_assert(fixed[1] == -20);
static_assert(fixed[2] == 30);

auto constexpr i64_values = split_numbers<long long>("9223372036854775807 -9223372036854775808");
static_assert(i64_values[0] == std::numeric_limits<long long>::max());
static_assert(i64_values[1] == std::numeric_limits<long long>::min());

auto constexpr fvalues = split_numbers<float>("1.5 -2.25 +3.0");
static_assert(fvalues[0] == 1.5f);
static_assert(fvalues[1] == -2.25f);
static_assert(fvalues[2] == 3.0f);

constexpr bool is_semicolon(char c) noexcept { return c == ';'; }
auto const values = split_numbers<is_semicolon>("10;;-20;+30");

constexpr bool is_comma(char c) noexcept { return c == ','; }
auto constexpr uvalues = split_numbers<is_comma, unsigned long>("1,2,3");
static_assert(uvalues[0] == 1ul);
static_assert(uvalues[1] == 2ul);
static_assert(uvalues[2] == 3ul);

auto constexpr dvalues = split_numbers<is_comma, double>("1e2,-2.5e1,3.125");
static_assert(dvalues[0] == 100.0);
static_assert(dvalues[1] == -25.0);
static_assert(dvalues[2] == 3.125);
```

## `capitalize`（先頭大文字化）

先頭の文字を大文字、残りを小文字に変換します。`FrozenString` と文字列リテラルの両方を受け取ります。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

auto constexpr c = capitalize("hELLO wORLD"_fs);  // "Hello world"

static_assert(c.sv() == "Hello world");
```

## `to_snake_case`（スネークケース変換）

camelCase または PascalCase をスネークケース（snake_case）に変換します。各大文字の前に `_` を挿入し、すべての文字を小文字にします。`FrozenString` と文字列リテラルの両方を受け取ります。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

auto constexpr s1 = to_snake_case("helloWorld"_fs);   // "hello_world"
auto constexpr s2 = to_snake_case("HelloWorld");      // "hello_world"

static_assert(s1.sv() == "hello_world");
static_assert(s2.sv() == "hello_world");
```

## `to_camel_case`（キャメルケース変換）

snake_case をキャメルケース（camelCase）に変換します。`_` を除去し、その直後の文字を大文字にします（先頭の `_` の直後は大文字にしません）。先頭は小文字のままです。`FrozenString` と文字列リテラルの両方を受け取ります。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

auto constexpr c = to_camel_case("hello_world"_fs);  // "helloWorld"

static_assert(c.sv() == "helloWorld");
```

## `to_pascal_case`（パスカルケース変換）

snake_case をパスカルケース（PascalCase）に変換します。`_` を除去し、その直後の文字および先頭の文字を大文字にします。`FrozenString` と文字列リテラルの両方を受け取ります。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

auto constexpr p = to_pascal_case("hello_world"_fs);  // "HelloWorld"

static_assert(p.sv() == "HelloWorld");
```

## `to_kebab_case`（ケバブケース変換）

camelCase / PascalCase / snake_case の文字列を kebab-case に変換します。
区切り文字は `-` に統一され、先頭と末尾の区切り文字は除去されます。

```cpp
#include "frozenchars/case_conv.hpp"
#include "frozenchars/literals.hpp"

using namespace frozenchars;
using namespace frozenchars::literals;

auto constexpr k1 = to_kebab_case("helloWorld"_fs);  // "hello-world"
auto constexpr k2 = to_kebab_case("HelloWorld");     // "hello-world"
auto constexpr k3 = to_kebab_case("hello_world"_fs); // "hello-world"

static_assert(k1.sv() == "hello-world");
static_assert(k2.sv() == "hello-world");
static_assert(k3.sv() == "hello-world");
```

## `url_encode`（URLエンコード）

文字列をURLエンコード（パーセントエンコーディング）します。RFC 3986 に準拠し、非予約文字（アルファベット、数字、`-`, `.`, `_`, `~`）以外の文字を `%XX` 形式に変換します。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

auto constexpr e1 = url_encode("Hello World!"_fs);  // "Hello%20World%21"
auto constexpr e2 = url_encode<"a b c"_fs>();      // NTTP版（正確なサイズ）

static_assert(e1.sv() == "Hello%20World%21");
static_assert(e2.sv() == "a%20b%20c");
```

## `url_decode`（URLデコード）

URLエンコードされた文字列をデコードします。`%XX` 形式を元の文字に変換し、`+` をスペースに変換します。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

auto constexpr d1 = url_decode("Hello%20World%21"_fs);  // "Hello World!"
auto constexpr d2 = url_decode("a+b+c"_fs);            // "a b c"

static_assert(d1.sv() == "Hello World!");
static_assert(d2.sv() == "a b c");
```

## `base64_encode`（Base64エンコード）

文字列を Base64 エンコードします。`FrozenString` と文字列リテラルの両方を受け取ります。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

auto constexpr e1 = base64_encode("Hello"_fs);      // "SGVsbG8="
auto constexpr e2 = base64_encode<"f"_fs>();       // NTTP版（正確なサイズ）

static_assert(e1.sv() == "SGVsbG8=");
static_assert(e2.sv() == "Zg==");
```

## `base64_decode`（Base64デコード）

Base64 エンコードされた文字列をデコードします。末尾グループが 4 文字未満のパディング無し入力にも対応します。パディング付き入力は末尾データ文字数に応じて `==`（データ2文字、データ長 mod 4 = 2）または `=`（データ3文字、mod 4 = 3）がちょうど必要です。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

auto constexpr d1 = base64_decode("SGVsbG8="_fs);    // "Hello"
auto constexpr d2 = base64_decode<"Zg=="_fs>();     // NTTP版（正確なサイズ）
auto constexpr d3 = base64_decode<"QUJDRA"_fs>();   // NTTP版・4の倍数でない入力

static_assert(d1.sv() == "Hello");
static_assert(d2.sv() == "f");
static_assert(d3.sv() == "ABCD");
```

パディングがデータ文字より長い入力（`"="`・`"=="`）、パディングが過不足な入力（`"Zg="`・`"Zg==="`）、4文字グループ末尾に余分なパディングが付いた入力（`"QUJDQ="`・`"QUJD=="`）、パディングの後にデータ文字が続く入力（`"AB=CD"`）はコンパイル時エラーになります。

## `html_encode` / `html_decode`（HTMLエンティティ変換）

HTML で特殊な意味を持つ文字をエンティティに変換・復元します。

- `html_encode(...)` : `& < > " '` を `&amp; &lt; &gt; &quot; &#39;` に変換します
- `html_decode(...)` : 上記の名前参照を元の文字に戻します
- 未知のエンティティはそのまま保持されます
- `FrozenString` と文字列リテラルの両方を受け取ります

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

auto constexpr e = html_encode("<hello> & \"world\""_fs);
// "&lt;hello&gt; &amp; &quot;world&quot;"

auto constexpr d = html_decode("&lt;hello&gt; &amp; &quot;world&quot;"_fs);
// "<hello> & \"world\""

// NTTP版
auto constexpr e2 = html_encode<"a<b"_fs>();
static_assert(e2.sv() == "a&lt;b");

auto constexpr d2 = html_decode<"a&lt;b"_fs>();
static_assert(d2.sv() == "a<b");
```

```cpp
// パイプ演算子
namespace fops = frozenchars::ops;
auto constexpr v = "<test>"_fs | fops::html_encode | fops::html_decode;
static_assert(v.sv() == "<test>");
```

## `escape_c` / `unescape_c`（C エスケープ変換）

`escape_c` は文字列を C エスケープシーケンスに変換し、`unescape_c` はその逆変換を行います。

`escape_c` が変換する対象:

- 制御文字 : `\a \b \f \n \r \t \v \0` と引用符 `\' \"`、バックスラッシュ `\\`
- その他の非表示文字・不正 UTF-8 バイト : `\xHH`（16 進大文字）
- 有効な UTF-8 シーケンス : 符号点に復号して `\uXXXX`（BMP）または `\UXXXXXXXX`（補助符号点）

`unescape_c` は上記に加えて `\xHH`（1〜2 桁）を復号します。不正な `\u`/`\U`（サロゲート・範囲外）は
そのまま保持します（NTTP 版はコンパイルエラーになります）。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

static_assert(escape_c("a\tb"_fs).sv() == "a\\tb");
static_assert(escape_c("あ"_fs).sv() == "\\u3042");
static_assert(escape_c("😀"_fs).sv() == "\\U0001F600");

static_assert(unescape_c("\\u3042"_fs).sv() == "あ");
static_assert(unescape_c("\\x41"_fs).sv() == "A");

// NTTP 版（コンパイル時のみ）
static_assert(escape_c<"a\tb"_fs>().sv() == "a\\tb");
static_assert(unescape_c<escape_c<"こんにちは"_fs>()>().sv() == "こんにちは");
```

## `json_escape` / `json_quoted`（JSON 文字列エスケープ）

`json_escape` は文字列を JSON 文字列リテラル用にエスケープし、`json_quoted` は
同じエスケープに前後の `"` を加えます（RFC 8259）。

変換対象:

- `"` → `\"`、`\` → `\\`
- `\b \f \n \r \t` → 対応する短縮エスケープ
- その他の U+0000..U+001F → `\u00XX`（16 進小文字）
- 非 ASCII の UTF-8 バイト列はそのまま通す（JSON は生の UTF-8 を許容）

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

static_assert(json_escape("say \"hi\""_fs).sv() == R"(say \"hi\")");
static_assert(json_escape("x\x01y"_fs).sv() == "x\\u0001y");
static_assert(json_escape("日本語"_fs).sv() == "日本語");

static_assert(json_quoted("say \"hi\""_fs).sv() == R"("say \"hi\"")");

// NTTP 版（コンパイル時のみ）はバッファ長が確定する
static_assert(json_escape<"a\nb"_fs>().size() == 4);
static_assert(json_quoted<"hi"_fs>().size() == 4);
```

```cpp
// パイプ演算子
namespace fops = frozenchars::ops;
auto constexpr v = "say \"hi\""_fs | fops::json_quoted;
static_assert(v.sv() == R"("say \"hi\"")");
```

## `minify_html` / `minify_xml` / `minify_json` / `minify_yaml` / `minify_sql` / `minify_cypher`（マークアップ / データ / クエリ 縮小）

HTML / XML / JSON / YAML / SQL / Cypher の各ソースをコンパイル時に縮小（minify）します。
すべて `consteval` で実行され、結果は `static_assert` でコンパイル時に検証できます。

- `minify_html(str, options = ...)` / `minify_xml(...)` : HTML/XML のマークアップを縮小します
   - `minify_markup_opt::remove_quotes` を立てると、`class="x"` のような属性値クォートが安全に取り除ける場合に削除されます（HTML のデフォルトで有効、XML では常に無効）
   - `minify_markup_opt::remove_end_tags` を立てると、HTML の `</li>` / `</p>` / `</thead>` など省略可能な終了タグが削除されます（`</p>` は直後がブロック要素・親の終了・入力終端のときだけ省略します。インライン要素やテキストが続く場合は DOM が変わるため残します）
   - 空白の扱い: ブロック要素・未知のタグ（XML 含む）に隣接する空白は削除し、`<b>` / `<span>` / `<a>` などインライン要素とテキストの間の空白は単語区切りとして 1 個残します。`<pre>` / `<textarea>` の内容は HTML では変更しません
   - `{{name}}` のようなテンプレート変数はインラインテキスト扱い、`{{#sec}}` / `{{/sec}}` / `{{!c}}` / `{{>p}}` は構造タグとして前後の空白を削除します
   - オプションは `|` で複数指定できます。HTML のデフォルトは `remove_quotes | remove_end_tags`、XML のデフォルトは `none` です
   - XML では HTML5 固有の最適化（void 要素・省略可能終了タグの除去、属性値の省略・クォート除去、`<style>` / `<script>` の特殊処理）を行わず、`<![CDATA[...]]>` をそのまま保持します
   - XML の混合コンテンツ（テキストと子要素の混在）では要素境界の空白を保持し、`xml:space="preserve"` の要素内容と `<pre>` の内容はそのまま保持します
   - `<style>` タグ内の CSS も HTML では自動的に minify します（コメント除去、空白詰め、`;` と `}` や `{` `:` `;` の前後の空白除去）
- `minify_json(str)` : JSON の文字列リテラル外から空白と `//` / `/* */` コメントを削除します
- `minify_yaml(str)` : YAML の値内・文字列リテラル内 `#` を残しつつ、行コメントとそれ以降の空白を削除します
- `minify_js(str)` : JavaScript のコメント・冗長な空白・ASI 上省略可能なセミコロンを除去します。テンプレート補間 `${...}` 内の文字列・正規表現・コメントを追跡し、入れ子は 16 段まで対応します（上限超過時は以降を未圧縮のまま出力）
- `minify_sql(str, options = ...)` : SQL の `--` / `/* */` コメントと冗長な空白を削除します
  - `minify_sql_opt::shorten_types` : `INTEGER` → `INT`、`BOOLEAN` → `BOOL` など型キーワードを短縮します（列名を壊さないようデフォルト OFF。指定した場合のみ有効）
  - `minify_sql_opt::remove_as` : `SELECT a AS b` の `AS` を省略します
  - `minify_sql_opt::simplify_join` : `INNER JOIN` を `JOIN` に簡略化します
  - 文字列リテラル（`'...'` / `"..."`）・バッククォート識別子・ブラケット識別子（`[ ... ]`）は内容を保持します
- `minify_cypher(input, output, output_size)` : Cypher クエリを実行時に固定バッファへ縮小します。書き込んだ長さを返します
  - `minify_cypher(input)` : Cypher クエリ文字列リテラルをコンパイル時に縮小し、`FrozenString<N>` 型を返します
  - 文字列リテラル（`'...'` / `"..."`）・バッククォート識別子（`` `...` ``）の内容はそのまま保持されます
  - `--` 行コメントと `/* */` ブロックコメントを削除します
  - 前後の空白や改行、連続する空白を 1 個に圧縮します。`MATCH (n)` のような `(` 直前、`)` 直後のスペースは削除します
  - 末尾の `;` は削除します（後続ステートメントの区切りには新しい空白を挿入します）
- `FrozenString` と文字列リテラルの両方を受け取ります。すべて `N` を含むバッファ長で動作します

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

// HTML: クォート除去 + 省略可能終了タグ除去（デフォルト）
auto constexpr html = minify_html(
  "<div class = \"x\"  >\n"
  "  <span>  hi  </span>\n"
  "  <!-- ignore -->\n"
  "</div>"_fs);
static_assert(html.sv() == "<div class=x><span> hi </span></div>"); // インライン要素内の空白は 1 個残る

// HTML: オプションを無効化（デフォルト動作を維持したいケース）
auto constexpr html_keep = minify_html(
  "<input value=\"x\">"_fs,
  minify_markup_opt::none);
static_assert(html_keep.sv() == "<input value=\"x\">");

// XML
auto constexpr xml = minify_xml(
  "<root>\n"
  "  <!-- comment -->\n"
  "  <item id = \"1\" > value </item>\n"
  "</root>"_fs);
static_assert(xml.sv() == "<root><item id=\"1\">value</item></root>");

// XML: CDATA はそのまま保持
auto constexpr xml_cdata = minify_xml(
  "<root><![CDATA[  a < b  ]]></root>"_fs);
static_assert(xml_cdata.sv() == "<root><![CDATA[  a < b  ]]></root>");

// JSON（文字列リテラル内・コメントは別扱い）
auto constexpr minified_json = minify_json(
  "{\n"
  "  \"k\": \"a b\",\n"
  "  \"n\": 1, // comment\n"
  "  \"x\": true\n"
  "}"_fs);
static_assert(minified_json.sv() == "{\"k\":\"a b\",\"n\":1,\"x\":true}");

// YAML（# が行コメント。文字列リテラル内 / 値内の # は残す）
auto constexpr yaml = minify_yaml(
  "key: value   # comment\n"
  "list:\n"
  "  - one  \n"
  "  - \"two # keep\"   # drop\n"
  "\n"_fs);
static_assert(yaml.sv() == "key: value\nlist:\n  - one\n  - \"two # keep\"\n");

// SQL: shorten_types を指定した場合のみ型も短縮（デフォルト OFF）
auto constexpr sql = minify_sql(
  "SELECT  a,  b  -- comment\n"
  "FROM  tbl\n"
  "WHERE  c = 'x  y'  AND d = 1 ;"_fs);
static_assert(sql.sv() == "SELECT a,b FROM tbl WHERE c='x  y' AND d=1;");

auto constexpr sql_type = minify_sql(
  "SELECT  INTEGER,  BOOLEAN  FROM  tbl\n"
  "WHERE  col :: text = 'x'"_fs,
  minify_sql_opt::shorten_types);
static_assert(sql_type.sv() == "SELECT INT,BOOL FROM tbl WHERE col::text='x'");

// SQL: AS 省略 + INNER JOIN 簡略化
auto constexpr sql_join = minify_sql(
  "SELECT a.id INNER JOIN users AS a ON a.id = b.id"_fs,
  minify_sql_opt::remove_as | minify_sql_opt::simplify_join);
static_assert(sql_join.sv() == "SELECT a.id JOIN users a ON a.id=b.id");
```

`has_flag(options, flag)` で各フラグの有無を判定できます。

```cpp
static_assert(has_flag(
  minify_markup_opt::remove_quotes | minify_markup_opt::remove_end_tags,
  minify_markup_opt::remove_quotes));
```

なお、`minify_cypher` は `include/frozenchars/minify.hpp` で提供され、アンブレラ `frozenchars.hpp` から利用できます。

```cpp
#include "frozenchars/minify.hpp"
using namespace frozenchars;

// ')' の直前の空白は残る（意味が変わるので削除しない）
auto constexpr q = minify_cypher(
  "MATCH (n) // comment\n"
  "RETURN n;");
static_assert(q.sv() == "MATCH(n) RETURN n");

// 文字列リテラル内の // や /* */ は削除しない
auto constexpr s = minify_cypher("RETURN '//not a comment'");
static_assert(s.sv() == "RETURN '//not a comment'");

// バッククォート識別子内の // は削除しない
auto constexpr b = minify_cypher("MATCH (`my node`) RETURN `my node`");
static_assert(b.sv() == "MATCH(`my node`) RETURN `my node`");

// 実行時バッファ版
char buf[64];
auto const* input = "MATCH (n) RETURN n";
auto const len = minify_cypher(input, buf, sizeof(buf));
// len = 17, buf = "MATCH(n) RETURN n\0"
```

## `json::compress` / `json::decompress` / `json::crush` / `json::uncrush`（JSON 構造圧縮と復元）

> [!WARNING]
> この節の JSON 圧縮・クラッシュ API（`json::compress` / `json::decompress` / `json::crush` / `json::uncrush` / `json::crush_compress`）は **deprecated** です。
> JSON 圧縮・クラッシュ実装は [yase-json](https://github.com/toge/yase-json) へ移管しました（[v0.0.1](https://github.com/toge/yase-json/releases/tag/v0.0.1)）。
> frozenchars の実装は 0.11.0 で削除予定です。
> 移管先の対応 API はコンパイル時版が `yase_json::ct::compress` / `ct::decompress` / `ct::crush` / `ct::uncrush`、実行時版が `yase_json::try_compress` / `try_decompress` / `try_crush` / `try_uncrush` です。
> `json::crush_compress` は `yase_json::ct::compress` と `yase_json::ct::crush` の組み合わせ、実行時版は `yase_json::pipeline::try_compress_and_crush` に対応します。

JSON 文字列をコンパイル時に圧縮し、復元（デコード）できます。いずれも `consteval` で、
`#include "frozenchars/json/compress.hpp"` / `#include "frozenchars/json/crush.hpp"` から利用します。

- `json::compress(str)` : JSON をパースし、重複する値を `values` テーブルと `root` 参照に
  置き換えた**有効な JSON** に構造圧縮します。数値は原文（小数・指数含む）を保持し、
  文字列のクォート・エスケープも壊しません。
- `json::decompress(str)` : `compress` の結果を元の JSON テキストへ復元します。
  意味的に同一の JSON を生成します（空白は正規化されます）。
- `json::crush(str)` : UTF-16 変換・構造文字の置換・繰り返し部分文字列の辞書圧縮を
  行い、末尾に `_` を付けた 1 バイナリ文字列へ圧縮します。
- `json::uncrush(str)` : `crush` の結果をバイト完全に復元します。

```cpp
#include "frozenchars/literals.hpp"
#include "frozenchars/json/compress.hpp"
#include "frozenchars/json/crush.hpp"
using namespace frozenchars::literals;

// 構造圧縮 → 復元（意味的に同一）
constexpr auto compressed = frozenchars::json::compress<
  R"([{"name":"item","val":1},{"name":"item","val":1}])"_fs>();
static_assert(frozenchars::json::validate_json(compressed.sv()));  // 出力は有効な JSON
static_assert(frozenchars::json::decompress<compressed>().sv()
  == R"([{"name":"item","val":1},{"name":"item","val":1}])");

// 小数・型も保持される
constexpr auto nums = frozenchars::json::decompress<
  frozenchars::json::compress<R"({"x":1.5,"s":"1"})"_fs>()>();
static_assert(nums.sv() == R"({"x":1.5,"s":"1"})");

// crush → uncrush（バイト完全）
constexpr auto crushed = frozenchars::json::crush<
  R"({"a":"value","b":"value","c":"value"})"_fs>();
static_assert(frozenchars::json::uncrush<crushed>().sv()
  == R"({"a":"value","b":"value","c":"value"})");
```

`json::crush_compress(str)` は `compress` → `crush` を連続適用するパイプラインです。
復元は `decompress` ∘ `uncrush` の合成で行います。

## `minify_lua`（Lua / Luau 縮小）

Lua / Luau のソースをコンパイル時に縮小します。コメント・空行・不要な空白を除去し、識別子間などトークン境界に必要な空白のみを残します。すべて `consteval` で実行され、`static_assert` で検証できます。

- `minify_lua(str, options = minify_lua_opt::none)` : Lua/Luau ソースを縮小します
  - `--` 行コメントと `--[[ ... ]]` / `--[==[ ... ]==]` 長括弧コメントを除去します
  - `[[ ... ]]` / `[=[ ... ]=]` 長文字列は内容をそのまま保持します（`local s = [[ -- not a comment ]]` は壊れません）
  - `'...'` / `"..."` 短文字列内の `--` や `[[` は誤って削除しません
  - Luau のバッククォート補間文字列 `{...}` 内でも長括弧文字列・長括弧コメント・行コメントを追跡します（補間文字列の入れ子は 64 段まで対応）
  - `minify_lua_opt::keep_directives` を立てると、Luau の型チェックディレクティブ `--!strict` / `--!nonstrict` / `--!nocheck` / `--!lua` を保持します（既定では通常の `--` コメントと同様に除去）

> [!NOTE]
> Lua 5.2+ の「`--[[` で対応する `]]` が無い場合は行コメント扱い」という細則は採用せず、Luau セマンティクス（常に長括弧コメント扱い、閉じが無ければ EOF まで）に統一しています。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;
namespace fops = frozenchars::ops;

// 行コメントと不要な空白を除去
auto constexpr a = minify_lua("local x = 1  -- side\nlocal y = 2");
static_assert(a.sv() == "local x=1 local y=2");

// 長括弧コメントを除去（長文字列は保持）
auto constexpr b = minify_lua("s = [[ -- keep ]]  -- drop");
static_assert(b.sv() == "s=[[ -- keep ]]");

// ディレクティブを保持
auto constexpr c = minify_lua("--!strict\nlocal x = 1",
                              minify_lua_opt::keep_directives);
static_assert(c.sv() == "--!strict\nlocal x=1");

// パイプ演算子
auto constexpr d = "--!nonstrict\nlocal x"_fs | fops::minify_lua;
```

## `linebreak`（改行表現の相互変換）

HTML の `<br>` タグ、リテラル表記の `\n`、実際の改行コード (LF) の3つを相互変換します。

- `linebreak<From, To>(...)` : 指定したフォーマット間で変換します
- `br_to_nl`, `nl_to_br` などの便利エイリアスも提供しています
- `FrozenString` と文字列リテラルの両方を受け取ります

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

// <br> → 実改行
auto constexpr n = fops::br_to_nl("line1<br>line2<br>line3"_fs);
// "line1\nline2\nline3"

// 実改行 → <br>
auto constexpr h = fops::nl_to_br("line1\nline2\nline3"_fs);
// "line1<br>line2<br>line3"

// リテラル \n → 実改行
auto constexpr u = fops::esc_n_to_nl(R"(hello\nworld)"_fs);
// "hello\nworld"
```

```cpp
// パイプ演算子
namespace fops = frozenchars::ops;
auto constexpr v = "a<br>b"_fs | fops::br_to_nl | fops::nl_to_br;
static_assert(v.sv() == "a<br>b");
```

## `word_wrap`（ワードラップ）

文字列を指定された幅で折り返します。スペース区切りで単語を認識し、指定幅を超える前に改行を挿入します。
既存の改行は保持され、各行の先頭と末尾の余分な空白は削除されます。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

auto constexpr w = word_wrap("the quick brown fox jumps over the lazy dog", 10);
// "the quick\nbrown fox\njumps over\nthe lazy\ndog"

static_assert(word_wrap("hello world", 80).sv() == "hello world");

// 既存の改行は保持
auto constexpr w2 = word_wrap("hello\nworld foo bar", 10);
// "hello\nworld foo\nbar"
```

```cpp
// パイプ演算子
namespace fops = frozenchars::ops;
auto constexpr w = "hello world foo"_fs | fops::word_wrap(8);
// "hello\nworld\nfoo"
```

## `indent` / `dedent`（行頭インデント追加・削除）

`indent<Width, Char>(str)` は各行の先頭に指定文字を指定個数付与します。
空行はインデントしません。デフォルトのインデント文字はタブ (`'\t'`) です。

`dedent(str)` は全行の先頭に共通する空白文字を最大限削除します。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

// indent: 各行にタブ1つを付与
static_assert(("a\nb"_fs | ops::indent<1>).sv() == "\ta\n\tb");

// indent: カスタム文字
static_assert(("a\nb"_fs | ops::indent<1, ' '>).sv() == " a\n b");

// dedent: 共通先頭空白を削除
static_assert(dedent("  hello\n  world"_fs).sv() == "hello\nworld");
static_assert(dedent("  hello\n    indented"_fs).sv() == "hello\n  indented");
```

## `levenshtein_distance` / `lcp`（編集距離・最長共通接頭辞）

`levenshtein_distance` は 2 つの文字列間の編集距離（挿入・削除・置換の最小回数）を返します。
コマンドラインの誤字サジェスト（`"git comit"` → `"git commit"`）などに利用できます。

`lcp` は複数の文字列に共通する最長共通接頭辞（Longest Common Prefix）を抽出します。
空パックは空文字列、単一要素はその文字列自身を返します。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

// NTTP 版（コンパイル時）
static_assert(levenshtein_distance<"kitten"_fs, "sitting"_fs>() == 3);
static_assert(levenshtein_distance<"git comit"_fs, "git commit"_fs>() == 1);

// 引数版（FrozenString）
static_assert(levenshtein_distance("abc"_fs, "abc"_fs) == 0);

// 混合版: 片方 NTTP・片方実行時
//   小さい NTTP はスタック配列（ヒープ確保なし）で高速に計算し、
//   NTTP が第 2 テンプレート引数 StackCap（デフォルト detail::k_levenshtein_stack_cap = 2048）を
//   超えるとスタックオーバーフロー防止のため実行時版（std::vector、ヒープ確保）へ自動フォールバックする。
static_assert(levenshtein_distance<"commit"_fs>(std::string_view{"comit"}) == 1);
// 小さな NTTP でも StackCap を下げればヒープ版を強制できる
static_assert(levenshtein_distance<"commit"_fs, 4>(std::string_view{"comit"}) == 1);

// 実行時 string_view 版
auto d = levenshtein_distance(std::string_view{"comit"}, std::string_view{"commit"});  // == 1

// 最長共通接頭辞
static_assert(lcp<"kitten"_fs, "kitchen"_fs>().sv() == "kit");
static_assert(lcp<>().sv() == "");
```

### CLI 誤字サジェスト（`suggest`）

コンパイル時既知の候補文字列の中から、実行時入力に最も近いものを返します。
候補は NTTP なので長さがコンパイル時既知となり、距離の下限（|長さ差|）による枝刈りで
無関係な候補の DP 計算をスキップします。距離が `max_distance` を超える候補は返しません。

```cpp
#include "frozenchars.hpp"
#include <iostream>
#include <optional>
#include <string_view>

int main(int argc, char** argv) {
  using namespace frozenchars;
  if (argc < 2) return 0;
  // argv[1] が "comit" の場合
  auto const input = std::string_view{argv[1]};
  if (auto const s = suggest<"commit", "status", "checkout", "branch", "rebase">(input, 2)) {
    std::cout << "Did you mean '" << *s << "'?\n";  // → "Did you mean 'commit'?"
  }
}
```

候補が空・距離が閾値を超える場合は `std::nullopt` を返します。同距離の候補は宣言順で最初のものを返します。

## 文字種判定述語（`is_alpha` / `is_digit` / ...）

ASCII 文字の分類を行う constexpr 関数です。パイプ演算子の `Pred` テンプレート引数などに利用できます。

| 関数 | 判定内容 |
|------|----------|
| `is_upper(c)` | 英大文字（`A`-`Z`） |
| `is_lower(c)` | 英小文字（`a`-`z`） |
| `is_alpha(c)` | 英字 |
| `is_digit(c)` | 10進数字（`0`-`9`） |
| `is_alnum(c)` | 英数字 |
| `is_xdigit(c)` | 16進数字（`0`-`9`, `a`-`f`, `A`-`F`） |
| `is_cntrl(c)` | 制御文字（0x00-0x1F, 0x7F） |
| `is_graph(c)` | 表示可能文字（スペース以外） |
| `is_print(c)` | 表示可能文字（スペース含む） |
| `is_punct(c)` | 句読点 |
| `is_blank(c)` | 空白（スペースまたはタブ） |
| `is_space(c)` | ASCII空白文字 |

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;

static_assert(is_alpha('A'));
static_assert(is_digit('5'));
static_assert(is_alnum('z'));
static_assert(is_xdigit('F'));
static_assert(is_space(' '));
static_assert(is_blank('\t'));
static_assert(is_punct('!'));
```

## `utf8_length`（UTF-8 コードポイント数）

UTF-8 エンコードされた文字列のコードポイント数を計算します。不正なバイト列は1バイトを1コードポイントとしてカウントします（フェイルソフト）。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

auto constexpr len1 = utf8_length("Hello"_fs);            // 5
auto constexpr len2 = utf8_length("Hello 世界"_fs);        // 8
auto constexpr len3 = utf8_length("");                     // 0
auto constexpr len4 = utf8_length("\xC3\xA9");            // 1（é）

// NTTP版
auto constexpr len5 = utf8_length<"Hello"_fs>();           // 5
```

## `utf8_to_codepoints` / `codepoints_to_utf8` / `is_valid_utf8`（UTF-8 ↔ Unicode 符号点配列）

UTF-8 文字列と Unicode 符号点（`char32_t`）配列を相互変換します。`constexpr`（`consteval` でも可）で評価され、`static_assert` で検証できます。

- `utf8_to_codepoints(str)` : UTF-8 文字列を `std::array<char32_t, N>` に変換します。`N` は入力のバッファ長（終端含む）で、符号点数はバイト長以下なので必ず収まります。未使用要素は `U'\0'` で埋められます。
- `utf8_to_codepoints(str, count)` : 同上に加え、有効な符号点数 `count` を返します。
- `utf8_to_codepoints<Str>()` : NTTP版（`_fs` リテラルをテンプレート引数に渡す）。
- `is_valid_utf8(str)` : 有効な UTF-8 かを判定します。オーバーロング・サロゲート・U+10FFFF 超え・不正継続バイト・途中で切れたシーケンスを不正とします。
- `try_utf8_to_codepoints(str, count, ok)` : 変換と同時に `ok = is_valid_utf8(str)` を返します。不正でも配列はフェイルソフトで埋められますが `ok` は `false` になります。
- `utf8_to_codepoints_strict<Str>()` : NTTP の厳密版。不正な UTF-8 が含まれるとコンパイルエラー（`static_assert`）になります。
- `codepoints_to_utf8(arr, count)` : `std::array<char32_t, N>`（または `char32_t[N]`）の先頭 `count` 個を UTF-8 文字列 `FrozenString<N*4+1>` に変換します。サロゲート（U+D800〜U+DFFF）や U+10FFFF 超の符号点は不正として拒否します（定数評価中はコンパイルエラー、実行時は precondition failed で abort）。
- `codepoint_to_utf8<Codepoint>()` : 有効なスカラー値の整数を NTTP で受け取り UTF-8 文字列を返します。整数以外（浮動小数点など）や `bool` は制約違反、サロゲート・範囲外はコンパイルエラーになります。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

// 基本（FrozenString）
constexpr auto s = "aあ😀"_fs;  // 1 + 3 + 4 バイト、3符号点
constexpr auto arr = utf8_to_codepoints(s);
static_assert(arr[0] == U'a' && arr[1] == U'\u3042' && arr[2] == U'\U0001F600');
static_assert(arr[0] == U'a');
static_assert(std::is_same_v<decltype(arr)::value_type, char32_t>);

// 符号点数を取得
constexpr size_t n = [] {
  constexpr auto inner = "aあ😀"_fs;
  size_t c = 0;
  auto a = utf8_to_codepoints(inner, c);
  (void)a;
  return c;
}();
static_assert(n == 3);

// 文字列リテラル版
constexpr auto arr2 = utf8_to_codepoints("hi");
static_assert(arr2[0] == U'h' && arr2[1] == U'i');

// NTTP版
constexpr auto arr3 = utf8_to_codepoints<"aあ"_fs>();
static_assert(arr3[1] == U'\u3042');

// 検証
static_assert(is_valid_utf8("hello"_fs));
static_assert(!is_valid_utf8("\xFF"_fs));
static_assert(is_valid_utf8<""_fs>());
static_assert(!is_valid_utf8<"\xC0\x80"_fs>());  // オーバーロング
static_assert(!is_valid_utf8<"\xED\xA0\x80"_fs>());  // サロゲート
static_assert(!is_valid_utf8<"\xF4\x90\x80\x80"_fs>());  // U+110000 超え

// エラー検出（try）
constexpr auto ok = [] {
  size_t c = 0; bool ok = false;
  auto a = try_utf8_to_codepoints("あ"_fs, c, ok);
  return ok && c == 1 && a[0] == U'\u3042';
}();
static_assert(ok);
constexpr auto bad = [] {
  size_t c = 0; bool ok = true;
  auto a = try_utf8_to_codepoints("\xFF"_fs, c, ok);
  (void)a; (void)c;
  return !ok;
}();
static_assert(bad);

// 厳密版（不正ならコンパイルエラー）
constexpr auto strict = utf8_to_codepoints_strict<"hello"_fs>();
static_assert(strict[0] == U'h');
// constexpr auto bad_strict = utf8_to_codepoints_strict<"\xFF"_fs>(); // コンパイルエラー

// 逆変換（符号点配列 → UTF-8 文字列）
constexpr std::array<char32_t, 3> src{U'a', U'\u3042', U'\U0001F600'};
constexpr auto back = codepoints_to_utf8(src, 3);
static_assert(back.sv() == "aあ😀");

// C配列版
constexpr char32_t cs[] = {U'a', U'\u3042'};
constexpr auto back2 = codepoints_to_utf8(cs, 2);
static_assert(back2.sv() == "aあ");

// round-trip
constexpr auto rt = [] {
  constexpr auto inner = "aあ😀"_fs;
  size_t c = 0;
  auto a = utf8_to_codepoints(inner, c);
  return codepoints_to_utf8(a, c);
}();
static_assert(rt.sv() == "aあ😀");
```

`is_valid_utf8` は `detail::is_valid_utf8_string` を用いた厳密検証で、既存の `utf8_length` のフェイルソフトとは異なり不正を検出できます（`utf8_length` は不正バイトを 1 符号点として数えます）。

## `make_querystring`（クエリ文字列生成）

キーと値のペアからURLクエリ文字列を生成します。`FrozenString` と文字列リテラルの両方を受け取ります。
引数は「キー・値の Freezable 2 個組」または「要素数 2 のタプルライク型（FreezablePair）」の並びで、
複数のペア、複数のタプル、両者の混在も受け付けます。単体の `std::tuple` はキーと値を交互に並べたタプルとして展開されます。
`std::array<char, N>` のような文字列として freeze 可能な型はタプル扱いではなくキー・値として扱います。
奇数個のキー・値や単独の Freezable など、ペアにならない引数はコンパイルエラーになります。
値はURLエンコードされます。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

auto constexpr q = make_querystring("name", "Alice & Bob");  // "name=Alice%20%26%20Bob"
static_assert(q.sv() == "?name=Alice%20%26%20Bob");

auto constexpr q2 = make_querystring(std::tuple{"name", "Alice & Bob"});
static_assert(q2.sv() == "?name=Alice%20%26%20Bob");
```

## `path::dirname` / `basename` / `extension` / `stem` / `join`（パス文字列操作）

`frozenchars::path` 名前空間に、POSIX パス文字列を操作するコンパイル時関数を提供します。
Windows のバックスラッシュ区切りには対応していません。

- `dirname(path_str)` : 親ディレクトリ部分を返します（`/` が無ければ `.`、末尾の `/` は無視）。
- `basename(path_str)` : 末尾のファイル名部分を返します（末尾の `/` は無視、`/` のみのパスは `/`）。
- `extension(path_str)` : 拡張子（最後の `.` 以降）を返します。ドットファイルの先頭 `.` は無視されます。`.` と `..` は拡張子なしとして空文字列を返します。
- `stem(path_str)` : 拡張子を除いたファイル名を返します（`basename` と同じく末尾の `/` は無視し、`/` のみのパスは `/`）。`.` と `..` はそのまま返します。
- `join(parts...)` : 複数のパス要素を `/` で結合します。連続する `/` は 1 個に正規化し、絶対パスが渡されると先行要素を破棄します。戻り値のバッファ長は引数サイズから算出します。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;
using namespace frozenchars::path;

static_assert(dirname("/usr/bin/gcc"_fs).sv() == "/usr/bin");
static_assert(basename("/usr/bin/gcc"_fs).sv() == "gcc");
static_assert(extension("archive.tar.gz"_fs).sv() == ".gz");
static_assert(stem("archive.tar.gz"_fs).sv() == "archive.tar");
static_assert(join("usr"_fs, "local"_fs, "bin"_fs).sv() == "usr/local/bin");
static_assert(join("/usr"_fs, "bin"_fs).sv() == "/usr/bin");
static_assert(join("a///"_fs, "b"_fs).sv() == "a/b");
static_assert(basename("a/b/"_fs).sv() == "b");
```

## マルチライン文字列の処理

複数行を含む文字列（`\n` で区切られた文字列）に対して、行単位での加工を行うスタンドアロン関数です。`FrozenString` と文字列リテラルの両方を受け取ります。

- `remove_leading_spaces(str, n)` : 各行の先頭から最大 `n` 個の空白を削除します（`n = 0` ですべて削除）。
- `remove_comment_lines(str, comment_seq = "#")` : 指定した文字列で始まる行を削除します。
- `remove_comments(str, comment_seq = "#")` : 指定した文字列を含めて行末までを削除します（直前の空白は残ります）。
- `remove_trailing_spaces(str, n)` : 各行の末尾から最大 `n` 個の連続した半角スペースを削除します（`n = 0` ですべて削除）。
- `join_lines(str)` : すべての行を結合します。結合部分にスペースがない場合は自動的に 1 つ挿入します。
- `trim_trailing_spaces(str)` : 各行の末尾の空白（スペース、タブなど）を削除します。
- `remove_empty_lines(str)` : 空行（改行のみの行）を削除します。

`remove_trailing_spaces` は半角スペースのみを対象にし、`trim_trailing_spaces` はスペース・タブなどの空白文字全般を対象にします。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

auto constexpr src = "  line1\n##comment\n  line2    # inline comment\n\nline3"_fs;

// 先頭の空白を2つ削除
auto constexpr r1 = remove_leading_spaces(src, 2);
// "line1\n##comment\nline2    # inline comment\n\nline3"

// コメント行（## で始まる行）を削除
auto constexpr r2 = remove_comment_lines(src, "##");
// "  line1\n  line2    # inline comment\n\nline3"

// インラインコメント（# 以降）を削除（直前の空白は残る）
auto constexpr r3 = remove_comments(src, "#");
// "  line1\n##comment\n  line2    \n\nline3"

// 行末の連続スペースを削除
auto constexpr r4 = remove_trailing_spaces(r3);
// "  line1\n##comment\n  line2\n\nline3"

// 行を結合（スペース補完あり）
auto constexpr r5 = join_lines("line1\nline2"_fs);
// "line1 line2"

// 末尾の空白を削除
auto constexpr r6 = trim_trailing_spaces("line1  \nline2 \n"_fs);
// "line1\nline2\n"

// 空行を削除
auto constexpr r7 = remove_empty_lines("line1\n\nline2"_fs);
// "line1\nline2"
```

## パイプ演算子で文字列ヘルパーをつなぐ

パイプ演算子を使うと、文字列ヘルパーを左から右へ読み下せる形で連結できます。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars::literals;
namespace fops = frozenchars::ops;

auto constexpr value = "  abcdef  "_fs | fops::trim | fops::toupper | fops::substr(0, 3);
static_assert(value.sv() == "ABC");
```

スタンドアロン関数 `frozenchars::trim(...)` や `frozenchars::toupper(...)` も引き続き使えます。
`frozenchars::ops::toupper` / `tolower` は、環境によっては C ライブラリの `::toupper` / `::tolower` と
名前が衝突しうるため、README の例では `namespace fops = frozenchars::ops;` のようなエイリアス経由で
アダプタを修飾して使う形を推奨します。

### `_fs` リテラルなしのパイプ

パイプ演算子の左辺は `FrozenString` だけでなく `const char[N]` 文字列リテラルも直接受け付けます。

```cpp
auto constexpr v = "  abcdef  " | fops::trim | fops::toupper | fops::substr(0, 3);
// v.sv() == "ABC"
```

`_fs` リテラルを省略できるため、`#include "frozenchars.hpp"` だけで即座にパイプ処理を記述できます。

## `frozen_format`（コンパイル時フォーマット）

`frozen_format<"format string"_fs>(args...)` は `std::format` 互換の構文でコンパイル時に文字列を生成します。
戻り値は `FrozenString<4096>`（固定最大バッファ、`.sv()` で実際の内容を取得）。

> **NOTE**: 独自拡張として、ゼロフラグに続く先頭ゼロ付きの幅指定（例: `"{:005d}"` → `"00042"`）を受理します。
> `std::format` ではこの書式はエラーとなるため、厳密な標準準拠が必要な場合は `frozen_std_format` を利用してください。
> 幅がすべて `'0'` の指定（例: `"{:00d}"`）はコンパイルエラーになります。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

// 基本置換
constexpr auto msg1 = frozen_format<"The answer is {}."_fs>(42);
// msg1.sv() == "The answer is 42."

// 16進数・ゼロ埋め
constexpr auto msg2 = frozen_format<"Hex: {:08X}"_fs>(0xABCD);
// msg2.sv() == "Hex: 0000ABCD"

// 左寄せ / 右寄せ
constexpr auto msg3 = frozen_format<"{:<10}|{:>10}"_fs>("left", "right");
// msg3.sv() == "left      |     right"

// 浮動小数点・精度指定
constexpr auto msg4 = frozen_format<"Pi = {:.5f}"_fs>(3.1415926535);
// msg4.sv() == "Pi = 3.14159"

// 符号制御
constexpr auto msg5 = frozen_format<"{:+} {:+}"_fs>(1, -1);
// msg5.sv() == "+1 -1"
```

### `frozen_std_format`（`std::format` 委譲版）

`frozen_std_format<"..."_fs>(args...)` は C++23 の `__cpp_lib_constexpr_format` 有効時に
`std::format` を直接呼び出す薄いラッパです。`frozen_format` と同じくコンパイル時評価され、
戻り値の型は `FrozenString<Capacity>`（容量は `frozen_format` と同じデフォルト 4096）です。
`frozen_format` の独自仕様と `std::format` の差異が問題になる場合に利用してください。

### 対応フォーマット指定

| 指定 | 例 | 説明 |
|------|-----|------|
| `{}` | `frozen_format<"{}"_fs>(42)` | デフォルト形式 |
| `{:d}` | 同上 | 10進整数 |
| `{:x}` / `{:X}` | `frozen_format<"{:x}"_fs>(255)` → `ff` / `FF` | 16進小文字 / 大文字 |
| `{:o}` | `frozen_format<"{:o}"_fs>(8)` → `10` | 8進数 |
| `{:b}` / `{:B}` | `frozen_format<"{:b}"_fs>(3)` → `11` / `11` | 2進数 |
| `{:f}` / `{:F}` | `frozen_format<"{:.2f}"_fs>(3.14)` | 固定小数点 |
| `{:e}` / `{:E}` | `frozen_format<"{:e}"_fs>(100.0)` → `1.000000e+02` | 科学計数法 |
| `{:g}` / `{:G}` | 同上 / デフォルト | 自動選択（固定 or 科学） |
| `{:+}` / `{: }` / `{:-}` | 符号制御 | 常時符号 / 空白 / 負のみ |
| `{:<}` / `{:>}` / `{:^}` | `frozen_format<"{:<5}"_fs>(42)` → `42   ` | 左 / 右 / 中央寄せ |
| `{:s}` | `frozen_format<"{:s}"_fs>("hello")` | 文字列 |
| `{:c}` | `frozen_format<"{:c}"_fs>("hello")` → `h` | 文字（または文字列の先頭 1 文字） |
| `{:.5}` | `frozen_format<"{:.5}"_fs>("hello!")` → `hello` | 文字列切り詰め |
| `{:08}` | `frozen_format<"{:08}"_fs>(42)` → `00000042` | ゼロ埋め（整数） |
| `{{` / `}}` | `frozen_format<"{{}}"_fs>()` → `{}` | エスケープ |

コンパイル時にフォーマット文字列の整合性も検証されます（フィールド数不一致・括弧不一致・未対応の型指定子や引数型との不一致・`:` の欠落・空の精度指定はコンパイルエラー）。

## `freeze` 対応型一覧

`freeze` はオーバーロードで入力型ごとに処理されます。主な対応は以下です。

| 分類                        | 対応型                                                                         | 例                                | `constexpr` のまま実現可否                          | 備考                                 |
| --------------------------- | ------------------------------------------------------------------------------ | --------------------------------- | --------------------------------------------------- | ------------------------------------ |
| 文字列リテラル / char 配列  | `char const (&)[N]`（mutable な `char (&)[N]` を含む）                         | `freeze("hello")`            | ✅ 可                                               | `FrozenString<N>` を返し、`length` は `N - 1`。末尾要素を終端とみなす NUL 終端前提（埋め込み `'\0'` も長さに含む） |
| signed/unsigned char 配列   | `signed char const (&)[N]`, `unsigned char const (&)[N]`（mutable 配列を含む） | `freeze(uarr)`               | ✅ 可                                               | `FrozenString<N>` を返し、`length` は `N - 1`。末尾要素を終端とみなす NUL 終端前提（埋め込み `0` も長さに含む） |
| `FrozenString<N>`           | `FrozenString<N>`                                                              | `freeze(fs)`                 | ✅ 可（実行時も可）                                 | そのまま返します                     |
| C文字列ポインタ             | `char const*`, `char*`                                                         | `freeze(ptr)`                | ⚠️ 条件付き可（ポインタ値と参照先が定数評価可能） | `nullptr` は空文字                   |
| 符号付き/なしバイトポインタ | `signed char const*`, `signed char*`, `unsigned char const*`, `unsigned char*` | `freeze(uptr)`               | ⚠️ 条件付き可（ポインタ値と参照先が定数評価可能） | 値 `0` を終端として扱います          |
| `span`                      | `std::span<char/signed char/unsigned char/std::byte>`（const 含む）            | `freeze(std::span{buf})`     | ⚠️ 条件付き可（`span` と参照先が定数評価可能）    | 値 `0` までを文字列化                |
| `array`                     | `std::array<char/signed char/unsigned char/std::byte, N>`                      | `freeze(arr)`                | ✅ 可（`constexpr std::array` の場合）              | `span` 版へ委譲                      |
| `vector`                    | `std::vector<char/signed char/unsigned char/std::byte>`                        | `freeze(vec)`                | ❌ ランタイム向け                                   | `span` 版へ委譲                      |
| 数値（2進）                 | `Bin`                                                                          | `freeze(Bin(255))`           | ✅ 可                                               | `"11111111"`                             |
| 数値（8進）                 | `Oct`                                                                          | `freeze(Oct(255))`           | ✅ 可                                               | `"377"`                             |
| 真偽値                      | `bool`                                                                         | `freeze(true)`               | ✅ 可                                               | `"true"` / `"false"`                 |
| 数値（10進）                | 整数型 (`Integral`)                                                            | `freeze(42)`                 | ✅ 可                                               | `"42"`                               |
| 数値（16進）                | `Hex`                                                                          | `freeze(Hex(255))`           | ✅ 可                                               | `"ff"`                               |
| 浮動小数点                  | `Precision`, `FloatingPoint`                                                   | `freeze(Precision(3.14, 2))` | ✅ 可                                               | `FloatingPoint` はデフォルト精度 `2` |
| 文字列ビュー変換可能型      | `std::is_convertible_v<T, std::string_view>` を満たす型                        | `freeze(std::string("abc"))` | ⚠️ 条件付き可（変換元が定数評価可能な場合）       | 上記の専用オーバーロードが優先       |

> 補足: `std::vector` は C++20 以降メンバ関数が `constexpr` 化されていますが、動的確保メモリを同一評価内で解放する制約があるため、実質ランタイム利用になるはずです。

### 早見表（入力型 → 生成される最大文字数）

| 入力カテゴリ                                                                                     | 返却型              | 最大文字数（終端を除く） | 終端規則                     | `constexpr` のまま実現可否                    |
| ------------------------------------------------------------------------------------------------ | ------------------- | -----------------------: | ---------------------------- | --------------------------------------------- |
| C 配列 `char` / `signed char` / `unsigned char` の `(&)[N]`（文字列リテラル・mutable 配列を含む） | `FrozenString<N>`   |                  `N - 1` | 配列長ベース（末尾要素を終端とみなす NUL 終端前提、埋め込み `0` も含む） | ✅ 可                                         |
| ポインタ / `span` / `std::array` / `vector`（`char` / `signed char` / `unsigned char` / `std::byte`） | `FrozenString<257>` |                    `256` | 先頭から `0` 値まで          | ⚠️ 条件付き可（`vector` は実質ランタイム）  |
| 整数型 (`Integral`)                                                                              | `FrozenString<21>`  |                     `20` | 数値変換結果の長さ           | ✅ 可                                         |
| `Bin`                                                                                            | `FrozenString<65>`  |                     `64` | 数値変換結果の長さ           | ✅ 可                                         |
| `Oct`                                                                                            | `FrozenString<23>`  |                     `22` | 数値変換結果の長さ           | ✅ 可                                         |
| `Hex`                                                                                            | `FrozenString<17>`  |                     `16` | 数値変換結果の長さ           | ✅ 可                                         |
| `Precision` / `FloatingPoint`                                                                    | `FrozenString<49>`  |                     `48` | 数値変換結果の長さ           | ✅ 可                                         |
| `std::string_view` 変換可能型（汎用オーバーロード）                                              | `FrozenString<257>` |                    `256` | `string_view::size()` ベース | ⚠️ 条件付き可（変換元が定数評価可能な場合） |

> 補足: ポインタ / `span` / `std::array` / `vector` は、先頭から `0` 値までを文字列として扱います。C 配列（`char` / `signed char` / `unsigned char` の `(&)[N]`）はこれとは異なり、末尾要素を終端とみなす NUL 終端前提です。

### サンプル入力 → 出力（ミニ表）

| 入力コード                                              | 出力（`sv()`）         | メモ                          |
| ------------------------------------------------------- | ---------------------- | ----------------------------- |
| `freeze("abc")`                                    | `"abc"`                | 文字列リテラル                |
| `freeze(Bin(255))`                                 | `"11111111"`           | 16進タグ                      |
| `freeze(Oct(255))`                                 | `"377"`                | 16進タグ                      |
| `freeze(42)`                                       | `"42"`                 | 整数（10進）                  |
| `freeze(true)`                                     | `"true"`               | 真偽値                        |
| `freeze(Hex(255))`                                 | `"ff"`                 | 16進タグ                      |
| `freeze(Precision(3.14159, 2))`                    | `"3.14"`               | 精度指定                      |
| `freeze(std::string("hello"))`                     | `"hello"`              | `string_view` 変換可能型      |
| `freeze(ua)`（`unsigned char ua[3]={'a','b','c'}`） | `"ab"`                 | 終端なしは末尾要素が落ちる    |
| `freeze(ua)`（`unsigned char ua[4]={'a',0,'b',0}`） | 長さ 3（`"a\0b"`）     | 埋め込み `0` も長さに含む     |
| `freeze(std::array<char,5>{'a','b','\0','x','x'})` | `"ab"`                 | 0値で終端                     |
| `freeze(std::vector<char>(300, 'a'))`              | `"aaaa..."`（256文字） | 終端なしは 256 文字で切り詰め |
| `freeze(nullptr)`                                  | コンパイルエラー       |                               |

### 変換ルール（文字列系）

- C 配列（`char` / `signed char` / `unsigned char` の `(&)[N]`、文字列リテラル・mutable 配列を含む）は `FrozenString<N>` を返し、`length` は **`N - 1` 固定**
  - 末尾要素を終端とみなす **NUL 終端前提**（末尾要素の値は見ない）
  - 終端が無い配列では **末尾要素が落ちる**
  - 途中の埋め込み `0` では切り詰めず、`length = N - 1` に含める
- ポインタ/`span`/`std::array`/`vector` 系の変換先は内部的に `FrozenString<257>`（最大 256 文字 + 終端）
- ポインタ/`span`/`std::array`/`vector` 系は **0 値（`'\0'` / `std::byte{0}`）で終端**
- 終端が無い場合は **最大 256 文字で切り詰め**

### 非対応入力

- `freeze(nullptr)` は `= delete` されておりコンパイルエラーです
- 未対応型はフォールバック `= delete` によりコンパイルエラーになります

## よくある落とし穴

- `freeze(nullptr)` は **意図的に禁止** されています。
  `nullptr` をそのまま渡すと、削除されたオーバーロードが選ばれてコンパイルエラーになります。

- `char*` / `unsigned char*` / `signed char*` / `std::byte` 系は、**先頭の 0 値まで**を文字列として扱います。
  バッファ途中に `0` があると、そこで文字列が終わります。

- C 配列（`char` / `signed char` / `unsigned char` の `(&)[N]`）は **NUL 終端前提**です。
  末尾要素を終端とみなして `length = N - 1` とするため、終端の無い配列では末尾要素が黙って落ちます。
  途中の埋め込み `0` は切り詰めず `length` に含まれます。

- ポインタ / `span` / `std::array` / `vector` 系に終端が無い場合は、**最大 256 文字で切り詰め** られます。
  257 文字目以降を必要とする用途には向きません。

- `std::string` のような `std::string_view` 変換可能型は汎用オーバーロードで処理されますが、
  より専用のオーバーロード（例: 文字列リテラル、ポインタ系）がある場合はそちらが優先されます。

- `FrozenString::front()` / `back()` / `operator[]` は、**チェックなしの事前条件アクセス**です。
  空文字列（`length == 0`）への `front()` / `back()`、`length` 以上の添字での `operator[]`
  は `std::abort()` にもならず、**未定義動作**になります（`NDEBUG` の有無にも依存しません）。
  事前に `empty()` / `size()` を確認するか、`sv()` に変換して `std::string_view` の
  `front()` / `back()` / `at()` を使ってください。
  なお `frozen_map::operator[]` は別扱いで、キー未検出は定数評価ではコンパイルエラー、
  実行時（assert 有効ビルド）では `abort()` します。詳細は `frozen_map` の節を参照してください。

## FrozenStringの応用例

FrozenString を活用して「できるだけconstexprで処理させる」を目指した機能をいくつか用意しています。

### `to_sv`（`std::format` 連携）

`<format>` が利用可能な環境では、`FrozenString` を NTTP として使い、
`std::format` のコンパイル時チェックを活かしたフォーマットができます。

- `to_sv<Str>()`
  - `consteval` で NTTP の `FrozenString` を `std::string_view` として取り出す
  - 戻り値は NTTP のバッファを指す定数式となるため、`std::format_string`
    の consteval コンストラクタに直接渡せる
  - フォーマット文字列と引数型の不一致はコンパイル時エラーになる

```cpp
#include "frozenchars.hpp"
#include <string>

using namespace frozenchars;
using namespace frozenchars::literals;

auto s = std::format(frozenchars::to_sv<"id={} name={}"_fs>(), 42, std::string{"alice"});
// s == "id=42 name=alice"
```

> メモ: `std::format_string` はコンパイル時定数として解釈可能な文字列を要求します。
> `to_sv` は NTTP の `FrozenString` から定数式として取り出すことで、
> この要件を満たしつつラッパー関数を介さずに `std::format` を直接呼べるようにします。

`to_sv` 経由で `std::format` ファミリに直接渡せるため、`format_to` / `format_to_n` /
`formatted_size` / ロケール版もすべて同じ書き方で利用できます。

```cpp
#include "frozenchars/format.hpp"
#include "frozenchars/literals.hpp"
#include <format>
#include <iterator>
#include <locale>
#include <string>

using namespace frozenchars::literals;

int main() {
  auto out = std::string{};
  std::format_to(std::back_inserter(out), frozenchars::to_sv<"x={}"_fs>(), 1);
  // out == "x=1"

  auto n = std::formatted_size(frozenchars::to_sv<"{} {}"_fs>(), "a", 1);
  // n == 3

  auto const classic = std::locale::classic();
  auto s = std::format(classic, frozenchars::to_sv<"{}"_fs>(), 1234);
  // s == "1234"
}
```

### `frozen_map`（固定キーの軽量マップ）

`frozen_map` は、キー集合をコンパイル時に固定しつつ、値を軽量に保持する小さなマップです。

- 宣言順の値をそのまま書きたい場合は `frozen_map{...}`
- キー集合を明示したい場合は `make_frozen_map(...)`
- キーと値の両方をコンパイル時に書き切りたい場合は `make_frozen_map_kv(...)`

#### 宣言順の値を braced-init-list で書く

```cpp
#include <cassert>
#include "frozenchars/literals.hpp"
#include "frozenchars/map.hpp"

using namespace frozenchars;
using namespace frozenchars::literals;

int main() {
  frozen_map<std::string, "timeout"_fs, "retry"_fs, "backoff"_fs> map{
    "30", "5", "2"
  };

  assert(map["timeout"] == "30");
  assert(map["retry"] == "5");
  assert(map["backoff"] == "2");

  frozen_map<std::string_view, "timeout"_fs, "retry"_fs, "backoff"_fs> view_map{
    "30", "5", "2"
  };

  assert(view_map["timeout"] == "30");
}
```

要素数がキー数と一致しない場合、投げるコンストラクタはコンパイル時評価ではコンパイルエラー（`FROZENCHARS_CONSTEVAL_FAIL`）、実行時評価では `std::abort()` になります。要素数を実行時に検証したい場合は、`try_make` が `std::expected<frozen_map, std::errc>`（要素数不一致は `std::errc::invalid_argument`）を返します。

`std::string_view` は non-owning なので、保持先の寿命には注意してください。Context7 で確認した `cppreference` の通り、
文字列リテラルを渡すのは安全ですが、一時 `std::string` をそのまま渡すとダングリング参照になります。

#### pair-like エントリから作る基本形

```cpp
#include "frozenchars/map.hpp"

using namespace frozenchars;
using namespace frozenchars::literals;

auto map = make_frozen_map<int, "timeout"_fs, "retry"_fs>(
  std::pair{"retry", 5},
  std::pair{"timeout", 30}
);

static_assert(decltype(map)::size() == 2);
```

#### `to<Result>()` で STL コンテナへ変換する

```cpp
#include <map>
#include <unordered_map>

auto map = make_frozen_map<int, "timeout"_fs, "retry"_fs, "backoff"_fs>(
  std::pair{"retry", 5},
  std::pair{"timeout", 30},
  std::pair{"backoff", 2}
);

auto ordered = map.to<std::map<std::string, int>>();
auto hashed = map.to<std::unordered_map<std::string_view, int>>();
auto slots = map.to<std::array<std::pair<std::string_view, int>, 3>>();

auto moved = std::move(map).to<std::unordered_map<std::string, int>>();
```

`to<Result>()` は `std::map` / `std::unordered_map` / `std::array<std::pair<...>, N>` を受け付けます。
`const&` からは値をコピーし、`&&` からは値をムーブします。
`std::array` の並び順は宣言順ではなく、`begin()` / `end()` と同じハッシュスロット順です。

#### コンパイル時のキー/値列から作る短縮形

```cpp
#include "frozenchars.hpp"

using namespace frozenchars;

constexpr auto map = make_frozen_map_kv<int,
  kv{"aaa", 5},
  kv{"bbb", 3},
  kv{"ccc", 1},
  kv{"ddd", 0},
  kv{"eee", 3}
>();

static_assert(map["aaa"] == 5);
static_assert(map["ddd"] == 0);
```

`{"aaa", 5}` のような裸の初期化子リストをテンプレート実引数にそのまま置くのは難しいため、
コンパイル時APIでは `kv{"aaa", 5}` 形式を使います。

#### パフォーマンスと最適化

`frozen_map` は、実行時の検索速度を極限まで高めるために以下の最適化を自動的に適用します。

- **ハードウェア加速ハッシュ (CRC32C)**:
  ルックアップ時のハッシュ計算に、CPUのハードウェア命令（x86のSSE4.2命令やARMのCRC32拡張）を使用します。これにより、従来の FNV-1a ハッシュに比べて数倍高速に動作します。
- **キー比較 (`std::string_view`)**:
  登録済みのキーとの一致判定は `std::string_view` の比較に委譲します。既知のキー長によるサイズ判定とインライン展開された `memcmp` により、分岐やループの少ない比較が行われます。
- **CHD 2段ハッシュ（65キー以上）**:
  キー数が64を超えると単一シードの完全ハッシュ探索が困難になるため、CHD（bucket displacement）方式の2段ハッシュに自動的に切り替わります。キー数によらず O(1)（ハッシュ2回 + 比較1回）で検索できます。
- **データローカリティと宣言順反復**:
  実データはメモリ上に連続した配列として保持されます。イテレータによる走査や `to<std::array>()` による変換は、ハッシュ順ではなく**キーの宣言順**に行われるため、キャッシュ効率が高く、予測可能な動作を提供します。

> **依存関係について**:
> 高速なSIMD/ハードウェア命令を利用するため、内部でネイティブのイントリンシック命令（または SIMDe）を使用しています。非x86/ARM環境や古いCPUでは、自動的に `constexpr` 対応のソフトウェア実装にフォールバックされます。

#### `get_value_or` — デフォルト付き取得

キーが存在する場合はその値を、存在しない場合は指定したデフォルト値を返します。

```cpp
#include <cassert>
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

int main() {
  auto const map = make_frozen_map<int, "timeout"_fs, "retry"_fs>(
    std::pair{"timeout", 30},
    std::pair{"retry", 5}
  );

  assert(map.get_value_or("timeout", 0) == 30);
  assert(map.get_value_or("missing", 99) == 99);
}
```

`get()` が `std::optional<std::reference_wrapper<...>>` を返すのに対し、`get_value_or` は値をコピーして返すため、デフォルト値との分岐を一行で書けます。

`operator[]` はキーの存在を前提とした高速アクセスです。存在しないキーに対しては、定数評価ではメッセージ付きのコンパイルエラー、実行時（assert 有効ビルド）では `Assertion ... frozenchars: frozen_map::operator[]: key not found` で中止します（`NDEBUG` 定義時はチェック無効。既定の事前条件は `contains(key)`）。キーの存在が保証できない経路では `at()` / `get()` / `contains()` を使ってください。

#### `contains_all` — 複数キーの一括存在判定

複数のキーが全てマップ内に存在するかをコンパイル時に判定します。空パックに対しては `true`（vacuous truth）を返します。

```cpp
constexpr auto map = make_frozen_map<int, "timeout"_fs, "retry"_fs>(
  std::pair{"timeout", 30},
  std::pair{"retry", 5}
);

static_assert(map.contains_all<"timeout"_fs, "retry"_fs>());
static_assert(!map.contains_all<"timeout"_fs, "missing"_fs>());
static_assert(map.contains_all<>()); // 空パック → true
```

`consteval` で評価されるため、不正なキーをコンパイルエラーにできます。ランタイムで複数の `contains` を呼ぶより意図が明確です。

#### `keys_in_declaration_order` — 宣言順キー配列

キーを宣言順で `std::span` として返します。`keys()` がソート済み配列を返すのに対し、宣言時の順序を保ちます。

```cpp
#include "frozenchars/map.hpp"

using namespace frozenchars;

int main() {
  constexpr auto map = make_frozen_map_kv<int,
    kv{"aaa", 1}, kv{"bbb", 2}, kv{"ccc", 3}
  >();

  for (auto key : map.keys_in_declaration_order()) {
    // "aaa", "bbb", "ccc" の順で処理
  }
}
```

要素の配置順と一致するため、走査時にキャッシュ効率が良いです。

#### `operator==` / `operator!=` — 値ごとの等価比較

同じキー集合を持つ 2 つの `frozen_map` の全値が等しいかを判定します。値型 `T` に `operator==` が定義されている必要があります。

```cpp
constexpr auto a = make_frozen_map<int, "x"_fs, "y"_fs>(
  std::pair{"x", 1}, std::pair{"y", 2}
);
constexpr auto b = make_frozen_map<int, "x"_fs, "y"_fs>(
  std::pair{"x", 1}, std::pair{"y", 2}
);

static_assert(a == b);
static_assert(a != make_frozen_map<int, "x"_fs, "y"_fs>(
  std::pair{"x", 1}, std::pair{"y", 99}
));
```

キー集合が異なる型同士では比較できません（コンパイルエラー）。

### `frozen_bimap`（値逆引き付きマップ）

`frozen_bimap` は `frozen_map` の全機能を継承し、値からキーへの逆引き（`by_value`）を追加したマップです。
キー検索は `frozen_map` と同様の O(1) ハッシュ探索、逆引きは O(n) の線形走査で行います。
逆引きは先頭一致（同じ値が複数ある場合は最初のキー）を返します。

```cpp
#include "frozenchars/bimap.hpp"

using namespace frozenchars;
using namespace frozenchars::literals;

constexpr auto status = make_frozen_bimap<int, "ok"_fs, "error"_fs, "retry"_fs>(
  std::pair{"ok", 200}, std::pair{"error", 500}, std::pair{"retry", 429}
);

static_assert(status["ok"_fs] == 200);            // frozen_map 互換のキー検索
static_assert(status.by_value(500) == "error");   // 値からキーへ逆引き
static_assert(status.by_value(404) == std::nullopt);
static_assert(status.contains_value(429));

// kv リテラルからも構築できる（キーは型から抽出）
constexpr auto status2 = make_frozen_bimap_kv<int,
  kv{"ok", 200}, kv{"error", 500}
>();
```

キーは重複できません（`frozen_bimap keys must be unique` でコンパイルエラー）。

### `frozen_multimap`（重複キー許容マップ）

`frozen_multimap` は同じキーを複数回宣言できるマップです。値は宣言順の配列に格納され、
探索はソート済みキービューへの二分探索（O(log n)）で行います。
`equal_range` / `lower_bound` / `upper_bound` で重複キー全体の範囲を取得でき、未検出時の `equal_range` は標準 multimap と同じく挿入位置を指す空範囲を返します。
イテレータはソート順（キー昇順、同一キー内は宣言順）で走査します。

Accept-Encoding ヘッダのような重複キーが出現し得るケースを扱うのに適しています。

```cpp
#include <cassert>
#include "frozenchars/literals.hpp"
#include "frozenchars/multimap.hpp"

using namespace frozenchars;
using namespace frozenchars::literals;

int main() {
  auto const enc = make_frozen_multimap<int, "gzip"_fs, "deflate"_fs, "gzip"_fs, "br"_fs>(
    std::pair{"gzip", 1}, std::pair{"deflate", 2}, std::pair{"gzip", 3}, std::pair{"br", 4}
  );

  assert(enc.count("gzip") == 2);
  auto const [first, last] = enc.equal_range("gzip");
  for (auto it = first; it != last; ++it) {
    // 重複キー "gzip" の値 1 と 3 を走査
  }

  assert(enc.at("gzip")->get() == 1);  // 重複キーはソート順で最初の値を返す
  assert((enc.contains_all<"gzip"_fs, "br"_fs>()));  // 複数キーの一括存在判定
}
```

### `frozen_trie_map`（圧縮トライ マップ）

`frozen_trie_map` は、キー集合をコンパイル時に圧縮トライ（ラディックスツリー）として構築し、実行時に O(キー長) の検索を提供するマップです。

`frozen_map` がハッシュベースであるのに対し、`frozen_trie_map` は共通接頭辞を圧縮するため、**接頭辞の似たキー群**で高い性能を発揮します。

```cpp
#include "frozenchars/trie_map.hpp"

using namespace frozenchars;
using namespace frozenchars::literals;

constexpr auto map = frozen_trie_map<int, "timeout"_fs, "timeout_ms"_fs, "timeout_us"_fs, "timeout_ns"_fs>{
  std::array<int, 4>{1, 2, 3, 4}
};

static_assert(map["timeout"] == 1);
static_assert(map["timeout_ms"] == 2);
static_assert(map.contains("timeout_us"));
```

`operator[]` の事前条件は `frozen_map` と同じです（存在しないキーには定数評価でコンパイルエラー、実行時の assert 有効ビルドでは abort）。

#### `frozen_trie_map` の特徴

- **圧縮トライ**: 共通接頭辞を1ノードにまとめ、メモリ使用量を削減
- **O(キー長) の検索**: キー数に関係なくキーの文字数だけで検索時間が決まる
- **ラベル比較**: 16文字以上のラベルは `memcmp`（glibc 等では SIMD 実装）で比較
- **子ノード LUT**: 子ノード数が8超のノード専用のルックアップテーブルを使用し、ストレージは実使用サイズへ切り詰め
- **ランダムアクセスイテレータ**: `frozen_map` と同じく宣言順の走査が可能
- **キー配列**: `keys()` はソート順、`keys_in_declaration_order()` は宣言順（`frozen_map` と同様）

### `frozen_map` / `frozen_trie_map` / STL コンテナの選び方

下記は **find（検索）のみ** のベンチマーク結果です。環境: GCC 16, x86-64, `-O2`。

| パターン | frozen_map | frozen_trie_map | std::map | std::unordered_map |
|---|---:|---:|---:|---:|
| P1: 短キー(3個) | 3.6 ns | **1.6 ns** | 10.5 ns | 12.0 ns |
| P2: HTTPメソッド(5個) | 4.7 ns | **0.3 ns** | 14.6 ns | 9.8 ns |
| P3: 共通接頭辞(4個) | 5.1 ns | **0.3 ns** | 10.7 ns | 11.8 ns |
| P4: NATO 字母(20個) | 3.8 ns | **0.3 ns** | 18.1 ns | 23.3 ns |
| P5: 長キー(5個, 25-40文字) | **1.5 ns** | 8.7 ns | 14.1 ns | 4.6 ns |
| P6: 同長キー(10個, 21文字) | **8.1 ns** | 9.3 ns | 18.0 ns | 11.4 ns |

> **単位**: ns/iter（1回の検索にかかるナノ秒）。小さいほど高速。

#### アーキテクチャ比較（マップ系）

| 項目 | `frozen_map` | `frozen_trie_map` | `std::map` | `std::unordered_map` |
|---|---|---|---|---|
| 検索アルゴリズム | CRC32C ハッシュ + LUT | 圧縮トライ | 赤黒木 | ハッシュテーブル |
| 時間計算量 | O(1) 想定 | O(キー長) | O(log N) | O(1) 想定 |
| メモリレイアウト | 連続配列 | フラット配列（ノード+ラベル+子） | ポインタベース木 | バケット配列 |
| コンパイル時構築 | ○ | ○ | × | × |
| SIMD 最適化 | CRC32C | `memcmp` によるラベル比較 | × | × |
| キー数上限 | なし（64超は CHD 2段ハッシュ） | 127 | なし | なし |

#### 用途推奨（マップ系）

| 場面 | 推奨 | 理由 |
|---|---|---|
| キー数 ≤ 64、短いキー | `frozen_map` | CRC32C + LUT で O(1) 近傍の検索 |
| 接頭辞の似たキー群（HTTPヘッダ、設定キー） | `frozen_trie_map` | 共通接頭辞圧縮でメモリ削減 + O(キー長) 検索 |
| 長いキー（30文字以上） | `frozen_map` | ハッシュ計算が効率的 |
| キー数 > 64 | `frozen_map` | CHD 2段ハッシュで O(1) を維持 |
| ランタイムでキー追加が必要 | `std::unordered_map` | frozen 系は不変 |
| 順序付き走査が必要 | `std::map` | frozen 系は宣言順 |

#### ベンチマークの再現

```bash
# ビルド
cmake --build build --target bench_map_comparison

# 実行（デフォルト 500,000 イテレーション）
./build/test/bench_map_comparison

# イテレーション数を指定
./build/test/bench_map_comparison 1000000
```

## よくある質問 (FAQ)

### Q. `consteval` ですが、実行時にも使えますか？

**いいえ。** `consteval` 関数の引数はすべてコンパイル時定数である必要があります。
実行時の文字列（`std::string`、`const char*` 変数など）は渡せません。
どうしても実行時に使いたい値がある場合は、`#define` マクロや `constexpr` 変数で
定数式として渡す必要があります。

### Q. `FrozenString` の最大サイズは?

`N` はコンパイル時に決まる正の整数であれば制限はありませんが、
スタック上に確保されるため大きな値（数万文字以上）はスタックオーバーフローに注意してください。

### Q. 実行時の文字列と相互変換できますか?

- `FrozenString` → `std::string_view`: `.sv()` メソッド
- `FrozenString` → `std::string`: `std::string(s.sv())`
- `std::string` → `FrozenString`: できません（実行時サイズは NTTP にできないため）

### Q. 他のコンパイル時文字列ライブラリとどう違いますか?

`std::string` ベースの `constexpr` 文字列ライブラリと違い、
`FrozenString` は `consteval` で動作し、動的メモリ確保がありません。
また、パイプ演算子によるチェーン、`split_numbers`、`minify_*` などの
応用ユーティリティが充実しています。

## `wildcard_match`（ワイルドカードマッチング）

`wildcard_match<Pattern>(text)` は、`Pattern` をワイルドカードパターンとして
文字列 `text` がマッチするかをコンパイル時に判定します。

- `*` = 任意の長さの文字列
- `?` = 任意の 1 文字
- `\` = エスケープ
- `[abc]` = セット内の任意の 1 文字
- `(ab|cd)` = 代替（いずれかにマッチ）

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

static_assert(wildcard_match<"*.txt"_fs>("readme.txt"));
static_assert(wildcard_match<"a?c"_fs>("abc"));
static_assert(!wildcard_match<"a?c"_fs>("abcd"));
```

> **自動最適化**: `*` や `?` を含まないパターンはコンパイル時に `frozen_regex` へ委譲され、
> 長さフィルタ + CHD 2段ハッシュ（O(1)）で実行されます。委譲条件は以下のすべてを満たす場合です：
> グループ外に `.` / `|` がない、`\X` エスケープが frozen_regex 互換、`[...]` / `(...)` が
> 正しく閉じている。`(a|b)` や `[abc]` のように frozen_regex と意味が一致するパターンは
> 最大約 65 倍高速化されます。

### `frozen_regex` / `CTRE` / `wildcard_match` / `wildcards` の選び方

`frozen_regex<Pattern, MaxStrings>` の `MaxStrings`（デフォルト 4096）は、重複除去後の一意な列挙文字列数の上限です。重複の多いパターンでも一意件数が上限以内ならコンパイルでき、超える場合はコンパイルエラーになります。

下記は **contains / match（マッチ判定）のみ** のベンチマーク結果です。環境: GCC 16, x86-64, `-O2`。

| パターン | frozen_regex | CTRE | wildcard_match | wildcards (RT) |
|---|---:|---:|---:|---:|
| リテラル `'endpoint'` | **0.3 ns** | 1.6 ns | **1.6 ns** (委譲) | 16.2 ns |
| 選択(4) `'GET\|POST\|PUT\|DELETE'` | **0.3 ns** | 1.6 ns | **1.6 ns** (委譲) | 16.2 ns |
| 選択(8) `'GET\|...\|TRACE'` | **0.3 ns** | 1.6 ns | **1.6 ns** (委譲) | 13.8 ns |
| パス(4) `'/api/v1/users\|...'` | **0.3 ns** | 1.7 ns | **1.6 ns** (委譲) | 31.5 ns |
| 文字クラス `[abc]` | 1.1 ns | 1.6 ns | **1.6 ns** (委譲) | 10.7 ns |
| 文字クラス `[a-m]` | 1.7 ns | **1.6 ns** | **1.6 ns** (委譲) | 8.9 ns |

> **単位**: ns/iter（1回のマッチにかかるナノ秒）。小さいほど高速。

#### アーキテクチャ比較

| 項目 | `frozen_regex` | CTRE | `wildcard_match` | `wildcards` |
|---|---|---|---|---|
| 評価タイミング | コンパイル時 | コンパイル時 | コンパイル時 | **実行時** |
| マッチ手法 | 全文字列列挙 + トライ検索 | NFA シミュレーション | 再帰的バックトラッキング（`*?` なしは frozen_regex 委譲） | 再帰的バックトラッキング |
| 対応構文 | リテラル, 選択, 文字クラス, グループ, ドット | **正規表現フルスペック** | ワイルドカード (`*?[]()`) | ワイルドカード (`*?[]()`) |
| 量指定子 (`+*?{n,m}`) | **非対応** | ○ | × | × |
| キャプチャグループ | × | ○ | × | × |
| `std::regex` との互換性 | 部分的 | ○ | × | × |
| ヘッダのみ | ○ | ○ | ○ | × (FetchContent) |

#### 用途推奨

| 場面 | 推奨 | 理由 |
|---|---|---|
| 固定パターンの高速マッチ（HTTPメソッド、路経判定） | `frozen_regex` | 列挙 + トライで O(1) 近傍。選択肢が多くても高速 |
| 正規表現フルスペックが必要（量指定子、キャプチャ） | CTRE | コンパイル時 NFA。`std::regex` より高速 |
| ワイルドカード風パターン（ファイル名マッチ） | `wildcard_match` | `*?` を含まなければ `frozen_regex` 委譲で超高速。構文がシンプル |
| パターンが実行時に決まる | `wildcards` | コンパイル時 NTTP が使えない唯一の選択肢 |

#### ベンチマークの再現（マップ系）

```bash
# ビルド
cmake --build build --target bench_pattern_comparison

# 実行（デフォルト 500,000 イテレーション）
./build/test/bench_pattern_comparison
```

## `frozen_set`（コンパイル時集合）

`frozen_set<Keys...>` は、キーの存在確認をコンパイル時に行える固定サイズの集合です。
`std::set` のコンパイル時代替として使えます。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

using set_t = frozen_set<"red"_fs, "green"_fs, "blue"_fs>;

static_assert(set_t::contains("red"));
static_assert(!set_t::contains("yellow"));
static_assert(set_t::size() == 3);
```

## `remove_comments` / `remove_comment_lines`（コメント行除去）

各行のコメント（`#` 以降）を削除します（デフォルトは `#`）。行そのものは残るので、コメント行を丸ごと落としたい場合は `remove_comment_lines` を使います。

```cpp
#include "frozenchars.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;

// 一時オブジェクトを直接渡すと GCC 14 の constexpr 評価で失敗するため、変数に束縛する
auto constexpr src = "a\n# comment\nb"_fs;

// コメント以降を削除する（行は残るため空行が残る）
auto constexpr r = remove_comments(src);
// r.sv() == "a\n\nb"

// コメント行そのものを削除する
auto constexpr lines = remove_comment_lines(src);
// lines.sv() == "a\nb"
```

パイプ演算子でも使用できます。

```cpp
namespace fops = frozenchars::ops;

auto constexpr src2 = "#header\na=1\n#end"_fs;
auto constexpr r2 = src2 | fops::remove_comments();
// r2.sv() == "\na=1\n"
```

## `chrono`（日付・時刻のコンパイル時相互変換）

`frozenchars/chrono.hpp` は ISO 8601 日付・時刻文字列と `std::chrono` 型の間のコンパイル時相互変換を提供します。
`consteval`（NTTP）と `constexpr`（ランタイム）の両方のオーバーロードがあります。

```cpp
#include "frozenchars.hpp"
#include "frozenchars/chrono.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;
using namespace std::chrono;
```

### パース（文字列 → chrono 型）

| 関数 | 入力例 | 戻り値 |
|------|--------|--------|
| `parse_iso_date<S>()` | `"2026-07-04"_fs` | `year_month_day` |
| `parse_iso_datetime<S>()` | `"2026-07-04T14:30:00Z"_fs` | `sys_seconds` |
| `parse_date_macro<S>()` | `"Jul  4 2026"_fs`（`__DATE__` 形式、年は 1970〜9999） | `year_month_day` |
| `compilation_timestamp()` | 自動（`__DATE__` + `__TIME__`） | `sys_seconds` |

```cpp
// ISO 日付
using namespace std::chrono;

constexpr auto d1 = parse_iso_date<"2026-07-04"_fs>();
// d1 == year{2026}/7/4

// ISO 日時（UTC、タイムゾーンオフセット付きも可）
constexpr auto dt1 = parse_iso_datetime<"2026-07-04T14:30:00Z"_fs>();
constexpr auto dt2 = parse_iso_datetime<"2026-07-04T14:30:00+09:00"_fs>();
// dt1 == sys_days{year{2026}/7/4} + hours{14} + minutes{30}
// dt2 == dt1 - minutes{540} （UTC 換算）

// __DATE__ マクロ形式
constexpr auto d2 = parse_date_macro<"Jul  4 2026"_fs>();
// d2 == year{2026}/7/4

// コンパイルタイムスタンプ（翻訳環境のローカル時刻）
constexpr auto ts = compilation_timestamp();
// ts >= 現在時刻（ビルド時）
constexpr auto ts_jst = compilation_timestamp(minutes{540});
// 翻訳環境が JST の場合: ts_jst == ts - minutes{540} （JST → UTC 補正）
```

ランタイムオーバーロードも同様に使えます（`static_assert` のかわりに条件分岐でエラーを検出）。

```cpp
constexpr auto dr = parse_iso_date("2026-07-04"_fs);
// dr == year{2026}/7/4
```

### フォーマット（chrono 型 → 文字列）

| 関数 | 入力例 | 出力 |
|------|--------|------|
| `format_iso_date(ymd)` | `year{2026}/7/4` | `"2026-07-04"_fs`（`FrozenString<11>`） |
| `format_iso_datetime(tp)` | `sys_days{...}` + `hours{14}` | `"2026-07-04T14:30:00Z"_fs`（`FrozenString<21>`） |

```cpp
using namespace std::chrono;

constexpr auto f1 = format_iso_date(year{2026}/7/4);
// f1.sv() == "2026-07-04"

constexpr auto f2 = format_iso_datetime(
  sys_days{year{2026}/7/4} + hours{14} + minutes{30});
// f2.sv() == "2026-07-04T14:30:00Z"
```

### ラウンドトリップ

パース結果を再度フォーマットして元の文字列に戻せることをコンパイル時に検証できます。

```cpp
using namespace std::chrono;

constexpr auto ymd = year{2026}/7/4;
constexpr auto formatted = format_iso_date(ymd);
constexpr auto parsed = parse_iso_date(formatted);
static_assert(parsed == ymd);
```

> ⚠ `compilation_timestamp()` は `__DATE__` / `__TIME__` マクロ（翻訳環境のローカル時刻）に依存するため、
> UTC ではありません。`sys_seconds` 型で返しますが、値は UTC の時刻点ではなく naive local datetime として格納されます。
> UTC が必要な場合はローカルオフセットを `compilation_timestamp(offset)` に渡してください。
> また日単位の精度です。秒精度のタイムスタンプが必要な場合は `parse_iso_datetime` で明示的に文字列を渡してください。

## `log`（コンパイル時ログ）

`frozenchars/log.hpp`（`frozenchars/mod/log.hpp`）は、constexpr / consteval 評価中の
デバッグ用ログ（printf debug に近い機能）を提供します。constexpr 評価中に真の I/O はできないため、
**メッセージをコンパイル時に蓄積**し、実行時かコンパイラ診断のどちらかで取得します。

```cpp
#include "frozenchars/log.hpp"
#include "frozenchars/literals.hpp"
using namespace frozenchars;
using namespace frozenchars::literals;
```

### constexpr_log（コンパイル時蓄積）

`consteval` 関数内で `log()` / `log_format()` によりメッセージを蓄積し、戻り値を
ネームスペーススコープの `constexpr` 変数に置くことで、**実行時に `std::string_view`
または行ごとの `std::array<std::string_view>` として取得**できます。

```cpp
consteval auto make_log() {
  constexpr_log<512, 32> log;              // <バッファ文字数, 最大メッセージ数>
  log.log("start");
  log.log_format<"value={}"_fs>(42);
  return log;
}

constexpr auto g_log = make_log();          // 静的記憶域（ビルド時に構築）
// 注意: この例は単一 TU 前提です。ヘッダに置いて複数 TU から include すると
// 名前空間スコープの constexpr 変数は TU ごとに別の内部リンク実体になります。
// 複数 TU で共有する場合はヘッダで inline constexpr として定義するか、
// 共有したい .cpp で一度だけ定義して公開してください（インライン関数内から
// 内部リンクの実体を参照すると ODR 違反になります）。

// 実行時
std::string_view text = g_log.sv();                        // 全文 "start\nvalue=42\n"
auto msgs = g_log.messages();                              // std::array<std::string_view, 32>
// msgs[0] == "start", msgs[1] == "value=42"
```

### ログレベル

`MinLevel` 未満のレベルのメッセージは蓄積されません（`if constexpr` で破棄されるため、
フォーマットも行われずコンパイル時のコストはゼロです）。

```cpp
consteval auto make_level_log() {
  constexpr_log<256, 16, false, log_level::info> log;   // info 未満は破棄
  log.log<log_level::trace>("not stored");
  log.log<log_level::error>("stored");
  log.log("default info");                              // 既定レベルは info
  return log;
}
```

### ビルド時タイムスタンプ

`WithTimestamp = true` にすると、各行の先頭にタイムスタンププレフィクス
`[Timestamp] ` が付きます。タイムスタンプは 5 番目のテンプレート引数（`FrozenString` NTTP）で
明示的に渡します。ビルド時刻を使う場合は `build_timestamp()` の戻り値を渡します
（`__DATE__` / `__TIME__` 由来の翻訳環境ローカル時刻）。
`build_timestamp()` は内部リンクのため、複数 TU で共有する inline 関数の本体ではなく
呼び出し側で NTTP に渡してください。

```cpp
consteval auto make_ts_log() {
  constexpr_log<256, 8, true, log_level::trace, build_timestamp()> log;
  log.log("hello");
  return log;
}
// 例: "[2026-08-14T01:54:24] hello\n"
```

### dump（コンパイラ診断への出力）

`dump<g_log>()` を呼ぶと**意図的にコンパイルエラーを発生**させ、診断メッセージに
ログ全体の内容を出力します（Constexpr-Doom の `inspect` テクニックと同様）。デバッグ用です。

<!-- check: skip -->

```cpp
consteval auto make_log() {
  constexpr_log<256, 8, true, log_level::trace, build_timestamp()> log;
  log.log("hello");
  return log;
}

constexpr auto g_log = make_log();
auto d = dump<g_log>();   // コンパイルエラーになり、診断にログ全文が出る
```

## ベンチマーク

`test/bench_*.cpp` のベンチマークは [ankerl::nanobench](https://github.com/martinus/nanobench) を利用しています（`vcpkg.json` の `nanobench` 依存、`test/CMakeLists.txt` の `nanobench::nanobench` リンク）。
計測は `Bench::title` / `unit` / `warmup` / `minEpochIterations` / `run` と `doNotOptimizeAway` で行います。

```bash
# ビルド
cmake -B build -S . -DCMAKE_TOOLCHAIN_FILE=$HOME/vm/vcpkg/scripts/buildsystems/vcpkg.cmake
cmake --build build --target bench_frozen_map bench_frozen_set bench_frozen_trie bench_map_comparison bench_pattern_comparison bench_wildcard bench_frozen_regex

# 実行（例）
./build/test/bench_frozen_map
./build/test/bench_frozen_map 1000000  # minEpochIterations を指定
```

### ハッシュ高速化の計測結果

`detail::hash_impl` の 64bit 一括ロード・末尾チャンク処理と `lookup_index::key_equals` の簡素化による計測値です（Ubuntu 24.04 x86_64、GCC 14.2.0、`-O3 -march=native -DNDEBUG`）。数値は環境依存の参考値です。

| ベンチマーク | 変更前 | 変更後 | 改善 |
|---|---:|---:|---:|
| 長キー（20〜30文字）のハッシュ計算 | 約 11.9 ns/op | 約 4.8 ns/op | 約 2.5 倍 |
| HTTP ヘッダ（4〜13文字）のハッシュ計算 | 約 7.9 ns/op | 約 5.3 ns/op | 約 1.5 倍 |
| `frozen_map::at()` 同長キー（21文字 × 10キー） | 21.28 ns/op | 15.54 ns/op | 26.9% 高速化 |
| `bench_map_comparison` P1 短キー(3) find | 2.81 ns/iter | 2.05 ns/iter | 27% 高速化 |
| `bench_map_comparison` P2 HTTP(5) find | 2.35 ns/iter | 2.00 ns/iter | 15% 高速化 |
| `bench_map_comparison` P6 同長(10) find | 4.96 ns/iter | 4.06 ns/iter | 18% 高速化 |

コンパイル時評価（`constexpr` のソフトウェア CRC32C 実装）のハッシュ値は変更していません。計測は `bench_map_comparison` と同じ手順で再現できます。

### ARM CRC32 経路の確認方法

`detail::hash_impl` はビルド時のマクロで経路を切り替えます。

- x86_64 かつ `__SSE4_2__` 定義時: SSE4.2 の `crc32` 命令
- AArch64 かつ `__ARM_FEATURE_CRC32` 定義時: ARM CRC32 拡張命令
- 上記以外（MSVC x64 を含む）: ソフトウェア CRC32C

ARM CRC32 経路の実行確認は、CRC32 拡張対応の ARM64 実機で次のように行います。

```bash
# CRC32 拡張向けにビルドし、コンパイラが __ARM_FEATURE_CRC32 を定義することを確認
c++ -march=armv8-a+crc -dM -E -x c++ /dev/null | grep __ARM_FEATURE_CRC32
cmake -B build -S . -DCMAKE_CXX_FLAGS="-march=native" \
  -DCMAKE_TOOLCHAIN_FILE=$HOME/vm/vcpkg/scripts/buildsystems/vcpkg.cmake
cmake --build build --target all_test bench_map_comparison

# ハードウェア経路の hash_impl が constexpr ソフトウェア実装と一致することの確認
./build/test/all_test "frozen_map runtime hash_impl matches constexpr hash_impl for every chunk boundary"
./build/test/bench_map_comparison
```

CI の macOS ランナーでは、コンパイラが `__ARM_FEATURE_CRC32` を定義する構成であれば同じテストが ARM 経路を実行します。マクロが未定義の環境ではソフトウェア経路にフォールバックするため、実機での有効化は必ず上記マクロで確認してください。

## インストール / パッケージ生成

### ビルド済み環境に組み込む

```cmake
find_package(frozenchars CONFIG REQUIRED)
target_link_libraries(myapp PRIVATE frozenchars::frozenchars)
```

Glaze 連携を利用する場合は `glaze` コンポーネントを要求し、`frozenchars::glaze` にリンクします。

```cmake
find_package(frozenchars CONFIG REQUIRED COMPONENTS glaze)
target_link_libraries(myapp PRIVATE frozenchars::glaze)
```

`frozenchars::frozenchars` はコア機能だけを提供し、Glaze へ依存しません。`frozenchars::glaze` が同梱されるかは
frozenchars の構成・ビルド時に Glaze を検出できたかで決まり、下流の利用時に検出をやり直してターゲットを追加することはありません。

構成時の検出は CMake オプション `FROZENCHARS_ENABLE_GLAZE`（既定 `ON`）で制御します。`OFF` の場合は
`find_package(glaze)` を実行せず、親プロジェクトで既に Glaze が見つかっていても `glaze_FOUND` を理由に
`frozenchars::glaze` を生成・インストールしません。サブディレクトリ／`FetchContent` で組み込む場合は
`add_subdirectory` の前に `set(FROZENCHARS_ENABLE_GLAZE OFF)` を指定します。

### インストール

```bash
cmake --install build --prefix ./install
```

インストール先には `frozenchars.hpp`、依存ヘッダ、および `find_package(frozenchars CONFIG)` 用の CMake 設定が配置されます。

### vcpkg

> vcpkg の公式レジストリには未登録です（本リポジトリは `vcpkg.json` と `triplets/` を
> 提供しており、開発時の依存解決にはこちらを使っています）。
> 利用側のインストールは上記の `cmake --install`、またはサブディレクトリ／`FetchContent` で行ってください。

## 単一ヘッダ（Wandbox / Compiler Explorer 用）

Wandbox や Compiler Explorer で手軽に試すための単一ヘッダを `single_include/` に用意しています。

| ファイル | 内容 | サイズ目安 |
|---|---|---|
| `single_include/frozenchars.hpp` | `mod/all_basic.hpp` 相当（glaze / json を除く全基本機能） | 約 621KB / 17,840行 |
| `single_include/frozenchars_json.hpp` | 上記 + `json::crush` / `compress` | 約 676KB / 19,274行 |

glaze 連携 (`glaze_frozen_map.hpp`) は外部依存 `<glaze/glaze.hpp>` のため単一ヘッダには含めません。必要な場合は `single_include/frozenchars.hpp` に加えて `include/frozenchars/glaze_frozen_map.hpp` を別途配置してください。

### 生成方法

```bash
python3 tools/amalgamate.py              # 両方を再生成
python3 tools/amalgamate.py --check      # 生成結果とコミット済みファイルの一致を検証（CI 用）
python3 tools/amalgamate.py --stdout > /tmp/frozenchars.hpp  # 標準出力へ
```

> **CI 自動生成**: `main` への push で `include/` に変更があると、GitHub Actions (`.github/workflows/single-header.yml`) が自動で `single_include/` を再生成し、差分があれば `chore: regenerate single header [skip ci]` として自動コミットします。PR では `--check` による検証のみ行われます。

### 使い方（Wandbox）

1. `single_include/frozenchars.hpp` の全文をコピーして Wandbox のエディタに貼り付け、ファイル名を `frozenchars.hpp` にする（または `#include` を貼り付け内容に置換）
2. あるいは Godbolt/Compiler Explorer では `-I` で配置して `#include "frozenchars.hpp"` のまま利用

```cpp
#include "frozenchars.hpp"
using namespace frozenchars::literals;
auto constexpr msg = frozenchars::concat("answer="_fs, 42); // msg.sv() == "answer=42"
```

## ライセンス

MIT License

SPDX-License-Identifier: MIT

Copyright (c) 2026 toge
