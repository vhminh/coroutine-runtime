#include "coroutine-runtime.h"
#include "proxy.h"

struct CrtIo {
    Context& c;
    int recv(int fd, char* buf, size_t len) { return c.recv(fd, buf, len, 0); }
    int send(int fd, const char* buf, size_t len) { return c.send(fd, buf, len, MSG_NOSIGNAL); }
    int connect(int fd) { return c.connect(fd, (const sockaddr*)&UPSTREAM, sizeof UPSTREAM); }
    void close(int fd) { c.close(fd); }
};

int main() {
    int listen_fd = listen_on(8080);
    Context c;
    c.spawn([=](Context& c) {
        while (true) {
            int sock = c.accept(listen_fd, nullptr, nullptr, 0);
            set_nodelay(sock);
            c.spawn([=](Context& c) {
                CrtIo io{c};
                proxy_connection(io, sock);
                io.close(sock);
            });
        }
    });
    c.run_loop();
}
