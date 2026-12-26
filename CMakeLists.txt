# hina-imui: an immediate-mode UI library for Windows desktop apps. See README.md for how a project uses it.
cmake_minimum_required(VERSION 3.21)
project(hina_imui VERSION 0.5.7 LANGUAGES C)

option(HINA_IMUI_BUILD_DEMO "Build the widget demo" ${PROJECT_IS_TOP_LEVEL})
option(HINA_IMUI_BUILD_TESTS "Build the tests" ${PROJECT_IS_TOP_LEVEL})

set(HINA_IMUI_ROOT "${CMAKE_CURRENT_LIST_DIR}" CACHE INTERNAL "Where hina-imui's own files are")

add_library(hina_imui STATIC
    src/im.h src/ui.h src/ui_int.h src/direct_c.h
    src/im.c src/ui.c src/ui_dialog.c src/ui_shell.c src/ui_draw.c src/ui_pic.c src/ui_theme.c src/ui_win.c
    src/widgets/widget.h src/widgets/list.h
    src/widgets/button.c src/widgets/checkbox.c src/widgets/chips.c src/widgets/choice.c src/widgets/common.c src/widgets/custom.c
    src/widgets/dropdown.c src/widgets/knob.c src/widgets/label.c src/widgets/list.c src/widgets/meter.c
    src/widgets/markdown.c src/widgets/number.c src/widgets/picture.c src/widgets/progress.c src/widgets/range.c src/widgets/rating.c src/widgets/slider.c
    src/widgets/chart.c src/widgets/confirm.c src/widgets/date.c src/widgets/splitter.c src/widgets/table.c src/widgets/tabs.c src/widgets/terminal.c src/ui_term.c src/widgets/tags.c src/widgets/textbox.c src/widgets/tree.c
)
add_library(hina::imui ALIAS hina_imui)
target_compile_features(hina_imui PRIVATE c_std_17)
target_include_directories(hina_imui PUBLIC "${CMAKE_CURRENT_LIST_DIR}/src")
target_link_libraries(hina_imui PUBLIC d2d1 dwrite ole32 uuid windowscodecs imm32 dwmapi shell32)
if(MSVC)
    # C17's atomics are still behind a switch there. Sources are UTF-8.
    set(_hina_imui_flags /W3 /utf-8 /experimental:c11atomics /D_CRT_SECURE_NO_WARNINGS)
else()
    set(_hina_imui_flags -Wall -Wextra)
endif()
target_compile_options(hina_imui PRIVATE ${_hina_imui_flags})

# hina_imui_files(<app> [<folder>])
# Puts the fonts, icons and themes in a "ui" folder next to the app's exe, at every build. Files in your own <folder>
# are copied on top, so it can add icons and a layout, or replace a theme. It may be made later, or never.
function(hina_imui_files app)
    set(_copy copy_directory)
    if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.26)
        set(_copy copy_directory_if_different)
    endif()
    set(_own)
    if(ARGC GREATER 1)
        get_filename_component(_dir "${ARGV1}" ABSOLUTE)
        file(GLOB _there LIST_DIRECTORIES true CONFIGURE_DEPENDS "${_dir}") # looks again at every build
    endif()
    if(_there)
        set(_own COMMAND "${CMAKE_COMMAND}" -E copy_directory "${_dir}" "$<TARGET_FILE_DIR:${app}>/ui")
    endif()
    add_custom_target(${app}_ui_files ALL
        COMMAND "${CMAKE_COMMAND}" -E ${_copy} "${HINA_IMUI_ROOT}/ui" "$<TARGET_FILE_DIR:${app}>/ui"
        ${_own}
        COMMENT "Copying UI files for ${app}"
        VERBATIM
    )
    add_dependencies(${app} ${app}_ui_files)
endfunction()

if(HINA_IMUI_BUILD_DEMO)
    add_executable(imui_demo WIN32 demo/demo.c)
    target_link_libraries(imui_demo PRIVATE hina::imui)
    target_compile_features(imui_demo PRIVATE c_std_17)
    target_compile_options(imui_demo PRIVATE ${_hina_imui_flags})
    if(MSVC)
        target_link_options(imui_demo PRIVATE /ENTRY:mainCRTStartup) # a window app that starts at main, not WinMain
    endif()
    target_compile_definitions(imui_demo PRIVATE
        IMUI_FILES="${CMAKE_CURRENT_LIST_DIR}/ui" IMUI_LAYOUT="${CMAKE_CURRENT_LIST_DIR}/demo/layout.ini")
    set_target_properties(imui_demo PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}/bin")
endif()

if(HINA_IMUI_BUILD_TESTS)
    enable_testing()
    set(_out "${CMAKE_CURRENT_LIST_DIR}/tests/bin")
    file(MAKE_DIRECTORY "${_out}/files")
    add_executable(t_imui tests/t_imui.c)
    target_link_libraries(t_imui PRIVATE hina::imui)
    target_compile_features(t_imui PRIVATE c_std_17)
    target_compile_options(t_imui PRIVATE ${_hina_imui_flags})
    target_compile_definitions(t_imui PRIVATE IMUI_FILES="${CMAKE_CURRENT_LIST_DIR}/ui" IMUI_TEST_DIR="${_out}/files")
    set_target_properties(t_imui PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${_out}")
    add_test(NAME t_imui COMMAND t_imui)
    add_executable(t_more tests/t_more.c)
    target_link_libraries(t_more PRIVATE hina::imui)
    target_compile_features(t_more PRIVATE c_std_17)
    target_compile_options(t_more PRIVATE ${_hina_imui_flags})
    target_compile_definitions(t_more PRIVATE IMUI_FILES="${CMAKE_CURRENT_LIST_DIR}/ui" IMUI_TEST_DIR="${_out}/files")
    set_target_properties(t_more PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${_out}")
    add_test(NAME t_more COMMAND t_more)

    # The pages in docs/: t_docs compares them with the code, the rest runs that code and draws the pictures.
    # They go to the build folder, or to the folder in IMUI_DOCS_OUT (build.bat docs).
    set(_pictures "${CMAKE_CURRENT_BINARY_DIR}/docs")
    file(MAKE_DIRECTORY "${_pictures}/widgets" "${_pictures}/tutorial")
    function(_hina_imui_doc name)
        add_executable(${name} ${ARGN})
        target_link_libraries(${name} PRIVATE hina::imui)
        target_compile_features(${name} PRIVATE c_std_17)
        target_compile_options(${name} PRIVATE ${_hina_imui_flags})
        set_target_properties(${name} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${_pictures}")
        add_test(NAME ${name} COMMAND ${name} WORKING_DIRECTORY "${_pictures}")
    endfunction()
    _hina_imui_doc(docs_widgets docs/widgets.c)
    target_compile_definitions(docs_widgets PRIVATE IMUI_FILES="${CMAKE_CURRENT_LIST_DIR}/ui")
    foreach(i RANGE 1 6)
        set(_page step${i})
        if(i EQUAL 6)
            set(_page slow_work)
        endif()
        _hina_imui_doc(docs_${_page} docs/tutorial/${_page}.c docs/tutorial/picture.c)
        target_compile_definitions(docs_${_page} PRIVATE STEP=${i} im_run=tutorial_picture)
        if(NOT MSVC)
            target_compile_options(docs_${_page} PRIVATE -Wno-unused-parameter) # frame's data, in step 1
        endif()
        if(i EQUAL 1)
            hina_imui_files(docs_step1)
        else()
            add_dependencies(docs_${_page} docs_step1_ui_files) # one folder for all of them
        endif()
    endforeach()
    _hina_imui_doc(t_docs tests/t_docs.c) # last: build.bat docs may just have drawn a new picture
    target_compile_definitions(t_docs PRIVATE IMUI_ROOT="${CMAKE_CURRENT_LIST_DIR}")
endif()
