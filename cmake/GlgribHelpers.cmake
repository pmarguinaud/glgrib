# Helpers for the glgrib build

# glgrib_add_plugin (<name> SOURCES <sources...> LIBS <libraries...>)
#
# Create the backend plugin glgrib/backends/<name>.so, loaded with dlopen by
# libglGrib (src/glGrib/Backend.cc). It links libglGrib, which is already
# loaded when the plugin is, and its own libraries; --no-undefined makes a
# missing library a link error rather than a dlopen error.

function (glgrib_add_plugin name)
  cmake_parse_arguments (ARG "" "" "SOURCES;LIBS" ${ARGN})

  set (target glgrib-backend-${name})

  add_library (${target} MODULE ${ARG_SOURCES})
  target_compile_options (${target} PRIVATE -Wall)
  target_include_directories (${target} PRIVATE ${CMAKE_SOURCE_DIR}/src/glGrib)
  target_link_libraries (${target} PRIVATE glGrib ${ARG_LIBS} OpenGL::OpenGL)
  target_link_options (${target} PRIVATE -Wl,--no-undefined)

  set_target_properties (${target} PROPERTIES
    OUTPUT_NAME ${name}
    PREFIX ""
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/glgrib/backends
  )

  install (TARGETS ${target}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}/glgrib/backends
            COMPONENT ${name}
  )
endfunction ()

# glgrib_add_manpage (<page name> <program target> [<command>])
#
# Run the program (or <command>, a link to it in the same directory) with
# --pod in the build tree and convert the output with
# pod2man into share/man/man1/<page name>.1 (not compressed: dh_compress or
# the user's man setup takes care of that).

set (GLGRIB_MAN1_DIR ${CMAKE_BINARY_DIR}/share/man/man1)
set (GLGRIB_MANPAGE_SCRIPT ${CMAKE_CURRENT_LIST_DIR}/GlgribManPage.cmake)

function (glgrib_add_manpage page program)
  if (NOT GLGRIB_WITH_MANPAGES)
    return ()
  endif ()

  set (out ${GLGRIB_MAN1_DIR}/${page}.1)

  set (command $<TARGET_FILE:${program}>)
  if (ARGC GREATER 2)
    set (command $<TARGET_FILE_DIR:${program}>/${ARGV2})
  endif ()

  add_custom_command (
    OUTPUT  ${out}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${GLGRIB_MAN1_DIR}
    COMMAND ${CMAKE_COMMAND}
            -DPROGRAM=${command} -DPAGE=${page}
            -DPOD2MAN=${POD2MAN} -DOUTPUT=${out}
            -P ${GLGRIB_MANPAGE_SCRIPT}
    DEPENDS ${program} ${GLGRIB_MANPAGE_SCRIPT}
    COMMENT "Generating man page ${page}.1"
    VERBATIM
  )

  add_custom_target (man-${page} ALL DEPENDS ${out})

  install (FILES ${out} DESTINATION ${CMAKE_INSTALL_MANDIR}/man1)
endfunction ()
