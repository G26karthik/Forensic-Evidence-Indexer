cmake_minimum_required(VERSION 3.16)
project(ForensicEvidenceIndexer LANGUAGES C CXX)

set(CMAKE_C_STANDARD 17)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(fei_core
  src/duplicate_spool.cpp
  src/hash_engine.cpp
  src/indexer.cpp
  src/report_writer.cpp
)
target_include_directories(fei_core PUBLIC include)

if(WIN32)
  target_link_libraries(fei_core PRIVATE bcrypt)
else()
  find_package(Threads REQUIRED)
  find_package(OpenSSL REQUIRED)
  target_sources(fei_core PRIVATE src/posix_metadata.c)
  target_link_libraries(fei_core PRIVATE Threads::Threads OpenSSL::Crypto)
endif()

if(MSVC)
  target_compile_options(fei_core PRIVATE /W4 /permissive- /EHsc)
else()
  target_compile_options(fei_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(evidence_indexer src/main.cpp)
target_link_libraries(evidence_indexer PRIVATE fei_core)
if(MSVC)
  target_compile_options(evidence_indexer PRIVATE /EHsc)
endif()

include(CTest)
if(BUILD_TESTING)
  add_executable(fei_self_test tests/self_test.cpp)
  target_link_libraries(fei_self_test PRIVATE fei_core)
  add_executable(fei_hash_test tests/hash_test.cpp)
  target_link_libraries(fei_hash_test PRIVATE fei_core)
  add_executable(fei_queue_test tests/queue_test.cpp)
  target_link_libraries(fei_queue_test PRIVATE fei_core)
  if(MSVC)
    target_compile_options(fei_self_test PRIVATE /EHsc)
    target_compile_options(fei_hash_test PRIVATE /EHsc)
    target_compile_options(fei_queue_test PRIVATE /EHsc)
  endif()
  add_test(NAME evidence_indexer_self_test COMMAND fei_self_test)
  add_test(NAME hash_engine_test COMMAND fei_hash_test)
  add_test(NAME blocking_queue_test COMMAND fei_queue_test)
endif()
