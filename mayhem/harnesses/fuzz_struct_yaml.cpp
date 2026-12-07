// struct_yaml (iguana yaml_reader): YAML text -> reflected struct.
#include "fuzz_common.hpp"

#include <system_error>
#include <ylt/struct_yaml/yaml_reader.h>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  std::string s(reinterpret_cast<const char *>(data), size);
  try {
    fuzz::doc_t d{};
    struct_yaml::from_yaml(d, s);
  } catch (...) {
  }
  {
    fuzz::doc_t d{};
    std::error_code ec;
    struct_yaml::from_yaml(d, s, ec);
  }
  return 0;
}
