# Formatting and static analysis targets (coding-standards.md section 13). Both run as ctest entries so the
# ci-release preset fails on drift. CC_SOURCES_FOR_LINT is filled by the subdirectories (cc_core, cc_tests).
find_program(CC_CLANG_FORMAT clang-format PATHS "C:/Program Files/LLVM/bin")
find_program(CC_CLANG_TIDY clang-tidy PATHS "C:/Program Files/LLVM/bin")

set(CC_SOURCES_FOR_LINT "" CACHE INTERNAL "sources checked by cc_format_check / cc_tidy")

function(cc_lint_sources)
    set(abs "")
    foreach(src IN LISTS ARGN)
        get_filename_component(path "${src}" ABSOLUTE)
        list(APPEND abs "${path}")
    endforeach()
    set(CC_SOURCES_FOR_LINT ${CC_SOURCES_FOR_LINT} ${abs} CACHE INTERNAL "sources checked by cc_format_check / cc_tidy")
endfunction()

# One quoted path a line, for the tools' @file argument: the list on the command line itself passed the length a
# Windows process can be started with (2026-12-15, at about 390 sources), and the test then did not run at all.
function(cc_write_lint_list file)
    set(text "")
    foreach(src IN LISTS ARGN)
        string(APPEND text "\"${src}\"\n")
    endforeach()
    file(WRITE "${file}" "${text}")
endfunction()

function(cc_add_lint_targets)
    if(CC_CLANG_FORMAT)
        set(format_list "${CMAKE_BINARY_DIR}/lint-format.rsp")
        cc_write_lint_list("${format_list}" ${CC_SOURCES_FOR_LINT})
        add_custom_target(cc_format_check
            COMMAND "${CC_CLANG_FORMAT}" --dry-run --Werror "@${format_list}"
            COMMENT "clang-format --dry-run (coding-standards section 3)"
            VERBATIM)
        add_custom_target(cc_format
            COMMAND "${CC_CLANG_FORMAT}" -i "@${format_list}"
            COMMENT "clang-format -i"
            VERBATIM)
        add_test(NAME lint.format COMMAND "${CC_CLANG_FORMAT}" --dry-run --Werror "@${format_list}")
    else()
        message(WARNING "clang-format not found: cc_format_check and lint.format are unavailable")
    endif()
    if(CC_CLANG_TIDY)
        set(tidy_sources ${CC_SOURCES_FOR_LINT})
        list(FILTER tidy_sources INCLUDE REGEX "\\.cpp$")
        set(tidy_list "${CMAKE_BINARY_DIR}/lint-tidy.rsp")
        cc_write_lint_list("${tidy_list}" ${tidy_sources})
        add_custom_target(cc_tidy
            COMMAND "${CC_CLANG_TIDY}" -p "${CMAKE_BINARY_DIR}" --quiet "@${tidy_list}"
            COMMENT "clang-tidy (coding-standards section 4, 8, 16)"
            VERBATIM)
        add_test(NAME lint.tidy COMMAND "${CC_CLANG_TIDY}" -p "${CMAKE_BINARY_DIR}" --quiet "@${tidy_list}")
    else()
        message(WARNING "clang-tidy not found: cc_tidy and lint.tidy are unavailable")
    endif()
endfunction()
