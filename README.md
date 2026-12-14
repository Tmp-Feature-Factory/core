# Helix Core

Cross-platform **desktop focus timer** (macOS · Windows · Linux) used as a playground app for Feature Factory.

Helix is a small but production-shaped C++17 product:

- Native ImGui + GLFW desktop shell with four screens: **Timer**, **Sessions**, **Settings**, **About**
- Headless HTTP control API for automation / e2e (`tests` repo)
- Catch2 unit tests for timer, navigation, settings, and sessions
- CMake + GitHub Actions CI (unit tests + multi-OS desktop builds)

## Screens

| Screen | Purpose |
|--------|---------|
| Timer | Start / pause / resume / skip focus & break phases |
| Sessions | History of completed focus blocks |
| Settings | Durations, theme (ember / frost / moss), sound |
| About | Version & platform |

## Quick start

```bash
cmake -S . -B build -DHELIX_BUILD_GUI=ON -DHELIX_BUILD_TESTS=ON
cmake --build build -j
ctest --test-dir build --output-on-failure

# Desktop UI (also starts API on :7420)
./build/helix

# Headless API only (for e2e)
./build/helix --headless --port 7420
```

### HTTP API

| Method | Path | Body |
|--------|------|------|
| `GET` | `/health` | — |
| `GET` | `/api/state` | — |
| `GET` | `/api/screens` | — |
| `POST` | `/api/navigate` | `{"screen":"settings"}` |
| `POST` | `/api/action` | `{"action":"start"}` |
| `POST` | `/api/tick` | `{"seconds":60}` |

## Build options

| Option | Default | Meaning |
|--------|---------|---------|
| `HELIX_BUILD_TESTS` | `ON` | Catch2 unit tests |
| `HELIX_BUILD_GUI` | `ON` | ImGui desktop window |

## Related repos

- [`tests`](https://github.com/Tmp-Feature-Factory/tests) — Playwright-style e2e against the HTTP screen API
- [`docs`](https://github.com/Tmp-Feature-Factory/docs) — JAMstack documentation site
