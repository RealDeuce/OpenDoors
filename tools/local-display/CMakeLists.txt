cmake_minimum_required(VERSION 3.22)

set(console_source "${PROJECT_SOURCE_DIR}/third_party/st_console")
set(BUILD_TESTING OFF)
set(ST_CONSOLE_TEST OFF)
set(ST_CONSOLE_OPENGL OFF)
set(ST_CONSOLE_SLANG OFF)
set(ST_CONSOLE_SDL OFF)
set(ST_CONSOLE_CURSES OFF)
foreach(dependency IN ITEMS WAYLAND XKBCOMMON X11 XINERAMA XRANDR XRENDER TERMINFO)
    set(ST_DEP_${dependency}_SOURCE INSTALLED)
endforeach()
include("${console_source}/cmake/SynctermCStandard.cmake")
add_subdirectory("${console_source}/src/console"
    "${CMAKE_CURRENT_BINARY_DIR}/console" EXCLUDE_FROM_ALL)

add_executable(opendoors-local-display local_display.c)
set_target_properties(opendoors-local-display PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
target_compile_features(opendoors-local-display PRIVATE c_std_17)
target_include_directories(opendoors-local-display PRIVATE
    "${PROJECT_SOURCE_DIR}/src" "${PROJECT_SOURCE_DIR}/include" "${console_source}")
target_link_libraries(opendoors-local-display PRIVATE st_console st_codepage)
if(APPLE)
    target_compile_definitions(opendoors-local-display PRIVATE OD_DISPLAY_QUARTZ=1)
endif()
if(OD_HAVE_SPAWN_CLOSEFROM)
    target_compile_definitions(opendoors-local-display PRIVATE OD_HAVE_SPAWN_CLOSEFROM=1)
endif()
install(TARGETS opendoors-local-display RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES "${console_source}/LICENSE"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/opendoors" RENAME LICENSE.SyncTERM)
install(FILES "${console_source}/src/text/unicode_text/LICENSE.UNICODE"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/opendoors")
