# Changes

The middle number goes up when an app may have to change its code, the last one when it does not.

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
