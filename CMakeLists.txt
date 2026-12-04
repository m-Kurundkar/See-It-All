cmake_minimum_required(VERSION 3.21)

project(SeeItAll
    VERSION 1.0.0
    DESCRIPTION "See-It-All Process and Application Resource Analyzer"
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(BUILD_TESTING "Build unit tests" ON)
option(BUILD_GUI "Build Qt6 GUI application if Qt6 is available" ON)

include(cmake/CompilerWarnings.cmake)

add_subdirectory(src)

if(BUILD_TESTING)
    enable_testing()
    add_subdirectory(tests)
endif()

set(CPACK_PACKAGE_NAME "See-It-All")
set(CPACK_PACKAGE_VENDOR "See-It-All")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${PROJECT_DESCRIPTION}")
set(CPACK_GENERATOR "ZIP")
include(CPack)
