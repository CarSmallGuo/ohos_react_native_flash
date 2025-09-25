cmake_minimum_required(VERSION 3.13)
set(CMAKE_VERBOSE_MAKEFILE on)
set(rnoh_interop_61_generated_dir "${CMAKE_CURRENT_SOURCE_DIR}/generated")

file(GLOB rnoh_interop_61_SRC CONFIGURE_DEPENDS *.cpp)
file(GLOB_RECURSE rnoh_interop_61_generated_SRC "${rnoh_interop_61_generated_dir}/**/*.cpp")
file(GLOB rnoh_interop_61_masked_view_SRC CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/components/masked_view/*.cpp)

add_library(rnoh_interop_61 SHARED ${rnoh_interop_61_SRC} ${rnoh_interop_61_masked_view_SRC} ${rnoh_interop_61_generated_SRC})

target_include_directories(rnoh_interop_61 PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/components/masked_view
    ${rnoh_interop_61_generated_dir}
)

target_link_libraries(rnoh_interop_61 PUBLIC rnoh)