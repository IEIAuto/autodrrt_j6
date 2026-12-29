source ./install/local_setup.bash
export RMW_IMPLEMENTATION=rmw_cyclonedds_cpp
export CYCLONEDDS_URI='<CycloneDDS><Domain><General><NetworkInterfaceAddress>eth1</NetworkInterfaceAddress></General></Domain></CycloneDDS>'
RMW_IMPLEMENTATION=rmw_cyclonedds_cpp ros2 launch autoware_launch logging_simulator.launch.xml map_path:=./autoware_map/sample-map-rosbag vehicle_model:=sample_vehicle sensor_model:=sample_sensor_kit | tee log.txt
