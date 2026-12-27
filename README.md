# Helix

**Helix** is a native desktop focus timer for **macOS**, **Windows**, and **Linux**.

It opens a real application window (ImGui + GLFW) with four screens:

| Screen | What you do there |
|--------|-------------------|
| **Timer** | Start, pause, resume, skip, or reset focus / break blocks. Press **Space** to pause or resume |
| **Sessions** | Review completed focus history |
| **Settings** | Durations, theme (ember / frost / moss), sound |
| **About** | Version and platform |

## Build the desktop app

```bash
cmake -S . -B build -DHELIX_BUILD_GUI=ON -DHELIX_BUILD_TESTS=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

### Run

```bash
# macOS (app bundle, unsigned)
open build/Helix.app
# or
./build/Helix.app/Contents/MacOS/helix

# Linux
./build/helix

# Windows
build\Release\Helix.exe
```

### Unit tests

```bash
ctest --test-dir build --output-on-failure
```

### Desktop automation port (optional)

The desktop process can expose a local automation port so e2e suites can drive the **same screens** as the window:

```bash
./build/helix --api --port 7420          # window + automation
./build/helix --headless --api --port 7420  # no window (CI)
```

| Method | Path | Body |
|--------|------|------|
| `GET` | `/health` | — |
| `GET` | `/api/state` | — |
| `POST` | `/api/navigate` | `{"screen":"settings"}` |
| `POST` | `/api/action` | `{"action":"start"}` |
| `POST` | `/api/tick` | `{"seconds":60}` |

Signing / notarization is intentionally not required for local and CI builds.

## Package (unsigned)

```bash
cmake --build build --target package
```

Produces a TGZ / ZIP / DMG (unsigned) depending on the host OS.
