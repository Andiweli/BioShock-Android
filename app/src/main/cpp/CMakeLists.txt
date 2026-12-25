cmake_minimum_required(VERSION 3.22)
project(bsi C CXX ASM)
add_library(bsi SHARED main.cpp loader.cpp patches.cpp eh.cpp objc.cpp apple.cpp foundation.cpp ui.cpp sys.cpp sys2.cpp gl.cpp pvrtc.cpp dxt.cpp audio.cpp import.cpp lowmem.cpp ahead.cpp arch.S)
target_compile_options(bsi PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-std=c++17 -fno-exceptions -fno-rtti -Wall -Wno-unused-function -Wno-unused-variable -Wno-unused-lambda-capture -Wno-format-security -O2>)
# iOS code treats r9 as scratch, Android keeps it: our code never holds anything in r9
target_compile_options(bsi PRIVATE -ffixed-r9 -marm)
target_link_options(bsi PRIVATE -Wl,-z,max-page-size=16384 -Wl,--no-undefined)
target_link_libraries(bsi android log EGL GLESv2 OpenSLES dl m z)
