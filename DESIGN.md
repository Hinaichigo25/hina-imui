# How hina-imui looks and works

## Changing the look

The demo (`build.bat`) reads these files from the source folder and picks up a saved edit within about a quarter of a second.

| To change | Edit |
| --- | --- |
| Colors, sizes, font size, background | [themes/dark.ini](ui/themes/dark.ini), [themes/tan.ini](ui/themes/tan.ini) |
| Where windows sit and how they follow the main window | [layout.ini](demo/layout.ini) |
| Icons | [icons/*.svg](ui/icons) in any text or vector editor |
| What is inside each window | [demo.c](demo/demo.c), then rebuild |
| How a kind of widget looks or reacts | Its file in [src/widgets](src/widgets), such as `knob.c`, then rebuild |

Inside the demo: **Theme colors** edits the colors live, and File > Save theme writes them back to the theme file
with its comments kept. File > Save layout does the same for window positions.
[Themes](docs/themes.md) explains every line of a theme and how to make a new one.

Icons use a small part of SVG: `path`, `rect`, `circle`, `line`, with `fill`, `stroke` and `stroke-width`.
With `stroke="currentColor"` on the `<svg>`, the outlines adapt. Each is a shade of the shape's own color, blended by
`icon_shade` percent toward the theme's `icon_light` or `icon_dark`, whichever has more contrast: around the icon with what
is behind it (so it changes on a pressed button), and between two shapes with the shapes themselves. Colored lines get an
outline too. A line without a color of its own, such as the clock's hands, is a shade of the shape it is drawn on.
Transforms, groups with their own colors, gradients and text are ignored, so flatten those before saving.

## The look

**Icons are the focus.** This is the main rule of the look, for the library and for every app that uses it:

- A button is an icon. Its name, and its shortcut, are in the hover text.
- If no icon fits, draw one (a small SVG file), rather than writing a word. One icon means one thing in the whole app.
- No label beside a button that only repeats its name.
- Text inside a button (`im_button_text`) is an extra, for the rare button whose icon cannot say it all, such as how many files
  it changes. The icon stays in it. There is no button with only text.

The rest:

- Black background, dark purple windows, thin outlines, square corners. Color comes from icons, the small square in
  each title, and the pink active window.
- Two kinds of title bar: with collapse and close buttons, and static.
- The app draws its own title bar, border and window buttons, in the same style as the windows inside it. Nothing of the
  Windows frame shows. Moving, edge resizing and Win+arrow keys still work, because the OS window keeps its normal style.
- Words are for checkboxes, lists and menus.
- One rainbow everywhere, violet for quiet to red for loud: slider tracks, the player's bars, Rainbow stars. Its seven
  colors are in the theme file. Sliders and progress bars show it in solid blocks, `rainbow_steps` of them. A slider is
  one piece: its own track fills up. Color sliders show the colors they give, so those stay smooth.
- Options are square boxes with a check mark. "Pick one" is a row of joined icon buttons with one pressed.
- Backgrounds: Stars, Rainbow stars, Constellations, Grid, Horizon, Plain, plus brightness. They never move.
- Font: Departure Mono at 11 px, with BIZ UDPGothic at 12 px for Japanese. Both are stored in `ui/fonts`.
  Chosen for a look between space and retro. Its dots meet the screen's at 11 px and multiples of it; other sizes are soft.
  The file is version 1.500 converted from `.otf` to `.ttf` with fontTools, every shape unchanged: Windows draws the `.otf`
  with soft edges even at 11 px. Until 0.5 the font was VT323, which blurred at every size but 25 px.
- The layout is mostly fixed. Resizing moves windows with an edge (`right`, `bottom`) or stretches them
  (`grow-x`, `grow-y`); nothing is zoomed.
- Windows move by their title and resize by any edge or corner; the edge lights up green, and no grip is drawn.
- Windows sit on a fine grid (`grid`, 6 px), and follow the app's size in whole grid steps, so they can always line up
  exactly. While dragging or resizing, a green line runs along every edge that is level with, or touching, another
  window's edge, and a short one bridges the usual `gap`. The lines only show; they never pull.

## How it works

| File | Job |
| --- | --- |
| `src/direct_c.h` | Direct2D and DirectWrite calls from C, since Microsoft's headers only offer them to C++ |
| `im.h`, `im.c` | What an app uses: the UI as one function that runs for every frame |
| `ui.h` | The base under it: app, theme, files, custom drawing, input |
| `widgets/*.c` | One file for each kind of widget: its call, its look, its mouse and keyboard |
| `ui.c` | Windows, menus, and which widget gets the keyboard and mouse. No OS window, so tests drive it directly |
| `ui_draw.c` | Direct2D and DirectWrite drawing, SVG icons, backgrounds, menus |
| `ui_pic.c` | Pictures from memory and from files: uploading, very large ones in parts, drawing |
| `ui_dialog.c` | Windows' own dialogs for files and folders, and the clipboard |
| `ui_shell.c` | Outside the window: tray icon, notifications, one running copy, starting with Windows |
| `ui_term.c` | A terminal's screen: what a program's output makes of rows and columns. `widgets/terminal.c` shows it |
| `ui_theme.c` | Reading, saving and watching the `.ini` files |
| `ui_win.c` | The Win32 window, display scaling, Japanese input, PNG shots |

Win32, Direct2D and DirectWrite are part of Windows, so an app ships no UI DLLs: only the two fonts, which can
later be built into the exe. SDL3 was considered for the window and left out, because the library is
Windows-only anyway and it would add a DLL.

An app writes its UI as one function, with its own variables holding every value:

```c
if (im_range(u, im_at(10, 32), 232, &d->shortest, &d->longest, 0, 240, "Only sounds this long")) refill(d);
im_label(u, im_at(42, 8), 200, UI_text, "%.0f to %.0f seconds", d->shortest, d->longest);
```

- It looks like a UI that redraws all the time, but a frame runs only when something happens, so an idle app uses no CPU.
- After a change it runs twice: once to report the change, once so that everything shows the result.
- Work belongs inside an `if` that a widget returned true for, never directly in the frame.
- A widget needs no name, and keeps its cursor, scrolling and so on. At an exact position it is known by that position;
  placed with `IM_BELOW` or `IM_RIGHT`, by the variable or text it shows, so it can move when others appear above it.
- A line's height is only known at its end, so when one changes, the frame runs once more to center its widgets.
- `im_again` keeps frames coming (about 60 a second) while something plays or progresses. `im_again_in` asks for one after
  some time, and the window sleeps until then.
- A modal dialog is always the last panel in `u->panels`. Input looks at `ui_modal` first, so nothing behind it reacts.
- Slow work goes in a job: `im_job_start` runs a function on another thread, and `im_job_done` is true once when its
  result is ready. Until then its data belongs to the thread, so no locks are needed. `im_wake` is for an app's own threads.
- Filling list rows and custom drawing are still functions you pass in, because they run while painting.

Widgets so far:

| Kind | Widgets |
| --- | --- |
| Buttons | icon button, toggle (stays pressed), joined choice, checkbox |
| Values | slider, color slider, two-handle range, knob, number box, rating from -3 to 3 |
| Showing | label, progress bar, level meter with peak hold, custom drawing (can be clicked and dragged, for seeking) |
| Data | list (rows are asked for only while visible, columns sort), tree, tags, tabs, drop-down |
| Text | one-line text box with undo and Japanese input |
| Menus | menu bar, right-click menu, with icons, ticks and sliders |

### Adding a kind of widget

1. Copy a small file in [src/widgets](src/widgets), such as `knob.c`, and change it. At its middle is a `ui_kind`, a list of what
   the widget can do: `draw`, `press`, `drag`, `key`, `wheel` and so on. Leave out what it does not need.
2. Add the file to `CMakeLists.txt`, and its call to [im.h](src/im.h).
3. Add an example to `docs/widgets.c` and `docs/widgets.md`. A test fails until it is there.

Nothing else has a list of the widgets. [widget.h](src/widgets/widget.h) has the shared pieces: arrows, the check mark, the
slider's track, and what keeps the app's variable and the widget the same. Two kinds reach outside their file: an open
drop-down list is a menu, so it is in `ui.c` and `ui_draw.c`, and `tree.c` builds on `list.c`.

## Checking it

[tests/t_imui.c](tests/t_imui.c) covers input, text editing, files and drawing without a window.
[tests/t_docs.c](tests/t_docs.c) checks that the code in [docs](docs) is real: every example there is compiled from
`docs/widgets.c` or `docs/tutorial/*.c`, and every function in `im.h` has to be in `docs/widgets.md`. After changing
the look or an example, `build.bat docs` draws the pictures again.

Pictures and speed of the demo:

```bat
bin\imui_demo.exe --shot shot.png --scale 1.5 --background grid
```

```bat
bin\imui_demo.exe --bench
```

## Not done

- One font size for a whole app, and only the two fonts that come with it.
- No screen-reader support. It would have to be written (UI Automation).
- No column resizing in lists and tables.
- The Markdown viewer draws no tables and no pictures. The terminal does not report the mouse to programs, and lines do
  not flow again when it changes width.
- The tray icon, notifications and the terminal's program are tested through their inner parts; the icon beside the clock
  itself still needs a look by hand.
- Windows only.
- Mixed-scale monitors and typing with a real Japanese IME still need a check by hand.
