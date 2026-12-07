// coro_http_client response handling: the fuzz input is the whole response a
// server sends (status line, headers, Content-Length or chunked body, then
// EOF). Reaches the client's response head parse, its max body size check
// (the client side of #848), chunked decoding and the body reader.
//
// A plain listening socket on 127.0.0.1 (ephemeral port) is opened once.
// For each input a fresh coro_http_client issues a GET; a helper thread
// accepts that one connection, reads the request head, writes the input and
// closes the connection, so the request always completes when the input is
// exhausted. Nothing is kept across inputs but the listening socket.
#include "fuzz_common.hpp"

#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cinatra/coro_http_client.hpp>
#include <cstdlib>
#include <string>
#include <thread>

static int g_listen_fd = -1;
static std::string g_url;

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
  g_listen_fd = socket(AF_INET, SOCK_STREAM, 0);
  if (g_listen_fd < 0) abort();
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = 0;
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  if (bind(g_listen_fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)))
    abort();
  if (listen(g_listen_fd, 16)) abort();
  socklen_t len = sizeof(addr);
  if (getsockname(g_listen_fd, reinterpret_cast<sockaddr *>(&addr), &len))
    abort();
  g_url = "http://127.0.0.1:" + std::to_string(ntohs(addr.sin_port)) + "/fuzz";
  return 0;
}

static void serve_one(const uint8_t *data, size_t size) {
  int c = accept(g_listen_fd, nullptr, nullptr);
  if (c < 0) abort();
  // Read the request head (a GET carries no body).
  std::string req;
  char buf[4096];
  while (req.find("\r\n\r\n") == std::string::npos) {
    ssize_t n = recv(c, buf, sizeof(buf), 0);
    if (n <= 0) break;
    req.append(buf, static_cast<size_t>(n));
  }
  size_t sent = 0;
  while (sent < size) {
    ssize_t n = send(c, data + sent, size - sent, MSG_NOSIGNAL);
    if (n <= 0) break;  // the client gave up early
    sent += static_cast<size_t>(n);
  }
  ::close(c);
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  std::thread server(serve_one, data, size);
  {
    cinatra::coro_http_client client{};
    // A finite cap so the client's max body size check (#848) is reachable.
    client.set_max_http_body_size(64 * 1024);
    auto r = async_simple::coro::syncAwait(client.async_get(g_url));
    volatile size_t sink = r.resp_body.size() + r.resp_headers.size();
    (void)sink;
  }
  server.join();
  return 0;
}
