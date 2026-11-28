#!/usr/bin/env bash
# Usage, from the repo root: bench/run.sh
#
#   wrk (cpus 2-5) -> proxy :8080 (cpu 1) -> upstream :9000 (cpus 6-9, sleeps 5 ms)
#
# All containers join the upstream's network namespace, so traffic goes over loopback.
set -eu

docker build -f bench/Dockerfile -t crt-bench .
RUN="docker run --rm --security-opt seccomp=unconfined --ulimit nofile=65536"
WRK="$RUN --network container:bench-upstream --cpuset-cpus 2-5 crt-bench wrk -t4 -c1000 -d10s --latency"

$RUN -d --name bench-upstream --cpuset-cpus 6-9 crt-bench ./upstream >/dev/null
trap 'docker kill bench-proxy bench-upstream >/dev/null 2>&1' EXIT
sleep 1

echo "== direct (no proxy)"
$WRK "http://127.0.0.1:9000/wait?ms=5"

for proxy in cpp_crt_proxy cpp_threads_proxy go_tcp_proxy go_http_proxy; do
    $RUN -d --name bench-proxy --network container:bench-upstream --cpuset-cpus 1 crt-bench ./$proxy >/dev/null
    sleep 1
    echo "== $proxy"
    $WRK "http://127.0.0.1:8080/wait?ms=5"
    docker exec bench-proxy grep VmHWM /proc/1/status # peak memory
    docker kill bench-proxy >/dev/null
done
