cmake_minimum_required(VERSION 3.25)

project(frozenchars_subproject_consumer LANGUAGES CXX)

if(NOT DEFINED FROZENCHARS_SOURCE_DIR OR "${FROZENCHARS_SOURCE_DIR}" STREQUAL "")
  message(FATAL_ERROR "FROZENCHARS_SOURCE_DIR is required")
endif()

if(SUB_PROJECT_PRE_FOUND_GLAZE)
  find_package(glaze CONFIG REQUIRED)
  if(NOT glaze_FOUND OR NOT TARGET glaze::glaze)
    message(FATAL_ERROR "glaze was not found before add_subdirectory")
  endif()
endif()

set(BUILD_TEST ON)
add_subdirectory("${FROZENCHARS_SOURCE_DIR}" frozenchars)

if(NOT TARGET frozenchars::frozenchars)
  message(FATAL_ERROR "frozenchars target is unavailable")
endif()

if(TARGET smoke_mod_core)
  message(FATAL_ERROR "embedded frozenchars unexpectedly enabled its test targets")
endif()

if(SUB_PROJECT_PRE_FOUND_GLAZE AND NOT FROZENCHARS_ENABLE_GLAZE AND TARGET frozenchars::glaze)
  message(FATAL_ERROR "FROZENCHARS_ENABLE_GLAZE=OFF still created frozenchars::glaze with parent glaze_FOUND")
endif()
