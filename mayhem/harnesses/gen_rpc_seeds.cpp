// Writes the fuzz_rpc_server seed frames: one coro_rpc request (or several
// back to back) per file, encoded the way coro_rpc_client::prepare_buffer
// does it. Not part of the build; regenerate the seeds with
//   clang++ -std=c++20 -pthread -I include -I include/ylt \
//     -I include/ylt/standalone -I include/ylt/thirdparty \
//     mayhem/harnesses/gen_rpc_seeds.cpp -o /tmp/gen && \
//   /tmp/gen mayhem/fuzz_rpc_server/testsuite
#include <fstream>
#include <ylt/coro_rpc/coro_rpc_client.hpp>

#include "fuzz_rpc_funcs.hpp"

using coro_rpc::protocol::coro_rpc_protocol;

template <auto func, typename... Args>
std::string frame(uint32_t seq, std::string attachment, Args &&...args) {
  std::string buf;
  constexpr std::size_t off = coro_rpc_protocol::REQ_HEAD_LEN;
  if constexpr (sizeof...(Args) > 0)
    struct_pack::serialize_to_with_offset(buf, off, args...);
  else
    buf.resize(off);
  coro_rpc_protocol::req_header h{};
  h.magic = coro_rpc_protocol::magic_number;
  h.function_id = coro_rpc::func_id<func>();  // MD5 of the function's name
  h.seq_num = seq;
  h.length = buf.size() - off;
  h.attach_length = attachment.size();
  auto len = struct_pack::get_needed_size<
      struct_pack::sp_config::DISABLE_ALL_META_INFO>(h);
  struct_pack::serialize_to<struct_pack::sp_config::DISABLE_ALL_META_INFO>(
      buf.data(), len, h);
  return buf + attachment;
}

int main(int argc, char **argv) {
  if (argc != 2) return 2;
  using namespace fuzz_rpc;
  std::string dir = argv[1];
  auto put = [&](const char *name, const std::string &s) {
    std::ofstream(dir + "/" + name, std::ios::binary) << s;
  };
  person_t p{7, "ann", {1, 2, 3}, {{"k", "v"}}, 1.5, std::string("t")};
  put("ping", frame<ping>(1, ""));
  put("add", frame<add>(2, "", 1, 2));
  put("echo", frame<echo>(3, "", std::string("hello")));
  put("echo_view", frame<echo_view>(4, "", std::string_view("view")));
  put("update_person", frame<update_person>(5, "", p));
  put("count_items",
      frame<count_items>(6, "", std::vector<person_t>{p, p},
                         std::map<int32_t, std::vector<std::string>>{
                             {1, {"a", "b"}}}));
  put("attach_echo", frame<attach_echo>(7, "ATTACHMENT", std::string("x")));
  put("pipelined", frame<add>(8, "", 3, 4) + frame<echo>(9, "", std::string("y")) +
                       frame<ping>(10, ""));
  return 0;
}
