/* tree.c - im_tree: a list whose rows are the nodes of open folders. */
#include "list.h"
#include <stdlib.h>

static bool has_kids(const ui_w *w, int i) { return i + 1 < w->nnodes && w->nodes[i + 1].depth > w->nodes[i].depth; }
static void find_rows(ui_w *w) {
    int hide = 1 << 30;
    w->rows = 0;
    for (int i = 0; i < w->nnodes; i++) {
        if (w->nodes[i].depth > hide) continue;
        hide = w->open[i] ? 1 << 30 : w->nodes[i].depth;
        w->map[w->rows++] = i;
    }
    w->hi = w->rows ? w->rows - 1 : 0;
}
static void set_nodes(ui_w *n, const ui_node *nodes, int count) {
    free(n->map);
    free(n->open);
    n->nodes = nodes, n->nnodes = count;
    n->map = calloc((size_t)count + 1, sizeof *n->map);
    n->open = calloc((size_t)count + 1, sizeof *n->open);
    if (!n->map || !n->open) abort();
    for (int i = 0; i < count; i++) n->open[i] = nodes[i].depth == 0;
    find_rows(n);
    n->val = n->scroll = n->scroll_to = 0;
    n->p->u->dirty = true;
}
static int selected(const ui_w *w) { return w->rows ? w->map[(int)w->val] : -1; }
static void flip(ui_w *w, int at) {
    int node = w->map[at], sel = selected(w);
    w->open[node] = !w->open[node];
    find_rows(w);
    for (int i = 0; i < w->rows && w->map[i] <= sel; i++) w->val = i; /* a hidden selection moves up to its folder */
    w->p->u->dirty = true;
    if (selected(w) != sel) ui_w_changed(w);
}
static void draw_row(ui *u, ui_w *w, ui_rect q, int row) {
    int n = w->map[row];
    bool sel = row == (int)w->val;
    float ax = q.x + 4 + 16 * (float)w->nodes[n].depth;
    if (has_kids(w, n)) ui_arrow(u, (ui_rect){ax, q.y, 14, q.h}, w->open[n] ? A_DOWN : A_RIGHT, C(u, sel ? UI_select_text : UI_edge));
    if (w->nodes[n].icon) ui_icon(u, w->nodes[n].icon, (ui_rect){ax + 15, q.y + (q.h - 18) / 2, 18, 18});
    ax += w->nodes[n].icon ? 38 : 18;
    ui_text(u, (ui_rect){ax, q.y, q.x + q.w - ax - 4, q.h}, w->nodes[n].name, C(u, sel ? UI_select_text : UI_text), UI_LEFT);
}
static void press(ui *u, ui_w *w, float x, float y, int clicks, int mods) {
    int i, c;
    if (ui_list_at(w, x, y, &i, &c) && has_kids(w, w->map[i])) { /* its arrow, or a double click anywhere */
        float ax = ui_list_body(w).x + 4 + 16 * (float)w->nodes[w->map[i]].depth;
        if (clicks == 2 || (x >= ax && x < ax + 16)) {
            flip(w, i);
            return;
        }
    }
    ui_list_press(u, w, x, y, clicks, mods);
}
static bool key(ui *u, ui_w *w, int vk, int mods) {
    bool go = vk == VK_SPACE || vk == VK_RETURN;
    if (!w->rows || (vk != VK_LEFT && vk != VK_RIGHT && !go)) return ui_list_key(u, w, vk, mods);
    int n = selected(w), i = (int)w->val;
    if (has_kids(w, n) && (go || w->open[n] == (vk == VK_LEFT))) flip(w, i);
    else if (vk == VK_LEFT && w->nodes[n].depth > 0) { /* already closed: go to the folder it is in */
        while (i > 0 && w->nodes[w->map[i]].depth >= w->nodes[n].depth) i--;
        ui_list_pick(w, i, UI_ROW_KEY, -1, mods);
    } else if (vk == VK_RETURN) ui_list_pick(w, i, UI_ROW_ENTER, -1, mods);
    return true;
}
static void freed(ui_w *w) {
    free(w->map);
    free(w->open);
}
static const ui_kind tree = {UI_LIST_PARTS, .press = press, .key = key, .row = draw_row, .freed = freed};

bool im_tree(ui *u, im_pos pos, float w, float h, const ui_node *nodes, int count, int *node) {
    static const ui_column one = {NULL, 0, false};
    bool now;
    ui_w *n = ui_w_get(u, &tree, pos, w, h, node, NULL, &now);
    n->cols = &one, n->ncols = 1;
    if (n->nodes != nodes || n->nnodes != count) set_nodes(n, nodes, count);
    if (now) *node = selected(n);
    else if (*node != selected(n))
        for (int i = 0; i < n->rows; i++) /* one in a closed folder keeps the old row lit */
            if (n->map[i] == *node) ui_set_value(n, i);
    return now;
}
