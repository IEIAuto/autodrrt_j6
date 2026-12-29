cmake_minimum_required(VERSION 3.8)
project(lidar_sync)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# find dependencies
find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)

add_executable(lidar_time_printer_node src/lidar_time_printer.cpp)
ament_target_dependencies(lidar_time_printer_node rclcpp sensor_msgs)

add_executable(lidar_timestamp_probe src/lidar_timestamp_probe.cpp)
ament_target_dependencies(lidar_timestamp_probe rclcpp sensor_msgs)

add_executable(camera_lidar_phase_checker src/camera_lidar_phase_checker.cpp)
ament_target_dependencies(camera_lidar_phase_checker rclcpp sensor_msgs)

add_executable(camera_lidar_phase_checker_ src/camera_lidar_phase_checker_.cpp)
ament_target_dependencies(camera_lidar_phase_checker_ rclcpp sensor_msgs)

install(TARGETS
  lidar_time_printer_node
  lidar_timestamp_probe
  camera_lidar_phase_checker
  camera_lidar_phase_checker_
  DESTINATION lib/${PROJECT_NAME}
)


if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  # the following line skips the linter which checks for copyrights
  # comment the line when a copyright and license is added to all source files
  set(ament_cmake_copyright_FOUND TRUE)
  # the following line skips cpplint (only works in a git repo)
  # comment the line when this package is in a git repo and when
  # a copyright and license is added to all source files
  set(ament_cmake_cpplint_FOUND TRUE)
  ament_lint_auto_find_test_dependencies()
endif()

ament_package()
