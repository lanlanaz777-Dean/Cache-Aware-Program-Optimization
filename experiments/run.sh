#!/usr/bin/env bash
set -eu
exec python3 -B -u "$(dirname -- "$0")/run_experiments.py" "$@"
