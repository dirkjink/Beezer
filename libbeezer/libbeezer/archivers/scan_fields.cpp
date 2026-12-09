/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

#include <libbeezer/archivers/scan_fields.hpp>

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <initializer_list>
#include <optional>
#include <span>
#include <string_view>

namespace beezer::details {

namespace {

bool is_space(char c) {
  return std::isspace(static_cast<unsigned char>(c)) != 0;
}

// Whether \a c is in \a set, the part of a %[...] directive between the
// brackets without the ^
bool in_set(std::string_view set, char c) {
  for (size_t i = 0; i < set.size(); i++) {
    if (i + 2 < set.size() && set[i + 1] == '-') {
      if (c >= set[i] && c <= set[i + 2]) {
        return true;
      }
      i += 2;
    } else if (c == set[i]) {
      return true;
    }
  }
  return false;
}

// A %[...] directive of the format
struct SetDirective {
  std::string_view set;  // between the brackets, without the ^
  bool negated = false;
  size_t next = 0;  // where the format goes on after the directive
};

// The %[...] directive at \a start of \a format; none if it is another
// directive
std::optional<SetDirective> parse_set(std::string_view format, size_t start) {
  size_t pos = start + 1;
  if (pos >= format.size() || format[pos] != '[') {
    return std::nullopt;
  }
  pos++;
  SetDirective directive;
  directive.negated = pos < format.size() && format[pos] == '^';
  if (directive.negated) {
    pos++;
  }
  const size_t set_start = pos;
  if (pos < format.size() && format[pos] == ']') {
    pos++;  // a ] right after the [ or the ^ is part of the set
  }
  pos = std::min(format.find(']', pos), format.size());
  directive.set = format.substr(set_start, pos - set_start);
  directive.next = pos + 1;
  return directive;
}

// Matches the white space and ordinary characters of \a format from
// \a directive on against \a line from \a pos on, up to the next %, and moves
// both past them. False if the line does not match or no % is left.
bool match_literals(std::string_view line, size_t& pos, std::string_view format,
                    size_t& directive) {
  for (; directive < format.size() && format[directive] != '%'; directive++) {
    const char c = format[directive];
    if (is_space(c)) {
      while (pos < line.size() && is_space(line[pos])) {
        pos++;
      }
    } else if (pos < line.size() && line[pos] == c) {
      pos++;
    } else {
      return false;
    }
  }
  return directive < format.size();
}

// Copies \a text into \a field, cut to its size, with a null
void store(std::string_view text, std::span<char> field) {
  if (field.empty()) {
    return;
  }
  const size_t length = std::min(text.size(), field.size() - 1);
  text.copy(field.data(), length);
  field[length] = '\0';
}

}  // namespace

int scan_fields(std::string_view line, std::string_view format,
                std::initializer_list<std::span<char>> fields) {
  int count = 0;
  size_t pos = 0;
  size_t directive = 0;
  for (const std::span<char> field : fields) {
    if (!match_literals(line, pos, format, directive)) {
      return count;
    }
    const std::optional<SetDirective> set = parse_set(format, directive);
    if (!set) {
      return count;
    }
    size_t end = pos;
    while (end < line.size() && in_set(set->set, line[end]) != set->negated) {
      end++;
    }
    if (end == pos) {
      return count;
    }
    store(line.substr(pos, end - pos), field);
    pos = end;
    directive = set->next;
    count++;
  }
  return count;
}

}  // namespace beezer::details
