# glgrib-bufr2nc : BUFR observations into CF netCDF files for glgrib --geopoints

add_executable (glgrib-bufr2nc bufr2nc.cc)
target_compile_options (glgrib-bufr2nc PRIVATE -Wall)
target_link_libraries (glgrib-bufr2nc PRIVATE glgrib::eccodes PkgConfig::NETCDF OpenMP::OpenMP_CXX)

install (TARGETS glgrib-bufr2nc RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

glgrib_add_manpage (glgrib-bufr2nc glgrib-bufr2nc)

# glgrib-bufrdc2eccodes : local BUFR tables of a centre, from BUFRDC to ecCodes (Perl)
install (PROGRAMS glgrib-bufrdc2eccodes DESTINATION ${CMAKE_INSTALL_BINDIR})

if (GLGRIB_WITH_MANPAGES)
  set (page ${GLGRIB_MAN1_DIR}/glgrib-bufrdc2eccodes.1)
  add_custom_command (
    OUTPUT  ${page}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${GLGRIB_MAN1_DIR}
    COMMAND ${POD2MAN} --utf8 -r "" -n glgrib-bufrdc2eccodes -c ""
            ${CMAKE_CURRENT_SOURCE_DIR}/glgrib-bufrdc2eccodes ${page}
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/glgrib-bufrdc2eccodes
    COMMENT "Generating man page glgrib-bufrdc2eccodes.1"
    VERBATIM
  )
  add_custom_target (man-glgrib-bufrdc2eccodes ALL DEPENDS ${page})
  install (FILES ${page} DESTINATION ${CMAKE_INSTALL_MANDIR}/man1)
endif ()

# The test encodes BUFR files with codes_bufr_filter and reads the netCDF files with ncdump
find_program (CODES_BUFR_FILTER codes_bufr_filter)
find_program (CODES_INFO codes_info)
find_program (NCDUMP ncdump)
if (CODES_BUFR_FILTER AND CODES_INFO AND NCDUMP)
  add_test (NAME bufr2nc
            COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/test/run.sh $<TARGET_FILE:glgrib-bufr2nc>
                       ${CMAKE_CURRENT_SOURCE_DIR}/test ${CMAKE_CURRENT_BINARY_DIR}/test
                       ${CMAKE_CURRENT_SOURCE_DIR}/glgrib-bufrdc2eccodes)
else ()
  message (STATUS "glgrib-bufr2nc: no test (needs codes_bufr_filter, codes_info and ncdump)")
endif ()
