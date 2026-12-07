// struct_xml (iguana xml_reader): XML text -> reflected struct.
#include "fuzz_common.hpp"

#include <ylt/struct_xml/xml_reader.h>
#include <ylt/struct_xml/xml_writer.h>

namespace fuzz {
struct xml_doc_t {
  std::string title;
  int32_t version;
  std::vector<item_t> item;
  std::optional<std::string> note;
  iguana::xml_cdata_t<std::string> body;
};
YLT_REFL(xml_doc_t, title, version, item, note, body);
}  // namespace fuzz

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  std::string s(reinterpret_cast<const char *>(data), size);
  try {
    iguana::xml_attr_t<fuzz::xml_doc_t> d{};
    struct_xml::from_xml(d, s);
  } catch (...) {
  }
  try {
    fuzz::doc_t d{};
    struct_xml::from_xml(d, s);
  } catch (...) {
  }
  return 0;
}
