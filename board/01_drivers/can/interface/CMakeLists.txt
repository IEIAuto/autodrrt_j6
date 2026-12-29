cmake_minimum_required(VERSION 3.8)
project(interface)

# =====================================================
# C++ Standard
# =====================================================
if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 14)
endif()

set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# =====================================================
# Dependencies
# =====================================================
find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
# find_package(std_msgs REQUIRED)
find_package(Threads REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(nav_msgs REQUIRED)
find_package(tf2 REQUIRED)
find_package(tf2_ros REQUIRED)
find_package(tf2_geometry_msgs REQUIRED)

# =====================================================
# Third-party imported libraries
# =====================================================
add_library(hbipcfhal SHARED IMPORTED)
set_target_properties(hbipcfhal PROPERTIES
  IMPORTED_LOCATION "${CMAKE_CURRENT_SOURCE_DIR}/lib/libhbipcfhal.so"
)

add_library(jsoncpp SHARED IMPORTED)
set_target_properties(jsoncpp PROPERTIES
  IMPORTED_LOCATION "${CMAKE_CURRENT_SOURCE_DIR}/lib/libjsoncpp.so"
)

add_library(alog SHARED IMPORTED)
set_target_properties(alog PROPERTIES
  IMPORTED_LOCATION "${CMAKE_CURRENT_SOURCE_DIR}/lib/libalog.so"
)

# =====================================================
# IPC_CAN transport layer
# =====================================================
add_library(ipc_can SHARED
  src/ipc_can_manager.cpp
)

target_include_directories(ipc_can PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>
)

target_compile_features(ipc_can PUBLIC cxx_std_14)

ament_target_dependencies(ipc_can
  rclcpp
  std_msgs
)

# Important:
# ament_target_dependencies() internally uses the plain form of
# target_link_libraries(), so all later link calls for the same target
# must also use the plain form (no PUBLIC/PRIVATE keywords).
target_link_libraries(ipc_can
  hbipcfhal
  jsoncpp
  alog
  Threads::Threads
)

# =====================================================
# ROS_CAN dispatcher + business interfaces
# =====================================================
add_library(ros_can SHARED
  src/ros_can_bridge.cpp
  src/chassis_can_interface.cpp
  src/radar_can_interface.cpp
)

target_include_directories(ros_can PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>
)

target_compile_features(ros_can PUBLIC cxx_std_14)

ament_target_dependencies(ros_can
  rclcpp
  std_msgs
  geometry_msgs
  nav_msgs
  tf2
  tf2_ros
  tf2_geometry_msgs
)

target_link_libraries(ros_can
  ipc_can
  Threads::Threads
)

# =====================================================
# Executable
# =====================================================
add_executable(interface_node
  src/interface_node.cpp
)

ament_target_dependencies(interface_node
  rclcpp
  std_msgs
)

target_link_libraries(interface_node
  ros_can
  Threads::Threads
)

add_executable(cmd_vel_test
  src/cmd_vel_test.cpp
)

ament_target_dependencies(cmd_vel_test
  rclcpp
  geometry_msgs
)
# =====================================================
# Install targets
# =====================================================
install(TARGETS
  ipc_can
  ros_can
  interface_node
  cmd_vel_test
  EXPORT export_${PROJECT_NAME}
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION lib/${PROJECT_NAME}
)

install(DIRECTORY
  include/
  DESTINATION include
)

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/launch")
  install(DIRECTORY
    launch/
    DESTINATION share/${PROJECT_NAME}/launch
  )
endif()

# =====================================================
# Install third-party libraries
# =====================================================
install(
  FILES
    lib/libhbipcfhal.so
    lib/libjsoncpp.so
    lib/libalog.so
  DESTINATION lib
)

# =====================================================
# Create SONAME symlinks
# =====================================================
install(CODE [[
  execute_process(
    COMMAND "${CMAKE_COMMAND}" -E create_symlink "libalog.so" "libalog.so.1"
    WORKING_DIRECTORY "${CMAKE_INSTALL_PREFIX}/lib"
  )
  execute_process(
    COMMAND "${CMAKE_COMMAND}" -E create_symlink "libhbipcfhal.so" "libhbipcfhal.so.1"
    WORKING_DIRECTORY "${CMAKE_INSTALL_PREFIX}/lib"
  )
]])

# =====================================================
# RPATH
# =====================================================
set(CMAKE_INSTALL_RPATH "$ORIGIN;$ORIGIN/../")
set(CMAKE_BUILD_WITH_INSTALL_RPATH FALSE)

# =====================================================
# Export
# =====================================================
ament_export_include_directories(include)
ament_export_libraries(ipc_can ros_can)
ament_export_dependencies(rclcpp 
geometry_msg
nav_msgs
tf2
tf2_ros
tf2_geometry_msgs)

ament_package()