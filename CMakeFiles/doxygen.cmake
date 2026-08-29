get_property(DOXYGEN_SUBSYSTEM_DEFINED GLOBAL PROPERTY DOXYGEN_SUBSYSTEM_DEFINED)
if(DOXYGEN_SUBSYSTEM_DEFINED)
  message(STATUS "Doxygen input system already defined")
  set(${PROJECT_NAME}_IS_DOXYGEN_SUBMODULE ON CACHE INTERNAL "This is a Doxygen submodule")
  return()
endif()

set_property(GLOBAL PROPERTY DOXYGEN_SUBSYSTEM_DEFINED ON)
set_property(GLOBAL PROPERTY DOXYGEN_INPUTS "")

function(add_doxygen_input)
  set(_abs)
  foreach(p IN LISTS ARGN)
    if(NOT IS_ABSOLUTE "${p}")
      file(REAL_PATH "${p}" p_abs BASE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
    else()
      set(p_abs "${p}")
    endif()
    list(APPEND _abs "${p_abs}")
  endforeach()

  # Fetch current list, append, de-dup, store back
  get_property(_cur GLOBAL PROPERTY DOXYGEN_INPUTS)
  list(APPEND _cur "${_abs}")
  list(REMOVE_DUPLICATES _cur)
  set_property(GLOBAL PROPERTY DOXYGEN_INPUTS "${_cur}")
endfunction()

function(generate_docs_target)

  find_package(Doxygen)
  if(DOXYGEN_FOUND)
    if(DEFINED DOXYGEN_CONFIG_FILE)
      set(DOXYGEN_IN ${CMAKE_CURRENT_SOURCE_DIR}/${DOXYGEN_CONFIG_FILE})
      message(
        STATUS "Using custom Doxygen configuration: ${DOXYGEN_CONFIG_FILE}")
    else()
      set(DOXYGEN_IN ${CMAKE_CURRENT_SOURCE_DIR}/CMakeFiles/Doxyfile.in)
      message(STATUS "Using default Doxygen configuration template: ${CMAKE_CURRENT_SOURCE_DIR}/CMakeFiles/Doxyfile.in")
    endif()
    set(DOXYGEN_OUT ${CMAKE_CURRENT_BINARY_DIR})

    set(DOXYGEN_PROJECT_NAME "${PROJECT_NAME}")
    set(DOXYGEN_PROJECT_VERSION "${PROJECT_VERSION}")
    set(DOXYGEN_PROJECT_BRIEF "${PROJECT_BRIEF}")

    configure_file(${DOXYGEN_IN} ${DOXYGEN_OUT}/Doxyfile @ONLY)

    add_custom_target(
      docs
      COMMAND ${DOXYGEN_EXECUTABLE} ${DOXYGEN_OUT}/Doxyfile
      WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
      COMMENT "Generating API documentation with Doxygen"
      VERBATIM
    )

    message(
      STATUS
        "Doxygen found - documentation can be built with 'make docs' or 'ninja docs'"
    )
  else()
    message(STATUS "Doxygen not found - documentation target not available")
  endif()

endfunction()

function(finalize_doxygen_input)
  # when the doxygen subsystem already exists, dont finalize the input in this context
  if(${PROJECT_NAME}_IS_DOXYGEN_SUBMODULE)
    return()
  endif()

  get_property(_inputs GLOBAL PROPERTY DOXYGEN_INPUTS)
  list(REMOVE_DUPLICATES _inputs)
  list(SORT _inputs)

  # Doxygen's INPUT tag is a space-separated list (see the Doxyfile format docs: "Values
  # that contain spaces should be placed between quotes"); without quoting, any path
  # containing a space (e.g. a workspace checked out under a directory with a space in its
  # name) silently splits into two bogus INPUT entries instead of one valid one.
  set(_quoted_inputs)
  foreach(_input IN LISTS _inputs)
    list(APPEND _quoted_inputs "\"${_input}\"")
  endforeach()
  string(REPLACE ";" " \\\n" DOXYGEN_INPUT_NL "${_quoted_inputs}")

  message(STATUS "Documentation input files: ${DOXYGEN_INPUT_NL}")

  generate_docs_target()
endfunction()