/* list.h - what tree.c uses of list.c. */
#ifndef HINA_IMUI_LIST_H
#define HINA_IMUI_LIST_H
#include "widget.h"

void ui_list_draw(ui *u, ui_w *w, const ui_look *l);
void ui_list_press(ui *u, ui_w *w, float x, float y, int clicks, int mods);
void ui_list_drag(ui *u, ui_w *w, float x, float y);
void ui_list_held(ui *u, ui_w *w);
bool ui_list_key(ui *u, ui_w *w, int vk, int mods);
void ui_list_wheel(ui *u, ui_w *w, float notches);
int ui_list_part(ui *u, ui_w *w, float x, float y);
bool ui_list_right(ui *u, ui_w *w, float x, float y);
bool ui_list_menu_at(const ui_w *w, ui_rect *r);
void ui_list_tick(ui *u, ui_w *w, double s);
bool ui_list_moves(const ui_w *w);
void ui_list_pick(ui_w *w, int row, int did, int col, int mods); /* the user did UI_ROW_... to this row */
const char *ui_list_tip(const ui *u, const ui_w *w);
int ui_list_button_at(const ui_w *w, float x, float y, int *row); /* which of im_row_buttons' icons is there, or -1 */
#define UI_LIST_PARTS .draw = ui_list_draw, .drag = ui_list_drag, .held = ui_list_held, .wheel = ui_list_wheel, .part = ui_list_part, \
    .right = ui_list_right, .menu_at = ui_list_menu_at, .tick = ui_list_tick, .moves = ui_list_moves, .tip = ui_list_tip, .quiet = true
#endif
