cmake_minimum_required(VERSION 3.14)

project(SPSCQueue)
set(CMAKE_CXX_STANDARD 23)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_CXX_FLAGS_DEBUG "-g")
set(CMAKE_CXX_FLAGS_RELEASE "-O3")

include(FetchContent)

FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
  DOWNLOAD_EXTRACT_TIMESTAMP true
)

set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

enable_testing()

add_executable( demo 
  src/demo.cpp 
  )

add_executable( LockFreeTest 
  src/SPSCQueueTest/LockFreeTest.cpp
  )

add_executable( FunctionalityTest 
  src/SPSCQueueTest/FunctionalityTest.cpp 
  )

add_executable( ConstraintTest
  src/SPSCQueueTest/ConstraintTest.cpp
  )

add_executable( Benchmark 
  src/SPSCQueueBenchmark/Benchmark.cpp
  )

target_include_directories( demo 
  PRIVATE include
  )

target_include_directories( LockFreeTest
  PRIVATE include
  )

target_include_directories( FunctionalityTest 
  PRIVATE include 
  )

target_include_directories( ConstraintTest
  PRIVATE include
  )

target_include_directories( Benchmark
  PRIVATE include
  )

target_link_libraries( FunctionalityTest
  GTest::gtest_main
  )

target_link_libraries( ConstraintTest
  GTest::gtest_main
  )
  
include(GoogleTest)
gtest_discover_tests( FunctionalityTest )
gtest_discover_tests( ConstraintTest )
