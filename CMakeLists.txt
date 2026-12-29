cmake_minimum_required(VERSION 3.25)

set(FROZENCHARS_VERSION "0.10.3")

project(frozenchars VERSION ${FROZENCHARS_VERSION} LANGUAGES CXX)

option(BUILD_TEST "Enable tests" ${PROJECT_IS_TOP_LEVEL})
option(FROZENCHARS_ENABLE_GLAZE "Enable glaze integration when glaze is available" ON)

if(PROJECT_IS_TOP_LEVEL)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
    set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

    add_compile_options(
        # 警告オプションは GCC / Clang 系 / MSVC の 3 種に集約（AppleClang は Clang に含める）
        $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall>
        $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wextra>
        $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-pedantic>
        # 意図的な deprecated API 呼び出しはテスト側で deprecated_warning_guard.hpp により抑止する
        $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Werror=deprecated-declarations>
        $<$<CXX_COMPILER_ID:MSVC>:/W4>
    )
endif()

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

add_library(frozenchars INTERFACE)
add_library(frozenchars::frozenchars ALIAS frozenchars)
target_compile_features(frozenchars INTERFACE cxx_std_23)
# $<CXX_COMPILER_FRONTEND_VARIANT> genex は CMake 3.30 以降でのみ使える。
# 3.25-3.29 では構成時の CMAKE_CXX_COMPILER_FRONTEND_VARIANT から定数を埋め込む。
# そのため <3.30 で構成したパッケージを別フロントエンドのコンパイラで消費する場合は
# 3.30+ で構成し直す必要がある（インストール後の target に定数が残るため）。
if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.30)
    set(_frozenchars_frontend_gnu "$<CXX_COMPILER_FRONTEND_VARIANT:GNU>")
    set(_frozenchars_frontend_msvc "$<CXX_COMPILER_FRONTEND_VARIANT:MSVC>")
elseif(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "GNU")
    set(_frozenchars_frontend_gnu "1")
    set(_frozenchars_frontend_msvc "0")
elseif(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    set(_frozenchars_frontend_gnu "0")
    set(_frozenchars_frontend_msvc "1")
else()
    # variant 変数が未定義の環境向けの最終フォールバック
    set(_frozenchars_frontend_gnu "$<NOT:$<PLATFORM_ID:Windows>>")
    set(_frozenchars_frontend_msvc "$<PLATFORM_ID:Windows>")
endif()
target_compile_options(frozenchars INTERFACE
    $<$<AND:$<COMPILE_LANGUAGE:CXX>,$<CXX_COMPILER_ID:GNU>>:-fconstexpr-ops-limit=2147483647>
    $<$<AND:$<COMPILE_LANGUAGE:CXX>,$<CXX_COMPILER_ID:GNU>>:-fconstexpr-loop-limit=100000000>
    $<$<AND:$<COMPILE_LANGUAGE:CXX>,$<CXX_COMPILER_ID:Clang,AppleClang>,${_frozenchars_frontend_gnu}>:-fconstexpr-steps=100000000>
    # clang-cl は MSVC フロントエンドのため /clang: 経由で clang オプションを渡す
    $<$<AND:$<COMPILE_LANGUAGE:CXX>,$<CXX_COMPILER_ID:Clang,AppleClang>,${_frozenchars_frontend_msvc}>:/clang:-fconstexpr-steps=100000000>
    $<$<AND:$<COMPILE_LANGUAGE:CXX>,$<CXX_COMPILER_ID:MSVC>,${_frozenchars_frontend_msvc}>:/constexpr:steps10000000>
)
unset(_frozenchars_frontend_gnu)
unset(_frozenchars_frontend_msvc)

target_include_directories(frozenchars
    INTERFACE
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

if(FROZENCHARS_ENABLE_GLAZE)
    find_package(glaze CONFIG QUIET)
endif()
if(FROZENCHARS_ENABLE_GLAZE AND glaze_FOUND)
    add_library(frozenchars_glaze INTERFACE)
    add_library(frozenchars::glaze ALIAS frozenchars_glaze)
    set_target_properties(frozenchars_glaze PROPERTIES EXPORT_NAME glaze)
    target_link_libraries(frozenchars_glaze INTERFACE frozenchars glaze::glaze)
endif()

install(TARGETS frozenchars
    EXPORT frozencharsTargets
)
if(TARGET frozenchars_glaze)
    install(TARGETS frozenchars_glaze
        EXPORT frozencharsGlazeTargets
    )
endif()
install(FILES
    ${CMAKE_CURRENT_SOURCE_DIR}/include/frozenchars.hpp
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)
install(DIRECTORY
    ${CMAKE_CURRENT_SOURCE_DIR}/include/frozenchars
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
  )

write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/frozencharsConfigVersion.cmake"
    VERSION ${FROZENCHARS_VERSION}
    COMPATIBILITY SameMajorVersion
    ARCH_INDEPENDENT
)

configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/frozencharsConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/frozencharsConfig.cmake"
    INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/frozenchars"
)

install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/frozencharsConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/frozencharsConfigVersion.cmake"
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/frozenchars"
)

install(EXPORT frozencharsTargets
    FILE frozencharsTargets.cmake
    NAMESPACE frozenchars::
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/frozenchars"
)
if(TARGET frozenchars_glaze)
    install(EXPORT frozencharsGlazeTargets
        FILE frozencharsGlazeTargets.cmake
        NAMESPACE frozenchars::
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/frozenchars"
    )
endif()

if(PROJECT_IS_TOP_LEVEL AND BUILD_TEST)
    enable_testing()
    add_subdirectory(test)
endif()
