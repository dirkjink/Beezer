# Common compiler settings for Beezer's targets, after NewGUI's
# NguiCompilerOptions.cmake.
#
#   beezer_configure_target(<target>)
#
# C++23 (with GNU extensions, which Haiku's code relies on), the warning
# level, optionally warnings as errors and coverage, and no absolute source
# paths in the objects (reproducible builds).

function(beezer_configure_target target)
    target_compile_features(${target} PUBLIC cxx_std_23)
    set_target_properties(${target} PROPERTIES CXX_EXTENSIONS ON)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wdate-time
        "-ffile-prefix-map=${PROJECT_SOURCE_DIR}/=")
    if(BEEZER_WARNINGS_AS_ERRORS)
        target_compile_options(${target} PRIVATE -Werror)
    endif()
    # The libFuzzer build (preset fuzz): Beezer's code instrumented for the
    # fuzzer and checked by ASan and UBSan; the executables link the fuzzer
    # itself (tests/CMakeLists.txt)
    if(BEEZER_FUZZING)
        target_compile_options(${target} PRIVATE
            -fsanitize=fuzzer-no-link,address,undefined -fno-sanitize-recover=undefined
            -fno-sanitize=vptr -fno-omit-frame-pointer)
        target_link_options(${target} PUBLIC -fsanitize=address,undefined)
    endif()
    # Coverage of the docs site (preset docs): the notes of every target that
    # is Beezer's, gcovr reads them after the test run (the counters atomic:
    # Beezer's threads run the same code at once, and counters updated without
    # that come out wrong, even negative)
    if(BEEZER_COVERAGE)
        target_compile_options(${target} PRIVATE --coverage -fprofile-update=atomic)
        target_link_options(${target} PUBLIC --coverage)
    endif()
endfunction()
