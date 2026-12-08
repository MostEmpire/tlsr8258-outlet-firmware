# libsdk.a: the Telink Zigbee SDK sources the firmware compiles
# (sources.txt). Part of the firmware build: the top-level CMakeLists.txt
# adds this directory. The target's INTERFACE_INCLUDE_DIRECTORIES are the
# SDK include directories (include_dirs.txt), for the firmware's own units.
#
# TELINK_SDK_WEAKEN_SYMBOLS_FILE (optional) names a file of SDK symbols, one
# per line, to weaken in the archive after it is built (objcopy
# --weaken-symbols), so that the firmware's own definitions take their place.

# Reads the non-comment lines of <name> into <var>, each as a path under
# this directory.
function(_sdk_list name var)
  file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/${name}" _lines REGEX "^[^#]")
  set(_out "")
  foreach(_l IN LISTS _lines)
    string(STRIP "${_l}" _l)
    if(_l STREQUAL ".")
      list(APPEND _out "${CMAKE_CURRENT_LIST_DIR}")
    else()
      list(APPEND _out "${CMAKE_CURRENT_LIST_DIR}/${_l}")
    endif()
  endforeach()
  set(${var} "${_out}" PARENT_SCOPE)
endfunction()

_sdk_list(sources.txt _sources)
_sdk_list(include_dirs.txt _includes)
_sdk_list(no_section_anchors.txt _no_anchors)

tc32_library(sdk libsdk
  SOURCES ${_sources}
  INCLUDES ${_includes}
  PUBLIC_INCLUDES ${_includes})
set_source_files_properties(${_no_anchors} PROPERTIES COMPILE_OPTIONS -fno-section-anchors)

if(TELINK_SDK_WEAKEN_SYMBOLS_FILE)
  add_custom_command(TARGET sdk POST_BUILD
    COMMAND ${TC32_RUN} "${CMAKE_OBJCOPY}"
            "--weaken-symbols=${TELINK_SDK_WEAKEN_SYMBOLS_FILE}"
            "$<TARGET_FILE:sdk>"
    VERBATIM)
endif()
