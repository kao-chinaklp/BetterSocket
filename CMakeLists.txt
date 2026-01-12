cmake_minimum_required(VERSION 4.0)
project(BetterSocket)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)
set(EXPORT_COMPILE_COMMANDS ON)

file(GLOB SOURCES "source/*.cpp")
link_directories(${CMAKE_SOURCE_DIR}/lib)

set(CMAKE_AR gcc-ar)
set(CMAKE_EXE_LINKER_FLAGS ${CMAKE_EXE_LINKER_FLAGS})

add_executable(BetterSocket ${SOURCES} main.cpp)

target_include_directories(BetterSocket PRIVATE ${CMAKE_SOURCE_DIR}/include)
target_link_libraries(BetterSocket PRIVATE MyThreadPool ws2_32)

# Main configurations
if (CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_definitions(BetterSocket PRIVATE DEBUG)
    set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -O0 -g3")
else()
    target_compile_definitions(BetterSocket PRIVATE NDEBUG)
    set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -O2 -s -flto")
endif()