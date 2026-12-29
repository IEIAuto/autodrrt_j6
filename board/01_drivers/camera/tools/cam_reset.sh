#!/bin/bash
#b24cf85
gpio_cam_rx0=480
gpio_des_rx0=477
gpio_cam_rx1=481
gpio_des_rx1=479
gpio_cam_rx4=439
gpio_des_rx4=443

enable_gpio() {
    if [ -d "/sys/class/gpio/gpio$1" ]; then
        echo "GPIO $1 already exists."
    else
        # 尝试导出GPIO
        echo "$1" > /sys/class/gpio/export
    fi

    echo out > /sys/class/gpio/gpio$1/direction

    echo 0 > /sys/class/gpio/gpio$1/value
    sleep 0.1
    echo 1 > /sys/class/gpio/gpio$1/value
    sleep 0.1
}

enable_gpio $gpio_cam_rx0
enable_gpio $gpio_des_rx0
enable_gpio $gpio_cam_rx1
enable_gpio $gpio_des_rx1
enable_gpio $gpio_cam_rx4
enable_gpio $gpio_des_rx4
modprobe i2c-mux-pca954x
