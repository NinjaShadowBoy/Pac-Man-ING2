cmake_minimum_required(VERSION 3.16)

project(PacManING2 VERSION 1.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    set(PACMAN_GNU_LIKE ON)
else()
    set(PACMAN_GNU_LIKE OFF)
endif()

option(PACMAN_ENABLE_WARNINGS "Enable extra compiler warnings" ON)
option(PACMAN_ENABLE_SANITIZERS "Build with AddressSanitizer and UndefinedBehaviorSanitizer (GCC/Clang)" OFF)
option(PACMAN_BUILD_TESTS "Build the unit tests (no SDL needed)" ON)
option(PACMAN_BUILD_SMOKE_TEST "Build the scripted smoke test that drives the real game" OFF)
option(PACMAN_EMBED_ASSETS "Build the images, fonts and sounds into the executable (GCC/Clang)" ${PACMAN_GNU_LIKE})
option(PACMAN_STATIC_SDL "Windows/MinGW: link SDL statically from the SDL2 MinGW release files, so no DLL is needed" OFF)
set(PACMAN_SDL2_DIR "${CMAKE_CURRENT_SOURCE_DIR}/SDL2/x86_64-w64-mingw32" CACHE PATH
    "SDL2 MinGW release files (include/ and lib/ with libSDL2*.a) used by PACMAN_STATIC_SDL")

if(PACMAN_EMBED_ASSETS AND NOT PACMAN_GNU_LIKE)
    message(FATAL_ERROR "PACMAN_EMBED_ASSETS needs GCC or Clang (it uses the .incbin assembler directive)")
endif()

include(cmake/EmbedAssets.cmake)
pacman_game_files(PACMAN_GAME_FILES)

# Logic that does not depend on SDL, shared by the game and the unit tests
add_library(pacman_core STATIC
    src/maze.c
    src/save.c
    src/siphash.c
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
    if(PACMAN_ENABLE_SANITIZERS AND PACMAN_GNU_LIKE)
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

set(PACMAN_SDL_LIBS "")
if(PACMAN_STATIC_SDL)
    # The official SDL2 MinGW release archives (libSDL2*.a) contain their
    # dependencies: stb_image, minimp3, FreeType and HarfBuzz
    if(NOT (WIN32 AND MINGW))
        message(FATAL_ERROR "PACMAN_STATIC_SDL works with MinGW on Windows only")
    endif()
    if(NOT EXISTS "${PACMAN_SDL2_DIR}/lib/libSDL2_ttf.a")
        message(FATAL_ERROR "No SDL2 static libraries in ${PACMAN_SDL2_DIR}/lib")
    endif()
    add_library(pacman_static_sdl INTERFACE)
    target_include_directories(pacman_static_sdl INTERFACE "${PACMAN_SDL2_DIR}/include/SDL2" "${PACMAN_SDL2_DIR}/include")
    target_link_directories(pacman_static_sdl INTERFACE "${PACMAN_SDL2_DIR}/lib")
    target_link_options(pacman_static_sdl INTERFACE -static)
    target_link_libraries(pacman_static_sdl INTERFACE
        mingw32 SDL2main SDL2_ttf SDL2_image SDL2_mixer SDL2
        stdc++ usp10 rpcrt4 m dinput8 dxguid dxerr8 user32 gdi32 winmm imm32 ole32 oleaut32 shell32 setupapi version uuid)

    # libSDL2_ttf.a calls _setjmp, which some MinGW runtimes only export as setjmp
    include(CheckCSourceCompiles)
    set(CMAKE_REQUIRED_LINK_OPTIONS -static)
    check_c_source_compiles("int _setjmp(void *); int main(void) { static char buf[512]; return _setjmp(buf); }"
                            PACMAN_HAVE__SETJMP)
    unset(CMAKE_REQUIRED_LINK_OPTIONS)
    if(NOT PACMAN_HAVE__SETJMP)
        target_link_options(pacman_static_sdl INTERFACE "-Wl,--defsym,_setjmp=setjmp")
    endif()
    list(APPEND PACMAN_SDL_LIBS pacman_static_sdl)
else()
    # SDL2 and its add-on libraries. Prefer their CMake packages, fall back to
    # pkg-config for distributions that do not ship them.
    find_package(SDL2 CONFIG QUIET)
    find_package(SDL2_image CONFIG QUIET)
    find_package(SDL2_mixer CONFIG QUIET)
    find_package(SDL2_ttf CONFIG QUIET)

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
endif()

if(NOT PACMAN_SDL_LIBS)
    message(WARNING "SDL2, SDL2_image, SDL2_mixer and SDL2_ttf not found: only the unit tests will be built")
    return()
endif()

# The game files, built in or read from the game folder (src/resources.c)
add_library(pacman_resources STATIC src/resources.c)
target_link_libraries(pacman_resources PUBLIC pacman_core ${PACMAN_SDL_LIBS})
pacman_set_options(pacman_resources)
if(PACMAN_EMBED_ASSETS)
    set(PACMAN_EMBEDDED_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/embedded_assets.c")
    pacman_generate_embedded_assets("${PACMAN_GAME_FILES}" "${PACMAN_EMBEDDED_SOURCE}")
    target_sources(pacman_resources PRIVATE "${PACMAN_EMBEDDED_SOURCE}")
    target_compile_definitions(pacman_resources PRIVATE PACMAN_EMBED_ASSETS)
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
target_link_libraries(Projectp PRIVATE pacman_resources pacman_core ${PACMAN_SDL_LIBS})
pacman_set_options(Projectp)
if(WIN32)
    target_sources(Projectp PRIVATE Projectp_private.rc)
    set_target_properties(Projectp PROPERTIES WIN32_EXECUTABLE ON)
endif()
if(PACMAN_GNU_LIKE AND NOT APPLE)
    # Strip the symbols of release builds: much smaller with static SDL
    target_link_options(Projectp PRIVATE $<$<CONFIG:Release,MinSizeRel>:-s>)
endif()

if(PACMAN_BUILD_SMOKE_TEST)
    # Saves into its own folder, see tests/smoke.c
    add_executable(pacman_smoke tests/smoke.c tests/smoke_main.c ${PACMAN_GAME_SOURCES})
    target_link_libraries(pacman_smoke PRIVATE pacman_resources pacman_core ${PACMAN_SDL_LIBS})
    pacman_set_options(pacman_smoke)
endif()

# Packages: "cpack" in the build folder. On Windows they are meant for a
# PACMAN_STATIC_SDL and PACMAN_EMBED_ASSETS build: the game is one .exe.
install(TARGETS Projectp RUNTIME DESTINATION .)
if(NOT PACMAN_EMBED_ASSETS)
    foreach(file IN LISTS PACMAN_GAME_FILES)
        get_filename_component(dir "${file}" DIRECTORY)
        install(FILES "${file}" DESTINATION "${dir}")
    endforeach()
endif()
if(WIN32 AND NOT PACMAN_STATIC_SDL)
    message(STATUS "Packages will not contain the SDL DLLs: use -DPACMAN_STATIC_SDL=ON to package the game")
endif()

set(CPACK_PACKAGE_NAME "PacMan")
set(CPACK_PACKAGE_VENDOR "ING2")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Pac Man with randomly generated mazes")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "Pac Man")
set(CPACK_PACKAGE_EXECUTABLES "Projectp;Pac Man")
set(CPACK_CREATE_DESKTOP_LINKS "Projectp")
set(CPACK_GENERATOR ZIP)
if(WIN32)
    # Inno Setup installer: per user, no administrator rights needed
    set(program_files_x86 "ProgramFiles(x86)")
    find_program(PACMAN_ISCC ISCC PATHS
        "$ENV{LOCALAPPDATA}/Programs/Inno Setup 6" "$ENV{ProgramFiles}/Inno Setup 6" "$ENV{${program_files_x86}}/Inno Setup 6")
    if(PACMAN_ISCC AND CMAKE_VERSION VERSION_GREATER_EQUAL 3.27)
        list(APPEND CPACK_GENERATOR INNOSETUP)
        set(CPACK_INNOSETUP_EXECUTABLE "${PACMAN_ISCC}")
        set(CPACK_INNOSETUP_ICON_FILE "${CMAKE_CURRENT_SOURCE_DIR}/Projectp.ico")
        set(CPACK_INNOSETUP_IGNORE_LICENSE_PAGE ON)
        set(CPACK_INNOSETUP_CREATE_UNINSTALL_LINK ON)
        set(CPACK_INNOSETUP_RUN_EXECUTABLES "Projectp")
        # Never change the AppId: new versions use it to replace the old one
        set(CPACK_INNOSETUP_SETUP_AppId "{{A50EB8FD-CE97-47DC-B6E3-DD07807ED02C}")
        set(CPACK_INNOSETUP_SETUP_AppName "Pac Man")
        set(CPACK_INNOSETUP_SETUP_UninstallDisplayName "Pac Man")
        set(CPACK_INNOSETUP_SETUP_DefaultGroupName "Pac Man")
        set(CPACK_INNOSETUP_SETUP_PrivilegesRequired "lowest")
        set(CPACK_INNOSETUP_SETUP_PrivilegesRequiredOverridesAllowed "dialog")
        set(CPACK_INNOSETUP_SETUP_UninstallDisplayIcon "{app}\\Projectp.exe")
    else()
        message(STATUS "No Inno Setup 6 (ISCC) or CMake older than 3.27: no installer, only the zip")
    endif()
else()
    set(CPACK_GENERATOR TGZ)
endif()
include(CPack)
