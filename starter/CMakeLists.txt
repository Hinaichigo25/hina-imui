# A small app to copy. Build it with:  cmake -S . -B build  and  cmake --build build
# (with MinGW, add -G Ninja -DCMAKE_C_COMPILER=gcc to the first)
cmake_minimum_required(VERSION 3.21)
project(myapp LANGUAGES C)

include(FetchContent)
FetchContent_Declare(hina_imui
    GIT_REPOSITORY https://github.com/Hinaichigo25/hina-imui.git
    GIT_TAG v0.5.3) # the version this app uses: change it to update
FetchContent_MakeAvailable(hina_imui)

add_executable(myapp WIN32 main.c)
target_link_libraries(myapp PRIVATE hina::imui)
if(MSVC)
    target_link_options(myapp PRIVATE /ENTRY:mainCRTStartup) # a window app that starts at main, not WinMain
endif()
hina_imui_files(myapp ui) # the library's fonts, icons and themes, plus your own from a folder "ui" here if you make one
