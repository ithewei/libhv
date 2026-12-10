HTTP 服务端类

```c++

// HTTP服务类
class HttpServer {

    // 构造函数
    HttpServer(HttpService* service = NULL);

    // 使用外部事件循环构造: start() 将监听io挂到该事件循环上, 不创建任何线程,
    // 由调用方运行事件循环 (EventLoop::run), 或在自己的主循环/tick里调用
    // hloop_process_events 驱动; 此时 setProcessNum/setThreadNum 无效。
    // stop() 会关闭本服务的监听和连接, 但不会停止或释放该事件循环 (事件循环的生命周期由调用方负责)。
    // 注意: stop() 需在事件循环线程调用, 或在事件循环仍在运行时调用;
    //       gracefulStop() 会阻塞当前线程等待连接关闭, 不要在事件循环线程调用,
    //       可用 stopAccept() + 继续驱动事件循环直到 connectionNum()==0 再 stop() 代替。
    HttpServer(EventLoopPtr loop, HttpService* service = NULL);

    // 注册HTTP业务类
    void registerHttpService(HttpService* service);

    // 设置监听主机
    void setHost(const char* host = "0.0.0.0");
    // 设置监听端口，port=0 表示自动分配空闲端口
    void setPort(int port = 0, int ssl_port = -1);
    // 设置监听文件描述符
    void setListenFD(int fd = -1, int ssl_fd = -1);

    // 设置IO进程数 (仅`linux`下有效)
    void setProcessNum(int num);
    // 设置IO线程数
    void setThreadNum(int num);

    // 设置SSL/TLS
    int setSslCtx(hssl_ctx_t ssl_ctx);
    // 新建SSL/TLS
    int newSslCtx(hssl_ctx_opt_t* opt);

    // hooks
    // 事件循环开始时执行的回调函数
    std::function<void()> onWorkerStart;
    // 事件循环结束时执行的回调函数
    std::function<void()> onWorkerStop;
    // 新连接建立时执行的回调函数 (在任何HTTP解析之前)，返回false则拒绝(关闭)该连接。
    std::function<bool(hio_t* io)> onAccept;
    // 连接关闭时执行的回调函数。
    std::function<void(hio_t* io)> onClose;

    // 获取运行时统计信息 (连接数/请求数/收发字节数, 可用于计算QPS/吞吐)
    // 注意: 统计计数是`每进程`的; 多进程模式下需外部聚合各进程的数据。
    const HttpServerStat& getStat();

    // 占用当前线程运行
    int run(bool wait = true);

    // 不占用当前线程运行（port=0 时，OS 分配的端口在 start() 后可通过 port/https_port 读取）
    int start();

    // 停止服务
    int stop();

    // 停止接收: 移除各事件循环的监听读事件并置为 draining (keep-alive 连接
    // 处理完当前响应后关闭), 在途请求继续处理; 不关闭监听fd, 不停止事件循环。
    // 注意: 仅单进程(多线程)模式支持。
    int stopAccept();

    // 优雅停止: 先停止接收新连接/请求, 等待在途请求处理完成(或超时)后再停止服务。
    // @param timeout_ms: 等待在途连接排空的最长时间; 默认60s; 0表示不等待;
    //        <0表示无限等待(不推荐: WebSocket/SSE等长连接可能永不关闭而一直阻塞)。
    // 注意: 仅单进程(多线程)模式支持, 多进程模式(worker_processes>0)不支持。
    int gracefulStop(int timeout_ms = 60000);

};

// HTTP服务端运行时统计 (计数为累积单调值, cur_connections除外)
struct HttpServerStat {
    std::atomic<uint64_t> cur_connections;   // 当前活跃连接数
    std::atomic<uint64_t> total_connections; // 累积处理的连接数
    std::atomic<uint64_t> total_requests;    // 累积完成的请求数
    std::atomic<uint64_t> total_recv_bytes;  // 累积接收字节数
    std::atomic<uint64_t> total_send_bytes;  // 累积发送字节数
};

// HTTP业务类
class HttpService {

    // 添加静态资源映射
    void Static(const char* path, const char* dir);

    // 允许跨域访问
    void AllowCORS();

    // 添加可信代理 (代理白名单)
    void AddTrustProxy(const char* host);

    // 添加不可信代理 (代理黑名单)
    void AddNoProxy(const char* host);

    // 开启正向转发代理
    void EnableForwardProxy();

    // 添加反向代理映射
    void Proxy(const char* path, const char* url);

    // 添加中间件
    void Use(Handler handlerFunc);

    // 添加路由处理器
    void Handle(const char* httpMethod, const char* relativePath, Handler handlerFunc);

    // 添加`HEAD`路由
    void HEAD(const char* relativePath, Handler handlerFunc);

    // 添加`GET`路由
    void GET(const char* relativePath, Handler handlerFunc);

    // 添加`POST`路由
    void POST(const char* relativePath, Handler handlerFunc);

    // 添加`PUT`路由
    void PUT(const char* relativePath, Handler handlerFunc);

    // 添加`DELETE`路由
    void Delete(const char* relativePath, Handler handlerFunc);

    // 添加`PATCH`路由
    void PATCH(const char* relativePath, Handler handlerFunc);

    // 添加任意`HTTP method`路由
    void Any(const char* relativePath, Handler handlerFunc);

    // 返回注册的路由路径列表
    hv::StringList Paths();

    // 处理流程：标头处理器 -> 前处理器 -> 中间件 -> 处理器 -> 后处理器
    // headerHandler -> preprocessor -> middleware -> processor -> postprocessor

    // 数据成员
    http_handler    headerHandler;  // 标头处理器
    http_handler    preprocessor;   // 前处理器
    http_handlers   middleware;     // 中间件
    http_handler    processor;      // 处理器
    http_handler    postprocessor;  // 后处理器
    std::string     base_url;       // 基本路径
    std::string     document_root;  // 文档根目录
    std::string     home_page;      // 主页
    std::string     error_page;     // 默认错误页
    std::string     index_of;       // 目录
    http_handler    errorHandler;   // 错误处理器

    int proxy_connect_timeout;      // 代理连接超时
    int proxy_read_timeout;         // 代理读超时
    int proxy_write_timeout;        // 代理写超时

    int keepalive_timeout;          // 长连接保活超时
    int max_file_cache_size;        // 文件缓存最大尺寸
    int file_cache_stat_interval;   // 文件缓存stat间隔，查询文件是否修改
    int file_cache_expired_time;    // 文件缓存过期时间，过期自动释放

    int limit_rate;                 // 下载速度限制

};

/* 几种`handler`处理函数区别说明: */

// 同步`handler`运行在IO线程
typedef std::function<int(HttpRequest* req, HttpResponse* resp)>                            http_sync_handler;

// 异步`handler`运行在`hv::async`全局线程池，可通过`hv::async::startup`设置线程池属性
typedef std::function<void(const HttpRequestPtr& req, const HttpResponseWriterPtr& writer)> http_async_handler;

// 上下文`handler`运行在IO线程，你可以很方便的将`HttpContextPtr`智能指针抛到你的消费者线程/线程池去处理
typedef std::function<int(const HttpContextPtr& ctx)>                                       http_ctx_handler;

// 中间状态`handler`运行在IO线程，用来实现大数据量的边接收边处理
typedef std::function<int(const HttpContextPtr& ctx, http_parser_state state, const char* data, size_t size)> http_state_handler;

```

测试代码见 [examples/http_server_test.cpp](../../examples/http_server_test.cpp)

外部事件循环 (无线程, 由应用主循环驱动) 示例见 [examples/http_server_external_loop.cpp](../../examples/http_server_external_loop.cpp)
