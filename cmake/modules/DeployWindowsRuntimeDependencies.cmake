# Collect the complete transitive runtime dependency closure for the staged
# Windows executables and DLLs. This runs in CMake script mode after the
# manually selected Veyon and Qt files have been staged.
if(NOT DEFINED VEYON_STAGE_DIR OR NOT DEFINED VEYON_MINGW_BIN_DIR)
  message(FATAL_ERROR "VEYON_STAGE_DIR and VEYON_MINGW_BIN_DIR are required")
endif()

file(REAL_PATH "${VEYON_STAGE_DIR}" _stage_real)
file(REAL_PATH "${VEYON_MINGW_BIN_DIR}" _mingw_bin_real)

file(GLOB_RECURSE _executables LIST_DIRECTORIES FALSE "${_stage_real}/*.exe")
file(GLOB_RECURSE _libraries LIST_DIRECTORIES FALSE "${_stage_real}/*.dll")

if(NOT _executables)
  message(FATAL_ERROR "No Windows executables found in ${_stage_real}")
endif()

file(GET_RUNTIME_DEPENDENCIES
  EXECUTABLES ${_executables}
  LIBRARIES ${_libraries}
  DIRECTORIES "${_mingw_bin_real}" "${_stage_real}"
  # Windows optional-feature/system components may be referenced by system DLLs
  # but are not redistributable application dependencies. Exclude these known
  # Windows components just like API-set forwarders.
  PRE_EXCLUDE_REGEXES
    "^api-ms-" "^ext-ms-"
    "^AzureAttestManager\\.dll$"
    "^AzureAttestNormal\\.dll$"
    "^HvsiFileTrust\\.dll$"
    "^PdmUtilities\\.dll$"
    "^WTDSENSOR\\.dll$"
    "^wpaxholder\\.dll$"
    "^wtdccm\\.dll$"
  RESOLVED_DEPENDENCIES_VAR _resolved_dependencies
  UNRESOLVED_DEPENDENCIES_VAR _unresolved_dependencies
  CONFLICTING_DEPENDENCIES_PREFIX _conflicting_dependencies
)

# Copy every resolved MinGW/UCRT64 runtime DLL that is not already staged.
# Windows system DLLs are deliberately left to the operating system.
string(TOLOWER "${_mingw_bin_real}/" _mingw_bin_prefix_lower)
foreach(_dependency IN LISTS _resolved_dependencies)
  file(REAL_PATH "${_dependency}" _dependency_real)
  string(TOLOWER "${_dependency_real}" _dependency_lower)
  string(FIND "${_dependency_lower}" "${_mingw_bin_prefix_lower}" _prefix_position)
  if(_prefix_position EQUAL 0)
    get_filename_component(_dependency_name "${_dependency_real}" NAME)
    if(NOT EXISTS "${_stage_real}/${_dependency_name}")
      message(STATUS "Bundling runtime dependency: ${_dependency_name}")
      file(COPY_FILE "${_dependency_real}" "${_stage_real}/${_dependency_name}")
    endif()
  endif()
endforeach()

# The stage directory intentionally contains the selected Qt and OpenSSL
# DLL versions. CMake reports same-name copies in the MinGW directory as
# conflicts; keep the staged copies and report the condition without failing.
if(_conflicting_dependencies_FILENAMES)
  message(WARNING "Multiple candidate DLLs found; staged copies take precedence: ${_conflicting_dependencies_FILENAMES}")
endif()

if(_unresolved_dependencies)
  message(STATUS "Unresolved Windows runtime dependencies:")
  foreach(_dependency IN LISTS _unresolved_dependencies)
    message(STATUS "  ${_dependency}")
  endforeach()
  message(FATAL_ERROR "Windows runtime dependency scan found unresolved DLLs")
endif()
