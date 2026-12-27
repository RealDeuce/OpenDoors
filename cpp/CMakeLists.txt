cmake_minimum_required(VERSION 3.20)
project(OpenDoorsCpp LANGUAGES CXX)
include(CTest)

set(OPENDOORS_VARIANT Static CACHE STRING "Installed SDK library")
set_property(CACHE OPENDOORS_VARIANT PROPERTY STRINGS Static Shared StaticMT)
set(component ${OPENDOORS_VARIANT})
if(WIN32)
    string(APPEND component Console)
endif()
if(MSVC AND OPENDOORS_VARIANT STREQUAL "StaticMT")
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
find_package(OpenDoors 6.4 CONFIG REQUIRED COMPONENTS ${component})

# Unreleased SDKs may report the same package version as the last release.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(CheckCXXSourceCompiles)
include(CMakePushCheckState)
cmake_push_check_state(RESET)
set(CMAKE_REQUIRED_LIBRARIES OpenDoors::${component})
if(CMAKE_C_COMPILER_LOADED)
    include(CheckCSourceCompiles)
    unset(OPENDOORS_NATIVE_SDK CACHE)
    check_c_source_compiles([=[
        #include <OpenDoor.h>
        #if !defined(OD_API_REVISION) || OD_API_REVISION < 9
        #error Older native SDK
        #endif
        int main(void) { return od_get_time_budget(NULL, NULL, NULL) + od_check_wildcat(NULL, NULL, TRUE, NULL, 0, NULL); }
    ]=] OPENDOORS_NATIVE_SDK)
    if(NOT OPENDOORS_NATIVE_SDK)
        message(FATAL_ERROR "OpenDoors SDK revision 9 or later required")
    endif()
endif()
unset(OPENDOORS_SDK_FEATURES CACHE)
check_cxx_source_compiles([=[
    #include <opendoors.hpp>
    #if !defined(OD_API_REVISION) || OD_API_REVISION < 9
    #error Missing OpenDoors SDK features
    #endif
    static_assert(opendoors::api_revision == OD_API_REVISION);
    static_assert(std::is_member_function_pointer_v<decltype(&opendoors::door::read_char)>);
    static_assert(std::is_member_function_pointer_v<decltype(&opendoors::door::read_line_with)>);
    static_assert(std::is_member_function_pointer_v<decltype(&opendoors::door::read_cp437)>);
    static_assert(std::is_copy_assignable_v<opendoors::drop_record>);
    static_assert(std::is_same_v<decltype(std::declval<opendoors::drop_record>().name()),
                                 std::string>);
    int main() {
        DWORD s;
        tODTransport info;
        auto glyph = opendoors::cp437_to_unicode(0x82);
        auto byte = opendoors::unicode_to_cp437(glyph);
        static_assert(std::is_same_v<decltype(std::declval<opendoors::door&>().time_budget()),
                                     opendoors::time_budget>);
        static_assert(std::is_same_v<decltype(opendoors::door::writeback_info()),
                                     std::optional<opendoors::writeback_info>>);
        od_set_input_pending(FALSE);
        return od_get_dropfile_transport(nullptr, &info) + od_get_time_budget(&s, nullptr, nullptr)
            + od_get_writeback_info(nullptr, nullptr, nullptr)
            + byte.value_or(0)
            + od_check_wildcat(nullptr, nullptr, TRUE, nullptr, 0, nullptr)
            + od_local_stdio_compatible(nullptr, TRUE)
            + od_try_set_cursor(1, 1) + od_get_launch_info(nullptr, nullptr, nullptr, nullptr);
    }
]=] OPENDOORS_SDK_FEATURES)
cmake_pop_check_state()
if(NOT OPENDOORS_SDK_FEATURES)
    message(FATAL_ERROR "Requires matching OpenDoors C++ and C SDK revision 9 or later")
endif()

function(door_program name)
    add_executable(${name} ${ARGN})
    target_link_libraries(${name} PRIVATE OpenDoors::${component})
    target_compile_features(${name} PRIVATE cxx_std_20)
    set_target_properties(${name} PROPERTIES CXX_EXTENSIONS OFF)
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4 /utf-8 /permissive- /Zc:__cplusplus)
    else()
        target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

door_program(hello examples/hello.cpp)
door_program(binary examples/binary.cpp)
door_program(vote examples/vote.cpp)
door_program(ski examples/ski.cpp)

if(BUILD_TESTING)
    door_program(consumer tests/consumer.cpp tests/other.cpp)
    target_link_libraries(consumer PRIVATE ${CMAKE_DL_LIBS})
    if(OPENDOORS_VARIANT STREQUAL "Shared")
        add_test(NAME consumer COMMAND consumer "$<TARGET_FILE:OpenDoors::Shared>")
    else()
        add_test(NAME consumer COMMAND consumer)
    endif()
    door_program(codec tests/codec.cpp)
    add_test(NAME codec COMMAND codec)

    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    find_package(Threads REQUIRED)
    function(door_tests script target)
        foreach(scenario IN LISTS ARGN)
            add_test(NAME ${target}.${scenario}
                COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/${script}.py"
                        "$<TARGET_FILE:${target}>" "${scenario}")
            set_tests_properties(${target}.${scenario} PROPERTIES TIMEOUT 20)
        endforeach()
    endfunction()
    door_program(lifecycle tests/lifecycle.cpp tests/reopen.cpp)
    target_link_libraries(lifecycle PRIVATE Threads::Threads)
    door_tests(session lifecycle finish hangup scope unwind run race automatic fatal handoff destroy)
    # Compile against real declarations but supply deterministic native calls
    # in this executable alone, including failed initialization and shutdown.
    add_executable(native_failure tests/native_failure.cpp)
    target_compile_features(native_failure PRIVATE cxx_std_20)
    target_include_directories(native_failure PRIVATE
        "$<TARGET_PROPERTY:OpenDoors::${component},INTERFACE_INCLUDE_DIRECTORIES>")
    target_compile_definitions(native_failure PRIVATE OD_WIN32_STATIC OD_WINDOWS_CONSOLE)
    target_link_libraries(native_failure PRIVATE Threads::Threads)
    door_tests(session native_failure startup shutdown both stale disconnect carrier_error lost poll_lost manual_lost partial interrupted log_open bitmap callbacks chat_filter interleaved window_late window_callback)

    door_program(caller tests/caller.cpp)
    door_tests(session caller config door32 node_zero gap bbsdev doordrop deadline cleanup double_failure run_from run_from_failure)

    door_program(capabilities tests/capabilities.cpp)
    door_tests(session capabilities extended startup)
    door_tests(remote capabilities interactive)

    door_program(display tests/display.cpp)
    door_tests(session display local_screen)
    if(UNIX)
        door_tests(session display local_encoding)
    endif()
    door_tests(remote display screen cp437 utf8 plain file)

    door_program(input tests/input.cpp)
    door_tests(session input local_input input_exit idle)
    if(UNIX)
        door_tests(session input stdio)
    endif()
    door_tests(remote input keys lines deadline fragmented lossy lost)

    door_tests(examples binary empty maximum split oversize timeout mode_change)
    door_tests(examples hello help remote)
    if(UNIX)
        door_tests(examples hello local)
    endif()

    door_program(transport tests/transport.cpp)
    door_tests(session transport suppression)
    door_tests(remote transport raw none rx tx both inherited)
    if(UNIX)
        door_tests(remote transport handle)
    endif()

    door_program(services tests/services.cpp)
    door_tests(session services notify warning reserve)
    door_tests(remote services menu contention)

    door_program(slalom tests/slalom.cpp)
    add_test(NAME slalom COMMAND slalom)
    door_tests(examples ski ansi plain load corrupt)

    add_test(NAME ski.scores
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/scores.py"
                "$<TARGET_FILE:services>" "$<TARGET_FILE:ski>" "$<TARGET_FILE:ski>")
    set_tests_properties(ski.scores PROPERTIES TIMEOUT 35)

    door_program(records tests/records.cpp)
    add_test(NAME records COMMAND records)
    door_tests(vote vote append errors contention last_answer)
    set(OPENDOORS_C_VOTE "" CACHE FILEPATH "Optional C Vote interoperability test executable")
    if(OPENDOORS_C_VOTE)
        add_test(NAME vote.interop
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/vote.py"
                    "$<TARGET_FILE:vote>" interop "${OPENDOORS_C_VOTE}")
        set_tests_properties(vote.interop PROPERTIES TIMEOUT 35)
        foreach(scenario IN ITEMS same_question different_questions creator)
            foreach(first IN ITEMS native binding)
                set(first_vote "${OPENDOORS_C_VOTE}")
                if(first STREQUAL "binding")
                    set(first_vote "$<TARGET_FILE:vote>")
                endif()
                add_test(NAME vote.${scenario}.${first}
                    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/vote.py"
                        "${first_vote}" ${scenario} "${OPENDOORS_C_VOTE}")
                set_tests_properties(vote.${scenario}.${first} PROPERTIES TIMEOUT 35)
            endforeach()
        endforeach()
    endif()
endif()
