#!/bin/bash
# End-to-end single-instance checks. Run through xvfb-run; CTest does this.
set -euo pipefail

APP=${1:?Usage: single-instance.sh /path/to/jotpad}
CONFIG_DIR=$(mktemp -d /tmp/jotpad-single-instance.XXXXXX)
export XDG_CONFIG_HOME="$CONFIG_DIR"
export QT_QUICK_BACKEND=software
export JOTPAD_DEV=1
FIRST_PID=
SECOND_PID=
THIRD_PID=
PROD_PID=

cleanup() {
    for pid in "$FIRST_PID" "$SECOND_PID" "$THIRD_PID" "$PROD_PID"; do
        if [[ -n "$pid" ]]; then
            kill "$pid" 2>/dev/null || true
        fi
    done
    rm -rf "$CONFIG_DIR"
}
trap cleanup EXIT

QT_QPA_PLATFORM=offscreen "$APP" &
FIRST_PID=$!
DEV_LOCK="$CONFIG_DIR/jotpadrc-dev.instance.lock"
for _ in {1..100}; do
    if [[ -f "$DEV_LOCK" ]]; then
        break
    fi
    sleep 0.1
done
[[ -f "$DEV_LOCK" ]]
kill -0 "$FIRST_PID"

# The second development instance should show its dialog and exit after OK.
env -u QT_QPA_PLATFORM "$APP" &
SECOND_PID=$!
for _ in {1..75}; do
    if ! kill -0 "$SECOND_PID" 2>/dev/null; then
        break
    fi
    for DIALOG_ID in $(xdotool search --onlyvisible --name '^JotPad$' 2>/dev/null || true); do
        xdotool windowfocus "$DIALOG_ID" 2>/dev/null || true
        xdotool key Return 2>/dev/null || true
    done
    sleep 0.2
done
if kill -0 "$SECOND_PID" 2>/dev/null; then
    echo "second instance did not exit after its dialog was accepted" >&2
    exit 1
fi
wait "$SECOND_PID"
SECOND_PID=
kill -0 "$FIRST_PID"
echo "second-instance rejection: passed"

# Killing the owner leaves a stale lock, which the next instance must recover.
kill "$FIRST_PID"
wait "$FIRST_PID" || true
FIRST_PID=
QT_QPA_PLATFORM=offscreen "$APP" &
THIRD_PID=$!
for _ in {1..100}; do
    if [[ -f "$DEV_LOCK" ]] && [[ "$(head -n1 "$DEV_LOCK")" == "$THIRD_PID" ]]; then
        break
    fi
    sleep 0.1
done
[[ "$(head -n1 "$DEV_LOCK")" == "$THIRD_PID" ]]
kill -0 "$THIRD_PID"
echo "stale-lock recovery: passed"

# Production uses a different configuration and must remain independent.
JOTPAD_DEV=0 QT_QPA_PLATFORM=offscreen "$APP" &
PROD_PID=$!
PROD_LOCK="$CONFIG_DIR/jotpadrc.instance.lock"
for _ in {1..100}; do
    if [[ -f "$PROD_LOCK" ]] && [[ "$(head -n1 "$PROD_LOCK")" == "$PROD_PID" ]]; then
        break
    fi
    sleep 0.1
done
[[ "$(head -n1 "$PROD_LOCK")" == "$PROD_PID" ]]
kill -0 "$PROD_PID"
kill -0 "$THIRD_PID"
echo "development/production lock independence: passed"

kill "$THIRD_PID" "$PROD_PID"
wait "$THIRD_PID" || true
wait "$PROD_PID" || true
THIRD_PID=
PROD_PID=
