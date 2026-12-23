// Beyond Earth - LVGL renderer. Original code, MIT licence.
// 240x320 portrait panel with rounded corners (radius 30), so text keeps away from the corners.
#include "be_ui.h"
#include "be_art.h"

#include "lvgl.h"
#include <stdio.h>
#include <string.h>

#define W 240
#define H 320
#define MAP_Y 40
#define MAP_H (BE_MAP_H * BEV_TILE)     // 152
#define LIST_Y 42
#define LIST_END 252
#define ROW_H 21
#define VIS 10

static const uint32_t k_col[] = {
    0xe8e6df, 0x6fd08c, 0xff6b5e, 0xf2c14e, 0x7d8597, 0x7cc7ff,
    0x4cc9f0, 0xef476f, 0x8ac926, 0xb388eb,
};
#define BG 0x0b1020
#define PANEL 0x161d33
#define SELBG 0x26345c

static lv_color_t col(int c) { return lv_color_hex(k_col[c < 0 || c > 9 ? 0 : c]); }

static lv_obj_t *s_scr;
static lv_obj_t *s_date, *s_speed, *s_alert, *s_title;
// map screen
static lv_obj_t *s_realm, *s_realm_lbl, *s_info[4];
// list screen
static lv_obj_t *s_body, *s_row_bg[VIS], *s_row_txt[VIS], *s_row_val[VIS], *s_row_bar[VIS], *s_hint, *s_footer;
static lv_obj_t *s_toast, *s_report, *s_report_lbl, *s_help, *s_help_lbl;
static uint32_t s_toast_until;

/* ---------------- pixel scene ---------------- */
static uint16_t s_art[ART_W * ART_H];
static lv_obj_t *s_canvas, *s_stats, *s_stat_val[3], *s_stat_rank[3];
static uint16_t s_stat_buf[STAT_W * STAT_H];
/* ---------------- helpers ---------------- */
static lv_obj_t *label(lv_obj_t *parent, const lv_font_t *f, uint32_t color, int x, int y, int w)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    lv_obj_set_pos(l, x, y);
    if (w > 0) lv_obj_set_width(l, w);
    lv_label_set_text(l, "");
    return l;
}
static lv_obj_t *box(lv_obj_t *parent, int x, int y, int w, int h, uint32_t bg, int radius)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, lv_color_hex(bg), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(o, radius, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    return o;
}
static void show(lv_obj_t *o, bool on)
{
    if (on) lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}
static void set_text(lv_obj_t *l, const char *t)
{
    const char *cur = lv_label_get_text(l);
    if (!cur || strcmp(cur, t)) lv_label_set_text(l, t);
}

/* ---------------- create ---------------- */
void be_ui_create(void)
{
    s_scr = lv_screen_active();
    lv_obj_clean(s_scr);
    lv_obj_set_style_bg_color(s_scr, lv_color_hex(BG), 0);
    lv_obj_set_style_bg_opa(s_scr, LV_OPA_COVER, 0);
    lv_obj_clear_flag(s_scr, LV_OBJ_FLAG_SCROLLABLE);

    s_date = label(s_scr, &lv_font_montserrat_12, k_col[4], 30, 6, 0);
    s_speed = label(s_scr, &lv_font_montserrat_12, k_col[3], 0, 6, 0);
    lv_obj_align(s_speed, LV_ALIGN_TOP_RIGHT, -30, 6);
    s_alert = label(s_scr, &lv_font_montserrat_12, k_col[2], 0, 6, 0);
    lv_obj_align(s_alert, LV_ALIGN_TOP_MID, 0, 6);
    s_title = label(s_scr, &lv_font_montserrat_14, k_col[3], 10, 22, 220);
    lv_obj_set_style_text_align(s_title, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(s_title, LV_LABEL_LONG_SCROLL_CIRCULAR);

    // pixel scene, drawn at 120x76 and shown at 2x
    s_canvas = lv_canvas_create(s_scr);
    lv_canvas_set_buffer(s_canvas, s_art, ART_W, ART_H, LV_COLOR_FORMAT_RGB565);
    lv_obj_set_pos(s_canvas, 0, MAP_Y);
    lv_obj_set_size(s_canvas, W, MAP_H);
    lv_image_set_inner_align(s_canvas, LV_IMAGE_ALIGN_STRETCH);
    lv_image_set_antialias(s_canvas, false);
    // world-share strip above the map, also pixel art at 2x
    s_stats = lv_canvas_create(s_scr);
    lv_canvas_set_buffer(s_stats, s_stat_buf, STAT_W, STAT_H, LV_COLOR_FORMAT_RGB565);
    lv_obj_set_pos(s_stats, (W - STAT_W * 2) / 2, MAP_Y - STAT_H * 2 - 1);   // clear of the rounded corners
    lv_obj_set_size(s_stats, STAT_W * 2, STAT_H * 2);
    lv_image_set_inner_align(s_stats, LV_IMAGE_ALIGN_STRETCH);
    lv_image_set_antialias(s_stats, false);
    for (int k = 0; k < 3; k++) {   // your number and rank beside each icon
        int x = (W - STAT_W * 2) / 2 + STAT_CELL * 2 * k + 13;
        s_stat_val[k] = label(s_scr, &lv_font_montserrat_14, k_col[0], x, MAP_Y - 20, 0);
        s_stat_rank[k] = label(s_scr, &lv_font_montserrat_12, k_col[4], x + 40, MAP_Y - 18, 0);
    }
    s_realm = box(s_scr, 50, MAP_Y + MAP_H + 6, 140, 22, PANEL, 11);
    lv_obj_set_style_border_width(s_realm, 1, 0);
    lv_obj_set_style_border_color(s_realm, lv_color_hex(0x33415f), 0);
    s_realm_lbl = label(s_realm, &lv_font_montserrat_14, k_col[6], 0, 0, 0);
    lv_label_set_text(s_realm_lbl, "Your realm");
    lv_obj_center(s_realm_lbl);
    static const int iy[4] = { 226, 246, 263, 280 };
    for (int i = 0; i < 4; i++) {
        s_info[i] = label(s_scr, i ? &lv_font_montserrat_12 : &lv_font_montserrat_14, k_col[0], 6, iy[i], 228);
        lv_obj_set_style_text_align(s_info[i], LV_TEXT_ALIGN_CENTER, 0);
        lv_label_set_long_mode(s_info[i], LV_LABEL_LONG_SCROLL_CIRCULAR);
        lv_obj_set_height(s_info[i], i ? 15 : 17);   // one line each, never wrap
    }

    // list
    s_body = label(s_scr, &lv_font_montserrat_14, k_col[0], 8, LIST_Y, 224);
    lv_label_set_long_mode(s_body, LV_LABEL_LONG_WRAP);
    for (int i = 0; i < VIS; i++) {
        s_row_bg[i] = box(s_scr, 4, 0, 232, ROW_H - 1, BG, 5);
        s_row_txt[i] = label(s_row_bg[i], &lv_font_montserrat_14, k_col[0], 6, 2, 120);
        lv_obj_set_height(s_row_txt[i], 17);
        lv_label_set_long_mode(s_row_txt[i], LV_LABEL_LONG_WRAP);
        s_row_val[i] = label(s_row_bg[i], &lv_font_montserrat_12, k_col[4], 0, 3, 92);
        lv_obj_set_height(s_row_val[i], 15);
        lv_obj_set_style_text_align(s_row_val[i], LV_TEXT_ALIGN_RIGHT, 0);
        lv_obj_align(s_row_val[i], LV_ALIGN_TOP_RIGHT, -6, 3);
        lv_label_set_long_mode(s_row_val[i], LV_LABEL_LONG_CLIP);
        s_row_bar[i] = lv_bar_create(s_row_bg[i]);
        lv_obj_set_size(s_row_bar[i], 70, 8);
        lv_obj_align(s_row_bar[i], LV_ALIGN_LEFT_MID, 124, 0);
        lv_obj_set_style_bg_color(s_row_bar[i], lv_color_hex(0x2a3350), 0);
        lv_obj_set_style_bg_opa(s_row_bar[i], LV_OPA_COVER, 0);
        lv_obj_set_style_radius(s_row_bar[i], 3, 0);
        lv_obj_set_style_radius(s_row_bar[i], 3, LV_PART_INDICATOR);
        lv_bar_set_range(s_row_bar[i], 0, 100);
    }
    s_hint = label(s_scr, &lv_font_montserrat_12, k_col[5], 8, 256, 224);
    lv_label_set_long_mode(s_hint, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(s_hint, LV_TEXT_ALIGN_CENTER, 0);
    s_footer = label(s_scr, &lv_font_montserrat_12, 0x4a5370, 20, 299, 200);
    lv_obj_set_style_text_align(s_footer, LV_TEXT_ALIGN_CENTER, 0);

    // toast and report overlays
    s_toast = box(s_scr, 8, 200, 224, 26, 0x202a48, 8);
    lv_obj_set_style_border_width(s_toast, 1, 0);
    lv_obj_set_style_border_color(s_toast, lv_color_hex(k_col[3]), 0);
    lv_obj_t *tl = label(s_toast, &lv_font_montserrat_14, k_col[0], 0, 0, 216);
    lv_obj_set_style_text_align(tl, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(tl, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_center(tl);
    show(s_toast, false);
    s_help = box(s_scr, 6, 40, 228, 256, 0x101830, 14);   // covers everything down to the footer
    lv_obj_set_style_border_width(s_help, 2, 0);
    lv_obj_set_style_border_color(s_help, lv_color_hex(k_col[5]), 0);
    lv_obj_set_style_bg_opa(s_help, LV_OPA_COVER, 0);
    s_help_lbl = label(s_help, &lv_font_montserrat_12, k_col[0], 10, 10, 204);
    lv_label_set_long_mode(s_help_lbl, LV_LABEL_LONG_WRAP);
    show(s_help, false);
    s_report = box(s_scr, 6, 40, 228, 240, PANEL, 14);
    lv_obj_set_style_border_width(s_report, 2, 0);
    lv_obj_set_style_border_color(s_report, lv_color_hex(k_col[5]), 0);
    s_report_lbl = label(s_report, &lv_font_montserrat_14, k_col[0], 12, 12, 200);
    lv_label_set_long_mode(s_report_lbl, LV_LABEL_LONG_WRAP);
    show(s_report, false);
}

void be_ui_splash(void)
{
    lv_obj_t *scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, lv_color_hex(BG), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_t *earth = box(scr, 70, 70, 100, 100, 0x1f5f8b, 50);
    box(earth, 18, 22, 40, 28, 0x6a994e, 14);
    box(earth, 52, 58, 30, 22, 0x6a994e, 11);
    box(scr, 176, 64, 18, 18, 0xd0583c, 9);
    lv_obj_t *t = label(scr, &lv_font_montserrat_20, k_col[3], 0, 196, 240);
    lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(t, "BEYOND EARTH");
    lv_obj_t *s = label(scr, &lv_font_montserrat_12, k_col[4], 0, 228, 240);
    lv_obj_set_style_text_align(s, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(s, "From one family to a world on Mars");
}

/* ---------------- render ---------------- */
static void render_header(const be_game_t *g, int speed, bool scene)
{
    char b[32];
    if (scene) snprintf(b, sizeof(b), "%s %d  %s", be_month_name(g->month), g->year, art_daytime_name(lv_tick_get() / 150));
    else snprintf(b, sizeof(b), "%s %d", be_month_name(g->month), g->year);
    set_text(s_date, b);
    static const char *const sp[4] = { LV_SYMBOL_PAUSE, LV_SYMBOL_PLAY, LV_SYMBOL_PLAY LV_SYMBOL_PLAY,
                                       LV_SYMBOL_PLAY LV_SYMBOL_PLAY LV_SYMBOL_PLAY };
    set_text(s_speed, sp[speed & 3]);
    lv_obj_align(s_speed, LV_ALIGN_TOP_RIGHT, -30, 6);
    set_text(s_alert, g->nation[0].war ? "WAR" : "");
    lv_obj_align(s_alert, LV_ALIGN_TOP_MID, 0, 6);
}

static void render_scene(const be_game_t *g, const bev_view_t *v)
{
    uint32_t frame = lv_tick_get() / 150;
    if (v->is_map) {
        int16_t sel = -1;
        // find the selected city from the cursor position
        for (int i = 0; i < BE_CITIES && v->cur_kind == 0; i++)
            if (g->city[i].used && g->city[i].site == BE_SITE_EARTH &&
                g->city[i].x * BEV_TILE + BEV_TILE / 2 == v->cur_x && g->city[i].y * BEV_TILE + BEV_TILE / 2 == v->cur_y) sel = (int16_t)i;
        art_world(s_art, g, sel, v->cur_kind, frame);
        art_stats(s_stat_buf, g);
        lv_obj_invalidate(s_stats);
        int alive = 0;
        for (int n = 0; n < BE_NATIONS; n++) alive += g->nation[n].alive;
        for (int k = 0; k < 3; k++) {
            int32_t val;
            int rank = art_stat_rank(g, k, &val);
            char b[16];
            art_fmt_num(b, sizeof(b), val);
            set_text(s_stat_val[k], b);
            snprintf(b, sizeof(b), "#%d", rank);
            set_text(s_stat_rank[k], b);
            lv_obj_set_style_text_color(s_stat_rank[k], col(rank == 1 ? BEV_C_GOOD : rank == alive ? BEV_C_BAD : BEV_C_ACCENT), 0);
            lv_obj_update_layout(s_stat_val[k]);
            lv_obj_align_to(s_stat_rank[k], s_stat_val[k], LV_ALIGN_OUT_RIGHT_BOTTOM, 3, -1);
        }
    } else {
        art_town(s_art, g, v->scene_city, v->focus, frame);
    }
    lv_obj_invalidate(s_canvas);
    show(s_realm, v->is_map);
    if (v->is_map) {
        lv_obj_set_style_border_color(s_realm, lv_color_hex(v->cur_kind == 1 ? k_col[3] : 0x33415f), 0);
        lv_obj_set_style_border_width(s_realm, v->cur_kind == 1 ? 2 : 1, 0);
    }
    static const int iy_map[4] = { 226, 246, 263, 280 };
    static const int iy_town[4] = { 200, 222, 242, 264 };
    for (int i = 0; i < 4; i++) {
        if (v->scene_menu) { show(s_info[i], false); continue; }
        lv_obj_set_y(s_info[i], v->is_map ? iy_map[i] : iy_town[i]);
        lv_obj_set_style_text_font(s_info[i], i == 0 ? &lv_font_montserrat_14 : &lv_font_montserrat_12, 0);
        set_text(s_info[i], v->info[i]);
        lv_obj_set_style_text_color(s_info[i], col(v->info_color[i]), 0);
    }
}

// layout of one list row: text and value widths, and its height (long text wraps, never cut)
static int row_layout(const bev_row_t *r, int *tw_out, int *vw_out)
{
    const lv_font_t *tf = r->kind == BEV_ROW_HEAD ? &lv_font_montserrat_12 : &lv_font_montserrat_14;
    lv_point_t sz;
    int vw = 0;
    if (r->bar >= 0) vw = 30;
    else if (r->value[0]) {
        lv_text_get_size(&sz, r->value, &lv_font_montserrat_12, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        vw = sz.x + 2;
    }
    int tw = r->bar >= 0 ? 116 : vw ? 218 - vw - 8 : 218;
    if (tw < 60) tw = 60;
    lv_text_get_size(&sz, r->text, tf, 0, 0, tw, LV_TEXT_FLAG_NONE);
    *tw_out = tw;
    *vw_out = vw;
    int h = ROW_H;
    if (sz.y > lv_font_get_line_height(tf) + 2) h = sz.y + 5;   // wrapped: two or more lines
    return h;
}

// returns the y just below the last row shown
static int render_list(const bev_view_t *v, int y, int list_end)
{
    if (v->body[0]) {
        show(s_body, true);
        lv_obj_set_y(s_body, y);
        set_text(s_body, v->body);
        lv_obj_update_layout(s_body);
        y += lv_obj_get_height(s_body) + 8;
    } else {
        show(s_body, false);
    }
    static int16_t hgt[BEV_ROWS], tws[BEV_ROWS], vws[BEV_ROWS];
    int n = v->n_rows < BEV_ROWS ? v->n_rows : BEV_ROWS;
    for (int i = 0; i < n; i++) {
        int tw, vw;
        hgt[i] = (int16_t)row_layout(&v->rows[i], &tw, &vw);
        tws[i] = (int16_t)tw;
        vws[i] = (int16_t)vw;
    }
    int avail = list_end - y;
    if (avail < ROW_H) avail = ROW_H;
    // the first row such that every row from it to the end fits
    int last_first = n;
    for (int used = 0; last_first > 0 && used + hgt[last_first - 1] <= avail; ) used += hgt[--last_first];
    if (last_first >= n && n > 0) last_first = n - 1;
    int first;
    if (v->sel >= 0 && v->sel < n) {
        int fs = -1, ls = -1;
        for (int i = 0; i < n; i++) if (v->rows[i].kind == BEV_ROW_ACTION) { if (fs < 0) fs = i; ls = i; }
        // keep the chosen row near the middle
        first = v->sel;
        int used = hgt[v->sel];
        while (first > 0 && used + hgt[first - 1] <= avail / 2 + ROW_H / 2) used += hgt[--first];
        if (v->sel == ls) first = last_first;        // last choice: also show the rows below it
        if (v->sel == fs) first = 0;                 // first choice: also show the rows above it
        if (first > last_first) first = last_first;
        if (first > v->sel) first = v->sel;
        // the chosen row must fit: drop rows from the top until it does
        for (;;) {
            int u = 0;
            for (int i = first; i <= v->sel; i++) u += hgt[i];
            if (u <= avail || first == v->sel) break;
            first++;
        }
    } else {
        first = v->scroll;
        if (first > last_first) first = last_first;
    }
    if (first < 0) first = 0;
    int yy = y;
    for (int i = 0; i < VIS; i++) {
        int ri = first + i;
        if (ri >= n || (yy + hgt[ri] > y + avail && i > 0)) {
            for (int k = i; k < VIS; k++) show(s_row_bg[k], false);
            break;
        }
        const bev_row_t *r = &v->rows[ri];
        bool sel = ri == v->sel;
        int h = hgt[ri];
        show(s_row_bg[i], true);
        lv_obj_set_y(s_row_bg[i], yy);
        lv_obj_set_height(s_row_bg[i], h - 1);
        lv_obj_set_style_bg_color(s_row_bg[i], lv_color_hex(sel ? SELBG : BG), 0);
        lv_obj_set_style_border_width(s_row_bg[i], sel ? 1 : 0, 0);
        lv_obj_set_style_border_color(s_row_bg[i], lv_color_hex(k_col[3]), 0);
        lv_obj_set_style_text_font(s_row_txt[i], r->kind == BEV_ROW_HEAD ? &lv_font_montserrat_12 : &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(s_row_txt[i], col(r->color), 0);
        lv_obj_set_width(s_row_txt[i], tws[ri]);
        lv_obj_set_height(s_row_txt[i], h - 4);
        lv_label_set_long_mode(s_row_txt[i], LV_LABEL_LONG_WRAP);
        set_text(s_row_txt[i], r->text);
        lv_obj_set_y(s_row_txt[i], r->kind == BEV_ROW_HEAD ? 4 : 1);
        set_text(s_row_val[i], r->value);
        lv_obj_set_width(s_row_val[i], vws[ri] ? vws[ri] : 1);
        lv_obj_align(s_row_val[i], LV_ALIGN_TOP_RIGHT, -6, 3);
        lv_obj_set_style_text_color(s_row_val[i], col(r->vcolor ? r->vcolor : (r->kind == BEV_ROW_STAT ? BEV_C_TEXT : BEV_C_DIM)), 0);
        if (r->bar >= 0) {
            show(s_row_bar[i], true);
            lv_bar_set_value(s_row_bar[i], r->bar, LV_ANIM_OFF);
            lv_obj_set_style_bg_color(s_row_bar[i], col(r->vcolor), LV_PART_INDICATOR);
        } else {
            show(s_row_bar[i], false);
        }
        yy += h;
    }
    const char *hint = (v->sel >= 0 && v->sel < v->n_rows) ? v->rows[v->sel].hint : "";
    set_text(s_hint, hint);
    return yy;
}

void be_ui_render(const be_game_t *g, const bev_view_t *v, int speed)
{
    render_header(g, speed, v->is_scene);
    bool map = v->is_map || v->is_scene;
    bool art = v->art_kind != 0;
    set_text(s_title, map ? "" : v->title);
    show(s_canvas, map || art);
    show(s_stats, v->is_map);
    for (int k = 0; k < 3; k++) { show(s_stat_val[k], v->is_map); show(s_stat_rank[k], v->is_map); }
    if (!map) show(s_realm, false);
    for (int i = 0; i < 4; i++) show(s_info[i], map);
    show(s_body, !map && v->body[0]);
    show(s_hint, !map);
    for (int i = 0; i < VIS; i++) if (map && !v->scene_menu) show(s_row_bg[i], false);
    if (map) render_scene(g, v);
    if (v->scene_menu) {
        // short menu under the town scene: the place stays in view while you choose
        show(s_body, false);
        int bottom = render_list(v, MAP_Y + MAP_H + 4, 196 + 4 * ROW_H);
        show(s_hint, true);
        lv_obj_set_y(s_hint, bottom + 6);
    } else if (art) {
        // title or ending: the era's picture on top, a short line and the choices below
        art_cover(s_art, g, v->art_kind, lv_tick_get() / 150);
        lv_obj_invalidate(s_canvas);
        show(s_hint, false);
        render_list(v, MAP_Y + MAP_H + 4, 296);
        lv_obj_set_style_text_align(s_body, LV_TEXT_ALIGN_CENTER, 0);
    } else if (!map) {
        lv_obj_set_y(s_hint, 256);
        lv_obj_set_style_text_align(s_body, LV_TEXT_ALIGN_LEFT, 0);
        render_list(v, LIST_Y, LIST_END);
    }
    set_text(s_footer, v->footer ? v->footer : "");
    show(s_help, v->help[0] != 0);
    if (v->help[0]) { set_text(s_help_lbl, v->help); lv_obj_move_foreground(s_help); }
}

void be_ui_toast(const char *msg)
{
    if (!msg || !msg[0]) return;
    lv_obj_t *l = lv_obj_get_child(s_toast, 0);
    lv_label_set_text(l, msg);
    show(s_toast, true);
    lv_obj_move_foreground(s_toast);
    s_toast_until = lv_tick_get() + 1800;
}

void be_ui_tick(void)
{
    if (!lv_obj_has_flag(s_toast, LV_OBJ_FLAG_HIDDEN) && (int32_t)(lv_tick_get() - s_toast_until) >= 0)
        show(s_toast, false);
}

void be_ui_show_report(const char *text)
{
    lv_label_set_text(s_report_lbl, text);
    show(s_report, true);
    lv_obj_move_foreground(s_report);
}
void be_ui_hide_report(void) { show(s_report, false); }
bool be_ui_report_open(void) { return s_report && !lv_obj_has_flag(s_report, LV_OBJ_FLAG_HIDDEN); }
