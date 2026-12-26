option(DETHRACE_REPLAY_DEBUG "Debug replay" OFF)

# Create our main game binary.
if(MSVC_42_FOR_RECCMP)
    add_executable(dethrace WIN32)

    set(CMAKE_C_FLAGS_DEBUG "/Oi /Zi /MLd /G5 /w")

    add_compile_definitions(_DEBUG)
    set_target_properties(dethrace PROPERTIES OUTPUT_NAME "CARM95")
    target_link_options(dethrace PRIVATE /INCREMENTAL:NO /subsystem:windows /ENTRY:mainCRTStartup)
    target_link_libraries(dethrace PRIVATE ws2_32)

    file(GLOB DETHRACE_COMMON_C_FILES "${CMAKE_CURRENT_SOURCE_DIR}/common/*.c")
    set_source_files_properties(${DETHRACE_COMMON_C_FILES} PROPERTIES COMPILE_FLAGS "/FAs")

    reccmp_add_target(dethrace ID CARM95)
    reccmp_configure()
else()
    add_executable(dethrace
        WIN32
        ${CMAKE_SOURCE_DIR}/packaging/macos/dethrace.icns
        ${CMAKE_SOURCE_DIR}/packaging/windows/dethrace.rc
    )
    if(MSVC)
        target_link_libraries(dethrace PRIVATE dbghelp)
        target_link_options(dethrace PRIVATE /subsystem:windows /ENTRY:mainCRTStartup)
        target_compile_definitions(dethrace PRIVATE -D_CRT_SECURE_NO_WARNINGS -DWIN32_LEAN_AND_MEAN)
    endif()
endif()

target_include_directories(dethrace
    PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    common
    pd
    PRIVATE ${PROJECT_SOURCE_DIR}/lib/BRender-v1.3.2/drivers
)

if(DETHRACE_ASAN)
    target_compile_options(dethrace PUBLIC -fsanitize=address)
    target_link_options(dethrace PUBLIC -fsanitize=address)
endif()

target_link_libraries(dethrace PRIVATE smackw32 harness BRender::Full BRender::DDI s3 compile_with_werror)

if(MSVC_42_FOR_RECCMP)
# do nothing
elseif(MSVC)
    target_compile_definitions(dethrace PRIVATE -D_CRT_SECURE_NO_WARNINGS)
    target_compile_options(dethrace PRIVATE
        /wd4101
        /wd4996
    )
else()
    target_compile_options(dethrace PRIVATE
        $<$<COMPILE_LANGUAGE:C,CXX>:-Wall>
    )
    add_compile_flags_if_supported(dethrace
        -Wformat
        -Wno-format-overflow
        -Wno-unused-but-set-variable
        -Wno-unused-variable
        -Wno-unused-result
        -Wno-absolute-value
        -Wstrict-prototypes
    )
    if(APPLE)
        # The macOS SDK deprecates sprintf, which is widespread in the original
        # game code. Keep these warnings visible without breaking WERROR builds.
        add_compile_flag_if_supported(dethrace -Wno-error=deprecated-declarations)
    endif()
endif()

target_compile_definitions(dethrace PRIVATE INSIDE_DETHRACE)

if(DETHRACE_FIX_BUGS)
    target_compile_definitions(dethrace PRIVATE DETHRACE_FIX_BUGS)
endif()

if(DETHRACE_3DFX_PATCH)
    target_compile_definitions(dethrace PRIVATE DETHRACE_3DFX_PATCH)
endif()

if(IS_BIGENDIAN)
    target_compile_definitions(dethrace PRIVATE BR_ENDIAN_BIG=1)
else()
    target_compile_definitions(dethrace PRIVATE BR_ENDIAN_LITTLE=1)
endif()

if(DETHRACE_REPLAY_DEBUG)
    target_compile_definitions(dethrace PRIVATE DETHRACE_REPLAY_DEBUG)
endif()

if(MINGW)
    target_compile_options(dethrace PRIVATE -Wno-error=incompatible-pointer-types)
endif()

target_sources(dethrace PRIVATE
    common/skidmark.c
    common/opponent.c
    common/oil.c
    common/racesumm.c
    common/replay.c
    common/loading.c
    common/piping.c
    common/powerup.c
    common/netgame.c
    common/world.c
    common/network.c

    common/brucetrk.c
    common/brucetrk.h
    common/car.c
    common/car.h
    common/controls.c
    common/controls.h
    common/crush.c
    common/crush.h
    common/cutscene.c
    common/cutscene.h
    common/demo.c
    common/demo.h
    common/depth.c
    common/depth.h
    common/displays.c
    common/displays.h
    common/drfile.c
    common/drfile.h
    common/drmem.c
    common/drmem.h
    common/errors.c
    common/errors.h
    common/finteray.c
    common/finteray.h
    common/flicplay.c
    common/flicplay.h
    common/globvars.c
    common/globvars.h
    common/globvrbm.c
    common/globvrbm.h
    common/globvrkm.c
    common/globvrkm.h
    common/globvrme.c
    common/globvrme.h
    common/globvrpb.c
    common/globvrpb.h
    common/grafdata.c
    common/grafdata.h
    common/graphics.c
    common/graphics.h
    common/lighting.c
    common/lighting.h
    common/bilinear.c
    common/bilinear.h
    common/mipmap.c
    common/mipmap.h
    common/shadow.c
    common/shadow.h
    common/init.c
    common/init.h
    common/input.c
    common/input.h
    common/intrface.c
    common/intrface.h
    common/loadsave.c
    common/loadsave.h
    common/main.c
    common/main.h
    common/mainloop.c
    common/mainloop.h
    common/mainmenu.c
    common/mainmenu.h

    common/newgame.c
    common/newgame.h
    common/oppocar.c
    common/oppocar.h
    common/oppoproc.c
    common/oppoproc.h
    common/options.c
    common/options.h
    common/pedestrn.c
    common/pedestrn.h
    common/pratcam.c
    common/pratcam.h
    common/racestrt.c
    common/racestrt.h
    common/raycast.c
    common/raycast.h

    common/sound.c
    common/sound.h
    common/spark.c
    common/spark.h
    common/structur.c
    common/structur.h
    common/trig.c
    common/trig.h
    common/utility.c
    common/utility.h

    constants.h
    dr_types.h
    pd/net.h
    pd/sys.h

    pc-all/allsys.c

    # original win95 sys and network
    # pc-win95/win95sys.c
    # pc-win95/ssdx.c
    # pc-win95/ssdx.h

    # original dos sys and network
    # pc-dos/dosnet.c
    # pc-dos/dossys.c
)

if(MSVC_42_FOR_RECCMP)
    target_sources(dethrace PRIVATE pc-win95/win95net.c)
else()
    # dethrace-added cross platform sys and network implementation
    target_sources(dethrace PRIVATE pc-all/allnet.c)
endif()
target_sources(dethrace PRIVATE main.c)

if(DETHRACE_IDE_ROOT_DIR)
    set_target_properties(dethrace PROPERTIES
        VS_DEBUGGER_ENVIRONMENT "DETHRACE_ROOT_DIR=${DETHRACE_IDE_ROOT_DIR}"
    )
endif()

if(DETHRACE_IDE_ARGUMENTS)
    message(STATUS "before: ${DETHRACE_IDE_ARGUMENTS}")
    separate_arguments(DETHRACE_IDE_ARGUMENTS NATIVE_COMMAND "${DETHRACE_IDE_ARGUMENTS}")
    message(STATUS "after: ${DETHRACE_IDE_ARGUMENTS}")
    set_target_properties(dethrace PROPERTIES
        VS_DEBUGGER_COMMAND_ARGUMENTS "${DETHRACE_IDE_ARGUMENTS}"
    )
endif()

if(WIN32 AND NOT MSVC_42_FOR_RECCMP)
    get_target_property(sdl3_library_type SDL3::SDL3 TYPE)
    if(sdl3_library_type STREQUAL "SHARED_LIBRARY")
        add_custom_command(TARGET dethrace POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "$<TARGET_FILE:SDL3::SDL3>" "$<TARGET_FILE_DIR:dethrace>"
            VERBATIM
        )
        if(DETHRACE_INSTALL)
            install(FILES "$<TARGET_FILE:SDL3::SDL3>"
                DESTINATION "${CMAKE_INSTALL_BINDIR}"
                COMPONENT Runtime
            )
        endif()
    endif()
endif()

if(DETHRACE_INSTALL)
    if(APPLE)
        set_target_properties(dethrace PROPERTIES
            BUNDLE True
            MACOSX_BUNDLE True
            MACOSX_BUNDLE_DISPLAY_NAME "Deth Race"
            OUTPUT_NAME "Deth Race"
            MACOSX_BUNDLE_BUNDLE_VERSION ${DETHRACE_VERSION}
            MACOSX_BUNDLE_SHORT_VERSION_STRING ${DETHRACE_VERSION}
            MACOSX_BUNDLE_ICON_FILE dethrace.icns
        )
        set_source_files_properties(${CMAKE_SOURCE_DIR}/packaging/macos/dethrace.icns PROPERTIES
            MACOSX_PACKAGE_LOCATION "Resources"
        )
        target_sources(dethrace PRIVATE
            ${CMAKE_SOURCE_DIR}/packaging/macos/dethrace.icns
        )
    endif()

    if(CMAKE_SYSTEM_NAME MATCHES "Linux" AND DETHRACE_USE_LSB_GAMES)
        install(TARGETS dethrace RUNTIME DESTINATION games)
    else()
        install(TARGETS dethrace
            BUNDLE DESTINATION . COMPONENT Runtime
            RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}" COMPONENT Runtime
        )
    endif()

    if(APPLE AND NOT MSVC_42_FOR_RECCMP)
        install(CODE "
            include(BundleUtilities)
            set(app_root \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}\")
            set(app \"\${app_root}/Deth Race.app\")
            if(NOT EXISTS \"\${app}\")
                set(app \"\${app_root}/${CMAKE_INSTALL_BINDIR}/Deth Race.app\")
            endif()
            fixup_bundle(\"\${app}\" \"\" \"$<TARGET_FILE_DIR:SDL3::SDL3>;/Library/Frameworks\")
            execute_process(COMMAND
                codesign -s - -f --deep \"\${app}\"
            )
            "
            COMPONENT Runtime
        )
    endif()

    if(MSVC)
        install(FILES $<TARGET_PDB_FILE:dethrace>
            DESTINATION "."
            OPTIONAL
        )
    endif()
endif()

if(NOT MSVC_42_FOR_RECCMP)
    target_include_directories(dethrace PRIVATE ../harness/platforms)
    target_sources(dethrace PRIVATE circuit/circuit.c circuit/view.c circuit/traffic.c)
    target_compile_definitions(dethrace PRIVATE DETHRACE_CIRCUIT)
    target_link_libraries(dethrace PRIVATE SDL3::SDL3)
    set(launcher "${PROJECT_SOURCE_DIR}/tools/launcher.py")
    add_custom_target(dethrace_launcher ALL
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${launcher}" "$<TARGET_FILE_DIR:dethrace>/launcher.py"
        DEPENDS dethrace
        VERBATIM)
    if(DETHRACE_INSTALL)
        if(CMAKE_SYSTEM_NAME MATCHES "Linux" AND DETHRACE_USE_LSB_GAMES)
            install(PROGRAMS "${launcher}" DESTINATION games)
        elseif(APPLE)
            install(PROGRAMS "${launcher}" DESTINATION .)
        else()
            install(PROGRAMS "${launcher}" DESTINATION "${CMAKE_INSTALL_BINDIR}")
        endif()
    endif()
endif()
