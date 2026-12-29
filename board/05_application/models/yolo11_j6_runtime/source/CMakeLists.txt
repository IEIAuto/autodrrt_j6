cmake_minimum_required(VERSION 3.0)

include_directories(
    ${DEPS_ROOT}/ucp/include
    ${DEPS_ROOT}/hlog/include
    ${DEPS_ROOT}/fmt/include
    ${DEPS_ROOT}/gflags/include
    ${DEPS_ROOT}/opencv/include)

link_directories(
    ${DEPS_ROOT}/ucp/lib
    ${DEPS_ROOT}/hlog/lib
    ${DEPS_ROOT}/fmt/lib
    ${DEPS_ROOT}/gflags/lib
    ${DEPS_ROOT}/opencv/lib)

if(${arch} STREQUAL "x86")
    set(YOLO11_TARGET run_yolo11_x86)
else()
    set(YOLO11_TARGET run_yolo11)
endif()

add_executable(${YOLO11_TARGET} src/main.cc)
if(${arch} STREQUAL "x86")
    set_target_properties(${YOLO11_TARGET} PROPERTIES COMPILE_FLAGS "-fno-PIE" LINK_FLAGS "-no-pie")
endif()
target_link_libraries(${YOLO11_TARGET} dnn hbucp hbvp gflags hlog fmt opencv_world ${os_base_lib})

install(TARGETS ${YOLO11_TARGET} DESTINATION ${RELEASE_BIN_DIR})
