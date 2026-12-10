/*
 * tcpclient_reconnect_in_callback_test
 *
 * A client that reconnects from inside onConnection (createsocket() + start()
 * when the connection drops) runs createsocket() inside Channel::on_close of the
 * old channel. The old channel, and the onclose std::function that is executing,
 * must outlive the callback: createsocket() must not destroy it synchronously.
 */

#include <atomic>
#include <cstdio>

#include "TcpServer.h"
#include "TcpClient.h"
#include "htime.h"
#include "hthread.h"

using namespace hv;

static std::atomic<int> g_live{0};

class TrackedChannel : public SocketChannel {
public:
    explicit TrackedChannel(hio_t* io) : SocketChannel(io) { ++g_live; }
    ~TrackedChannel() override { --g_live; }
};

int main() {
    const int port = 40834;
    TcpServer srv;
    if (srv.createsocket(port, "127.0.0.1") < 0) {
        printf("FAIL: server createsocket on port %d\n", port);
        return 1;
    }
    srv.onConnection = [](const SocketChannelPtr& ch) {
        if (ch->isConnected()) ch->close();
    };
    srv.start();

    TcpClientTmpl<TrackedChannel> cli;
    std::atomic<int> disconnects{0};
    std::atomic<int> destroyed_inside_callback{0};

    cli.onConnection = [&](const TcpClientTmpl<TrackedChannel>::TSocketChannelPtr& ch) {
        if (ch->isConnected()) return;
        if (disconnects++ >= 3) return;
        int before = g_live.load();
        cli.createsocket(port, "127.0.0.1");
        // The old channel must still be alive here: it is released on the next
        // loop iteration, after this callback has returned.
        if (g_live.load() < before + 1) {
            ++destroyed_inside_callback;
        }
        cli.start();
    };
    cli.createsocket(port, "127.0.0.1");
    cli.start();

    for (int i = 0; i < 300 && disconnects.load() < 3; ++i) {
        hv_msleep(10);
    }
    cli.stop(true);
    srv.stop(true);

    if (disconnects.load() < 3) {
        printf("FAIL: expected at least 3 disconnects, got %d\n", disconnects.load());
        return 1;
    }
    if (destroyed_inside_callback.load() != 0) {
        printf("FAIL: old channel destroyed inside its own onclose (%d times)\n",
               destroyed_inside_callback.load());
        return 1;
    }
    printf("tcpclient_reconnect_in_callback_test: OK (disconnects=%d)\n", disconnects.load());
    return 0;
}
