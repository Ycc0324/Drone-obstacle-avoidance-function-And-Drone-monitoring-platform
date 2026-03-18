cmake_minimum_required(VERSION 3.10)

# 项目名称
project(PilotLinkServer LANGUAGES CXX)

# 查找 Protobuf 库
find_package(Protobuf REQUIRED)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -O2")

# 1. 修正：告诉 CMake proto 文件在 proto 文件夹里
set(PROTO_SRC proto/drone.proto)
# 自动生成代码到构建目录
protobuf_generate_cpp(PROTO_SRCS PROTO_HDRS ${PROTO_SRC})

# 2. 修正：指定源码在 src 目录下，且注意后缀是 .cc
# 注意：生成的 ${PROTO_SRCS} 也会被加入编译
add_executable(pilot_server 
    src/main.cc 
    ${PROTO_SRCS}
)

# 3. 链接库
target_link_libraries(pilot_server
    ${PROTOBUF_LIBRARIES}
    pthread
)

# 4. 修正：包含相应的目录
target_include_directories(pilot_server
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src      # 这样 main.cc 才能找到 Udp.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include  # 你的头文件目录
        ${CMAKE_CURRENT_BINARY_DIR}          # <--- 去掉后面的 /build，直接指向当前构建目录
)
# 为测试客户端创建可执行文件
add_executable(test_client src/test_client.cc ${PROTO_SRCS})

# 非常重要：测试程序也需要包含这些头文件路径！
target_include_directories(test_client
    PRIVATE
        ${CMAKE_CURRENT_BINARY_DIR}  # 找生成的 .pb.h
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(test_client ${PROTOBUF_LIBRARIES} pthread)
