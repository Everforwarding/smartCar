# =================================================================
# 龙芯 LS2K0300 智能车项目 - 最终适配版 CMakeLists.txt
# =================================================================

include(cross.cmake)
cmake_minimum_required(VERSION 3.10)
project(test_z)

# 1. 查找依赖
find_package(OpenCV REQUIRED)
find_package(Threads REQUIRED)

# 2. 设置库的根路径
set(ZF_BASE_PATH /home/emb2025/LS2K300_Library/Seekfree_LS2K0300_Opensource_Library)
set(ZF_LIB_PATH ${ZF_BASE_PATH}/libraries)

# 3. 包含头文件搜索路径 (涵盖所有子目录)
include_directories(
    .
    ${OpenCV_INCLUDE_DIRS}
    ${ZF_BASE_PATH}/common
    ${ZF_LIB_PATH}/zf_common
    ${ZF_LIB_PATH}/zf_driver
    ${ZF_LIB_PATH}/zf_device
    ${ZF_LIB_PATH}/zf_components
    ${ZF_LIB_PATH}/zf_components/seekfree_assistant
)

# 4. 自动化递归搜集源文件 (解决 Linker 找不到实现的问题)
# GLOB_RECURSE 会自动进入 libraries 下的所有子文件夹寻找 .cpp
file(GLOB_RECURSE ALL_LIBRARY_SRCS "${ZF_LIB_PATH}/*.cpp")

# 5. 指定主程序
set(APP_SRCS 0smartCar.cpp)

# 6. 创建可执行程序
add_executable(0smartCar.exe ${APP_SRCS} ${ALL_LIBRARY_SRCS})

# 7. 链接库
target_link_libraries(0smartCar.exe 
    ${OpenCV_LIBS} 
    ${CMAKE_THREAD_LIBS_INIT} 
    pthread
    m
    rt
)

# 打印调试信息
message(STATUS "Found Library Sources: ${ALL_LIBRARY_SRCS}")