# Your first app

A small dice app in five short steps. Each adds one idea, and each is a complete program you can run.

1. [A window](#1-a-window)
2. [A button](#2-a-button)
3. [A slider](#3-a-slider)
4. [A list](#4-a-list)
5. [Menus and themes](#5-menus-and-themes)

You need Windows, [CMake](https://cmake.org) 3.21 or later, Git, and either Visual Studio 2022 or MinGW-w64 gcc with Ninja.

Copy the [starter](../starter) folder to a new place and build it there. With Visual Studio:

```bat
cmake -S . -B build
cmake --build build
build\Debug\myapp.exe
```

With MinGW and Ninja:

```bat
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=gcc
cmake --build build
build\myapp.exe
```

The first command downloads the library, so it takes a moment. After each step below, only the last two are needed. Close
the app before you build it again.

## 1. A window

Replace everything in `main.c`:

```c
#include "im.h"

static void frame(ui *u, void *data) {
    if (!im_panel(u, "dice", "Dice", 252, 0, 0, 0xff5a5a)) return;
    im_label(u, IM_BELOW, IM_FILL, UI_text, "Hello!");
}

int main(void) {
    return im_run("Dice", 576, 324, frame, NULL);
}
```

<img src="tutorial/step1.png" width="576" alt="A window with a panel that says Hello">

`frame` is the whole UI: it says what is on the screen right now. The library calls it whenever something happens, such as
a click or a key. `im_panel` starts a window inside the app, 252 wide. The height 0 makes it fit what is in it.

## 2. A button

The app has to remember the last roll. That goes in a struct of your own:

```c
typedef struct app {
    int last; /* 0: not rolled yet */
} app;

static void roll(app *a) {
    a->last = 1 + rand() % 6;
}
```

`main` makes one and hands it to every frame:

```c
int main(void) {
    app a = {0};
    srand((unsigned)time(NULL));
    return im_run("Dice", 576, 324, frame, &a);
}
```

The button is one line. It draws the button, and is true when it was clicked:

```c
static void frame(ui *u, void *data) {
    app *a = data;
    if (!im_panel(u, "dice", "Dice", 252, 0, 0, 0xff5a5a)) return;
    if (im_icon_button(u, IM_BELOW, "dice", "Roll")) roll(a);
    if (a->last) im_label(u, IM_RIGHT, IM_FILL, UI_text, "You rolled %d", a->last);
}
```

<img src="tutorial/step2.png" width="576" alt="A dice button next to the text You rolled 1">

The whole program: [step2.c](tutorial/step2.c)

There is nothing to update after a roll: the label reads `a->last` each time. Your data is the only copy, and the screen
always shows it. Roll only inside the `if`, because `frame` also runs when the mouse moves.

`"dice"` is an [icon](widgets.md#icon), and `"Roll"` its name, shown on hover.

## 3. A slider

A dice can have 2 to 20 sides. Add `double sides;` to the struct, start with `app a = {.sides = 6};`, and use it in `roll`:

```c
static void roll(app *a) {
    a->last = 1 + rand() % (int)a->sides;
}
```

Then three widgets on a new line, at the end of `frame`:

```c
    im_label(u, IM_BELOW, 50, UI_text_key, "Sides");
    im_slider(u, IM_RIGHT, -36, &a->sides, 2, 20, "Sides");
    im_label(u, IM_RIGHT, 30, UI_text, "%d", (int)a->sides);
```

<img src="tutorial/step3.png" width="576" alt="The panel now has a slider for the number of sides">

The whole program: [step3.c](tutorial/step3.c)

The slider writes to `a->sides` by itself. `IM_BELOW` starts a new line and `IM_RIGHT` continues it. The width -36 means "up
to the edge, but leave 36", which is the room for the number.

## 4. A list

To show every roll, keep them. Add `int rolls[1000], count, row;` to the struct, and store each roll:

```c
static void roll(app *a) {
    a->last = 1 + rand() % (int)a->sides;
    if (a->count < 1000) a->rolls[a->count++] = a->last;
    a->row = IM_TOP;
}
```

`IM_TOP` scrolls the list back up, so the newest roll is in view. The list gets a panel of its own, and asks for its text
one cell at a time:

```c
static void roll_cell(int row, int column, char *text, size_t size, void *data) {
    app *a = data;
    int i = a->count - 1 - row; /* the newest first */
    snprintf(text, size, "%d", column == 0 ? i + 1 : a->rolls[i]);
}
static void rolls_panel(ui *u, app *a) {
    static const ui_column columns[] = {{"Roll", 0, false}, {"Result", 70, true}};
    if (!im_panel(u, "rolls", "Rolls", 252, 240, UI_TITLE_BUTTONS, 0x4c83ff)) return;
    im_list(u, IM_BELOW, IM_FILL, IM_FILL, columns, 2, a->count, roll_cell, a, &a->row);
}
```

Rename the old `frame` to `dice_panel(ui *u, app *a)`, without its first line, and `frame` becomes a table of contents:

```c
static void frame(ui *u, void *data) {
    dice_panel(u, data);
    rolls_panel(u, data);
}
```

<img src="tutorial/step4.png" width="576" alt="A second panel lists the rolls">

The whole program: [step4.c](tutorial/step4.c)

## 5. Menus and themes

A menu works like everything else: you say what is in it, and `im_item` is true when picked. Call `menus(u, data);` at the
end of `frame`:

```c
static void menus(ui *u, app *a) {
    im_menu(u, "Dice");
    if (im_item(u, "Roll", "dice")) roll(a);
    if (im_item(u, "Clear rolls", "trash")) a->count = a->last = 0;
    im_menu(u, "View");
    im_tick_panel(u, "rolls", "Rolls");
    im_menu_line(u);
    im_menu_themes(u);
}
```

<img src="tutorial/step5.png" width="576" alt="The View menu is open, with ticks for the Rolls panel and the two themes">

The whole program: [step5.c](tutorial/step5.c)

`im_tick_panel` brings the Rolls panel back after it was closed. `im_menu_themes` lists every theme in the `ui/themes` folder,
so one you [make yourself](themes.md) shows up there too.

## Where to go from here

- [Widgets](widgets.md): all of them, with pictures and code.
- [Slow work](slow_work.md): keeping the window alive while something takes long.
- [Themes](themes.md): making your own.
- [Changing the look](../DESIGN.md#changing-the-look): colors, sizes and icons, also while the app runs.
- [demo.c](../demo/demo.c): a bigger app that uses nearly everything.
