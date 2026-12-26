# hina-imui

A small immediate-mode UI library for Windows desktop apps, in plain C17. It draws with Direct2D and DirectWrite, which
are part of Windows, so an app ships no UI DLLs.

![The demo's two pages: sliders and panels being moved, then a table, charts, Markdown, a terminal, a date and the tan theme](docs/demo.gif)

**Try it:** download `hina-imui-demo.zip` from the [latest release](https://github.com/Hinaichigo25/hina-imui/releases/latest),
unzip it and start `imui_demo.exe`. It is not signed, so Windows may ask whether to run it.

```c
static void frame(ui *u, void *data) {
    settings *s = data;
    if (!im_panel(u, "sound", "Sound", 252, 0, UI_TITLE_BUTTONS, 0xff5a5a)) return;
    if (im_icon_button(u, IM_BELOW, "play", "Play")) play(s);
    im_label(u, IM_RIGHT, IM_FILL, UI_text, "Volume: %.0f", s->volume);
    im_slider(u, IM_BELOW, IM_FILL, &s->volume, 0, 100, "Volume");
}

int main(void) {
    settings s = {.volume = 70};
    return im_run("My app", 576, 324, frame, &s);
}
```

- **One function is the whole UI.** Your variables hold the values; there are no callbacks to connect.
- **Icons come first.** Buttons are icons, with their name on hover. Text in a button is possible, but an extra for the
  rare case, not the standard.
- **Widgets place themselves** with `IM_BELOW` and `IM_RIGHT`, or go exactly where you say with `im_at(8, 6)`.
- **Frames run only when something happens**, so an idle app uses next to no CPU.
- **Easy to restyle.** Colors and sizes are in an `.ini` file, panel positions in another, icons are SVG files. All of
  them reload while the app runs.
- **[Background jobs](docs/slow_work.md)** hand their result to the UI without locks.
- Japanese text and input, and sharp drawing at any display scale.

It is young (0.x): function names may still change between versions. [DESIGN.md](DESIGN.md) lists what is missing.

## Made with it

**AudioSimSearch** finds sounds by what is said in them, and by how the voice sounds:

![A search for "a serpent in the garden" in AudioSimSearch](docs/audiosimsearch.png)

**HinaViewer** is an image viewer:

![Pixel art of a tree by a pond in HinaViewer](docs/hinaviewer.png)

## Use it in a project

```cmake
include(FetchContent)
FetchContent_Declare(hina_imui
    GIT_REPOSITORY https://github.com/Hinaichigo25/hina-imui.git
    GIT_TAG v0.5.7)
FetchContent_MakeAvailable(hina_imui)

target_link_libraries(myapp PRIVATE hina::imui)
hina_imui_files(myapp)        # fonts, icons and themes, in a "ui" folder next to myapp.exe
```

With Visual Studio, a window app (`WIN32`) that starts at `main` also needs
`target_link_options(myapp PRIVATE /ENTRY:mainCRTStartup)`.

## Learn it

- **[Your first app](docs/tutorial.md):** a small dice app in five short steps.
- **[Widgets](docs/widgets.md):** a picture and the code for every widget.
- **[Themes](docs/themes.md):** making your own, from one text file.
- **[Slow work](docs/slow_work.md):** keeping the window alive while something takes long.
- [starter](starter) is a complete small app to copy, and [demo/demo.c](demo/demo.c) a bigger one to look around in.
- [src/im.h](src/im.h) has every function with its exact parameters.

## Your app's files

`hina_imui_files(myapp some/folder)` also copies your own files on top: more icons, a `layout.ini`, or a changed theme.
The copies are refreshed at every build, so edit the originals, and save what your users change somewhere else.

### Updating

- **An app:** change `GIT_TAG` to the new version and build. Every app picks its own moment, so a change here never
  breaks one by surprise. [CHANGELOG.md](CHANGELOG.md) says what is different.
- **The library:** change it here, run `build.bat test`, note it in `CHANGELOG.md`, raise `VERSION` in `CMakeLists.txt`,
  commit, then `git tag v0.5.7` and `git push origin main v0.5.7`. GitHub then tests it and
  puts the demo on the Releases page.
- **Both at once:** point an app at your local copy, and every edit is in its next build:
  `cmake -B build -DFETCHCONTENT_SOURCE_DIR_HINA_IMUI=C:/path/to/hina-imui`

## Build the demo and the tests

With MinGW-w64 gcc and Ninja:

```bat
build.bat
build.bat test
```

With Visual Studio 2022 or later:

```bat
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release
```

Both need CMake 3.21 or later, and both are tested on every push.

## License

[MIT](LICENSE). The fonts in [ui/fonts](ui/fonts), Departure Mono and BIZ UDPGothic, have their own license: the SIL Open Font
License 1.1, in the text file next to each. `hina_imui_files` copies those texts too; keep them with the fonts.
