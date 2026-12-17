/* test_layers.c - the editor's own rules, checked on the host.
 *
 * The owner asked for "hundreds of different shapes", presets that can be
 * turned on and off, a reset on every setting, an undo in the editor, and saved
 * builds. Each of those is a claim; this file is where the claim is either true
 * or the build fails.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "decor.h"
#include "layers.h"

static int g_pass, g_fail;
static int g_theme[4];      /* a stand-in for the app's room and colour */

static int theme_get(int which) { return g_theme[which]; }
static void theme_set(int which, int v) { g_theme[which] = v; }

static void ok(int cond, const char *what, const char *detail)
{
    if (cond) {
        g_pass++;
        printf("  ok   %s%s%s\n", what, detail && *detail ? " - " : "",
               detail ? detail : "");
    } else {
        g_fail++;
        printf("  FAIL %s%s%s\n", what, detail && *detail ? " - " : "",
               detail ? detail : "");
    }
}

static int same_layer(const Layer *a, const Layer *b)
{
    return a->shape == b->shape && a->x == b->x && a->y == b->y &&
           a->size == b->size && a->rot == b->rot && a->hue == b->hue &&
           a->alpha == b->alpha && a->motion == b->motion;
}

int main(void)
{
    char dir[] = "/tmp/ump-layers-XXXXXX";
    int i, k, n, uniq_buttons, tries;
    Layer probe;

    if (!mkdtemp(dir)) {
        printf("cannot make a temp dir\n");
        return 1;
    }
    setenv("UMP_DATA_DIR", dir, 1);

    /* ---- shapes --------------------------------------------------------- */
    printf("shapes\n");
    n = decor_count();
    ok(n >= 200, "at least two hundred shapes", "");
    {
        char num[32];

        snprintf(num, sizeof(num), "%d", n);
        ok(n >= 200 && n <= 400, "shape count is in the promised range", num);
    }
    ok(decor_pack_count() >= 6, "at least six packs", "");
    /* The Custom pack is created, not built in: seed one so the pack walk below
     * covers it, and so a saved shape has a home before anything is loaded. */
    {
        DecorPart seed;

        seed.shape = 0;
        seed.dx = seed.dy = 0.0f;
        seed.size = 0.9f;
        seed.rot = 0.0f;
        ok(decor_custom_add("Seed", &seed, 1) == 0, "a shape can be saved", "");
    }
    for (i = 0; i < decor_pack_count(); i++)
        ok(decor_pack_items(i) > 0, "pack is not empty", decor_pack_name(i));
    {
        int empty = 0, dup = 0;

        /* decor_name returns one static buffer, so comparing two calls in one
         * expression would compare the buffer with itself. Copy first. */
        for (i = 0; i < n; i++) {
            char a[40];

            snprintf(a, sizeof(a), "%s", decor_name(i));
            if (!a[0])
                empty++;
            for (k = i + 1; k < n; k++) {
                char b[40];

                snprintf(b, sizeof(b), "%s", decor_name(k));
                if (!strcmp(a, b))
                    dup++;
            }
        }
        ok(empty == 0, "every shape has a name", "");
        ok(dup == 0, "no two shapes share a name", "");
    }
    {
        int bad = 0;

        for (i = 0; i < n; i++) {
            int fam, var;

            decor_split(i, &fam, &var);
            if (fam < 0 || var < 0 || decor_make(fam, var) != i)
                bad++;
        }
        ok(bad == 0, "every shape splits and rebuilds to its own index", "");
        for (i = 0; i < decor_pack_count(); i++) {
            int j, pack = decor_pack_of(decor_pack_at(i, 0));

            for (j = 0; j < decor_pack_items(i); j++)
                if (decor_pack_of(decor_pack_at(i, j)) != i)
                    bad++;
            (void)pack;
        }
        ok(bad == 0, "every pack lists only its own shapes", "");
    }

    /* ---- the stack ------------------------------------------------------ */
    printf("stack\n");
    lay_init();
    ok(lay_count() == LY_MAX, "six stickers", "");
    lay_clear_all();
    ok(lay_used() == 0, "clearing leaves nothing used", "");

    memset(&probe, 0, sizeof(probe));
    probe.shape = 5;
    probe.x = 0.4f;
    probe.y = 0.6f;
    probe.size = 0.3f;
    probe.rot = 1.0f;
    probe.hue = 200;
    probe.alpha = 140;
    probe.motion = 2;
    lay_set(2, &probe);
    ok(lay_used() == 1, "one sticker used", "");
    ok(same_layer(lay_at(2), &probe), "the layer reads back exactly", "");

    /* ---- undo ----------------------------------------------------------- */
    printf("undo\n");
    lay_clear_all();
    lay_set(0, &probe);
    lay_undo_push("test edit");
    lay_clear(0);
    ok(lay_used() == 0, "the edit cleared it", "");
    ok(lay_undo() == 1, "undo reports it undid something", "");
    ok(lay_used() == 1, "undo put the sticker back", "");
    ok(same_layer(lay_at(0), &probe), "undo restored every field", "");

    for (i = 0; i < LY_UNDO + 8; i++) {
        lay_undo_push("ring");
        lay_clear(1);
    }
    tries = 0;
    while (lay_undo())
        tries++;
    {
        char num[32];

        snprintf(num, sizeof(num), "%d steps", tries);
        ok(tries >= LY_UNDO - 2 && tries <= LY_UNDO,
           "undo depth is bounded by the ring", num);
    }

    /* ---- undo covers the whole look, not only the stickers ---------------- */
    printf("undo coverage\n");
    lay_init();
    lay_theme_hooks(theme_get, theme_set);
    g_theme[0] = 1;
    g_theme[1] = 90;
    layout_set(0);
    buttons_reset();
    lay_undo_push("whole look");
    g_theme[0] = 5;
    g_theme[1] = 300;
    layout_set(2);
    button_set(ACT_OPEN, 7);
    lay_undo();
    ok(g_theme[0] == 1 && g_theme[1] == 90, "undo restores the room and colour", "");
    ok(layout_get() == 0, "undo restores the layout", "");
    ok(button_get(ACT_OPEN) == 0, "undo restores the pad map", "");

    {
        int before = lay_undo_depth();

        lay_undo_push_coalesce("theme");
        lay_undo_push_coalesce("theme");
        lay_undo_push_coalesce("theme");
        ok(lay_undo_depth() == before + 1, "a run of nudges costs one undo slot", "");
    }

    /* ---- per-item reset -------------------------------------------------- */
    printf("reset\n");
    lay_reset_layer(2);
    ok(lay_at(2)->shape < 0, "a single sticker resets", "");
    lay_set(1, &probe);
    lay_set(2, &probe);
    lay_reset_stickers();
    ok(lay_used() == 0, "reset stickers clears all of them", "");

    /* ---- presets -------------------------------------------------------- */
    printf("presets\n");
    ok(preset_count() >= 20, "at least twenty presets", "");
    {
        int empty = 0;

        for (i = 0; i < preset_count(); i++) {
            if (!preset_name(i)[0] || !preset_genre(i)[0])
                empty++;
        }
        ok(empty == 0, "every preset has a name and a genre", "");
    }
    lay_clear_all();
    preset_apply(3);
    ok(lay_used() > 0, "applying a preset places stickers", "");
    lay_undo();
    ok(lay_used() == 0, "undo takes a preset off again", "");
    {
        int room = 0, hue = -1, sat = 0, rgb = 0;

        preset_theme(0, &room, &hue, &sat, &rgb);
        ok(room >= 0 && sat > 0, "a preset hands back a room and a strength", "");
    }

    /* ---- saved builds ---------------------------------------------------- */
    printf("builds\n");
    lay_clear_all();
    lay_set(0, &probe);
    ok(slot_save(0) == 1, "a build saves into a slot", slot_name(0));
    lay_clear_all();
    ok(lay_used() == 0, "the stack was cleared before loading", "");
    ok(slot_load(0) == 1, "the build loads back", "");
    ok(same_layer(lay_at(0), &probe), "the saved build is byte for byte", "");
    slot_clear(0);
    ok(!slot_used(0), "a slot can be emptied", "");

    /* ---- persistence ----------------------------------------------------- */
    printf("style.txt\n");
    {
        Layer other;

        memset(&other, 0, sizeof(other));
        other.shape = 9;
        other.x = 0.7f;
        other.y = 0.7f;
        other.size = 0.15f;
        other.hue = -1;
        other.alpha = 100;
        other.motion = 0;
        lay_init();
        lay_scope_set(1);
        lay_screen_set(0);
        lay_clear_all();
        lay_set(0, &probe);
        lay_screen_set(2);
        lay_clear_all();
        lay_set(1, &other);
        lay_screen_set(1);
        lay_clear_all();
        lay_save();
        lay_scope_set(0);          /* wipe the live copies in memory */
        lay_clear_all();
        lay_load();
        ok(lay_scope_get() == 1, "the scope survives a restart", "");
        lay_screen_set(0);
        ok(lay_at(0)->shape == probe.shape, "Home's build survived", "");
        lay_screen_set(2);
        ok(lay_at(1)->shape == other.shape, "Videos' build survived", "");
        lay_screen_set(1);
        ok(lay_used() == 0, "the screen that was empty is still empty", "");
        lay_screen_set(0);
        lay_scope_set(0);
        lay_clear_all();
    }

    lay_clear_all();
    lay_set(1, &probe);
    lay_save();
    lay_clear_all();
    lay_load();
    ok(same_layer(lay_at(1), &probe), "a build survives save and load", "");

    /* ---- scope: one build everywhere, or one per screen ------------------- */
    printf("scope\n");
    lay_init();
    lay_scope_set(0);
    lay_clear_all();
    lay_set(0, &probe);
    ok(lay_scope_get() == 0, "starts as one build everywhere", lay_scope_name());
    lay_scope_set(1);
    ok(lay_scope_get() == 1, "per-screen turns on", lay_scope_name());
    ok(lay_used() == 1, "turning it on keeps what was already placed", "");

    /* Home (0) and Music (1) now hold the same build; change Music. */
    lay_screen_set(1);
    ok(lay_used() == 1, "Music starts with the copied build", "");
    lay_clear_all();
    lay_set(2, &probe);
    lay_screen_set(0);
    ok(lay_used() == 1 && lay_at(0)->shape == probe.shape,
       "Home kept its own copy", "");
    ok(lay_at(2)->shape < 0, "Music's change stayed on Music", "");
    lay_screen_set(1);
    ok(lay_at(2)->shape == probe.shape && lay_at(0)->shape < 0,
       "Music still has its own build", "");
    lay_screen_set(0);

    lay_scope_set(0);
    ok(lay_scope_get() == 0, "whole app turns back on", "");
    lay_screen_set(2);
    ok(lay_at(0)->shape == probe.shape, "one build is worn by every screen", "");
    lay_screen_set(0);

    /* ---- layout and buttons --------------------------------------------- */
    printf("layout\n");
    ok(layout_count() >= 3, "three layouts", "");
    for (i = 0; i < layout_count(); i++)
        layout_set(i), ok(layout_get() == i, "layout applies", layout_name(i));
    layout_reset();
    ok(layout_get() == 0, "layout resets to the first", "");

    ok(button_count() >= 8, "eight buttons", "");
    ok(ACT_COUNT == 4, "four actions", "");
    uniq_buttons = 1;
    for (tries = 0; tries < 40; tries++) {
        int seen[16] = {0};

        button_set((tries) % ACT_COUNT, (tries * 3 + 1) % button_count());
        for (i = 0; i < ACT_COUNT; i++) {
            int b = button_get(i);

            if (b < 0 || b >= 16 || seen[b])
                uniq_buttons = 0;
            if (b >= 0 && b < 16)
                seen[b] = 1;
        }
    }
    ok(uniq_buttons, "no two actions ever share a button", "");
    buttons_reset();
    ok(button_get(ACT_OPEN) == 0, "buttons reset to the pad's own labels", "");

    /* A shape made of shapes: two real stickers frozen into one, named, given
     * a home in the Custom pack, drawn, and still there after a restart. */
    lay_init();
    lay_clear_all();
    decor_custom_clear_all();
    {
        Layer a, b;

        memset(&a, 0, sizeof(a));
        a.shape = decor_make(DECOR_STAR, 4);
        a.x = 0.38f;
        a.y = 0.5f;
        a.size = 0.30f;
        a.alpha = 255;
        memset(&b, 0, sizeof(b));
        b.shape = decor_make(DECOR_HEART, 2);
        b.x = 0.62f;
        b.y = 0.5f;
        b.size = 0.24f;
        b.alpha = 255;
        lay_set(0, &a);
        lay_set(1, &b);
    }
    ok(decor_custom_count() == 0, "the shelf starts empty", "");
    ok(lay_freeze("Duo") == 0, "the stage freezes into a shape", "");
    ok(decor_custom_count() == 1, "one custom shape exists", "");
    ok(decor_custom_parts(0) == 2, "both stickers became parts", "");
    ok(!strcmp(decor_custom_name(0), "Duo"), "the shape keeps its name", "");
    ok(decor_pack_of(decor_custom_id(0)) == decor_pack_count() - 1,
       "it lives in the Custom pack", "");
    ok(!strcmp(decor_pack_name(decor_pack_of(decor_custom_id(0))), "Custom"),
       "and that pack is called Custom", "");
    ok(decor_pack_items(decor_pack_count() - 1) == 1,
       "the pack counts it", "");
    {
        uint32_t *px = calloc(220 * 220, sizeof(uint32_t));
        Canvas c;
        DecorDraw d;
        int lit = 0, x, y;

        cv_init(&c, px, 220, 220);

        memset(&d, 0, sizeof(d));
        d.id = decor_custom_id(0);
        d.cx = d.cy = 110;
        d.size = 190;
        d.rgb = 0xffffff;
        d.alpha = 255;
        decor_draw(&c, &d);
        for (y = 0; y < 220; y++)
            for (x = 0; x < 220; x++)
                if (px[y * 220 + x])
                    lit++;
        ok(lit > 2000, "the saved shape draws its parts", "");
        free(px);
    }
    lay_save();
    decor_custom_clear_all();
    ok(decor_custom_count() == 0, "cleared for the reload", "");
    lay_load();
    ok(decor_custom_count() == 1, "the shape survives a restart", "");
    ok(!strcmp(decor_custom_name(0), "Duo"), "with its name", "");
    ok(decor_custom_parts(0) == 2, "and its parts", "");
    ok(decor_custom_add("x", &(DecorPart){0}, 0) == -1,
       "a shape needs at least one part", "");

    printf("\n%d passed, %d failed\n", g_pass, g_fail);
    remove(dir);
    return g_fail ? 1 : 0;
}
