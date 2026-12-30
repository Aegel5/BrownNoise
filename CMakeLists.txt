# CMakeList.txt : CMake project for cpp_test_test2, include source and define
# project specific logic here.
#
cmake_minimum_required (VERSION 3.17)
project(BrownNoise VERSION 1.0 LANGUAGES CXX)


set(CMAKE_CXX_SCAN_FOR_MODULES off)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE)

if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    add_compile_options("/utf-8")
    add_compile_definitions(NOMINMAX)
else()
    add_compile_options(-mssse3)	
endif()

set(target_name ${PROJECT_NAME})

add_executable (${target_name}) 
file(GLOB_RECURSE TARGET_SOURCES  src/*.cpp) 
target_sources(${target_name}  PRIVATE ${TARGET_SOURCES})
target_include_directories(${target_name} PRIVATE "extern")
file(GLOB_RECURSE lib_src "extern/flgui/flgui/*.cpp")    
target_sources (${target_name} PRIVATE ${lib_src})  
target_sources (${target_name} PRIVATE "extern/miniaudio/miniaudio.cpp")  

target_sources(${target_name} PRIVATE "extern/flgui/backends/render_flcanvas.cpp")
if(LINUX)
    add_compile_definitions(FL_EXAMPLE_USE_SDL3)
    find_package(SDL3 REQUIRED)    
    target_link_libraries(${target_name} PRIVATE SDL3::SDL3)
    target_sources(${target_name} PRIVATE "extern/flgui/backends/window_sdl3.cpp")
else() 
    target_sources(${target_name} PRIVATE "extern/flgui/backends/window_winapi.cpp")
endif()

















