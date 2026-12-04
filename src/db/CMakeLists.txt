add_library(db STATIC
    src/database.cpp
    src/schema.cpp
    src/snapshot_store.cpp
)

add_library(Project::Db ALIAS db)

target_include_directories(db PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(db PRIVATE
    ThirdParty::SQLite3
)

target_compile_features(db PUBLIC cxx_std_20)

seeitall_set_warnings(db)
