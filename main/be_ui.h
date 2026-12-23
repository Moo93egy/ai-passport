// Beyond Earth - LVGL renderer for the screen model in be_view.h.
#pragma once
#include "be_view.h"

void be_ui_create(void);                                   // call with the LVGL lock held
void be_ui_render(const be_game_t *g, const bev_view_t *v, int speed);  // lock held
void be_ui_toast(const char *msg);                         // lock held
void be_ui_tick(void);                                     // lock held, ~4 Hz: hides old toasts
void be_ui_show_report(const char *text);                  // lock held
void be_ui_hide_report(void);                              // lock held
bool be_ui_report_open(void);
void be_ui_splash(void);                                   // lock held
