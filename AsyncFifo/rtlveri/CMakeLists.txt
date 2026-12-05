cmake_minimum_required(VERSION 3.21)
project(asyncfifo_rtl_verification LANGUAGES CXX)

include(CTest)
include(../cveri/cmake/AsyncFifoTestDependencies.cmake)

find_program(VERILATOR_EXECUTABLE verilator REQUIRED)
get_filename_component(verilator_bin "${VERILATOR_EXECUTABLE}" DIRECTORY)
execute_process(COMMAND "${VERILATOR_EXECUTABLE}" -getenv VERILATOR_ROOT
    OUTPUT_VARIABLE verilator_package_dir OUTPUT_STRIP_TRAILING_WHITESPACE
    COMMAND_ERROR_IS_FATAL ANY)
set(verilator_ROOT "${verilator_package_dir}")
find_package(verilator CONFIG REQUIRED HINTS "${verilator_package_dir}")

add_executable(asyncfifo_rtl_testbench ../cveri/asyncfifo_testbench.cpp)
set_target_properties(asyncfifo_rtl_testbench PROPERTIES
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
target_include_directories(asyncfifo_rtl_testbench PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_definitions(asyncfifo_rtl_testbench PRIVATE ASYNCFIFO_RTL)
target_link_libraries(asyncfifo_rtl_testbench PRIVATE asyncfifo_test_dependencies)

set(rtl_dir "${CMAKE_CURRENT_SOURCE_DIR}/../rtl")
verilate(asyncfifo_rtl_testbench SYSTEMC TOP_MODULE asyncfifo_top PREFIX Vasyncfifo_top
    SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/asyncfifo_top.sv"
        "${rtl_dir}/AsyncFifo.sv"
    VERILATOR_ARGS --assert --coverage-line --coverage-expr --coverage-toggle)

if(BUILD_TESTING)
    find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
    find_program(VERILATOR_COVERAGE_EXECUTABLE verilator_coverage HINTS "${verilator_bin}" REQUIRED)
    configure_file(CTestCustom.cmake CTestCustom.cmake COPYONLY)
    include(../cveri/cmake/AsyncFifoTests.cmake)
    asyncfifo_add_tests(asyncfifo_rtl_testbench)
    get_property(test_names DIRECTORY PROPERTY TESTS)
    set(report_dir "${CMAKE_CURRENT_BINARY_DIR}/coverage")
    set(run_outputs "${report_dir}/REPORT.md")
    foreach(test_name IN LISTS test_names)
        set(test_dir "${report_dir}/${test_name}")
        file(MAKE_DIRECTORY "${test_dir}")
        list(APPEND run_outputs "${test_dir}/coverage.dat" "${test_dir}/functional.csv")
        set_tests_properties("${test_name}" PROPERTIES WORKING_DIRECTORY "${test_dir}")
    endforeach()

    add_custom_target(check
        COMMAND "${CMAKE_COMMAND}" -E rm -f ${run_outputs}
        COMMAND "${CMAKE_COMMAND}" -E rm -rf "${report_dir}/annotated"
        COMMAND "${CMAKE_CTEST_COMMAND}" --output-on-failure --output-junit "${report_dir}/ctest.xml"
            -C "$<CONFIG>"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/coverage_report.py"
            "${VERILATOR_COVERAGE_EXECUTABLE}" "${report_dir}" ${test_names}
        DEPENDS asyncfifo_rtl_testbench
        VERBATIM)
endif()
