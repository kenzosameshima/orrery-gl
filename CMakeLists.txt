cmake_minimum_required(VERSION 3.20)

project(orrery_gl
  LANGUAGES CXX
  DESCRIPTION "3D N-body Gravitational Simulation with OpenGL Rendering"
  VERSION 1.0.0
)

# C++20 with strict standard compliance
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Recursive source discovery (supports subdirectories)
file(GLOB_RECURSE SOURCES
  "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cc"
)
file(GLOB_RECURSE HEADERS
  "${CMAKE_CURRENT_SOURCE_DIR}/include/*.h"
  "${CMAKE_CURRENT_SOURCE_DIR}/include/*.hpp"
)

# Sources needed by physics_tests: physics itself, plus the other pure
# (non-GL) computational modules that are also unit-tested -- grid mesh
# generation and orbital mechanics.
set(TEST_SOURCES
  "${CMAKE_CURRENT_SOURCE_DIR}/src/physics/body.cc"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/physics/collisions.cc"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/physics/conservation.cc"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/physics/integration.cc"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/physics/pairwise_solver.cc"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/physics/physics_engine.cc"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/render/mesh.cc"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/simulation/orbital_elements.cc"
)

# Create executable
add_executable(orrery_gl ${SOURCES} ${HEADERS})

target_include_directories(orrery_gl
	PRIVATE
		${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Libraries
find_package(OpenGL REQUIRED)
find_package(GLEW REQUIRED)
find_package(glfw3 3.3 REQUIRED CONFIG)
find_package(glm CONFIG QUIET)  # Header-only, optional

target_link_libraries(orrery_gl
  PRIVATE
    OpenGL::GL
    GLEW::GLEW
    glfw
)

# Compiler warnings (matching Makefile strictness)
if(MSVC)
  target_compile_options(orrery_gl PRIVATE
    /W4 /permissive-
    /w14242 /w14254 /w14263 /w14265 /w14287 /we4289
    /w14296 /w14311 /w14545 /w14546 /w14547 /w14549
    /w14555 /w14619 /w14640 /w14826 /w14905 /w14906 /w14928
  )
else()
  target_compile_options(orrery_gl PRIVATE
    -std=c++20
    -Wall -Wextra -Wpedantic
    -Wconversion -Wsign-conversion
    -Wshadow -Wformat=2 -Wcast-align
    -Wmissing-declarations -Wold-style-cast
    -Woverloaded-virtual -Wnon-virtual-dtor
    -Wstrict-null-sentinel -Wstrict-overflow=2
    -Wundef -Werror
  )
endif()

# ============================================================================
# Build output configuration
# ============================================================================

# Set build and bin directories (matching Makefile structure)
set_target_properties(orrery_gl PROPERTIES
  OUTPUT_NAME "orrery-gl"
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

# ============================================================================
# Tests
# ============================================================================

enable_testing()

add_executable(physics_tests
  "${CMAKE_CURRENT_SOURCE_DIR}/tests/physics_tests.cc"
  ${TEST_SOURCES}
)

target_include_directories(physics_tests
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

if(MSVC)
  target_compile_options(physics_tests PRIVATE
    /W4 /permissive-
    /w14242 /w14254 /w14263 /w14265 /w14287 /we4289
    /w14296 /w14311 /w14545 /w14546 /w14547 /w14549
    /w14555 /w14619 /w14640 /w14826 /w14905 /w14906 /w14928
  )
else()
  target_compile_options(physics_tests PRIVATE
    -std=c++20
    -Wall -Wextra -Wpedantic
    -Wconversion -Wsign-conversion
    -Wshadow -Wformat=2 -Wcast-align
    -Wmissing-declarations -Wold-style-cast
    -Woverloaded-virtual -Wnon-virtual-dtor
    -Wstrict-null-sentinel -Wstrict-overflow=2
    -Wundef -Werror
  )
endif()

set_target_properties(physics_tests PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

add_test(NAME physics_tests COMMAND physics_tests)

# ============================================================================
# Install configuration (optional)
# ============================================================================

install(TARGETS orrery_gl
  RUNTIME DESTINATION bin
)

# Print build configuration
message(STATUS "")
message(STATUS "Orrery-GL Configuration:")
message(STATUS "  C++ Standard: C++20")
message(STATUS "  Build Type: ${CMAKE_BUILD_TYPE}")
message(STATUS "  Compiler: ${CMAKE_CXX_COMPILER}")
message(STATUS "")
message(STATUS "Build with:")
message(STATUS "  cmake -B build")
message(STATUS "  cmake --build build --parallel")
message(STATUS "  ctest --test-dir build --output-on-failure")
message(STATUS "")
message(STATUS "Or use the Makefile for convenience:")
message(STATUS "  make -j")
message(STATUS "")
