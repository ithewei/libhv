/*
 * http server on an external event loop
 *
 * The application owns the hloop_t and steps it from its own main loop
 * (e.g. a game/editor tick), no threads are created by HttpServer.
 *
 * @build   make examples
 *
 * @server  bin/http_server_external_loop 8080
 *
 * @client  curl -v http://127.0.0.1:8080/ping
 *          curl -v http://127.0.0.1:8080/echo -d "hello,world!"
 *          curl -v http://127.0.0.1:8080/tick
 *          curl -v http://127.0.0.1:8080/delay?ms=500
 *
 */

#include <signal.h>

#include "HttpServer.h"
#include "EventLoop.h"  // import hv::EventLoop, hv::setTimeout
#include "hthread.h"    // import hv_gettid
#include "htime.h"      // import hv_msleep

using namespace hv;

static volatile bool s_running = true;

static void on_signal(int signo) {
    s_running = false;
}

int main(int argc, char** argv) {
    HV_MEMCHECK;

    int port = 0;
    if (argc > 1) {
        port = atoi(argv[1]);
    }
    if (port == 0) port = 8080;

    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);

    // the application owns the hloop_t
    hloop_t* hloop = hloop_new(0);
    // NOTE: EventLoop constructed with an existing hloop_t does not own it
    EventLoopPtr loop = std::make_shared<EventLoop>(hloop);

    long main_tid = hv_gettid();
    uint64_t tick = 0;

    HttpService router;

    // curl -v http://ip:port/ping
    router.GET("/ping", [](HttpRequest* req, HttpResponse* resp) {
        return resp->String("pong");
    });

    // curl -v http://ip:port/echo -d "hello,world!"
    router.POST("/echo", [](const HttpContextPtr& ctx) {
        return ctx->send(ctx->body(), ctx->type());
    });

    // handlers run in the application thread, between ticks
    // curl -v http://ip:port/tick
    router.GET("/tick", [&tick, main_tid](HttpRequest* req, HttpResponse* resp) {
        resp->json["tick"] = tick;
        resp->json["in_main_thread"] = hv_gettid() == main_tid;
        return 200;
    });

    // timers of the loop work too: respond later without blocking the loop
    // curl -v http://ip:port/delay?ms=500
    router.GET("/delay", [](const HttpContextPtr& ctx) {
        int ms = atoi(ctx->param("ms", "100").c_str());
        setTimeout(ms, [ctx](TimerID timerID) {
            ctx->send("delayed");
        });
        return HTTP_STATUS_UNFINISHED;
    });

    HttpServer server(loop, &router);
    server.setPort(port);
    // NOTE: start() attaches the listen io to loop and returns immediately
    int ret = server.start();
    if (ret != 0) {
        printf("start failed: %d\n", ret);
        hloop_free(&hloop);
        return ret;
    }
    printf("http server listening on port %d, press Ctrl+C to quit\n", server.port);

    // application main loop
    while (s_running) {
        // process ready events without blocking
        hloop_process_events(hloop, 0);
        // application tick, e.g. update and render a frame
        ++tick;
        hv_msleep(1);
    }

    // NOTE: stop() closes the listener and connections, but not the loop
    server.stop();
    loop = NULL;
    hloop_free(&hloop);
    printf("quit after %llu ticks\n", (unsigned long long)tick);
    return 0;
}
