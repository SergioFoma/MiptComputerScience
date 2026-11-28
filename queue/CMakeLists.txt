cmake_minimum_required(VERSION 3.11)

project(IPC_QUEUE)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_FLAGS "-Wall -Werror")

# dispatcher
add_executable(dispatcher)
target_sources(dispatcher PRIVATE dispatcher.c)
target_include_directories(dispatcher PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

find_package(Threads REQUIRED)
add_executable(client)
target_sources(client PRIVATE client.c)
target_include_directories(client PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(client PRIVATE Threads::Threads)

