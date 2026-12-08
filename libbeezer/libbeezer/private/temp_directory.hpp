/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */
#pragma once

#include <cstdlib>
#include <filesystem>
#include <string>

//! A fresh directory below the system's temporary directory, removed with
//! all its contents when the object goes.
class TempDirectory {
 public:
  TempDirectory() {
    std::string pattern =
        (std::filesystem::temp_directory_path() / "beezer-test-XXXXXX")
            .string();
    if (mkdtemp(pattern.data()) != nullptr) {
      fPath = pattern;
    }
  }

  ~TempDirectory() {
    if (!fPath.empty()) {
      std::error_code ignored;
      std::filesystem::remove_all(fPath, ignored);
    }
  }

  TempDirectory(const TempDirectory&) = delete;
  TempDirectory& operator=(const TempDirectory&) = delete;

  const std::string& Path() const { return fPath; }
  std::string Child(const std::string& name) const {
    return fPath + "/" + name;
  }

 private:
  std::string fPath;
};
