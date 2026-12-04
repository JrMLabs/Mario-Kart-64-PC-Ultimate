# Keep the upstream submodule revision while applying local fixes.
find_package(Git REQUIRED)
set(libultraship_patches "${CMAKE_CURRENT_LIST_DIR}/../patches/libultraship-combined.patch")
if(ANDROID)
  list(APPEND libultraship_patches "${CMAKE_CURRENT_LIST_DIR}/../patches/libultraship-android-tagged-pointers.patch")
endif()
set(COMBINED_CONTROLLER_SOURCE "${CMAKE_SOURCE_DIR}/libultraship")
if(NOT EXISTS "${COMBINED_CONTROLLER_SOURCE}/CMakeLists.txt")
  message(FATAL_ERROR "Initialize dependencies with: git submodule update --init --recursive")
endif()
foreach(patch IN LISTS libultraship_patches)
  execute_process(
    COMMAND "${GIT_EXECUTABLE}" apply --reverse --check "${patch}"
    WORKING_DIRECTORY "${COMBINED_CONTROLLER_SOURCE}"
    RESULT_VARIABLE patch_already_applied
    OUTPUT_QUIET ERROR_QUIET)
  if(NOT patch_already_applied EQUAL 0)
    execute_process(
      COMMAND "${GIT_EXECUTABLE}" apply "${patch}"
      WORKING_DIRECTORY "${COMBINED_CONTROLLER_SOURCE}"
      RESULT_VARIABLE patch_result
      ERROR_VARIABLE patch_error)
    if(NOT patch_result EQUAL 0)
      message(FATAL_ERROR "Cannot apply ${patch}: ${patch_error}")
    endif()
    message(STATUS "Applied ${patch}")
  endif()
endforeach()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${libultraship_patches}")
