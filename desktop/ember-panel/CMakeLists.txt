# SPDX-License-Identifier: BSD-2-Clause
cmake_minimum_required(VERSION 3.20)
project(ember-panel LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)
find_path(MOSQUITTO_INCLUDE_DIR mosquitto.h REQUIRED)
find_library(MOSQUITTO_LIBRARY mosquitto REQUIRED)

add_executable(ember-panel main.cpp)
target_include_directories(ember-panel PRIVATE "${MOSQUITTO_INCLUDE_DIR}")
target_link_libraries(ember-panel PRIVATE Qt6::Widgets "${MOSQUITTO_LIBRARY}")
target_compile_definitions(ember-panel PRIVATE EMBER_PANEL_VERSION="0.1.0")

install(TARGETS ember-panel RUNTIME DESTINATION bin)
install(FILES ember-panel.desktop DESTINATION share/applications)
install(FILES ember-panel-autostart.desktop
    DESTINATION share/examples/ember-panel/autostart)
