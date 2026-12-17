qt_add_plugin(qspanishtv_autonomicas
    CLASS_NAME AutonomicasPlugin
    OUTPUT_NAME qspanishtv_autonomicas
)

target_sources(qspanishtv_autonomicas PRIVATE
    AutonomicasPlugin.cpp
    AutonomicasPlugin.h
)

target_include_directories(qspanishtv_autonomicas PRIVATE
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(qspanishtv_autonomicas PRIVATE
    Qt6::Core
    Qt6::Network
)

set_target_properties(qspanishtv_autonomicas PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins"
)
