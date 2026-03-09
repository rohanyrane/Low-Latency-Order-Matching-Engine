cmake_minimum_required(VERSION 3.16)

project(LowLatencyMatchingEngine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(ENABLE_WARNINGS_AS_ERRORS "Treat warnings as errors" ON)

if(MSVC)
  add_compile_options(/W4)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
  if(ENABLE_WARNINGS_AS_ERRORS)
    add_compile_options(-Werror)
  endif()
endif()

add_library(matching_engine_lib
    src/order.hpp
    src/order_book.hpp
    src/matching_engine.hpp
    src/validation.hpp
    src/cost_model.hpp
    src/thread_safe_queue.hpp
)

target_include_directories(matching_engine_lib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

add_executable(matching_engine_app
    src/main.cpp
)

target_link_libraries(matching_engine_app PRIVATE matching_engine_lib)

