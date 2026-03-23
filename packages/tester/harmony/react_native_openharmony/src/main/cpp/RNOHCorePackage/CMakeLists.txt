file(GLOB_RECURSE RNOH_CORE_PACKAGE_SRC_FILES "*.cpp")

add_library(
  rnoh_core_package SHARED
  ${RNOH_CORE_PACKAGE_SRC_FILES})

target_link_libraries(rnoh_core_package PRIVATE rnoh_core)

if(CMAKE_BUILD_TYPE STREQUAL "Release")
    find_program(OBJCOPY llvm-objcopy)
    if(NOT OBJCOPY)
        find_program(OBJCOPY objcopy)
    endif()
    if(OBJCOPY)
        add_custom_command(TARGET rnoh_core_package POST_BUILD
            COMMAND ${OBJCOPY} --only-keep-debug $<TARGET_FILE:rnoh_core_package> $<TARGET_FILE:rnoh_core_package>.sym
            COMMAND ${OBJCOPY} --strip-debug $<TARGET_FILE:rnoh_core_package>
            COMMAND ${OBJCOPY} --add-gnu-debuglink=$<TARGET_FILE:rnoh_core_package>.sym $<TARGET_FILE:rnoh_core_package>
            COMMENT "Separating debug symbols for rnoh_core_package"
        )
    endif()
endif()
