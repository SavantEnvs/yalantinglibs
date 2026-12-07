// struct_pb (iguana pb_reader): protobuf wire bytes -> reflected messages.
// The message types are upstream's own test messages (src/struct_pb/tests).
#include "fuzz_common.hpp"

#include <iostream>  // unittest_proto3.h uses std::cout
#include <string_view>

#include "unittest_proto3.h"

template <typename T>
static void decode(const std::string &buf) {
  try {
    T msg{};
    iguana::from_pb(msg, buf);
    std::string out;
    iguana::to_pb(msg, out);
  } catch (...) {
  }
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  // Decode from a std::string, as upstream's tests and callers do (the bytes
  // usually arrive in a string buffer).
  std::string buf(reinterpret_cast<const char *>(data), size);
  decode<stpb::NestedMsg>(buf);
  decode<stpb::MapMsg>(buf);
  decode<stpb::NestOneofMsg>(buf);
  decode<stpb::RepeatIguanaTypeMsg>(buf);
  return 0;
}
