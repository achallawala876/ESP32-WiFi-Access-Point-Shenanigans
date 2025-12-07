cmake_minimum_required(VERSION 3.8) # cpp only exists in cmake from 3.8, saves headache later
set(CMAKE_CXX_STANDARD 17) # Keep in mind a lot of language features from Simon are C++17, and your vscode parser might be C++98

set(EXTRA_COMPONENT_DIRS core application) # tells cmake that you need to look for these folders alongside regular

include($ENV{IDF_PATH}/tools/cmake/project.cmake) # from idf env variable

project(ESP32_CPP_DEV) # project name