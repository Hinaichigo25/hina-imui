/* date.c - im_date: a date with a small month to pick it from, and im_time: hours and minutes. Tables use the month too. */
#include "widget.h"
#include <math.h>
#include <stdio.h>

/* ---- days: a date is year * 10000 + month * 100 + day ---- */
int ui_week_start = -1; /* 0 Monday .. 6 Sunday; -1: as Windows is set up */
static int day_number(int date) { /* days since 1970-01-01 */
    int y = date / 10000, m = date / 100 % 100, d = date % 100;
    y -= m <= 2;
    int era = (y >= 0 ? y : y - 399) / 400, yoe = y - era * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}
static int date_of(int days) {
    int z = days + 719468, era = (z >= 0 ? z : z - 146096) / 146097, doe = z - era * 146097;
    int yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    int d = doy - (153 * mp + 2) / 5 + 1, m = mp < 10 ? mp + 3 : mp - 9, y = yoe + era * 400 + (m <= 2);
    return y * 10000 + m * 100 + d;
}
static int in_limits(int date) { return date < 10101 ? 10101 : date > 99991231 ? 99991231 : date; }
int ui_date_add(int date, int days) { return in_limits(date_of(day_number(date) + days)); }
static int month_of(int date) { return date / 10000 * 12 + date / 100 % 100 - 1; } /* months since year 0 */
static int week_start(void) {
    DWORD first = 0;
    if (ui_week_start >= 0) return ui_week_start;
    GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_IFIRSTDAYOFWEEK | LOCALE_RETURN_NUMBER, (WCHAR *)&first, sizeof first / sizeof(WCHAR));
    return (int)(first % 7);
}
int ui_date_valid(int date) { /* the nearest real day: February 31 becomes its last day */
    int y = date / 10000, m = date / 100 % 100, d = date % 100;
    y = y < 1 ? 1 : y > 9999 ? 9999 : y, m = m < 1 ? 1 : m > 12 ? 12 : m, d = d < 1 ? 1 : d;
    int next = m == 12 ? (y + 1) * 10000 + 101 : y * 10000 + (m + 1) * 100 + 1, last = date_of(day_number(next) - 1) % 100;
    return y * 10000 + m * 100 + (d > last ? last : d);
}
int ui_today_is = 0; /* for tests: the date that counts as today; 0 asks Windows */
static int today(void) {
    SYSTEMTIME t;
    if (ui_today_is) return ui_today_is;
    GetLocalTime(&t);
    return t.wYear * 10000 + t.wMonth * 100 + t.wDay;
}

/* ---- the month: below `field`, or above it where there is no room ---- */
#define CELL_W 26.0f
#define CELL_H 20.0f
#define HEAD 24.0f
#define FOOT 24.0f /* the Today button */
ui_rect ui_month_rect(const ui *u, ui_rect field) {
    float w = 7 * CELL_W + 12, h = HEAD + CELL_H * 7 + 6 + FOOT, y = field.y + field.h - 1;
    if (y + h > u->h) y = fmaxf(0, field.y - h + 1);
    return (ui_rect){fmaxf(0, fminf(field.x, u->w - w)), y, w, h};
}
static int first_shown(int month) { /* the day in the top left corner */
    int first = day_number(month / 12 * 10000 + (month % 12 + 1) * 100 + 1), weekday = ((first + 3) % 7 + 7) % 7; /* 1970-01-01 was a Thursday; 0 is Monday */
    return first - ((weekday - week_start()) % 7 + 7) % 7;
}
static ui_rect today_button(ui_rect r) { return (ui_rect){r.x + 1, r.y + r.h - FOOT, r.w - 2, FOOT - 1}; }
static ui_rect month_arrow(ui_rect r, int i) { return (ui_rect){i ? r.x + r.w - HEAD - 2 : r.x + 2, r.y + 2, HEAD, HEAD - 2}; }
static int day_at(const ui *u, ui_rect field, int month, float x, float y) { /* the date there, or 0 */
    ui_rect r = ui_month_rect(u, field);
    float gx = r.x + 6, gy = r.y + HEAD + CELL_H + 2;
    if (x < gx || y < gy || x >= gx + 7 * CELL_W || y >= gy + 6 * CELL_H) return 0;
    return date_of(first_shown(month) + (int)((y - gy) / CELL_H) * 7 + (int)((x - gx) / CELL_W));
}
void ui_month_draw(ui *u, ui_rect field, int month, int date) {
    static const char *const names[] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
    static const char *const days[] = {"Mo", "Tu", "We", "Th", "Fr", "Sa", "Su"};
    ui_rect r = ui_month_rect(u, field);
    char t[32];
    int first = first_shown(month), over = day_at(u, field, month, u->mx, u->my), now = today();
    ui_fill(u, r, C(u, UI_window));
    snprintf(t, sizeof t, "%s %d", names[month % 12], month / 12);
    ui_text(u, (ui_rect){r.x, r.y + 1, r.w, HEAD}, t, C(u, UI_text), UI_CENTER);
    for (int i = 0; i < 2; i++) {
        ui_rect a = month_arrow(r, i);
        if (ui_in(a, u->mx, u->my)) ui_fill(u, a, C(u, UI_hover));
        ui_arrow(u, a, i ? A_RIGHT : A_LEFT, C(u, UI_text_key));
    }
    for (int i = 0; i < 7; i++)
        ui_text(u, (ui_rect){r.x + 6 + (float)i * CELL_W, r.y + HEAD, CELL_W, CELL_H}, days[(i + week_start()) % 7], C(u, UI_text_dim), UI_CENTER);
    ui_fill(u, (ui_rect){r.x + 6, r.y + HEAD + CELL_H, 7 * CELL_W, 1}, C(u, UI_outline));
    for (int i = 0; i < 42; i++) {
        int d = date_of(first + i);
        ui_rect q = {r.x + 6 + (float)(i % 7) * CELL_W, r.y + HEAD + CELL_H + 2 + (float)(i / 7) * CELL_H, CELL_W, CELL_H};
        bool on = d == date, in = month_of(d) == month;
        if (on || d == over) ui_fill(u, q, C(u, on ? UI_select : UI_hover));
        if (d == now) ui_frame(u, q, C(u, UI_text_key));
        snprintf(t, sizeof t, "%d", d % 100);
        ui_text(u, q, t, C(u, on ? UI_select_text : in ? UI_text : UI_text_dim), UI_CENTER);
    }
    ui_rect b = today_button(r); /* picks today, whatever month is shown */
    ui_fill(u, (ui_rect){r.x + 6, b.y - 1, 7 * CELL_W, 1}, C(u, UI_outline));
    if (ui_in(b, u->mx, u->my)) ui_fill(u, b, C(u, UI_hover));
    ui_text(u, b, "Today", C(u, UI_text_key), UI_CENTER);
    ui_frame(u, r, C(u, UI_edge));
}
/* A click while it is open: the date picked, 0 for a click that picked none, -1 for one beside it. */
int ui_month_press(ui *u, ui_rect field, int *month, float x, float y) {
    ui_rect r = ui_month_rect(u, field);
    if (!ui_in(r, x, y)) return -1;
    for (int i = 0; i < 2; i++)
        if (ui_in(month_arrow(r, i), x, y)) *month = (int)clampd(*month + (i ? 1 : -1), 12, 9999 * 12 + 11), u->dirty = true;
    if (ui_in(today_button(r), x, y)) return today();
    return day_at(u, field, *month, x, y);
}

/* ---- im_date ---- */
static void draw_date(ui *u, ui_w *w, const ui_look *l) {
    ui_rect r = l->r;
    char t[32];
    int d = (int)w->val;
    ui_fill(u, r, C(u, l->hot || u->over == w ? UI_hover : UI_field));
    snprintf(t, sizeof t, "%04d-%02d-%02d", d / 10000, d / 100 % 100, d % 100);
    ui_text(u, (ui_rect){r.x + 6, r.y, r.w - r.h - 8, r.h}, t, l->text, UI_LEFT);
    ui_icon(u, "date", (ui_rect){r.x + r.w - r.h + 2, r.y + 2, r.h - 4, r.h - 4});
    ui_frame(u, r, C(u, u->over == w ? UI_active : UI_edge));
}
static void set_date(ui *u, ui_w *w, int date) {
    w->hit = month_of(date), u->dirty = true;
    ui_w_set(w, date);
}
static void press_date(ui *u, ui_w *w, float x, float y, int clicks, int mods) {
    (void)x, (void)y, (void)clicks, (void)mods;
    u->over = w, w->hit = month_of((int)w->val), u->capture = NULL;
}
static void over_date(ui *u, ui_w *w) { ui_month_draw(u, ui_w_rect(w), w->hit, (int)w->val); }
static bool over_press(ui *u, ui_w *w, float x, float y) {
    int d = ui_month_press(u, ui_w_rect(w), &w->hit, x, y);
    if (d > 0) u->over = NULL, set_date(u, w, d);
    return d >= 0;
}
static void wheel_date(ui *u, ui_w *w, float notches) {
    if (u->over == w) w->hit = (int)clampd(w->hit - (notches > 0 ? 1 : -1), 12, 9999 * 12 + 11), u->dirty = true;
}
static bool key_date(ui *u, ui_w *w, int vk, int mods) {
    (void)mods;
    int d = (int)w->val, by = vk == VK_LEFT ? -1 : vk == VK_RIGHT ? 1 : vk == VK_UP ? -7 : vk == VK_DOWN ? 7 : 0;
    if (vk == VK_RETURN || vk == VK_SPACE) return u->over = u->over == w ? NULL : w, w->hit = month_of(d), u->dirty = true;
    if (vk == VK_PRIOR || vk == VK_NEXT) { /* the same day a month away */
        int m = (int)clampd(month_of(d) + (vk == VK_NEXT ? 1 : -1), 12, 9999 * 12 + 11);
        return set_date(u, w, ui_date_valid(m / 12 * 10000 + (m % 12 + 1) * 100 + d % 100)), true;
    }
    if (by) set_date(u, w, ui_date_add(d, by));
    return by != 0;
}
static const ui_kind date_kind = {.draw = draw_date, .press = press_date, .key = key_date, .wheel = wheel_date, .over = over_date, .over_press = over_press};

bool im_date(ui *u, im_pos pos, float w, int *year, int *month, int *day) {
    bool now;
    ui_w *n = ui_w_get(u, &date_kind, pos, w, ui_row(u) + 4, year, NULL, &now);
    int d = ui_date_valid(*year * 10000 + *month * 100 + *day);
    n->lo = 10101, n->hi = 99991231;
    if (now) d = (int)n->val, *year = d / 10000, *month = d / 100 % 100, *day = d % 100;
    else SET(n->val, d);
    return now;
}

/* ---- im_time: the value is minutes since midnight. w->hit: 0 while the hours are being changed, 1 for the minutes ---- */
static float digit_w(ui *u) { return ui_text_width(u, "0"); }
static void draw_time(ui *u, ui_w *w, const ui_look *l) {
    ui_rect r = l->r;
    char t[24];
    float cw = digit_w(u), x = r.x + 6;
    ui_fill(u, r, C(u, UI_field));
    if (u->focus == w) ui_fill(u, (ui_rect){x + (w->hit ? 3 * cw : 0) - 1, r.y + 3, 2 * cw + 2, r.h - 6}, C(u, UI_select));
    snprintf(t, sizeof t, "%02d:%02d", (int)w->val / 60, (int)w->val % 60);
    ui_text(u, (ui_rect){x, r.y, 6 * cw, r.h}, t, l->text, UI_LEFT);
    for (int i = 0; i < 2; i++) {
        ui_rect q = {r.x + r.w - 18, r.y + (float)i * r.h / 2, 18, r.h / 2};
        ui_fill(u, q, C(u, u->capture == w && u->part == i ? UI_active : l->hot && ui_in(q, u->mx, u->my) ? UI_hover : UI_window));
        ui_frame(u, q, C(u, UI_edge));
        ui_arrow(u, q, i ? A_DOWN : A_UP, C(u, UI_edge));
    }
    ui_frame(u, r, C(u, u->focus == w ? UI_active : UI_edge));
}
static void bump_time(ui_w *w, int by) { /* goes around: after 23 comes 0, and the other part stays */
    int h = (int)w->val / 60, m = (int)w->val % 60;
    if (w->hit) m = ((m + by) % 60 + 60) % 60;
    else h = ((h + by) % 24 + 24) % 24;
    w->hit_row = -1;
    ui_w_set(w, h * 60 + m);
}
static int part_time(ui *u, ui_w *w, float x, float y) { /* 0: the time, 1: up, 2: down */
    (void)u;
    ui_rect r = ui_w_rect(w);
    return x < r.x + r.w - 18 ? 0 : y < r.y + r.h / 2 ? 1 : 2;
}
static void held_time(ui *u, ui_w *w) { if (u->part >= 0) bump_time(w, u->part ? -1 : 1); }
static void press_time(ui *u, ui_w *w, float x, float y, int clicks, int mods) {
    (void)clicks, (void)mods;
    u->part = part_time(u, w, x, y) - 1;
    if (u->part < 0) w->hit = x >= ui_w_rect(w).x + 6 + 2.5f * digit_w(u), w->hit_row = -1;
    held_time(u, w);
}
static bool key_time(ui *u, ui_w *w, int vk, int mods) {
    (void)u, (void)mods;
    int digit = vk >= '0' && vk <= '9' ? vk - '0' : vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9 ? vk - VK_NUMPAD0 : -1;
    if (vk == VK_UP || vk == VK_DOWN) return bump_time(w, vk == VK_UP ? 1 : -1), true;
    if (vk == VK_LEFT || vk == VK_RIGHT) return w->hit = vk == VK_RIGHT, w->hit_row = -1, true;
    if (digit < 0) return false;
    int h = (int)w->val / 60, m = (int)w->val % 60, most = w->hit ? 59 : 23, v = w->hit_row >= 0 ? w->hit_row * 10 + digit : digit;
    bool done = w->hit_row >= 0 || digit > most / 10; /* a 7 cannot start an hour: it is 07 */
    if (v > most) v = most;
    if (w->hit) m = v;
    else h = v;
    w->hit_row = done ? -1 : digit;
    if (done && !w->hit) w->hit = 1; /* on to the minutes */
    return ui_w_set(w, h * 60 + m), true;
}
static void wheel_time(ui *u, ui_w *w, float notches) { (void)u; bump_time(w, notches > 0 ? 1 : -1); }
static const ui_kind time_kind = {.draw = draw_time, .press = press_time, .held = held_time, .key = key_time, .wheel = wheel_time, .part = part_time, .quiet = true};

bool im_time(ui *u, im_pos pos, int *hour, int *minute) {
    bool now;
    ui_w *n = ui_w_get(u, &time_kind, pos, ceilf(5 * digit_w(u)) + 34, ui_row(u) + 4, hour, NULL, &now);
    int v = (int)clampd(*hour, 0, 23) * 60 + (int)clampd(*minute, 0, 59);
    n->lo = 0, n->hi = 1439;
    if (n->fresh) n->hit_row = -1;
    if (now) v = (int)n->val, *hour = v / 60, *minute = v % 60;
    else SET(n->val, v);
    return now;
}
