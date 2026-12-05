cmake_minimum_required(VERSION 3.21)
project(asyncfifo_verification LANGUAGES CXX)

include(CTest)

include(cmake/AsyncFifoTestDependencies.cmake)

add_executable(asyncfifo_testbench asyncfifo_testbench.cpp)
set_target_properties(asyncfifo_testbench PROPERTIES
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
target_include_directories(asyncfifo_testbench PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../src")
target_link_libraries(asyncfifo_testbench PRIVATE asyncfifo_test_dependencies)

if(BUILD_TESTING)
    include(cmake/AsyncFifoTests.cmake)
    asyncfifo_add_tests(asyncfifo_testbench)
endif()
