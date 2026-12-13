cmake_minimum_required(VERSION 3.20)
project(arovi_electrical_api LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Drogon CONFIG REQUIRED)
find_package(OpenSSL REQUIRED COMPONENTS Crypto)
find_path(AROVI_POSTGRESQL_INCLUDE_DIR libpq-fe.h
    HINTS
        "$ENV{HOMEBREW_PREFIX}/opt/libpq/include"
        /opt/homebrew/opt/libpq/include
        /usr/local/opt/libpq/include
    PATH_SUFFIXES postgresql
    REQUIRED
)
find_library(AROVI_POSTGRESQL_LIBRARY NAMES pq libpq
    HINTS
        "$ENV{HOMEBREW_PREFIX}/opt/libpq/lib"
        /opt/homebrew/opt/libpq/lib
        /usr/local/opt/libpq/lib
    REQUIRED
)
find_path(AROVI_SQLITE_INCLUDE_DIR sqlite3.h REQUIRED)
find_library(AROVI_SQLITE_LIBRARY NAMES sqlite3 REQUIRED)

add_executable(arovi-api
    src/admin_auth.cc
    src/board_store.cc
    src/environment.cc
    src/main.cc
    src/inquiry_store.cc
    src/postgres_connection.cc
)

target_include_directories(arovi-api PRIVATE src ${AROVI_POSTGRESQL_INCLUDE_DIR})
target_link_libraries(arovi-api PRIVATE Drogon::Drogon OpenSSL::Crypto ${AROVI_POSTGRESQL_LIBRARY})

add_executable(migrate-sqlite-to-supabase
    src/environment.cc
    src/migrate_sqlite_to_postgres.cc
    src/postgres_connection.cc
)
target_include_directories(migrate-sqlite-to-supabase PRIVATE src ${AROVI_POSTGRESQL_INCLUDE_DIR} ${AROVI_SQLITE_INCLUDE_DIR})
target_link_libraries(migrate-sqlite-to-supabase PRIVATE ${AROVI_POSTGRESQL_LIBRARY} ${AROVI_SQLITE_LIBRARY})

if(APPLE)
    target_compile_options(arovi-api PRIVATE -Wall -Wextra -Wpedantic)
endif()
