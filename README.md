# Helix

**Helix** is a native desktop focus timer for **macOS**, **Windows**, and **Linux**.

It opens a real application window (ImGui + GLFW) with four screens:

| Screen | What you do there |
|--------|-------------------|
| **Timer** | Start, pause, resume, skip, or reset focus / break blocks |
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

### Saved data

Helix saves the session history and your settings (focus length, break length, theme, sound) after every change, and restores them at the next launch.

| System | Default folder |
|--------|----------------|
| macOS | `~/Library/Application Support/Helix` |
| Windows | `%APPDATA%\Helix` |
| Linux | `$XDG_DATA_HOME/helix`, or `~/.local/share/helix` |

- `--data-dir <dir>` uses another folder.
- `--headless` saves nothing unless you pass `--data-dir`. `--dump-screenshots` never loads or saves data.
- A damaged file never blocks startup. Helix keeps what it can read and copies the original to `.bak` (then `.bak.1`, and so on).
- If a file can't be read, comes from a newer version of Helix, or can't be backed up, Helix logs a warning and leaves it unchanged for that run.
- **Clear history** also clears the saved history, but not the `.bak` files, which may still contain old sessions. Delete them to remove everything.
- Don't run two windows on the same folder: the last one to save wins.

### Desktop automation port (optional)

The desktop process can expose a local automation port so e2e suites can drive the **same screens** as the window:

```bash
./build/helix --api --port 7420          # window + automation
./build/helix --headless --api --port 7420  # no window (CI)
```

The port only accepts connections from the same computer. Actions sent to a window change your saved data, so use a temporary `--data-dir` for tests.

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
