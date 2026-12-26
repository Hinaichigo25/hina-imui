# Widgets

Every widget, with the code that makes it. The pictures show the two themes that come with the library.

New here? The [tutorial](tutorial.md) builds a small app first.

**Icons come first.** A button is an icon, with its name as hover text. When no icon fits, [draw one](#icon): it is a small
SVG file. [Text in a button](#text-in-a-button) exists for the rare case where even a good icon cannot say enough.

- **Buttons and choices:** [icon button](#icon-button), [toggle](#toggle), [checkbox](#checkbox), [choice](#choice), [drop-down](#drop-down), [tabs](#tabs), [tags](#tags), [chips](#chips), [rating](#rating)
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

### Tabs with buttons

<img src="widgets/tab_buttons-dark.png" width="276" alt="tabs with buttons, dark theme"> <img src="widgets/tab_buttons-tan.png" width="276" alt="tabs with buttons, tan theme">

```c
static const char *const names[] = {"Notes", "Chat"};
static const bool news[] = {false, true};
im_tabs(u, IM_BELOW, IM_FILL, NULL, names, 2, &a->tab);
int hit = im_tab_buttons(u, IM_TAB_CLOSE | IM_TAB_ADD, news);
if (hit == 2) add_tab(a);
else if (hit >= 0) close_tab(a, hit);
```

`im_tab_buttons` comes right after `im_tabs`. `IM_TAB_CLOSE` puts an X on each tab, `IM_TAB_ADD` a + after the last one, and the `bool`s put a dot on tabs with something new (`NULL` for no dots). It returns the tab whose X was clicked, the number of tabs for the +, and -1 otherwise. It only tells you: closing and adding is yours to do.

### Tags

<img src="widgets/tags-dark.png" width="276" alt="tags, dark theme"> <img src="widgets/tags-tan.png" width="276" alt="tags, tan theme">

```c
static const char *const names[] = {"bell", "metal", "station", "short", "loud", "voice"};
im_tags(u, IM_BELOW, IM_FILL, names, 6, &a->tag);
```

`int`, counted from 0, or -1 for none. Clicking the chosen tag again turns it off. At most 32.

### Chips

<img src="widgets/chips-dark.png" width="276" alt="chips, dark theme"> <img src="widgets/chips-tan.png" width="276" alt="chips, tan theme">

```c
static const im_chip found[] = {{.text = "10 to 20 min", .key = "length:"}, {.text = "station", .key = "tag:", .on = true}, {.text = "loud", .color = 0xff5a5a}};
int clicked = im_chips(u, IM_BELOW, IM_FILL, found, 3, true);
if (clicked >= 0) drop_filter(a, clicked);
```

Short texts in boxes, on as many lines as they need: the filters of a search, the tags of a file. `key` stands before the text and dimmer, `color` is one of your own, `on` makes it look selected, and the `true` puts a cross on each. It returns the one that was clicked, or -1, and what that does is yours: take it off your list, or turn its `on` around. The texts are copied, so the array may change in every frame.

`im_chip_at`, right after it, is the chip under the mouse, for `im_tip`, or the one whose right-click menu is open.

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

`double`. The last three numbers are the lowest, the highest, and the step. The mouse wheel and the arrow keys work too. A click on the number, or just a digit, starts typing one: Enter or a click elsewhere takes it, and Esc does not.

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

### Editor

<img src="widgets/editor-dark.png" width="276" alt="editor, dark theme"> <img src="widgets/editor-tan.png" width="276" alt="editor, tan theme">

```c
im_editor(u, IM_BELOW, IM_FILL, 84, a->notes, sizeof a->notes, "Notes");
```

A text box with many lines. Enter starts a new line, long lines go on in the next, and it scrolls. Selecting, copying and undo work as in a text box. Lines end with `\n` in your `char` array. True when the text changed.

### Search box

<img src="widgets/search-dark.png" width="276" alt="search box, dark theme"> <img src="widgets/search-tan.png" width="276" alt="search box, tan theme">

```c
static const char *const fruit[] = {"Apple", "Apricot", "Banana", "Grape", "Pineapple"};
int picked;
if (im_search(u, IM_BELOW, IM_FILL, a->search, sizeof a->search, "Fruit", fruit, 5, &picked)) a->row = picked;
```

A text box that lists the items with the typed text in them, whatever the case. The mouse, or the arrows and Enter, pick one. It is true when the user picked one: `picked` is its number in your list. It is true too for Enter with none picked: then `picked` is -1 and the `char` array has what was typed. Any number of items; 200 are listed at a time.

### Date and time

<img src="widgets/date-dark.png" width="276" alt="date and time, dark theme"> <img src="widgets/date-tan.png" width="276" alt="date and time, tan theme">

```c
im_date(u, IM_BELOW, 130, &a->year, &a->month, &a->day);
im_time(u, IM_RIGHT, &a->hour, &a->minute);
```

Three `int`s for a date, two for a time in 24 hours. A click or Enter opens the month; the Today button at its bottom picks today's date. The arrow keys change the date by a day or a week, Page Up and Page Down by a month. A time is typed as digits, or changed with the arrows and the wheel. Both are true when the user changed them. Weeks start on the day Windows is set to.

### Arrows while typing

```c
im_textbox(u, IM_BELOW, IM_FILL, a->search, sizeof a->search, "Name");
im_free_arrows(u);
if (im_key(u, UI_KEY_DOWN, UI_REPEAT)) a->row++;
if (im_key(u, UI_KEY_UP, UI_REPEAT)) a->row--;
```

In a text box with one line, Up and Down have nothing to do. `im_free_arrows`, right after it, gives them to `im_key`, so the list below a search box can be walked through without leaving the box.

### Markdown

<img src="widgets/markdown-dark.png" width="276" alt="Markdown, dark theme"> <img src="widgets/markdown-tan.png" width="276" alt="Markdown, tan theme">

```c
static const char *const text = "# Today\n\nMix the **rain** takes, then *listen* once more.\n\n- [x] Record\n- [ ] Cut\n\nSee [the notes](https://example.com).";
if (im_markdown(u, IM_BELOW, IM_FILL, 196, text)) ui_open_url(im_link(u));
```

Shows Markdown to read: headings, lists with dots, numbers and tick boxes, bold, italic, code, quotes, tables and links. It scrolls, and its text can be selected with the mouse and copied with Ctrl+C. It is true when a link was clicked, and `im_link` is its address. `ui_open_url` opens it in the user's browser; it refuses everything but `https://`, `http://` and `mailto:`, so a link in a document can never start a program. Pictures are not drawn: they show as they were written.

<img src="widgets/markdown_table-dark.png" width="276" alt="a table in Markdown, dark theme"> <img src="widgets/markdown_table-tan.png" width="276" alt="a table in Markdown, tan theme">

```c
static const char *const text = "| Take | Length | Notes |\n| --- | ---: | --- |\n| Rain 3 | 4:10 | **Best one**, but a car goes by |\n| Rain 4 | 0:52 | Too short |\n";
im_markdown(u, IM_BELOW, IM_FILL, 150, text);
```

A table's long texts wrap in their column, and what is copied from it pastes into a spreadsheet as cells.

Right after `im_markdown`, `im_show_heading` scrolls to a heading by its text, or by a link to it such as `#getting-started`, and is false if there is none. `im_show_byte` scrolls to a place in your text, counted in bytes: where a search found something.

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

With `NULL` for the row, the list only shows: no row is marked or can be selected, and the arrows scroll.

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

### Buttons in rows

<img src="widgets/row_buttons-dark.png" width="276" alt="buttons in rows, dark theme"> <img src="widgets/row_buttons-tan.png" width="276" alt="buttons in rows, tan theme">

```c
static const ui_column columns[] = {{"Sound", 0, false}};
static const char *const icons[] = {"play", "trash"}, *const tips[] = {"Play", "Delete"};
int row;
im_list(u, IM_BELOW, IM_FILL, 104, columns, 1, 5, sound_cell, a, &a->row);
int hit = im_row_buttons(u, icons, tips, 2, &row);
if (hit == 0) play(a);
if (hit == 1) a->selected[row] = false;
```

After a list, tree or table: up to 8 small icons at the right end of the row the mouse is on. It returns the number of the icon that was clicked, with its row in `row`, and -1 otherwise. The click does not select the row.

### Table

<img src="widgets/table-dark.png" width="276" alt="table, dark theme"> <img src="widgets/table-tan.png" width="276" alt="table, tan theme">

```c
static void cost_cells(int row, int col, im_cell *c, void *data) {
    const app *a = data;
    if (col == 0) im_fit(c->text, sizeof c->text, a->costs[row].what);
    else if (col == 1) c->number = a->costs[row].amount;
    else c->number = a->costs[row].paid;
}

static const im_col columns[] = {{.title = "What", .type = IM_COL_TEXT},
                                 {.title = "Cost", .width = 84, .type = IM_COL_MONEY, .total = true, .unit = "$"},
                                 {.title = "Paid", .width = 44, .type = IM_COL_CHECK}};
im_edit e;
if (im_table(u, IM_BELOW, IM_FILL, 130, columns, 3, a->ncosts, cost_cells, a, IM_TABLE_ADD, &a->row, &e)) {
    if (e.added) a->ncosts++; /* a new row of yours, empty: e.row is its number */
    if (e.col == 0) im_fit(a->costs[e.row].what, sizeof a->costs[e.row].what, e.cell.text);
    else if (e.col == 1) a->costs[e.row].amount = e.cell.number;
    else a->costs[e.row].paid = e.cell.number != 0;
}
```

A list whose cells are changed where they are. You keep the rows: the table asks your function for each cell it shows, and `im_table` is true when the user changed one. `e` says which cell and its new value, and you store it.

| Column type | The cell's value | How it is changed |
| --- | --- | --- |
| `IM_COL_TEXT` | `text` | typed |
| `IM_COL_NUMBER` | `number` | typed; what is not a number is not kept |
| `IM_COL_MONEY` | `number`, shown as 1,234.50 after its `unit` | typed, with or without the unit and commas |
| `IM_COL_DATE` | `year`, `month`, `day` | picked from a month |
| `IM_COL_CHOICE` | `number`: which of the column's `choices` | picked from a list |
| `IM_COL_CHECK` | `number`: 1 or 0 | a click or Space |

The arrows move from cell to cell. Enter, F2, a double click or just typing changes a cell; Enter keeps it and goes down, Tab goes right, Esc leaves it as it was. Delete empties a cell. A cell your function gives `fixed = true` is only shown, and `color` is its text's own color: for a row with a sum between the others. `.total` adds a row below the others with the column's sum, and `.fixed` makes a column that is only shown. With `IM_TABLE_ADD` there is an empty row at the end: typing into it gives `e.added`, and then `e.row` is your number of rows, so make room for one more first. Make sure your array has that room.

## Charts

### Line chart

<img src="widgets/line_chart-dark.png" width="276" alt="line chart, dark theme"> <img src="widgets/line_chart-tan.png" width="276" alt="line chart, tan theme">

```c
static const float worked[] = {120, 132, 128, 150, 161, 158, 170, 149, 166, 172, 180, 151};
static const float planned[] = {140, 140, 140, 150, 150, 150, 160, 160, 160, 160, 160, 160};
static const char *const months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
const im_series series[] = {{"Worked", worked, 12, 0}, {"Planned", planned, 12, 0}};
im_line_chart(u, IM_BELOW, IM_FILL, 130, series, 2, months);
```

Lines over time: each series is a name, its `float`s, how many, and a color (0 for one of the theme's). The numbers at the left are chosen to hold all values. `NAN` leaves a gap in a line. Where the mouse is, a box shows the values. It returns that place, counted from 0, or -1. Pass `NULL` instead of `months` for no labels. Up to 12 series.

For values that are not the same time apart, give `im_line_chart_x` a number for each place, never smaller than the one before:

<img src="widgets/day_chart-dark.png" width="276" alt="line chart with uneven times, dark theme"> <img src="widgets/day_chart-tan.png" width="276" alt="line chart with uneven times, tan theme">

```c
static const float weight[] = {71.5f, 71.2f, 70.1f, 70.4f, 69.6f};
static const double day[] = {1, 3, 14, 17, 30};
static const char *const names[] = {"Dec 1", "Dec 3", "Dec 14", "Dec 17", "Dec 30"};
const im_series series = {"Weight", weight, 5, 0};
im_line_chart_x(u, IM_BELOW, IM_FILL, 130, &series, 1, day, names);
```

### Bar chart

<img src="widgets/bar_chart-dark.png" width="276" alt="bar chart, dark theme"> <img src="widgets/bar_chart-tan.png" width="276" alt="bar chart, tan theme">

```c
static const float hours[] = {6, 8, 7.5f, 4, 9};
static const char *const days[] = {"Mon", "Tue", "Wed", "Thu", "Fri"};
int day = im_bar_chart(u, IM_BELOW, IM_FILL, 120, hours, days, 5, 7.5f);
if (day >= 0) a->row = day;
```

Bars from zero, and a dashed line at the target, here 7.5. The bars that reach it have the theme's key color. Pass 0 for no target. It returns the bar the mouse is on, or -1.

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

`im_opened` is true once each time it opens. `im_focus` puts the keyboard on the widget before it: -1 selects all of a text box, and a number selects that many bytes, such as a file's name without its ending. `im_focus_none` takes the keyboard away from every widget, so that shortcuts without Ctrl work again after typing. After a modal dialog, the keyboard goes back to where it was. A new width or height counts the next time the dialog opens, unless the user made it another size.

Put your app's shortcuts before the first panel, and the dialog's own ones inside its `if`.

### Asking first

<img src="widgets/confirm-dark.png" width="276" alt="asking first, dark theme"> <img src="widgets/confirm-tan.png" width="276" alt="asking first, tan theme">

```c
if (im_icon_button(u, IM_BELOW, "trash", "Delete")) im_confirm(u, "delete", "Delete Rain.wav? It cannot be brought back.", "trash", "Delete");
```

A short question in front of everything, with a button that says yes (its icon and text are the last two parameters) and one to cancel. Enter says yes, Esc cancels.

```c
if (im_confirmed(u, "delete")) a->plays = 0;
```

For what cannot be taken back, `im_confirm_final` asks the same way, but Enter does not say yes: it takes a click, or Tab to the button first.

`im_confirmed` is true once, in a later frame, when the user said yes. Call it in every frame with the same id.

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

For a panel with a title at an exact place, call `im_place(u, where)` before `im_panel`, in every frame. `im_move(u, where)` instead moves it once, as if the user had dragged it: it keeps its line in the layout file, and the user can move it on.

`im_pad(u, 0)`, first inside the `if`, takes away the room around the widgets, so that a canvas fills all of it. `im_room(u)` is how much room the widgets have, as `im_at` counts it.

### Scrolling

<img src="widgets/scrolling-dark.png" width="276" alt="scrolling, dark theme"> <img src="widgets/scrolling-tan.png" width="276" alt="scrolling, tan theme">

```c
static const char *const names[] = {"Bass", "Drums", "Guitar", "Keys", "Strings", "Voice", "Choir", "Rain"};
if (im_area(u, "tracks", ui_body(u))) {
    im_scroll(u);
    for (int i = 0; i < 8; i++) im_checkbox(u, IM_BELOW, IM_FIT, names[i], &a->tracks[i]);
}
```

`im_scroll`, right after `im_panel`, `im_area` or `im_dialog`: when the widgets are taller than it, it scrolls, with the wheel and a slim bar at its right edge. Tab scrolls to the widget it reaches. `im_show(u)` after a widget scrolls until that widget is in view: call it when you want that, not in every frame.

### Splitter

<img src="widgets/splitter-dark.png" width="276" alt="splitter, dark theme"> <img src="widgets/splitter-tan.png" width="276" alt="splitter, tan theme">

```c
ui_rect left, right;
im_splitter(u, "split", ui_body(u), false, &a->split, &left, &right);

if (im_area(u, "files", left)) im_label(u, IM_BELOW, IM_FILL, UI_text, "Files");
if (im_area(u, "preview", right)) im_label(u, IM_BELOW, IM_FILL, UI_text, "Preview");
```

A bar to drag between two parts of a rectangle: side by side, or one above the other with `true`. The `float` is how wide the first part is; set it once to start with. `left` and `right` are the two parts, for `im_area` or `im_place`. It is true when the user moved it. The layout file remembers it as a line like `split = 240`, which `ui_save_layout` keeps up to date once it is there. `im_splitter_done`, right after it, is true once when the user let go: the moment to save a setting of your own.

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

<img src="widgets/shapes-dark.png" width="276" alt="shapes, dark theme"> <img src="widgets/shapes-tan.png" width="276" alt="shapes, tan theme">

```c
static void draw_marker(ui *u, ui_rect r, void *data) {
    const ui_point drop[] = {{r.x + 20, r.y + 34}, {r.x + 10, r.y + 14}, {r.x + 20, r.y + 6}, {r.x + 30, r.y + 14}};
    const ui_point way[] = {{r.x + 20, r.y + 40}, {r.x + 70, r.y + 12}, {r.x + 110, r.y + 36}, {r.x + 170, r.y + 18}};
    (void)data;
    ui_polygon(u, drop, 4, ui_rgb_of(u, UI_red));
    ui_lines(u, way, 4, false, 3, ui_rgb_of(u, UI_good));
    ui_ring(u, r.x + 170, r.y + 18, 9, 2, ui_rgb_of(u, UI_text_key));
    ui_dashes(u, r.x, r.y + 46, r.x + r.w, r.y + 46, 1, 4, ui_rgb_of(u, UI_text_dim));
}
```

`ui_polygon` fills any shape, and `ui_lines` draws a line through points with round corners. `ui_scale` is how many pixels of the screen one of yours has, to make a picture exactly as sharp.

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

Like your own widget, but it gets the whole mouse: presses, drags, double clicks, the middle button, right clicks and the wheel. `pan_x` and `pan_y` are drags with the right or middle button. It returns true when one of those happened, and [im.h](../src/im.h) lists what `im_mouse` tells you. `im_cursor` sets the mouse pointer over any widget. `m.w` and `m.h` are the canvas's size.

`im_no_wheel`, after any widget, leaves the wheel to the panel around it, and `im_no_focus` leaves the keyboard where it is when the widget is clicked.

### Keys for a canvas

```c
im_mouse m;
im_keys k;
im_canvas(u, IM_BELOW, IM_FILL, 120, draw_screen, a, &m);
if (im_canvas_keys(u, &k)) {
    if (k.text) typed(a, k.text);
    else pressed(a, k.key, k.mods);
}
```

`im_canvas_keys`, right after `im_canvas`, makes it take the keyboard: a click on it gives it every key, before `im_key`, Tab and the menus' shortcuts. This is for an editor or a terminal of your own. What types comes as `text` (UTF-8; Japanese arrives when it is finished), everything else as `key` with `mods`: Enter, Tab, Esc, the arrows, Ctrl+C, F5. Only Alt+F4 and Alt+Space stay with Windows. `k.focused` says whether it has the keyboard now. A click elsewhere or `im_focus_none` gives the keyboard back.

### Picture from a file

```c
im_picture(u, IM_BELOW, IM_FILL, 120, a->path);
```

Shows a picture file as large as fits: PNG, JPEG, GIF, BMP, TIFF, and what Windows has a codec for (HEIC, WebP). Photos come upright. The file is read the first time and kept, the latest 48 pictures; one that changes is read again. In your own widget or canvas, `ui_draw_picture_file` draws one the same way with a `ui_pose`, and `ui_picture_load` gives you a `ui_picture` to keep.

### Shortcuts

```c
if (im_key(u, 'S', UI_CTRL)) save(a);
if (im_key(u, UI_KEY_SPACE, 0)) play(a);
if (im_key(u, UI_KEY_RIGHT, UI_REPEAT)) a->row++;
```

Anywhere in the frame function, also outside panels. True once when the key is pressed, and with `UI_REPEAT` also while it is held down. Shift, Ctrl and Alt have to match exactly. `UI_ANY` lets Shift and Ctrl be held too, but never Alt, so Alt+F4 still closes the window.

An open menu gets keys first. A text box keeps the keys it needs for typing, and a widget reached with Tab keeps Space, Enter and the arrows. `im_focused` tells whether the keyboard is in a certain panel.

A terminal, or a canvas with `im_canvas_keys`, takes every key while it has the keyboard. `UI_FIRST` is for the few that your app keeps even then: `im_key(u, UI_KEY_TAB, UI_CTRL | UI_FIRST)`.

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

### Choosing a file or folder

<img src="widgets/choose_file-dark.png" width="276" alt="choosing a file, dark theme"> <img src="widgets/choose_file-tan.png" width="276" alt="choosing a file, tan theme">

```c
if (im_icon_button(u, IM_BELOW, "open", "Open")) im_pick_file(u, "open", "Open a picture", NULL, "Pictures|*.png;*.jpg|All files|*.*");
im_label(u, IM_RIGHT, IM_FILL, UI_text_dim, a->search[0] ? a->search : "Nothing open");
```

Windows' own dialog, which opens after this frame. `im_pick_folder` is the same for a folder, without the kinds of files. The `NULL` is the folder to start in: here, the one Windows remembers.

```c
const char *path = im_picked(u, "open");
if (path) open_file(a, path);
```

`im_picked` gives the path once, in a later frame, and nothing if the user changed their mind. Call it in every frame with the same id and outside of any panel, or a closed panel misses it. Copy what you keep.

```c
if (im_icon_button(u, IM_BELOW, "open", "Add files")) im_pick_files(u, "add", "Add sounds", NULL, "Sounds|*.wav;*.mp3");
for (const char *file; (file = im_picked(u, "add"));) open_file(a, file);
```

`im_pick_files` lets the user choose several: ask `im_picked` until it gives `NULL`.

```c
if (im_icon_button(u, IM_BELOW, "save", "Save as")) im_pick_save(u, "save", "Save the list", "Costs.csv", "Tables|*.csv|All files|*.*");
const char *to = im_picked(u, "save");
if (to) write_costs(a, to);
```

`im_pick_save` asks where to save. Its third text may be a name to suggest, a folder, or both. A name typed without an ending gets the one of its kind, and Windows asks before a file is replaced. Writing it is yours to do.

### Copying text

```c
if (im_key(u, 'C', UI_CTRL)) im_copy_text(u, a->name);
```

Puts text on the clipboard. Text boxes already do this for what is selected in them.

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

`im_window_show(u, false)` in the first frame starts the program without showing its window, not even for a moment: for one that starts with Windows and waits as a tray icon.

### Terminal

```c
if (im_icon_button(u, IM_BELOW, "play", "Start") && !a->term) a->term = im_term_start(u, NULL, NULL);
if (a->term) im_terminal(u, IM_BELOW, IM_FILL, 300, a->term);
if (a->term && !im_term_running(a->term, NULL)) im_term_stop(a->term), a->term = NULL;
```

Runs a program and shows its screen, as a console window would. `im_term_start` takes the command with its arguments (`NULL` for the user's shell) and the folder to start in, and gives `NULL` when it cannot start. The program runs on while its terminal is not shown, and its output is kept up with, so a tab can be hidden. `im_term_stop` ends it and frees it.

A click gives it the keyboard, and then every key goes to the program. Colors, full-screen programs and Japanese work, and 5000 lines stay to scroll back through with the wheel or Shift+Page Up. Dragging selects. Ctrl+C copies what is selected, and is the program's own Ctrl+C when nothing is; Ctrl+Shift+C always copies; Ctrl+V pastes; a right click does either. Shift+Enter is a new line in programs whose prompt has several. `im_term_send` types text for you, and `im_term_title` is what the program calls its window. `im_term_news` is true once after the program wrote something, also while its terminal is not shown: for a dot on its tab. It needs Windows 10 from version 1809.

### Tray icon

```c
im_tray(u, "My app");
if (im_item(u, "Open", NULL) || im_tray_clicked(u)) im_window_show(u, true);
if (im_tick(u, "Start with Windows", ui_autostarts("My app"))) ui_autostart("My app", "--hidden", !ui_autostarts("My app"));
im_menu_line(u);
if (im_item(u, "Quit", NULL)) ui_quit(u);
if (im_closing(u)) im_window_show(u, false);
```

An icon beside the clock, for as long as `im_tray` is called in each frame. The menu calls that follow are its right-click menu. `im_tray_clicked` is true once for a left click. `im_window_show(u, false)` hides the window and its taskbar button while the program runs on; here the X does that. Call these before the first panel.

`ui_autostart` starts the program when the user signs in to Windows, with the arguments you give, or stops doing so. It is a line in the user's own list, and needs no administrator. `ui_autostarts` says whether it is on.

### Notifications

```c
if (im_icon_button(u, IM_BELOW, "save", "Export")) im_notify(u, "Export finished", a->name);
if (im_notify_clicked(u)) im_window_show(u, true);
```

A notification from Windows with a title, a text and the program's icon. It needs no tray icon of yours. Windows may keep it quiet, so never rely on the user having seen it.

### One running copy

```c
if (!ui_only_copy("My app", argc > 1 ? argv[1] : NULL)) return 0;
```

First in `main`, before anything else. It is true in the first copy. In a second one it is false: the first copy's window comes to the front and gets the text, here a file to open, and the second one leaves.

If the first copy is just closing, the second waits until it is gone, up to 30 seconds, and then is the first. `ui_only_copy_answered` tells whether the other copy took the text: after a false from both, it hangs or takes too long to close, and a message box should say so.

```c
const char *handed;
if (im_second_start(u, &handed) && handed[0]) open_file(a, handed);
```

In the copy that runs, `im_second_start` is true once for each such start. Call it in every frame, before the first panel.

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
| `im_jobs_wait`, `im_jobs_left` | How long the closed window waits for jobs that do not stop, and whether one was left running |
| `im_job_start`, `im_job_done`, `im_job_progress`, `im_job_stop`, `im_job_stopping`, `im_job_report` | Slow work on another thread: [slow work](slow_work.md) |
| `im_wake` | From a thread of your own: run a frame soon |
| `im_mouse_at`, `im_follow_mouse` | Where the mouse is in the window; runs the frame function whenever it moves |
| `im_menu_open` | Whether a menu or drop-down list is open |
| `im_later` | Runs a function after this frame. Open a system dialog of your own in one |
| `im_show` | After a widget in a panel that scrolls: scrolls until it is in view |
| `im_row_buttons_width` | How much of a row's right end its buttons cover, for cells of your own |
| `im_term_send`, `im_term_title` | Types text into a terminal's program; what the program calls its window |

### For tests

An app can be tested without a window: `im_start`, then the calls in [ui.h](../src/ui.h) that a window would make, such as `ui_mouse_down`, `ui_key` and `ui_tick`.

| Function | What it does |
| --- | --- |
| `im_find` | A widget that shows now, by its panel and its variable, or its text, icon or hover text. `ui_where` says where it is |
| `im_last`, `im_panel_where`, `im_row_button_where` | The widget just called; where a panel is; where a row's button is |
| `im_run_later` | Runs what `im_later` was given: without a window, that waits |
| `im_asking`, `im_answer` | Which file dialog would open now; closes it as if the user had chosen these files, or none |
| `ui_shot` | Draws a frame into a PNG, or with `NULL` nowhere: your draw functions run in it, and not in `ui_tick` |

After `im_wake`, a frame runs once more than 0.1 seconds have gone by, so tick 0.2.

[im.h](../src/im.h) has every function with its exact parameters.
