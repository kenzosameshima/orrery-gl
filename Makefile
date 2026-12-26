# Convenience wrapper around CMake, which owns the build configuration.

BUILD_DIR ?= build
CONFIG    ?= Release

.PHONY: all build debug release run test install clean

all: build

build:
	cmake -B $(BUILD_DIR) -DCMAKE_BUILD_TYPE=$(CONFIG)
	cmake --build $(BUILD_DIR) --config $(CONFIG) --parallel

debug:
	$(MAKE) build CONFIG=Debug

release:
	$(MAKE) build CONFIG=Release

run: build
	cmake --build $(BUILD_DIR) --config $(CONFIG) --target run

test: build
	ctest --test-dir $(BUILD_DIR) -C $(CONFIG) --output-on-failure

install: build
	cmake --install $(BUILD_DIR) --config $(CONFIG)

clean:
	cmake -E rm -rf $(BUILD_DIR)
