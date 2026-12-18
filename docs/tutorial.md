# Your first app

A small dice app, in six steps. Each adds one idea, and each is a complete program you can run.

1. [A window](#1-a-window)
2. [A button](#2-a-button)
3. [A slider](#3-a-slider)
4. [A second panel with a list](#4-a-second-panel-with-a-list)
5. [Menus and themes](#5-menus-and-themes)
6. [Slow work](#6-slow-work)

You need Windows, [CMake](https://cmake.org) 3.21 or later, Git, and either Visual Studio 2022 or MinGW-w64 gcc with Ninja.

## Before you start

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

Make the window bigger in `ui/layout.ini`:

```ini
size = 576 324
```

Then replace everything in `main.c`:

```c
#include "im.h"

static void frame(ui *u, double seconds, void *data) {
    (void)seconds, (void)data;
    if (!im_panel(u, "dice", "Dice", 252, 0, 0, 0xff5a5a)) return;
    im_label(u, IM_BELOW, IM_FILL, UI_text, "Hello!");
}

int main(void) {
    char fonts[1024], icons[1024], file[1024];
    ui *u = ui_create(ui_beside_exe("ui/fonts", fonts, sizeof fonts), ui_beside_exe("ui/icons", icons, sizeof icons));
    if (!u) return 1; /* the ui folder is missing */
    ui_set_title(u, "Dice");
    ui_use_theme_file(u, ui_beside_exe("ui/themes/dark.ini", file, sizeof file));
    im_start(u, frame, NULL);
    ui_use_layout_file(u, ui_beside_exe("ui/layout.ini", file, sizeof file));
    int result = ui_run(u);
    ui_destroy(u);
    return result;
}
```

<img src="tutorial/step1.png" width="576" alt="A window with a panel that says Hello">

The whole program: [step1.c](tutorial/step1.c)

- `frame` is the whole UI. It says what is on the screen right now, and the library calls it whenever something happens:
  a click, a key, a resize. While nothing happens, it does not run.
- `im_panel` starts a window inside the app. 252 is its width, and the height 0 makes it fit what is in it.
- `main` hardly changes after this. The fonts, icons and themes are files in a `ui` folder next to your exe, put there by
  `hina_imui_files` in `CMakeLists.txt`.

## 2. A button

The app needs to remember something now: the last roll. That goes in a struct of your own.

```c
typedef struct app {
    int last; /* 0: not rolled yet */
} app;

static void roll(app *a) {
    a->last = 1 + rand() % 6;
}
```

`main` makes one, and gives it to `im_start`, which hands it to every frame:

```c
    app a = {0};
    srand((unsigned)time(NULL));

    im_start(u, frame, &a);
```

The button is one line. It draws the button, and is true when it was clicked:

```c
static void frame(ui *u, double seconds, void *data) {
    app *a = data;
    (void)seconds;
    if (!im_panel(u, "dice", "Dice", 252, 0, 0, 0xff5a5a)) return;
    if (im_icon_button(u, IM_BELOW, "dice", "Roll")) roll(a);
    if (a->last) im_label(u, IM_RIGHT, IM_FILL, UI_text, "You rolled %d", a->last);
    else im_label(u, IM_RIGHT, IM_FILL, UI_text_dim, "Click to roll");
}
```

The icon is a file of your own. Save this as `ui/icons/dice.svg` in your app's folder:

```svg
<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" stroke="currentColor" stroke-width="1">
  <rect fill="#ffffff" x="3" y="3" width="18" height="18"/>
  <circle fill="#ff5a5a" stroke="none" cx="8" cy="8" r="2"/>
  <circle fill="#ff5a5a" stroke="none" cx="12" cy="12" r="2"/>
  <circle fill="#ff5a5a" stroke="none" cx="16" cy="16" r="2"/>
</svg>
```

Your `ui` folder is added to the library's own files, and `"dice"` is simply the file's name.

<img src="tutorial/step2.png" width="576" alt="A dice button next to the text You rolled 1">

The whole program: [step2.c](tutorial/step2.c)

There is nothing to update after a roll: the label reads `a->last` each time. That is the idea behind this kind of UI. Your
data is the only copy, and the screen always shows it.

Roll the dice only inside the `if`. Code directly in `frame` runs on every mouse move.

## 3. A slider

A dice can have 2 to 20 sides. Add `double sides;` to the struct, start with 6, and use it in `roll`:

```c
    app a = {.sides = 6};
```

```c
static void roll(app *a) {
    a->last = 1 + rand() % (int)a->sides;
}
```

Then three widgets on a new line, at the end of `frame`:

```c
    im_label(u, IM_BELOW, 50, UI_text_key, "Sides");
    if (im_slider(u, IM_RIGHT, -36, &a->sides, 2, 20, "Sides")) a->last = 0;
    im_label(u, IM_RIGHT, 30, UI_text, "%d", (int)a->sides);
```

<img src="tutorial/step3.png" width="576" alt="The panel now has a slider for the number of sides">

The whole program: [step3.c](tutorial/step3.c)

- The slider writes to `a->sides` by itself. It returns true when the user moved it, and here that clears the old roll.
- `IM_BELOW` starts a new line and `IM_RIGHT` continues it.
- A width of -36 means "up to the edge, but leave 36", which is the room for the number.

## 4. A second panel with a list

To show every roll, keep them. Add `int rolls[1000], count, row;` to the struct, and store each roll:

```c
static void roll(app *a) {
    a->last = 1 + rand() % (int)a->sides;
    if (a->count < 1000) a->rolls[a->count++] = a->last;
    a->row = IM_TOP;
}
```

A list asks for its text one cell at a time, and only for rows you can see:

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

Move the first panel into a function of its own, `dice_panel`, and `frame` becomes a table of contents:

```c
static void frame(ui *u, double seconds, void *data) {
    app *a = data;
    (void)seconds;
    dice_panel(u, a);
    rolls_panel(u, a);
}
```

<img src="tutorial/step4.png" width="576" alt="A second panel lists the rolls">

The whole program: [step4.c](tutorial/step4.c)

- `UI_TITLE_BUTTONS` lets the user collapse and close the panel. Both can be dragged around already.
- `IM_FILL` twice: the list fills its panel, also when you resize it.
- `IM_TOP` scrolls back up and selects the first row, so the newest roll is always in view.

## 5. Menus and themes

The closed panel needs a way back, and there is a second theme. Both go in a menu. Add `bool tan;` to the struct, then:

```c
static void use_theme(ui *u, app *a, bool tan) {
    char file[1024];
    a->tan = tan;
    ui_use_theme_file(u, ui_beside_exe(tan ? "ui/themes/tan.ini" : "ui/themes/dark.ini", file, sizeof file));
}

static void menus(ui *u, app *a) {
    im_menu(u, "Dice");
    if (im_item(u, "Roll", "dice")) roll(a);
    if (im_item(u, "Clear rolls", "trash")) a->count = a->last = 0;
    im_menu(u, "View");
    if (im_tick(u, "Dark theme", !a->tan)) use_theme(u, a, false);
    if (im_tick(u, "Tan theme", a->tan)) use_theme(u, a, true);
    im_menu_line(u);
    if (im_tick(u, "Rolls", im_is_open(u, "rolls"))) im_open(u, "rolls", !im_is_open(u, "rolls"));
}
```

Call `menus(u, a);` at the end of `frame`, and in `main` replace the line with `ui_use_theme_file` by:

```c
    use_theme(u, &a, false);
```

<img src="tutorial/step5.png" width="576" alt="The View menu is open, with ticks for the theme and the Rolls panel">

The whole program: [step5.c](tutorial/step5.c)

A menu works like everything else: you say what is in it now, and `im_item` and `im_tick` are true when picked.

Try this: while the app runs, change a color in the `ui/themes/dark.ini` next to your exe and save it. The app changes at
once. To keep a change, put your version of the file in your own `ui/themes` folder, because the next build copies the
library's files again.

## 6. Slow work

What does a roll come to on average? Rolling 400 million times takes a second or more, and in `frame` that would freeze the
window. So it runs on another thread, as a job. This is what the thread works with, and what the app remembers:

```c
typedef struct average { /* what the thread works with */
    int sides;
    double result; /* 0: none yet */
} average;
```

```c
    im_job *job;
    average average;
```

The slow part is a plain function. It says how far it is, and stops when asked:

```c
static void find_average(im_job *job, void *data) {
    average *v = data;
    const int rounds = 400, rolls = 1000000;
    unsigned seed = 1;
    double sum = 0;
    for (int i = 0; i < rounds; i++) {
        if (im_job_stopping(job)) return;
        for (int k = 0; k < rolls; k++) {
            seed = seed * 1664525u + 1013904223u;
            sum += 1 + (seed >> 16) % (unsigned)v->sides;
        }
        im_job_report(job, (double)(i + 1) / rounds);
    }
    v->result = sum / rounds / rolls;
}
```

The panel shows one thing while the job runs, and another when it does not:

```c
static void average_panel(ui *u, app *a) {
    im_job_done(u, &a->job); /* before im_panel, so it also runs while the panel is collapsed */
    if (!im_panel(u, "average", "Average", 252, 0, UI_TITLE_BUTTONS, 0x61ce3c)) return;
    if (a->job) {
        if (im_icon_button(u, IM_BELOW, "stop", "Stop")) im_job_stop(a->job);
        im_progress(u, IM_RIGHT, IM_FILL, im_job_progress(a->job));
        return;
    }
    if (im_icon_button(u, IM_BELOW, "play", "Roll 400 million times")) {
        a->average = (average){.sides = (int)a->sides};
        im_job_start(u, &a->job, find_average, &a->average);
    }
    if (a->average.result > 0) im_label(u, IM_RIGHT, IM_FILL, UI_text, "%d sides: %.3f", a->average.sides, a->average.result);
    else im_label(u, IM_RIGHT, IM_FILL, UI_text_dim, "What is the average?");
}
```

Call it in `frame`, between the other two panels. Add it to the View menu as well, the same way as Rolls.

<img src="tutorial/step6.png" width="576" alt="A progress bar with a stop button while the dice are rolled">

The whole program: [step6.c](tutorial/step6.c)

There is one rule: from `im_job_start` until `im_job_done` is true, the data belongs to the thread. The app does not touch
`a->average` in that time, so no locks are needed. `a->job` is `NULL` whenever no job runs.

## Where to go from here

- [Widgets](widgets.md): all of them, with pictures and code.
- [DESIGN.md](../DESIGN.md#changing-the-look): changing the look.
- [demo.c](../demo/demo.c): a bigger app that uses nearly everything.
