# Convenience wrapper around CMake, which owns the build configuration.

BUILD_DIR ?= build
CONFIG    ?= Release

.PHONY: all build debug release run test install clean

all: build

build:
	cmake -B $(BUILD_DIR) -DCMAKE_BUILD_TYPE=$(CONFIG)
	cmake --build $(BUILD_DIR) --parallel

debug:
	$(MAKE) build CONFIG=Debug

release:
	$(MAKE) build CONFIG=Release

run: build
	./$(BUILD_DIR)/bin/orrery-gl

test: build
	ctest --test-dir $(BUILD_DIR) --output-on-failure

install: build
	cmake --install $(BUILD_DIR)

clean:
	cmake -E rm -rf $(BUILD_DIR)
