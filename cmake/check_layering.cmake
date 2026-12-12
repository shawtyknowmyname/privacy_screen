# Checks #include lines against the layer rules in CONTRIBUTING.md:
#   core      includes only core headers and the C++ standard library;
#   platform  never includes app headers.
# Run as the `layering` test:
#   cmake -DSOURCE_DIR=<repo>/src -P check_layering.cmake

if(NOT DEFINED SOURCE_DIR)
    message(FATAL_ERROR "Pass -DSOURCE_DIR=<repo>/src")
endif()
cmake_path(ABSOLUTE_PATH SOURCE_DIR NORMALIZE)

# Sets <prefix>_quoted and <prefix>_angle to what the file includes with "" and <>.
function(read_includes file prefix)
    file(STRINGS "${file}" lines REGEX "^[ \t]*#[ \t]*include")
    set(quoted "")
    set(angle "")
    foreach(line IN LISTS lines)
        if(line MATCHES "include[ \t]*\"([^\"]+)\"")
            list(APPEND quoted "${CMAKE_MATCH_1}")
        elseif(line MATCHES "include[ \t]*<([^>]+)>")
            list(APPEND angle "${CMAKE_MATCH_1}")
        endif()
    endforeach()
    set(${prefix}_quoted "${quoted}" PARENT_SCOPE)
    set(${prefix}_angle "${angle}" PARENT_SCOPE)
endfunction()

set(violations "")

file(GLOB_RECURSE core_files "${SOURCE_DIR}/core/*")
if(NOT core_files)
    # An empty glob would make every rule pass.
    message(FATAL_ERROR "No files under ${SOURCE_DIR}/core")
endif()

foreach(file IN LISTS core_files)
    file(RELATIVE_PATH name "${SOURCE_DIR}" "${file}")
    read_includes("${file}" includes)
    foreach(target IN LISTS includes_quoted)
        if(NOT target MATCHES "^core/")
            list(APPEND violations "${name} includes \"${target}\", which is outside core")
        endif()
    endforeach()
    # Standard library headers are the only ones with neither a directory nor an extension.
    foreach(target IN LISTS includes_angle)
        if(NOT target MATCHES "^[a-z0-9_]+$")
            list(APPEND violations "${name} includes <${target}>, which is not part of the standard library")
        endif()
    endforeach()
endforeach()

file(GLOB_RECURSE platform_files "${SOURCE_DIR}/platform/*")
foreach(file IN LISTS platform_files)
    file(RELATIVE_PATH name "${SOURCE_DIR}" "${file}")
    read_includes("${file}" includes)
    foreach(target IN LISTS includes_quoted)
        if(target MATCHES "^app/")
            list(APPEND violations "${name} includes \"${target}\", which belongs to app")
        endif()
    endforeach()
endforeach()

if(violations)
    list(JOIN violations "\n  " report)
    message(FATAL_ERROR "Layer rules broken:\n  ${report}")
endif()
