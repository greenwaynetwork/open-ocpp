
# Path to the JSON schemas
add_definitions(-DSCHEMAS_DIR="${PROJECT_SOURCE_DIR}/schemas/ocpp16")

# Directory for the files written by the tests (databases, ini files...)
# => Inside the build tree and with 1 file per test executable so that tests
#    can run in parallel (ctest -j) and don't depend on a shared /tmp path
set(OPENOCPP_TEST_TMP_DIR "${CMAKE_CURRENT_BINARY_DIR}/tmp")
file(MAKE_DIRECTORY "${OPENOCPP_TEST_TMP_DIR}")
add_definitions(-DTEST_TMP_DIR="${OPENOCPP_TEST_TMP_DIR}")

# Common libraries
if (NOT MSVC)
	set(OPENOCPP_COMMON_TEST_LIBS unit_tests_stubs doctest sqlite3 pthread dl)
else()
	set(OPENOCPP_COMMON_TEST_LIBS unit_tests_stubs doctest sqlite3)
endif()

# Doctest wrapper
include_directories(.)

# Subdirectories
add_subdirectory(ocpp16)
add_subdirectory(rpc)
add_subdirectory(stubs)
add_subdirectory(tools)
add_subdirectory(websockets)
