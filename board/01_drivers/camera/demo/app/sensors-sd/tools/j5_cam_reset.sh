#!/bin/bash

echo "start reset camera and deserials"

# camera power off
echo 0 > /sys/class/tz_gpio/gpio_poc1_en/value
sleep 0.1
i2ctransfer  -f -y 4 w3@0x29 0x00 0x10 0x10
sleep 0.1
echo 0 > /sys/class/tz_gpio/gpio_poc3_en/value

sleep 0.5

#camera power on
echo 1 > /sys/class/tz_gpio/gpio_poc1_en/value
sleep 0.1
i2ctransfer  -f -y 4 w3@0x29 0x00 0x10 0x1f
sleep 0.1
echo 1 > /sys/class/tz_gpio/gpio_poc3_en/value

sleep 0.5

# reset deserials
i2ctransfer  -f -y 0 w3@0x4a 0x00 0x10 0x80
sleep 0.1
i2ctransfer  -f -y 1 w3@0x4a 0x00 0x10 0x80
sleep 0.1
i2ctransfer  -f -y 2 w3@0x2d 0x00 0x13 0x40
sleep 0.1
i2ctransfer  -f -y 3 w3@0x2d 0x00 0x13 0x40

echo "reset camera and deserials ok"


