cmake_minimum_required(VERSION 3.16)
project(interpreter CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_executable(interpreter src/main.cpp)

# Windows has a small default stack; give recursion more room.
if(MSVC)
  target_link_options(interpreter PRIVATE /STACK:16777216)
elseif(MINGW)
  target_link_options(interpreter PRIVATE -Wl,--stack,16777216)
endif()
