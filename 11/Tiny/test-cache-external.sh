#!/bin/sh
# Test cache behavior against a real HTTP website: make test-cache-external
set -eu

proxy_port=${PROXY_PORT:-18890}
url=${EXTERNAL_URL:-http://httpbin.org/html}
tmpdir=$(mktemp -d)
proxy_pid=

cleanup() {
    [ -z "$proxy_pid" ] || kill "$proxy_pid" 2>/dev/null || true
    [ -z "$proxy_pid" ] || wait "$proxy_pid" 2>/dev/null || true
    rm -rf "$tmpdir"
}
trap cleanup EXIT HUP INT TERM

./big "$proxy_port" >"$tmpdir/proxy.log" 2>&1 &
proxy_pid=$!
attempt=0
while [ "$attempt" -lt 50 ]; do
    if curl --noproxy '*' --silent --fail \
        "http://127.0.0.1:$proxy_port/" -o /dev/null 2>/dev/null; then
        break
    fi
    attempt=$((attempt + 1))
    sleep 0.1
done
if [ "$attempt" -eq 50 ]; then
    echo "FAIL: proxy did not start on port $proxy_port" >&2
    exit 1
fi

for request in first second; do
    curl --noproxy '' --max-time 30 --silent --show-error --fail \
        --proxy "http://127.0.0.1:$proxy_port" \
        -D "$tmpdir/$request.headers" -o "$tmpdir/$request.body" "$url"
done

if ! grep -qi '^X-Proxy-Cache: MISS' "$tmpdir/first.headers"; then
    echo "FAIL: first external response was not cacheable (expected MISS)" >&2
    cat "$tmpdir/first.headers" >&2
    echo "Try another cacheable HTTP URL with EXTERNAL_URL=..." >&2
    exit 1
fi
if ! grep -qi '^X-Proxy-Cache: HIT' "$tmpdir/second.headers"; then
    echo "FAIL: second external response did not hit cache" >&2
    cat "$tmpdir/second.headers" >&2
    exit 1
fi
if ! cmp -s "$tmpdir/first.body" "$tmpdir/second.body"; then
    echo "FAIL: cached external response body differs" >&2
    exit 1
fi

first_status=$(awk 'NR == 1 { print $2 }' "$tmpdir/first.headers")
echo "PASS: external URL = $url"
echo "HTTP status: $first_status"
echo "Cache: MISS -> HIT; body $(wc -c < "$tmpdir/second.body" | tr -d ' ') bytes, identical"
