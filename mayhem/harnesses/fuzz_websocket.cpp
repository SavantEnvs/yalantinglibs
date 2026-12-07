// cinatra::websocket frame parsing (header, payload unmasking, close frames),
// driven the way the server side reads a frame in
// coro_http_connection::read_websocket(): read len_bytes() header bytes,
// parse_header(buf, len_bytes()), read more header bytes while incomplete,
// then read payload_length() bytes and parse the payload.
#include "fuzz_common.hpp"

#include <cinatra/websocket.hpp>
#include <span>
#include <vector>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  size_t off = 0;
  // Several frames per input, like a connection reading frame after frame.
  for (int frame = 0; frame < 8; frame++) {
    cinatra::websocket ws;
    std::vector<char> head;
    cinatra::ws_header_status st = cinatra::ws_header_status::incomplete;
    for (int round = 0; round < 3; round++) {
      size_t want = static_cast<size_t>(ws.len_bytes());
      // async_read of the header bytes fails when the peer closes early.
      if (want > size - off) return 0;
      head.assign(data + off, data + off + want);
      st = ws.parse_header(head.data(), ws.len_bytes());
      if (st != cinatra::ws_header_status::incomplete) break;
    }
    if (st != cinatra::ws_header_status::complete) return 0;
    off += head.size();
    size_t len = ws.payload_length();
    // async_read of the payload fails when the peer closes early.
    if (len > size - off) return 0;
    std::vector<char> body(data + off, data + off + len);
    off += len;
    std::span<char> payload{};
    if (len > 0) payload = body;
    auto type = ws.parse_payload(payload);
    if (type == cinatra::ws_frame_type::WS_ERROR_FRAME) return 0;
    if (type == cinatra::ws_frame_type::WS_CLOSE_FRAME) {
      (void)ws.parse_close_payload(payload.data(), payload.size());
      return 0;
    }
  }
  return 0;
}
