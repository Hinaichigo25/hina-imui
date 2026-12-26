/* confirm.c - im_confirm: a short question in front of everything. The library's own dialog, made of the same calls as an app's. */
#include "widget.h"
#include <stdlib.h>
#include <string.h>

static void ask(ui *u, const char *id, const char *question, const char *icon, const char *yes, bool final) {
    struct im_ask *c = &u->im.confirm;
    if (c->open) return; /* one at a time */
    ui_copy(c->id, sizeof c->id, id), ui_copy(c->icon, sizeof c->icon, icon), ui_copy(c->yes, sizeof c->yes, yes);
    ui_set_long(u, &c->text, question);
    c->open = u->im.more = true, c->answered = 0, c->final = final;
}
void im_confirm(ui *u, const char *id, const char *question, const char *icon, const char *yes) { ask(u, id, question, icon, yes, false); }
void im_confirm_final(ui *u, const char *id, const char *question, const char *icon, const char *yes) { ask(u, id, question, icon, yes, true); }
bool im_confirmed(ui *u, const char *id) {
    struct im_ask *c = &u->im.confirm;
    if (!c->answered || strcmp(c->id, id)) return false;
    c->answered = 0, u->im.more = u->dirty = true; /* another frame, so that everything shows what the app now does */
    return true;
}
/* After the app's own calls in each frame. */
void ui_confirm_frame(ui *u) {
    struct im_ask *c = &u->im.confirm;
    if (c->answered && u->im.serial != c->answered + 1) c->answered = 0; /* nobody asked for it in the frame after */
    if (!c->text || !im_dialog(u, "im.confirm", c->yes, u->w < 324 ? u->w - 24 : 300, 0, UI_MODAL, 0xff5a5a, &c->open)) return;
    im_text(u, IM_BELOW, IM_FILL, UI_text, c->text);
    im_gap(u, 6);
    im_button_text(u, c->yes);
    bool yes = im_icon_button(u, IM_BELOW, c->icon, c->final ? NULL : "Enter");
    im_button_text(u, "Cancel");
    if (im_icon_button(u, IM_RIGHT, "cancel", "Esc")) c->open = false;
    if (yes || (!c->final && im_key(u, UI_KEY_ENTER, 0))) c->open = false, c->answered = u->im.serial, u->im.more = true;
}
void ui_confirm_free(ui *u) { free(u->im.confirm.text); }
