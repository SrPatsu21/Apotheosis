# ============================================================
# Mods
# ============================================================
# Mods are native C++ code built together with the game and loaded at runtime
# as shared libraries (.so on Linux, .dll on Windows).
#
# Source layout (outside src/common, src/client and src/server on purpose, so
# the engine source globs never compile mod code into the game):
#
#   src/common_mods/<name>_mod/   code compiled into BOTH outputs
#   src/client_mods/<name>_mod/   client-only code
#   src/server_mods/<name>_mod/   server-only code
#
# Each mod declares itself with one mod.cmake file, placed in any ONE of the
# three folders above:
#
#   add_game_mod(example_mod VERSION m1 DEPENDS other_mod:m2)
#
# Output (next to the game executable, so no copy step is needed):
#
#   <build>/mods/<name>_mod/<game version>_<mod version>/
#       mod.json                  generated, never written by hand
#       <name>_mod_client.so|dll  only if the mod has client or common code
#       <name>_mod_server.so|dll  only if the mod has server or common code
#
# There is never a "common" binary: common code is compiled into each side.
#
# This file must be included AFTER the game targets are defined, because the
# mod SDK targets reuse game_common and the Vulkan/GLFW setup of the client.

include_guard(GLOBAL)

option(BUILD_MODS "Build the mods found under src/{common,client,server}_mods" ON)

if(NOT BUILD_MODS)
    message(STATUS "Mods: disabled (BUILD_MODS=OFF)")
    return()
endif()

# Aggregate target: "make Mods" rebuilds only the mods. Mod libraries are also
# part of the default "all" target, so a normal build produces game + mods.
add_custom_target(Mods)

# ------------------------------------------------------------
# Mod SDK targets
# ------------------------------------------------------------
# Everything a mod needs to compile against the game. Flags that affect the
# ABI (C++ standard, -static-libstdc++, NDEBUG, ...) are inherited from the
# main project, because mods are built in the same CMake project.
#
# The BVH width and split policy also change the layout and behavior of the
# acceleration structures, so each side gets the same values as its game
# executable (the CLIENT_* values for the client, the SERVER_* ones for the
# server).

# Common side: no Vulkan, no windowing. Common mod code must compile with this
# alone, because the server build has nothing else.
add_library(game_mod_sdk_common INTERFACE)
target_link_libraries(game_mod_sdk_common INTERFACE game_common)
target_include_directories(game_mod_sdk_common INTERFACE
    ${CMAKE_SOURCE_DIR}/src
)

if(BUILD_SERVER)
    add_library(game_mod_sdk_server INTERFACE)
    target_link_libraries(game_mod_sdk_server INTERFACE game_mod_sdk_common)
    target_include_directories(game_mod_sdk_server INTERFACE
        ${CMAKE_SOURCE_DIR}/src/server
    )
    target_compile_definitions(game_mod_sdk_server INTERFACE
        GAME_MOD_SERVER=1
        BLAS_BVH_WIDTH=${SERVER_BLAS_BVH_WIDTH}
        TLAS_BVH_WIDTH=${SERVER_TLAS_BVH_WIDTH}
        BLAS_BVH_SPLIT=BVH_SPLIT_${SERVER_BLAS_BVH_SPLIT}
        TLAS_BVH_SPLIT=BVH_SPLIT_${SERVER_TLAS_BVH_SPLIT}
    )
endif()

if(BUILD_CLIENT)
    add_library(game_mod_sdk_client INTERFACE)
    target_link_libraries(game_mod_sdk_client INTERFACE game_mod_sdk_common)
    target_include_directories(game_mod_sdk_client INTERFACE
        ${CMAKE_SOURCE_DIR}/src/client
    )
    target_compile_definitions(game_mod_sdk_client INTERFACE
        GAME_MOD_CLIENT=1
        VK_PROTOTYPES
        BLAS_BVH_WIDTH=${CLIENT_BLAS_BVH_WIDTH}
        TLAS_BVH_WIDTH=${CLIENT_TLAS_BVH_WIDTH}
        BLAS_BVH_SPLIT=BVH_SPLIT_${CLIENT_BLAS_BVH_SPLIT}
        TLAS_BVH_SPLIT=BVH_SPLIT_${CLIENT_TLAS_BVH_SPLIT}
    )

    # Same Vulkan setup as the client executable. If a client header needs more
    # (KTX, ImGui, ...), extend this target instead of the individual mods.
    if(WIN32)
        target_compile_definitions(game_mod_sdk_client INTERFACE VK_USE_PLATFORM_WIN32_KHR)
        target_include_directories(game_mod_sdk_client INTERFACE
            ${CMAKE_SOURCE_DIR}/lib/Vulkan-Headers/include
        )
        target_link_libraries(game_mod_sdk_client INTERFACE vulkan)
    elseif(UNIX)
        target_compile_definitions(game_mod_sdk_client INTERFACE VK_USE_PLATFORM_XCB_KHR)
        target_link_libraries(game_mod_sdk_client INTERFACE Vulkan::Vulkan)
    endif()
endif()

# ------------------------------------------------------------
# Internal: one loadable library for one side of one mod
# ------------------------------------------------------------
# _game_mod_add_side(<mod name> <client|server> <output dir> <version> <sources...>)
function(_game_mod_add_side MOD_NAME SIDE OUT_DIR MOD_FULL_VERSION)
    set(_target ${MOD_NAME}_${SIDE})

    # MODULE = built to be loaded with dlopen/LoadLibrary, never linked against.
    add_library(${_target} MODULE ${ARGN})

    target_link_libraries(${_target} PRIVATE game_mod_sdk_${SIDE})

    # The mod's own folders are include roots, so a mod can include its own
    # headers by short path (its common headers are visible from both sides).
    target_include_directories(${_target} PRIVATE
        ${CMAKE_SOURCE_DIR}/src/common_mods/${MOD_NAME}
        ${CMAKE_SOURCE_DIR}/src/${SIDE}_mods/${MOD_NAME}
    )

    # Build info baked into the binary, so the loader can check it against
    # mod.json (name, version, game version and build type must all match).
    target_compile_definitions(${_target} PRIVATE
        "GAME_MOD_NAME=\"${MOD_NAME}\""
        "GAME_MOD_VERSION=\"${MOD_FULL_VERSION}\""
        "GAME_MOD_GAME_VERSION=\"${PROJECT_VERSION}\""
        "GAME_MOD_BUILD_TYPE=\"$<CONFIG>\""
    )

    set_target_properties(${_target} PROPERTIES
        PREFIX ""                      # <name>_mod_client.so, no "lib" prefix
        OUTPUT_NAME ${_target}
        LIBRARY_OUTPUT_DIRECTORY "${OUT_DIR}"
        RUNTIME_OUTPUT_DIRECTORY "${OUT_DIR}"
        POSITION_INDEPENDENT_CODE ON
    )

    if(UNIX)
        # build/mods/<name>/<version>/x.so -> build/lib (shared libs of the game)
        set_target_properties(${_target} PROPERTIES
            BUILD_WITH_INSTALL_RPATH TRUE
            INSTALL_RPATH "$ORIGIN/../../../lib"
        )
    endif()

    add_dependencies(Mods ${_target})
endfunction()

# ------------------------------------------------------------
# Public: declare a mod
# ------------------------------------------------------------
# add_game_mod(<name>_mod VERSION <mod version> [DEPENDS <name>_mod[:<mod version>] ...])
#
#   VERSION  the mod's own version, for example m1. The full version is
#            "<game version>_<mod version>" (for example 1.0.0_m1): a mod is
#            only valid for the exact game version it was built with.
#   DEPENDS  other mods that must be loaded first. A version is optional.
function(add_game_mod MOD_NAME)
    cmake_parse_arguments(MOD "" "VERSION" "DEPENDS" ${ARGN})

    # Same naming rule as assets: lowercase ASCII snake_case, plus the suffix.
    if(NOT MOD_NAME MATCHES "^[a-z][a-z0-9_]*_mod$")
        message(FATAL_ERROR
            "Mod '${MOD_NAME}': the name must be lowercase snake_case and end in _mod")
    endif()
    if(NOT MOD_VERSION OR NOT MOD_VERSION MATCHES "^[A-Za-z0-9.]+$")
        message(FATAL_ERROR
            "Mod '${MOD_NAME}': VERSION is required (for example m1) and cannot contain '_'")
    endif()

    get_property(_known_mods GLOBAL PROPERTY GAME_MODS)
    if(MOD_NAME IN_LIST _known_mods)
        message(FATAL_ERROR
            "Mod '${MOD_NAME}' is declared twice: keep exactly one mod.cmake per mod")
    endif()
    set_property(GLOBAL APPEND PROPERTY GAME_MODS ${MOD_NAME})

    set(_full_version "${PROJECT_VERSION}_${MOD_VERSION}")
    set(_out_dir "${CMAKE_BINARY_DIR}/mods/${MOD_NAME}/${_full_version}")

    # Sources of each folder. Common sources are compiled once per side (not
    # shared as objects), so common code can still see GAME_MOD_CLIENT or
    # GAME_MOD_SERVER, and the server build catches any Vulkan use in it.
    file(GLOB_RECURSE _common_src CONFIGURE_DEPENDS
        "${CMAKE_SOURCE_DIR}/src/common_mods/${MOD_NAME}/*.cpp")
    file(GLOB_RECURSE _client_src CONFIGURE_DEPENDS
        "${CMAKE_SOURCE_DIR}/src/client_mods/${MOD_NAME}/*.cpp")
    file(GLOB_RECURSE _server_src CONFIGURE_DEPENDS
        "${CMAKE_SOURCE_DIR}/src/server_mods/${MOD_NAME}/*.cpp")

    if(NOT _common_src AND NOT _client_src AND NOT _server_src)
        message(FATAL_ERROR "Mod '${MOD_NAME}' has no .cpp files in any *_mods folder")
    endif()

    set(_client_all ${_client_src} ${_common_src})
    set(_server_all ${_server_src} ${_common_src})

    set(_has_client FALSE)
    set(_has_server FALSE)

    if(BUILD_CLIENT AND _client_all)
        _game_mod_add_side(${MOD_NAME} client "${_out_dir}" "${_full_version}" ${_client_all})
        set(_has_client TRUE)
    endif()
    if(BUILD_SERVER AND _server_all)
        _game_mod_add_side(${MOD_NAME} server "${_out_dir}" "${_full_version}" ${_server_all})
        set(_has_server TRUE)
    endif()

    if(NOT _has_client AND NOT _has_server)
        message(STATUS "Mod ${MOD_NAME}: nothing to build with the current BUILD_CLIENT/BUILD_SERVER")
        return()
    endif()

    # ---- mod.json -------------------------------------------------------
    # Generated, so it cannot drift from the binaries. File names are written
    # WITHOUT extension: the loader adds .so or .dll for the current platform,
    # which keeps the same manifest valid on both systems.
    set(_dep_entries "")
    foreach(_dep IN LISTS MOD_DEPENDS)
        string(REPLACE ":" ";" _parts "${_dep}")
        list(GET _parts 0 _dep_name)
        if(NOT _dep_name MATCHES "^[a-z][a-z0-9_]*_mod$")
            message(FATAL_ERROR "Mod '${MOD_NAME}': invalid dependency '${_dep}'")
        endif()
        list(LENGTH _parts _parts_count)
        if(_parts_count GREATER 1)
            list(GET _parts 1 _dep_version)
            set(_entry "{ \"name\": \"${_dep_name}\", \"version\": \"${PROJECT_VERSION}_${_dep_version}\" }")
        else()
            set(_entry "{ \"name\": \"${_dep_name}\" }")
        endif()
        if(_dep_entries)
            string(APPEND _dep_entries ",\n    ${_entry}")
        else()
            set(_dep_entries "${_entry}")
        endif()
    endforeach()

    set(_json "{\n")
    string(APPEND _json "  \"name\": \"${MOD_NAME}\",\n")
    string(APPEND _json "  \"version\": \"${_full_version}\",\n")
    string(APPEND _json "  \"game_version\": \"${PROJECT_VERSION}\",\n")
    string(APPEND _json "  \"build_type\": \"$<CONFIG>\",\n")
    if(_dep_entries)
        string(APPEND _json "  \"dependencies\": [\n    ${_dep_entries}\n  ]")
    else()
        string(APPEND _json "  \"dependencies\": []")
    endif()
    if(_has_client)
        string(APPEND _json ",\n  \"client\": \"${MOD_NAME}_client\"")
    endif()
    if(_has_server)
        string(APPEND _json ",\n  \"server\": \"${MOD_NAME}_server\"")
    endif()
    string(APPEND _json "\n}\n")

    file(GENERATE OUTPUT "${_out_dir}/mod.json" CONTENT "${_json}")
endfunction()

# ------------------------------------------------------------
# Discovery
# ------------------------------------------------------------
file(GLOB _mod_definitions CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/src/common_mods/*/mod.cmake"
    "${CMAKE_SOURCE_DIR}/src/client_mods/*/mod.cmake"
    "${CMAKE_SOURCE_DIR}/src/server_mods/*/mod.cmake"
)

foreach(_definition IN LISTS _mod_definitions)
    include("${_definition}")
endforeach()

# A mod folder that no mod.cmake declares is almost always a mistake.
file(GLOB _mod_folders LIST_DIRECTORIES TRUE
    "${CMAKE_SOURCE_DIR}/src/common_mods/*"
    "${CMAKE_SOURCE_DIR}/src/client_mods/*"
    "${CMAKE_SOURCE_DIR}/src/server_mods/*"
)
get_property(_declared_mods GLOBAL PROPERTY GAME_MODS)
foreach(_folder IN LISTS _mod_folders)
    if(IS_DIRECTORY "${_folder}")
        get_filename_component(_folder_name "${_folder}" NAME)
        if(NOT _folder_name IN_LIST _declared_mods)
            message(WARNING
                "Mod folder '${_folder}' is not declared: add a mod.cmake with add_game_mod(...)")
        endif()
    endif()
endforeach()

list(LENGTH _declared_mods _declared_count)
message(STATUS "Mods: ${_declared_count} declared")