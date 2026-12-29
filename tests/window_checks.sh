#!/usr/bin/env bash
# Window checks (TC-14, TC-34, TC-37): drive the real window over the automation port.
# Usage: tests/window_checks.sh <helix binary> [port]     On Linux CI, run under xvfb-run.
set -euo pipefail

BIN=$1
PORT=${2:-7430}
URL=http://127.0.0.1:$PORT
WORK=$(mktemp -d)
PID=

cleanup() {
  if [[ -n $PID ]]; then kill "$PID" 2>/dev/null || true; fi
  rm -rf "$WORK"
}
trap cleanup EXIT

fail() { echo "FAIL: $*" >&2; exit 1; }
post() { curl -sf --max-time 10 -X POST "$URL$1" -H 'Content-Type: application/json' -d "$2"; }
expect() { [[ $1 == *"$2"* ]] || fail "$3: expected $2 in $1"; }

# TC-37: same five screenshots as before the feature.
mkdir "$WORK/shots"
"$BIN" --dump-screenshots "$WORK/shots" >/dev/null
[[ $(cd "$WORK/shots" && echo *) == "about.png sessions.png settings.png timer-running.png timer.png" ]] ||
  fail "TC-37: unexpected screenshots: $(ls "$WORK/shots")"
echo "ok TC-37 screenshots"

"$BIN" --api --port "$PORT" &
PID=$!
for _ in $(seq 1 60); do
  curl -sf "$URL/health" >/dev/null && break
  sleep 0.25
done

# TC-14: sound is on by default; CI has no audio device.
post /api/action '{"action":"start"}' >/dev/null
expect "$(post /api/tick '{"seconds":9999}')" '"lastCompletedBlock":"focus"' TC-14
sleep 2 # let the window consume the alert and try to play
kill -0 "$PID" || fail "TC-14: the app exited"
expect "$(curl -sf --max-time 10 "$URL/health")" '"ok":true' TC-14
expect "$(post /api/action '{"action":"start_break"}')" '"phase":"break"' TC-14
post /api/action '{"action":"reset"}' >/dev/null
echo "ok TC-14 alert without an audio device"

# TC-34: complete 50 blocks while another client polls the state.
(while curl -sf --max-time 10 "$URL/api/state" >/dev/null; do :; done) &
POLLER=$!
for i in $(seq 1 25); do
  for block in focus break; do
    action=start
    if [[ $block == break ]]; then action=start_break; fi
    post /api/action "{\"action\":\"$action\"}" >/dev/null
    expect "$(post /api/tick '{"seconds":9999}')" "\"lastCompletedBlock\":\"$block\"" "TC-34 round $i"
  done
done
kill -0 "$POLLER" 2>/dev/null || fail "TC-34: a state request failed"
kill "$POLLER" 2>/dev/null || true
kill -0 "$PID" || fail "TC-34: the app exited"
echo "ok TC-34 50 blocks through the automation port"
