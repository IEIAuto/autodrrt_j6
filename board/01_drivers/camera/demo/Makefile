SRC_HOST_DIR := /opt
# TOOLCHAIN_NAME_64 := gcc-ubuntu-9.3.0-2020.03-x86_64-aarch64-linux-gnu
TOOLCHAIN_NAME_64 := gcc-ubuntu-11.4.0-hobot-x86_64-aarch64-linux-gnu

CFLAGS := -O2 -g
VPATH += ./source
CROSS_COMPILE = aarch64-linux-gnu-g++-11
INC = -I./include

SOURCES := $(foreach dir,$(VPATH),$(wildcard $(dir)/*))
SRCS = $(filter %.cpp,$(SOURCES))

LDFLAGS += -L./lib
LDFLAGS += -Wl,-rpath-link=./lib
LDFLAGS += -Wl,-rpath-link=${SRC_HOST_DIR}/${TOOLCHAIN_NAME_64}/usr/aarch64-linux-gnu/lib
LIBS += -lcam -lvio -lgdcbin -lvpf -lvio_client -lhbmem -lalog -lpthread -ldl -lm -lcjson -lapa_converter -ltztek_camera -lmultimedia -lopencv_world -lgdc_bin_generator

TARGET = ./camera_demo_j6
## support list
SUPPORT_JPEGENC=y
SUPPORT_RTSPS=n
SUPPORT_GDC=n
SUPPORT_GETPARM=n

# not support
SUPPORT_ROS2=n
SUPPORT_SAVEISPRAWDATA=n
SUPPORT_IDU=n
SUPPORT_STITCH=n
SUPPORT_DIAG_INJECT=n

ifeq ($(SUPPORT_JPEGENC),y)
CFLAGS += -DSUPPORT_JPEGENC
LIBS += -ljpegenc -lmultimedia -lhbmem -lopencv_world -lgdc_bin_generator
LDFLAGS += -Wl,-rpath-link=./lib
TARGET = jpegenc_demo
endif

ifeq ($(SUPPORT_RTSPS),y)
CFLAGS += -DSUPPORT_RTSPS
LIBS += -lvideoenc -lrtppay -lrtsps -lopencv_world -lgdc_bin_generator
TARGET = rtsps_demo
endif

ifeq ($(SUPPORT_GDC),y)
CFLAGS += -DSUPPORT_GDC
endif

ifeq ($(SUPPORT_GETPARM),y)
CFLAGS += -DSUPPORT_GETPARM
TARGET = getparm_demo
endif

ifeq ($(SUPPORT_DIAG_INJECT),y)
CFLAGS += -DSUPPORT_DIAG_INJECT
TARGET = diag_inject_demo
endif

ifeq ($(SUPPORT_SAVEISPRAWDATA),y)
CFLAGS += -DSUPPORT_SAVEISPRAWDATA
TARGET = save_rawdata
endif

ifeq ($(SUPPORT_STITCH),y)
CFLAGS += -DSUPPORT_STITCH
LIBS += -lconvert_assistant -lopencv_world
TARGET = stitch_demo
endif

ifeq ($(SUPPORT_IDU),y)
CFLAGS += -DSUPPORT_IDU
LIBS += -lidu
endif

ifeq ($(SUPPORT_ROS2),y)
CFLAGS += -DSUPPORT_ROS2
LIBS += -lrclcpp -llibstatistics_collector -lstd_msgs__rosidl_typesupport_cpp -lrcl  -lstatistics_msgs__rosidl_typesupport_cpp  -lrcutils 
LIBS += -ltracetools -lrcl_yaml_param_parser  -lrcl_interfaces__rosidl_typesupport_cpp  -lrmw_implementation
LIBS += -lrmw -lrcpputils -lrosidl_typesupport_cpp -lrcl_interfaces__rosidl_typesupport_c 
LIBS += -lrcl_logging_spdlog -lrcl_interfaces__rosidl_generator_c -lrosidl_runtime_c  -lrosidl_typesupport_c -lbuiltin_interfaces__rosidl_generator_c
LIBS += -lrosgraph_msgs__rosidl_typesupport_cpp -lsensor_msgs__rosidl_typesupport_cpp
LDFLAGS +=  -L/opt/ros/humble/lib/
CFLAGS +=  -I /opt/ros/humble/include -I /opt/ros/humble/include/rclcpp/  -I/opt/ros/humble/include/rcl/ -I/opt/ros/humble/include/rcutils/ -I/opt/ros/humble/include/rmw/
CFLAGS += -I/opt/ros/humble/include/rcl_yaml_param_parser/ -I/opt/ros/humble/include/rosidl_runtime_c/ -I/opt/ros/humble/include/rosidl_typesupport_interface/
CFLAGS += -I/opt/ros/humble/include/rcpputils/ -I/opt/ros/humble/include/builtin_interfaces/ -I/opt/ros/humble/include/rosidl_runtime_cpp/
CFLAGS += -I/opt/ros/humble/include/tracetools/ -I/opt/ros/humble/include/rcl_interfaces/ -I/opt/ros/humble/include/libstatistics_collector/
CFLAGS += -I/opt/ros/humble/include/statistics_msgs/ -I/opt/ros/humble/include/sensor_msgs/ -I/opt/ros/humble/include/std_msgs/
TARGET = ros2_demo
endif

OBJS = $(SRCS:.cpp=.o)
%.o:%.cpp
	$(CROSS_COMPILE) $(CFLAGS) $(INC)  -o $@ -c $<

.PHONY: all all_32 clean

all all_32:$(TARGET)
$(TARGET): $(OBJS)
	$(CROSS_COMPILE) $(LDFLAGS) $(OBJS) $(LIBS)  -o $@
	rm -rf $(OBJS)

clean:
	rm -rf $(TARGET) $(OBJS)
