/*
 * http_server_external_loop_test — HttpServer / WebSocketServer on an external
 * event loop that is stepped by the application (hloop_process_events), with no
 * threads created by the server.
 *
 * Covers:
 *   1. http: GET/POST, keep-alive, several concurrent connections, handlers run
 *      in the application thread, hv::setTimeout works in handlers.
 *   2. websocket: WebSocketServer on the same external loop echoes messages.
 *   3. stop: closes the listener and connections but not the external loop,
 *      which keeps working (timers) and can host the server again.
 */

#include <assert.h>
#include <stdio.h>
#include <atomic>
#include <string>
#include <thread>
#include <vector>

#include "hloop.h"
#include "hsocket.h"
#include "htime.h"
#include "EventLoop.h"
#include "HttpServer.h"
#include "WebSocketServer.h"
#include "HttpClient.h"
#include "WebSocketClient.h"

using namespace hv;

#define CHECK(cond) \
    do { \
        if (!(cond)) { \
            fprintf(stderr, "CHECK failed: %s at %s:%d\n", #cond, __FILE__, __LINE__); \
            return -1; \
        } \
    } while (0)

// step the loop from this thread until done or timeout
static bool step_until(hloop_t* hloop, const std::atomic<bool>& done, int timeout_ms = 10000) {
    unsigned int start = gettick_ms();
    while (!done) {
        if ((int)(gettick_ms() - start) > timeout_ms) return false;
        hloop_process_events(hloop, 1);
    }
    return true;
}

static int test_http(hloop_t* hloop, const EventLoopPtr& loop) {
    long main_tid = hv_gettid();
    std::atomic<int> wrong_thread(0);

    HttpService router;
    router.GET("/ping", [&](HttpRequest* req, HttpResponse* resp) {
        if (hv_gettid() != main_tid) ++wrong_thread;
        return resp->String("pong");
    });
    router.POST("/echo", [&](const HttpContextPtr& ctx) {
        if (hv_gettid() != main_tid) ++wrong_thread;
        return ctx->send(ctx->body(), ctx->type());
    });
    router.GET("/delay", [&](const HttpContextPtr& ctx) {
        if (hv_gettid() != main_tid) ++wrong_thread;
        setTimeout(50, [ctx](TimerID timerID) {
            ctx->send("delayed");
        });
        return HTTP_STATUS_UNFINISHED;
    });

    HttpServer server(loop, &router);
    server.setHost("127.0.0.1");
    server.setPort(0);
    CHECK(server.start() == 0);
    CHECK(server.port > 0);
    int port = server.port;

    // clients run in other threads, the server loop is stepped in this thread
    const int nclients = 8;
    const int nrequests = 10;
    std::atomic<int> ok(0);
    std::atomic<int> finished(0);
    std::atomic<bool> done(false);
    std::vector<std::thread> clients;
    for (int i = 0; i < nclients; ++i) {
        clients.push_back(std::thread([i, port, &ok, &finished, &done]() {
            // keep-alive: one HttpClient reuses its connection
            HttpClient cli("127.0.0.1", port);
            for (int j = 0; j < nrequests; ++j) {
                HttpRequest req;
                HttpResponse resp;
                if (j % 3 == 0) {
                    req.method = HTTP_GET;
                    req.path = "/ping";
                    if (cli.send(&req, &resp) == 0 && resp.status_code == 200 && resp.body == "pong") ++ok;
                } else if (j % 3 == 1) {
                    std::string body = "hello " + std::to_string(i) + "-" + std::to_string(j);
                    req.method = HTTP_POST;
                    req.path = "/echo";
                    req.body = body;
                    if (cli.send(&req, &resp) == 0 && resp.status_code == 200 && resp.body == body) ++ok;
                } else {
                    req.method = HTTP_GET;
                    req.path = "/delay";
                    if (cli.send(&req, &resp) == 0 && resp.status_code == 200 && resp.body == "delayed") ++ok;
                }
            }
            if (++finished == nclients) done = true;
        }));
    }
    bool stepped = step_until(hloop, done);
    for (auto& t : clients) t.join();
    CHECK(stepped);
    CHECK(ok == nclients * nrequests);
    CHECK(wrong_thread == 0);
    // keep-alive: one connection per client
    CHECK(server.getStat().total_connections == (uint64_t)nclients);
    CHECK(server.getStat().total_requests == (uint64_t)(nclients * nrequests));

    server.stop();
    printf("[http] %d requests on %d keep-alive connections OK\n", (int)ok, nclients);
    return 0;
}

static int test_websocket(hloop_t* hloop, const EventLoopPtr& loop) {
    WebSocketService ws;
    ws.onmessage = [](const WebSocketChannelPtr& channel, const std::string& msg) {
        channel->send(msg); // echo
    };
    HttpService router;
    router.GET("/ping", [](HttpRequest* req, HttpResponse* resp) {
        return resp->String("pong");
    });

    WebSocketServer server(loop, &ws);
    server.registerHttpService(&router);
    server.setHost("127.0.0.1");
    server.setPort(0);
    CHECK(server.start() == 0);

    // WebSocketClient runs on its own loop thread
    std::atomic<bool> done(false);
    std::string received;
    WebSocketClient cli;
    cli.onopen = [&cli]() {
        cli.send("hello websocket");
    };
    cli.onmessage = [&](const std::string& msg) {
        received = msg;
        done = true;
    };
    std::string url = "ws://127.0.0.1:" + std::to_string(server.port) + "/";
    CHECK(cli.open(url.c_str()) == 0);
    bool stepped = step_until(hloop, done);
    cli.close();
    CHECK(stepped);
    CHECK(received == "hello websocket");

    server.stop();
    printf("[websocket] echo OK\n");
    return 0;
}

static int test_stop(hloop_t* hloop, const EventLoopPtr& loop) {
    HttpService router;
    std::atomic<int> closed(0);
    for (int round = 0; round < 2; ++round) {
        HttpServer server(loop, &router);
        server.setHost("127.0.0.1");
        server.setPort(0);
        server.onClose = [&closed](hio_t* io) {
            ++closed;
        };
        CHECK(server.start() == 0);
        int port = server.port;

        // an idle connection stays open until stop()
        int connfd = ConnectTimeout("127.0.0.1", port, 3000);
        CHECK(connfd >= 0);
        unsigned int start = gettick_ms();
        while (server.connectionNum() == 0 && gettick_ms() - start < 3000) {
            hloop_process_events(hloop, 1);
        }
        CHECK(server.connectionNum() == 1);

        server.stop();
        CHECK(closed == round + 1);
        CHECK(server.connectionNum() == 0);

        // listener is closed
        int fd = ConnectTimeout("127.0.0.1", port, 1000);
        if (fd >= 0) closesocket(fd);
        CHECK(fd < 0);

        // peer sees the connection closed
        hloop_process_events(hloop, 1);
        char buf[16];
        CHECK(recv(connfd, buf, sizeof(buf), 0) == 0);
        closesocket(connfd);
    }

    // the external loop keeps working after the server is gone
    std::atomic<bool> fired(false);
    loop->setTimer(10, [&fired](TimerID timerID) {
        fired = true;
    }, 1);
    CHECK(step_until(hloop, fired));
    printf("[stop] listener and connections closed, external loop still alive OK\n");
    return 0;
}

int main() {
    // the application owns the hloop_t and steps it by hloop_process_events
    hloop_t* hloop = hloop_new(0);
    EventLoopPtr loop = std::make_shared<EventLoop>(hloop);

    int ret = test_http(hloop, loop);
    if (ret == 0) ret = test_websocket(hloop, loop);
    if (ret == 0) ret = test_stop(hloop, loop);

    loop = NULL;
    hloop_free(&hloop);
    printf("http_server_external_loop_test %s\n", ret == 0 ? "OK" : "FAILED");
    return ret == 0 ? 0 : 1;
}
