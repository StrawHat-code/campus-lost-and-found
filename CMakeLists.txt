
cmake_minimum_required(VERSION 3.16)

project(CampusLostAndFound VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)
find_package(PostgreSQL REQUIRED)

set(LF_WARNINGS -Wall -Wextra -Wpedantic)

add_library(lf_core STATIC
    backend/Item.cpp
    backend/validation.cpp
    backend/storage.cpp
    backend/static_files.cpp
)

target_include_directories(lf_core PUBLIC backend)

target_link_libraries(lf_core PUBLIC PostgreSQL::PostgreSQL)

target_compile_options(lf_core PRIVATE ${LF_WARNINGS})

add_executable(campus_lost_found_server
    backend/main.cpp
    backend/api.cpp
)

target_include_directories(campus_lost_found_server PRIVATE third_party)

target_link_libraries(campus_lost_found_server PRIVATE lf_core Threads::Threads)

target_compile_options(campus_lost_found_server PRIVATE ${LF_WARNINGS})

enable_testing()

add_executable(backend_tests tests/test_backend.cpp)

target_link_libraries(backend_tests PRIVATE lf_core)

target_compile_options(backend_tests PRIVATE ${LF_WARNINGS})

add_test(NAME backend_unit_tests COMMAND backend_tests)
