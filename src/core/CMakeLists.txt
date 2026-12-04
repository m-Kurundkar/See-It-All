add_library(core STATIC
    include/core/types.hpp
    include/core/process_monitor.hpp
    include/core/process_tree.hpp
    include/core/disk_analyzer.hpp
    include/core/file_identifier.hpp
    include/core/hasher.hpp
    include/core/app_resolver.hpp
    include/core/resource_collector.hpp
    src/process_monitor.cpp
    src/process_tree.cpp
    src/disk_analyzer.cpp
    src/file_identifier.cpp
    src/hasher.cpp
    src/app_resolver.cpp
    src/resource_collector.cpp
)

add_library(Project::Core ALIAS core)

target_include_directories(core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_compile_definitions(core PUBLIC
    UNICODE
    _UNICODE
    NOMINMAX
    WIN32_LEAN_AND_MEAN
)

target_link_libraries(core PUBLIC
    Project::Db
    bcrypt
    psapi
    pdh
    advapi32
    iphlpapi
    ws2_32
)

seeitall_set_warnings(core)
