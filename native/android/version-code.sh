#!/usr/bin/env bash
# Preserve v0.2.0's code (20099). Codes 01–98 precede the final release (99).
set -euo pipefail
version=${1:-$(<"$(dirname "$0")/../../VERSION")}
if [[ ! $version =~ ^(0|[1-9][0-9]{0,3})\.(0|[1-9][0-9]?)\.(0|[1-9][0-9]?)(-rc\.([1-9][0-9]?))?$ ]]; then
    echo "Expected major.minor.patch with minor and patch below 100 and optional -rc.1 to -rc.98" >&2
    exit 1
fi
build=${BASH_REMATCH[5]:-99}
code=$((BASH_REMATCH[1] * 1000000 + BASH_REMATCH[2] * 10000 + BASH_REMATCH[3] * 100 + build))
if (( code > 2100000000 )) || [[ -n ${BASH_REMATCH[5]} && $build == 99 ]]; then
    echo "Android version code out of range" >&2
    exit 1
fi
echo "$code"
