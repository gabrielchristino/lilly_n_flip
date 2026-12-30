cmake_minimum_required(VERSION 3.22)
project(lillyflip C)
set(GBA ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../gba)
if(NOT EXISTS ${GBA}/build/assets.c)      # sons e paleta, gerados por gen.py
    find_package(Python3 REQUIRED)
    file(MAKE_DIRECTORY ${GBA}/build)
    execute_process(COMMAND ${Python3_EXECUTABLE} gen.py WORKING_DIRECTORY ${GBA} COMMAND_ERROR_IS_FATAL ANY)
endif()
add_library(lillyflip SHARED jni.c port.c ${GBA}/video.c ${GBA}/build/assets.c)
target_include_directories(lillyflip PRIVATE ${GBA})
target_compile_definitions(lillyflip PRIVATE PORT)
# char sem sinal e aliasing livre, como na versao de GBA
target_compile_options(lillyflip PRIVATE -O2 -Wall -funsigned-char -fno-strict-aliasing -Wno-pointer-to-int-cast)
target_link_options(lillyflip PRIVATE -Wl,-z,max-page-size=16384)
