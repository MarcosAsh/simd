#!/bin/sh
set -efu
out=$(mktemp)
trap 'rm -f "$out"' EXIT
if [ "${SIMDPORT_CODEX_ARGS+x}" ]; then
    set -- $SIMDPORT_CODEX_ARGS
else
    set -- -m gpt-6.2-astra -c model_reasoning_effort=ultra \
        -c service_tier=fast
fi
codex exec "$@" --ephemeral --sandbox read-only --color never \
    --output-last-message "$out" - >&2
cat "$out"
