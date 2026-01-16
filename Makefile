# Maze Robot Simulator Makefile

# Compiler
CC = gcc

# Raylib flags via pkg-config (works on most distros including Arch)
RAYLIB_CFLAGS = $(shell pkg-config --cflags raylib 2>/dev/null)
RAYLIB_LIBS = $(shell pkg-config --libs raylib 2>/dev/null || echo "-lraylib")

# Flags
INCLUDES = -Isrc -Isrc/core -Isrc/utils -Isrc/sim -Isrc/hal -Isrc/firmware -Isrc/tools
CFLAGS = -Wall -Wextra -std=c99 $(RAYLIB_CFLAGS) $(INCLUDES)
LDFLAGS = 
LIBS = $(RAYLIB_LIBS) -lm -lpthread -ldl

# Debug/Release
ifdef DEBUG
    CFLAGS += -g -O0 -DDEBUG
else
    CFLAGS += -O2
endif

# Directories
SRC_DIR = src
BUILD_DIR = build
BIN_DIR = bin

# Sources
CORE_SRC = $(wildcard src/core/*.c)
UTILS_SRC = $(wildcard src/utils/*.c)
HAL_SRC = $(wildcard src/hal/*.c)
RENDER_SRC = src/sim/render.c
FIRMWARE_SRC = src/firmware/brain.c

# Shared Objects (flattened in build dir or preserve? Let's use VPATH-like logic or explicit paths)
# Simple approach: List all sources and pattern match
ALL_SRCS = $(CORE_SRC) $(UTILS_SRC) $(HAL_SRC) $(RENDER_SRC) $(FIRMWARE_SRC) src/sim/main.c src/tools/editor.c

# Define Objects
# We'll put all objects in build/ regardless of source subdir to keep it simple (filenames are unique)
CORE_OBJS = $(patsubst src/core/%.c,$(BUILD_DIR)/%.o,$(CORE_SRC))
UTILS_OBJS = $(patsubst src/utils/%.c,$(BUILD_DIR)/%.o,$(UTILS_SRC))
HAL_OBJS = $(patsubst src/hal/%.c,$(BUILD_DIR)/%.o,$(HAL_SRC))
RENDER_OBJ = $(BUILD_DIR)/render.o
FIRMWARE_OBJ = $(BUILD_DIR)/brain.o
MAIN_OBJ = $(BUILD_DIR)/main.o
EDITOR_MAIN_OBJ = $(BUILD_DIR)/editor.o

SHARED_OBJS = $(CORE_OBJS) $(UTILS_OBJS) $(HAL_OBJS) $(RENDER_OBJ)

# Targets
SIM_TARGET = $(BIN_DIR)/maze_sim
EDITOR_TARGET = $(BIN_DIR)/robot_editor

# Default target
all: dirs $(SIM_TARGET) $(EDITOR_TARGET)

# Create directories
dirs:
	@mkdir -p $(BUILD_DIR) $(BIN_DIR)

# Link Simulator
$(SIM_TARGET): $(SHARED_OBJS) $(FIRMWARE_OBJ) $(MAIN_OBJ)
	$(CC) $^ -o $@ $(LDFLAGS) $(LIBS)
	@echo "Build complete: $@"

# Link Editor
$(EDITOR_TARGET): $(SHARED_OBJS) $(EDITOR_MAIN_OBJ)
	$(CC) $^ -o $@ $(LDFLAGS) $(LIBS)
	@echo "Build complete: $@"

# Compile Rules
$(BUILD_DIR)/%.o: src/core/%.c
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: src/utils/%.c
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: src/hal/%.c
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: src/sim/%.c
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: src/firmware/%.c
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: src/tools/%.c
	$(CC) $(CFLAGS) -c $< -o $@

# Clean
clean:
	rm -rf $(BUILD_DIR) $(BIN_DIR)

# Run
run: all
	./$(TARGET)

# Debug build
debug:
	$(MAKE) DEBUG=1

# Install Raylib (Ubuntu/Debian)
install-deps:
	sudo apt-get update
	sudo apt-get install -y build-essential libraylib-dev

# Alternative: Build Raylib from source
install-raylib:
	@echo "Installing Raylib from source..."
	git clone --depth 1 https://github.com/raysan5/raylib.git /tmp/raylib
	cd /tmp/raylib/src && make PLATFORM=PLATFORM_DESKTOP
	sudo cp /tmp/raylib/src/libraylib.a /usr/local/lib/
	sudo cp /tmp/raylib/src/raylib.h /usr/local/include/
	sudo cp /tmp/raylib/src/raymath.h /usr/local/include/
	rm -rf /tmp/raylib
	@echo "Raylib installed successfully!"

# Help
help:
	@echo "Maze Robot Simulator - Build System"
	@echo ""
	@echo "Targets:"
	@echo "  all           - Build the simulator (default)"
	@echo "  run           - Build and run the simulator"
	@echo "  debug         - Build with debug symbols"
	@echo "  clean         - Remove build artifacts"
	@echo "  install-deps  - Install dependencies (Ubuntu/Debian)"
	@echo "  install-raylib- Build and install Raylib from source"
	@echo "  help          - Show this help"
	@echo ""
	@echo "Variables:"
	@echo "  RAYLIB_PATH   - Path to Raylib installation (default: /usr/local)"
	@echo "  DEBUG=1       - Enable debug build"

.PHONY: all dirs clean run debug install-deps install-raylib help
