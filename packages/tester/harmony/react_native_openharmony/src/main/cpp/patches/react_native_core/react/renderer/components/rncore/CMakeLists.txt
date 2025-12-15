cmake_minimum_required(VERSION 3.13)
set(CMAKE_VERBOSE_MAKEFILE on)

add_compile_options(
        -fexceptions
        -frtti
        -std=c++20
        -Wall
        -Wpedantic
        -Wno-gnu-zero-variadic-macro-arguments
        -DLOG_TAG=\"Fabric\")

file(GLOB react_codegen_rncore_SRC CONFIGURE_DEPENDS *.cpp)
add_library(react_codegen_rncore STATIC ${react_codegen_rncore_SRC})

target_include_directories(react_codegen_rncore PUBLIC ${REACT_COMMON_DIR})

target_link_libraries(react_codegen_rncore
        glog
        folly_runtime
        glog_init
        react_renderer_componentregistry
        react_renderer_core
        react_renderer_debug
        react_renderer_graphics
        react_renderer_imagemanager
        react_renderer_mapbuffer
        react_renderer_uimanager
        rrc_image
        rrc_view
        yoga
)
