# CMakeLists.txt for RNOH module
# Builds libreact_cangjie_bridge_rnoh.so dynamic library

cmake_minimum_required(VERSION 3.16)

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Set compile options
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -Werror")

# Define source files for RNOH module
set(RNOH_SOURCES
    RNInstance.cpp
)

# Define header files for RNOH module
set(RNOH_HEADERS
    RNInstance.h
)

# Create shared library for RNOH module
add_library(
    react_cangjie_bridge_rnoh
    SHARED
    ${RNOH_SOURCES}
    ${RNOH_HEADERS}
)

# Set library properties
set_target_properties(
    react_cangjie_bridge_rnoh
    PROPERTIES
    VERSION 1.0
    SOVERSION 1
    PUBLIC_HEADER "${RNOH_HEADERS}"
)

# Include directories - use parent variables from main CMakeLists.txt
target_include_directories(
    react_cangjie_bridge_rnoh
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
    ${NATIVERENDER_ROOT_PATH}
    ${NATIVERENDER_ROOT_PATH}/include
    ${REACT_COMMON_DIR}
)

# Link required libraries
target_link_libraries(
    react_cangjie_bridge_rnoh
    PRIVATE
    # Add any required libraries here
    # For example: rnoh_core, folly, etc.
)

# Custom command to copy the built library to libs directory
add_custom_command(
    TARGET react_cangjie_bridge_rnoh
    POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../libs/arm64-v8a
    COMMAND ${CMAKE_COMMAND} -E copy
            $<TARGET_FILE:react_cangjie_bridge_rnoh>
            ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../libs/arm64-v8a/libreact_cangjie_bridge_rnoh.so
    COMMENT "Copying libreact_cangjie_bridge_rnoh.so to libs directory"
)

# Install rules
install(
    TARGETS react_cangjie_bridge_rnoh
    LIBRARY DESTINATION lib
    PUBLIC_HEADER DESTINATION include
)