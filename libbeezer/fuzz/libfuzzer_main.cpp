/*
 * Copyright 2026, The NewGUI Authors. All rights reserved.
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 * SPDX-License-Identifier: MIT
 *
 * Taken from NewGUI (tests/fuzz/libfuzzer_main.cpp), in Beezer's namespace.
 */

// Entry point of a libFuzzer executable: one per fuzz target, built from the
// target file and this file (BEEZER_FUZZING, Clang only).

#include <libbeezer/private/fuzz_target.hpp>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <span>

namespace {

beezer_test::FuzzFunction target = nullptr;

}  // namespace

namespace beezer_test {

FuzzTargetRegistration::FuzzTargetRegistration(const char* name,
                                               FuzzFunction function) {
  if (target != nullptr) {
    std::fprintf(stderr, "fuzz target %s: only one target per executable\n",
                 name);
    std::abort();
  }
  target = function;
}

void fuzz_check_failed(const char* expression, const char* file, int line) {
  std::fprintf(stderr, "%s:%d: fuzz invariant failed: %s\n", file, line,
               expression);
  std::abort();
}

}  // namespace beezer_test

// libFuzzer's entry point; the name is fixed.
// NOLINTNEXTLINE(readability-identifier-naming)
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data,
                                      std::size_t size) {
  target(std::span<const std::uint8_t>(data, size));
  return 0;
}
