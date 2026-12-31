cmake_minimum_required(VERSION 3.22)
project(espixBasic LANGUAGES C)

set(basic_sources src/main.c src/terminal.c src/basic.c)
add_executable(basic ${basic_sources})
target_compile_features(basic PRIVATE c_std_11)
target_compile_options(basic PRIVATE -Wall -Wextra)
target_link_libraries(basic PRIVATE m)

if(ESPIX_UAPP)
    target_compile_options(basic PRIVATE -Os)
    if(ESPIX_TARGET STREQUAL "esp32s3")
        # A dynamically linked S3 app requires the board's exact libc build ID.
        target_link_options(basic PRIVATE -static)
    endif()
endif()

if(NOT CMAKE_CROSSCOMPILING)
    include(CTest)
    if(BUILD_TESTING)
        find_package(Python3 QUIET COMPONENTS Interpreter)
        if(Python3_Interpreter_FOUND)
            foreach(suite IN ITEMS terminal language conditionals labels numeric_input program_size)
                add_test(NAME ${suite}
                    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/${suite}.py" "$<TARGET_FILE:basic>")
            endforeach()

            include(CheckLinkerFlag)
            check_linker_flag(C "LINKER:--wrap=malloc" can_wrap_malloc)
            if(can_wrap_malloc)
                add_executable(basic_limited_alloc ${basic_sources} tests/limited_alloc.c)
                target_compile_features(basic_limited_alloc PRIVATE c_std_11)
                target_link_options(basic_limited_alloc PRIVATE "LINKER:--wrap=malloc,--wrap=calloc,--wrap=realloc")
                target_link_libraries(basic_limited_alloc PRIVATE m)
                add_test(NAME allocation_failure
                    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/allocation_failure.py"
                            "$<TARGET_FILE:basic_limited_alloc>")
            endif()
        endif()
    endif()
endif()
