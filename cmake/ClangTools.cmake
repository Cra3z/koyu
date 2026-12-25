find_program(KOYU_CLANG_FORMAT_EXE
    NAMES clang-format clang-format.exe
    HINTS
        "C:/Program Files (x86)/Microsoft Visual Studio/18/BuildTools/VC/Tools/Llvm/x64/bin"
        "C:/Program Files/Microsoft Visual Studio/18/BuildTools/VC/Tools/Llvm/x64/bin"
        "D:/app/devtools/Microsoft Visual Studio/2022/Community/VC/Tools/Llvm/x64/bin"
)

find_program(KOYU_CLANG_TIDY_EXE
    NAMES clang-tidy clang-tidy.exe
    HINTS
        "C:/Program Files (x86)/Microsoft Visual Studio/18/BuildTools/VC/Tools/Llvm/x64/bin"
        "C:/Program Files/Microsoft Visual Studio/18/BuildTools/VC/Tools/Llvm/x64/bin"
        "D:/app/devtools/Microsoft Visual Studio/2022/Community/VC/Tools/Llvm/x64/bin"
)

function(koyu_register_clang_tools)
    cmake_parse_arguments(ARG "" "" "SOURCES;HEADERS" ${ARGN})
    set(all_files ${ARG_HEADERS} ${ARG_SOURCES})

    if(KOYU_CLANG_FORMAT_EXE AND all_files)
        add_custom_target(koyu_format
            COMMAND "${KOYU_CLANG_FORMAT_EXE}" -i ${all_files}
            WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
            COMMENT "Formatting koyu C++ sources with clang-format"
            VERBATIM
        )
        add_custom_target(koyu_format_check
            COMMAND "${KOYU_CLANG_FORMAT_EXE}" --dry-run --Werror ${all_files}
            WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
            COMMENT "Checking koyu C++ formatting with clang-format"
            VERBATIM
        )
    endif()

    if(KOYU_CLANG_TIDY_EXE AND ARG_SOURCES)
        set(tidy_script "${CMAKE_BINARY_DIR}/run_clang_tidy.cmake")
        string(JOIN ";" joined_sources ${ARG_SOURCES})
        string(REGEX REPLACE "([.+*?^$|()\\[\\]{}])" "\\\\\\1" escaped_src_dir "${CMAKE_SOURCE_DIR}")
        string(REPLACE "/" "[/\\\\\\\\]" header_filter_prefix "${escaped_src_dir}")
        file(WRITE "${tidy_script}"
            "set(SOURCES \"${joined_sources}\")\n"
            "set(FAILED FALSE)\n"
            "foreach(src IN LISTS SOURCES)\n"
            "    message(STATUS \"[clang-tidy] \${src}\")\n"
            "    execute_process(\n"
            "        COMMAND \"${KOYU_CLANG_TIDY_EXE}\" -p \"${CMAKE_BINARY_DIR}\" \"--header-filter=^${header_filter_prefix}[/\\\\\\\\](include|src|bindings)[/\\\\\\\\].*\" \"--warnings-as-errors=*\" --extra-arg=-Wno-unknown-argument \"\${src}\"\n"
            "        RESULT_VARIABLE res\n"
            "    )\n"
            "    if(NOT res EQUAL 0)\n"
            "        set(FAILED TRUE)\n"
            "    endif()\n"
            "endforeach()\n"
            "if(FAILED)\n"
            "    message(FATAL_ERROR \"clang-tidy reported errors\")\n"
            "endif()\n"
        )
        add_custom_target(koyu_tidy
            COMMAND "${CMAKE_COMMAND}" -P "${tidy_script}"
            WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
            COMMENT "Running clang-tidy across koyu sources"
            VERBATIM
        )
    endif()
endfunction()
