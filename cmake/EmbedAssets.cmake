# The game files (images, fonts, sounds) and building them into the executable.

# Append to out_var the quoted "dir/..." paths found in a source file
function(pacman_files_named_in source dir out_var)
    set(files ${${out_var}})
    file(STRINGS "${PROJECT_SOURCE_DIR}/${source}" lines REGEX "\"${dir}/[^\"]+\"")
    foreach(line IN LISTS lines)
        string(REGEX MATCHALL "\"${dir}/[^\"]+\"" matches "${line}")
        foreach(match IN LISTS matches)
            string(REPLACE "\"" "" match "${match}")
            list(APPEND files "${match}")
        endforeach()
    endforeach()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/${source}")
    set(${out_var} ${files} PARENT_SCOPE)
endfunction()

# The game files the code uses, relative to the source folder. Sounds and fonts
# come from the tables in src/audio.c and src/config.h, so unused files in
# sounds/ and fonts/ are left out. src/assets.c builds image names from
# patterns, so every PNG is taken.
function(pacman_game_files out_var)
    file(GLOB files RELATIVE "${PROJECT_SOURCE_DIR}" CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/images/*.png")
    pacman_files_named_in(src/config.h fonts files)
    pacman_files_named_in(src/audio.c sounds files)
    list(REMOVE_DUPLICATES files)
    foreach(file IN LISTS files)
        if(NOT EXISTS "${PROJECT_SOURCE_DIR}/${file}")
            message(FATAL_ERROR "The code uses ${file}, which does not exist")
        endif()
    endforeach()
    set(${out_var} ${files} PARENT_SCOPE)
endfunction()

# Generate a C file that builds the files into the executable with the
# assembler's .incbin directive, and the table read by src/resources.c.
# Works with GCC and Clang (GNU assembler syntax), on Windows and Linux.
function(pacman_generate_embedded_assets files out_file)
    set(PACMAN_ASSET_ASM "")
    set(PACMAN_ASSET_DECLS "")
    set(PACMAN_ASSET_TABLE "")
    set(absolute_files "")
    set(index 0)
    foreach(file IN LISTS files)
        set(path "${PROJECT_SOURCE_DIR}/${file}")
        list(APPEND absolute_files "${path}")
        string(APPEND PACMAN_ASSET_ASM
            "        ALIGN LABEL(pacman_asset_${index}) INCBIN(\"${path}\") LABEL(pacman_asset_${index}_end)\n")
        string(APPEND PACMAN_ASSET_DECLS
            "extern const unsigned char pacman_asset_${index}[], pacman_asset_${index}_end[];\n")
        string(APPEND PACMAN_ASSET_TABLE
            "    {\"${file}\", pacman_asset_${index}, pacman_asset_${index}_end},\n")
        math(EXPR index "${index} + 1")
    endforeach()

    # configure_file only rewrites the output when it changes
    configure_file("${PROJECT_SOURCE_DIR}/cmake/embedded_assets.c.in" "${out_file}" @ONLY)
    # Rebuild when a file changes
    set_source_files_properties("${out_file}" PROPERTIES OBJECT_DEPENDS "${absolute_files}")
endfunction()
