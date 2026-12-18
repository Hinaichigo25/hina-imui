# Changes

The middle number goes up when an app may have to change its code, the last one when it does not.

## Not released yet

- Pictures from memory, of any size, with zoom, turns, flips and transparency: `ui_draw_picture`, `ui_opacity`.
- `im_canvas`: a drawing that gets the whole mouse, with drags, double clicks, the middle button and the wheel.
- Keyboard shortcuts with `im_key`, and files dropped on the window with `im_dropped`.
- The window: fullscreen, size and smallest size, a separate taskbar title, its `HWND`, and the exe's own icon.
- `im_cursor`, `im_mouse_at`, `im_follow_mouse`, `im_menu_open`, `im_focused`, and `im_later` for system dialogs.
- Dialogs with `im_dialog`. With `UI_MODAL` the rest of the window waits until it is closed. `im_focus` puts the keyboard on a
  widget, and can select part of a text box.
- `im_row`: what was done to a list's row, such as a double click, or a click on the one already selected.
- `im_place` and `ui_body`: panels exactly where your code says, for toolbars and side bars.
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
