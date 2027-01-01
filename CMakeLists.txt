cmake_minimum_required(VERSION 3.22)
project(espixBasic LANGUAGES C)

add_executable(basic src/main.c src/terminal.c src/basic.c)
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
            foreach(suite IN ITEMS terminal language conditionals labels tic_tac_toe hangman)
                add_test(NAME ${suite}
                    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/${suite}.py" "$<TARGET_FILE:basic>")
            endforeach()
            if(UNIX)
                find_program(SQLITE3_CLI sqlite3)
                if(SQLITE3_CLI)
                    add_test(NAME sqlite_meter
                        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/sqlite_meter.py"
                                "$<TARGET_FILE:basic>" "${SQLITE3_CLI}")
                    set_tests_properties(sqlite_meter PROPERTIES SKIP_RETURN_CODE 77)
                endif()
            endif()
        endif()
    endif()
endif()
