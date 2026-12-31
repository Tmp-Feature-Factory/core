# Helix

**Helix** is a native desktop focus timer for **macOS**, **Windows**, and **Linux**.

It opens a real application window (ImGui + GLFW) with four screens:

| Screen | What you do there |
|--------|-------------------|
| **Timer** | Start, pause, resume, skip, or reset focus / break blocks |
| **Sessions** | Review completed focus history |
| **Settings** | Durations, theme (ember / frost / moss), sound |
| **About** | Version and platform |

## When a block ends

When a focus or break block runs out, Helix:

- **plays a short sound**: two rising notes after focus, two falling notes after a break
- **requests attention** if its window is not active: dock bounce on macOS, taskbar flash on Windows, window manager signal on Linux (some window managers ignore it)
- **shows the next step** on the Timer screen, with a button to start it. The long break is offered when it is due

Skip and Reset never trigger an alert. The message stays until a block starts or the timer is reset.

**Settings → Acoustic cue on phase complete** turns off the sound only. It is on by default. If audio is unavailable, the other alerts still work.

`--headless` and `--dump-screenshots` never play a sound or request attention.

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

Window checks drive the real app window. They open it on screen and play sounds:

```bash
tests/window_checks.sh ./build/helix                                  # Linux
tests/window_checks.sh ./build/Helix.app/Contents/MacOS/Helix         # macOS
```

CI runs the unit tests on all three systems, plus three checks on Ubuntu:

- **ThreadSanitizer**: the unit tests built with `-fsanitize=thread`, including the test that ticks and reads the state from two threads.
- **Headless completion**: `--headless --api`, then `start` and a long `/api/tick`, then checks `lastCompletedBlock` and `completedBlockCount`.
- **Window checks**: `tests/window_checks.sh` against the real window under `xvfb-run`.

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

In `/api/state`, `lastCompletedBlock` is `"focus"` or `"break"` after that block runs out. It is `null` at startup and once a block starts or the timer is reset.

Two more fields help tests check alerts without audio:

- `completedBlockCount`: how many blocks have run out since launch. It goes up by one per block that runs out, never on Skip or Reset. Compare it before and after to tell two completions of the same type apart.
- `longBreakDue`: `true` when `start_break` would start a long break now, by the same rule as the Timer message.

Signing / notarization is intentionally not required for local and CI builds.

## Package (unsigned)

```bash
cmake --build build --target package
```

Produces a TGZ / ZIP / DMG (unsigned) depending on the host OS.
