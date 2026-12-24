configure_file(version.h.in version.h @ONLY)

add_library(harness STATIC)

target_include_directories(harness
    PRIVATE
    .
    ${CMAKE_SOURCE_DIR}
    "${CMAKE_CURRENT_BINARY_DIR}"
    PUBLIC
    include
)

if(DETHRACE_FIX_BUGS)
    target_compile_definitions(harness PRIVATE DETHRACE_FIX_BUGS)
endif()

if(MSVC_42_FOR_RECCMP)
  target_link_libraries(harness PRIVATE brender inih compile_with_werror)
else()
  target_link_libraries(harness PRIVATE brender miniaudio stb inih compile_with_werror)
endif()

if(NOT MSVC)
    target_compile_options(harness PRIVATE
        -Wall
        -Wextra
        -Wno-unused-parameter
    )
    add_compile_flag_if_supported(harness -Wstrict-prototypes LANGUAGES C)
else()
    target_compile_definitions(harness PRIVATE -D_CRT_SECURE_NO_WARNINGS)
endif()

if(IS_BIGENDIAN)
    target_compile_definitions(harness PRIVATE BR_ENDIAN_BIG=1)
else()
    target_compile_definitions(harness PRIVATE BR_ENDIAN_LITTLE=1)
endif()

target_sources(harness PRIVATE
    include/harness/compiler.h
    include/harness/hooks.h
    include/harness/trace.h
    include/harness/config.h
    include/harness/os.h
    include/harness/audio.h

    ascii_tables.h
    harness_trace.c
    harness.c
    display.c
    include/harness/display.h
    hud.c
    include/harness/hud.h
    chase.c
    include/harness/chase.h
    gamepad.c
    include/harness/gamepad.h
    harness.h

    "${CMAKE_CURRENT_BINARY_DIR}/version.h"
)

if(DETHRACE_SOUND_ENABLED)
    target_sources(harness PRIVATE audio/miniaudio.c)
    target_link_libraries(harness PRIVATE miniaudio stb)
else()
    target_sources(harness PRIVATE audio/null.c)
endif()

if(MSVC_42_FOR_RECCMP)
    # we don't currently care about running it, just get it compiled!
    target_sources(harness PRIVATE os/null.c)
elseif(WIN32)
    target_sources(harness PRIVATE os/windows.c)
    target_link_libraries(harness PRIVATE dbghelp ws2_32 iphlpapi)
elseif(APPLE)
    target_sources(harness PRIVATE os/macos.c)
elseif(UNIX)
    target_sources(harness PRIVATE os/linux.c)
else()
    message(FATAL_ERROR "Unsupported or unknown platform: ${CMAKE_SYSTEM_NAME}")
endif()

if(NOT MSVC_42_FOR_RECCMP)
    target_sources(harness PRIVATE
        platforms/sdl3.c
        platforms/sdl3_gamepad.c
        platforms/sdl3_gamepad.h
        platforms/sdl3_scancode_map.h
        platforms/sdl3_hud.c
        platforms/sdl3_hud.h
    )
    target_compile_definitions(harness PRIVATE DETHRACE_PLATFORM_SDL3)
    target_link_libraries(harness PRIVATE SDL3::SDL3)
endif()
