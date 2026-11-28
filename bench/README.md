# Benchmark: Single-core HTTP reverse proxy

Each proxy runs on one core and forwards HTTP requests from 1000 connections to a backend that takes 5 ms to answer.

## Setup

```
wrk  ------>  proxy :8080  ------>  upstream :9000
cpus 2-5      cpu 1 (1 core)        cpus 6-9, sleeps 5 ms, then answers "ok"
```

- `wrk`: 1000 keep-alive connections, 4 threads, 10 seconds.
- **Proxy**: limited to one core with a Docker cpuset.
- **Upstream** ([`src/upstream.go`](src/upstream.go)): Go server, `GET /wait?ms=N` sleeps N ms. It has 4 cores, so it
  is never the bottleneck.
- All three run in separate containers, in one network namespace, so traffic goes over loopback.

## Run

Needs Docker with at least 10 CPUs. From the repo root:

```sh
bench/run.sh
```

It prints the `wrk` report for each target, plus the proxy's peak memory (`VmHWM`).

## Results

Docker Desktop on an Apple M4 Pro (aarch64 Linux VM), 1000 connections, 5ms backend:

| language / concurrency model | source | req/s | p50 | p90 | peak memory |
|---|---|---|---|---|---|
| direct to upstream (no proxy) | - | 167.4k | 5.8 ms | 6.9 ms | - |
| **C++ / this coroutine runtime: one fiber per connection, io_uring, 1 thread** | [`src/crt_proxy.cpp`](src/crt_proxy.cpp) | **120.6k** | **8.1 ms** | **9.4 ms** | **11.5 MB** |
| Go / goroutine per connection, raw TCP | [`src/tcp_proxy.go`](src/tcp_proxy.go) | 73.1k | 13.5 ms | 15.2 ms | 42.7 MB |
| C++ / blocking syscalls, one OS thread per connection | [`src/threads_proxy.cpp`](src/threads_proxy.cpp) | 62.3k | 15.6 ms | 21.5 ms | 17.4 MB |
| Go / `net/http` server + `http.Client` | [`src/http_proxy.go`](src/http_proxy.go) | 37.8k | 25.4 ms | 32.1 ms | 91.5 MB |
