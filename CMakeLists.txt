cmake_minimum_required(VERSION 3.15)
project(DistributedCacheSystem VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/W4 /WX-)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS NOMINMAX)
else()
    add_compile_options(-Wall -Wextra -Wpedantic -pthread)
    set(CMAKE_CXX_FLAGS_DEBUG "-g -O0")
    set(CMAKE_CXX_FLAGS_RELEASE "-O3 -DNDEBUG")
endif()

set(INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/include)
set(SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src)

set(HEADERS
    ${INCLUDE_DIR}/common.h
    ${INCLUDE_DIR}/cache_interface.h
    ${INCLUDE_DIR}/lru_cache.h
    ${INCLUDE_DIR}/lfu_cache.h
    ${INCLUDE_DIR}/thread_safe_cache.h
    ${INCLUDE_DIR}/persistence.h
    ${INCLUDE_DIR}/auth_manager.h
    ${INCLUDE_DIR}/network.h
    ${INCLUDE_DIR}/cluster_manager.h
    ${INCLUDE_DIR}/monitor.h
    ${INCLUDE_DIR}/config.h
    ${INCLUDE_DIR}/cache_server.h
)

set(SOURCES
    ${SRC_DIR}/lru_cache.cpp
    ${SRC_DIR}/lfu_cache.cpp
    ${SRC_DIR}/thread_safe_cache.cpp
    ${SRC_DIR}/persistence.cpp
    ${SRC_DIR}/auth_manager.cpp
    ${SRC_DIR}/network.cpp
    ${SRC_DIR}/cluster_manager.cpp
    ${SRC_DIR}/monitor.cpp
    ${SRC_DIR}/config.cpp
    ${SRC_DIR}/cache_server.cpp
)

add_library(dcache_lib STATIC ${SOURCES} ${HEADERS})
target_include_directories(dcache_lib PUBLIC ${INCLUDE_DIR})

if(WIN32)
    target_link_libraries(dcache_lib PUBLIC ws2_32)
else()
    find_package(Threads REQUIRED)
    target_link_libraries(dcache_lib PUBLIC Threads::Threads)
endif()

add_executable(dcache ${SRC_DIR}/main.cpp)
target_link_libraries(dcache PRIVATE dcache_lib)

option(BUILD_TESTS "Build test programs" ON)
if(BUILD_TESTS)
    enable_testing()
    
    add_executable(test_lru_cache ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_lru_cache.cpp)
    target_link_libraries(test_lru_cache PRIVATE dcache_lib)
    add_test(NAME LRUCacheTest COMMAND test_lru_cache)
    
    add_executable(test_lfu_cache ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_lfu_cache.cpp)
    target_link_libraries(test_lfu_cache PRIVATE dcache_lib)
    add_test(NAME LFUCacheTest COMMAND test_lfu_cache)
    
    add_executable(test_thread_safe ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_thread_safe.cpp)
    target_link_libraries(test_thread_safe PRIVATE dcache_lib)
    add_test(NAME ThreadSafeTest COMMAND test_thread_safe)
    
    add_executable(test_persistence ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_persistence.cpp)
    target_link_libraries(test_persistence PRIVATE dcache_lib)
    add_test(NAME PersistenceTest COMMAND test_persistence)
    
    add_executable(test_auth ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_auth.cpp)
    target_link_libraries(test_auth PRIVATE dcache_lib)
    add_test(NAME AuthTest COMMAND test_auth)
    
    add_executable(test_server ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_server.cpp)
    target_link_libraries(test_server PRIVATE dcache_lib)
    add_test(NAME ServerTest COMMAND test_server)
endif()

option(BUILD_EXAMPLES "Build example programs" ON)
if(BUILD_EXAMPLES)
    add_executable(example_basic ${CMAKE_CURRENT_SOURCE_DIR}/examples/example_basic.cpp)
    target_link_libraries(example_basic PRIVATE dcache_lib)
    
    add_executable(example_cluster ${CMAKE_CURRENT_SOURCE_DIR}/examples/example_cluster.cpp)
    target_link_libraries(example_cluster PRIVATE dcache_lib)
    
    add_executable(example_concurrent ${CMAKE_CURRENT_SOURCE_DIR}/examples/example_concurrent.cpp)
    target_link_libraries(example_concurrent PRIVATE dcache_lib)
endif()

install(TARGETS dcache dcache_lib
    RUNTIME DESTINATION bin
    LIBRARY DESTINATION lib
    ARCHIVE DESTINATION lib
)

install(DIRECTORY ${INCLUDE_DIR}/ DESTINATION include
    FILES_MATCHING PATTERN "*.h"
)

message(STATUS "================================================")
message(STATUS "Distributed Cache System v${PROJECT_VERSION}")
message(STATUS "================================================")
message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "C++ Standard: ${CMAKE_CXX_STANDARD}")
message(STATUS "Compiler: ${CMAKE_CXX_COMPILER_ID}")
message(STATUS "Build tests: ${BUILD_TESTS}")
message(STATUS "Build examples: ${BUILD_EXAMPLES}")
message(STATUS "================================================")
