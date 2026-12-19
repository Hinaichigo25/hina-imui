# Widgets

Every widget, with the code that makes it. The pictures show the two themes that come with the library.

New here? The [tutorial](tutorial.md) builds a small app first.

**Icons come first.** A button is an icon, with its name as hover text. When no icon fits, [draw one](#icon): it is a small
SVG file. [Text in a button](#text-in-a-button) exists for the rare case where even a good icon cannot say enough.

- **Buttons and choices:** [icon button](#icon-button), [toggle](#toggle), [checkbox](#checkbox), [choice](#choice), [drop-down](#drop-down), [tabs](#tabs), [tags](#tags), [rating](#rating)
- **Numbers:** [slider](#slider), [range](#range), [number](#number), [knob](#knob), [color slider](#color-slider), [progress](#progress), [meter](#meter)
- **Text and icons:** [label](#label), [long text](#long-text), [text box](#text-box), [icon](#icon)
- **Lists:** [list](#list), [sorting](#sorting), [several rows](#several-rows), [your own cells](#your-own-cells), [color squares](#color-squares), [tree](#tree)
- **Menus:** [menu bar](#menu-bar), [submenu, gray items, shortcuts](#submenu-gray-items-shortcuts), [right-click menu](#right-click-menu)
- **Where things go:** [lines](#lines), [exact places](#exact-places)
- **More:** [disabled](#disabled), [text in a button](#text-in-a-button), [hover text](#hover-text), [your own widget](#your-own-widget), [picture](#picture), [canvas](#canvas), [shortcuts](#shortcuts), [dropped files](#dropped-files), [closing](#closing), [the window](#the-window), [everything else](#everything-else)

## How to read the code

All of it goes inside a panel, in the function that is your whole UI. `a` points to your own data, where every value lives:

```c
typedef struct app { double volume; bool loop; } app;

static void frame(ui *u, void *data) {
    app *a = data;
    if (!im_panel(u, "sound", "Sound", 252, 0, UI_TITLE_BUTTONS, 0xff5a5a)) return;
    /* widgets */
}
```

- A widget **shows** the variable you give it, **writes** to it when the user changes it, and **returns true** in that
  one call. If the value is all you need, ignore what it returns.
- `IM_BELOW`, `IM_RIGHT`, `IM_FILL` and negative widths are explained under [lines](#lines).
- The last text of a button, slider, range or knob is its name, shown while the mouse rests on it. `NULL` for none.
- Arrays of names, icons and columns are not copied, so make them `static`.

## Buttons and choices

### Icon button

<img src="widgets/icon_button-dark.png" width="276" alt="icon button, dark theme"> <img src="widgets/icon_button-tan.png" width="276" alt="icon button, tan theme">

```c
if (im_icon_button(u, IM_BELOW, "play", "Play")) play(a);
if (im_icon_button(u, IM_RIGHT, "trash", "Delete")) a->plays = 0;
```

True when clicked. The first text is the icon: the name of an SVG file in `ui/icons`, see [icon](#icon). The second is its name, shown on hover. Put the shortcut there too: `"Save (Ctrl+S)"`.

### Toggle

<img src="widgets/toggle-dark.png" width="276" alt="toggle, dark theme"> <img src="widgets/toggle-tan.png" width="276" alt="toggle, tan theme">

```c
im_toggle(u, IM_BELOW, "loop", "Repeat", &a->loop);
im_label(u, IM_RIGHT, IM_FILL, UI_text_dim, a->loop ? "Repeating" : "Playing once");
```

`bool`. A button that stays pressed.

### Checkbox

<img src="widgets/checkbox-dark.png" width="276" alt="checkbox, dark theme"> <img src="widgets/checkbox-tan.png" width="276" alt="checkbox, tan theme">

```c
im_checkbox(u, IM_BELOW, IM_FIT, "Save automatically", &a->autosave);
im_checkbox(u, IM_BELOW, IM_FIT, "Show the waveform", &a->waveform);
```

`bool`. `IM_FIT` makes it as wide as its text, and the text can be clicked too.

### Choice

<img src="widgets/choice-dark.png" width="276" alt="choice, dark theme"> <img src="widgets/choice-tan.png" width="276" alt="choice, tan theme">

```c
static const char *const icons[] = {"brush", "line", "fill"}, *const tips[] = {"Brush", "Line", "Fill"};
im_choice(u, IM_BELOW, icons, tips, 3, &a->tool);
```

`int`, counted from 0. Joined buttons with one pressed, for two to about six choices.

### Drop-down

<img src="widgets/dropdown-dark.png" width="276" alt="dropdown, dark theme"> <img src="widgets/dropdown-tan.png" width="276" alt="dropdown, tan theme">

```c
static const char *const sizes[] = {"Small model", "Medium model", "Large model"};
im_label(u, IM_BELOW, 50, UI_text_key, "Model");
im_dropdown(u, IM_RIGHT, IM_FILL, sizes, 3, &a->model);
```

`int`, counted from 0. For longer lists of choices, or ones without a good icon.

### Tabs

<img src="widgets/tabs-dark.png" width="276" alt="tabs, dark theme"> <img src="widgets/tabs-tan.png" width="276" alt="tabs, tan theme">

```c
static const char *const icons[] = {"search", "heart"}, *const names[] = {"Results", "Favorites"};
im_tabs(u, IM_BELOW, IM_FILL, icons, names, 2, &a->tab);
im_label(u, IM_BELOW, IM_FILL, UI_text, a->tab == 0 ? "12 sounds found" : "Nothing here yet");
```

`int`, counted from 0. It only draws the tabs: you decide what to show below them. Pass `NULL` instead of `icons` for text only.

### Tags

<img src="widgets/tags-dark.png" width="276" alt="tags, dark theme"> <img src="widgets/tags-tan.png" width="276" alt="tags, tan theme">

```c
static const char *const names[] = {"bell", "metal", "station", "short", "loud", "voice"};
im_tags(u, IM_BELOW, IM_FILL, names, 6, &a->tag);
```

`int`, counted from 0, or -1 for none. Clicking the chosen tag again turns it off. At most 32.

### Rating

<img src="widgets/rating-dark.png" width="276" alt="rating, dark theme"> <img src="widgets/rating-tan.png" width="276" alt="rating, tan theme">

```c
im_rating(u, IM_BELOW, &a->stars);
```

`int` from -3 to 3.

## Numbers

### Slider

<img src="widgets/slider-dark.png" width="276" alt="slider, dark theme"> <img src="widgets/slider-tan.png" width="276" alt="slider, tan theme">

```c
im_icon(u, IM_BELOW, 24, "volume");
im_slider(u, IM_RIGHT, -36, &a->volume, 0, 100, "Volume");
im_label(u, IM_RIGHT, 30, UI_text, "%.0f", a->volume);
```

`double`, between the two numbers. For whole numbers, round it where you use it.

### Range

<img src="widgets/range-dark.png" width="276" alt="range, dark theme"> <img src="widgets/range-tan.png" width="276" alt="range, tan theme">

```c
im_label(u, IM_BELOW, IM_FILL, UI_text, "%.0f to %.0f seconds", a->shortest, a->longest);
im_range(u, IM_BELOW, IM_FILL, &a->shortest, &a->longest, 0, 240, "Length");
```

Two `double`s, the low and the high end. They cannot pass each other.

### Number

<img src="widgets/number-dark.png" width="276" alt="number, dark theme"> <img src="widgets/number-tan.png" width="276" alt="number, tan theme">

```c
im_label(u, IM_BELOW, 100, UI_text_key, "Max results");
im_number(u, IM_RIGHT, 80, &a->results, 1, 500, 1);
```

`double`. The last three numbers are the lowest, the highest, and the step. The mouse wheel and the arrow keys work too.

### Knob

<img src="widgets/knob-dark.png" width="276" alt="knob, dark theme"> <img src="widgets/knob-tan.png" width="276" alt="knob, tan theme">

```c
im_knob(u, IM_BELOW, 54, &a->bass, -12, 12, "Bass");
im_label(u, IM_RIGHT, IM_FILL, UI_text_dim, "Bass %+.0f", a->bass);
```

`double`. Drag up or right, or use the mouse wheel. A double click goes back to the value it started with. If the range goes below 0, it lights up from 0.

### Color slider

<img src="widgets/color_slider-dark.png" width="276" alt="color slider, dark theme"> <img src="widgets/color_slider-tan.png" width="276" alt="color slider, tan theme">

```c
static const ui_rgb hues[] = {0xff0000, 0xffff00, 0x00ff00, 0x00ffff, 0x0000ff, 0xff00ff, 0xff0000};
im_color_slider(u, IM_BELOW, IM_FILL, &a->hue, 0, 360, "Hue", hues, 7);
```

A slider that shows colors of your choice, spread evenly over its length (2 to 16 of them).

### Progress

<img src="widgets/progress-dark.png" width="276" alt="progress, dark theme"> <img src="widgets/progress-tan.png" width="276" alt="progress, tan theme">

```c
im_progress(u, IM_BELOW, -46, a->done);
im_label(u, IM_RIGHT, 40, UI_text_dim, "%.0f%%", a->done * 100);
```

From 0 to 1. Nothing to click.

### Meter

<img src="widgets/meter-dark.png" width="276" alt="meter, dark theme"> <img src="widgets/meter-tan.png" width="276" alt="meter, tan theme">

```c
im_meter(u, IM_BELOW, IM_FILL, 16, a->level);
im_meter(u, IM_BELOW, 16, 80, a->level);
```

A level from 0 to 1, with a mark that stays at the peak for a moment. Upright when it is taller than wide.

## Text and icons

### Label

<img src="widgets/label-dark.png" width="276" alt="label, dark theme"> <img src="widgets/label-tan.png" width="276" alt="label, tan theme">

```c
im_label(u, IM_BELOW, IM_FILL, UI_text, "Played %d times", a->plays);
im_label(u, IM_BELOW, IM_FILL, UI_text_dim, "A hint, less bright");
im_label(u, IM_BELOW, IM_FILL, UI_text_key, "The name of a setting");
```

Works like `printf`. The color is one of the theme's, so it fits every theme: `UI_text`, `UI_text_dim`, `UI_text_key`, `UI_active`, `UI_good` and the others in [ui.h](../src/ui.h).

### Long text

<img src="widgets/text-dark.png" width="276" alt="long text, dark theme"> <img src="widgets/text-tan.png" width="276" alt="long text, tan theme">

```c
im_text(u, IM_BELOW, IM_FILL, UI_text, "This goes on in the next line, as often as it has to. The panel grows with it.");
```

Breaks between words, after `\n`, and inside a word that is longer than the line. It gets as tall as it needs, and what is below moves down. Unlike `im_label` it does not work like `printf`, so a `%` is just a `%`. In your own drawings, use `ui_text_wrapped` and `ui_text_height`.

### Text box

<img src="widgets/textbox-dark.png" width="276" alt="textbox, dark theme"> <img src="widgets/textbox-tan.png" width="276" alt="textbox, tan theme">

```c
im_textbox(u, IM_BELOW, IM_FILL, a->search, sizeof a->search, "Search sounds");
```

A `char` array, as UTF-8. The last text is a hint, shown while it is empty. One line, with selection, undo, copy and paste, and Japanese input.

### Icon

<img src="widgets/icons-dark.png" width="276" alt="icons, dark theme"> <img src="widgets/icons-tan.png" width="276" alt="icons, tan theme">

```c
im_icon(u, IM_BELOW, 24, "volume");
```

The number is the size. These are the icons that come with the library. To add one, put an SVG file in your app's own `ui/icons` folder and use its file name. [Changing the look](../DESIGN.md#changing-the-look) says which parts of SVG work.

## Lists

### List

<img src="widgets/list-dark.png" width="276" alt="list, dark theme"> <img src="widgets/list-tan.png" width="276" alt="list, tan theme">

```c
static void sound_cell(int row, int column, char *text, size_t size, void *data) {
    (void)data; /* the pointer given to im_list */
    if (column == 0) snprintf(text, size, "%s", sounds[row]);
    else snprintf(text, size, "0:%02d", 4 + 9 * row);
}

static const ui_column columns[] = {{"Name", 0, false}, {"Length", 70, true}};
im_list(u, IM_BELOW, IM_FILL, 128, columns, 2, 5, sound_cell, a, &a->row);
if (im_row(u) == UI_ROW_DOUBLE) play(a);
```

The `int` is the selected row, counted from 0. Your function writes the text of one cell, and is only asked for rows in view, so a million rows are fine. A column with width 0 takes the room that is left, and `true` puts its text on the right. After changing the contents, set the row to `IM_TOP` to scroll back up and select the first one.

`im_list` returns true when another row was selected. `im_row` tells what was done to a row, also to the one already selected: `UI_ROW_CLICK`, `UI_ROW_DOUBLE`, `UI_ROW_RIGHT`, `UI_ROW_KEY` for the arrows, `UI_ROW_ENTER`, or 0 for nothing.

### Sorting

<img src="widgets/list_sort-dark.png" width="276" alt="list sort, dark theme"> <img src="widgets/list_sort-tan.png" width="276" alt="list sort, tan theme">

```c
static const ui_column columns[] = {{"Name", 0, false}, {"Length", 70, true}};
im_list(u, IM_BELOW, IM_FILL, 128, columns, 2, 5, sound_cell, a, &a->row);
if (im_sort(u, &a->column, &a->descending)) { /* sort your data here */ }
```

Right after the list. Its titles become clickable, and it returns true when you should sort. The `int` is the column (-1 for unsorted), the `bool` whether it is descending.

### Several rows

<img src="widgets/multi-dark.png" width="276" alt="several rows, dark theme"> <img src="widgets/multi-tan.png" width="276" alt="several rows, tan theme">

```c
static const ui_column columns[] = {{"Name", 0, false}, {"Length", 70, true}};
im_list(u, IM_BELOW, IM_FILL, 128, columns, 2, 5, sound_cell, a, &a->row);
if (im_multi(u, a->selected)) count_selected(a);
im_label(u, IM_BELOW, IM_FILL, UI_text_dim, "%d selected", a->count);
```

Right after the list. One `bool` for each row, which you can read and change at any time; keep the array while the list is shown. Ctrl+click adds or removes a row, Shift+click and Shift with the arrows select up to there, and Ctrl+A takes all. A right click on a selected row keeps the selection. It returns true when the user changed it, and the list's `int` is the row clicked last.

### Your own cells

<img src="widgets/draw_list-dark.png" width="276" alt="your own cells, dark theme"> <img src="widgets/draw_list-tan.png" width="276" alt="your own cells, tan theme">

```c
static void draw_sound(ui *u, ui_rect r, int row, int column, int state, void *data) {
    app *a = data;
    bool on = state & UI_SELECTED;
    ui_rgb color = ui_rgb_of(u, on ? UI_select_text : UI_text), dim = ui_rgb_of(u, on ? UI_select_text : UI_text_dim);
    if (column == 0) { /* the heart */
        if (!a->loved[row]) ui_opacity(u, 0.3f);
        ui_icon(u, "heart", (ui_rect){r.x + 6, r.y + 12, 20, 20});
        return;
    }
    ui_text(u, (ui_rect){r.x, r.y + 2, r.w - 8, 20}, sounds[row], color, UI_LEFT);
    ui_text(u, (ui_rect){r.x, r.y + 20, r.w - 8, 20}, "Recorded at the station", dim, UI_LEFT);
}

static const ui_column columns[] = {{NULL, 32, false}, {NULL, 0, false}};
im_list(u, IM_BELOW, IM_FILL, 136, columns, 2, 5, NULL, a, &a->row);
im_rows(u, 44, draw_sound);
if (im_row(u) && im_column(u) == 0) a->loved[a->row] = !a->loved[a->row];
int row, column;
if (im_hover_cell(u, &row, &column)) im_tip(u, column == 0 ? "Love it" : sounds[row]);
```

Right after the list. `im_rows` gives this list its own row height and lets you draw the cells with the functions from [ui.h](../src/ui.h): text, icons, bars, anything. What is outside of the cell is cut off. `state` has `UI_SELECTED` and `UI_HOVERED`. With `NULL` instead of a function, only the height changes.

`im_column` tells in which column the click of `im_row` was, or -1 for a key. `im_hover_cell` tells which cell is under the mouse.

For lists that change while you look at them: change your rows after the calls for the list, because a click still counts in the rows the user saw. `im_show_row` scrolls to a row if it is out of view, `im_first_row` tells the first one in view, and `im_rows_added` keeps everything in its place on the screen when rows come or go above.

### Color squares

<img src="widgets/swatches-dark.png" width="276" alt="swatches, dark theme"> <img src="widgets/swatches-tan.png" width="276" alt="swatches, tan theme">

```c
static void color_cell(int row, int column, char *text, size_t size, void *data) {
    (void)column, (void)data;
    snprintf(text, size, "#%06x", (unsigned)colors[row]);
}

static bool color_square(int row, ui_rgb *color, void *data) {
    (void)data;
    *color = colors[row];
    return true; /* false: no square in this row */
}

static const ui_column columns[] = {{NULL, 0, false}};
im_list(u, IM_BELOW, IM_FILL, 88, columns, 1, 4, color_cell, a, &a->color);
im_swatches(u, color_square);
```

Right after the list. Your function gives each row its color.

### Tree

<img src="widgets/tree-dark.png" width="276" alt="tree, dark theme"> <img src="widgets/tree-tan.png" width="276" alt="tree, tan theme">

```c
static const ui_node folders[] = {{"Sounds", 0, "open"}, {"Bells", 1, "open"}, {"Street", 1, "open"}, {"Recordings", 0, "record"}};
im_tree(u, IM_BELOW, IM_FILL, 108, folders, 4, &a->folder);
```

The `int` is the selected entry of your array. The number in each entry is its depth, and what is inside a folder follows it. The icon can be `NULL`.

## Menus

### Menu bar

<img src="widgets/menu-dark.png" width="276" alt="menu, dark theme"> <img src="widgets/menu-tan.png" width="276" alt="menu, tan theme">

```c
im_menu(u, "Sound");
if (im_item(u, "Play", "play")) play(a);
if (im_tick(u, "Repeat", a->loop)) a->loop = !a->loop;
im_menu_line(u);
im_menu_slider(u, "Stars", &ui_get_theme(u)->brightness, 0, 100);
```

Not in a panel. An app needs a title from `ui_set_title` for its menu bar. `im_item` is true when picked. `im_tick` too, but you change the value yourself. `im_menu_slider` uses a `float`. `im_tick_panel(u, "sound", "Sound")` is a tick that opens and closes the panel with that id. `im_menu_themes(u)` lists every [theme](themes.md) in the folder, and changes to the one picked.

### Submenu, gray items, shortcuts

<img src="widgets/submenu-dark.png" width="276" alt="submenu, gray items, shortcuts, dark theme"> <img src="widgets/submenu-tan.png" width="276" alt="submenu, gray items, shortcuts, tan theme">

```c
im_menu(u, "File");
if (im_item(u, "Save\tCtrl+S", "save")) save(a);
im_disabled(u, a->plays == 0);
if (im_item(u, "Undo\tCtrl+Z", "undo")) a->plays--;
im_menu_line(u);
im_submenu(u, "Rate", "heart");
if (im_item(u, "Good", NULL)) a->stars = 3;
if (im_item(u, "Bad", NULL)) a->stars = -3;
im_submenu_end(u);
```

The items between `im_submenu` and `im_submenu_end` are in it. What follows a `\t` is shown at the right; the shortcut itself still needs an `im_key`. `im_disabled` makes the next item gray. All of this works in right-click menus too.

### Right-click menu

<img src="widgets/popup-dark.png" width="276" alt="popup, dark theme"> <img src="widgets/popup-tan.png" width="276" alt="popup, tan theme">

```c
static const ui_column columns[] = {{"Name", 0, false}, {"Length", 70, true}};
im_list(u, IM_BELOW, IM_FILL, 128, columns, 2, 5, sound_cell, a, &a->row);
im_popup(u);
if (im_item(u, "Play", "play")) play(a);
if (im_item(u, "Love it", "heart")) a->stars = 3;
```

`im_popup` goes right after any widget, and the items after it are that widget's right-click menu. A right click on a list also selects the row.

## Where things go

### Lines

<img src="widgets/lines-dark.png" width="276" alt="lines, dark theme"> <img src="widgets/lines-tan.png" width="276" alt="lines, tan theme">

```c
im_label(u, IM_BELOW, 60, UI_text_key, "Volume");
im_slider(u, IM_RIGHT, IM_FILL, &a->volume, 0, 100, NULL);
im_gap(u, 12);
im_label(u, IM_BELOW, 60, UI_text_key, "Find");
im_textbox(u, IM_RIGHT, -38, a->search, sizeof a->search, "Name");
im_icon_button(u, IM_RIGHT, "search", "Search");
```

- `IM_BELOW` starts a new line, `IM_RIGHT` continues it. Both replace `x, y`.
- For a width or height, `IM_FILL` goes up to the panel's edge, also when the user resizes the panel. A negative number does
  the same but leaves that much room: here, the text box leaves 38 for the button after it.
- `IM_FIT` is as wide as the text, for labels and checkboxes.
- `im_gap` adds room before the next widget.
- A panel whose width or height is 0 fits what is in it.

### Exact places

<img src="widgets/exact-dark.png" width="276" alt="exact, dark theme"> <img src="widgets/exact-tan.png" width="276" alt="exact, tan theme">

```c
im_knob(u, im_at(12, 12), 54, &a->bass, -12, 12, "Bass");
im_icon_button(u, im_at(84, 12), "play", "Play");
im_stick(u, UI_GROW_X);
im_slider(u, im_at(84, 50), 156, &a->volume, 0, 100, "Volume");
```

Two numbers instead: from the panel's left edge, and from below its title. `im_stick` says what the next widget does when the panel is resized: `UI_GROW_X`, `UI_GROW_Y`, `UI_STICK_RIGHT` and `UI_STICK_BOTTOM`, joined with `|`.

### Dialog

<img src="widgets/dialog-dark.png" width="276" alt="dialog, dark theme"> <img src="widgets/dialog-tan.png" width="276" alt="dialog, tan theme">

```c
if (im_icon_button(u, IM_BELOW, "brush", "Rename")) a->renaming = true;

if (im_dialog(u, "rename", "Rename", 216, 0, UI_MODAL, 0xfbde2d, &a->renaming)) {
    im_textbox(u, IM_BELOW, IM_FILL, a->new_name, sizeof a->new_name, "New name");
    if (im_opened(u)) im_focus(u, -1);
    bool ok = im_key(u, UI_KEY_ENTER, 0);
    ok |= im_icon_button(u, IM_BELOW, "save", "Rename (Enter)");
    if (ok) snprintf(a->name, sizeof a->name, "%s", a->new_name), a->renaming = false;
}
```

A panel that opens when you set its `bool`, in the middle and in front. Esc and its close button set the `bool` back to false. With `UI_MODAL`, the rest of the window waits: it is darker, and no click, key, shortcut or dropped file reaches it. Use 0 instead for something like preferences, which can stay open while you work.

`im_opened` is true once each time it opens. `im_focus` puts the keyboard on the widget before it: -1 selects all of a text box, and a number selects that many bytes, such as a file's name without its ending. `im_focus_none` takes the keyboard away from every widget, so that shortcuts without Ctrl work again after typing. After a modal dialog, the keyboard goes back to where it was.

Put your app's shortcuts before the first panel, and the dialog's own ones inside its `if`.

### Placed by your code

<img src="widgets/placed-dark.png" width="276" alt="placed by code, dark theme"> <img src="widgets/placed-tan.png" width="276" alt="placed by code, tan theme">

```c
ui_rect left = ui_body(u), right = left;
left.w = 96, right.x += left.w, right.w -= left.w;

if (im_area(u, "tools", left)) {
    if (im_icon_button(u, IM_BELOW, "play", "Play")) play(a);
}
if (im_area(u, "sound", right)) {
    im_label(u, IM_BELOW, IM_FILL, UI_text, "%s", a->name);
    im_progress(u, IM_BELOW, IM_FILL, a->done);
}
```

`im_area` is a plain part of the window, for toolbars and side bars. `ui_body` is the room there is, without the title bar and menus. The user cannot move it, and the layout file leaves it out.

For a panel with a title at an exact place, call `im_place(u, where)` before `im_panel`, in every frame.

## More

### Disabled

<img src="widgets/disabled-dark.png" width="276" alt="disabled, dark theme"> <img src="widgets/disabled-tan.png" width="276" alt="disabled, tan theme">

```c
im_disabled(u, a->plays == 0);
if (im_icon_button(u, IM_BELOW, "undo", "Undo")) a->plays--;
im_label(u, IM_RIGHT, IM_FILL, UI_text_dim, "Nothing to undo");
```

`im_disabled` is for the next widget only.

### Text in a button

<img src="widgets/button_text-dark.png" width="276" alt="text in a button, dark theme"> <img src="widgets/button_text-tan.png" width="276" alt="text in a button, tan theme">

```c
im_button_text(u, "Play all 14");
if (im_icon_button(u, IM_BELOW, "play", "Plays every sound in the list")) play(a);
```

Not the usual kind of button: use it only when the icon cannot say it all, such as how many files it is about to change. If the text just repeats what the icon means, leave it out. Works before `im_icon_button` and `im_toggle`, for that one only. The icon always stays, and the text can be clicked too.

### Hover text

<img src="widgets/tip-dark.png" width="276" alt="hover text, dark theme"> <img src="widgets/tip-tan.png" width="276" alt="hover text, tan theme">

```c
im_checkbox(u, IM_BELOW, IM_FIT, "Keep the originals", &a->autosave);
im_tip(u, "Moves the old files into a folder of their own, so you can go back. Needs twice the space.");
```

After any widget. Shown while the mouse rests on it, in several lines if it is long. The text can be another one in every frame, for example for the [cell](#your-own-cells) under the mouse. Over a canvas, also call `im_follow_mouse` while the mouse is `over` it, so that your frame function runs when it moves.

### Your own widget

<img src="widgets/custom-dark.png" width="276" alt="custom, dark theme"> <img src="widgets/custom-tan.png" width="276" alt="custom, tan theme">

```c
static void draw_wave(ui *u, ui_rect r, void *data) {
    app *a = data;
    ui_fill(u, r, ui_rgb_of(u, UI_field));
    for (int i = 0; i < (int)r.w / 4; i++) {
        float loud = (float)((i * 37 + i * i * 11) % 100) / 100, h = 4 + loud * (r.h - 8);
        bool played = (double)i * 4 < a->position * (double)r.w;
        ui_fill(u, (ui_rect){r.x + (float)i * 4, r.y + (r.h - h) / 2, 3, h}, played ? ui_heat(u, loud) : ui_rgb_of(u, UI_outline));
    }
}

im_custom(u, IM_BELOW, IM_FILL, 50, draw_wave, a, &a->position);
```

Your function draws inside the rectangle with `ui_fill`, `ui_rule`, `ui_text`, `ui_icon`, `ui_opacity` and the others in [ui.h](../src/ui.h). The `double` is where the user clicked or dragged, from 0 at the left to 1. Pass `NULL` instead if it cannot be clicked. For something that moves, call `im_again` in every frame while it does.

### Picture

<img src="widgets/photo-dark.png" width="276" alt="photo, dark theme"> <img src="widgets/photo-tan.png" width="276" alt="photo, tan theme">

```c
static void load_photo(ui *u, app *a, const uint8_t *pixels) {
    a->photo = ui_picture_new(u); /* once */
    ui_picture_set(a->photo, pixels, 120, 68, false);
}

static void draw_photo(ui *u, ui_rect r, void *data) {
    app *a = data;
    ui_draw_picture(u, r, a->photo, NULL); /* as large as fits */
}

im_custom(u, IM_BELOW, IM_FILL, 120, draw_photo, a, NULL);
```

Pixels from memory, of any size: the library does not read image files. A `ui_pose` instead of `NULL` sets the place, zoom, quarter turns and flips. The pixels are not copied, so keep them while the picture is in use, and call `ui_picture_set` with `NULL` before you change or free them.

### Canvas

<img src="widgets/canvas-dark.png" width="276" alt="canvas, dark theme"> <img src="widgets/canvas-tan.png" width="276" alt="canvas, tan theme">

```c
static void draw_zoomed(ui *u, ui_rect r, void *data) {
    app *a = data;
    ui_pose pose = {.cx = r.x + r.w / 2 + a->pan_x, .cy = r.y + r.h / 2 + a->pan_y, .zoom = a->zoom, .sharp = true};
    ui_draw_picture(u, r, a->photo, &pose);
}

im_mouse m;
if (im_canvas(u, IM_BELOW, IM_FILL, 120, draw_zoomed, a, &m)) {
    a->pan_x += m.drag_x, a->pan_y += m.drag_y;
    a->zoom *= powf(1.2f, m.wheel);
    if (m.double_click) a->pan_x = a->pan_y = 0, a->zoom = 2;
}
im_cursor(u, m.held ? UI_MOVE : UI_HAND);
```

Like your own widget, but it gets the whole mouse: presses, drags, double clicks, the middle button, right clicks and the wheel. `pan_x` and `pan_y` are drags with the right or middle button. It returns true when one of those happened, and [im.h](../src/im.h) lists what `im_mouse` tells you. `im_cursor` sets the mouse pointer over any widget.

### Shortcuts

```c
if (im_key(u, 'S', UI_CTRL)) save(a);
if (im_key(u, UI_KEY_SPACE, 0)) play(a);
if (im_key(u, UI_KEY_RIGHT, UI_REPEAT)) a->row++;
```

Anywhere in the frame function, also outside panels. True once when the key is pressed, and with `UI_REPEAT` also while it is held down. Shift, Ctrl and Alt have to match exactly. `UI_ANY` lets Shift and Ctrl be held too, but never Alt, so Alt+F4 still closes the window.

An open menu gets keys first. A text box keeps the keys it needs for typing, and a widget reached with Tab keeps Space, Enter and the arrows. `im_focused` tells whether the keyboard is in a certain panel.

### Waiting

```c
a->left -= im_seconds(u);
if (a->left <= 0) a->row++, a->left = 5;
im_again_in(u, a->left);
```

Runs the frame function again after this many seconds, and sleeps until then: for a slideshow, or a note that goes away. With several calls, the shortest counts. `im_seconds` is the time that passed. For smooth motion, call `im_again` instead.

### Dropped files

```c
for (const char *path; (path = im_dropped(u));) open_file(a, path);
```

Files and folders the user drags onto the window. The text is only valid in this frame, so copy what you keep.

### Closing

<img src="widgets/closing-dark.png" width="276" alt="closing, dark theme"> <img src="widgets/closing-tan.png" width="276" alt="closing, tan theme">

```c
if (im_closing(u)) {
    if (a->unsaved) a->asking = true;
    else ui_quit(u);
}
if (im_dialog(u, "quit", "Quit", 240, 0, UI_MODAL, 0xff5a5a, &a->asking)) {
    im_text(u, IM_BELOW, IM_FILL, UI_text, "Some changes are not saved yet. Quit anyway?");
    if (im_icon_button(u, IM_BELOW, "trash", "Quit without saving")) ui_quit(u);
    if (im_icon_button(u, IM_RIGHT, "save", "Save and quit")) save(a), ui_quit(u);
}
```

`im_closing` is true once when the user wants to close the window, in whatever way. From the first time you call it, the window stays open until you call `ui_quit`, so call it in every frame and outside of any panel. `ui_quit` itself does not ask. When Windows shuts down, nobody is asked, so save important things as they change.

### The window

| Function | What it does |
| --- | --- |
| `ui_set_title`, `ui_set_taskbar_title` | The name in the title bar, and another one for the taskbar |
| `ui_set_size`, `ui_get_size` | Its size and smallest size. `ui_get_size` gives the one it has while neither maximized nor fullscreen |
| `ui_get_place`, `ui_set_place` | Where it is, its size and whether it is maximized. Save it after `ui_run`, and give it back before the next one |
| `ui_body` | The room for panels: without the title bar, menus and border |
| `ui_is_maximized` | Whether it fills the screen next to the taskbar |
| `ui_set_fullscreen`, `ui_is_fullscreen` | The whole screen, without title bar and menus |
| `ui_quit` | Closes it |
| `ui_window` | Its `HWND`, for what only Windows itself can do |

Its icon is the first one in your exe's resources.

### Everything else

| Function | What it does |
| --- | --- |
| `im_panel` | Starts a panel: its id, title, width, height, `UI_TITLE_BUTTONS`, `UI_NO_TITLE` or 0, and the color of its square. False while it is closed or collapsed: skip its widgets |
| `im_is_open`, `im_open` | Whether a panel is open; opens or closes it |
| `im_run` | The whole program: the window's title, width and height, your frame function and your data |
| `im_start` | For an app that does the steps of `im_run` itself: says which function is your UI, before `ui_run` |
| `ui_use_theme` | Changes the theme: "dark", "tan" or the name of your own file in `ui/themes` |
| `ui_used_theme` | The name of the theme in use: save it, and give it to `ui_use_theme` at the next start |
| `im_again` | Something is moving: run another frame soon |
| `im_job_start`, `im_job_done`, `im_job_progress`, `im_job_stop`, `im_job_stopping`, `im_job_report` | Slow work on another thread: [slow work](slow_work.md) |
| `im_wake` | From a thread of your own: run a frame soon |
| `im_mouse_at`, `im_follow_mouse` | Where the mouse is in the window; runs the frame function whenever it moves |
| `im_menu_open` | Whether a menu or drop-down list is open |
| `im_later` | Runs a function after this frame. Open system dialogs in one, such as the one for choosing a file |
| `im_last`, `im_panel_where` | For tests: the widget just called, and where a panel is |

[im.h](../src/im.h) has every function with its exact parameters.
