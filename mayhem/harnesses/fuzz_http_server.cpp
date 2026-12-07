// coro_http_server, fed over a loopback TCP socket: request head parsing, the
// max body size check, Content-Length and chunked bodies, multipart parts,
// routing (incl. the radix tree for path parameters) and websocket frames.
//
// The server is started once (LLVMFuzzerInitialize) on 127.0.0.1 with an
// ephemeral port. Each input is written to a fresh connection, the write side
// is shut down, and the response is read until the server closes the
// connection, so every input runs to completion before the next one starts.
// Server-wide state is configuration only; per-connection state is fresh.
#include "fuzz_common.hpp"

#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cinatra/coro_http_server.hpp>
#include <memory>

using namespace cinatra;

static std::unique_ptr<coro_http_server> g_server;
static sockaddr_in g_addr{};

static void setup_routes(coro_http_server &server) {
  server.set_http_handler<GET, POST, PUT, DEL, HEAD, OPTIONS>(
      "/echo", [](coro_http_request &req, coro_http_response &resp) {
        std::string out(req.get_body());
        out += req.get_query_value("q");
        out += req.get_header_value("X-Test");
        for (auto &[k, v] : req.get_cookies(req.get_header_value("Cookie"))) {
          out += k;
          out += v;
        }
        resp.set_status_and_content(status_type::ok, std::move(out));
      });
  server.set_http_handler<GET, POST>(
      "/user/:id/item/:name",
      [](coro_http_request &req, coro_http_response &resp) {
        std::string out(req.params_["id"]);
        out += req.params_["name"];
        resp.set_status_and_content(status_type::ok, std::move(out));
      });
  server.set_http_handler<GET, POST>(
      "/chunked",
      [](coro_http_request &req,
         coro_http_response &resp) -> async_simple::coro::Lazy<void> {
        std::string out;
        if (req.is_chunked()) {
          while (true) {
            auto r = co_await req.get_conn()->read_chunked();
            if (r.ec) break;
            out.append(r.data);
            if (r.eof) break;
          }
        }
        resp.set_status_and_content(status_type::ok, std::move(out));
        co_return;
      });
  server.set_http_handler<POST, PUT>(
      "/multipart",
      [](coro_http_request &req,
         coro_http_response &resp) -> async_simple::coro::Lazy<void> {
        std::string out;
        if (req.get_content_type() == content_type::multipart) {
          auto boundary = req.get_boundary();
          multipart_reader_t multipart(req.get_conn());
          for (int parts = 0; parts < 64; parts++) {
            auto head = co_await multipart.read_part_head(boundary);
            if (head.ec) break;
            out += head.name;
            out += head.filename;
            auto body = co_await multipart.read_part_body(boundary);
            if (body.ec) break;
            out.append(body.data);
            if (body.eof) break;
          }
        }
        resp.set_status_and_content(status_type::ok, std::move(out));
        co_return;
      });
  server.set_http_handler<GET>(
      "/ws",
      [](coro_http_request &req,
         coro_http_response &resp) -> async_simple::coro::Lazy<void> {
        while (true) {
          auto result = co_await req.get_conn()->read_websocket();
          if (result.ec) break;
          if (result.type == ws_frame_type::WS_CLOSE_FRAME) break;
          auto ec = co_await req.get_conn()->write_websocket(result.data);
          if (ec) break;
        }
        co_return;
      });
}

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
  g_server = std::make_unique<coro_http_server>(1, "127.0.0.1:0");
  // A finite cap so the max body size check (#848) is reachable.
  g_server->set_max_http_body_size(64 * 1024);
  setup_routes(*g_server);
  g_server->async_start();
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
