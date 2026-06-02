# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

This is a PlatformIO project targeting the **ESP8266** (NodeMCU v2 board) using the **Arduino framework**.

## Common Commands

All commands use the PlatformIO CLI (`pio`):

- **Build:** `pio run`
- **Upload firmware:** `pio run --target upload`
- **Upload to specific port:** `pio run --target upload --upload-port <PORT>`
- **Monitor serial output:** `pio device monitor`
- **Build and upload:** `pio run --target upload && pio device monitor`
- **Run tests:** `pio test`
- **Run tests on specific environment:** `pio test -e nodemcuv2`
- **Clean build artifacts:** `pio run --target clean`
- **Check code:** `pio check`

## Project Structure

- `src/` — Main application source code. Entry point is `src/main.cpp`.
- `include/` — Project header files (shared across source files).
- `lib/` — Project-specific private libraries. Each library lives in its own subdirectory (`lib/<name>/`).
- `test/` — PlatformIO unit tests.
- `platformio.ini` — Project configuration (board, platform, framework, build flags).

## Configuration

The active environment is `[env:nodemcuv2]` in `platformio.ini`:
- `platform = espressif8266`
- `board = nodemcuv2`
- `framework = arduino`

The VS Code workspace is configured for the PlatformIO IDE extension (see `.vscode/extensions.json`). Debug configurations are auto-generated in `.vscode/launch.json`.
