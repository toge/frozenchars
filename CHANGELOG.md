# Changelog

このプロジェクトの主要な変更点を記録します。
形式は [Keep a Changelog](https://keepachangelog.com/ja/1.1.0/) に準拠し、
バージョニングは [Semantic Versioning](https://semver.org/lang/ja/) に従います。

## [Unreleased]

- `perf(utf8): detail::is_valid_utf8_string に実行時 8 バイト SWAR ASCII 高速パスを導入する`（#350） — ASCII 連続区間を 8 バイト一括で検査し、マルチバイト検証は境界チェックと継続バイト・オーバーロング・サロゲート検査を直接展開するようにした。clang++ 23 `-O3 -DNDEBUG` のベンチマークで ascii_4KB 1105 → 145 ns、mixed_1KB 244 → 91 ns。
- `perf(json): validate_json をゼロアロケーション・非再帰ビットセット検証と文字列 LUT へ刷新する`（#351） — `parse_value` の AST 構築と再帰を廃止し、`is_object` ビットセットと反復ステートマシンで構文・文字列・数値・UTF-8 を検証する専用実装に置き換えた。文字列内 ASCII は `SAFE_JSON_STR_CHAR` LUT で読み飛ばす。clang++ 23 `-O3 -DNDEBUG` のベンチマークで small 281 → 70 ns、medium 4920 → 1695 ns、deep 9535 → 854 ns。

## [0.10.5] - 2027-01-01

- `perf(string_ops): levenshtein_distance と suggest に Ukkonen バンド DP・cutoff=1 O(1) 経路・Myers ビット並列化を導入する（#294）` — 共通接頭辞・接尾辞トリムを `detail::trim_common_affixes` に共通化し、`detail::levenshtein_distance_impl*` でも実施。`cutoff == 1` はトリム後の長さのみで即時判定する。cutoff 付き DP は `detail::levenshtein_banded_dp` の 1 行 in-place Ukkonen バンド DP（帯幅 `<= cutoff + 1`）に変更し、cutoff が長さ以上なら非カットオフ経路へ委譲する。非カットオフ版は `b_trimmed.size() <= 64` かつ積が 128 以上（cutoff 版は `a_t.size() * (cutoff + 1) >= 256`）のとき `detail::levenshtein_myers_u64` の 64bit ビット並列アルゴリズムを使い、cutoff 付きは残り文字数から cutoff 超過を早期判定する。`detail::levenshtein_distance_impl*` の 2 行ゼロ初期化配列を 1 行バッファに統合し、`<cstdint>` を追加した。
- `perf(encoding): try_utf8_to_codepoints の 2 パス走査を 1 パス化する（#295）` — `is_valid_utf8` による全体検証と `utf8_to_codepoints` による再走査を廃止し、1 ループで `detail::utf8_sequence_length` による検証と復号を同時に行う。ASCII は `utf8_sequence_length` を呼ばず直接格納し、不正シーケンスは従来のフェイルソフト則（不正バイトを 1 符号点として 1 バイト進める）と `ok = false` を維持する。
- `fix(number_conv, freeze, chrono): 丸め・noexcept・符号付き char・ダングリング参照の境界を修正`（#298, #308, #315, #318, #321） — `detail::to_float_chars` の右シフト時丸めを sticky / LSB を考慮した round-to-nearest-even に修正（limb 単位の sticky 判定）。`freeze(T const&)` の `noexcept` を `std::is_nothrow_convertible_v<T const&, std::string_view>` に連動させ、一時 `std::array<FrozenString<N>, Count>` を渡す右辺値 `freeze` を削除宣言で拒否するようにした。`detail::month_name_to_number` の文字キャストを `unsigned char` 経由にし、`parse_number` の charconv フォールバックから到達不能な桁検証分岐を削除した。
- `fix(string_ops, split, multiline): 埋め込み NUL・CRLF 空行・オーバーフロー検証・述語制約を修正`（#300, #304, #305, #310, #313, #319, #320） — `shrink_to_fit` が `Str.length` を使い、埋め込み NUL で文字列を切り詰めないようにした。`indent` / `dedent` と `remove_empty_lines` / `remove_leading_empty_lines` / `remove_trailing_empty_lines` / `collapse_empty_lines` が CRLF の空行を非空行と誤判定しないようにした。`replace` / `replace_all` と実行時区切り `join_lines` の出力サイズ計算に `size_t` オーバーフロー検証を追加。`split_numbers` の文字列リテラル版から不整合な `noexcept` を削除し、実行時述語版 `split_count_impl` / `split_numbers` に `std::predicate<Pred, char>` 制約を追加した。
- `perf(wildcard, multimap, encoding, frozen_format), fix(multimap): メモ化・冗長走査・ループ不変処理・エラー診断を改善`（#302, #309, #311, #312, #317, #314） — `wildcard_needs_memo_v` で `*` なしの複数選択グループにもメモ化を有効化し指数バックトラックを抑止。`frozen_multimap::place_entries` を O(1) の `find_first_pos` / `group_end_` に変更し、`reorder_entries` が未知キー・過剰重複キーを `unknown or excess duplicate key` として報告するようにした。`escape_c` は取得済みの UTF-8 シーケンス長で `detail::utf8_decode_with_length` を呼び、`base64_decode` はパディング検証をデコードループ内に統合して 1 パス化。`frozen_format` の `max_precision_in` 評価をループ外へ巻き上げた。
- `fix(minify): JS / SQL / markup の終了タグ・キーワード判定・改行状態・Mustache 小容量処理の回帰を修正`（#299, #301, #303, #306, #307, #316） — `minify_js` でプロパティ名直後の `return` / `if` / `else` 等を制御キーワードと誤判定しないよう `js_regex_can_start` / `js_output_ends_with_word` を修正し、改行出力後に `after_object_brace` をリセットして次行の正規表現リテラルを保護した。`minify_sql` は PostgreSQL のドル引用符文字列（`$$...$$` / `$tag$...$tag$`）を保護区間としてそのまま保持する。`emit_close_tag` / `find_close_tag` / `is_style_close` が終了タグ名の終端 `'/'` を認識するようにし、`</script/>`・`</style/>` や省略可能終了タグを正しく処理する。`minify_markup_len` の Mustache 閉じ `}}` は出力容量不足でも入力位置を進めるようにした。
- `fix(number_conv, multiline, frozen_format, tools): charconv 判定・容量オーバーフロー検証・コメント・デッドコードを修正`（#330, #338, #340, #341） — `detail/number_conv.hpp` の charconv 検出に `<version>` と `__cpp_lib_constexpr_charconv` の確認を追加し、非対応標準ライブラリで constexpr `std::to_chars` を呼ばないようにした。`join_lines<Sep>` / `prefix_lines` / `postfix_lines` / `surround_lines` の `OUT_CAP` 計算に `size_t` オーバーフロー `static_assert` を追加。`format_float_fixed` の科学計数法フォールバックのコメントを実態に合わせ、`tools/check_readme_examples.py` の無意味な `pass` 分岐を削除した。
- `fix(bimap, freeze, glaze, chrono): noexcept 伝播・制約・深さ管理・UTC 年範囲の境界を修正`（#335, #336, #337, #339） — `frozen_bimap::by_value` / `contains_value` に比較演算子の `noexcept` を連動させた条件付き `noexcept` を付与。`freeze(T const&)` の `requires` を `std::is_convertible_v<T const&, std::string_view>` に統一し、`glz::to<JSON, frozen_map>` の `ctx.depth` 加減算を `opening_handled` の判定に揃えた。`parse_iso_datetime` は UTC 変換後に年 0..9999 の範囲外となる日時を `invalid_argument` で拒否するようにした。
- `perf(wildcard): ネストした括弧グループの継続状態でもメモ化を有効化`（#334） — `wildcard_match_impl` のメモ化を `cont` 付きのネスト継続状態にも拡張し、メモのキーを `(ti, pi)` に統一して `target_pi_end` 制限を撤廃した。パターン `(((a|aa)×8)c|d)e` の不一致入力ベンチマーク（`-O3 -DNDEBUG`）で 3.58 → 0.67 us/call（約 5.3 倍）。
- `fix(minify): JS / HTML / SQL / YAML の境界ケースを修正`（#326, #327, #328, #329, #331, #332, #333） — `minify_js` のキーワード一覧に `default` を追加し、非 ASCII 識別子を単語構成文字として扱うようにした。HTML の省略可能終了タグは `</p>` 以外も後続がタグまたは EOF の場合のみ削除し、`</p>` は `a` / `audio` 等やカスタム要素の終了タグ前では省略しないようにした。`minify_sql` の `remove_as` は DML/DDL の文レベル `AS` を残し、識別子途中の `$` をドル引用符文字列と誤認しないようにした。`minify_yaml` はシーケンス内マッピングのブロックスカラー後の兄弟キーで `in_block` を維持しないようにした。
- `perf(chrono): __DATE__ パースの単一パス化と ISO 日時フォーマットの LUT 化`（#346） — `detail::month_name_to_number` を 3 バイトパックの `switch` に変更し、`parse_date_macro` 実行時版の日・年デコードを検証込み 1 パスにして二重パースを廃止。`format_iso_date` / `format_iso_datetime` は `DIGIT_PAIRS` を用いた直接書き込みへ変更した。clang++ 23 `-O3 -DNDEBUG` のベンチマークで `parse_date_macro` 14.85 → 8.82 ns、`format_iso_date` 7.53 → 3.89 ns、`format_iso_datetime` 16.92 → 9.58 ns。
- `perf(string): FrozenString::operator== で length を先に比較し N > 32 では有効長のみ比較する`（#347） — `length` 不一致を即座に `false` とし、`N <= 32` は固定長配列比較を維持、`N > 32` は `char_traits::compare` で有効長のみ比較するように切り替えた。clang++ 23 `-O3 -DNDEBUG` のベンチマークで `N=257` 一致 4.94 → 2.76 ns、`N=4096` 一致 47.08 → 2.69 ns。

## [0.10.4] - 2026-12-30

### Changed

- `frozen_trie_index` / `frozen_trie_set` / `frozen_trie_map`: **挙動変更**。`keys()` が返すキー配列を宣言順から辞書順に変更し、宣言順のキー配列を返す `keys_in_declaration_order()` を追加した。イテレーション順は宣言順のまま。
- `frozen_multimap`: **挙動変更**。`equal_range(key)` の未検出時の戻り値を `[end(), end())` から、挿入位置を指す空範囲（`lower_bound(key) == upper_bound(key)`）に変更した（標準 multimap と同じ挙動）。`lower_bound` / `upper_bound` も追加した。
- `case_conv`: **挙動変更**。`to_camel_case` で先頭の `_` を除去した直後の文字を大文字にしないようにした。`to_camel_case("_leading")` は `"Leading"` ではなく `"leading"` になる。
- `Hex` / `Bin` / `Oct`: **挙動変更**。`char` 引数を符号付き/符号なし環境によらず `unsigned char` の値として扱うようにした。符号付き `char` 環境で `freeze(Hex{char(-1)})` が `"ffffffffffffffff"` から `"ff"` になる。
- `ctre.hpp`: **ソース非互換**。`freeze.hpp` の推移的 include を削除した。`ctre.hpp` のみ include して `freeze` を使用していた場合は `freeze.hpp` を include する必要がある。
- `dedent`: **挙動変更**。混在インデントの共通削除幅を空白文字数から先頭空白の完全一致プレフィクス長に変更した。`"  foo\n\tbar"` は先頭空白が削除されなくなり、空白のみの行は共通プレフィクスの計算から除外される。
- `word_wrap`: **挙動変更**。単語間の連続空白の長さをまとめて折り返し幅と比較するようにし、幅に収まれば空白の個数を保持、超える場合は空白列をまとめて改行に置き換える。
- `indent` / `word_wrap`: **ソース非互換**。戻り値の `FrozenString<N>` のバッファ長を必要なサイズに変更した。`indent<Width, Char>` は `N * (Width + 1) + 1`（従来は最低 2048）、`word_wrap` は `N`（従来は `N * 2`）になる。
- `frozen_map` / `frozen_multimap` / `frozen_trie_map`: **ソース非互換**。`reference` / `const_reference` のキー型を `std::string_view const` に変更し、`indexed_iterator` に iterator→const_iterator 変換と関連型同士の異種比較・距離計算を追加、`arrow_proxy` に `first` / `second` 参照メンバを追加した（PR #223）。
- `minify_html` / `minify_markup`: **挙動変更**。構文破壊バグ修正に伴い、出力が変わる入力がある（`<script type="module">` の `type` 保持、本文中の `>` / `=` / `/` 前後空白保持、`<style>` CSS セレクタの `:` 前空白保持など、PR #230）。
- `frozen_regex`: **挙動変更**。中間の選択・連結列挙を重複除去し、一意化後の件数で `MaxStrings` を判定するように変更した。重複の多いパターンで上限判定の結果が変わる（PR #243）。
- `constexpr_log` (`log.hpp`): `WithTimestamp = true` のタイムスタンプを 5 番目のテンプレート引数 `Timestamp`（`FrozenString` NTTP）で明示的に渡す方式に変更した（`__DATE__` / `__TIME__` をヘッダ内の inline / テンプレート本体から参照しないため。例: `constexpr_log<256, 8, true, log_level::trace, build_timestamp()>`）。`WithTimestamp = true` の既存コードは `Timestamp` の指定が必要（ソース非互換）。
- `build_timestamp()` (`log.hpp`): 内部リンク（`static constexpr`）にし、解析処理を `detail::parse_build_timestamp(date, time)` に分離した。`build_timestamp()` は呼び出し側で `constexpr_log` の `Timestamp` NTTP に渡して使う。
- `minify_xml`: **挙動変更**。既定オプションを `remove_end_tags` から `none` に変更し、XML では HTML5 固有の最適化（void 要素・省略可能終了タグ除去など）を行わないようにした（PR #228）。
- `minify_sql`: **挙動変更**。既定で型キーワード短縮（`shorten_types`）を行わないように変更した。短縮したい場合は `minify_sql_opt::shorten_types` を明示する（PR #222）。
- `parse_number`: **ソース非互換**。変換先型を `int` / `long` / `long long` / 各符号なし整数 / `float` / `double` / `long double` に制限する `ParseNumberTarget` 制約を追加し、`short` / `char` / `bool` / 128bit 整数などはコンパイルエラーになる（PR #214）。
- `frozen_bimap`: **挙動変更 / ソース非互換**。`by_value` / `contains_value` が `T` と異種比較可能な型を受け付けるようになり、異種型の値で検索した結果が変わる場合がある。`try_make` の戻り値型も `std::expected<frozen_bimap<T, Keys...>, std::errc>` に変更した（PR #218）。
- `frozen_format`: **挙動変更**。負の NaN の符号保持、汎用形式での明示精度 18 桁クランプ解除と丸め繰り上がり時の指数更新、`long long` 範囲超の固定小数点出力、アライン指定時の fill 文字対応などにより出力が変わる入力がある。`{` を fill 文字に指定するような不正な書式はコンパイルエラーになる（PR #209）。

### Deprecated

- `json::crush` / `json::uncrush` / `json::compress` / `json::decompress` / `json::crush_compress`: JSON 圧縮・クラッシュ実装を [yase-json](https://github.com/toge/yase-json)（[v0.0.1](https://github.com/toge/yase-json/releases/tag/v0.0.1)）へ移管したため deprecated にした。0.11.0 で削除予定。移管先の対応 API はコンパイル時版が `yase_json::ct::crush` / `ct::uncrush` / `ct::compress` / `ct::decompress`、実行時版が `yase_json::try_crush` / `try_uncrush` / `try_compress` / `try_decompress`。`json::crush_compress` は `yase_json::ct::compress` と `yase_json::ct::crush` の組み合わせ、実行時版は `yase_json::pipeline::try_compress_and_crush` に対応する。

### Fixed

- `frozen_regex`: 重複の多いパターンが生成候補数 `MaxStrings + 128` の内部上限で誤って失敗していたのを修正した。候補を重複除去してから一意な列挙数で `MaxStrings` を判定するため、重複が多く一意件数が上限内なら成功し、一意件数が上限を超える場合は早期に失敗する（#268）。
- `ops` / `pipe`: `compose` が `FrozenString` 以外の結果（`bool` / `std::tuple` / 整数）と整数・`std::array` 入力を扱えるようにし、`std::array` / 整数用 `operator|` を `frozenchars` 名前空間へ移動してユーザー定義アダプタの ADL 解決に対応した。
- `ops::prefix_lines` / `postfix_lines` / `surround_lines`: 文字列リテラルを受け付けるオーバーロードを追加した。
- `freeze`: `freeze(FrozenString<N>)` を `constexpr` に変更し、`freeze(bool)` が `"true"` / `"false"` を返すようにした。
- `constexpr_log::append_line` (`log.hpp`): 容量チェックの符号なし整数オーバーフローを修正し、`msg.size()` が巨大な場合のバッファ範囲外書き込み（UB）を防止した。
- `frozen_map` / `frozen_set`: `detail::hash_impl` で CRC32C に加えてシードを 64bit 全体へ拡散した 64bit 補助ハッシュ（加算・奇数乗算・xor-shift）を合成し、CRC32C の GF(2) 線形性により同長キーが全シードで衝突してシード探索が失敗する問題を修正した。16 バイト（2 ワード）の同長衝突キーにも対応した。
- Glaze 連携 (`CMakeLists.txt`): `FROZENCHARS_ENABLE_GLAZE=OFF` のとき、親プロジェクトの `glaze_FOUND` により `frozenchars::glaze` ターゲットが生成されてしまう問題を修正した（PR #238）。

## [0.10.3] - 2026-12-28

### Added

- `frozen_regex`: 量指定子のメタ文字 `\+` / `\*` / `\?` / `\{` / `\}` をエスケープしてリテラルとして扱えるようにした。
- `frozen_trie_map`: `get_value_or` / `contains_all` / `operator==` を追加し、`make_frozen_trie_map` が pair-like な要素とムーブオンリーな値を扱えるようにした。
- `fnv1a`: `SizeT` テンプレート引数で 32bit/64bit の符号なし整数を指定可能にし、`FrozenString` オーバーロードも `fnv1a<SizeT>(str)` に対応した。

### Changed

- Glaze 連携 (`glaze_frozen_map.hpp`): 内部ヘルパー `unescape_json_key` / `unescape_json_key_status` / `unescape_json_key_result` を `namespace glz` から `frozenchars::detail` へ移動した（直接利用している場合はソース非互換）。
- `frozen_map` / `frozen_set`: `detail::lookup_index` で使わない長さテーブル・ソート済みインデックスを `if constexpr` で生成しないようにし、大規模マップ（301 キー CHD）のコンパイル時間・メモリ使用量を約 45% 削減した。
- `json::crush` / `json::uncrush`: 候補部分文字列のハッシュ計算を累積化し、候補重複排除をソートベース化、出現文字記録を `std::bitset<65536>` から `std::array<bool, 256>` にしてコンパイル時計算量・メモリ消費を削減した。置換時に辞書領域を書き換えないようにしたため、一部入力では圧縮結果が従来と異なる。
- `frozen_map` / `frozen_multimap` / `frozen_trie_map`: `indexed_iterator` のプロキシ参照時の `iterator_category` を `std::input_iterator_tag` に変更した（`iterator_concept` は `std::random_access_iterator_tag` のままで、C++20 ranges の `random_access_iterator` は維持）。
- `ctre`: `ctre_match` / `ctre_search` / `ctre_starts_with` / `ctre_range` / `ctre_tokenize` / `ctre_split` / `ctre_search_all` を `constexpr` 対応し、`text` 引数を完全転送するようにした。
- `frozen_format`: 非有限値（`inf` / `-inf` / `nan`）に対する `0` 埋め指定を無効化し、`std::format` 仕様どおりスペース埋めへフォールバックするようにした。
- `char_utils`: `hex_digit_to_value` / `parse_hex_byte` の失敗メッセージを汎用の `"invalid hex digit"` に変更した。
- `map.hpp`: `<map>` / `<unordered_map>` の不要な include を削減し、`std::hash<FrozenString<N>>` を `string.hpp` へ移動した。

### Fixed

- `FrozenString`: 変換コンストラクタに `requires (M <= N)` を付けてバッファ長を超える変換をオーバーロード解決で拒否するようにした。
- `path`: `join` の連続 `/` 正規化・固定 2048 バッファによる戻り値肥大化・0 引数呼び出しを修正し、`basename` の末尾 `/` 処理を `dirname` と整合させた。
- `fnv1a`: `SizeT` を符号なし 32/64bit 整数に制限し、`bool`・文字型・cv 修飾型を拒否するようにした。
- `Hex` / `Bin` / `Oct`: 内部保持型を `unsigned long long` に統一し、`bool` を受け付けないようにした。
- `chrono`: 不正入力時のコンパイル時診断の連鎖エラーを抑止し、`parse_date_macro` の年範囲（1970〜9999）を制約・README に明記した。`format_iso_date` で `ymd.ok()` による月・日のカレンダー妥当性検証を追加した。
- `parse_number`（浮動小数点）: `big_uint` の必要容量上界を明記して境界チェックを追加し、最悪ケースで容量不足にならないことを `static_assert` で保証した。
- `frozen_std_format`: 出力サイズ検査を `consteval` 関数内で行い、C++26 環境でコンパイルエラーにならないようにした。
- `std::formatter<FrozenString<N>>`: `format` に `constexpr` を付与し、C++26 の `constexpr std::format` に対応した。
- `utf8_substr` / `codepoint_to_utf8`: `Start + Count` のオーバーフローを回避し、`codepoint_to_utf8` で非 Unicode スカラー値（負数・サロゲート・U+10FFFF 超）をコンパイル時に拒否するようにした。
- `frozen_regex`: 直積展開の `reserve` 前に `MaxStrings` 超過を検査し、`count_v == 0` のときの配列外参照を修正した。
- `wildcard_match` / `wildcard_find_all`: プレフィックスとサフィックスが重複する入力を棄却し、`wildcard_find_all` の内部イテレータと range を `constexpr` 対応にした。
- `json::compress` / `json::decompress` / `json::crush_compress`: `from_base62` の空文字・オーバーフロー検証を追加し、未検証の `std::expected` アンラップと `std::unreachable()` を `FROZENCHARS_CONSTEVAL_FAIL` に置き換えて不正な JSON・Base62 参照・UTF-8 の診断を統一した。
- `json::crush` / `json::uncrush`: 不正な UTF-8・サロゲートによる展開結果の未検証アンラップを解消して診断を統一し、辞書領域の破損と二重評価を修正した。
- Glaze 連携 (`glaze_frozen_map.hpp`): prettify で全メンバがスキップされた場合に余分な改行・空白を出さず `"{}"` を出力するようにした。
- `case_conv.hpp`: 単体インクルード時に必要な `string_ops.hpp` を直接 include するようにした。

## [0.10.2] - 2026-12-27

### Changed

- `parse_number`（整数）: **挙動変更**。先頭 `0` を 8 進数として解釈する暗黙の基数切替を廃止し、10 進を既定にした。8 進は `0o` / `0O` 接頭辞を明示した場合のみ受理する（`"077"` は 77、`"0o77"` は 63、`"08"` は 8）。浮動小数点は従来どおり 10 進のみ。符号なし型では `"-0"` を 0 として受理し、負の非ゼロ値は `std::errc::invalid_argument` を返す。
- `frozen_map` / `frozen_set` / `frozen_multimap` / `frozen_bimap`: 実行時検索の `detail::hash_impl` で 64bit 一括ロードと末尾の多バイトチャンク処理を行い、`lookup_index::key_equals` の手動パック処理を `std::string_view` 比較に簡素化してルックアップを高速化した（ベンチマークで検索 15〜27% 改善）。

### Fixed

- `parse_number`（コンパイル時パス・浮動小数点）: 指数だけで範囲外判定していたため `"0.01e309"` や `"1000000000e-330"` がコンパイル時のみ `result_out_of_range` になっていた。仮数部と指数を考慮して判定するようにした。
- `parse_number`（コンパイル時パス・浮動小数点）: 10進文字列を多倍長整数の厳密な有理数として解釈し最近接偶数丸めを行うようにし、有限の10進文字列について `std::from_chars` と結果が一致するようにした（`"1.5e-300"` などの変換精度・サブノーマル境界・128bit 仮数部までの2進浮動小数点型に対応）。`long double` など実行時に `std::from_chars` オーバーロードが無い型はコンパイル時実装へフォールバックする。
- `parse_number`（実行時パス・浮動小数点）: `std::from_chars` が受理する `inf` / `nan` をコンパイル時パスと同様に `std::errc::invalid_argument` として拒否するようにした。
- `path::dirname`: 区切り直前の連続スラッシュが親パスに残っていた（`"a//b"` が `"a/"` になっていた）。連続する `/` を取り除き POSIX `dirname` と一致させた（`"a//b"` → `"a"`、`"//b"` → `"/"`）。
- `word_wrap`: 折り返しや末尾で空白を巻き戻す際にバッファをゼロクリアしていなかったため、`length` 以降に空白が残り `FrozenString::operator==` が内容一致でも `false` になることがあった。巻き戻した位置を `'\0'` でクリアするようにし、関連する文字列縮小操作のゼロクリアをテストで確認した。

## [0.10.1] - 2026-12-25

### Fixed

- `parse_number`（コンパイル時パス）: 負数の指数演算で `scale_up` の上限判定が効かず、`"-10e308"` / `"-10e38"` などが定数式エラーになっていた。非負の値で指数演算してから符号を反転し、`std::errc::result_out_of_range` を返す。
- `minify_html`: 未終端の属性引用符で `size_t` のアンダーフローと範囲外読み取りが起きていた。閉じ引用符が無い場合は引用符なしとして末尾までそのまま出力する。
- `remove_range_comments`: `start_seq` / `end_seq` に空文字列を渡すと無限ループしていた。いずれかが空の場合は入力をそのまま返す。
- `frozen_map_entry` / `kv`: `std::tuple_size` / `std::tuple_element` のみ特殊化され `get<I>` が無く、構造化束縛や `make_frozen_map` への受け渡しがコンパイルエラーになっていた。4 つの値カテゴリの `get<I>()` と `tuple_size` / `tuple_element` の特殊化を追加し、`kv` の `tuple_element<0>` を実メンバ型 `FrozenString<N>` に合わせた（参照値型の維持・SFINAE 制約・`detail/frozen_map_entry.hpp` 単独 include 対応を含む）。
- `frozen_format`: ゼロフラグに続く先頭ゼロ付き幅（例 `"{:005d}"` → `"00042"`）を独自拡張として受理する（`std::format` では不正なため、厳密な標準準拠が必要な場合は `frozen_std_format` を利用）。幅がすべて `'0'` の指定（例 `"{:00d}"`）は `frozen_format: width must be non-zero` で拒否する。
- `frozen_format`: `parse_spec` の幅・精度パースで上限クランプがループ外にあり、`"{:99999999999}"` や `"{:.99999999999f}"` で符号付き整数オーバーフローが起きていた。ループ内で 9999 に飽和させる。
- `base64_decode`（引数版）: `"="` / `"=="` / `"AB=CD"` のような不正パディングを黙って受理していた。NTTP 版と同じ検証を行いコンパイルエラーにする。
- `wildcard_match` / `wildcard_find`: `*`/`?` を含まないパターンの `frozen_regex` 委譲で展開数上限を検査せず、`"[a-z][a-z][a-z]"` のような有効なパターンがコンパイルエラーになっていた。展開数が委譲上限（128）を超える場合は O(パターン長) のネイティブマッチャへフォールバックし、非委譲パターンで展開数カウンタが実体化されないようにした。
- `json::crush_compress`: 出力長を `Input.length * 64 + 32` で過大見積りし、境界チェックなしで NUL 終端を書き込んでいた。出力長から正確な `FrozenString<N>` を返し、境界超過をコンパイルエラーにする。

## [0.10.0] - 2026-12-16

### Changed

- Glaze 連携 (`glaze_frozen_map.hpp`): `frozen_map` の JSON 書き出しが一時 `std::map` を確保しなくなった。キーは宣言順で出力され（0.9.0 はアルファベット順）、`glz::opts::skip_null_members`（既定 `true`）に従って null 値のキーを省略する。ムーブオンリーの値型も書き出せる。
- ビルド設定 (`CMakeLists.txt`): `BUILD_TEST` の既定値とテストサブディレクトリの追加はトップレベルビルド時だけ有効。警告オプション（`-Wall` など）はトップレベルビルド時のみ追加し、`add_subdirectory` で取り込む利用側には伝播しない。
- `build_timestamp()` (`log.hpp`): `__DATE__` / `__TIME__` をローカル時刻として扱い、末尾に `Z` を付けない 19 文字の日時に変更した（0.9.0 は UTC 扱いの 20 文字）。`format_iso_datetime` は従来どおり `Z` 付き。`compilation_timestamp()` もローカル時刻を保持することをドキュメントに明記した。
- `FROZENCHARS_CONSTEVAL_FAIL` / 実行時の前提条件違反 (`config.hpp`): 例外有効ビルドでも `throw` せず、メッセージを stderr に出力して `std::abort()` する挙動に統一した。
- `frozen_format`: 未対応の型指定子・引数型の不一致・余分な指定子・空の精度・代替形式 (`#`) をコンパイルエラーに変更した。
- Glaze 連携 (`glaze_frozen_map.hpp`): `glz::unescape_json_key` の戻り値型を `std::optional<std::string_view>` からステータス付きの `unescape_json_key_result` に変更した（直接利用している場合はソース非互換）。
- ビルドスクリプト (`build.sh`, `test.sh`): リポジトリに追加した。`bash build.sh [static]` で triplet と出力ディレクトリを切り替え、`bash test.sh [build_dir]` でテストを実行する。既存の `CXXFLAGS` などを保持し、`VCPKG_TARGET_TRIPLET` を CMake に明示的に渡す。

### Fixed

- `frozen_format`: `long long` の最小値を `{}` でフォーマットすると符号付き整数オーバーフロー（未定義動作）になっていた。空文字列に `:c` を指定すると範囲外読み出しになっていた。`__cpp_lib_constexpr_format` の判定前に `<version>` を include する。
- `frozen_map`: ルックアップテーブル／CHD のシード探索が 16 刻みで候補を飛ばしていたため、衝突ゼロのシードが存在しても見つからずコンパイルに失敗することがあった。キー長がすべて一意な場合はテーブル構築を省略する。シード探索をビットセット化し、ルックアップテーブルの負荷率を 1/16 に下げて 64 キーでも定数評価の上限内に収まるようにした。
- Glaze 連携 (`glaze_frozen_map.hpp`): JSON キーの不正なエスケープ（`"\x61"` など）は、キーが内部デコード用バッファを超えても `syntax_error` として拒否する。書き出しは固定サイズバッファの容量超過を `buffer_overflow` として返し、Glaze の `opening_handled` / `closing_handled` オプションを反映する。
- Glaze 連携 (`glaze_frozen_map.hpp`): エスケープキー用バッファを `max_key_length` から算出し、エスケープを含まないキーではデコード用バッファを確保しない。生の JSON キーの制御文字を拒否し、`validate_utf8` オプションに従って UTF-8 を検証する。
- `hash_combine`: 64bit 環境では 64bit の黄金比定数を使用する（ハッシュ値は変わる）。
- `frozen_format`: 浮動小数点の丸めを `double` の正確な 10 進展開で判定し、`std::format` と同じ最近接偶数丸めに一致させた（境界値の出力が変わる）。`F` / `E` / `G` で指数と非有限値も含めて正しく大文字化する。`0` フラグと明示アラインメントを併用したときは 0 埋めしない。
- `frozen_format`: 未対応の引数型（`requires { arg.sv(); }` も `std::string_view(arg)` も成立しない型）を型指定子なしでもコンパイルエラーにする。定数評価時の診断を `consteval_fail` に統一する。
- `detail::to_dec_chars`: `std::to_chars` 非対応環境のフォールバックで `LLONG_MIN` の符号反転が未定義動作になっていた。符号なし変換で安全に扱い、未使用のバッファを生成しない。
- `parse_number`: 実行時パスが `++1` や `+-1` のような連続した符号を受理していた。`std::errc::invalid_argument` を返すようにした。
- `word_wrap`: 幅ちょうどの位置にある既存の改行を二重に出力していた問題を修正した。
- `arrow_proxy`: コピー／ムーブ時に参照メンバが元のオブジェクトを指したままになっていた。新しい `ref_v` に再バインドするようにし、代入演算子を削除した。
- `wildcard_match` / `wildcard_find`: 空の分岐（`(|a)`、`(a|)`、`(a||b)`）・入れ子グループ・`*` の後続パターン・代替の試行順で一致結果が誤っていた。`wildcard_find` は空分岐や代替順序でも最短の非空マッチを返す。`*` のバックトラックをメモ化し、成功結果のキャッシュと非 `*` パターンでのメモ確保省略により計算量を安定させた。
- `wildcard_match` / `wildcard_find`: 文字集合内の記号をグループ構文として扱わず、`frozen_regex` への委譲時は文字クラス内のエスケープ・符号付き／符号なし `char` の比較・連続ハイフンを検証するよう修正した。
- `minify_html`: HTML コメント除去時に空白を挿入せず、`<style>` 内の CSS 文字列リテラル・HTML コメント・バックスラッシュエスケープ・エスケープ済み構文文字・未閉じ文字列の改行・閉じタグ直前の空白を保護する。自己閉じタグで出力が膨張しないようにした。
- `minify_yaml`: 引用符の開始判定、エスケープ改行と CRLF、複数行引用符スカラー／キーの状態・インデント・空行・行末、プレーンスカラーの継続行、フローコレクションと明示的キー・値・単独 `:` 行、コンパクトマッピングと連続指示子、タグ・verbatim タグ・プロパティ `!<`、閉じノード状態を修正した。
- `remove_regex_comment`: 文字クラス先頭の `]` と POSIX 文字クラス（collating / equivalence を含む）の扱いを修正した。
- CI (`.github/workflows/ci.yml`): GCC 16 のマトリクスを Fedora 45 に変更し、README と AGENTS.md の記載を合わせた。

## [0.9.0] - 2026-11-19

### Changed

- ビルド設定 (`CMakeLists.txt`, `cmake/frozencharsConfig.cmake.in`): **ソース非互換**。`frozenchars::frozenchars` が `glaze::glaze` を自動でリンクしなくなった。Glaze 連携（`glaze_frozen_map.hpp` など）を使う場合は `find_package(frozenchars COMPONENTS glaze)` とし、`frozenchars::glaze` をリンクする。`find_package(frozenchars)` だけの既存プロジェクトはリンクを追加するまでビルドできない。
- ビルド設定 (`CMakeLists.txt`): constexpr の上限緩和オプション（`-fconstexpr-ops-limit`、`-fconstexpr-steps`、`/constexpr:steps`）を `add_compile_options` から `target_compile_options(INTERFACE)` に移動した。`find_package` 経由の利用側にも上限が伝わる。
- `frozen_map` / `frozen_multimap` / `frozen_trie_map`: デフォルトコンストラクタ、`frozen_map::get_value_or`、`frozen_map::operator==` の `noexcept` を値型の性質（`is_nothrow_default_constructible` など）に合わせて条件付きにした。値型が `noexcept` でない場合に `noexcept` 関数から例外が送出されていた。
- `utf8_length` / `utf8_substr` / `utf8_reverse`: 不正な UTF-8 バイト列を先頭バイトのパターンで読み飛ばすのをやめ、1 バイトずつ消費するようにした。有効な UTF-8 の結果は変わらない。不正バイトを含む文字列では符号点数が変わる。

### Fixed

- `json::validate_json`: 文字列リテラル内の生の UTF-8 を検証するようになった。不正な UTF-8 を含む JSON は `true` ではなく `false` を返す（`json::compress` は従来どおり不正バイトを保持する）。
- `json::crush` / `json::uncrush` / `json::crush_compress`: 不正な UTF-8 の入力を `static_assert` で拒否する。Crush 内部の UTF-8→UTF-16 変換は孤立した低位サロゲートも拒否する。
- `parse_iso_datetime`: タイムゾーンオフセットの `hh:mm` を範囲検証する（`hh <= 23 && mm <= 59`）。`Z`/`z` は 20 文字のとき、`±hh:mm` は 25 文字のときだけ受け付ける。
- `parse_date_macro`: 月名 3 文字の直後と、日にち・年の数字位置を検証し、存在しない日付（`"Feb 30 2024"`）も拒否する。コンパイル時は `static_assert`、実行時は `std::errc::invalid_argument`。
- `parse_iso_date` / `parse_iso_datetime` / `parse_date_macro`: `FrozenString` の `length` がバッファ長以上（終端 `'\0'` なし）のとき範囲外読み出しになり得た。`std::errc::invalid_argument` で拒否する。

## [0.8.2] - 2026-11-17

### Fixed

- `parse_number` (コンパイル時パス): 指数部の計算で浮動小数点のオーバーフローを定数式エラーにしていた（`"1e300"` などがコンパイル不能）。乗算前に上限を判定し、範囲外は `std::errc::result_out_of_range` を返す。`float`/`double` の `max_exponent10`/`min_exponent10` を超える指数、指数桁あふれ、非ゼロ値が 0 に丸められるアンダーフローも検出する。
- `detail::to_float_chars`: NaN/Infinity や `long long` 範囲を超える値を空文字列として黙って返していた。`FROZENCHARS_PRECONDITION` で診断する。
- `frozen_format` の浮動小数点: 小数部を 1 桁ずつ切り捨てていたため `{:.2f}` が `0.57` を `"0.56"`、`{:.1f}` が `0.999` を `"0.9"` にしていた。最近接偶数丸め（`std::format` と同じ）に変更。`long long` を超える値で `{:.0f}` の符号が反転する問題も修正し、科学計数法で出力する。NaN/Infinity は `nan`/`inf`、汎用形式は指数と長さで固定/科学を選び末尾 0 を除去する。
- `split_numbers`: 数値でないトークンで `std::expected` を `*` で剥がして未定義動作になっていた。コンパイルエラー（`-fno-exceptions` ビルドでは `abort`）にする。
- `dirname`: 末尾の `/` を無視せず `dirname("foo/")` が `"foo"` になっていた。`"."` を返す。
- `word_wrap`: 改行の直前や折り返しの直前で末尾の空白を 1 個しか除去せず、`"aa   b"` の折り返しが `"aa \nb"` になっていた。すべて除去する。
- `detail::count_occurrences`（空の検索文字列）: `pos += 0` で無限ループしていた。0 回を返す。
- `hex_decode`: 奇数長の 16 進文字列を前提条件違反として拒否する（従来は末尾 1 桁を読み飛ばしていた）。
- `utf8_reverse`: 不正な UTF-8 入力で再エンコード後の長さが元バッファを超え、範囲外書き込みになっていた。`FROZENCHARS_PRECONDITION` で検出する。
- `utf8_substr` / `utf8_reverse`（NTTP 版）: 戻り値型が文字列長（終端 `'\0'` を含まない）になっていた。バッファ長を保つ。
- `unescape_c<...>`: `"\\\\uD800"` のようなエスケープされたバックスラッシュの後ろの `u` を `\u` エスケープと誤認してコンパイルエラーにしていた。
- `br_to_target`: 出力バッファが `max(N*4, 2048)` 固定で、長い置換文字列と多数の `<br>` で溢れていた。入力長から上限を算出する。
- `minify_js`: 正規表現リテラル内の `//` や `/*` をコメントとして削除していた。式の先頭に現れる `/` をリテラルとして扱い、エスケープと文字クラスを考慮して閉じ `/` まで保持する（`shortcut:` のとおり `)` 直後のリテラルは除算とみなす）。
- `wildcard_match` / `wildcard_find`: 空の代替（`()`、`(|a)`、`(a|)`、`(a||b)`）、空の文字クラス `[]`、先頭/末尾 `-` のクラスを `frozen_regex` に委譲してコンパイルエラーにしていた。ネイティブ経路に回す。
- `parse_iso_date` / `parse_iso_datetime`: 数字以外の文字や存在しない日付（`2023-02-30`）を受理していた。コンパイル時は `static_assert`、実行時は `std::errc::invalid_argument` で拒否する。`format_iso_date` は年が `0..9999` の範囲外なら診断する。
- `detail::find_impl`: 実装が `detail::find_substring` と重複していた。前方参照する薄い転送関数にし、空の検索文字列で `pos > length` のとき `npos` を返す `find_substring` の規則に統一する。
- `parse_number`（コンパイル時パス）: 小数部が 18 桁を超えると余った桁数だけ位取りがずれていた（`"3.14159265358979323846"` → `3.0014159265358979`）。先頭の 0 は位取りのみ進め、実際に格納した有効桁だけスケールする。
- `unescape_c`: `\U` 表記のサロゲート（U+D800〜U+DFFF）を UTF-8 として出力し不正なバイト列になっていた。`\u` と同じく不正コードポイントとして保持（NTTP 版はコンパイルエラー）する。
- `frozen_regex`: 文字クラス範囲の終端が `CHAR_MAX` のとき（例 `[a-\x7f]`）符号付き `char` の `++ch` がオーバーフローし、無限ループ（constexpr 操作数の上限超過）になっていた。`int` で走査する。
- `frozen_format`: 明示精度の汎用形式（`{:.3g}` / `{:.3}`）を有効桁数ではなく固定小数点の小数桁として扱い、`std::format` と異なる結果（`1234.0` → `"1234"`）になっていた。指数が `-4 <= E < 精度` なら固定小数点、それ以外は科学計数法にする。
- `frozen_format` / `freeze(Precision(v, p))`: 負のゼロの符号を落としていた（`{:.2f}` が `"0.00"`）。`std::signbit` は libstdc++ 14 で constexpr でないため符号ビットで判定し、`"-0.00"` / `"-0"` を出力する。
- `make_querystring`: 非 const または右辺値の `std::tuple` ではタプル版オーバーロードが選ばれずコンパイル不能だった。非 const 参照・右辺値参照のオーバーロードを追加する。MSVC の consteval で `std::apply` が失敗するため `index_sequence` で展開する。
- `frozen_map`: 256 キー超で `std::array` の CTAD と pack 展開の fold 式が Clang 19/20 の入れ子式上限（256）に達してコンパイルできなかった。配列の型を明示し、キー長の表とパディング生成をループに置き換える。
- `format_iso_datetime`: 年が `0..9999` の範囲外でも 4 桁に切り詰めて出力していた（`year{10000}` → `":000-01-01..."`）。`format_iso_date` と同じ前提条件で診断する。
- `pad_left` / `pad_right` / `center`: `Width == SIZE_MAX` で `Width + 1` が 0 に折り返し、範囲外書き込みになっていた。静的アサートで拒否する。

### Changed

- `detail::pipe`: `std::string_view` 用の `operator|` は、どのパイプアダプタも `std::string_view` を受け取らないため成立しない死コードだった。削除する。

- README: コンパイル時パスの浮動小数点変換は正しい丸めを保証せず、実行時パスと 1〜2 ulp 差が出ることを明記。`split_numbers` の失敗はランタイムの例外ではなくコンパイルエラーであることを修正。

- `cmake/frozencharsConfig.cmake.in`: glaze なしでビルド・インストールした frozenchars を `find_package` すると、glaze が無い環境では失敗していた。ビルド時に glaze を検出した場合のみ `find_dependency(glaze)` するようにした。
- `freeze(Precision(v, p))`: 小数部を 1 桁ずつ切り捨てていたため二進誤差がそのまま出ていた（`Precision(0.57, 2)` → `"0.56"`）。四捨五入するようにした（ちょうど中間の値は 0 から離れる方向に丸める。`printf` の偶数丸めとは異なる）。
- `frozen_trie_index` / `frozen_trie_set` / `frozen_trie_map`: 長さ 256 のキーが static_assert を通り、ラベル長（`uint8_t`）が 0 に切り詰められて誤検索していた。上限を 255 文字にした。
- `wildcard_match` / `wildcard_find`: 最後の `*` がグループ・文字集合の内側にあると `)` 以降を純リテラルのサフィックスとして早期リジェクトしていた（`"(a*)b"` が `"ab"` に不一致）。また、グループの分岐を最短一致の 1 通りしか試さず、後続が失敗しても分岐内の `*` や入れ子の分岐で後戻りしなかった（`"(a|ab)c"` が `"abc"` に不一致）。
- `minify_js`: 改行を単なる空白として扱い ASI の意味が変わっていた（`return\nx` → `return x`）。改行が ASI に影響し得る箇所では改行を残す。また制御構文・`else` / `do` の直後の空文 `;` を削除して構文エラーにしていた（`while(x);}` → `while(x)}`）。
- `minify_sql` の `remove_as`: `CAST(x AS INT)` の AS や `CREATE VIEW v AS SELECT` の AS まで削除していた。CAST / TRY_CAST / SAFE_CAST の括弧内と、`SELECT` / `WITH` / `VALUES` / `TABLE` が続く AS は残す。
- `minify_yaml`: 直前が空白でない `#`（`http://x/#frag` など）をコメントとして削除していた。ブロックスカラー（`|` / `>`）本文の `#` や空行も削除していた。本文はそのまま保持する。巻き戻した書き込みが `length` 以降に残り `operator==` が壊れる問題も修正。
- `path::join`: 途中で絶対パス要素が来たときに先行要素の文字が `length` 以降に残り、`operator==` が誤って false になっていた。
- `frozen_trie_index`: GCC 16 で `-Warray-bounds` / `-Wmaybe-uninitialized` の誤検知が出ていた（短いキーや小さなトライで、到達しない 16 バイト SIMD ロードを GCC が範囲外と判定）。16 文字以上のラベル比較を手書きの SSE2 / NEON から `memcmp` に置き換えた。ベンチマークでは同等以上の速度。
- `test/bench_map_comparison.cpp`: 計測に使われていなかったパターン 7 を削除（`-Wunused-but-set-variable`）。
- `constexpr_log`: バッファが満杯で行を切り詰めても `true` を返し、件数も増やしていた。行全体が収まらない場合は何も書き込まず `false` を返すようにした（`message(i)` が途中で切れた行を返さない）。

### Changed

- CI: vcpkg をキャッシュから復元した場合は `git fetch` + `git reset --hard origin/master` と再 bootstrap で最新に同期するようにした。キャッシュされた古いクローンには `vcpkg.json` の `builtin-baseline` が指すコミットやバージョン DB が無く、また未追跡ファイルとの衝突で `pull` が失敗していたため（Windows は `|| exit /b 1` で失敗を検知する）。
- CI (windows-msvc): `ctest` を MSVC 開発者環境（`vcvars64.bat`）で実行するようにした。compile-fail テストは `cl.exe` を直接起動するため、素の環境では `INCLUDE` が無く標準ヘッダ（`cassert` など）が見つからず全件失敗する。
- `.clang-format`: 既存コードの体裁に合わせて設定し直した（名前空間はフラット、縦位置揃えなし、行末コメント1スペース、`Standard: c++20`、`AccessModifierOffset: -2`）。リポジトリ全体は一括整形されていないため、CI の clang-format ゲートは変更された行のみを検査する。検査には clang-format 22.1.8 を使う。
- `.clang-tidy`: `readability-identifier-naming.FunctionCase` を `camelBack` から `lower_case` に変更（既存コードの大半が snake_case）。
- `AGENTS.md`: README の行数・サンプルパス・命名規約を現状に合わせて更新。
- `CMakeLists.txt`: バージョンを最新のタグに合わせて 0.8.1 に更新。警告オプションを `$<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:...>` の複数ID形式に集約して重複を解消（-Wall/-Wextra/-pedantic は GCC・Clang・AppleClang 共通、-fconstexpr-steps は Clang 系共通）。
- `README.md`: 目次124エントリのアンカーを再生成（死んでいたリンク63件）。コード例88件がすべてコンパイルできるように修正。`vcpkg` の記述・単一ヘッダのサイズ表記・要件のコンパイラ一覧を更新。「よくある落とし穴」に `FrozenString::front()` / `back()` / `operator[]` の範囲外アクセス（チェックなし・未定義動作）と回避方法を追記。
- CI: README の一貫性を検証する `docs and style` ジョブを追加（目次アンカー / コード例のコンパイル / clang-format 22.1.8 による変更行の書式検査）。
- CI: `docs and style` の README コード例は対応下限の `g++-14` でコンパイル検証する。Ubuntu 既定の g++ 13 は `std::forward_like` など C++23 の一部が無く全ブロックが失敗するため。`tools/check_readme_examples.py` は環境変数 `CXX` でコンパイラを差し替えできるようにした。

- `CMakeLists.txt`: GCC に `-fconstexpr-ops-limit` / `-fconstexpr-loop-limit` を追加。`json::crush` / `json::compress` は 180 バイト程度の JSON で GCC の既定の constexpr 上限を超え、`crush` がコンパイルエラーになっていた（Clang 系は既に `-fconstexpr-steps` を指定していた）。`json::crush` を使う場合は GCC でも同じフラグが必要。
- `test/CMakeLists.txt`: ベンチマーク用の `wildcards` 依存を `master` ではなくコミット（5662507f）で固定し再現可能にした。パッチ対象が見つからない場合は `FATAL_ERROR` で検出するようにした（従来は `string(REPLACE)` が静かに空振りし、壊れたベンチのビルドが通っていた）。`nanobench` がある構成時のみ取得するようにした。
- `vcpkg.json`: `builtin-baseline` を追加し、ポートの解決を再現可能にした。

- `wildcard_match` / `wildcard_find`: `*` の後ろに `?` / `[` / `(` / `\` が続くパターンでバックトレッキングが `*` の個数に対して指数的に増えていた（コンパイル時のステップ数超過や実行時間の爆発）問題を修正。失敗した (テキスト位置, パターン位置) をメモ化して O(テキスト長 × パターン長) に収めた。
- `wildcard_match(FrozenString const&, std::string_view)`: コンパイルできない（一度もコンパイルが通らない）オーバーロードを削除。パターンを NTTP で渡す `wildcard_match<PAT>(text)` を使用すること。
- `wildcard_match(char const (&)[N], std::string_view)`: 他のオーバーロードに合わせて `constexpr` を付与。

- `make_frozen_trie_map`: エントリをキー名で対応づけるようになり、並び順がキー順と違っても正しく格納される。`frozen_map` / `frozen_multimap` / `frozen_bimap` と同じく未知キー・重複キー・欠落キーをコンパイル時エラーにする（従来は位置で代入していたため、キーの取り違えが静かに通っていた）。

- `test/CMakeLists.txt`: compile-fail ケース（33件）を CMake 設定時ではなく `ctest` のテストとして実行するようにした。静的_assert の診断メッセージを変更しても `bash test.sh` が検出する。
- `test/CMakeLists.txt`: `test_*.cpp` の glob に `CONFIGURE_DEPENDS` を付け、テストファイルを追加・改名しただけで再 configure されるようにした（これまで追加したテストが実行されないまま緑になることがあった）。
- `test.sh`: ビルドディレクトリを第1引数で指定できるようになった（`bash build.sh static && bash test.sh build_static`）。
- `build.sh`: 何も読み取られていなかった `-DSTATIC=ON` を廃止。`bash build.sh static` は従来どおり `build_static` に(static) トリプレットの構成を作る。

- **例外なしを既定化（glaze追従、破壊的変更）**: 実行時APIは一律 `std::expected<T, std::errc>` を返すようになり、`-fno-exceptions` でビルドできるようになった。例外を送出しうる API は `try_make` ファクトリに分離し、`at()` は `expected<reference_wrapper<T>, errc>` を返す。`operator[]` と `FrozenString::front/back/operator[]` はチェックなし（事前条件）。`FROZENCHARS_THROW` / `FROZENCHARS_WASI_MINIMAL` / `ENABLE_WASI_MINIMAL` / `single_include/frozenchars_wasi_minimal.hpp` / `test/smoke_wasi_minimal.cpp` は廃止。コンパイル時（NTTP）の不正入力は従来どおりコンパイルエラー。
- `minify_html`: インライン要素（`<b>` / `<span>` / `<a>` 等）とテキストの間の空白を 1 個残すようになった（従来は削除して単語が連結していた）。`{{name}}` はインラインテキスト扱い、`{{#sec}}` / `{{/sec}}` は構造タグ扱い。
- `minify_html`: `</p>` の省略を、直後がブロック要素・親の終了・入力終端のときに限定した（インライン要素やテキストが続くと DOM が変わるため）。
- `tools/amalgamate.py`: 出力を決定的にした（生成時刻を削除）。単一ヘッダのリポジトリ URL を修正。
- `CMakeLists.txt` のバージョンを git タグと一致する 0.7.0 に更新。

### Fixed

- `README.md`: `partition` の例が C++26 の constexpr 構造化束縛を使っており GCC 14 でコンパイルできなかったため、C++23 互換の `std::get` + `static_assert` に変更。`remove_comments` / `remove_comment_lines` の例は一時オブジェクトを直接渡すと GCC 14 の constexpr 評価で失敗するため、変数に束縛する形に変更。
- `test_frozen_map.cpp`: 実プロセスの `fork()` で中止を検証するテストが Emscripten（`__unix__` を定義するが `fork()` 非対応）でもビルド・実行され、`REQUIRE(pid >= 0)` の失敗後に `memory access out of bounds` で異常終了していた問題を修正。Emscripten をテスト対象から除外した。
- `test/CMakeLists.txt` / `json` の深度テスト: JSON パーサの再帰は `max_depth`=512 段まで進むが、Emscripten の既定スタック 64 KiB では深度 300 程度で枯渇し `validate_json` の深度制限テストが `memory access out of bounds` で落ちていた問題を修正。`all_test` のスタックを 1 MiB に拡張した。
- `.clang-format`: `Standard: c++23` は clang-format 22 以前では解釈できず設定ファイル全体が無効になっていたため `Standard: c++20` に修正。`public:` の字下げを既存コードに合わせるため `AccessModifierOffset` を -2 に修正。
- `frozen_format`: 浮動小数点数の作業バッファが `char[128]` 固定で、`{:.124}f` 以上の精度指定でバッファ外へ書き込んでいた問題を修正。書式文字列中の最大精度に追従するサイズに変更した。
- `frozen_format`: `{1}` のような明示的フィールドインデックスを幅指定として黙って解釈し、`std::format` と異なる結果していた（`"{1} {1}"` が `1 2` になる）問題を修正。`frozen_format: explicit field index is not supported` としてコンパイル時エラーにする。

- `frozen_trie_index`: `label_length` が `uint8_t` のため、共通接頭辞が 255 文字を超えるキーが静かに切り詰められ探索不能になっていた問題を修正。255 文字を超えるキーをコンパイル時エラーにする。
- `json::validate_json`: 不正な数値（`[-]` / `[1.]` / `[1e]` / `[01]` 等）と不正な文字列エスケープ（`["a\qb"]` / `["a\u12"]` / 単独サロゲート等）、文字列中の生の制御文字を `true` として受理していた問題を修正。RFC 8259 の number / string Production に厳密に従う。
- `glaze_frozen_map`: JSON 側のキーがエスケープされている場合（`{"\u0061":10}`）に NTTP キーと一致せず既定値のまま返っていた問題を修正。キーをアンクエスケープ（`\uXXXX` とサロゲートペアを含む）してから突き合わせる。

- `frozen_map::operator[]` / `frozen_trie_map::operator[]`: 未検出キーのガードが `assert` ベースだったため、`NDEBUG`（Release ビルド、既定の `windows-msvc` CI を含む）では無効化され范围外アクセスがそのまま残っていた。`FROZENCHARS_PRECONDITION` を追加し、定数評価ではコンパイルエラー、実行時は診断メッセージを出して `std::abort()` するようにした（`NDEBUG` でも有効）。
- `json::decode_utf8`: 入力末尾でシーケンスが切れている場合、継続バイトを境界チェックせずに読んで範囲外アクセスしていた問題を修正。`index + シーケンス長 > 入力長` を先に判定するようにした。
- `json::validate_json` / `json::compress` / `json::crush`: 入れ子深度の上限がなく、深くネストした入力で再帰がスタック枯渇していた問題を修正。`frozenchars::json::max_depth`（既定 512）を超える JSON は不正として扱う。
- `frozen_map::operator[]` / `frozen_trie_map::operator[]`: 存在しないキーで番兵インデックス（= `size()`）による `std::array` の範囲外アクセス（未定義動作）となる問題を修正。`FROZENCHARS_ASSERT` によるチェックを追加し、定数評価ではメッセージ付きのコンパイルエラー、実行時（assert 有効ビルド）は `frozenchars: frozen_map::operator[]: key not found` で中止する。
- `base64_decode`（NTTP 版）: `'=' 終端の 4 文字未満入力（`"="`・`"=="`・`"AB="` 等）でデコードサイズ計算が `size_t` アンダーフローし、`FrozenString requires N > 0` という無関係なエラーになっていた問題を修正。`frozenchars: base64_decode: invalid Base64 input (padding exceeds data)` として診断される。
- `base64_decode`（NTTP 版）: 入力長が 4 の倍数でない場合（`"Zg"`・`"Zg="`・`"QUJDRA"` 等、RFC 4648 の末尾グループ）にデコードバッファサイズを 1〜2 バイト少なく計算し、`FrozenString` の範囲外へ書き込んでいた問題を修正。デコード本体と同じ走査でサイズを算出するように変更したので、これらの入力は正しくデコードされる。
- `base64_decode`（NTTP 版）: パディングの後にデータ文字が続く入力（`"AB=CD"` 等）を `frozenchars: base64_decode: invalid Base64 input (data after padding)` として診断するようにした。
- CMake: `cmake_policy(SET CMP0169 OLD)`（CMake 3.30 で追加されたポリシー）を `cmake_minimum_required(VERSION 3.25)` のまま設定していたため、CMake 3.25〜3.29 では `cmake_minimum_required` 直後に hard error となり configure できない問題を修正（`if(POLICY CMP0169)` で保護）。
- `freeze(char)` / `concat(..., 'a')` が文字をコードポイント（`"97"`）に変換していた。
- `wildcard_match`: `[!...]` 否定クラスが英数字以外にマッチしなかった（frozen_regex 委譲の補集合が `DotChars` 限定のため）。`{` `}` `+` `^` `$` を含む `*` なしパターンがコンパイルエラーになっていた。
- `wildcard_match`: サフィックス早期判定が中間部と同じ文字を二重に使い、`[ab]x*x` が `"ax"` にマッチしていた。
- `minify_sql` / `minify_lua`: `a - -b` を `a--b`（行コメント）に融合していた。`minify_lua` は `1 .. y` を不正な数値リテラル `1..y` にしていた。
- `minify_html`: テキスト中の `'` / `"` で引用符状態に入り、以降の空白・コメント・タグが未処理で素通しになっていた。
- `minify_html`: `<pre>` / `<textarea>` の内容の空白を畳んでいた。

- `json::crush` の辞書領域が後続の置換で破壊される問題を修正（データ領域限定の置換に変更）。
- `json::crush` が置換を行わない（圧縮が機能しない）問題を修正。

### Added

- `FROZENCHARS_PRECONDITION(cond, msg)`: `NDEBUG` でも無効化されない前提条件チェック。定数評価ではコンパイルエラー、実行時は診断メッセージを出して `std::abort()` する。
- `frozenchars::json::max_depth`: JSON の入れ子深度の上限（既定 512）。`validate_json` / `compress` / `crush` はこれを超える入力を不正として扱う。
- `hash`（`frozenchars/hash.hpp`）: FNV-1a ハッシュ `fnv1a`、`hash_v<"...">`、`"..."_hash` リテラル、`hash_combine`、`constexpr_hash<T>`。コンパイル時定数として文字列 `switch` の `case` ラベルに使える。
- `json_escape` / `json_quoted`（`encoding.hpp`）: JSON 文字列リテラルのエスケープ（RFC 8259）をコンパイル時に計算。NTTP 版はバッファ長が確定する。パイプ演算子 `ops::json_escape` / `ops::json_quoted` も利用可能。
- `json::decompress` / `json::uncrush`: コンパイル時 JSON 圧縮（`compress` / `crush`）の復元 API。
- `json::compress` の出力を有効な JSON に変更。数値の原文（小数・指数）と型情報を保持。

## [0.8.0] – [0.8.1]

タグのみ付与され、本ファイルへの記載がありません。差分は各タグ間の `git log` を参照してください。

## [0.2.0] – [0.7.0]

タグのみ付与され、本ファイルへの記載がありません。差分は各タグ間の `git log` を参照してください。

## [0.1.0]

初回リリース。ヘッダオンリー C++23 コンパイル時文字列ライブラリ。

### Added

- コア型 `FrozenString<N>`（`N` は終端 `'\0'` を含むバッファ長）と `_fs` ユーザー定義リテラル。
- 数値変換: `parse_number` / `freeze`（整数・浮動小数点、Bin/Oct/Hex/精度指定タグ）。
- 文字列操作: `concat` / `partition` / `trim` / surround、`split`、`case_conv`（snake ⇄ camel/Pascal、Capitalize）。
- エンコーディング: hex / base64 / URL / HTML の encode-decode、UTF-8 コードポイント数、`make_querystring`。
- フォーマット: `to_sv`、型安全な `frozen_format`（引数個数の静的検査つき）。
- コンパイル時コンテナ: `frozen_map` / `frozen_set` / `trie_set` / `trie_map` / `trie_index`、配列からのマップ生成。
- 正規表現: `frozen_regex`（コンパイル時エンジン）、CTRE アダプタ、`regex_comment`（コメント除去）、`wildcard`（glob マッチ）。
- テキスト変換: `multiline`（結合・整形・コメント除去）、`minify`（JSON/HTML）、`json/compress`・`json/crush`。
- 日時: `chrono`（`__DATE__` / ISO 8601 / タイムゾーンオフセットのコンパイル時解析）。
- 型生成パーサ: `parse_to_tuple` / `parse_to_variant`。
- その他: `path` ヘルパ、`color`（ANSI カラー）、パイプ演算子アダプタ（`ops`）。
- 任意連携: glaze 検出時に `glaze_frozen_map` ブリッジを有効化。
- ビルド: CMake `INTERFACE` ターゲット `frozenchars::frozenchars`、`install` / `find_package(frozenchars CONFIG)` / export 対応。
- CI: GCC 16/15/14、Clang 22-19、MSVC、macOS、Emscripten (wasm32) でのビルド・テスト。

### Known Issues

- 一部機能に既知の不具合が残存しています（詳細は Issue を参照）。

[Unreleased]: https://github.com/toge/frozenchars/compare/v0.10.5...HEAD
[0.10.5]: https://github.com/toge/frozenchars/compare/v0.10.4...v0.10.5
[0.10.4]: https://github.com/toge/frozenchars/compare/v0.10.3...v0.10.4
[0.10.3]: https://github.com/toge/frozenchars/compare/v0.10.2...v0.10.3
[0.10.2]: https://github.com/toge/frozenchars/compare/v0.10.1...v0.10.2
[0.10.1]: https://github.com/toge/frozenchars/compare/v0.10.0...v0.10.1
[0.10.0]: https://github.com/toge/frozenchars/compare/v0.9.0...v0.10.0
[0.9.0]: https://github.com/toge/frozenchars/compare/v0.8.2...v0.9.0
[0.8.2]: https://github.com/toge/frozenchars/compare/v0.8.1...v0.8.2
[0.8.0]: https://github.com/toge/frozenchars/compare/v0.7.0...v0.8.0
[0.7.0]: https://github.com/toge/frozenchars/compare/v0.2.0...v0.7.0
[0.2.0]: https://github.com/toge/frozenchars/compare/v0.1.0...v0.2.0
[0.1.0]: https://github.com/toge/frozenchars/releases/tag/v0.1.0
