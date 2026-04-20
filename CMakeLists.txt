cmake_minimum_required(VERSION 3.10)
project(InstantMessagingSystem)

# 设置 C++ 标准
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 添加公共的头文件搜索路径
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/common)

# ==========================================
# 1. 编译纯控制台服务端 (chatroom_server)
# ==========================================
add_executable(chatroom_server 
    server/ServerMain.cpp 
    server/Server.cpp
)

# ==========================================
# 2. 编译纯控制台客户端 (chatroom_client)
# ==========================================
add_executable(chatroom_client 
    client/ClientMain.cpp 
    client/Client.cpp
)

# ==========================================
# 3. 编译监控客户端进程 (chatroom_monitor)
# ==========================================
add_executable(chatroom_monitor 
    monitor/MonitorMain.cpp
)

# ==========================================
# 4. 编译 Qt 界面客户端 (chatroom_gui)
# ==========================================
# 开启 Qt 自动 MOC 功能以处理 SIGNAL/SLOT 宏
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

# 寻找需要的 Qt5 组件包括：Core, Gui, Widgets 和 Network
find_package(Qt5 COMPONENTS Core Gui Widgets Network REQUIRED)

# 将界面代码和头文件加入可执行文件构建
add_executable(chatroom_gui 
    client_gui/main_gui.cpp 
    client_gui/ChatWindow.cpp
    client_gui/ChatWindow.h
)

# 将 Qt5 库链接到 GUI 客户端
target_link_libraries(chatroom_gui 
    Qt5::Core 
    Qt5::Gui 
    Qt5::Widgets 
    Qt5::Network
)