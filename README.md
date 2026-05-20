# Cognitive Go/No-Go (SDL3)

## Overview
This project runs a Go/No-Go task using an Xbox-compatible gamepad. Colored circles appear on screen and you respond with the correct trigger based on the color. A summary of accuracy and reaction time is printed in the console.

## Requirements
- C++17 compiler
- SDL3 development libraries
- Xbox-compatible gamepad with analog triggers

## Build
### macOS
```bash
clang++ -std=c++17 main.cpp -o main `sdl3-config --cflags --libs`
```

### Windows
```bash
g++ main.cpp -o main.exe -IC:\SDL3\include -LC:\SDL3\lib\x64 -lSDL3
```

## Run
```bash
./main      # macOS
main.exe    # Windows
```

## Controls
- **Green**: press **RT** (right trigger)
- **Red**: press **LT** (left trigger)
- **Yellow**: **do not press** any trigger

The app calibrates triggers at startup. Release both triggers when prompted.

## Task Structure
- Fixation dot: **500 ms**
- Trial window: **1000 ms**
- Inter-trial interval: **500 ms**
- Trials: **15 green (Go/RT), 15 red (Go/LT), 10 yellow (No-Go)**
- Order is pseudo-randomized to avoid consecutive identical colors.

## Output
During the task, each trial logs the stimulus, response, and correctness. At the end, the console prints:
- Go correct / incorrect counts
- No-Go correct / incorrect counts
- Mean reaction time for correct Go trials
