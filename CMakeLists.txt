cmake_minimum_required(VERSION 3.20)

if(NOT DEFINED CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug" CACHE STRING "Choose the type of build, options are: Debug Release RelWithDebInfo" FORCE)
endif()

project(dethrace C)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake/")

if(MSVC)
    set(CMAKE_INSTALL_BINDIR "." CACHE PATH "User executables")
    set(CMAKE_INSTALL_DOCDIR "." CACHE PATH "Documentation root")
endif()

include(GNUInstallDirs)
include(CheckCCompilerFlag)

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")
    file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" DETHRACE_VERSION)
    string(STRIP "${DETHRACE_VERSION}" DETHRACE_VERSION)
else()
    include(GetGitRevisionDescription)
    git_describe(DETHRACE_VERSION)

    if(NOT DETHRACE_VERSION)
        set(DETHRACE_VERSION "unknown")
    endif()
endif()

message(STATUS "dethrace version ${DETHRACE_VERSION}")

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")

set(DETHRACE_IDE_ARGUMENTS "" CACHE STRING "DethRace arguments (only used by MSVC when debugging")
set(DETHRACE_IDE_ROOT_DIR "" CACHE PATH "DethRace rootdir (only used by MSVC when debugging)")
option(DETHRACE_INSTALL "Add install target" OFF)
option(BUILD_TESTS "Build Dethrace tests" OFF)
option(DETHRACE_WERROR "Treat warnings as errors")
option(DETHRACE_FIX_BUGS "Fix Dethrace bugs" ON)
option(DETHRACE_3DFX_PATCH "Include changes from VOODOO2C.EXE" ON)
option(DETHRACE_SOUND_ENABLED "Include audio support" ON)
option(DETHRACE_NET_ENABLED "Include net support" ON)

option(MSVC_42_FOR_RECCMP "Build with MSVC 4.2 to match assembly" OFF)

if(MSVC_42_FOR_RECCMP)
    set(DETHRACE_FIX_BUGS OFF)
    set(DETHRACE_3DFX_PATCH OFF)
    set(DETHRACE_SOUND_ENABLED OFF)
    set(DETHRACE_NET_ENABLED OFF)
    set(BRENDER_BUILD_DRIVERS OFF)

    # Allow us to explicitly set "/MLd"
    set(CMAKE_MSVC_RUNTIME_LIBRARY "" CACHE STRING "" FORCE)

    set(CMAKE_C_FLAGS_DEBUG "/Od /Oi /Zi /MLd")

    include("reccmp")
endif()

function(add_compile_flag_if_supported TARGET FLAG)
    cmake_parse_arguments(ARGS "" "" "LANGUAGES" ${ARGN})

    if(NOT ARGS_LANGUAGES)
        set(ARGS_LANGUAGES C CXX)
    endif()

    string(MAKE_C_IDENTIFIER "${FLAG}" FLAG_TO_IDENTIFIER)
    set(HAVE_FLAG_VARIABLE_NAME "HAVE_${FLAG_TO_IDENTIFIER}")
    check_c_compiler_flag("${FLAG}" "${HAVE_FLAG_VARIABLE_NAME}")

    if(${HAVE_FLAG_VARIABLE_NAME})
        string(REPLACE ";" "," ARGS_LANGUAGES "${ARGS_LANGUAGES}")
        target_compile_options("${TARGET}" PRIVATE "$<$<COMPILE_LANGUAGE:${ARGS_LANGUAGES}>:${FLAG}>")
    endif()
endfunction()

function(add_compile_flags_if_supported TARGET)
    foreach(FLAG ${ARGN})
        add_compile_flag_if_supported("${TARGET}" "${FLAG}")
    endforeach()
endfunction()

if(CMAKE_C_BYTE_ORDER STREQUAL "BIG_ENDIAN")
    set(WORDS_BIGENDIAN TRUE)
    add_definitions(-DBR_ENDIAN_BIG=1 -DBR_ENDIAN_LITTLE=0)
elseif(CMAKE_C_BYTE_ORDER STREQUAL "LITTLE_ENDIAN")
    set(WORDS_BIGENDIAN FALSE)
    add_definitions(-DBR_ENDIAN_BIG=0 -DBR_ENDIAN_LITTLE=1)
else()
    set(WORDS_BIGENDIAN FALSE)
    message(WARNING "Endianness could not be determined.")
endif()

if(NOT MSVC_42_FOR_RECCMP)
    find_package(SDL3 3.2 CONFIG REQUIRED)
endif()

add_subdirectory(lib/BRender-v1.3.2)
add_subdirectory(lib/libsmacker)
add_subdirectory(lib/inih)

if(DETHRACE_SOUND_ENABLED)
    add_subdirectory(lib/miniaudio)
    add_subdirectory(lib/stb)
endif()

add_library(compile_with_werror INTERFACE)
add_subdirectory(src/harness)
add_subdirectory(src/S3)
add_subdirectory(src/smackw32)
add_subdirectory(src/DETHRACE)

if(DETHRACE_WERROR)
    if(MSVC)
        target_compile_options(compile_with_werror INTERFACE /WX)
    else()
        target_compile_options(compile_with_werror INTERFACE -Werror)
    endif()
endif()

if(DETHRACE_INSTALL)
    include(InstallConfig)
endif()

if(BUILD_TESTS AND NOT MSVC_42_FOR_RECCMP)
    enable_testing()
    add_test(NAME dethrace_circuit COMMAND dethrace --circuit --test)
    add_test(NAME dethrace_derby COMMAND dethrace --circuit --test --map derby --ai 5)
    add_test(NAME dethrace_eight COMMAND dethrace --circuit --test --map eight --ai 7 --fps 120)
    add_test(NAME dethrace_traffic COMMAND dethrace --circuit --test --map oval --ai 3 --fps 30)
    add_executable(dethrace_physics_test tests/physics.c)
    target_include_directories(dethrace_physics_test PRIVATE src/DETHRACE/common)
    target_link_libraries(dethrace_physics_test PRIVATE compile_with_werror)
    add_test(NAME dethrace_physics COMMAND dethrace_physics_test)

    add_executable(dethrace_mipmap_test tests/mipmap.c src/DETHRACE/common/mipmap.c src/DETHRACE/common/bilinear.c)
    target_include_directories(dethrace_mipmap_test PRIVATE src/DETHRACE/common lib/BRender-v1.3.2/drivers)
    target_link_libraries(dethrace_mipmap_test PRIVATE BRender::Full BRender::DDI compile_with_werror)
    add_test(NAME dethrace_mipmap COMMAND dethrace_mipmap_test)

    add_executable(dethrace_lighting_test tests/lighting.c src/DETHRACE/common/lighting.c)
    target_include_directories(dethrace_lighting_test PRIVATE src/DETHRACE/common)
    target_link_libraries(dethrace_lighting_test PRIVATE BRender::Full BRender::DDI compile_with_werror)
    add_test(NAME dethrace_lighting COMMAND dethrace_lighting_test)

    add_executable(dethrace_shadow_test tests/shadow.c src/DETHRACE/common/shadow.c)
    target_include_directories(dethrace_shadow_test PRIVATE src/DETHRACE/common)
    target_link_libraries(dethrace_shadow_test PRIVATE BRender::Full BRender::DDI compile_with_werror)
    add_test(NAME dethrace_shadow COMMAND dethrace_shadow_test)

    add_executable(dethrace_display_test tests/display.c)
    target_link_libraries(dethrace_display_test PRIVATE harness)
    if(UNIX)
        target_link_libraries(dethrace_display_test PRIVATE m)
    endif()
    add_test(NAME dethrace_display COMMAND dethrace_display_test)

    add_executable(dethrace_hud_test tests/hud.c)
    target_link_libraries(dethrace_hud_test PRIVATE harness)
    add_test(NAME dethrace_hud COMMAND dethrace_hud_test)

    add_executable(dethrace_gamepad_test tests/gamepad.c)
    target_link_libraries(dethrace_gamepad_test PRIVATE harness)
    add_test(NAME dethrace_gamepad COMMAND dethrace_gamepad_test)

    add_executable(dethrace_sdl3_test tests/sdl3.c)
    target_link_libraries(dethrace_sdl3_test PRIVATE harness BRender::DDI SDL3::SDL3)
    if(WIN32)
        # The game build copies the SDL runtime beside both executables.
        add_dependencies(dethrace_sdl3_test dethrace)
    endif()
    add_test(NAME dethrace_sdl3 COMMAND dethrace_sdl3_test)
    set_tests_properties(dethrace_sdl3 PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
endif()
