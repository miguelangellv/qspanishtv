qt_add_plugin(qspanishtv_rtve
    CLASS_NAME RtvePlugin
    OUTPUT_NAME qspanishtv_rtve
)

target_sources(qspanishtv_rtve PRIVATE
    RtvePlugin.cpp
    RtvePlugin.h
)

target_include_directories(qspanishtv_rtve PRIVATE
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(qspanishtv_rtve PRIVATE
    Qt6::Core
    Qt6::Network
)

set_target_properties(qspanishtv_rtve PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins"
)
