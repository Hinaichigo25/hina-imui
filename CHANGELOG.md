# Changes

The middle number goes up when an app may have to change its code, the last one when it does not.

## 0.5.7

New widgets and pieces:

- `im_chips`: short texts in boxes that flow over several lines, to click, select or take away.
- `im_number` can be typed into: click the number, or just type a digit.
- `im_markdown` draws tables. `im_show_heading` and `im_show_byte` scroll it to a place.
- `im_line_chart_x`: a line chart whose places are not the same distance apart.
- `im_pick_save` asks where to save, and `im_pick_files` for several files.
- `ui_polygon`, `ui_lines`, `ui_ring` and `ui_dashes` for drawing, and `ui_scale`.

Keyboard and mouse:

- A click on a splitter leaves the keyboard where it was: Tab still reaches it. `im_splitter_done` is true once when the user
  let go of it.
- `im_free_arrows`: Up and Down are not for this text box. `im_no_focus`: a click on this widget does not take the keyboard.
  `im_no_wheel`: the wheel is for the panel around it.
- `UI_FIRST` lets `im_key` have a key before a terminal gets it.
- `im_confirm_final`: like `im_confirm`, but Enter does not say yes.

Panels and windows:

- `im_move` moves a panel once, `im_pad` changes the room around its widgets, and `im_room` says how much they have.
- `im_dialog` takes a new width and height when it opens again.
- `im_window_show(u, false)` in the first frame: the window never appears until it is shown.
- `im_term_news`: the program in a terminal wrote something.
- A table's cell can be `fixed` and have a `color`. `im_mouse` has the widget's size. `im_row_buttons_width`.
- There is no limit of 64 icons any more: those after the 64th were not drawn.

For testing and finding mistakes:

- `im_find`, `im_row_button_where`, `im_run_later`, `im_asking` and `im_answer`, and `ui_shot` without a file.
- A library built for debugging reports an `im_button_text` that no button took.

## 0.5.6

- `im_jobs_wait`: how long a closed window waits for jobs that do not stop. After that `im_run` returns and
  `im_jobs_left` is true. Without the call it waits as long as it takes, as before.
- `ui_only_copy` waits for a copy that is just closing, up to 30 seconds, and then this one is the first. It gave up
  after 3 seconds, and the user saw nothing. `ui_only_copy_answered` tells whether the other copy took what was handed
  over: false when it hangs.
- `im_list` with `NULL` for the row shows rows without marking one. It crashed.
- A terminal that is not shown is kept up with: it answers its program, and its output no longer piles up in memory.
- Shift+Enter in a terminal sends Esc and Enter, as Alt+Enter does: a new line in programs whose prompt has several.

## 0.5.5

- The month of `im_date` and of a table's date column has a Today button at its bottom. It picks today's date by the PC's
  clock, whatever month is shown.

## 0.5.4

- `im_fit` copies a text into a smaller buffer of yours and cuts it between characters, as for a table cell's text.
  The examples use it: `snprintf` there cut a character in half, and gcc 16 warned about it.
- `ui_get_text` with a buffer that is too small gave an empty text for a text box and a wrong length for the others.
  It now gives the part that fits, cut between characters, and its length.
- `build.bat` uses GCC 16.2 in `C:\mingw64-16.2` if it is there.

## 0.5.3

- The demo has a second page with the widgets of 0.5.2: search box, date and time, table, charts, Markdown beside its
  editor with a splitter between them, a terminal, a picture, a canvas to draw on, a dialog, and the tray icon,
  notification, file dialog and confirmation. `--page 2` takes its picture.
- Builds without warnings about the time box with gcc 16.

## 0.5.2

- Large pictures with transparency load faster: 24 megapixels in 83 ms instead of 127. They look the same.
- `im_pick_file` and `im_pick_folder`: Windows' own dialogs for choosing a file or folder. `im_picked` gives the path.
- `im_copy_text`: text to the clipboard. Copying, also from a text box, now tries again when another program is using the clipboard.
- `im_scroll`: a panel, area or dialog scrolls when its widgets are taller than it. `im_show` scrolls to a widget.
- `im_splitter`: a bar to drag between two parts of the window. The layout file remembers where it is.
- `im_confirm` and `im_confirmed`: a short question with a yes and a cancel button, in one line each.
- `im_tab_buttons`: an X on each tab, a + after the last, and a dot for something new.
- `im_row_buttons`: small icons at the end of the row under the mouse, in lists, trees and tables.
- `im_canvas_keys`: a canvas takes the whole keyboard, for an editor or a terminal of your own.
- `im_picture`, `ui_draw_picture_file` and `ui_picture_load`: pictures straight from PNG, JPEG and other files.
- `im_editor`: a text box with many lines. `im_search`: a text box that lists what fits the typed text.
- `im_date` and `im_time`: a date picked from a month, and a time.
- `im_table`: a list whose cells are typed in, ticked or picked where they are, with money, dates, choices, a totals row
  and a row for adding.
- `im_line_chart` and `im_bar_chart`: lines over time and bars against a target, with the values at the mouse.
- `im_markdown`: Markdown to read, with links to click and text to select. `ui_open_url` opens web and mail links.
- `im_terminal`: runs a program and shows its screen, with colors, selection, pasting and lines to scroll back through.
- Outside the window: `im_tray` (an icon beside the clock with a menu), `im_window_show`, `im_notify`, `ui_only_copy` with
  `im_second_start` (one running copy that gets what a second start was given), and `ui_autostart` (start with Windows).
- New icons: `add`, `ok`, `cancel`, `date`.
- New files: `src/ui_dialog.c`, `src/ui_shell.c`, `src/ui_term.c`, and in `src/widgets`: `chart.c`, `confirm.c`, `date.c`,
  `markdown.c`, `picture.c`, `splitter.c`, `table.c`, `terminal.c`. If you build without CMake, compile them too.

## 0.5.1

- The font is Departure Mono at 11 px instead of VT323 at 18 px: a pixel font that is fully sharp. Text is a little narrower.
  If your app has its own theme file, set `font_size = 11` there. `VT323-Regular.ttf` is no longer included.
- Centered text is no longer blurred when the space left over beside it is an odd number of pixels.
- `render = auto` in a theme is now always smooth.
- New themes are easy to add: every `.ini` in `ui/themes` shows up in a menu that calls `im_menu_themes`, also while the app is
  running. Themes have a `name` line for it, and [docs/themes.md](docs/themes.md) explains all lines.
- `ui_used_theme`: the name of the theme in use, to remember it until the next start.
- What a theme file leaves out is now as in the dark theme, instead of staying as it was in the theme before.
- Inside the library, each kind of widget has its own file in `src/widgets`. Nothing changes for apps. If you build without
  CMake, compile those files too.

## 0.5.0

Less to write, and about 40% less time for drawing a frame.

**Change in your app:**

- The frame function has no `seconds` any more: `static void frame(ui *u, void *data)`. Where you used it, call `im_seconds(u)`.
- Exact places are one value now: `im_icon_button(u, 8, 6, ...)` becomes `im_icon_button(u, im_at(8, 6), ...)`. `IM_BELOW` and
  `IM_RIGHT` stay as they are. A function of your own that takes `float x, float y` and gets one of them takes `im_pos at`.
- `first ? IM_BELOW : IM_RIGHT` works now.

**New:**

- `im_run`: the whole start of an app in one call. The steps it does are still there for apps that need them.
- `im_area`: a plain part of the window, such as a toolbar or side bar.
- `ui_use_theme(u, "tan")`: changes the theme by its name.
- `im_tick_panel`: a menu item that opens and closes a panel.
- A `dice` icon.
- `hina_imui_files(myapp ui)` works before the folder exists.
- Texts that were drawn before are kept ready, instead of prepared again for every frame.
- An app where nothing happens sleeps completely. Before, it woke up 20 times a second to look around.
- Fixed: without its font files an app opened in some other font. Now `ui_create` returns `NULL`, as it was meant to, and
  `im_run` says which folder is missing.
- `im_again_in` keeps the right time for waits of any length.
- The [tutorial](docs/tutorial.md) is shorter, and [slow work](docs/slow_work.md) has a page of its own.

## 0.4.0

- Pictures from memory, of any size, with zoom, turns, flips and transparency: `ui_draw_picture`, `ui_opacity`.
- `im_canvas`: a drawing that gets the whole mouse, with drags, double clicks, the middle button and the wheel.
- Keyboard shortcuts with `im_key`, and files dropped on the window with `im_dropped`.
- The window: fullscreen, size and smallest size, a separate taskbar title, its `HWND`, and the exe's own icon.
- `im_cursor`, `im_mouse_at`, `im_follow_mouse`, `im_menu_open`, `im_focused`, and `im_later` for system dialogs.
- Dialogs with `im_dialog`. With `UI_MODAL` the rest of the window waits until it is closed. `im_focus` puts the keyboard on a
  widget, and can select part of a text box.
- `im_row`: what was done to a list's row, such as a double click, or a click on the one already selected.
- `im_multi`: several selected rows in a list, with Ctrl, Shift and Ctrl+A.
- `im_rows`: a list with its own row height that draws its own cells. `im_column` and `im_hover_cell` tell which cell.
- `im_show_row`, `im_first_row` and `im_rows_added`: scroll to a row, and stay in place while rows come and go.
- `im_text`: text in several lines, as tall as it needs. `ui_text_wrapped` and `ui_text_height` for your own drawings.
- `im_tip`: hover text for any widget, also in several lines.
- `im_closing`: the app can ask before its window closes. `ui_quit` never asks.
- Menus: submenus with `im_submenu`, gray items with `im_disabled`, and shortcuts at the right after a `\t`. Up to 64 items.
- `im_canvas` reports right clicks, and drags with the right or middle button.
- Menus and drop-down lists taller than the window scroll, with the wheel or the arrow keys.
- Fixed: labels that move are used again instead of made anew, and widgets that are gone for long are freed.
- Fixed: a panel that fits its contents still does after its width was changed.
- Fixed: arrow keys in a menu keep their place while the mouse rests on it, Alt+F4 works while a menu is open, and a
  right-click menu closes with its widget.
- Fixed: the menu titles are in place at once when a maximized window is restored.
- Fixed: `im_disabled` before a menu item made the next widget gray instead.
- `im_place` and `ui_body`: panels exactly where your code says, for toolbars and side bars.
- `ui_get_place` and `ui_set_place`: the window opens where it was, also maximized.
- `im_focus_none`: takes the keyboard away from every widget. A list that got it from `im_focus` now leaves Space, Enter and so
  on to the app's `im_key`, as after a click.
- A list's column with a negative width is hidden, and the others keep their numbers.
- `im_button_text`: text beside the icon in a button, for the rare one that needs it. Icons stay the standard.
- `im_again_in`: runs the frame function again after some time, without using the processor until then.
- `seconds` can now be more than 0 in any call, also one for a click. Added up, it is still the time that passed.
- Long text fits: labels up to 1023 bytes instead of 127. Text that is still too long is cut between characters.
- The taskbar follows when `ui_set_title` changes the name of an open window. Before, it kept the first one.
- The wheel goes to what is under the mouse at that moment, also right after the layout changed.
- New pages: [your first app](docs/tutorial.md) in six steps, and [every widget](docs/widgets.md) with a picture and its code.

## 0.3.1

- The rainbow in sliders and progress bars is made of solid blocks: `rainbow_steps` in the theme file, 0 for the old
  smooth blend.

## 0.3.0

- Icon outlines adapt: light or dark, whichever stands out against what is behind the icon and between its parts. They are
  also sharper. In theme files, `icon_light` and `icon_dark` replace `icon_line` and `icon_edge`.

## 0.2.0

- Automatic placement: `IM_BELOW` and `IM_RIGHT` instead of x and y, `IM_FILL` and `IM_FIT` for sizes, `im_gap`, and
  panels that fit their contents (size 0). Exact positions work as before.
- Panels the layout file does not mention are placed side by side, no longer on top of each other.
- A width or height of 0 or less now means "fill" at exact positions too. Before, it made the widget invisible.
- Builds with Visual Studio 2022 and later.

## 0.1.0

First version.
