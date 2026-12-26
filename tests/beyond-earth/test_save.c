// Host test: worlds saved by the older game open in this one and go on; broken saves are refused.
#include "be_sim.h"
#include <stdio.h>
#include <string.h>
static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

int main(int argc, char **argv)
{
    static be_game_t g, h;
    static uint8_t buf[sizeof(be_game_t) + 64], out[sizeof(be_game_t)];
    uint32_t n;
    int32_t facts[6];
    int worlds = 0, waiting = 0;
    if (argc < 3) return 2;
    for (int k = 1; k < argc; k++) {
    FILE *f = fopen(argv[k], "rb");
    if (!f) return 2;
    while (fread(&n, 4, 1, f) == 1) {
        if (n > sizeof(buf) || fread(facts, sizeof(facts), 1, f) != 1 || fread(buf, 1, n, f) != n) { CHECK(!"file"); break; }
        worlds++;
        CHECK(be_load(&g, buf, n));
        CHECK(g.year == facts[0] && g.month == facts[1] && be_nation_pop(&g, 0) == facts[2]);
        CHECK(g.nation[0].gold == facts[3] && be_score(&g) == facts[4] && g.decision == facts[5]);
        const be_game_t *old = (const be_game_t *)buf;
        if (old->version < 7) CHECK(g.ext3.hist_n == 0 && g.ext2.research_goal == 0 && g.ext2.work[0] == 0);
        else CHECK(!memcmp(&g.nation, &old->nation, (size_t)((const uint8_t *)&old->ext2 - (const uint8_t *)&old->nation)) && !memcmp(&g.ext3, &old->ext3, sizeof(g.ext3)));
        // what is new starts from nothing, and the next age and tale lie ahead
        CHECK(g.version == BE_SAVE_VERSION && !g.ext4.age && !g.ext4.vassal && !g.ext4.debt[1] && !g.ext4.sea && g.ext4.age_due >= g.months + 24);
        for (int a = 0; a < BE_TALES_PER_WORLD; a++) for (int b = 0; b < a; b++) CHECK(g.ext4.tales[a] < BE_TALES && g.ext4.tales[a] != g.ext4.tales[b]);
        if (old->version >= 6) CHECK(g.ext4.tales[0] == (old->ext2.tale_order & 3) && g.ext2.tale_n == old->ext2.tale_n);
        waiting += g.decision != 0;
        buf[n / 2] ^= 1; CHECK(!be_load(&h, buf, n)); buf[n / 2] ^= 1;    // one bad bit
        CHECK(!be_load(&h, buf, n - 1) && !be_load(&h, buf, 40));
        // 40 more years, saved and opened again in the new format on the way
        const char *m;
        for (int i = 0; i < 480 && !g.game_over; i++) {
            if (g.decision && !be_act_decide(&g, i & 1, &m)) CHECK(be_act_decide(&g, !(i & 1), &m));
            if (g.ext.ended == 1) g.ext.ended = 2;
            be_step(&g);
            if (i % 60 == 0) {
                size_t k = be_save(&g, out, sizeof(out));
                CHECK(k == sizeof(g) && be_load(&h, out, k));
                h.checksum = g.checksum;
                CHECK(!memcmp(&h, &g, sizeof(g)));
            }
        }
        CHECK(g.ext3.hist_n > 0 || g.game_over);
    }
    fclose(f);
    }
    CHECK(worlds == 32 && waiting > 0);
    printf(fails ? "%d FAILURES\n" : "save tests passed (%d older worlds opened, %d waited for an answer)\n", fails ? fails : worlds, waiting);
    return fails != 0;
}
