cmake_minimum_required(VERSION 3.20)
project(arovi_electrical_api LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Drogon CONFIG REQUIRED)
find_package(OpenSSL REQUIRED COMPONENTS Crypto)
find_path(AROVI_SQLITE_INCLUDE_DIR sqlite3.h REQUIRED)
find_library(AROVI_SQLITE_LIBRARY NAMES sqlite3 REQUIRED)

add_executable(arovi-api
    src/admin_auth.cc
    src/board_store.cc
    src/main.cc
    src/inquiry_store.cc
)

target_include_directories(arovi-api PRIVATE src ${AROVI_SQLITE_INCLUDE_DIR})
target_link_libraries(arovi-api PRIVATE Drogon::Drogon OpenSSL::Crypto ${AROVI_SQLITE_LIBRARY})

if(APPLE)
    target_compile_options(arovi-api PRIVATE -Wall -Wextra -Wpedantic)
endif()
