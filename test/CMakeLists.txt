if(POLICY CMP0169)
  # CMP0169 (CMake 3.30+): 単一引数の FetchContent_Populate は非推奨。
  # OLD を指定して既存の populate 後のパッチ処理を維持する。
  # CMake 3.30 未満ではこのポリシーは存在しないため設定をスキップする。
  cmake_policy(SET CMP0169 OLD)
endif()

# 例外なしスモークは常時ビルド可能（hosted 依存なし）
add_executable(smoke_mod_core smoke_mod_core.cpp)
target_link_libraries(smoke_mod_core PRIVATE frozenchars::frozenchars)
target_compile_features(smoke_mod_core PUBLIC cxx_std_23)

add_executable(smoke_no_exceptions smoke_no_exceptions.cpp)
target_link_libraries(smoke_no_exceptions PRIVATE frozenchars::frozenchars)
target_compile_features(smoke_no_exceptions PUBLIC cxx_std_23)
# 例外なしが既定の契約を hosted でも検証する（Catch2 は例外を要するため素の main を使用）
if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
  # MSVC 本体は従来どおり未指定。clang-cl は -fno-exceptions を無視するため /EHs-c- を使う。
  if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(smoke_no_exceptions PRIVATE /EHs-c-)
  endif()
else()
  target_compile_options(smoke_no_exceptions PRIVATE -fno-exceptions)
endif()

# wasm バイナリは直接実行できないため、wasmtime 経由で実行する
if(CMAKE_SYSTEM_NAME STREQUAL "WASI")
  find_program(WASMTIME_EXECUTABLE wasmtime)
  if(WASMTIME_EXECUTABLE)
    add_test(NAME smoke_mod_core COMMAND ${WASMTIME_EXECUTABLE} run smoke_mod_core)
    add_test(NAME smoke_no_exceptions COMMAND ${WASMTIME_EXECUTABLE} run smoke_no_exceptions)
  else()
    message(STATUS "wasmtime not found: smoke tests will not run under ctest (run manually: wasmtime run ./smoke_<name>)")
  endif()
else()
  add_test(NAME smoke_mod_core COMMAND smoke_mod_core)
  add_test(NAME smoke_no_exceptions COMMAND smoke_no_exceptions)
endif()

if(NOT CMAKE_SYSTEM_NAME STREQUAL "WASI" AND NOT EMSCRIPTEN)
  set(_package_consumer_compiler_args
    "-DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}"
  )
  if(CMAKE_C_COMPILER)
    list(APPEND _package_consumer_compiler_args
      "-DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}"
    )
  endif()
  add_test(
    NAME package_consumer
    COMMAND ${CMAKE_COMMAND}
            "-DSOURCE_DIR=${CMAKE_SOURCE_DIR}"
            "-DBINARY_DIR=${CMAKE_CURRENT_BINARY_DIR}/package_consumer"
            "-DCONSUMER_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/package_consumer"
            "-DCMAKE_GENERATOR=${CMAKE_GENERATOR}"
            "-DCMAKE_GENERATOR_PLATFORM=${CMAKE_GENERATOR_PLATFORM}"
            "-DCMAKE_GENERATOR_TOOLSET=${CMAKE_GENERATOR_TOOLSET}"
            "-DCMAKE_BUILD_TYPE=$<CONFIG>"
            ${_package_consumer_compiler_args}
            "-DSUBPROJECT_CONSUMER_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/subproject_consumer"
            "-DGLAZE_AVAILABLE=${glaze_FOUND}"
            "-DGLAZE_DIR=${glaze_DIR}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/package_consumer/run.cmake
  )
  set_tests_properties(package_consumer PROPERTIES TIMEOUT 1200)
endif()

# Catch2/ctre/nanobench は wasm32-wasip1/wasip2 ではビルドできないため
# find_package 自体をスキップする（vcpkg も platform フィルターでインストールしない）。
if(NOT CMAKE_SYSTEM_PROCESSOR STREQUAL "wasm32")
  find_package(Catch2 CONFIG)
  find_package(ctre CONFIG)
  find_package(nanobench CONFIG)
endif()

file(GLOB test_src CONFIGURE_DEPENDS test_*.cpp)

if(Catch2_FOUND AND ctre_FOUND)
  if(EMSCRIPTEN)
    # Emscripten: vcpkg がインストールした Catch2 静的ライブラリは
    # -sNO_DISABLE_EXCEPTION_CATCHING なしでコンパイルされているため、
    # Catch2 の例外翻訳関数 (translateActiveException / handleExceptionMatchExpr) が
    # 正しく動作しない。ここでは Catch2 のソースをアマルガメーションファイル経由で
    # 再コンパイルすることで、例外サポートを有効にする。
    include(FetchContent)
    FetchContent_Declare(
      catch2_emscripten
      GIT_REPOSITORY https://github.com/catchorg/Catch2.git
      GIT_TAG v3.15.1
      GIT_SHALLOW TRUE
      SOURCE_DIR ${CMAKE_CURRENT_BINARY_DIR}/catch2_emscripten-src
    )
    # FetchContent_Populate を使う（MakeAvailable は add_subdirectory を呼ぶため、
    # vcpkg の Catch2::Catch2 ターゲットと衝突する）
    FetchContent_GetProperties(catch2_emscripten)
    if(NOT catch2_emscripten_POPULATED)
      FetchContent_Populate(catch2_emscripten)
    endif()
    add_library(catch2_emscripten_core STATIC
      "${catch2_emscripten_SOURCE_DIR}/extras/catch_amalgamated.cpp"
    )
    target_include_directories(catch2_emscripten_core
      BEFORE PUBLIC
        "${catch2_emscripten_SOURCE_DIR}/extras"
    )
    target_compile_options(catch2_emscripten_core
      PRIVATE "-sNO_DISABLE_EXCEPTION_CATCHING"
    )
    target_compile_features(catch2_emscripten_core PRIVATE cxx_std_17)
    target_link_options(catch2_emscripten_core
      INTERFACE "-sNO_DISABLE_EXCEPTION_CATCHING"
    )

    # Catch2::Catch2WithMain は Catch2::Catch2 に依存するため使えない。
    # 代わりに em_catch2_main.cpp が main() を提供する。
    list(APPEND test_src em_catch2_main.cpp)
    set(_catch2_targets catch2_emscripten_core)
  else()
    set(_catch2_targets Catch2::Catch2 Catch2::Catch2WithMain)
  endif()

  add_executable(all_test ${test_src})

  set(_frozenchars_test_target frozenchars::frozenchars)
  if(TARGET frozenchars::glaze)
    set(_frozenchars_test_target frozenchars::glaze)
  endif()

  target_link_libraries(all_test PRIVATE
    ${_frozenchars_test_target}
    ${_catch2_targets}
    ctre::ctre
  )
  target_compile_features(all_test PUBLIC cxx_std_23)

  if(EMSCRIPTEN)
    target_compile_options(all_test PRIVATE "-sNO_DISABLE_EXCEPTION_CATCHING")
    # validate_json / parse_json は最大 max_depth(512) 段まで再帰する。
    # Emscripten の既定スタック (64 KiB) では 300 段程度で枯渇するため拡張する。
    target_link_options(all_test PRIVATE "-sSTACK_SIZE=1048576")
  elseif(MSVC)
    # MSVC の既定スタック (1 MiB) では max_depth の境界テストが枯渇するため、
    # Unix 系ランナーと同程度の余裕を確保する。
    target_link_options(all_test PRIVATE "/STACK:8388608")
  endif()

  add_test(NAME all_test COMMAND all_test -r junit)

  add_subdirectory(../example example_examples)

  if(nanobench_FOUND)
    add_executable(bench_frozen_map bench_frozen_map.cpp)
    target_link_libraries(bench_frozen_map PRIVATE frozenchars::frozenchars nanobench::nanobench)
    target_compile_features(bench_frozen_map PUBLIC cxx_std_23)

    add_executable(bench_frozen_set bench_frozen_set.cpp)
    target_link_libraries(bench_frozen_set PRIVATE frozenchars::frozenchars nanobench::nanobench)
    target_compile_features(bench_frozen_set PUBLIC cxx_std_23)

    add_executable(bench_frozen_trie bench_frozen_trie.cpp)
    target_link_libraries(bench_frozen_trie PRIVATE frozenchars::frozenchars nanobench::nanobench)
    target_compile_features(bench_frozen_trie PUBLIC cxx_std_23)

    # LLVM WebAssembly バックエンドのバグ回避:
    # nanobench の Bench::run で ConstantPool<i1> の instruction selection が失敗する。
    # 問題のあるファイルだけ -O0 でコンパイルする。
    # ref: https://github.com/llvm/llvm-project/issues (WebAssembly ISel bug)
    if(EMSCRIPTEN)
      set(_wasm_bench_og_files
        bench_frozen_map.cpp
        bench_frozen_regex.cpp
        bench_frozen_set.cpp
        bench_frozen_trie.cpp
      )
      foreach(_f IN LISTS _wasm_bench_og_files)
        set_source_files_properties(${_f} PROPERTIES COMPILE_FLAGS "-O0")
      endforeach()
    endif()

    add_executable(bench_map_comparison bench_map_comparison.cpp)
    target_link_libraries(bench_map_comparison PRIVATE frozenchars::frozenchars nanobench::nanobench)
    target_compile_features(bench_map_comparison PUBLIC cxx_std_23)

    add_executable(bench_pattern_comparison bench_pattern_comparison.cpp)
    target_link_libraries(bench_pattern_comparison PRIVATE frozenchars::frozenchars wildcards ctre::ctre nanobench::nanobench)
    target_compile_features(bench_pattern_comparison PUBLIC cxx_std_23)

    add_executable(bench_wildcard bench_wildcard.cpp)
    target_link_libraries(bench_wildcard PRIVATE frozenchars::frozenchars wildcards nanobench::nanobench)
    target_compile_features(bench_wildcard PUBLIC cxx_std_23)

    add_executable(bench_frozen_regex bench_frozen_regex.cpp)
    target_link_libraries(bench_frozen_regex PRIVATE frozenchars::frozenchars ctre::ctre nanobench::nanobench)
    target_compile_features(bench_frozen_regex PUBLIC cxx_std_23)
  endif()
endif()

# wildcards ベンチマーク依存: ベンチマークを構成するときだけ取得する
# (https://github.com/zemasoft/wildcards)
# リポジトリは 2019 年以降更新がないため、移動する master ではなくコミットで固定する
if(nanobench_FOUND AND Catch2_FOUND AND ctre_FOUND)
  include(FetchContent)
  FetchContent_Declare(
    wildcards
    GIT_REPOSITORY https://github.com/zemasoft/wildcards.git
    GIT_TAG        5662507f01f5d0a4ec22f45749214276ed366d1b
  )
  FetchContent_Populate(wildcards)

  set(_wc_patched "${wildcards_SOURCE_DIR}/single_include/wildcards.hpp")
  file(READ "${_wc_patched}" _wc_content)

  # 上流のヘッダに修正を適用する。string(REPLACE) は対象が無くても成功して
  # しまうため、適用できていない場合は FATAL_ERROR にする。
  # (取得済みのソースは構成のたびに再利用されるため、適用済みなら何もしない)
  function(_patch_wildcards_content var old new)
    string(FIND "${${var}}" "${new}" already)
    if(NOT already EQUAL -1)
      return()
    endif()
    string(FIND "${${var}}" "${old}" found)
    if(found EQUAL -1)
      message(FATAL_ERROR "wildcards: 想定したパターンを検出できないためパッチを適用できません\nGIT_TAG を見直すかパッチ処理を更新してください")
    endif()
    string(REPLACE "${old}" "${new}" patched "${${var}}")
    set(${var} "${patched}" PARENT_SCOPE)
  endfunction()

  # is_alt バグ修正: cfg_HAS_CONSTEXPR14 + !cfg_HAS_FULL_FEATURED_CONSTEXPR14 分岐での
  # 戻り値型不一致（`return throw_logic_error(p, ...)` が bool 関数から PatternIterator を返す）
  set(_wc_escape_old "case is_alt_state::escape:\nstate = is_alt_state::next;\nbreak;\ndefault:\n#if cfg_HAS_FULL_FEATURED_CONSTEXPR14\nthrow std::logic_error(\n\"The program execution should never end up here throwing this exception\");\n#else\nreturn throw_logic_error(\np, \"The program execution should never end up here throwing this exception\");\n#endif")
  set(_wc_escape_new "case is_alt_state::escape:\nstate = is_alt_state::next;\nbreak;\ndefault:\n#if cfg_HAS_FULL_FEATURED_CONSTEXPR14\nthrow std::logic_error(\n\"The program execution should never end up here throwing this exception\");\n#else\nthrow_logic_error(\np, \"The program execution should never end up here throwing this exception\");\nreturn false;\n#endif")
  _patch_wildcards_content(_wc_content "${_wc_escape_old}" "${_wc_escape_new}")

  # C++23 非推奨リテラル演算子構文の修正: `operator"" _sv` → `operator""_sv`
  foreach(_wc_literal "operator\"\" _sv(" "operator\"\" _wc(")
    string(REGEX REPLACE "([^ ]) ([^ ])" "\\1\\2" _wc_literal_fixed "${_wc_literal}")
    _patch_wildcards_content(_wc_content "${_wc_literal}" "${_wc_literal_fixed}")
  endforeach()

  file(WRITE "${_wc_patched}" "${_wc_content}")
  unset(_wc_patched)
  unset(_wc_content)
  add_library(wildcards INTERFACE)
  target_include_directories(wildcards INTERFACE ${wildcards_SOURCE_DIR}/single_include)
endif()

# frozen_std_format は __cpp_lib_constexpr_format 環境でのみ提供されるため、
# 対応コンパイラかどうかを構成時に判定してテスト登録を切り替える。
include(CheckCXXSourceCompiles)
set(_frozenchars_saved_try_compile_target_type "${CMAKE_TRY_COMPILE_TARGET_TYPE}")
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
if(MSVC)
  set(CMAKE_REQUIRED_FLAGS "/std:c++latest")
else()
  set(CMAKE_REQUIRED_FLAGS "-std=c++23")
endif()
check_cxx_source_compiles([=[
#include <format>
#ifndef __cpp_lib_constexpr_format
#error "constexpr std::format is not available"
#endif
constexpr auto value = std::formatted_size("{}", 42);
static_assert(value == 2);
int main() { return 0; }
]=] FROZENCHARS_HAS_CONSTEXPR_FORMAT)
unset(CMAKE_REQUIRED_FLAGS)
if(_frozenchars_saved_try_compile_target_type STREQUAL "")
  unset(CMAKE_TRY_COMPILE_TARGET_TYPE)
else()
  set(CMAKE_TRY_COMPILE_TARGET_TYPE "${_frozenchars_saved_try_compile_target_type}")
endif()
unset(_frozenchars_saved_try_compile_target_type)

function(_frozenchars_test_compile_flags out_var)
  set(_flags "${CMAKE_CXX_FLAGS}")
  if(CMAKE_CONFIGURATION_TYPES)
    # Multi-Config Generator では CMAKE_BUILD_TYPE が空なので、
    # 構成ごとのフラグを $<CONFIG> で選択する。
    foreach(_cfg IN LISTS CMAKE_CONFIGURATION_TYPES)
      string(TOUPPER "${_cfg}" _CFG)
      if(CMAKE_CXX_FLAGS_${_CFG})
        string(APPEND _flags " $<$<CONFIG:${_cfg}>:${CMAKE_CXX_FLAGS_${_CFG}}>")
      endif()
    endforeach()
  else()
    string(TOUPPER "${CMAKE_BUILD_TYPE}" _config)
    string(APPEND _flags " ${CMAKE_CXX_FLAGS_${_config}}")
  endif()
  # 本体の frozenchars ターゲットと同じコンパイル時評価ステップ数を指定する。
  if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
      string(APPEND _flags " /constexpr:steps10000000")
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
      string(APPEND _flags " /clang:-fconstexpr-steps=100000000")
    endif()
  elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    string(APPEND _flags " -fconstexpr-ops-limit=2147483647 -fconstexpr-loop-limit=100000000")
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    string(APPEND _flags " -fconstexpr-steps=100000000")
  endif()
  if(NOT CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC" AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang|AppleClang")
    string(APPEND _flags " -Werror=deprecated-declarations")
  endif()
  set(${out_var} "${_flags}" PARENT_SCOPE)
endfunction()

# ヘッダ単体でインクルードできることを確認する（直接 #include 漏れの検出）。
function(add_standalone_header_test HEADER)
  string(REPLACE "/" "_" _case_name "${HEADER}")
  string(REPLACE "." "_" _case_name "${_case_name}")
  set(_work_dir "${CMAKE_CURRENT_BINARY_DIR}/standalone_headers/${_case_name}")

  _frozenchars_test_compile_flags(_flags)
  if(MSVC)
    set(_std_flag "/std:c++latest")
    set(_compile_flag "/c")
    set(_out_flag "/Fo")
    set(_inc_flag "/I")
  else()
    set(_std_flag "-std=c++23")
    set(_compile_flag "-c")
    set(_out_flag "-o")
    set(_inc_flag "-I")
  endif()
  string(APPEND _flags " ${_std_flag}")

  add_test(
    NAME standalone_${_case_name}
    COMMAND ${CMAKE_COMMAND}
            "-DHEADER=${HEADER}"
            "-DCXX_COMPILER=${CMAKE_CXX_COMPILER}"
            "-DFLAGS=${_flags}"
            "-DINCLUDE_DIR=${CMAKE_SOURCE_DIR}/include"
            "-DOUT_FLAG=${_out_flag}"
            "-DINC_FLAG=${_inc_flag}"
            "-DCOMPILE_FLAG=${_compile_flag}"
            "-DWORK_DIR=${_work_dir}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/compile_standalone_header.cmake"
  )
  set_tests_properties(standalone_${_case_name} PROPERTIES TIMEOUT 300)
endfunction()

# compile-fail ケースは ctest のテストとして登録する。
# 静的_assert のメッセージを変更したら EXPECTED_TEXT も更新すること。
function(add_compile_fail_test)
  cmake_parse_arguments(ARG "" "NAME;SOURCE;EXPECTED_TEXT;FORBIDDEN_TEXT" "EXPECTED_TEXTS" ${ARGN})

  file(SHA256 "${ARG_SOURCE}" TEST_HASH)
  set(_work_dir "${CMAKE_CURRENT_BINARY_DIR}/compile_fail/${TEST_HASH}")

  if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    set(_std_flag "/std:c++latest")
    set(_compile_flag "/c")
    set(_out_flag "/Fo")
    set(_inc_flag "/I")
  else()
    set(_std_flag "-std=c++23")
    set(_compile_flag "-c")
    set(_out_flag "-o")
    set(_inc_flag "-I")
  endif()

  _frozenchars_test_compile_flags(_flags)
  string(APPEND _flags " ${_std_flag}")

  add_test(
    NAME compile_fail_${ARG_NAME}
    COMMAND ${CMAKE_COMMAND}
            -DCASE_NAME=${ARG_NAME}
            "-DCASE_SOURCE=${ARG_SOURCE}"
            -DCASE_INCLUDE_DIR=${CMAKE_SOURCE_DIR}/include
            "-DCASE_CXX_COMPILER=${CMAKE_CXX_COMPILER}"
            "-DCASE_FLAGS=${_flags}"
            -DCASE_OUT_FLAG=${_out_flag}
            -DCASE_INC_FLAG=${_inc_flag}
            -DCASE_COMPILE_FLAG=${_compile_flag}
            "-DCASE_WORK_DIR=${_work_dir}"
            "-DCASE_EXPECTED_TEXT=${ARG_EXPECTED_TEXT}"
            "-DCASE_EXPECTED_TEXTS=${ARG_EXPECTED_TEXTS}"
            "-DCASE_FORBIDDEN_TEXT=${ARG_FORBIDDEN_TEXT}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/run_compile_fail.cmake
  )
  set_tests_properties(compile_fail_${ARG_NAME} PROPERTIES TIMEOUT 300)
endfunction()

# include/ 配下の全ヘッダを単体インクルード検証の対象にする（登録漏れ防止）。
file(GLOB_RECURSE _standalone_headers CONFIGURE_DEPENDS
  RELATIVE "${CMAKE_SOURCE_DIR}/include"
  "${CMAKE_SOURCE_DIR}/include/*.hpp"
)
list(SORT _standalone_headers)
foreach(_header IN LISTS _standalone_headers)
  add_standalone_header_test(${_header})
endforeach()

add_compile_fail_test(
  NAME frozen_map_duplicate_keys
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_map_duplicate_keys.cpp
  EXPECTED_TEXT "frozen_map keys must be unique"
)

add_compile_fail_test(
  NAME frozen_map_empty_keys
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_map_empty_keys.cpp
  EXPECTED_TEXT "frozen_map requires at least one key"
)

add_compile_fail_test(
  NAME frozen_map_make_frozen_map_wrong_arity
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_map_make_frozen_map_wrong_arity.cpp
  EXPECTED_TEXT "make_frozen_map requires exactly one entry per key"
)

add_compile_fail_test(
  NAME frozen_map_operator_missing_key
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_map_operator_missing_key.cpp
  EXPECTED_TEXT "frozenchars: frozen_map::operator[]: key not found"
  # MSVC は構造化診断でソース行を引用しないため、メッセージ文字列が現れない
  EXPECTED_TEXTS "expression did not evaluate to a constant"
                 "call to immediate function is not a constant expression"
)

add_compile_fail_test(
  NAME frozen_map_make_frozen_map_bad_key
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_map_make_frozen_map_bad_key.cpp
  EXPECTED_TEXT "frozen_map entry key must be convertible to std::string_view"
)

add_compile_fail_test(
  NAME frozen_map_make_frozen_map_bad_value
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_map_make_frozen_map_bad_value.cpp
  EXPECTED_TEXT "frozen_map entry value must be constructible as mapped_type"
)

add_compile_fail_test(
  NAME frozen_set_duplicate_keys
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_set_duplicate_keys.cpp
  EXPECTED_TEXT "frozen_set keys must be unique"
)

add_compile_fail_test(
  NAME frozen_set_empty_keys
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_set_empty_keys.cpp
  EXPECTED_TEXT "frozen_set requires at least one key"
)

add_compile_fail_test(
  NAME frozen_trie_map_operator_missing_key
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_trie_map_operator_missing_key.cpp
  EXPECTED_TEXT "frozenchars: frozen_trie_map::operator[]: key not found"
  # MSVC は構造化診断でソース行を引用しないため、メッセージ文字列が現れない
  EXPECTED_TEXTS "expression did not evaluate to a constant"
                 "call to immediate function is not a constant expression"
)

add_compile_fail_test(
  NAME trie_index_key_too_long
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/trie_index_key_too_long.cpp
  EXPECTED_TEXT "frozen_trie_index keys must be at most 255 characters"
)

add_compile_fail_test(
  NAME frozen_trie_set_duplicate_keys
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_trie_set_duplicate_keys.cpp
  EXPECTED_TEXT "frozen_trie_index keys must be unique"
)

add_compile_fail_test(
  NAME frozen_trie_map_duplicate_keys
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_trie_map_duplicate_keys.cpp
  EXPECTED_TEXT "frozen_trie_index keys must be unique"
)

add_compile_fail_test(
  NAME frozen_trie_set_key_too_long
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_trie_set_key_too_long.cpp
  EXPECTED_TEXT "frozen_trie_index keys must be at most 255 characters"
)

add_compile_fail_test(
  NAME frozen_trie_map_key_too_long
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_trie_map_key_too_long.cpp
  EXPECTED_TEXT "frozen_trie_index keys must be at most 255 characters"
)

add_compile_fail_test(
  NAME frozen_trie_set_too_many_keys
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_trie_set_too_many_keys.cpp
  EXPECTED_TEXT "frozen_trie_index supports at most 127 keys"
)

add_compile_fail_test(
  NAME frozen_trie_map_too_many_keys
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_trie_map_too_many_keys.cpp
  EXPECTED_TEXT "frozen_trie_index supports at most 127 keys"
)

add_compile_fail_test(
  NAME frozen_trie_map_unknown_key
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_trie_map_unknown_key.cpp
  EXPECTED_TEXT "frozen_trie_map unknown key"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME frozen_trie_map_duplicate_key
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_trie_map_duplicate_key.cpp
  EXPECTED_TEXT "frozen_trie_map duplicate key"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME frozen_bimap_empty_keys
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_bimap_empty_keys.cpp
  EXPECTED_TEXT "frozen_bimap requires at least one key"
)

add_compile_fail_test(
  NAME frozen_bimap_duplicate_keys
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_bimap_duplicate_keys.cpp
  EXPECTED_TEXT "frozen_bimap keys must be unique"
)

add_compile_fail_test(
  NAME frozen_multimap_empty_keys
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_multimap_empty_keys.cpp
  EXPECTED_TEXT "frozen_multimap requires at least one key"
)

add_compile_fail_test(
  NAME frozen_multimap_unknown_key
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_multimap_unknown_key.cpp
  EXPECTED_TEXT "frozen_multimap unknown or excess duplicate key"
  # MSVC は構造化診断でソース行を引用しないため、メッセージ文字列が現れない
  EXPECTED_TEXTS "expression did not evaluate to a constant"
                 "call to immediate function is not a constant expression"
)

add_compile_fail_test(
  NAME base64_decode_invalid_padding
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/base64_decode_invalid_padding.cpp
  EXPECTED_TEXT "frozenchars: base64_decode: invalid Base64 input"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME base64_decode_double_pad_invalid
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/base64_decode_double_pad_invalid.cpp
  EXPECTED_TEXT "frozenchars: base64_decode: invalid Base64 input"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME base64_decode_data_after_padding
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/base64_decode_data_after_padding.cpp
  EXPECTED_TEXT "frozenchars: base64_decode: invalid Base64 input (data after padding)"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME base64_decode_arg_invalid_padding
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/base64_decode_arg_invalid_padding.cpp
  EXPECTED_TEXT "frozenchars: base64_decode: invalid Base64 input (padding exceeds data)"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
                 "call to immediate function"
)

add_compile_fail_test(
  NAME base64_decode_arg_double_pad_invalid
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/base64_decode_arg_double_pad_invalid.cpp
  EXPECTED_TEXT "frozenchars: base64_decode: invalid Base64 input (padding exceeds data)"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
                 "call to immediate function"
)

add_compile_fail_test(
  NAME base64_decode_arg_data_after_padding
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/base64_decode_arg_data_after_padding.cpp
  EXPECTED_TEXT "frozenchars: base64_decode: invalid Base64 input (data after padding)"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
                 "call to immediate function"
)

add_compile_fail_test(
  NAME base64_decode_arg_insufficient_padding
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/base64_decode_arg_insufficient_padding.cpp
  EXPECTED_TEXT "frozenchars: base64_decode: invalid Base64 input (invalid padding)"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
                 "call to immediate function"
)

add_compile_fail_test(
  NAME base64_decode_arg_excessive_padding
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/base64_decode_arg_excessive_padding.cpp
  EXPECTED_TEXT "frozenchars: base64_decode: invalid Base64 input (invalid padding)"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
                 "call to immediate function"
)

add_compile_fail_test(
  NAME base64_decode_extra_pad_after_data
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/base64_decode_extra_pad_after_data.cpp
  EXPECTED_TEXT "frozenchars: base64_decode: invalid Base64 input (invalid padding)"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
                 "call to immediate function"
)

add_compile_fail_test(
  NAME base64_decode_padding_on_complete_group
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/base64_decode_padding_on_complete_group.cpp
  EXPECTED_TEXT "frozenchars: base64_decode: invalid Base64 input (invalid padding)"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
                 "call to immediate function"
)

add_compile_fail_test(
  NAME unescape_c_surrogate
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/unescape_c_surrogate.cpp
  EXPECTED_TEXT "surrogate or out of range"
)

add_compile_fail_test(
  NAME unescape_c_upper_surrogate
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/unescape_c_upper_surrogate.cpp
  EXPECTED_TEXT "surrogate or out of range"
)

add_compile_fail_test(
  NAME json_crush_invalid_utf8
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/json_crush_invalid_utf8.cpp
  EXPECTED_TEXT "frozenchars: json::crush: invalid UTF-8"
)

add_compile_fail_test(
  NAME json_uncrush_invalid_utf8
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/json_uncrush_invalid_utf8.cpp
  EXPECTED_TEXT "frozenchars: json::uncrush: invalid UTF-8"
)

add_compile_fail_test(
  NAME json_uncrush_to_string_invalid_utf8
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/json_uncrush_to_string_invalid_utf8.cpp
  EXPECTED_TEXT "frozenchars: json::uncrush: invalid UTF-8"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
                 "call to immediate function"
)

add_compile_fail_test(
  NAME json_uncrush_missing_terminator
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/json_uncrush_missing_terminator.cpp
  EXPECTED_TEXT "frozenchars: json::uncrush: crushed input must end with '_'"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
                 "call to immediate function"
)

add_compile_fail_test(
  NAME json_uncrush_missing_replacement
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/json_uncrush_missing_replacement.cpp
  EXPECTED_TEXT "frozenchars: json::uncrush: invalid crushed input (replacement not found)"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
                 "call to immediate function"
)

add_compile_fail_test(
  NAME json_uncrush_invalid_expanded_utf8
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/json_uncrush_invalid_expanded_utf8.cpp
  EXPECTED_TEXT "frozenchars: json::uncrush: expanded result is not valid UTF-8"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
                 "call to immediate function"
)

add_compile_fail_test(
  NAME json_compress_invalid_input
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/json_compress_invalid_input.cpp
  EXPECTED_TEXT "frozenchars: json::compress: invalid JSON input"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
                 "call to immediate function"
)

add_compile_fail_test(
  NAME json_crush_compress_invalid_input
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/json_crush_compress_invalid_input.cpp
  EXPECTED_TEXT "frozenchars: json::crush_compress: invalid JSON input"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
                 "call to immediate function"
)

add_compile_fail_test(
  NAME json_decompress_invalid_json
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/json_decompress_invalid_json.cpp
  EXPECTED_TEXT "frozenchars: json::decompress: invalid compressed JSON"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
                 "call to immediate function"
)

add_compile_fail_test(
  NAME json_decompress_values_not_array
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/json_decompress_values_not_array.cpp
  EXPECTED_TEXT "frozenchars: json::decompress: values must be an array"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
                 "call to immediate function"
)

add_compile_fail_test(
  NAME json_decompress_missing_root
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/json_decompress_missing_root.cpp
  EXPECTED_TEXT "frozenchars: json::decompress: missing root"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
                 "call to immediate function"
)

add_compile_fail_test(
  NAME json_decompress_invalid_base62
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/json_decompress_invalid_base62.cpp
  EXPECTED_TEXT "frozenchars: json::decompress: invalid Base62 reference"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
                 "call to immediate function"
)

add_compile_fail_test(
  NAME json_decompress_reference_out_of_range
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/json_decompress_reference_out_of_range.cpp
  EXPECTED_TEXT "frozenchars: json::decompress: reference out of range"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
                 "call to immediate function"
)

add_compile_fail_test(
  NAME json_decompress_invalid_value
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/json_decompress_invalid_value.cpp
  EXPECTED_TEXT "frozenchars: json::decompress: invalid value table entry"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
                 "call to immediate function"
)

add_compile_fail_test(
  NAME json_decompress_invalid_root
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/json_decompress_invalid_root.cpp
  EXPECTED_TEXT "frozenchars: json::decompress: invalid compressed root"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
                 "call to immediate function"
)

add_compile_fail_test(
  NAME codepoint_to_utf8_out_of_range
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/codepoint_to_utf8_out_of_range.cpp
  EXPECTED_TEXT "codepoint_to_utf8: Codepoint must be a valid Unicode scalar value"
)

add_compile_fail_test(
  NAME codepoint_to_utf8_surrogate
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/codepoint_to_utf8_surrogate.cpp
  EXPECTED_TEXT "codepoint_to_utf8: Codepoint must be a valid Unicode scalar value"
)

add_compile_fail_test(
  NAME codepoint_to_utf8_bool
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/codepoint_to_utf8_bool.cpp
  EXPECTED_TEXT "constraints not satisfied"
  EXPECTED_TEXTS "no matching function for call to"
                 "does not satisfy the constraint"
                 "cannot satisfy"
                 "no matching overloaded function found"
)

add_compile_fail_test(
  NAME codepoint_to_utf8_float
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/codepoint_to_utf8_float.cpp
  EXPECTED_TEXT "constraints not satisfied"
  EXPECTED_TEXTS "no matching function for call to"
                 "does not satisfy the constraint"
                 "cannot satisfy"
                 "no matching overloaded function found"
)

add_compile_fail_test(
  NAME codepoints_to_utf8_out_of_range
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/codepoints_to_utf8_out_of_range.cpp
  EXPECTED_TEXT "utf8_encode_codepoint: invalid Unicode scalar value"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME codepoints_to_utf8_surrogate
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/codepoints_to_utf8_surrogate.cpp
  EXPECTED_TEXT "utf8_encode_codepoint: invalid Unicode scalar value"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME json_crush_compress_invalid_utf8
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/json_crush_compress_invalid_utf8.cpp
  EXPECTED_TEXT "frozenchars: json::crush_compress: invalid UTF-8"
)

add_compile_fail_test(
  NAME join_lines_sep_too_long
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/join_lines_sep_too_long.cpp
  EXPECTED_TEXT "join_lines: separator exceeds MAX_SEP_LEN"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME join_lines_size_overflow
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/join_lines_size_overflow.cpp
  EXPECTED_TEXT "join_lines: output capacity overflows size_t"
)

add_compile_fail_test(
  NAME join_lines_nttp_size_overflow
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/join_lines_nttp_size_overflow.cpp
  EXPECTED_TEXT "join_lines: output capacity overflows size_t"
)

add_compile_fail_test(
  NAME prefix_lines_size_overflow
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/prefix_lines_size_overflow.cpp
  EXPECTED_TEXT "prefix_lines: output capacity overflows size_t"
)

add_compile_fail_test(
  NAME postfix_lines_size_overflow
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/postfix_lines_size_overflow.cpp
  EXPECTED_TEXT "postfix_lines: output capacity overflows size_t"
)

add_compile_fail_test(
  NAME surround_lines_size_overflow
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/surround_lines_size_overflow.cpp
  EXPECTED_TEXT "surround_lines: output capacity overflows size_t"
)

add_compile_fail_test(
  NAME to_sv_missing_arg
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/to_sv_missing_arg.cpp
  EXPECTED_TEXT "format"
)

add_compile_fail_test(
  NAME to_sv_type_mismatch
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/to_sv_type_mismatch.cpp
  EXPECTED_TEXT "format"
)

# ---- frozen_format compile-fail tests ----

add_compile_fail_test(
  NAME frozen_format_too_few_args
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_format_too_few_args.cpp
  EXPECTED_TEXT "frozen_format: number of arguments does not match number of format fields"
)

add_compile_fail_test(
  NAME frozen_format_unmatched_brace
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_format_unmatched_brace.cpp
  EXPECTED_TEXT "frozen_format: unmatched '{' in format string"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME frozen_format_field_index
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_format_field_index.cpp
  EXPECTED_TEXT "frozen_format: explicit field index is not supported"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME frozen_format_unsupported_type
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_format_unsupported_type.cpp
  EXPECTED_TEXT "frozen_format: unsupported format type specifier"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME frozen_format_alternate_form
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_format_alternate_form.cpp
  EXPECTED_TEXT "frozen_format: unsupported format type specifier"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME frozen_format_extra_specifier
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_format_extra_specifier.cpp
  EXPECTED_TEXT "frozen_format: unsupported format specifier"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME frozen_format_missing_colon
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_format_missing_colon.cpp
  EXPECTED_TEXT "frozen_format: unsupported format specifier"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME frozen_format_empty_precision
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_format_empty_precision.cpp
  EXPECTED_TEXT "frozen_format: unsupported format specifier"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME frozen_format_zero_width
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_format_zero_width.cpp
  EXPECTED_TEXT "frozen_format: width must be non-zero"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME frozen_format_brace_fill
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_format_brace_fill.cpp
  EXPECTED_TEXT "frozen_format: fill character cannot be '{'"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

if(FROZENCHARS_HAS_CONSTEXPR_FORMAT)
  add_compile_fail_test(
    NAME frozen_std_format_capacity_exceeded
    SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_std_format_capacity_exceeded.cpp
    EXPECTED_TEXT "frozen_std_format: output exceeds Capacity"
    EXPECTED_TEXTS "expression did not evaluate to a constant"
                   "call to immediate function"
  )
endif()

add_compile_fail_test(
  NAME frozen_format_arg_type_mismatch_int
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_format_arg_type_mismatch_int.cpp
  EXPECTED_TEXT "frozen_format: unsupported format type for argument"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME frozen_format_arg_type_mismatch_bool
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_format_arg_type_mismatch_bool.cpp
  EXPECTED_TEXT "frozen_format: unsupported format type for argument"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME frozen_format_arg_type_mismatch_char
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_format_arg_type_mismatch_char.cpp
  EXPECTED_TEXT "frozen_format: unsupported format type for argument"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME frozen_format_arg_type_mismatch_double
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_format_arg_type_mismatch_double.cpp
  EXPECTED_TEXT "frozen_format: unsupported format type for argument"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME frozen_format_arg_type_mismatch_string
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_format_arg_type_mismatch_string.cpp
  EXPECTED_TEXT "frozen_format: unsupported format type for argument"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME frozen_format_unsupported_arg_type
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_format_unsupported_arg_type.cpp
  EXPECTED_TEXT "frozen_format: unsupported format type for argument"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME frozen_format_unmatched_brace2
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_format_unmatched_brace2.cpp
  EXPECTED_TEXT "frozen_format: unmatched '}' in format string"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME frozen_regex_quantifier
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_regex_quantifier.cpp
  EXPECTED_TEXT "quantifiers not supported"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME frozen_regex_unbalanced_paren
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_regex_unbalanced_paren.cpp
  EXPECTED_TEXT "unbalanced parenthesis"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME frozen_regex_empty_pattern
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_regex_empty_pattern.cpp
  EXPECTED_TEXT "empty pattern"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME frozen_regex_max_strings_exceeded
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_regex_max_strings_exceeded.cpp
  EXPECTED_TEXT "exceeds MaxStrings"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME frozen_regex_cartesian_overflow
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_regex_cartesian_overflow.cpp
  EXPECTED_TEXT "exceeds MaxStrings"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME frozen_regex_cartesian_explosion
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_regex_cartesian_explosion.cpp
  EXPECTED_TEXT "exceeds MaxStrings"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME frozen_regex_alt_max_strings_exceeded
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_regex_alt_max_strings_exceeded.cpp
  EXPECTED_TEXT "exceeds MaxStrings"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME frozen_regex_empty_map
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_regex_empty_map.cpp
  EXPECTED_TEXT "regex_map requires at least one enumerated key"
)

add_compile_fail_test(
  NAME frozen_regex_invalid_range
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/frozen_regex_invalid_range.cpp
  EXPECTED_TEXT "invalid character range"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

# ---- chrono compile-fail tests ----

add_compile_fail_test(
  NAME chrono_parse_iso_date_too_short
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/chrono_parse_iso_date_too_short.cpp
  EXPECTED_TEXT "chrono: invalid ISO 8601 date format, expected YYYY-MM-DD"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME chrono_parse_iso_date_bad_format
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/chrono_parse_iso_date_bad_format.cpp
  EXPECTED_TEXT "chrono: invalid ISO 8601 date format"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME chrono_parse_iso_date_bad_month
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/chrono_parse_iso_date_bad_month.cpp
  EXPECTED_TEXT "chrono: invalid month value"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME chrono_parse_iso_date_bad_day
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/chrono_parse_iso_date_bad_day.cpp
  EXPECTED_TEXT "chrono: invalid day value"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME chrono_parse_iso_datetime_bad_format
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/chrono_parse_iso_datetime_bad_format.cpp
  EXPECTED_TEXT "chrono: invalid ISO 8601 datetime format"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME chrono_parse_iso_datetime_utc_year_out_of_range
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/chrono_parse_iso_datetime_utc_year_out_of_range.cpp
  EXPECTED_TEXT "chrono: UTC year out of range 0..9999"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
                 "call to immediate function is not a constant expression"
)

add_compile_fail_test(
  NAME chrono_parse_date_macro_bad_format
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/chrono_parse_date_macro_bad_format.cpp
  EXPECTED_TEXT "chrono: invalid __DATE__ format"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME chrono_parse_tz_offset_bad_format
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/chrono_parse_tz_offset_bad_format.cpp
  EXPECTED_TEXT "chrono: invalid timezone offset format"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME chrono_parse_date_macro_invalid_calendar
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/chrono_parse_date_macro_invalid_calendar.cpp
  EXPECTED_TEXT "chrono: invalid calendar date"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

# ---- constexpr_log compile-fail tests ----

add_compile_fail_test(
  NAME dump_log_diagnostic
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/dump_log_diagnostic.cpp
  EXPECTED_TEXT "DUMPLOG_PROBE_MARKER first line"
  # GCC/Clang は診断にログ文字列を出力する。MSVC は構造化診断のため std::array<char> が
  # バイト列として整形されログ文字列が現れない代わりに、不完全型名が出力される。
  EXPECTED_TEXTS "DUMPLOG_PROBE_MARKER"
                 "use of undefined type 'frozenchars::constexpr_log_dump"
)

add_compile_fail_test(
  NAME constexpr_log_missing_timestamp
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/constexpr_log_missing_timestamp.cpp
  EXPECTED_TEXT "constexpr_log: WithTimestamp requires non-empty Timestamp NTTP (e.g. build_timestamp())"
)



# ---- 監査指摘の回帰テスト (不正入力の拒否) ----

add_compile_fail_test(
  NAME chrono_parse_iso_date_invalid_calendar
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/chrono_parse_iso_date_invalid_calendar.cpp
  EXPECTED_TEXT "chrono: invalid calendar date"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME chrono_parse_iso_date_bad_digits
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/chrono_parse_iso_date_bad_digits.cpp
  EXPECTED_TEXT "chrono: date digits must be decimal"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME hex_decode_odd_length
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/hex_decode_odd_length.cpp
  EXPECTED_TEXT "hex_decode: odd-length hex string"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME hex_decode_invalid_digit
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/hex_decode_invalid_digit.cpp
  EXPECTED_TEXT "invalid hex digit"
  FORBIDDEN_TEXT "parse_hex_color:"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME split_numbers_invalid_token
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/split_numbers_invalid_token.cpp
  EXPECTED_TEXT "split_numbers: token is not a valid number"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME parse_number_bool
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/parse_number_bool.cpp
  EXPECTED_TEXT "ParseNumberTarget"
)

add_compile_fail_test(
  NAME parse_number_int128
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/parse_number_int128.cpp
  EXPECTED_TEXT "ParseNumberTarget"
)

add_compile_fail_test(
  NAME chrono_format_iso_datetime_year_out_of_range
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/chrono_format_iso_datetime_year_out_of_range.cpp
  EXPECTED_TEXT "format_iso_datetime: year must be in 0..9999"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME chrono_format_iso_datetime_year_wrapped
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/chrono_format_iso_datetime_year_wrapped.cpp
  EXPECTED_TEXT "format_iso_datetime: year must be in 0..9999"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME chrono_format_iso_datetime_sys_seconds_min
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/chrono_format_iso_datetime_sys_seconds_min.cpp
  EXPECTED_TEXT "format_iso_datetime: year must be in 0..9999"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME chrono_format_iso_date_invalid_calendar
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/chrono_format_iso_date_invalid_calendar.cpp
  EXPECTED_TEXT "format_iso_date: ymd must be a valid calendar date"
  EXPECTED_TEXTS "expression did not evaluate to a constant"
)

add_compile_fail_test(
  NAME string_ops_pad_left_width_overflow
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/string_ops_pad_left_width_overflow.cpp
  EXPECTED_TEXT "pad_left: Width must be less than SIZE_MAX"
)

find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND AND NOT CMAKE_SYSTEM_NAME STREQUAL "WASI" AND NOT EMSCRIPTEN)
  add_test(
    NAME tools_test
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools_test.py
  )
endif()

add_compile_fail_test(
  NAME make_querystring_empty
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/make_querystring_empty.cpp
  EXPECTED_TEXT "make_querystring requires at least one key-value pair"
)

add_compile_fail_test(
  NAME make_querystring_lone_freezable
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/make_querystring_lone_freezable.cpp
  EXPECTED_TEXT "make_querystring requires key-value pairs or FreezablePair arguments"
)

add_compile_fail_test(
  NAME make_querystring_odd_scalars
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/make_querystring_odd_scalars.cpp
  EXPECTED_TEXT "make_querystring requires complete key-value pairs"
)

add_compile_fail_test(
  NAME make_querystring_unpaired_scalar
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/make_querystring_unpaired_scalar.cpp
  EXPECTED_TEXT "make_querystring requires scalar key-value pairs to be adjacent"
)

add_compile_fail_test(
  NAME string_ops_repeat_overflow
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/string_ops_repeat_overflow.cpp
  EXPECTED_TEXT "repeat: result size overflows size_t"
)

add_compile_fail_test(
  NAME string_ops_repeat_char_overflow
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/string_ops_repeat_char_overflow.cpp
  EXPECTED_TEXT "repeat_char: Count must be less than SIZE_MAX"
)

add_compile_fail_test(
  NAME string_ops_abbreviate_overflow
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/string_ops_abbreviate_overflow.cpp
  EXPECTED_TEXT "abbreviate: MaxLen must be less than SIZE_MAX"
)

add_compile_fail_test(
  NAME string_ops_indent_width_overflow
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/string_ops_indent_width_overflow.cpp
  EXPECTED_TEXT "indent: IndentWidth must be less than SIZE_MAX"
)

add_compile_fail_test(
  NAME string_ops_indent_size_overflow
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/string_ops_indent_size_overflow.cpp
  EXPECTED_TEXT "indent: result size overflows size_t"
)

add_compile_fail_test(
  NAME string_ops_replace_size_overflow
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/string_ops_replace_size_overflow.cpp
  EXPECTED_TEXT "replace: result size overflows size_t"
)

add_compile_fail_test(
  NAME string_ops_convert_linebreak_invalid
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/string_ops_convert_linebreak_invalid.cpp
  EXPECTED_TEXT "convert_linebreak: invalid LineBreak value"
)

