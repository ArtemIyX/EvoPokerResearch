set(revision unknown)
if(GIT_EXECUTABLE)
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" rev-parse --short=12 HEAD
        WORKING_DIRECTORY "${SOURCE_DIR}"
        RESULT_VARIABLE head_status
        OUTPUT_VARIABLE head
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
    )
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" status --porcelain --untracked-files=no
        WORKING_DIRECTORY "${SOURCE_DIR}"
        RESULT_VARIABLE change_status
        OUTPUT_VARIABLE changes
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
    )
    if(head_status STREQUAL "0" AND change_status STREQUAL "0" AND head MATCHES "^[0-9a-f]+$")
        set(revision "${head}")
        if(NOT changes STREQUAL "")
            string(APPEND revision "-dirty")
        endif()
    endif()
endif()

# Keep the existing timestamp when the revision has not changed.
file(CONFIGURE OUTPUT "${OUTPUT_HEADER}"
    CONTENT "#pragma once\n\n#define THREE_CARD_POKER_REVISION \"@revision@\"\n"
    @ONLY NEWLINE_STYLE LF)
