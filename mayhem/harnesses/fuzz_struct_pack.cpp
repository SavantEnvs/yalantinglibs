// struct_pack binary deserializer: bytes -> reflected aggregate.
#include "fuzz_common.hpp"

#include <array>
#include <list>
#include <set>
#include <string_view>
#include <unordered_map>
#include <variant>
#include <ylt/struct_pack.hpp>

namespace fuzz {
struct pack_t {
  doc_t doc;
  std::variant<int32_t, std::string, item_t> var;
  struct_pack::var_int32_t vi;
  struct_pack::var_uint64_t vu;
  std::array<int16_t, 3> arr;
  std::set<std::string> names;
  std::list<point_t> points;
  std::unordered_map<int32_t, std::vector<std::string>> index;
  std::vector<std::vector<uint8_t>> blobs;
  struct_pack::compatible<std::string> extra;
  struct_pack::compatible<std::vector<int64_t>, 20240101> extra2;
};
}  // namespace fuzz

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  std::string_view view(reinterpret_cast<const char *>(data), size);
  {
    fuzz::pack_t p{};
    auto ec = struct_pack::deserialize_to(p, view);
    if (!ec) {
      // Round-trip the decoded value through the serializer.
      auto out = struct_pack::serialize<std::string>(p);
      fuzz::pack_t q{};
      (void)struct_pack::deserialize_to(q, out);
    }
  }
  {
    fuzz::doc_t d{};
    size_t consumed = 0;
    (void)struct_pack::deserialize_to_with_offset(d, view, consumed);
  }
  {
    auto r = struct_pack::get_field<fuzz::doc_t, 6>(view);
    (void)r;
  }
  {
    auto r = struct_pack::deserialize<std::vector<std::string>, int32_t>(view);
    (void)r;
  }
  return 0;
}
