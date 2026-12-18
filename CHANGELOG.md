# Changes

The middle number goes up when an app may have to change its code, the last one when it does not.

## Not released yet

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
