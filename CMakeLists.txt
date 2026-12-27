cmake_minimum_required(VERSION 3.25)

project(orrery_gl
  LANGUAGES C CXX
  DESCRIPTION "Solar System viewer with OpenGL rendering"
  VERSION 1.0.0
)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

# ============================================================================
# Dependencies
# ============================================================================

# System packages are used when present; otherwise pinned releases are
# downloaded, so a fresh checkout builds without a package manager.
include(FetchContent)

find_package(OpenGL REQUIRED)

find_package(glm CONFIG QUIET)
if(NOT TARGET glm::glm)
  FetchContent_Declare(glm
    URL https://github.com/g-truc/glm/archive/refs/tags/1.0.1.tar.gz
    URL_HASH SHA256=9f3174561fd26904b23f0db5e560971cbf9b3cbda0b280f04d5c379d03bf234c
    SYSTEM
  )
  FetchContent_MakeAvailable(glm)
endif()

find_package(glfw3 3.3 CONFIG QUIET)
if(NOT TARGET glfw)
  set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
  set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
  set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(glfw
    URL https://github.com/glfw/glfw/releases/download/3.4/glfw-3.4.zip
    URL_HASH SHA256=b5ec004b2712fd08e8861dc271428f048775200a2df719ccf575143ba749a3e9
    SYSTEM
  )
  FetchContent_MakeAvailable(glfw)
endif()

find_package(GLEW QUIET)
if(NOT TARGET GLEW::GLEW)
  # GLEW ships its CMake project in a subfolder with outdated policies, and it
  # is a single source file, so compile that directly.
  FetchContent_Declare(glew
    URL https://github.com/nigels-com/glew/releases/download/glew-2.2.0/glew-2.2.0.zip
    URL_HASH SHA256=a9046a913774395a095edcc0b0ac2d81c3aacca61787b39839b941e9be14e0d4
    SOURCE_SUBDIR do-not-configure
  )
  FetchContent_MakeAvailable(glew)
  add_library(orrery_glew STATIC "${glew_SOURCE_DIR}/src/glew.c")
  target_include_directories(orrery_glew SYSTEM PUBLIC
    "${glew_SOURCE_DIR}/include")
  target_compile_definitions(orrery_glew PUBLIC GLEW_STATIC GLEW_NO_GLU)
  target_link_libraries(orrery_glew PUBLIC OpenGL::GL)
  add_library(GLEW::GLEW ALIAS orrery_glew)
endif()

FetchContent_Declare(imgui
  URL https://github.com/ocornut/imgui/archive/refs/tags/v1.91.9b.tar.gz
  URL_HASH SHA256=8e1bbc76c71d74fef2fb85db7e7ca8eba13d6a86623c54992b60162db554ffdb
)
FetchContent_MakeAvailable(imgui)
add_library(orrery_imgui STATIC
  "${imgui_SOURCE_DIR}/imgui.cpp"
  "${imgui_SOURCE_DIR}/imgui_draw.cpp"
  "${imgui_SOURCE_DIR}/imgui_tables.cpp"
  "${imgui_SOURCE_DIR}/imgui_widgets.cpp"
  "${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp"
  "${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp"
)
target_include_directories(orrery_imgui SYSTEM PUBLIC "${imgui_SOURCE_DIR}")
target_link_libraries(orrery_imgui PUBLIC glfw PRIVATE ${CMAKE_DL_LIBS})

# ============================================================================
# Targets
# ============================================================================

function(orrery_enable_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE
      /W4 /WX /permissive- /utf-8
      /w14242 /w14254 /w14263 /w14265 /w14287 /we4289
      /w14296 /w14311 /w14545 /w14546 /w14547 /w14549
      /w14555 /w14619 /w14640 /w14826 /w14905 /w14906 /w14928
    )
  else()
    target_compile_options(${target} PRIVATE
      -Wall -Wextra -Wpedantic
      -Wconversion -Wsign-conversion
      -Wshadow -Wformat=2 -Wcast-align
      -Wmissing-declarations -Wold-style-cast
      -Woverloaded-virtual -Wnon-virtual-dtor
      -Wundef -Werror
    )
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
      target_compile_options(${target} PRIVATE -Wstrict-null-sentinel)
    endif()
  endif()
endfunction()

# Everything that needs no window or GL context, so tests can link it alone.
file(GLOB CORE_SOURCES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/src/physics/*.cc"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/simulation/*.cc"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/view/*.cc"
)
add_library(orrery_core STATIC
  ${CORE_SOURCES}
  "${CMAKE_CURRENT_SOURCE_DIR}/src/render/mesh.cc"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/render/sky_frame.cc"
)
target_include_directories(orrery_core PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(orrery_core PUBLIC glm::glm)
orrery_enable_warnings(orrery_core)

file(GLOB APP_SOURCES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cc"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/app/*.cc"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/render/*.cc"
)
list(REMOVE_ITEM APP_SOURCES
  "${CMAKE_CURRENT_SOURCE_DIR}/src/render/mesh.cc"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/render/sky_frame.cc")
add_executable(orrery_gl ${APP_SOURCES})
set_target_properties(orrery_gl PROPERTIES OUTPUT_NAME "orrery-gl")
target_link_libraries(orrery_gl PRIVATE
  orrery_core OpenGL::GL GLEW::GLEW glfw orrery_imgui)
target_include_directories(orrery_gl SYSTEM PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/third_party/stb")
orrery_enable_warnings(orrery_gl)
# Third-party code is exempt from this project's warning level.
if(MSVC)
  set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/src/render/stb_impl.cc"
    PROPERTIES COMPILE_OPTIONS "/w" COMPILE_DEFINITIONS _CRT_SECURE_NO_WARNINGS)
else()
  set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/src/render/stb_impl.cc"
    PROPERTIES COMPILE_OPTIONS "-w")
endif()

# Textures are looked up next to the executable. The stamp makes a changed
# asset get copied even when nothing needs relinking.
file(GLOB_RECURSE ASSET_FILES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/*")
set(ASSET_STAMP "${CMAKE_CURRENT_BINARY_DIR}/assets-$<CONFIG>.stamp")
add_custom_command(
  OUTPUT "${ASSET_STAMP}"
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_CURRENT_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:orrery_gl>/assets"
  COMMAND ${CMAKE_COMMAND} -E touch "${ASSET_STAMP}"
  DEPENDS ${ASSET_FILES}
  COMMENT "Copying assets next to the executable"
  VERBATIM
)
add_custom_target(orrery_assets DEPENDS "${ASSET_STAMP}")
add_dependencies(orrery_gl orrery_assets)

# Finds the executable wherever the generator puts it.
add_custom_target(run COMMAND orrery_gl USES_TERMINAL VERBATIM)

# ============================================================================
# Tests
# ============================================================================

enable_testing()

# One executable per tests/*_tests.cc file.
file(GLOB TEST_SOURCES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/tests/*_tests.cc")
foreach(test_source IN LISTS TEST_SOURCES)
  get_filename_component(test_name "${test_source}" NAME_WE)
  add_executable(${test_name} "${test_source}")
  target_link_libraries(${test_name} PRIVATE orrery_core)
  orrery_enable_warnings(${test_name})
  add_test(NAME ${test_name} COMMAND ${test_name})
endforeach()

add_test(NAME help_exits_cleanly COMMAND orrery_gl --help)

install(TARGETS orrery_gl RUNTIME DESTINATION bin)
install(DIRECTORY assets DESTINATION bin)
