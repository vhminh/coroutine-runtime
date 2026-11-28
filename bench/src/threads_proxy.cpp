#include "proxy.h"

#include <thread>

struct BlockingIo {
    int recv(int fd, char* buf, size_t len) { return ::recv(fd, buf, len, 0); }
    int send(int fd, const char* buf, size_t len) { return ::send(fd, buf, len, MSG_NOSIGNAL); }
    int connect(int fd) { return ::connect(fd, (const sockaddr*)&UPSTREAM, sizeof UPSTREAM); }
    void close(int fd) { ::close(fd); }
};

int main() {
    int listen_fd = listen_on(8080);
    while (true) {
        int sock = accept(listen_fd, nullptr, nullptr);
        set_nodelay(sock);
        std::thread([=] {
            BlockingIo io;
            proxy_connection(io, sock);
            io.close(sock);
        }).detach();
    }
}
