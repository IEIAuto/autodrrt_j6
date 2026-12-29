#!/bin/sh
kill -9 $(pidof dsp_relay_server)
echo stop > /sys/class/remoteproc/remoteproc1/state
echo stop > /sys/class/remoteproc/remoteproc2/state
