cmake_minimum_required(VERSION 3.19)
project(edge_tts)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Boost REQUIRED COMPONENTS json url)
find_package(OpenSSL REQUIRED)
find_package(PkgConfig REQUIRED)

include_directories(include)

set(SOURCES
        src/communicate.cpp
        src/constants.cpp
        src/data_classes.cpp
        src/exceptions.cpp
        src/util.cpp
        src/submaker.cpp
        src/drm.cpp
        src/voices.cpp
        )

# Create library
add_library(edge_tts_cpp ${SOURCES})

target_link_libraries(edge_tts_cpp
#        Boost::system
        Boost::json
        Boost::url
#        Boost::beast
        OpenSSL::SSL
        OpenSSL::Crypto
        )

# Create executable
add_executable(edge_tts src/main.cpp)
target_link_libraries(edge_tts edge_tts_cpp)