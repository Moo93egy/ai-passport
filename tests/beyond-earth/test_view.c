// Host tests for screens: walk every screen with random key presses.
#include "be_view.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)
int main(void)
{
    static be_game_t g; static bev_nav_t nav; static bev_view_t v;
    be_init(&g, 99); bev_init(&nav); nav.title = false;
    int seen[32] = {0};
    srand(7);
    for (int i = 0; i < 200000; i++) {
        int key = rand() % 3, ev = (rand() % 12 == 0);
        if (key == 2 && ev == 0 && rand() % 3 == 0) key = rand() % 2;  // move more than select
        bev_key(&nav, &g, key, ev);
        if (nav.cmd == BEV_CMD_NEW) { be_init(&g, (uint32_t)i); }
        nav.cmd = BEV_CMD_NONE;
        if (i % 7 == 0) be_step(&g);
        if (rand() % 400 == 0) { nav.depth = 0; }
        bev_build(&nav, &g, &v);
        seen[v.screen]++;
        CHECK(v.n_rows <= BEV_ROWS);
        CHECK(v.sel < v.n_rows || v.is_map || v.is_scene);
        CHECK(nav.depth >= 0 && nav.depth < BEV_DEPTH - 1);
        if (v.sel >= 0 && !v.is_map && (!v.is_scene || v.scene_menu)) CHECK(v.rows[v.sel].kind == BEV_ROW_ACTION);
        if (v.scene_menu) CHECK(v.n_rows <= 4);                 // fits under the town scene
        if (!v.is_map && !(v.is_scene && !v.scene_menu) && v.screen != BEV_DECISION && v.screen != BEV_GAMEOVER && v.screen != BEV_TITLE && v.screen != BEV_ENDING) {
            int back = 0;                                       // every menu can be left with a short press
            for (int r = 0; r < v.n_rows; r++) back |= !strcmp(v.rows[r].text, "Back") || !strncmp(v.rows[r].text, "No,", 3);
            CHECK(back);
        }
        if (fails > 10) break;
    }
    // direct walk: world -> realm -> back; city -> town -> person menu -> back row
    bev_init(&nav); nav.title = false; be_init(&g, 5);
    bev_build(&nav, &g, &v); CHECK(v.is_map && v.help[0] && nav.help_open);   // first visit shows help
    bev_key(&nav, &g, 2, 0); bev_build(&nav, &g, &v); CHECK(v.screen == BEV_WORLD && !v.help[0]);  // a press closes it
    bev_key(&nav, &g, 1, 1); bev_build(&nav, &g, &v); CHECK(v.help[0]);        // hold DOWN opens it again
    bev_key(&nav, &g, 0, 0);
    nav.help_seen = ~0u;
    bev_build(&nav, &g, &v); CHECK(v.is_map && v.cur_kind == 1);
    bev_key(&nav, &g, 2, 0); bev_build(&nav, &g, &v); CHECK(v.screen == BEV_REALM && v.rows[0].act != 0);
    for (int t = 1; t <= 4; t++) {   // OK on the tab row walks the 4 tabs and wraps
        bev_key(&nav, &g, 2, 0); bev_build(&nav, &g, &v); CHECK(v.screen == BEV_REALM && nav.arg[nav.depth] == (t & 3) && v.sel == 0);
    }
    bev_key(&nav, &g, 2, 1); bev_build(&nav, &g, &v); CHECK(v.screen == BEV_WORLD);
    bev_key(&nav, &g, 1, 0); bev_key(&nav, &g, 2, 0); bev_build(&nav, &g, &v); CHECK(v.screen == BEV_TOWN && v.focus < 0);
    bev_key(&nav, &g, 1, 0); bev_build(&nav, &g, &v); CHECK(v.is_scene && v.focus >= 0);
    bev_key(&nav, &g, 2, 0); bev_build(&nav, &g, &v); CHECK(v.screen == BEV_PERSON_MENU && v.scene_menu);
    bev_key(&nav, &g, 0, 0); bev_key(&nav, &g, 2, 0); bev_build(&nav, &g, &v); CHECK(v.screen == BEV_TOWN);  // UP wraps to Back
    bev_key(&nav, &g, 0, 0); bev_key(&nav, &g, 2, 0); bev_build(&nav, &g, &v); CHECK(v.screen == BEV_CITY_MENU);
    bev_key(&nav, &g, 2, 1); bev_build(&nav, &g, &v); CHECK(v.screen == BEV_TOWN && v.focus < 0);
    bev_key(&nav, &g, 0, 0); bev_build(&nav, &g, &v); CHECK(v.town_back);         // UP from the town = back to map
    bev_key(&nav, &g, 2, 0); bev_build(&nav, &g, &v); CHECK(v.screen == BEV_WORLD);
    // help screen and a colony: priority, orders, settlers, evacuation needs two presses
    nav.depth = 1; nav.scr[1] = BEV_HELP; nav.arg[1] = 0; nav.sel[1] = 0;
    bev_build(&nav, &g, &v); seen[v.screen]++; CHECK(v.screen == BEV_HELP);
    int col = -1;
    for (int i = 0; i < BE_CITIES && col < 0; i++) if (!g.city[i].used) col = i;
    CHECK(col >= 0);
    be_city_t *c = &g.city[col];
    memset(c, 0, sizeof(*c));
    c->used = 1; c->site = BE_SITE_MARS; snprintf(c->name, BE_NAME, "Test Base");
    c->lvl[BE_B_HABITAT] = 2; c->lvl[BE_B_OXYGEN] = 1; c->lvl[BE_B_SOLAR] = 1; c->lvl[BE_B_ICE] = 1;
    c->pop = 12; c->o2 = 100; c->water = 60; c->happy = 70; c->health = 80;
    g.mars_city = (uint8_t)(col + 1);
    g.nation[0].gold = 1000; g.nation[0].fuel = 1000; g.nation[0].metal = 1000;
    nav.depth = 1; nav.scr[1] = BEV_CITY_MENU; nav.arg[1] = (int16_t)col; nav.sel[1] = 0;
    bev_build(&nav, &g, &v); CHECK(v.scene_menu && v.n_rows == 4 && !strncmp(v.rows[0].text, "Priority: Air", 13));
    bev_key(&nav, &g, 2, 0); bev_build(&nav, &g, &v); CHECK(!strncmp(v.rows[0].text, "Priority: Food", 14));
    bev_key(&nav, &g, 1, 0); bev_key(&nav, &g, 2, 0); bev_build(&nav, &g, &v); CHECK(v.screen == BEV_COLONY);
    seen[v.screen]++;
    int o2 = c->o2;
    bev_key(&nav, &g, 2, 0); CHECK(c->o2 > o2 && g.nation[0].gold == 970);          // supplies
    bev_key(&nav, &g, 1, 0); bev_key(&nav, &g, 1, 0); bev_key(&nav, &g, 2, 0);
    CHECK(c->pop == 15 && be_settlers(&g, col, NULL, NULL) == 1);                     // settler flight brings one we know
    bev_key(&nav, &g, 1, 0); bev_key(&nav, &g, 1, 0); bev_key(&nav, &g, 2, 0);
    CHECK(c->used && nav.armed == col + 1);                                           // first OK only arms
    bev_key(&nav, &g, 2, 0); CHECK(!c->used && g.mars_city == 0 && nav.depth == 0);   // second OK evacuates
    c->used = 1; c->pop = 15; g.mars_city = (uint8_t)(col + 1);
    for (int i = 0; i < BE_CITIZENS; i++) if (g.cit[i].used && (g.cit[i].flags & BE_CF_SETTLER)) g.cit[i].city = (uint8_t)col;
    nav.depth = 1; nav.scr[1] = BEV_SETTLERS; nav.arg[1] = (int16_t)col; nav.sel[1] = 0;
    bev_build(&nav, &g, &v); seen[v.screen]++; CHECK(v.screen == BEV_SETTLERS && v.n_rows == 2);
    // list screens reached directly
    {
        static const int direct[] = { BEV_ACHIEVEMENTS, BEV_HEROES, BEV_CHRONICLE, BEV_SETTINGS, BEV_RIVAL };
        for (unsigned k = 0; k < sizeof(direct) / sizeof(direct[0]); k++) {
            nav.depth = 1; nav.scr[1] = (bev_screen_t)direct[k]; nav.arg[1] = direct[k] == BEV_RIVAL ? 1 : 0; nav.sel[1] = 0;
            bev_build(&nav, &g, &v); seen[v.screen]++; CHECK(v.screen == direct[k] && v.n_rows > 0);
        }
    }
    // a new world: cycle the era to dragons, the map to islands, then begin
    be_init(&g, 11); bev_init(&nav); nav.title = false; nav.help_seen = ~0u;
    nav.depth = 1; nav.scr[1] = BEV_CONFIRM_NEW; nav.sel[1] = 0;
    bev_build(&nav, &g, &v); seen[v.screen]++; CHECK(!strcmp(v.rows[0].text, "Era: Space Age"));
    bev_key(&nav, &g, 2, 0); bev_build(&nav, &g, &v); CHECK(!strcmp(v.rows[0].text, "Era: Age of Dragons"));
    bev_key(&nav, &g, 1, 0); bev_key(&nav, &g, 2, 0); bev_build(&nav, &g, &v); CHECK(!strcmp(v.rows[1].text, "Map: Archipelago"));
    bev_key(&nav, &g, 1, 0); bev_key(&nav, &g, 1, 0); bev_key(&nav, &g, 2, 0); CHECK(nav.cmd == BEV_CMD_NEW);
    be_init_world(&g, 11, nav.new_opt[0], nav.new_opt[1], nav.new_opt[2]);
    CHECK(g.era == BE_ERA_DRAGONS && g.map_kind == BE_MAPK_ISLANDS && g.year == 830);
    // the dragon era speaks its own words everywhere
    nav.cmd = BEV_CMD_NONE; nav.depth = 1; nav.scr[1] = BEV_REALM; nav.arg[1] = 0; nav.sel[1] = 0;
    for (int t = 0; t < 4; t++) {
        nav.arg[1] = (int16_t)t;
        bev_build(&nav, &g, &v);
        for (int r = 0; r < v.n_rows; r++) {
            CHECK(!strstr(v.rows[r].text, "Rocket") && !strstr(v.rows[r].hint, "rocket") && !strstr(v.rows[r].text, "Mars"));
            if (strstr(v.rows[r].text, "Rocket") || strstr(v.rows[r].hint, "rocket")) printf("  era leak: %s | %s\n", v.rows[r].text, v.rows[r].hint);
        }
    }
    { char t[64] = "Launch a rocket to Mars, air for 3 months"; be_era_text(BE_ERA_DRAGONS, t, sizeof(t));
      printf("dragons: %s\n", t); CHECK(!strcmp(t, "Fly a dragon to Skyhold, wards for 3 months")); }
    // title screen first, then the world; a finished run lands in the best-runs list once
    be_init(&g, 21); bev_init(&nav); nav.help_seen = ~0u;
    bev_build(&nav, &g, &v); seen[v.screen]++; CHECK(v.screen == BEV_TITLE && v.art_kind == 1 && v.n_rows == 1);
    bev_key(&nav, &g, 2, 0); bev_build(&nav, &g, &v); CHECK(v.screen == BEV_WORLD && !nav.title);
    g.ext.ended = 1; g.months = 1200; g.achievements |= BE_ACH_INDEPENDENT;
    CHECK(bev_check_run(&nav, &g) && !bev_check_run(&nav, &g) && nav.runs[0].score > 0 && nav.runs[0].won);
    int sc = (int)nav.runs[0].score;
    bev_build(&nav, &g, &v); seen[v.screen]++; CHECK(v.screen == BEV_ENDING && v.art_kind == 2 && strstr(v.body, "best run #1"));
    { be_game_t g2 = g; be_step(&g2); CHECK(g2.months == g.months); }        // the world waits on the ending
    CHECK(nav.help_open && strlen(v.help) > 40);                              // the ending's story pops up once
    bev_key(&nav, &g, 2, 0); bev_build(&nav, &g, &v); CHECK(!nav.help_open && !v.help[0]);
    bev_key(&nav, &g, 1, 0); bev_key(&nav, &g, 2, 0); bev_build(&nav, &g, &v); CHECK(nav.help_open && v.help[0]);   // How it ended
    bev_key(&nav, &g, 2, 0);
    bev_key(&nav, &g, 1, 0); bev_key(&nav, &g, 2, 0); bev_build(&nav, &g, &v); seen[v.screen]++; CHECK(v.screen == BEV_RUNS && v.rows[0].kind == BEV_ROW_ACTION);
    bev_key(&nav, &g, 2, 1); bev_build(&nav, &g, &v); CHECK(v.screen == BEV_ENDING);
    bev_key(&nav, &g, 2, 0); bev_build(&nav, &g, &v); CHECK(v.screen == BEV_WORLD && g.ext.ended == 2);
    g.ext.recorded = 0; g.months = 2400;
    CHECK(bev_check_run(&nav, &g) && nav.runs[0].score == (uint32_t)sc && nav.runs[1].score < (uint32_t)sc);
    printf("screens seen:");
    for (int s = 0; s < BEV_SCREEN_COUNT; s++) printf(" %d:%d", s, seen[s]);
    printf("\nyear reached %d\n", g.year);
    for (int s = 0; s < BEV_SCREEN_COUNT; s++) if (s != BEV_GAMEOVER && s != BEV_CONFIRM_NEW) CHECK(seen[s] > 0);
    printf(fails ? "%d FAILURES\n" : "view tests passed\n", fails);
    return fails != 0;
}
