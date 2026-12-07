// iguana DOM JSON parser: JSON text -> iguana::jvalue tree.
#include "fuzz_common.hpp"

#include <system_error>
#include <ylt/struct_json/json_reader.h>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  std::string s(reinterpret_cast<const char *>(data), size);
  {
    iguana::jvalue v;
    std::error_code ec;
    iguana::parse(v, s.begin(), s.end(), ec);
  }
  {
    iguana::jvalue v;
    std::error_code ec;
    iguana::parse<true>(v, s.begin(), s.end(), ec);  // parse_as_double
  }
  return 0;
}
