## 目录结构

```
.
├── consul/                 consul服务注册与发现
├── httpd/                  HTTP服务端
├── jsonrpc/                json RPC示例
├── kcptun/                 kcp隧道
├── mqtt/                   MQTT发布订阅示例
├── multi-thread/           多线程网络编程示例
├── nmap/                   网络扫描工具
├── protorpc/               protobuf RPC示例（手写协议头+裸unpack+手写router，教学用）
├── rpc/                     hrpc示例（TLV+protobuf+protoc-gen-hrpc自动生成stub）
├── curl.cpp                HTTP请求工具
├── hloop_test.c            事件循环测试代码
├── hmain_test.cpp          命令行程序示例代码
├── htimer_test.c           定时器测试代码
├── http_client_test.c      HTTP客户端测试代码
├── http_server_test.c      HTTP服务端测试代码
├── http_server_external_loop.cpp HTTP服务端运行在外部事件循环(由应用主循环驱动)示例
├── nc.c                    网络连接工具
├── pipe_test.c             pipe示例代码
├── socks5_proxy_server.c   SOCKS5代理服务
├── tcp_chat_server.c       TCP聊天服务
├── tcp_echo_server.c       TCP回显服务
├── tcp_proxy_server.c      TCP代理服务
├── tinyhttpd.c             微型HTTP服务
├── tinyproxyd.c            微型HTTP代理服务
├── udp_echo_server.c       UDP回显服务
├── udp_proxy_server.c      UDP代理服务
├── websocket_client_test.c WebSocket客户端测试代码
├── websocket_server_test.c WebSocket服务端测试代码
├── wget.cpp                HTTP文件下载工具
└── wrk.cpp                 HTTP压测工具

```
