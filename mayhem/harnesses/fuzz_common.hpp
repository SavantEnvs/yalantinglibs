// Shared definitions for the yalantinglibs fuzz harnesses.
#pragma once
#include <arpa/inet.h>  // cinatra/websocket.hpp uses ntohs without including it

// Silence cinatra's stderr/stdout logging (it logs every failed parse, and
// would otherwise dominate the execution time).
#define CINATRA_LOG_ERROR cinatra::NULL_LOGGER
#define CINATRA_LOG_WARNING cinatra::NULL_LOGGER
#define CINATRA_LOG_INFO cinatra::NULL_LOGGER
#define CINATRA_LOG_DEBUG cinatra::NULL_LOGGER

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <ylt/reflection/user_reflect_macro.hpp>

namespace fuzz {

struct point_t {
  int32_t x;
  double y;
};
YLT_REFL(point_t, x, y);

struct item_t {
  int64_t id;
  std::string name;
  std::vector<int32_t> values;
  point_t pos;
};
YLT_REFL(item_t, id, name, values, pos);

// A reflected struct covering the member kinds the text readers parse:
// numbers, bools, strings, arrays of scalars and of structs, nested structs,
// maps and optionals.
struct doc_t {
  int32_t version;
  bool enabled;
  uint64_t big;
  float ratio;
  double score;
  char c;
  std::string title;
  std::vector<std::string> tags;
  std::vector<item_t> items;
  std::map<std::string, int32_t> counts;
  std::optional<point_t> origin;
  std::optional<std::string> note;
};
YLT_REFL(doc_t, version, enabled, big, ratio, score, c, title, tags, items,
         counts, origin, note);

}  // namespace fuzz
