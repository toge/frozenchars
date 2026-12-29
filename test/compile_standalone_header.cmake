# ヘッダ単体インクルードを1件検証するスクリプト。
#
# add_standalone_header_test() が ctest のテストとして登録し、`ctest` から
# `cmake -D... -P compile_standalone_header.cmake` として実行される。
#
# 必須変数: HEADER / CXX_COMPILER / FLAGS / INCLUDE_DIR / OUT_FLAG / INC_FLAG /
#           COMPILE_FLAG / WORK_DIR

cmake_minimum_required(VERSION 3.25)

foreach(_required HEADER CXX_COMPILER FLAGS INCLUDE_DIR OUT_FLAG INC_FLAG COMPILE_FLAG WORK_DIR)
  if(NOT DEFINED ${_required})
    message(FATAL_ERROR "${_required} must be set")
  endif()
endforeach()

file(MAKE_DIRECTORY "${WORK_DIR}")
string(REPLACE "/" "_" _name "${HEADER}")
set(_source "${WORK_DIR}/${_name}.cpp")
set(_object "${WORK_DIR}/${_name}.o")
file(WRITE "${_source}" "#include \"${HEADER}\"\n")

# 空白を含むパス等のクォートを保つため、run_compile_fail.cmake と同じく
# ネイティブコマンドの構文でフラグ列を分解する。
separate_arguments(_flags NATIVE_COMMAND "${FLAGS}")
execute_process(
  COMMAND "${CXX_COMPILER}" ${_flags} "${INC_FLAG}${INCLUDE_DIR}" "${COMPILE_FLAG}" "${_source}" "${OUT_FLAG}${_object}"
  RESULT_VARIABLE COMPILE_RESULT
  OUTPUT_VARIABLE COMPILE_OUTPUT
  ERROR_VARIABLE COMPILE_OUTPUT
)

file(REMOVE "${_object}")

if(NOT COMPILE_RESULT EQUAL 0)
  message(FATAL_ERROR "standalone include ${HEADER} failed (${COMPILE_RESULT})\n${COMPILE_OUTPUT}")
endif()
