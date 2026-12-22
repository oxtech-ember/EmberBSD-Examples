cmake_minimum_required(VERSION 3.20)
project(h264_latency LANGUAGES C)
include(GNUInstallDirs)
find_package(PkgConfig REQUIRED)
find_package(Threads REQUIRED)
pkg_check_modules(AV REQUIRED IMPORTED_TARGET libavformat libavcodec libavutil libswscale libdrm)
add_executable(h264-receive receive.c rtp.c display.c pace.c)
target_compile_features(h264-receive PRIVATE c_std_11)
target_compile_options(h264-receive PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
target_link_libraries(h264-receive PRIVATE PkgConfig::AV Threads::Threads m)
set_target_properties(h264-receive PROPERTIES
  INSTALL_RPATH "${CMAKE_INSTALL_PREFIX}/lib;${CMAKE_INSTALL_PREFIX}/lib/ffmpeg9;${CMAKE_INSTALL_PREFIX}/gcc16/lib")
install(TARGETS h264-receive RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

option(H264_GLES "Convert YUV in a GLES 3 shader on a GBM render node" OFF)
if(H264_GLES)
  pkg_check_modules(GLES REQUIRED IMPORTED_TARGET egl gbm glesv2)
  target_sources(h264-receive PRIVATE gles.c)
  target_compile_definitions(h264-receive PRIVATE H264_GLES)
  target_link_libraries(h264-receive PRIVATE PkgConfig::GLES)
endif()

option(H264_QT "Build a full-screen Qt receiver for a Wayland compositor" OFF)
if(H264_QT)
  enable_language(CXX)
  find_package(Qt6 6.12 REQUIRED COMPONENTS Gui GuiPrivate)
  find_program(WAYLAND_SCANNER wayland-scanner REQUIRED)
  pkg_check_modules(WAYLAND REQUIRED IMPORTED_TARGET wayland-client libdrm)
  pkg_get_variable(WAYLAND_PROTOCOLS wayland-protocols pkgdatadir)
  set(protocols)
  foreach(protocol presentation-time linux-dmabuf-v1 viewporter
      single-pixel-buffer-v1 color-representation-v1)
    string(REGEX REPLACE "-v1$" "" directory ${protocol})
    file(GLOB xml ${WAYLAND_PROTOCOLS}/*/${directory}/${protocol}.xml)
    add_custom_command(
      OUTPUT ${protocol}.c ${protocol}-client-protocol.h
      COMMAND ${WAYLAND_SCANNER} private-code ${xml} ${protocol}.c
      COMMAND ${WAYLAND_SCANNER} client-header ${xml} ${protocol}-client-protocol.h
      DEPENDS ${xml} VERBATIM)
    list(APPEND protocols ${protocol}.c ${protocol}-client-protocol.h)
  endforeach()
  add_executable(h264-qt qt.cpp receive.c rtp.c pace.c ${protocols})
  target_compile_features(h264-qt PRIVATE c_std_11 cxx_std_20)
  # qt.cpp owns main() and runs the receiver in a thread.
  target_compile_definitions(h264-qt PRIVATE
    $<$<COMPILE_LANGUAGE:C>:main=receiver_main>)
  target_include_directories(h264-qt PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
  target_link_libraries(h264-qt PRIVATE
    Qt6::Gui Qt6::GuiPrivate PkgConfig::AV PkgConfig::WAYLAND Threads::Threads m)
  set_target_properties(h264-qt PROPERTIES INSTALL_RPATH
    "${CMAKE_INSTALL_PREFIX}/qt6/lib;${CMAKE_INSTALL_PREFIX}/lib;${CMAKE_INSTALL_PREFIX}/lib/ffmpeg9;${CMAKE_INSTALL_PREFIX}/llvm/lib;${CMAKE_INSTALL_PREFIX}/gcc16/lib")
  install(TARGETS h264-qt RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()
