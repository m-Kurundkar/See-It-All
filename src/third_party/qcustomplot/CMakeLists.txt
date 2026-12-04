add_library(qcustomplot STATIC
    qcustomplot.cpp
    qcustomplot.h
)

add_library(ThirdParty::QCustomPlot ALIAS qcustomplot)

set_target_properties(qcustomplot PROPERTIES
    AUTOMOC ON
)

target_include_directories(qcustomplot PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
)

target_link_libraries(qcustomplot PUBLIC
    Qt6::Widgets
    Qt6::PrintSupport
)

if(MSVC)
    target_compile_options(qcustomplot PRIVATE /W0)
else()
    target_compile_options(qcustomplot PRIVATE -w)
endif()
