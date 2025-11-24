# 新模块的CMakeLists.txt
cmake_minimum_required(VERSION 3.4.1)

# 定义共享库名称（最终生成的so文件会以libcangjie_bridge.so形式存在）
set(LIB_NAME "cangjie_bridge")

# 收集源码文件（递归查找src目录下的所有cpp和h文件）
#file(GLOB_RECURSE SOURCES
#    "./*.cpp"
#    "./*.h"
#)

# 设置源文件路径
set(SOURCES
    test_bridge.c
    test_bridge.h
)

# 创建独立的共享库（SHARED表示生成.so文件）
add_library(${LIB_NAME} SHARED ${SOURCES})

# 依赖项配置（根据实际代码依赖添加）
# 例如：如果依赖主项目中的Folly、React Native等库
#target_link_libraries(${LIB_NAME} PUBLIC
#    folly_target       # 主项目中定义的Folly库
#    glog_target        # 主项目中定义的Glog库
#    reactnative        # React Native核心库
#)

# 头文件路径（允许其他模块引用该库的头文件）
#target_include_directories(${LIB_NAME} PUBLIC
#    ${CMAKE_CURRENT_SOURCE_DIR}/src  # 新模块自身的头文件目录
#    ${REACT_COMMON_DIR}              # 引用React Native的头文件
#    ${folly_include_dir}             # 引用Folly的头文件
#)

# 编译选项（继承主项目的配置，或自定义）
target_compile_options(${LIB_NAME} PRIVATE
    -Wno-unused-parameter
    -fexceptions
)

# 指定C++标准
target_compile_features(${LIB_NAME} PUBLIC cxx_std_17)
