# prints "kernel ops/step op..." for the inner loop of each function
function done() {
    if (!label || !closed) { print kernel ": no inner loop" > "/dev/stderr"; exit 1 }
    printf "%s %d/%s%s\n", kernel, n, step, ops
}
!infn && /^[A-Za-z0-9_]+:/ {
    kernel = $0; sub(/:.*/, "", kernel)
    infn = 1; label = ""; closed = 0; n = 0; step = ""; ops = ""
    next
}
infn && /^\.Lfunc_end/ { done(); infn = 0; next }
infn && !label && /^\.LBB[0-9]+_[0-9]+:.*Inner Loop Header/ {
    label = $0; sub(/:.*/, "", label)
    next
}
infn && label && !closed {
    if (match($0, /^\t[a-z][A-Za-z0-9_.]*/)) {
        op = substr($0, 2, RLENGTH - 1); sub(/\.+$/, "", op)
        ops = ops " " op; n++
    }
    if (step == "" && $0 ~ /^\taddq\t\$[0-9]+,/) { step = $0; sub(/^\taddq\t\$/, "", step); sub(/,.*/, "", step) }
    if (step == "" && $0 ~ /^\tsubs\tx[0-9]+, x[0-9]+, #[0-9]+/) { step = $0; sub(/.*#/, "", step); sub(/[^0-9].*/, "", step) }
    if ($0 == "\tjne\t" label || $0 == "\tb.ne\t" label) closed = 1
}
