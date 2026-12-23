// Beyond Earth - firmware entry for the FoloToy AI Passport (ESP32-C3, 240x320, 3 buttons).
// Original code, MIT licence.
#include "be_sim.h"
#include "be_ui.h"
#include "be_view.h"

#include "bsp_audio.h"
#include "bsp_button.h"
#include "bsp_display.h"

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *TAG = "beyond";

static be_game_t s_game;
static bev_nav_t s_nav;
static bev_view_t s_view;

/* ---------------- storage ---------------- */
static nvs_handle_t s_nvs;
static bool s_nvs_ok;

static bool store_open(void)
{
    if (s_nvs_ok) return true;
    esp_err_t e = nvs_flash_init();
    if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        e = nvs_flash_init();
    }
    if (e != ESP_OK || nvs_open("beyond", NVS_READWRITE, &s_nvs) != ESP_OK) return false;
    s_nvs_ok = true;
    return true;
}

static void store_save(void)
{
    if (!store_open()) return;
    uint8_t *buf = malloc(sizeof(be_game_t));
    if (!buf) { ESP_LOGW(TAG, "save: no memory"); return; }
    size_t n = be_save(&s_game, buf, sizeof(be_game_t));
    esp_err_t e = nvs_set_blob(s_nvs, "world", buf, n);
    if (e == ESP_OK) e = nvs_commit(s_nvs);
    free(buf);
    ESP_LOGI(TAG, "saved %u bytes (%s)", (unsigned)n, esp_err_to_name(e));
}

static bool store_load(void)
{
    if (!store_open()) return false;
    size_t n = 0;
    if (nvs_get_blob(s_nvs, "world", NULL, &n) != ESP_OK || n > sizeof(be_game_t)) return false;   // older saves are smaller
    uint8_t *buf = malloc(sizeof(be_game_t));
    if (!buf) return false;
    bool ok = nvs_get_blob(s_nvs, "world", buf, &n) == ESP_OK && be_load(&s_game, buf, n);
    free(buf);
    return ok;
}

static void settings_load(void)
{
    if (!store_open()) return;
    uint8_t v;
    if (nvs_get_u8(s_nvs, "speed", &v) == ESP_OK) s_nav.speed = v & 3;
    if (nvs_get_u8(s_nvs, "bright", &v) == ESP_OK && v >= 20 && v <= 100) s_nav.bright = v;
    if (nvs_get_u8(s_nvs, "vol", &v) == ESP_OK && v <= 100) s_nav.volume = v;
    if (nvs_get_u8(s_nvs, "asleep", &v) == ESP_OK) s_nav.autosleep = v ? 1 : 0;
    uint32_t h;
    if (nvs_get_u32(s_nvs, "help2", &h) == ESP_OK) s_nav.help_seen = h;
    size_t rn = sizeof(s_nav.runs);
    if (nvs_get_blob(s_nvs, "runs", NULL, &rn) == ESP_OK && rn == sizeof(s_nav.runs)) nvs_get_blob(s_nvs, "runs", s_nav.runs, &rn);
}

static void settings_save(void)
{
    if (!store_open()) return;
    nvs_set_u8(s_nvs, "speed", (uint8_t)s_nav.speed);
    nvs_set_u8(s_nvs, "bright", (uint8_t)s_nav.bright);
    nvs_set_u8(s_nvs, "vol", (uint8_t)s_nav.volume);
    nvs_set_u8(s_nvs, "asleep", (uint8_t)s_nav.autosleep);
    nvs_set_u32(s_nvs, "help2", s_nav.help_seen);
    nvs_set_blob(s_nvs, "runs", s_nav.runs, sizeof(s_nav.runs));
    nvs_commit(s_nvs);
}

/* ---------------- sound: short tone sequences on a task ---------------- */
#define SR 16000
static QueueHandle_t s_sfx_q;
static bool s_audio_ok;
static volatile bool s_audio_off;

typedef struct { uint16_t hz, ms; } tone_t;
static const tone_t k_seq_move[]  = { { 880, 18 }, { 0, 0 } };
static const tone_t k_seq_ok[]    = { { 660, 30 }, { 990, 40 }, { 0, 0 } };
static const tone_t k_seq_back[]  = { { 520, 30 }, { 0, 0 } };
static const tone_t k_seq_deny[]  = { { 220, 90 }, { 0, 0 } };
static const tone_t k_seq_event[] = { { 523, 70 }, { 659, 70 }, { 784, 110 }, { 0, 0 } };
static const tone_t k_seq_space[] = { { 392, 80 }, { 523, 80 }, { 784, 80 }, { 1047, 160 }, { 0, 0 } };
static const tone_t k_seq_war[]   = { { 196, 120 }, { 147, 180 }, { 0, 0 } };
static const tone_t k_seq_fanfare[] = { { 523, 90 }, { 523, 60 }, { 659, 90 }, { 784, 120 }, { 0, 40 }, { 659, 80 }, { 1047, 220 }, { 0, 0 } };
static const tone_t k_seq_launch[]  = { { 110, 90 }, { 131, 90 }, { 165, 90 }, { 220, 90 }, { 330, 90 }, { 494, 90 }, { 740, 90 }, { 1109, 160 }, { 0, 0 } };
static const tone_t k_seq_newyear[] = { { 1319, 50 }, { 1568, 70 }, { 0, 0 } };
static const tone_t *const k_seqs[] = { NULL, k_seq_move, k_seq_ok, k_seq_back, k_seq_deny, k_seq_event, k_seq_space, k_seq_war,
                                        k_seq_fanfare, k_seq_launch, k_seq_newyear };

static void audio_task(void *arg)
{
    (void)arg;
    static int16_t buf[256];
    int id;
    for (;;) {
        if (xQueueReceive(s_sfx_q, &id, portMAX_DELAY) != pdTRUE) continue;
        const tone_t *t = k_seqs[id];
        for (; t && t->ms; t++) {
            int total = SR * t->ms / 1000;
            float ph = 0, inc = 2.0f * (float)M_PI * t->hz / SR;
            for (int done = 0; done < total && !s_audio_off;) {
                int n = total - done > 256 ? 256 : total - done;
                for (int i = 0; i < n; i++) {
                    int k = done + i;
                    float env = k < 80 ? k / 80.0f : (total - k < 200 ? (total - k) / 200.0f : 1.0f);
                    buf[i] = (int16_t)(sinf(ph) * 5000.0f * env);
                    ph += inc;
                    if (ph > 6.2831853f) ph -= 6.2831853f;
                }
                bsp_audio_write(buf, (size_t)n * 2);
                done += n;
            }
        }
    }
}

static void sfx(int id)
{
    if (!s_audio_ok || s_audio_off || !s_nav.volume || id <= 0 || id >= (int)(sizeof(k_seqs) / sizeof(k_seqs[0]))) return;
    xQueueSend(s_sfx_q, &id, 0);
}

static void audio_init(void)
{
    if (bsp_audio_init() != ESP_OK) { ESP_LOGW(TAG, "no audio"); return; }
    if (bsp_audio_set_format(SR, 16, 1) != ESP_OK) return;
    bsp_audio_set_volume((uint8_t)s_nav.volume);
    s_sfx_q = xQueueCreate(4, sizeof(int));
    if (!s_sfx_q) return;
    xTaskCreate(audio_task, "sfx", 3072, NULL, 5, NULL);
    s_audio_ok = true;
}

/* ---------------- input ---------------- */
typedef struct { bsp_btn_t btn; bsp_btn_ev_t ev; } key_ev_t;
static QueueHandle_t s_keys;

static void on_button(bsp_btn_t btn, bsp_btn_ev_t ev, void *user)
{
    (void)user;
    key_ev_t k = { btn, ev };
    if (s_keys) xQueueSend(s_keys, &k, 0);
}

/* ---------------- sleep and wake report ---------------- */
static bool s_sleeping;
static int64_t s_last_input;
static uint32_t s_sleep_months, s_sleep_log;
static int32_t s_sleep_pop;

static void go_sleep(void)
{
    if (s_sleeping) return;
    s_sleeping = true;
    s_sleep_months = s_game.months;
    s_sleep_log = s_game.log_total;
    s_sleep_pop = be_nation_pop(&s_game, 0);
    store_save();
    bsp_display_backlight(0);
    if (s_audio_ok) { s_audio_off = true; vTaskDelay(pdMS_TO_TICKS(50)); bsp_audio_sleep(); }
    ESP_LOGI(TAG, "sleep");
}

static void wake_up(void)
{
    s_sleeping = false;
    bsp_display_backlight((uint8_t)s_nav.bright);
    if (s_audio_ok) { bsp_audio_wake(); s_audio_off = false; }
    uint32_t months = s_game.months - s_sleep_months;
    if (months == 0) return;
    char txt[400];
    int n = snprintf(txt, sizeof(txt), "While you rested\n%u years %u months passed.\nPeople %+ld\nNew chronicle entries: %u\n",
                     (unsigned)(months / 12), (unsigned)(months % 12),
                     (long)(be_nation_pop(&s_game, 0) - s_sleep_pop), (unsigned)(s_game.log_total - s_sleep_log));
    for (int i = 0; i < BE_CITIZENS && n < (int)sizeof(txt) - 60; i++) {
        const be_citizen_t *c = &s_game.cit[i];
        if (c->used && c->fav)
            n += snprintf(txt + n, sizeof(txt) - n, "\n%s: food %d, health %d", c->first, c->food, c->health);
    }
    if (s_game.decision && n < (int)sizeof(txt) - 40) n += snprintf(txt + n, sizeof(txt) - n, "\n\nA decision awaits you!");
    snprintf(txt + n, sizeof(txt) - n, "\n\nPress any button");
    if (bsp_lvgl_lock(200)) { be_ui_show_report(txt); bsp_lvgl_unlock(); }
    sfx(BEV_SFX_EVENT);
}

/* ---------------- main ---------------- */
static int month_ms(int speed)
{
    switch (speed) {
    case 1: return 2000;
    case 2: return 900;
    case 3: return 250;
    default: return 0;
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "Beyond Earth starting, game state %u bytes", (unsigned)sizeof(be_game_t));
    ESP_ERROR_CHECK(bsp_display_init());
    if (!bsp_lvgl_init()) { ESP_LOGE(TAG, "lvgl init failed"); return; }

    bev_init(&s_nav);
    settings_load();
    bsp_display_backlight((uint8_t)s_nav.bright);
    if (bsp_lvgl_lock(500)) { be_ui_splash(); bsp_lvgl_unlock(); }

    s_keys = xQueueCreate(16, sizeof(key_ev_t));
    ESP_ERROR_CHECK(bsp_button_init(on_button, NULL));

    int64_t t0 = esp_timer_get_time();
    if (!store_load()) {
        be_init(&s_game, esp_random());
        s_nav.depth = 1;                       // first run: choose the era, map and rivals
        s_nav.scr[1] = BEV_CONFIRM_NEW;
        ESP_LOGI(TAG, "new world");
    } else {
        ESP_LOGI(TAG, "world loaded: %d", s_game.year);
    }
    int64_t wait = 1500000 - (esp_timer_get_time() - t0);
    if (wait > 0) vTaskDelay(pdMS_TO_TICKS(wait / 1000));

    if (bsp_lvgl_lock(1000)) {
        be_ui_create();
        bev_build(&s_nav, &s_game, &s_view);
        be_ui_render(&s_game, &s_view, s_nav.speed);
        bsp_lvgl_unlock();
    }
    audio_init();
    ESP_LOGI(TAG, "free heap %u", (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT));

    int64_t last_month = esp_timer_get_time(), last_ui = 0, last_save = esp_timer_get_time();
    s_last_input = esp_timer_get_time();
    uint8_t last_decision = 0;
    uint16_t last_log = s_game.log_total;
    bool dirty = true;

    for (;;) {
        int64_t now = esp_timer_get_time();
        key_ev_t k;
        while (xQueueReceive(s_keys, &k, 0) == pdTRUE) {
            if (k.ev != BSP_BTN_CLICK && k.ev != BSP_BTN_LONG) continue;
            s_last_input = now;
            if (s_sleeping) { wake_up(); xQueueReset(s_keys); break; }
            if (be_ui_report_open()) {
                if (bsp_lvgl_lock(200)) { be_ui_hide_report(); bsp_lvgl_unlock(); }
                continue;
            }
            int key = k.btn == BSP_BTN_UP ? 0 : k.btn == BSP_BTN_DOWN ? 1 : 2;
            bev_key(&s_nav, &s_game, key, k.ev == BSP_BTN_LONG ? 1 : 0);
            sfx(s_nav.sfx);
            if (s_nav.toast[0] && bsp_lvgl_lock(200)) { be_ui_toast(s_nav.toast); bsp_lvgl_unlock(); }
            s_nav.toast[0] = 0;
            if (s_nav.settings_changed) {
                s_nav.settings_changed = false;
                bsp_display_backlight((uint8_t)s_nav.bright);
                if (s_audio_ok) bsp_audio_set_volume((uint8_t)s_nav.volume);
                settings_save();
            }
            switch (s_nav.cmd) {
            case BEV_CMD_SAVE:
                store_save();
                if (bsp_lvgl_lock(200)) { be_ui_toast("Saved"); bsp_lvgl_unlock(); }
                break;
            case BEV_CMD_NEW:
                be_init_world(&s_game, esp_random(), s_nav.new_opt[0], s_nav.new_opt[1], s_nav.new_opt[2]);
                store_save();
                last_log = s_game.log_total;
                if (bsp_lvgl_lock(200)) { be_ui_toast("A new world is born"); bsp_lvgl_unlock(); }
                break;
            case BEV_CMD_SLEEP: go_sleep(); break;
            default: break;
            }
            s_nav.cmd = BEV_CMD_NONE;
            dirty = true;
        }

        // the world clock (slow while the screen sleeps, stopped on a pending decision)
        int ms = month_ms(s_sleeping ? (s_nav.speed ? 1 : 0) : (s_nav.help_open || s_nav.title) ? 0 : s_nav.speed);
        if (ms && now - last_month >= (int64_t)ms * 1000) {
            last_month = now;
            be_step(&s_game);
            dirty = true;
            if (bev_check_run(&s_nav, &s_game)) {   // the run ended: keep its score, sound the end
                settings_save(); s_nav.settings_changed = false;
                if (!s_sleeping) sfx(s_game.ext.ended ? BEV_SFX_FANFARE : BEV_SFX_WAR);
            }
            if (!s_sleeping && s_game.log_total != last_log) {
                const be_log_t *l = be_log_get(&s_game, 0);
                if (l && (l->kind == BE_LOG_SPACE)) sfx(BEV_SFX_SPACE);
                else if (l && l->kind == BE_LOG_WAR) sfx(BEV_SFX_WAR);
            } else if (!s_sleeping && s_game.month == 0) {
                sfx(BEV_SFX_NEWYEAR);
            }
            last_log = s_game.log_total;
        }
        if (s_game.ach_new) {
            if (!s_sleeping) {
                char t[48];
                snprintf(t, sizeof(t), "Achievement: %s", be_ach_name(s_game.ach_new - 1));
                be_era_text(s_game.era, t, sizeof(t));
                if (bsp_lvgl_lock(200)) { be_ui_toast(t); bsp_lvgl_unlock(); }
                sfx(BEV_SFX_FANFARE);
            }
            s_game.ach_new = 0;
        }
        if (s_game.decision != last_decision) {
            last_decision = s_game.decision;
            if (s_game.decision && !s_sleeping) sfx(BEV_SFX_EVENT);
        }

        // pixel scenes animate at about 7 frames a second, menus refresh twice a second
        int64_t period = (s_view.is_map || s_view.is_scene) ? 150000 : 500000;
        if (!s_sleeping && (dirty || now - last_ui > period) && now - last_ui > 60000) {
            if (bsp_lvgl_lock(100)) {
                bev_build(&s_nav, &s_game, &s_view);
                be_ui_render(&s_game, &s_view, s_nav.speed);
                be_ui_tick();
                bsp_lvgl_unlock();
                dirty = false;
                last_ui = now;
            }
        }
        if (now - last_save > 120000000LL) { last_save = now; store_save(); }
        if (!s_sleeping && s_nav.autosleep && !be_ui_report_open() && now - s_last_input > 60000000LL) go_sleep();
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
