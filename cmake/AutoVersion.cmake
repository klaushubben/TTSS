# AutoVersion.cmake — hash source files, bump patch on change, generate Version.h

set(SOURCE_DIR "${TTSS2_SOURCE_DIR}/Source")
set(VERSION_FILE "${TTSS2_SOURCE_DIR}/version.txt")
set(HASH_FILE "${TTSS2_BINARY_DIR}/.source_hash")
set(VERSION_HEADER "${SOURCE_DIR}/Version.h")

# Collect all source files
file(GLOB_RECURSE SOURCE_FILES
    "${SOURCE_DIR}/*.h"
    "${SOURCE_DIR}/*.cpp"
    "${SOURCE_DIR}/*.mm"
)
# Exclude Version.h itself
list(FILTER SOURCE_FILES EXCLUDE REGEX "Version\\.h$")

# Compute combined hash
set(COMBINED "")
foreach(F IN LISTS SOURCE_FILES)
    file(MD5 "${F}" FHASH)
    string(APPEND COMBINED "${FHASH}")
endforeach()
string(MD5 CURRENT_HASH "${COMBINED}")

# Read previous hash
set(PREV_HASH "")
if(EXISTS "${HASH_FILE}")
    file(READ "${HASH_FILE}" PREV_HASH)
    string(STRIP "${PREV_HASH}" PREV_HASH)
endif()

# Read version
file(READ "${VERSION_FILE}" VERSION_STRING)
string(STRIP "${VERSION_STRING}" VERSION_STRING)
string(REPLACE "." ";" VERSION_PARTS "${VERSION_STRING}")
list(GET VERSION_PARTS 0 V_MAJOR)
list(GET VERSION_PARTS 1 V_MINOR)
list(GET VERSION_PARTS 2 V_PATCH)

# Bump patch if sources changed
if(NOT "${CURRENT_HASH}" STREQUAL "${PREV_HASH}")
    math(EXPR V_PATCH "${V_PATCH} + 1")
    set(VERSION_STRING "${V_MAJOR}.${V_MINOR}.${V_PATCH}")
    file(WRITE "${VERSION_FILE}" "${VERSION_STRING}\n")
    file(WRITE "${HASH_FILE}" "${CURRENT_HASH}")
    message(STATUS "TTSS2 version bumped to ${VERSION_STRING}")
else()
    message(STATUS "TTSS2 version unchanged: ${VERSION_STRING}")
endif()

# Generate Version.h
file(WRITE "${VERSION_HEADER}"
    "#pragma once\n"
    "#define TTSS2_VERSION_MAJOR ${V_MAJOR}\n"
    "#define TTSS2_VERSION_MINOR ${V_MINOR}\n"
    "#define TTSS2_VERSION_PATCH ${V_PATCH}\n"
    "#define TTSS2_VERSION_STRING \"${VERSION_STRING}\"\n"
)
