cmake_minimum_required(VERSION 3.13)
set(CMAKE_VERBOSE_MAKEFILE on)
set(rn_tester_helpers_generated_dir "${CMAKE_CURRENT_SOURCE_DIR}/generated")

file(GLOB rn_tester_helpers_SRC CONFIGURE_DEPENDS *.cpp)
file(GLOB_RECURSE rn_tester_helpers_generated_SRC "${rn_tester_helpers_generated_dir}/**/*.cpp")

add_library(rn_tester_helpers SHARED ${rn_tester_helpers_SRC} ${rn_tester_helpers_generated_SRC})

target_include_directories(rn_tester_helpers PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${rn_tester_helpers_generated_dir}
)

target_link_libraries(rn_tester_helpers PUBLIC rnoh)