include(FetchContent)

if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)
endif()

set(PNDX_IMGUI_DIR "" CACHE PATH "Optional local path to Dear ImGui source directory")
set(PNDX_JSON_INCLUDE_DIR "" CACHE PATH "Optional local path to nlohmann/json include directory")

# -----------------------------------------------------------------------------
# nlohmann/json (single header)
# -----------------------------------------------------------------------------
if(PNDX_JSON_INCLUDE_DIR AND EXISTS "${PNDX_JSON_INCLUDE_DIR}/nlohmann/json.hpp")
  set(PNDX_JSON_RESOLVED_INCLUDE "${PNDX_JSON_INCLUDE_DIR}")
else()
  FetchContent_Declare(
    nlohmann_json_headers
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/include.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  )
  FetchContent_MakeAvailable(nlohmann_json_headers)
  if(EXISTS "${nlohmann_json_headers_SOURCE_DIR}/single_include/nlohmann/json.hpp")
    set(PNDX_JSON_RESOLVED_INCLUDE "${nlohmann_json_headers_SOURCE_DIR}/single_include")
  else()
    set(PNDX_JSON_RESOLVED_INCLUDE "${nlohmann_json_headers_SOURCE_DIR}/include")
  endif()
endif()

add_library(pndx_json INTERFACE)
target_include_directories(pndx_json INTERFACE "${PNDX_JSON_RESOLVED_INCLUDE}")

# -----------------------------------------------------------------------------
# Dear ImGui v1.91.8 (SDL2 + SDL_Renderer2 backend)
# -----------------------------------------------------------------------------
if(PNDX_IMGUI_DIR AND EXISTS "${PNDX_IMGUI_DIR}/imgui.cpp")
  set(PNDX_IMGUI_RESOLVED_DIR "${PNDX_IMGUI_DIR}")
else()
  FetchContent_Declare(
    dear_imgui
    URL https://github.com/ocornut/imgui/archive/refs/tags/v1.91.8.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  )
  FetchContent_MakeAvailable(dear_imgui)
  set(PNDX_IMGUI_RESOLVED_DIR "${dear_imgui_SOURCE_DIR}")
endif()

add_library(pndx_imgui STATIC
  "${PNDX_IMGUI_RESOLVED_DIR}/imgui.cpp"
  "${PNDX_IMGUI_RESOLVED_DIR}/imgui_draw.cpp"
  "${PNDX_IMGUI_RESOLVED_DIR}/imgui_tables.cpp"
  "${PNDX_IMGUI_RESOLVED_DIR}/imgui_widgets.cpp"
  "${PNDX_IMGUI_RESOLVED_DIR}/backends/imgui_impl_sdl2.cpp"
  "${PNDX_IMGUI_RESOLVED_DIR}/backends/imgui_impl_sdlrenderer2.cpp"
)

target_include_directories(pndx_imgui PUBLIC
  "${PNDX_IMGUI_RESOLVED_DIR}"
  "${PNDX_IMGUI_RESOLVED_DIR}/backends"
)
target_compile_features(pndx_imgui PUBLIC cxx_std_17)
target_compile_definitions(pndx_imgui PUBLIC SDL_MAIN_HANDLED)
target_link_libraries(pndx_imgui PUBLIC ${PNDX_SDL2_TARGET})
