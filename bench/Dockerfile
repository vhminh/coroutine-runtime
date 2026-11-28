FROM ubuntu:24.04
RUN apt-get update && apt-get install -y --no-install-recommends \
      build-essential pkg-config liburing-dev golang-go wrk \
 && rm -rf /var/lib/apt/lists/*
COPY src /src
COPY bench/src /bench
WORKDIR /bench
RUN g++ -O2 -std=c++20 -I/src /src/*.cpp /src/arch/*.cpp crt_proxy.cpp -luring -o cpp_crt_proxy \
 && g++ -O2 -std=c++20 threads_proxy.cpp -o cpp_threads_proxy \
 && go build -o go_tcp_proxy tcp_proxy.go \
 && go build -o go_http_proxy http_proxy.go \
 && go build -o upstream upstream.go
