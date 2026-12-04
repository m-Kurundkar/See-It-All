include(FetchContent)

FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.15.2
)

# Prevent GoogleTest from overriding our compiler/linker settings on Windows
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

include(GoogleTest)

add_executable(test_core
    test_core/test_process_monitor.cpp
    test_core/test_disk_analyzer.cpp
    test_core/test_file_identifier.cpp
    test_core/test_hasher.cpp
)
target_link_libraries(test_core PRIVATE
    Project::Core
    GTest::gtest_main
)
seeitall_set_warnings(test_core)
gtest_discover_tests(test_core)

add_executable(test_db
    test_db/test_database.cpp
)
target_link_libraries(test_db PRIVATE
    Project::Db
    GTest::gtest_main
)
seeitall_set_warnings(test_db)
gtest_discover_tests(test_db)
