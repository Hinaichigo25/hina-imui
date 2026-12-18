# A small app to copy. Build it with:  cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=gcc  and  cmake --build build
cmake_minimum_required(VERSION 3.21)
project(myapp LANGUAGES C)

include(FetchContent)
FetchContent_Declare(hina_imui
    GIT_REPOSITORY https://github.com/Hinaichigo25/hina-imui.git
    GIT_TAG v0.1.0) # the version this app uses: change it to update
FetchContent_MakeAvailable(hina_imui)

add_executable(myapp WIN32 main.c)
target_link_libraries(myapp PRIVATE hina::imui)
hina_imui_files(myapp ui) # our own layout, plus the library's fonts, icons and themes
