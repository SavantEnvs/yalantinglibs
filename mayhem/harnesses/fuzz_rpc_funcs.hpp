// RPC functions registered by fuzz_rpc_server. Shared with gen_rpc_seeds.cpp:
// the function id on the wire is an MD5 of the function's name, so the seed
// generator and the server must name the same functions.
#pragma once
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include <ylt/coro_rpc/coro_rpc_context.hpp>

namespace fuzz_rpc {

struct person_t {
  int32_t id;
  std::string name;
  std::vector<int32_t> scores;
  std::map<std::string, std::string> attrs;
  std::optional<double> weight;
  std::variant<int64_t, std::string> tag;
};

inline void ping() {}
// Wrapping arithmetic: the arguments are fuzzed, and signed overflow here would
// be a harness bug, not a coro_rpc one.
inline int add(int a, int b) {
  return static_cast<int>(static_cast<unsigned>(a) + static_cast<unsigned>(b));
}
inline std::string echo(std::string s) { return s; }
inline std::string_view echo_view(std::string_view s) { return s; }
inline person_t update_person(person_t p) {
  p.id = static_cast<int32_t>(static_cast<uint32_t>(p.id) + 1u);
  p.name += "!";
  return p;
}
inline size_t count_items(std::vector<person_t> v,
                          std::map<int32_t, std::vector<std::string>> m) {
  return v.size() + m.size();
}
// Reads the request attachment and echoes it back as the response attachment.
inline std::string attach_echo(std::string s) {
  auto *ctx = coro_rpc::get_context();
  std::string a(ctx->get_request_attachment());
  ctx->set_response_attachment(std::move(a));
  return s;
}

}  // namespace fuzz_rpc
