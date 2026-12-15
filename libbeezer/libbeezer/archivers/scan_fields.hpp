/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

#pragma once

#include <initializer_list>
#include <span>
#include <string_view>

namespace beezer::details {

// Reads the fields of a line of an archive program's listing as sscanf() does
// with \a format, in place of it (no variable arguments: the fields come as
// spans). It knows the directives the archivers use:
// - white space: any white space of the line, also none;
// - an ordinary character: that character;
// - %[set] and %[^set]: the longest run of characters in, or not in, the set,
//   at least one; the set may hold ranges such as 0-9.
// Each field gets its characters, cut to its size, and a null. As with
// sscanf(), reading stops at the first directive that does not match, and the
// fields after it keep what they hold. Returns the number of fields read.
int scan_fields(std::string_view line, std::string_view format,
                std::initializer_list<std::span<char>> fields);

}  // namespace beezer::details
