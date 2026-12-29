SRC_HOST_DIR := /opt
TOOLCHAIN_NAME_64 := gcc-ubuntu-11.4.0-hobot-x86_64-aarch64-linux-gnu

CFLAGS := -O2 -g
VPATH += ./src
CROSS_COMPILE = aarch64-linux-gnu-gcc-11
INC = -I../../include

SOURCES := $(foreach dir,$(VPATH),$(wildcard $(dir)/*))
SRCS = $(filter %.c,$(SOURCES))

LDFLAGS += -L../../lib
LDFLAGS += -Wl,-rpath-link=../../lib
LDFLAGS += -Wl,-rpath-link=${SRC_HOST_DIR}/${TOOLCHAIN_NAME_64}/usr/aarch64-linux-gnu/lib
LIBS += -lcam -lvio -lgdcbin -lvpf -lvio_client -lhbmem -lalog -lpthread -ldl -lm -lcjson

TARGET = ./stitch_sample

OBJS = $(SRCS:.c=.o)
%.o:%.c
	$(CROSS_COMPILE) $(CFLAGS) $(INC)  -o $@ -c $<

.PHONY: all all_32 clean

all all_32:$(TARGET)
$(TARGET): $(OBJS)
	$(CROSS_COMPILE) $(LDFLAGS) $(OBJS) $(LIBS)  -o $@
	rm -rf $(OBJS)

clean:
	rm -rf $(TARGET) $(OBJS)
