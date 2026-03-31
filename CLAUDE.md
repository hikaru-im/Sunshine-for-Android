# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

Sunshine for Android — an Android wrapper for the [Sunshine](https://github.com/LizardByte/Sunshine) game streaming host (self-hosted, works with Moonlight clients). The native C++ Sunshine codebase lives in a git submodule at `app/src/main/cpp/sunshine` (forked repo at `hikaru-im/Sunshine`).

## Build Commands

```bash
# Build debug APK
./gradlew assembleDebug

# Build release APK
./gradlew assembleRelease

# Run unit tests
./gradlew test

# Run instrumented tests (requires connected device/emulator)
./gradlew connectedAndroidTest

# Run a single unit test class
./gradlew test --tests "im.hikaru.sunshine.ExampleTest"

# Clean build
./gradlew clean
```

## Architecture

- **Language:** Kotlin (Android) + C++ (native Sunshine engine)
- **UI:** Jetpack Compose with Material 3
- **Build:** Gradle (Kotlin DSL) with CMake for native code
- **Package:** `im.hikaru.sunshine`
- **Single module:** `app` (no multi-module setup)

### Key Paths

- `app/src/main/java/im/hikaru/sunshine/` — Kotlin source
- `app/src/main/cpp/sunshine.cpp` — JNI bridge stub (calls `System.loadLibrary("sunshine")`)
- `app/src/main/cpp/CMakeLists.txt` — CMake config; builds `libsunshine.so`
- `app/src/main/cpp/sunshine/` — Git submodule with the full Sunshine C++ codebase
- `gradle/libs.versions.toml` — Centralized dependency versions

### Native Code Integration

The Sunshine submodule is a large C++ project. The top-level `CMakeLists.txt` currently only builds a stub `sunshine.cpp`. Full integration with the submodule's CMake build system is pending.

### SDK / Toolchain

- Min SDK: 29 (Android 10) | Target/Compile SDK: 36
- Java 11
- Kotlin 2.2.10 | AGP 9.1.0 | Compose BOM 2024.09.00
- CMake 4.1.2 (minimum 3.22.1)

### Current State

The Android wrapper is in early development — UI is a starter template. Native bridge (`sunshine.cpp`) is a placeholder with no JNI implementations yet.
