cmake_minimum_required(VERSION 3.16)

project(PacManING2 VERSION 1.0.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

option(PACMAN_ENABLE_WARNINGS "Enable extra compiler warnings" ON)
option(PACMAN_ENABLE_SANITIZERS "Build with AddressSanitizer and UndefinedBehaviorSanitizer (GCC/Clang)" OFF)
option(PACMAN_BUILD_TESTS "Build the unit tests (no SDL needed)" ON)
option(PACMAN_BUILD_SMOKE_TEST "Build the scripted smoke test that drives the real game" OFF)

# Logic that does not depend on SDL, shared by the game and the unit tests
add_library(pacman_core STATIC
    src/maze.c
    src/save.c
)
target_include_directories(pacman_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
if(NOT MSVC)
    target_link_libraries(pacman_core PUBLIC m)
endif()

function(pacman_set_options target)
    if(PACMAN_ENABLE_WARNINGS)
        target_compile_options(${target} PRIVATE
            $<$<C_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic -Wshadow -Wformat=2 -Wstrict-prototypes>
            $<$<C_COMPILER_ID:MSVC>:/W4>
        )
    endif()
    if(PACMAN_ENABLE_SANITIZERS AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
endfunction()
pacman_set_options(pacman_core)

if(PACMAN_BUILD_TESTS)
    enable_testing()
    add_executable(pacman_tests tests/tests.c)
    target_link_libraries(pacman_tests PRIVATE pacman_core)
    pacman_set_options(pacman_tests)
    add_test(NAME pacman_tests COMMAND pacman_tests)
endif()

# SDL2 and its add-on libraries. Prefer their CMake packages, fall back to
# pkg-config for distributions that do not ship them.
find_package(SDL2 CONFIG QUIET)
find_package(SDL2_image CONFIG QUIET)
find_package(SDL2_mixer CONFIG QUIET)
find_package(SDL2_ttf CONFIG QUIET)

set(PACMAN_SDL_LIBS "")
if(TARGET SDL2::SDL2 AND TARGET SDL2_image::SDL2_image AND TARGET SDL2_mixer::SDL2_mixer AND TARGET SDL2_ttf::SDL2_ttf)
    if(TARGET SDL2::SDL2main)
        list(APPEND PACMAN_SDL_LIBS SDL2::SDL2main)
    endif()
    list(APPEND PACMAN_SDL_LIBS SDL2::SDL2 SDL2_image::SDL2_image SDL2_mixer::SDL2_mixer SDL2_ttf::SDL2_ttf)
else()
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(PACMAN_SDL IMPORTED_TARGET sdl2 SDL2_image SDL2_mixer SDL2_ttf)
    endif()
    if(TARGET PkgConfig::PACMAN_SDL)
        list(APPEND PACMAN_SDL_LIBS PkgConfig::PACMAN_SDL)
    endif()
endif()

if(NOT PACMAN_SDL_LIBS)
    message(WARNING "SDL2, SDL2_image, SDL2_mixer and SDL2_ttf not found: only the unit tests will be built")
    return()
endif()

set(PACMAN_GAME_SOURCES
    src/app.c
    src/assets.c
    src/audio.c
    src/button.c
    src/game.c
    src/ghost.c
    src/maze_draw.c
    src/menu.c
    src/pac.c
    src/platform.c
    src/screens.c
)

add_executable(Projectp src/main.c ${PACMAN_GAME_SOURCES})
target_link_libraries(Projectp PRIVATE pacman_core ${PACMAN_SDL_LIBS})
pacman_set_options(Projectp)
if(WIN32)
    target_sources(Projectp PRIVATE Projectp_private.rc)
    set_target_properties(Projectp PROPERTIES WIN32_EXECUTABLE ON)
endif()

if(PACMAN_BUILD_SMOKE_TEST)
    # Run it from a copy of the game folder: it writes to data/
    add_executable(pacman_smoke tests/smoke.c tests/smoke_main.c ${PACMAN_GAME_SOURCES})
    target_link_libraries(pacman_smoke PRIVATE pacman_core ${PACMAN_SDL_LIBS})
    pacman_set_options(pacman_smoke)
endif()
