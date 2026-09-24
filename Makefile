# ============================================================================
# Makefile for 3D N-body Gravitational Simulation
# ============================================================================
# This Makefile builds a high-performance physics simulation with OpenGL
# rendering using GLFW, GLEW, and GLM libraries.
# ============================================================================

# Compiler and flags
CXX         := g++

# Base flags (warnings and C++ standard)
BASE_FLAGS  := -std=c++20 -MMD -MP \
               -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion \
               -Wshadow -Wformat=2 -Wcast-align -Wmissing-declarations \
               -Wold-style-cast -Woverloaded-virtual -Wnon-virtual-dtor \
               -Wstrict-null-sentinel -Wstrict-overflow=2 -Wundef -Werror

DEBUG_FLAGS := -g -O0 -DDEBUG
RELEASE_FLAGS := -O3 -DNDEBUG

# PKG-CONFIG flags (with GLM fallback for header-only library)
PKG_FLAGS   := $(shell pkg-config --cflags glfw3 glew glm 2>/dev/null)

CXXFLAGS    := $(BASE_FLAGS) $(PKG_FLAGS)

# Directories
SRC_DIR     := src
TEST_DIR    := tests
BUILD_DIR   := build
BIN_DIR     := bin
INCLUDE_DIR := include

# Output executable
TARGET      := $(BIN_DIR)/gravity-sim
TEST_TARGET := $(BIN_DIR)/physics_tests

# Source files (recursive, supports subdirectories)
SOURCES     := $(shell find $(SRC_DIR) -name '*.cc')
OBJECTS     := $(patsubst $(SRC_DIR)/%.cc,$(BUILD_DIR)/%.o,$(SOURCES))
DEPENDS     := $(OBJECTS:.o=.d)
# Sources needed by physics_tests: physics itself, plus the other pure
# (non-GL) computational modules that are also unit-tested -- grid mesh
# generation and orbital mechanics. Keep in sync with CMakeLists.txt's
# TEST_SOURCES.
TEST_LIB_SOURCES := $(wildcard $(SRC_DIR)/physics/*.cc) \
                     $(SRC_DIR)/render/mesh.cc \
                     $(SRC_DIR)/simulation/orbital_elements.cc
TEST_SOURCES := $(TEST_DIR)/physics_tests.cc
TEST_OBJECTS := $(patsubst $(TEST_DIR)/%.cc,$(BUILD_DIR)/$(TEST_DIR)/%.o,$(TEST_SOURCES)) \
                $(patsubst $(SRC_DIR)/%.cc,$(BUILD_DIR)/%.o,$(TEST_LIB_SOURCES))
TEST_DEPENDS := $(TEST_OBJECTS:.o=.d)

# Include paths
INCLUDES    := -I$(INCLUDE_DIR)

# Libraries (using pkg-config for portability)
LDFLAGS     := $(shell pkg-config --libs glfw3 glew) -lGL

# ============================================================================
# Targets
# ============================================================================

.PHONY: all build clean run test release debug help install

# Default target
all: build

# Build the project
build: $(TARGET)
	@echo "✓ Build complete: $(TARGET)"

# Debug build with debugging symbols
debug: CXXFLAGS := $(BASE_FLAGS) $(PKG_FLAGS) $(DEBUG_FLAGS)
debug: clean build
	@echo "✓ Debug build complete"

# Release build with optimizations
release: CXXFLAGS := $(BASE_FLAGS) $(PKG_FLAGS) $(RELEASE_FLAGS)
release: clean build
	@echo "✓ Release build complete"

# Link executable
$(TARGET): $(OBJECTS) | $(BIN_DIR)
	$(CXX) -o $@ $^ $(LDFLAGS)

# Compile source files
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.cc
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

$(BUILD_DIR)/$(TEST_DIR)/%.o: $(TEST_DIR)/%.cc
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

$(BIN_DIR):
	mkdir -p $(BIN_DIR)

# Run the executable
run: build
	./$(TARGET)

# Run physics tests
test: $(TEST_TARGET)
	./$(TEST_TARGET)

$(TEST_TARGET): $(TEST_OBJECTS) | $(BIN_DIR)
	$(CXX) -o $@ $^

# Clean build artifacts
clean:
	@echo "Cleaning build artifacts..."
	rm -rf $(BUILD_DIR) $(BIN_DIR)
	@echo "✓ Clean complete"

# Show help
help:
	@echo "Gravity Simulation - Makefile Targets"
	@echo "======================================"
	@echo "  make build       - Build the project (default)"
	@echo "  make debug       - Build with debugging symbols"
	@echo "  make release     - Build with optimizations"
	@echo "  make test        - Build and run physics tests"
	@echo "  make run         - Build and run the executable"
	@echo "  make clean       - Remove build artifacts"
	@echo "  make install     - Install to /usr/local/bin/"
	@echo "  make help        - Show this help message"
	@echo ""
	@echo "Parallel builds:"
	@echo "  make -j          - Use all available cores"
	@echo "  make -j4         - Use 4 parallel jobs"
	@echo ""
	@echo "Requirements:"
	@echo "  - GLFW3 (glfw3-dev)"
	@echo "  - GLEW (libglew-dev)"
	@echo "  - GLM (libglm-dev) - header-only, auto-detected"
	@echo "  - OpenGL 3.3+"

# Install target (user must run with sudo if needed)
install: release
	@echo "Installing $(TARGET) to /usr/local/bin/"
	cp $(TARGET) /usr/local/bin/gravity-sim
	@echo "✓ Installation complete"
	@echo "Note: If you don't have write permissions, run: sudo make install"

# ============================================================================
# Include auto-generated dependencies
# ============================================================================
-include $(DEPENDS) $(TEST_DEPENDS)
