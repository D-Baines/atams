cmake_minimum_required(VERSION 3.14)

# Atams host tests. A separate top-level project: configure this folder on its own to
# build the tests. Projects that use Atams add Hub/ or Node/ and never build these.
project(AtamsHostTests
        LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

# Optional sanitizer build, one per build folder. CMakePresets.json has a preset for each:
#   cmake --preset asan   (ATAMS_TESTS_SANITIZER=address: ASan + UBSan)
#   cmake --preset tsan   (ATAMS_TESTS_SANITIZER=thread:  TSan + UBSan)
# -g is included so reports give file and line numbers in any build type. The runner
# prints the build name at the start of each run. There is no MSan (Linux only, needs an
# instrumented standard library); -ftrivial-auto-var-init=pattern fills uninitialised stack
# variables with a fixed pattern instead, so reading one fails the same way every run.
set(ATAMS_TESTS_SANITIZER "" CACHE STRING "Sanitizer for the host tests: empty, address or thread")
set_property(CACHE ATAMS_TESTS_SANITIZER PROPERTY STRINGS "" address thread)

if(ATAMS_TESTS_SANITIZER STREQUAL "")
    set(ATAMS_TESTS_SANITIZER_FLAGS "")
    set(ATAMS_TESTS_BUILD_NAME      "no sanitizers")
elseif(ATAMS_TESTS_SANITIZER STREQUAL "address")
    if(MSVC)
        # MSVC has no UBSan
        set(ATAMS_TESTS_SANITIZER_FLAGS /fsanitize=address)
        set(ATAMS_TESTS_BUILD_NAME      "ASan")
    else()
        # Without no-recover, UBSan reports and continues, so the run would still pass
        set(ATAMS_TESTS_SANITIZER_FLAGS -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer -g -ftrivial-auto-var-init=pattern)
        set(ATAMS_TESTS_BUILD_NAME      "ASan + UBSan")
    endif()
elseif(ATAMS_TESTS_SANITIZER STREQUAL "thread")
    if(MSVC)
        message(FATAL_ERROR "ATAMS_TESTS_SANITIZER=thread is not supported by MSVC")
    endif()
    set(ATAMS_TESTS_SANITIZER_FLAGS -fsanitize=thread,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer -g -ftrivial-auto-var-init=pattern)
    set(ATAMS_TESTS_BUILD_NAME      "TSan + UBSan")
else()
    message(FATAL_ERROR "ATAMS_TESTS_SANITIZER must be empty, address or thread, not '${ATAMS_TESTS_SANITIZER}'")
endif()

# Atams root folder, which library headers include from
get_filename_component(ATAMS_ROOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

# Atams libraries, built with the harness Platform files and the tracked test maps.
# The Platform files include harness headers as "Harness/...", so this folder is added
# to the libraries' include path. Harness sources are compiled into the executable.
set(ATAMS_HUB_PLATFORM_DIR  "${CMAKE_CURRENT_SOURCE_DIR}/Harness/Platform")
set(ATAMS_HUB_MAPS_DIR      "${CMAKE_CURRENT_SOURCE_DIR}/Maps/Hub")
set(ATAMS_HUB_USER_INCLUDES "${CMAKE_CURRENT_SOURCE_DIR}")
add_subdirectory("${ATAMS_ROOT_DIR}/Hub" AtamsHub)

set(ATAMS_NODE_PLATFORM_DIR  "${CMAKE_CURRENT_SOURCE_DIR}/Harness/Platform")
set(ATAMS_NODE_MAPS_DIR      "${CMAKE_CURRENT_SOURCE_DIR}/Maps/Node")
set(ATAMS_NODE_USER_INCLUDES "${CMAKE_CURRENT_SOURCE_DIR}")
set(ATAMS_NODE_CORE          COMMS)
add_subdirectory("${ATAMS_ROOT_DIR}/Node" AtamsNode)

add_executable(AtamsHostTests
    Harness/Assertions.cpp
    Harness/BinarySemaphore.cpp
    Harness/HubTestUtilities.cpp
    Harness/Router.cpp
    Harness/StepLoop.cpp
    Harness/TestRunner.cpp
    Harness/TestUtilities.cpp
    TestList.cpp
    NodeTestMap.cpp
    HarnessSelfTests.cpp
    RouterTests.cpp
    StepLoopTests.cpp
    HubNodeTests.cpp
    HubBusTests.cpp
    NodeLibraryTests.cpp
    BusInitTests.cpp
    TestHelpers.cpp
    # The router decodes logged packets with the Shared COBS utilities
    "${ATAMS_ROOT_DIR}/Shared/Utilities/COBS.cpp"
)

# Test code includes harness headers as "Harness/..." and library headers as "Shared/..."
target_include_directories(AtamsHostTests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${ATAMS_ROOT_DIR}"
)

target_link_libraries(AtamsHostTests PRIVATE Atams::Hub Atams::NodeComms Threads::Threads)

target_compile_definitions(AtamsHostTests PRIVATE ATAMS_TESTS_BUILD_NAME="${ATAMS_TESTS_BUILD_NAME}")

foreach(ATAMS_TESTS_TARGET AtamsHostTests AtamsHub AtamsNodeComms)
    if(MSVC)
        target_compile_options(${ATAMS_TESTS_TARGET} PRIVATE /W4)
    else()
        target_compile_options(${ATAMS_TESTS_TARGET} PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    # The libraries are instrumented too: TSan needs all code that shares memory instrumented
    target_compile_options(${ATAMS_TESTS_TARGET} PRIVATE ${ATAMS_TESTS_SANITIZER_FLAGS})
    if(NOT MSVC)
        target_link_options(${ATAMS_TESTS_TARGET} PRIVATE ${ATAMS_TESTS_SANITIZER_FLAGS})
    endif()
endforeach()

enable_testing()
add_test(NAME AtamsHostTests COMMAND AtamsHostTests)

# Ends a hung run (e.g. a deadlock) when the tests run unattended through ctest
set_tests_properties(AtamsHostTests PROPERTIES TIMEOUT 300)
