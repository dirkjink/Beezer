/*
 * Copyright 2026, The NewGUI Authors. All rights reserved.
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 * SPDX-License-Identifier: MIT
 *
 * Taken from NewGUI (tests/fuzz/FuzzTarget.h), in Beezer's namespace.
 */
#pragma once

#include <cstdint>
#include <span>

namespace beezer_test {

/*!	The body of a fuzz target: receives one input and checks the invariants
        of the code under test with BEEZER_FUZZ_CHECK.
*/
using FuzzFunction = void (*)(std::span<const std::uint8_t> data);

/*!	Registers a fuzz target: libbeezer/fuzz/libfuzzer_main.cpp makes it the
        function LLVMFuzzerTestOneInput() calls, in the libFuzzer build and in
        the regression build (fuzz/regression_main.cpp) alike.
*/
class FuzzTargetRegistration {
 public:
  FuzzTargetRegistration(const char* name, FuzzFunction function);
};

/*!	Reports a broken invariant: a test failure in the regression build, an
        abort (and thus a finding) in the libFuzzer build.
*/
void fuzz_check_failed(const char* expression, const char* file, int line);

}  // namespace beezer_test

/*!	Defines the fuzz target \a Name; the function body follows the macro.
        The target file is <Name>.fuzz.cpp next to the code it fuzzes
   (CONVENTION.md, section 9; libbeezer/CMakeLists.txt,
   libbeezer_add_fuzz_target).
*/
#define BEEZER_FUZZ_TARGET(Name)                                    \
  static void BeezerFuzz##Name(std::span<const std::uint8_t> data); \
  static const ::beezer_test::FuzzTargetRegistration                \
      kBeezerFuzzRegistration##Name(#Name, &BeezerFuzz##Name);      \
  static void BeezerFuzz##Name(std::span<const std::uint8_t> data)

/*!	Checks an invariant inside a fuzz target. */
#define BEEZER_FUZZ_CHECK(condition)                                    \
  do {                                                                  \
    if (!(condition))                                                   \
      ::beezer_test::fuzz_check_failed(#condition, __FILE__, __LINE__); \
  } while (false)
