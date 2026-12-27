cmake_minimum_required(VERSION 3.22)

project(PndxRetro
  VERSION 0.2.0
  DESCRIPTION "PNDX RETRO — Plateforme d'emulation modulaire et multiplateforme"
  LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(PNDX_BUILD_TESTS "Build automated unit and integration tests" ON)

# -----------------------------------------------------------------------------
# SDL2 discovery (macOS Homebrew, Linux apt/pkg-config, Windows)
# -----------------------------------------------------------------------------
find_package(SDL2 QUIET)
if(TARGET SDL2::SDL2)
  set(PNDX_SDL2_TARGET SDL2::SDL2)
elseif(SDL2_FOUND)
  add_library(pndx_sdl2 INTERFACE)
  target_include_directories(pndx_sdl2 INTERFACE ${SDL2_INCLUDE_DIRS})
  target_link_libraries(pndx_sdl2 INTERFACE ${SDL2_LIBRARIES})
  set(PNDX_SDL2_TARGET pndx_sdl2)
else()
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
  set(PNDX_SDL2_TARGET PkgConfig::SDL2)
endif()

include(cmake/FetchDependencies.cmake)

# -----------------------------------------------------------------------------
# Core library (business logic, emulation host, runner, installer, optimizer)
# -----------------------------------------------------------------------------
add_library(pndx_core STATIC
  src/app/Paths.cpp
  src/core/Logger.cpp
  src/core/Config.cpp
  src/core/SystemCatalog.cpp
  src/bios/Sha256.cpp
  src/bios/BiosManager.cpp
  src/emulation/LibretroHost.cpp
  src/emulation/CoreManager.cpp
  src/emulation/CoreInstaller.cpp
  src/emulation/EmulatorRunner.cpp
  src/library/GameLibrary.cpp
  src/optimizer/HardwareProbe.cpp
  src/optimizer/SmartOptimizer.cpp
  src/input/InputManager.cpp
)

target_include_directories(pndx_core PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_compile_features(pndx_core PUBLIC cxx_std_20)
target_compile_definitions(pndx_core PUBLIC
  PNDX_RETRO_VERSION="${PROJECT_VERSION}"
  SDL_MAIN_HANDLED
)
target_link_libraries(pndx_core PUBLIC
  pndx_json
  ${PNDX_SDL2_TARGET}
  ${CMAKE_DL_LIBS}
)

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
  target_compile_options(pndx_core PRIVATE -Wall -Wextra -Wpedantic)
elseif(MSVC)
  target_compile_options(pndx_core PRIVATE /W4)
endif()

# -----------------------------------------------------------------------------
# Desktop Application (SDL2 + Dear ImGui PS4 UI)
# -----------------------------------------------------------------------------
add_executable(pndx-retro
  src/main.cpp
  src/app/Application.cpp
  src/ui/Theme.cpp
  src/ui/MainUI.cpp
)

target_include_directories(pndx-retro PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_link_libraries(pndx-retro PRIVATE
  pndx_core
  pndx_imgui
)

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
  target_compile_options(pndx-retro PRIVATE -Wall -Wextra -Wpedantic)
elseif(MSVC)
  target_compile_options(pndx-retro PRIVATE /W4)
endif()

install(TARGETS pndx-retro
  RUNTIME DESTINATION bin
)

# -----------------------------------------------------------------------------
# Automated Tests (CTest)
# -----------------------------------------------------------------------------
if(PNDX_BUILD_TESTS)
  enable_testing()

  add_library(pndx_test_core SHARED
    tests/test_dummy_core.c
  )
  set_target_properties(pndx_test_core PROPERTIES
    C_STANDARD 11
    C_STANDARD_REQUIRED ON
  )

  function(pndx_add_test target_name source_file)
    add_executable(${target_name} ${source_file})
    target_include_directories(${target_name} PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/src"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests"
    )
    target_link_libraries(${target_name} PRIVATE pndx_core)
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
      target_compile_options(${target_name} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME ${target_name} COMMAND ${target_name})
  endfunction()

  pndx_add_test(test_core_and_catalog tests/test_core_and_catalog.cpp)
  pndx_add_test(test_optimizer tests/test_optimizer.cpp)
  pndx_add_test(test_library_and_bios tests/test_library_and_bios.cpp)
  pndx_add_test(test_libretro_host tests/test_libretro_host.cpp)
  pndx_add_test(test_core_installer tests/test_core_installer.cpp)

  target_compile_definitions(test_libretro_host PRIVATE
    PNDX_TEST_CORE_PATH="$<TARGET_FILE:pndx_test_core>"
  )
  add_dependencies(test_libretro_host pndx_test_core)

  target_compile_definitions(test_core_installer PRIVATE
    PNDX_TEST_CORE_PATH="$<TARGET_FILE:pndx_test_core>"
  )
  add_dependencies(test_core_installer pndx_test_core)
endif()
