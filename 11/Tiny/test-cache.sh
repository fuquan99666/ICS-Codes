#!/bin/sh
# One-command demo: make test-cache
set -eu

proxy_port=${PROXY_PORT:-18888}
origin_port=${ORIGIN_PORT:-18889}
tmpdir=$(mktemp -d)
proxy_pid=
origin_pid=

cleanup() {
    [ -z "$proxy_pid" ] || kill "$proxy_pid" 2>/dev/null || true
    [ -z "$origin_pid" ] || kill "$origin_pid" 2>/dev/null || true
    [ -z "$proxy_pid" ] || wait "$proxy_pid" 2>/dev/null || true
    [ -z "$origin_pid" ] || wait "$origin_pid" 2>/dev/null || true
    rm -rf "$tmpdir"
}
trap cleanup EXIT HUP INT TERM

wait_for_port() {
    port=$1
    attempt=0
    while [ "$attempt" -lt 50 ]; do
        if curl --noproxy '*' --silent --fail "http://127.0.0.1:$port/" -o /dev/null 2>/dev/null; then
            return 0
        fi
        attempt=$((attempt + 1))
        sleep 0.1
    done
    echo "server failed to start on port $port" >&2
    return 1
}

./big "$origin_port" >"$tmpdir/origin.log" 2>&1 &
origin_pid=$!
wait_for_port "$origin_port"
./big "$proxy_port" >"$tmpdir/proxy.log" 2>&1 &
proxy_pid=$!
wait_for_port "$proxy_port"

url="http://127.0.0.1:$origin_port/home.html"
curl --noproxy '' --silent --show-error --fail \
    --proxy "http://127.0.0.1:$proxy_port" -D "$tmpdir/first.headers" \
    -o "$tmpdir/first.body" "$url"
curl --noproxy '' --silent --show-error --fail \
    --proxy "http://127.0.0.1:$proxy_port" -D "$tmpdir/second.headers" \
    -o "$tmpdir/second.body" "$url"

if ! grep -qi '^X-Proxy-Cache: MISS' "$tmpdir/first.headers"; then
    echo "FAIL: first request did not report cache MISS" >&2
    cat "$tmpdir/first.headers" >&2
    exit 1
fi
if ! grep -qi '^X-Proxy-Cache: HIT' "$tmpdir/second.headers"; then
    echo "FAIL: second request did not report cache HIT" >&2
    cat "$tmpdir/second.headers" >&2
    exit 1
fi
if ! cmp -s "$tmpdir/first.body" "$tmpdir/second.body"; then
    echo "FAIL: cached response body differs" >&2
    exit 1
fi

echo "PASS: first request = MISS, second request = HIT"
echo "URL: $url"
echo "Body: $(wc -c < "$tmpdir/second.body" | tr -d ' ') bytes (identical)"
