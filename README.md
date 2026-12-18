# hina-imui

A small immediate-mode UI library for Windows desktop apps, in plain C17. It draws with Direct2D and DirectWrite, which
are part of Windows, so an app ships no UI DLLs.

![The widget demo, dark theme](docs/dark.png)

```c
static void frame(ui *u, double seconds, void *data) {
    settings *s = data;
    if (!im_panel(u, "sound", "Sound", 252, 120, UI_TITLE_BUTTONS, 0xff5a5a)) return;
    if (im_icon_button(u, 10, 10, "play", "Play")) play(s);
    im_slider(u, 10, 50, 200, &s->volume, 0, 100, "Volume");
    im_label(u, 10, 80, 200, UI_text, "Volume: %.0f", s->volume);
}
```

- **One function is the whole UI.** Your variables hold the values; there are no callbacks to connect.
- **Frames run only when something happens**, so an idle app uses next to no CPU.
- **Easy to restyle.** Colors and sizes are in an `.ini` file, panel positions in another, icons are SVG files. All of
  them reload while the app runs.
- **Background jobs** hand their result to the UI without locks.
- Japanese text and input, and sharp drawing at any display scale.

It is young (0.x): function names may still change between versions. [DESIGN.md](DESIGN.md) lists what is missing.

## Use it in a project

```cmake
include(FetchContent)
FetchContent_Declare(hina_imui
    GIT_REPOSITORY https://github.com/Hinaichigo25/hina-imui.git
    GIT_TAG v0.1.0)
FetchContent_MakeAvailable(hina_imui)

target_link_libraries(myapp PRIVATE hina::imui)
hina_imui_files(myapp)        # fonts, icons and themes, in a "ui" folder next to myapp.exe
```

[starter](starter) is a complete small app to copy. [src/im.h](src/im.h) explains every function, and
[demo/demo.c](demo/demo.c) uses all of them.

`hina_imui_files(myapp some/folder)` also copies your own files on top: more icons, a `layout.ini`, or a changed theme.
The copies are refreshed at every build, so edit the originals, and save what your users change somewhere else.

### Updating

- **An app:** change `GIT_TAG` to the new version and build. Every app picks its own moment, so a change here never
  breaks one by surprise. [CHANGELOG.md](CHANGELOG.md) says what is different.
- **The library:** change it here, run `build.bat test`, note it in `CHANGELOG.md`, raise `VERSION` in `CMakeLists.txt`,
  commit, then `git tag v0.1.1` and `git push origin main v0.1.1`.
- **Both at once:** point an app at your local copy, and every edit is in its next build:
  `cmake -B build -DFETCHCONTENT_SOURCE_DIR_HINA_IMUI=C:/path/to/hina-imui`

## Build the demo and the tests

Needs CMake 3.21+, Ninja and MinGW-w64 gcc. Made with gcc 13.1 on Windows 11; other compilers are untested.

```bat
build.bat
build.bat test
```

## License

[MIT](LICENSE). The fonts in [ui/fonts](ui/fonts), VT323 and BIZ UDPGothic, have their own license: the SIL Open Font
License 1.1, in the text file next to each. `hina_imui_files` copies those texts too; keep them with the fonts.
