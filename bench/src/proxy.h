#pragma once

#include <algorithm>
#include <cstdlib>
#include <format>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <string>
#include <strings.h>
#include <sys/socket.h>
#include <unistd.h>

const sockaddr_in UPSTREAM{
    .sin_family = AF_INET, .sin_port = htons(9000), .sin_addr = {htonl(INADDR_LOOPBACK)}, .sin_zero = {}
};

inline int listen_on(uint16_t port) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    sockaddr_in addr{.sin_family = AF_INET, .sin_port = htons(port), .sin_addr = {INADDR_ANY}, .sin_zero = {}};
    if (bind(fd, (const sockaddr*)&addr, sizeof addr) != 0 || listen(fd, SOMAXCONN) != 0) {
        std::exit(1);
    }
    return fd;
}

inline void set_nodelay(int fd) {
    int one = 1;
    // Without TCP_NODELAY, small writes wait for the peer's delayed ACK (~40 ms)
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
}

template <class Io>
bool send_all(Io& io, int fd, const char* data, size_t len) {
    for (size_t off = 0; off < len;) {
        int n = io.send(fd, data + off, len - off);
        if (n <= 0) {
            return false;
        }
        off += n;
    }
    return true;
}

// Reads from fd until `in` holds a full head (start line + headers); returns where it ends.
template <class Io>
size_t read_head(Io& io, int fd, std::string& in) {
    char buf[4096];
    size_t end;
    while ((end = in.find("\r\n\r\n")) == std::string::npos) {
        int n = io.recv(fd, buf, sizeof buf);
        if (n <= 0) {
            return std::string::npos;
        }
        in.append(buf, n);
    }
    return end + 4;
}

template <class Io>
bool copy_n(Io& io, int from, int to, size_t n) {
    char buf[4096];
    while (n > 0) {
        int got = io.recv(from, buf, std::min(n, sizeof buf));
        if (got <= 0 || !send_all(io, to, buf, got)) {
            return false;
        }
        n -= got;
    }
    return true;
}

inline size_t content_length(const std::string& head) {
    size_t pos = head.find("\r\nContent-Length: ");
    return pos == std::string::npos ? 0 : std::strtoul(head.c_str() + pos + 18, nullptr, 10);
}

template <class Io>
void proxy_connection(Io io, int client) {
    int upstream = socket(AF_INET, SOCK_STREAM, 0);
    set_nodelay(upstream);
    std::string from_client, from_upstream;
    if (io.connect(upstream) == 0) {
        while (true) {
            // request line: "GET /path HTTP/1.1"
            size_t req_end = read_head(io, client, from_client);
            if (req_end == std::string::npos) {
                break;
            }
            size_t path_start = from_client.find(' ') + 1;
            std::string path = from_client.substr(path_start, from_client.find(' ', path_start) - path_start);
            from_client.erase(0, req_end);

            std::string req = std::format("GET {} HTTP/1.1\r\nHost: upstream\r\n\r\n", path);
            if (!send_all(io, upstream, req.data(), req.size())) {
                break;
            }
            size_t head_end = read_head(io, upstream, from_upstream);
            if (head_end == std::string::npos) {
                break;
            }
            // send the head plus whatever body arrived with it, then stream the rest
            size_t resp_size = head_end + content_length(from_upstream.substr(0, head_end));
            size_t buffered = std::min(from_upstream.size(), resp_size);
            if (!send_all(io, client, from_upstream.data(), buffered) ||
                !copy_n(io, upstream, client, resp_size - buffered)) {
                break;
            }
            from_upstream.erase(0, buffered);
        }
    }
    io.close(upstream);
}
