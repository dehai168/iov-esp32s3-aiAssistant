cmake_minimum_required(VERSION 3.16)

set(EXTRA_COMPONENT_DIRS
    components
    config
)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(iov_esp32s3_ai_assistant)
