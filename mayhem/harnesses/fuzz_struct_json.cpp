// struct_json (iguana json_reader): JSON text -> reflected struct.
#include "fuzz_common.hpp"

#include <system_error>
#include <ylt/struct_json/json_reader.h>
#include <ylt/struct_json/json_writer.h>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  // iguana's reader expects a contiguous, NUL-terminated buffer.
  std::string s(reinterpret_cast<const char *>(data), size);
  fuzz::doc_t d{};
  std::error_code ec;
  struct_json::from_json(d, s, ec);
  if (!ec) {
    // The writer reports invalid input (a string field holding bytes that are not valid UTF-8,
    // which the reader accepts) by throwing std::runtime_error ("illegal unicode character",
    // iguana/util.hpp); exceptions are iguana's error channel, so a real caller catches them.
    try {
      std::string out;
      struct_json::to_json(d, out);
      fuzz::doc_t d2{};
      std::error_code ec2;
      struct_json::from_json(d2, out, ec2);
    } catch (const std::exception &) {
    }
  }
  try {
    std::vector<fuzz::item_t> v;
    struct_json::from_json(v, s);
  } catch (...) {
  }
  return 0;
}
