# Themes

A theme is one text file with every color and size. Two come with the library, [dark](../ui/themes/dark.ini) and
[tan](../ui/themes/tan.ini). Both have the same lines in the same order; only the values differ.

<img src="widgets/menu-dark.png" width="276" alt="A menu in the dark theme"> <img src="widgets/menu-tan.png" width="276" alt="The same menu in the tan theme">

## Making one

1. Copy `dark.ini` in the `ui/themes` folder next to your app's exe, for example to `ocean.ini`. For a light theme, start from `tan.ini`.
2. Change the name at the top: `name = Ocean`.
3. Pick it in the app's menu. It shows up there by itself, also while the app is running.
4. Change colors in any text editor. Each time you save, the app changes with it.

When you like it, put it in your project's own `ui/themes` folder, so that `hina_imui_files(myapp ui)` copies it at every build.
For a theme that every app should have, put it in the library's [ui/themes](../ui/themes). A test checks that it has all the lines.

The demo can also edit the theme in use: the **Theme colors** window has sliders for each color, and its save button writes the
file and keeps your comments.

A line you leave out is as in the dark theme, and a value that makes no sense is skipped. So a file with three colors works too.

## In your app

`im_menu_themes(u)` in a menu lists every theme in the folder, with a tick at the one in use. It is true when another one was
picked. `ui_used_theme(u)` gives its name, such as `ocean`, to save with your settings; `ui_use_theme(u, name)` brings it back.

## What each line is for

| Colors | For |
| --- | --- |
| `background`, `window` | Behind the windows, and inside windows and menus |
| `field` | Sunken parts: text boxes, lists, tracks |
| `title` | The title strip of a window that is not active |
| `outline`, `edge` | Outlines of windows and menus, and of controls |
| `text`, `text_dim`, `text_key` | Text, hints, and names beside values |
| `active`, `active_text` | The active window and what is ticked or pressed, and the text on it |
| `select`, `select_text` | The selected row, and the text on it |
| `hover` | What the mouse is on |
| `good`, `tag`, `tag_text` | Tags: the outline, the inside, the text |
| `star`, `star_alt`, `texture` | The background's stars, and its lines |
| `guide` | The lines while a window is moved or resized |
| `icon_light`, `icon_dark` | Icon outlines are blended toward one of these, whichever is easier to see there |
| `red`, `orange`, `yellow`, `green`, `cyan`, `blue`, `violet` | The rainbow in sliders and bars, from loud to quiet |

| Sizes | For |
| --- | --- |
| `font_size`, `row_height` | Text, and a line of it. The font is fully sharp at 11, 22 and 33. The row should be at least 1.5 times the text |
| `title_height`, `line`, `frame` | The title strip, the thickness of outlines, the border around the app |
| `button`, `icon`, `scrollbar` | The size of icon buttons, of the icon in them, and the width of scroll bars |
| `icon_shade` | How far icon outlines go toward `icon_light` or `icon_dark`, in percent |
| `rainbow_steps` | The number of solid colors in the rainbow; 0 blends them smoothly |
| `grid`, `gap` | Windows move in steps of `grid`, and a short line shows when two are `gap` apart |
| `shadow` | A hard shadow under windows, 0 for none |

| Other | For |
| --- | --- |
| `name` | What menus call the theme |
| `render` | `auto` and `smooth` for smooth text, `sharp` for hard edges |
| `style` | The background: `stars`, `rainbow stars`, `constellations`, `grid`, `horizon`, `plain` |
| `brightness` | Of that background, 0 to 100 |
