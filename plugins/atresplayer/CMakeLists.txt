qt_add_plugin(qspanishtv_atresplayer
    CLASS_NAME AtresplayerPlugin
    OUTPUT_NAME qspanishtv_atresplayer
)

target_sources(qspanishtv_atresplayer PRIVATE
    AtresplayerPlugin.cpp
    AtresplayerPlugin.h
)

target_include_directories(qspanishtv_atresplayer PRIVATE
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(qspanishtv_atresplayer PRIVATE
    Qt6::Core
    Qt6::Network
)

set_target_properties(qspanishtv_atresplayer PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins"
)
