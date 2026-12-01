# Builds a small app against an extracted release SDK, the way a user would.
# The release workflow configures it with -DCMAKE_PREFIX_PATH=<sdk dir>; a
# missing header, library or system dependency fails the configure or link.
cmake_minimum_required(VERSION 3.23)
project(ccompose_sdk_consumer C)

find_package(ccompose REQUIRED CONFIG)

add_executable(sdk_consumer main.c)
target_link_libraries(sdk_consumer PRIVATE ccompose::ccompose)
set_target_properties(sdk_consumer PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
