# CI checks for the end-of-block alerts (#44)

`ci-checks.patch` changes `.github/workflows/ci.yml`. It ships as a patch
because the Forge GitHub App has no `workflows` permission and cannot push
workflow files.

It adds:

- **ThreadSanitizer job** (Ubuntu, GUI off): runs the unit tests with
  `-fsanitize=thread`, including the concurrent `tick` / `jsonState` tests.
- **Headless completion check** in the desktop smoke step: `start`, then
  `/api/tick` past the block, then expects `"lastCompletedBlock":"focus"`.
- **Window checks on Linux**: installs `xvfb xauth` and runs
  `tests/window_checks.sh` under `xvfb-run` against the real window.

A maintainer applies it from the repository root:

```bash
git apply ci/ci-checks.patch
git add .github/workflows/ci.yml && git rm -r ci/
git commit -m "ci: add TSan, headless completion and Xvfb window checks"
```
