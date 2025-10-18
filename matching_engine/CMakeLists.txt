
cmake_minimum_required(VERSION 3.10)

project(matching_engine)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Add the executable
add_executable(engine src/main.cpp src/matching_engine.cpp src/order_book.cpp)

# Add include directories
target_include_directories(engine PUBLIC 
    "${CMAKE_CURRENT_SOURCE_DIR}/../asio-1.36.0/include"
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party
)

target_link_libraries(engine ws2_32 wsock32)

# --- Unit Testing Setup ---
if(CMAKE_PROJECT_NAME STREQUAL PROJECT_NAME)
    enable_testing()

    include(FetchContent)
    FetchContent_Declare(
      googletest
      URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
    )
    
    # For Windows: Prevent overriding the parent project's compiler/linker settings
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)

    # Add the test executable
    add_executable(run_tests tests/test_order_book.cpp src/order_book.cpp)
    
    # Link the test executable against Google Test
    target_link_libraries(run_tests gtest_main)

    # Add include directories for the test executable
    target_include_directories(run_tests PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")

    include(GoogleTest)
    gtest_discover_tests(run_tests)
endif()
