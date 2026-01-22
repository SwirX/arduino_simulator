import json
import random

# Constants
WIDTH = 16
HEIGHT = 16
CELL_SIZE = 18.0

# Wall Bits
N = 1
E = 2
S = 4
W = 8
ALL = 15

# Initialize grid with all walls
grid = [[ALL for _ in range(WIDTH)] for _ in range(HEIGHT)]
visited = [[False for _ in range(WIDTH)] for _ in range(HEIGHT)]

def get_neighbors(cx, cy):
    # Returns list of (nx, ny, direction_to_neighbor, opposite_direction)
    # Directions corresponding to bitmask: N=1, E=2, S=4, W=8
    neighbors = []
    # North
    if cy > 0: neighbors.append((cx, cy-1, N, S))
    # East
    if cx < WIDTH-1: neighbors.append((cx+1, cy, E, W))
    # South
    if cy < HEIGHT-1: neighbors.append((cx, cy+1, S, N))
    # West
    if cx > 0: neighbors.append((cx-1, cy, W, E))
    
    random.shuffle(neighbors)
    return neighbors

def carve(cx, cy):
    visited[cy][cx] = True
    for nx, ny, direction, opposite in get_neighbors(cx, cy):
        if not visited[ny][nx]:
            # Remove walls
            grid[cy][cx] &= ~direction
            grid[ny][nx] &= ~opposite
            carve(nx, ny)

# Generate Perfect Maze
carve(0, 0)

# Open Start (0,0) West and End (15,15) East for entry/exit if desired
# But "Perfect Maze" usually implies closed outer boundary.
# Let's keep outer boundary closed except maybe Start/Exit?
# Simulator defines start_pos, so let's just keep it closed.
# Wait, Simulator has `maze_at_exit`.
# Let's ensure (0,0) is accessible (it is).

# Convert to Hex Strings
hex_cells = []
for row in grid:
    hex_str = ""
    for val in row:
        if val < 10:
            hex_str += str(val)
        else:
            hex_str += chr(ord('A') + (val - 10))
    hex_cells.append(hex_str)

config = {
    "mode": "grid",
    "width": WIDTH,
    "height": HEIGHT,
    "cell_size_cm": CELL_SIZE,
    "start_pos": {"x": 0, "y": 0},
    "cells": hex_cells
}

print(json.dumps(config, indent=4))
