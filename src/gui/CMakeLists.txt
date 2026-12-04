find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets PrintSupport)

qt_standard_project_setup()

qt_add_executable(SeeItAllApp WIN32
    include/gui/format_utils.hpp
    include/gui/process_table_model.hpp
    include/gui/disk_tree_model.hpp
    include/gui/chart_widgets.hpp
    include/gui/dashboard_widget.hpp
    include/gui/process_tree_widget.hpp
    include/gui/comparison_widget.hpp
    include/gui/main_window.hpp
    src/main.cpp
    src/process_table_model.cpp
    src/disk_tree_model.cpp
    src/chart_widgets.cpp
    src/dashboard_widget.cpp
    src/process_tree_widget.cpp
    src/comparison_widget.cpp
    src/main_window.cpp
    ../../resources/app.rc
)

qt_add_resources(SeeItAllApp "app_resources"
    PREFIX "/icons"
    BASE "${CMAKE_SOURCE_DIR}/resources"
    FILES "${CMAKE_SOURCE_DIR}/resources/app.ico"
)

target_include_directories(SeeItAllApp PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_compile_features(SeeItAllApp PRIVATE cxx_std_20)

target_link_libraries(SeeItAllApp PRIVATE
    Project::Core
    Project::Db
    ThirdParty::QCustomPlot
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::PrintSupport
)

seeitall_set_warnings(SeeItAllApp)

if(MSVC)
    target_link_options(SeeItAllApp PRIVATE /MANIFEST:NO)
endif()

include(GNUInstallDirs)

install(TARGETS SeeItAllApp
    BUNDLE DESTINATION .
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
)

qt_generate_deploy_app_script(
    TARGET SeeItAllApp
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT "${deploy_script}")
