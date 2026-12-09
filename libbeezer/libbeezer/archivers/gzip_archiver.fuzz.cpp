/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

// The readers of GZipArchiver: the output of gzip (gzip -l), as an archive from
// anywhere makes the program print it. The first byte chooses the reader (open,
// then the error stream), the rest is the output.

#include <libbeezer/archivers/gzip_archiver.hpp>

#include <libbeezer/private/archiver_output.hpp>

#include <cstddef>
#include <cstdint>
#include <span>

// libFuzzer's entry point; the name is fixed by libFuzzer.
// NOLINTNEXTLINE(readability-identifier-naming)
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* bytes,
                                      std::size_t size) {
  // What is tested: GZipArchiver's readers of the archive program's output (the
  //   listing, extracting, testing, adding, deleting) and the error stream,
  //   with arbitrary bytes as that output.
  // Success criteria: No reader crashes, reads or writes out of bounds or runs
  //   into undefined behavior (ASan, UBSan); every listed entry has a path that
  //   contains its name, and the tree built from the listing has a row with a
  //   path for every file and folder, folders as super items.
  // Why it matters: The output carries what an archive holds - names, sizes,
  //   dates - so an archive from anywhere chooses it; a fixed buffer that a
  //   long name overruns is a way into Beezer.
  using namespace beezer;
  using namespace beezer::details;
  const std::span<const std::uint8_t> data(bytes, size);
  if (data.empty()) {
    return 0;
  }
  auto output = open_output(data.subspan(1));
  if (output == nullptr) {
    return 0;
  }

  ArchiverProbe<GZipArchiver> ark;
  const ReaderResults results;
  switch (data[0] % 2) {
    case 0:
      (void)ark.read_open(output.get());
      break;
    default:
      (void)ark.read_err_stream(output.get(), nullptr);
      break;
  }
  ark.check_entries();
  ark.fill_and_check_lists();
  return 0;
}
