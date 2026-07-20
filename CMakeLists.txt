cmake_minimum_required(VERSION 3.14)
project(PCGamesProject)

set(CMAKE_CXX_STANDARD 17)

add_executable(PCGames main.cpp)

if (MINGW)
  target_link_options(PCGames PRIVATE -static-libgcc -static-libstdc++ -static)
endif()
