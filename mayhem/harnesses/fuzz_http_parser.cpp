// cinatra::http_parser (picohttpparser + header helpers): raw HTTP heads.
#include "fuzz_common.hpp"

#include <cinatra/http_parser.hpp>
#include <cinatra/uri.hpp>
#include <cinatra/coro_http_request.hpp>
#include <cinatra/url_encode_decode.hpp>
#include <cinatra/utils.hpp>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  std::string s(reinterpret_cast<const char *>(data), size);
  {
    cinatra::http_parser p;
    int r = p.parse_request(s.data(), s.size(), 0);
    if (r > 0) {
      (void)p.body_len();
      (void)p.is_chunked();
      (void)p.keep_alive();
      (void)p.is_websocket();
      (void)p.get_boundary();
      (void)p.queries();
      (void)p.get_header_value("Content-Type");
      auto range = p.get_header_value("Range");
      if (!range.empty()) {
        bool ok = true;
        (void)cinatra::parse_ranges(range, 1 << 20, ok);
      }
      auto cookie = p.get_header_value("Cookie");
      if (!cookie.empty()) {
        bool limit_exceeded = false;
        (void)cinatra::get_cookies_map(cookie, &limit_exceeded);
      }
      (void)code_utils::get_string_by_urldecode(p.full_url());
    }
  }
  {
    cinatra::http_parser p;
    int r = p.parse_response(s.data(), s.size(), 0);
    if (r > 0) {
      (void)p.body_len();
      (void)p.is_chunked();
      (void)p.is_location();
    }
  }
  {
    cinatra::uri_t u;
    (void)u.parse_from(s.data());
  }
  return 0;
}
