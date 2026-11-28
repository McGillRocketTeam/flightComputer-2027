cmake_minimum_required(VERSION 3.20)
project(lis2mdl_tests C CXX)
enable_testing()
set(MODULES "${CMAKE_CURRENT_SOURCE_DIR}/../../modules")

# No STM32 define here: that is what keeps the HAL block in LIS2MDLapi.cpp out
# of the build so the rest of the file can link against the software bus.
add_executable(lis2mdl_test lis2mdl_test.cpp
    "${MODULES}/sensors/LIS2MDLapi.cpp"
    "${MODULES}/sensors/LIS2MDL/MRT_LIS2MDL.c"
    "${MODULES}/sensors/LIS2MDL/lis2mdl_reg.c")
target_include_directories(lis2mdl_test PRIVATE
    "${MODULES}" "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(lis2mdl_test PRIVATE cxx_std_11 c_std_11)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(lis2mdl_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME lis2mdl_test COMMAND lis2mdl_test)
