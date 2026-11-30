# inkstand on an ESP32-S3: the component built with inkwell and inkcell under it, and a program
# that exercises the half that does not need a panel - fields and their text, a toast's queue, a
# most-recently-used list - and the control socket refusing. CI builds it; flashed to a board it
# prints "inkstand esp-idf: N checks, 0 failed".
#
#   . $IDF_PATH/export.sh
#   idf.py set-target esp32s3 build
#   idf.py -p <port> flash monitor
cmake_minimum_required(VERSION 3.16)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(inkstand-esp-idf-check)
