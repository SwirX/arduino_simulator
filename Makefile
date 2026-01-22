# Maze Robot Simulator Makefile
# Cross-platform build system for Linux and Windows

# ============================================================================
# Platform Detection
# ============================================================================

ifeq ($(OS),Windows_NT)
    PLATFORM := WINDOWS
    EXE_EXT := .exe
    LIB_EXT := .dll
    LIB_PREFIX :=
    PATH_SEP := \\
    RM := del /Q
    RMDIR := rmdir /S /Q
    MKDIR := mkdir
else
    PLATFORM := LINUX
    EXE_EXT :=
    LIB_EXT := .so
    LIB_PREFIX := lib
    PATH_SEP := /
    RM := rm -f
    RMDIR := rm -rf
    MKDIR := mkdir -p
endif

# ============================================================================
# Compilers
# ============================================================================

CC = gcc
CXX = g++

# ============================================================================
# Raylib Configuration
# ============================================================================

ifeq ($(PLATFORM),WINDOWS)
    # Windows: Try pkg-config first, fallback to common paths
    RAYLIB_CFLAGS := $(shell pkg-config --cflags raylib 2>/dev/null)
    RAYLIB_LIBS := $(shell pkg-config --libs raylib 2>/dev/null)
    ifeq ($(RAYLIB_LIBS),)
        # Fallback for Windows without pkg-config
        RAYLIB_CFLAGS := -I/mingw64/include
        RAYLIB_LIBS := -L/mingw64/lib -lraylib -lopengl32 -lgdi32 -lwinmm
    endif
    PLATFORM_LIBS := -lws2_32
else
    # Linux: Use pkg-config
    RAYLIB_CFLAGS := $(shell pkg-config --cflags raylib 2>/dev/null)
    RAYLIB_LIBS := $(shell pkg-config --libs raylib 2>/dev/null || echo "-lraylib")
    PLATFORM_LIBS := -ldl -lpthread
endif

# ============================================================================
# Compiler Flags
# ============================================================================

INCLUDES = -Isrc -Isrc/core -Isrc/utils -Isrc/sim -Isrc/hal -Isrc/firmware -Isrc/tools
CFLAGS = -Wall -Wextra -std=c99 $(RAYLIB_CFLAGS) $(INCLUDES)
CXXFLAGS = -Wall -Wextra -std=c++17 $(RAYLIB_CFLAGS) $(INCLUDES)
LDFLAGS =
LIBS = $(RAYLIB_LIBS) -lm $(PLATFORM_LIBS) -lstdc++

# Position Independent Code for shared libraries
SHARED_CFLAGS = -fPIC
SHARED_LDFLAGS = -shared

# Debug/Release modes
ifdef DEBUG
    CFLAGS += -g -O0 -DDEBUG
    CXXFLAGS += -g -O0 -DDEBUG
else
    CFLAGS += -O2
    CXXFLAGS += -O2
endif

# ============================================================================
# Directories
# ============================================================================

SRC_DIR = src
BUILD_DIR = build
BIN_DIR = bin

# ============================================================================
# Source Files
# ============================================================================

CORE_SRC_C = $(wildcard src/core/*.c)
CORE_SRC_CPP = $(wildcard src/core/*.cpp)
UTILS_SRC = $(wildcard src/utils/*.c)
HAL_SRC_CPP = $(wildcard src/hal/*.cpp)
RENDER_SRC = src/sim/render.c

# Firmware sources - brain.c is separate for plugin mode
FIRMWARE_SRC = src/firmware/brain.c
BRAIN_PLUGIN_SRC = src/firmware/brain_plugin.cpp

# Main application
MAIN_SRC = src/sim/main.cpp
EDITOR_SRC = src/tools/editor.c

# ============================================================================
# Object Files
# ============================================================================

CORE_OBJS_C = $(patsubst src/core/%.c,$(BUILD_DIR)/%.o,$(CORE_SRC_C))
CORE_OBJS_CPP = $(patsubst src/core/%.cpp,$(BUILD_DIR)/%.o,$(CORE_SRC_CPP))
CORE_OBJS = $(CORE_OBJS_C) $(CORE_OBJS_CPP)

UTILS_OBJS = $(patsubst src/utils/%.c,$(BUILD_DIR)/%.o,$(UTILS_SRC))
HAL_OBJS = $(patsubst src/hal/%.cpp,$(BUILD_DIR)/%.o,$(HAL_SRC_CPP))
RENDER_OBJ = $(BUILD_DIR)/render.o

FIRMWARE_OBJ = $(BUILD_DIR)/brain.o
BRAIN_PLUGIN_OBJ = $(BUILD_DIR)/brain_plugin.o
MAIN_OBJ = $(BUILD_DIR)/main.o
EDITOR_OBJ = $(BUILD_DIR)/editor.o

# Shared objects for main targets (without firmware for plugin mode)
SHARED_OBJS = $(CORE_OBJS) $(UTILS_OBJS) $(HAL_OBJS) $(RENDER_OBJ) $(BRAIN_PLUGIN_OBJ)

# ============================================================================
# Targets
# ============================================================================

SIM_TARGET = $(BIN_DIR)/maze_sim$(EXE_EXT)
EDITOR_TARGET = $(BIN_DIR)/robot_editor$(EXE_EXT)
BRAIN_PLUGIN_LIB = $(BUILD_DIR)/$(LIB_PREFIX)brain_plugin$(LIB_EXT)

# ============================================================================
# Build Rules
# ============================================================================

.PHONY: all dirs clean run run-plugin debug release install-deps install-raylib help sim editor plugin

# Default target
all: dirs $(SIM_TARGET) $(EDITOR_TARGET)

# Create directories
dirs:
	@$(MKDIR) $(BUILD_DIR) 2>/dev/null || true
	@$(MKDIR) $(BIN_DIR) 2>/dev/null || true

# ============================================================================
# Main Simulator
# ============================================================================

# Link with built-in brain (no plugin)
$(SIM_TARGET): $(SHARED_OBJS) $(FIRMWARE_OBJ) $(MAIN_OBJ) | dirs
	$(CXX) $^ -o $@ $(LDFLAGS) $(LIBS)
	@echo "Build complete: $@"
	@echo "Run with --plugin flag for hot-reload support"

# Simulator only
sim: dirs $(SIM_TARGET)

# ============================================================================
# Robot Editor
# ============================================================================

$(EDITOR_TARGET): $(SHARED_OBJS) $(EDITOR_OBJ) | dirs
	$(CXX) $^ -o $@ $(LDFLAGS) $(LIBS)
	@echo "Build complete: $@"

editor: dirs $(EDITOR_TARGET)

# ============================================================================
# Brain Plugin (shared library for hot-reload)
# ============================================================================

plugin: dirs $(BRAIN_PLUGIN_LIB)
	@echo "Brain plugin built: $(BRAIN_PLUGIN_LIB)"

$(BRAIN_PLUGIN_LIB): $(FIRMWARE_SRC) | dirs
	$(CC) $(SHARED_CFLAGS) $(CFLAGS) $(SHARED_LDFLAGS) -DBRAIN_PLUGIN_BUILD -o $@ $<
	@echo "Brain plugin compiled: $@"

# ============================================================================
# Compilation Rules - C
# ============================================================================

$(BUILD_DIR)/%.o: src/core/%.c | dirs
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: src/utils/%.c | dirs
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: src/sim/%.c | dirs
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: src/firmware/%.c | dirs
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: src/tools/%.c | dirs
	$(CC) $(CFLAGS) -c $< -o $@

# ============================================================================
# Compilation Rules - C++
# ============================================================================

$(BUILD_DIR)/%.o: src/core/%.cpp | dirs
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: src/hal/%.cpp | dirs
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: src/sim/%.cpp | dirs
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: src/firmware/%.cpp | dirs
	$(CXX) $(CXXFLAGS) -c $< -o $@

# ============================================================================
# Utility Targets
# ============================================================================

# Clean build artifacts
clean:
ifeq ($(PLATFORM),WINDOWS)
	-$(RMDIR) $(BUILD_DIR) 2>nul
	-$(RMDIR) $(BIN_DIR) 2>nul
else
	$(RMDIR) $(BUILD_DIR) $(BIN_DIR)
endif

# Run simulator (built-in brain)
run: $(SIM_TARGET)
	./$(SIM_TARGET)

# Run simulator with plugin mode (hot-reload enabled)
run-plugin: $(SIM_TARGET) plugin
	./$(SIM_TARGET) --plugin

# Debug build
debug:
	$(MAKE) DEBUG=1

# Release build (optimized)
release:
	$(MAKE) RELEASE=1 CFLAGS="$(CFLAGS) -O3" CXXFLAGS="$(CXXFLAGS) -O3"

# ============================================================================
# Dependency Installation
# ============================================================================

# Install dependencies (Ubuntu/Debian)
install-deps:
ifeq ($(PLATFORM),LINUX)
	sudo apt-get update
	sudo apt-get install -y build-essential libraylib-dev pkg-config
else
	@echo "On Windows, install Raylib via MSYS2: pacman -S mingw-w64-x86_64-raylib"
endif

# Build Raylib from source (alternative)
install-raylib:
ifeq ($(PLATFORM),LINUX)
	@echo "Installing Raylib from source..."
	git clone --depth 1 https://github.com/raysan5/raylib.git /tmp/raylib
	cd /tmp/raylib/src && make PLATFORM=PLATFORM_DESKTOP
	sudo cp /tmp/raylib/src/libraylib.a /usr/local/lib/
	sudo cp /tmp/raylib/src/raylib.h /usr/local/include/
	sudo cp /tmp/raylib/src/raymath.h /usr/local/include/
	rm -rf /tmp/raylib
	@echo "Raylib installed successfully!"
else
	@echo "On Windows, use MSYS2 to install Raylib: pacman -S mingw-w64-x86_64-raylib"
endif

# ============================================================================
# Help
# ============================================================================

help:
	@echo "Maze Robot Simulator - Cross-Platform Build System"
	@echo ""
	@echo "Platform detected: $(PLATFORM)"
	@echo ""
	@echo "Targets:"
	@echo "  all            - Build simulator and editor (default)"
	@echo "  sim            - Build simulator only"
	@echo "  editor         - Build robot editor only"
	@echo "  plugin         - Build brain plugin (for hot-reload)"
	@echo "  run            - Build and run simulator (built-in brain)"
	@echo "  run-plugin     - Build and run with hot-reload support"
	@echo "  debug          - Build with debug symbols"
	@echo "  release        - Build with optimizations"
	@echo "  clean          - Remove build artifacts"
	@echo "  install-deps   - Install dependencies (Linux only)"
	@echo "  install-raylib - Build and install Raylib from source"
	@echo "  help           - Show this help"
	@echo ""
	@echo "Hot-Reload Mode:"
	@echo "  Run './$(SIM_TARGET) --plugin' to enable hot-reload."
	@echo "  Press 'H' in the simulator to recompile and reload brain.c"
	@echo ""
	@echo "Variables:"
	@echo "  DEBUG=1        - Enable debug build"
