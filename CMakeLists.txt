cmake_minimum_required(VERSION 3.16)
project(SchedulerStudio LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt5 REQUIRED COMPONENTS Widgets Charts)
find_package(Threads REQUIRED)

include_directories(include)

add_executable(gen_workload src/m1_core/gen_workload.c)
add_executable(algo_runner src/m2_algo/algo_runner.c)
add_executable(cpu_worker src/m3_balancer/cpu_worker.c)

add_executable(scheduler_studio
    include/modules.h
    src/main.cpp
    src/m1_core/m1_sim.cpp
    src/m2_algo/m2_adv.cpp
    src/m3_balancer/m3_bal.cpp
)

target_link_libraries(scheduler_studio PRIVATE
    Qt5::Widgets
    Qt5::Charts
    Threads::Threads
)
