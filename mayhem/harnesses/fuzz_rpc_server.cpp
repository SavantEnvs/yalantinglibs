// coro_rpc_server, fed over a loopback TCP socket: request header decode
// (magic, version, serialize type, body and attachment lengths), routing by
// function id, struct_pack decoding of the arguments, the handlers and the
// response/attachment path.
//
// The server is started once (LLVMFuzzerInitialize) on 127.0.0.1 with an
// ephemeral port. Each input is written to a fresh connection, the write side
// is shut down, and the response is read until the server closes the
// connection, so every input runs to completion before the next one starts.
// The server holds only its configuration and the registered functions
// (read-only after start); per-connection state is fresh for every input.
//
// Seeds are well-formed request frames from gen_rpc_seeds.cpp: the function
// id is an MD5 of the registered function's name, which a fuzzer will not
// guess, so the frames carry it.
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstdlib>
#include <memory>
#include <ylt/coro_rpc/coro_rpc_server.hpp>

#include "fuzz_rpc_funcs.hpp"

static std::unique_ptr<coro_rpc::coro_rpc_server> g_server;
static std::unique_ptr<async_simple::Future<coro_rpc::err_code>> g_started;
static sockaddr_in g_addr{};

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
  easylog::set_min_severity(easylog::Severity::FATAL);
  g_server = std::make_unique<coro_rpc::coro_rpc_server>(1, 0, "127.0.0.1");
  using namespace fuzz_rpc;
  g_server->register_handler<ping, add, echo, echo_view, update_person,
                             count_items, attach_echo>();
  g_started = std::make_unique<async_simple::Future<coro_rpc::err_code>>(
      g_server->async_start());
  if (g_started->hasResult() && g_started->value()) abort();
  if (g_server->port() == 0) abort();
  g_addr.sin_family = AF_INET;
  g_addr.sin_port = htons(g_server->port());
  g_addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  int fd = socket(AF_INET, SOCK_STREAM, 0);
  if (fd < 0) abort();
  if (connect(fd, reinterpret_cast<sockaddr *>(&g_addr), sizeof(g_addr)) != 0)
    abort();
  size_t sent = 0;
  while (sent < size) {
    ssize_t n = send(fd, data + sent, size - sent, MSG_NOSIGNAL);
    if (n <= 0) break;  // the server closed the connection early
    sent += static_cast<size_t>(n);
  }
  shutdown(fd, SHUT_WR);
  char buf[4096];
  while (recv(fd, buf, sizeof(buf), 0) > 0) {
  }
  ::close(fd);
  return 0;
}
