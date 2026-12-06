cmake_minimum_required(VERSION 3.16)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# The version the Tab5 reports and compares with the server's manifest (a short git commit from dev-flash.sh or publish-firmware.sh).
if(DEFINED ENV{PADDY_FW_VERSION} AND NOT "$ENV{PADDY_FW_VERSION}" STREQUAL "")
  set(PROJECT_VER "$ENV{PADDY_FW_VERSION}")
endif()
project(paddy_tab5)
