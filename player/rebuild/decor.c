/* decor.c - ~300 shapes from thirteen families. See decor.h.
 *
 * The idea, and why it is not a table of 300 hand-written cases: every sticker
 * is (family, variant). "Star" with 3..16 points at three waist depths is 42
 * shapes from one function; "Flower" with 3..18 petals is 16 more. The pack
 * list is what a person browses; the family is what the editor calls the shape.
 *
 * Letters are shapes too. An initial on a theme is the most personal sticker
 * there is, and the app already ships a font, so A-Z and 0-9 are sampled from
 * the display font's coverage. That is what took this from "a lot" to hundreds.
 */
#include "decor.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fnt_body.h"

typedef enum {
    F_STAR = 0, F_BURST, F_FLOWER, F_POLY, F_RING, F_HEART, F_SPARKLE,
    F_MOON, F_LEAF, F_DROP, F_CLOUD, F_CROSS, F_FRAME, F_SHIELD, F_WAVE,
    F_GHOST, F_BAT, F_SKULL, F_PUMPKIN, F_GIFT, F_EGG, F_TREE, F_NOTE,
    F_CAT, F_BALLOON, F_ARROW, F_LETTER, F_SATIVA, F_INDICA,
    F_COUNT
} Family;

/* variant counts per family; the total is decor_count() and the host test
 * prints it, so a change here is visible rather than assumed. */
static const int k_variants[F_COUNT] = {
    42,  /* star: 14 point counts x 3 waists */
    20,  /* burst: 10 ray counts x 2 densities */
    16,  /* flower: 3..18 petals */
    12,  /* polygon: 3..14 sides */
    10,  /* ring: 1..5 rings x 2 weights */
    6,   /* heart: 3 widths x 2 dips */
    8,   /* sparkle: 4 styles x 2 arms */
    8,   /* moon: 8 phases */
    4,   /* leaf */
    3,   /* drop */
    3,   /* cloud */
    4,   /* cross */
    4,   /* frame */
    3,   /* shield */
    4,   /* wave */
    3,   /* ghost */
    3,   /* bat */
    2,   /* skull */
    3,   /* pumpkin */
    2,   /* gift */
    2,   /* egg */
    3,   /* tree */
    3,   /* note */
    2,   /* cat */
    2,   /* balloon */
    8,   /* arrow: 8 directions */
    36,  /* letter: A-Z, 0-9 */
    8,   /* sativa: 5/7/9 leaflets x width and serration */
    8    /* indica: the same counts, short and broad */
};

static const char *const k_family[F_COUNT] = {
    "Star", "Burst", "Flower", "Polygon", "Ring", "Heart", "Sparkle", "Moon",
    "Leaf", "Drop", "Cloud", "Cross", "Frame", "Shield", "Wave", "Ghost",
    "Bat", "Skull", "Pumpkin", "Gift", "Egg", "Tree", "Note", "Cat",
    "Balloon", "Arrow", "Letter", "Sativa", "Indica"
};

typedef enum {
    K_CLASSIC = 0, K_PARTY, K_NATURE, K_SKY, K_SPOOKY, K_HOLIDAY, K_SHAPES,
    K_LETTERS, K_BOTANICAL, K_CUSTOM, K_COUNT
} Pack;

static const char *const k_pack[K_COUNT] = {
    "Classic", "Party", "Nature", "Sky", "Spooky", "Holiday", "Shapes",
    "Letters", "Botanical", "Custom"
};

static const char *const k_pack_hint[K_COUNT] = {
    "stars, polygons, rings, hearts",
    "bursts, sparkles, frames, party shapes",
    "flowers, leaves, trees, clouds, water",
    "moons, suns, star fields",
    "ghosts, bats, skulls, pumpkins",
    "gifts, eggs, trees, snow",
    "arrows, crosses, shields, waves",
    "A-Z and 0-9, for an initial",
    "sativa long, indica short, seven-fingered leaves",
    "shapes you built and saved"
};

static int inside(int id, float u, float v, float r, float th);

/* ---- shapes made of shapes ---------------------------------------------- */

typedef struct {
    char       name[20];
    DecorPart  p[DECOR_CUSTOM_PARTS];
    int        n;
} Custom;

static Custom s_custom[DECOR_CUSTOM_MAX];
static int    s_custom_n;

int decor_is_custom(int id)
{
    return id >= DECOR_CUSTOM_BASE;
}

int decor_custom_count(void)
{
    return s_custom_n;
}

int decor_custom_id(int i)
{
    return DECOR_CUSTOM_BASE + i;
}

const char *decor_custom_name(int i)
{
    return (i < 0 || i >= s_custom_n) ? "" : s_custom[i].name;
}

int decor_custom_parts(int i)
{
    return (i < 0 || i >= s_custom_n) ? 0 : s_custom[i].n;
}

const DecorPart *decor_custom_part(int i, int k)
{
    if (i < 0 || i >= s_custom_n || k < 0 || k >= s_custom[i].n)
        return NULL;
    return &s_custom[i].p[k];
}

int decor_custom_add(const char *name, const DecorPart *parts, int n)
{
    int i, slot = -1;

    if (!parts || n < 1 || n > DECOR_CUSTOM_PARTS)
        return -1;
    for (i = 0; i < n; i++)
        if (parts[i].shape >= 0 && decor_is_custom(parts[i].shape))
            return -1;                       /* no shape inside a shape inside */
    for (i = 0; i < DECOR_CUSTOM_MAX; i++)
        if (!s_custom[i].n) {
            slot = i;
            break;
        }
    if (slot < 0)
        return -1;                           /* the shelf is full, and it says so */
    memset(&s_custom[slot], 0, sizeof(s_custom[slot]));
    if (name && name[0]) {
        size_t k = strlen(name);

        if (k >= sizeof(s_custom[slot].name))
            k = sizeof(s_custom[slot].name) - 1;
        memcpy(s_custom[slot].name, name, k);
        s_custom[slot].name[k] = 0;
    } else {
        snprintf(s_custom[slot].name, sizeof(s_custom[slot].name), "Shape %d",
                 slot + 1);
    }
    if (n > DECOR_CUSTOM_PARTS)
        n = DECOR_CUSTOM_PARTS;
    for (i = 0; i < n; i++)
        s_custom[slot].p[i] = parts[i];
    s_custom[slot].n = n;
    if (slot + 1 > s_custom_n)
        s_custom_n = slot + 1;
    return slot;
}

void decor_custom_clear(int i)
{
    int k;

    if (i < 0 || i >= DECOR_CUSTOM_MAX)
        return;
    memset(&s_custom[i], 0, sizeof(s_custom[i]));
    while (s_custom_n > 0 && !s_custom[s_custom_n - 1].n)
        s_custom_n--;
    for (k = 0; k < DECOR_CUSTOM_MAX; k++)
        if (s_custom[k].n && k >= s_custom_n)
            s_custom_n = k + 1;
}

void decor_custom_clear_all(void)
{
    memset(s_custom, 0, sizeof(s_custom));
    s_custom_n = 0;
}

/* One pixel test against a saved stack: undo the part's turn, ask the built-in
 * shape whether it is inside, in that part's own box. */
static int custom_inside(int idx, float u, float v)
{
    int i;

    if (idx < 0 || idx >= s_custom_n)
        return 0;
    for (i = 0; i < s_custom[idx].n; i++) {
        const DecorPart *p = &s_custom[idx].p[i];
        float ca, sa, x, y, pu, pv;

        if (p->shape < 0 || p->size <= 0.0f)
            continue;
        ca = cosf(-p->rot);
        sa = sinf(-p->rot);
        x = (u - p->dx) / p->size;
        y = (v - p->dy) / p->size;
        pu = x * ca + y * sa;
        pv = -x * sa + y * ca;
        if (inside(p->shape, pu, pv, sqrtf(pu * pu + pv * pv),
                   atan2f(pv, pu)))
            return 1;
    }
    return 0;
}

/* Which family belongs to which pack. */
static int family_pack(int f)
{
    switch (f) {
    case F_STAR: case F_POLY: case F_RING: case F_HEART: return K_CLASSIC;
    case F_BURST: case F_SPARKLE: case F_FRAME: case F_NOTE: return K_PARTY;
    case F_FLOWER: case F_LEAF: case F_CLOUD: case F_DROP: return K_NATURE;
    case F_MOON: return K_SKY;
    case F_GHOST: case F_BAT: case F_SKULL: case F_PUMPKIN:
        return K_SPOOKY;
    case F_GIFT: case F_EGG: case F_TREE: return K_HOLIDAY;
    case F_CROSS: case F_SHIELD: case F_WAVE: return K_SHAPES;
    case F_LETTER: return K_LETTERS;
    case F_SATIVA: case F_INDICA: return K_BOTANICAL;
    default: return K_PARTY;
    }
}

/* ---- index space -------------------------------------------------------- */

static int first_of(int f)
{
    int i, n = 0;

    for (i = 0; i < f; i++)
        n += k_variants[i];
    return n;
}

static int total(void)
{
    int i, n = 0;

    for (i = 0; i < F_COUNT; i++)
        n += k_variants[i];
    return n;
}

void decor_split(int id, int *family, int *variant)
{
    int f;

    *family = 0;
    *variant = 0;
    if (id < 0)
        return;
    for (f = 0; f < F_COUNT; f++) {
        if (id < k_variants[f]) {
            *family = f;
            *variant = id;
            return;
        }
        id -= k_variants[f];
    }
}

int decor_make(int family, int variant)
{
    if (family < 0 || family >= F_COUNT)
        family = 0;
    if (variant < 0 || variant >= k_variants[family])
        variant = 0;
    return first_of(family) + variant;
}

static void split(int id, int *family, int *variant)
{
    int f;

    *family = F_STAR;
    *variant = 0;
    if (id < 0)
        return;
    for (f = 0; f < F_COUNT; f++) {
        if (id < k_variants[f]) {
            *family = f;
            *variant = id;
            return;
        }
        id -= k_variants[f];
    }
}

int decor_count(void)
{
    return total();
}

const char *decor_family_name(int i)
{
    int f, v;

    split(i, &f, &v);
    return k_family[f];
}

/* Names are built from the family and the variant's own number, so a shape can
 * always be found again by name ("Star 9", "Flower 12", "Letter K"). */
const char *decor_name(int i)
{
    static char buf[40];
    int f, v;

    if (decor_is_custom(i)) {
        i -= DECOR_CUSTOM_BASE;
        snprintf(buf, sizeof(buf), "Custom: %s", decor_custom_name(i));
        return buf;
    }

    if (i < 0 || i >= decor_count())
        return "?";
    split(i, &f, &v);
    switch (f) {
    case F_STAR:
        snprintf(buf, sizeof(buf), "Star %d%s", 3 + v / 3,
                 v % 3 == 0 ? "" : v % 3 == 1 ? " soft" : " sharp");
        break;
    case F_BURST:
        snprintf(buf, sizeof(buf), "Burst %d%s", 5 + (v / 2) * 2,
                 v % 2 ? " fine" : "");
        break;
    case F_FLOWER:
        snprintf(buf, sizeof(buf), "Flower %d", 3 + v);
        break;
    case F_POLY:
        snprintf(buf, sizeof(buf), "%d-gon", 3 + v);
        break;
    case F_RING:
        snprintf(buf, sizeof(buf), "Ring %d%s", 1 + v / 2,
                 v % 2 ? " thick" : "");
        break;
    case F_HEART:
        snprintf(buf, sizeof(buf), "Heart %d%s", 1 + v / 2,
                 v % 2 ? " deep" : "");
        break;
    case F_SPARKLE:
        snprintf(buf, sizeof(buf), "Sparkle %d%s", 4 + (v / 2) * 2,
                 v % 2 ? " thin" : "");
        break;
    case F_MOON:
        snprintf(buf, sizeof(buf), "Moon %d/8", v + 1);
        break;
    case F_LEAF:
        snprintf(buf, sizeof(buf), "Leaf %d", v + 1);
        break;
    case F_DROP:
        snprintf(buf, sizeof(buf), "Drop %d", v + 1);
        break;
    case F_CLOUD:
        snprintf(buf, sizeof(buf), "Cloud %d", v + 1);
        break;
    case F_CROSS:
        snprintf(buf, sizeof(buf), "Cross %d", v + 1);
        break;
    case F_FRAME:
        snprintf(buf, sizeof(buf), "Frame %d", v + 1);
        break;
    case F_SHIELD:
        snprintf(buf, sizeof(buf), "Shield %d", v + 1);
        break;
    case F_WAVE:
        snprintf(buf, sizeof(buf), "Wave %d", v + 1);
        break;
    case F_GHOST:
        snprintf(buf, sizeof(buf), "Ghost %d", v + 1);
        break;
    case F_BAT:
        snprintf(buf, sizeof(buf), "Bat %d", v + 1);
        break;
    case F_SKULL:
        snprintf(buf, sizeof(buf), "Skull %d", v + 1);
        break;
    case F_PUMPKIN:
        snprintf(buf, sizeof(buf), "Pumpkin %d", v + 1);
        break;
    case F_GIFT:
        snprintf(buf, sizeof(buf), "Gift %d", v + 1);
        break;
    case F_EGG:
        snprintf(buf, sizeof(buf), "Egg %d", v + 1);
        break;
    case F_TREE:
        snprintf(buf, sizeof(buf), "Tree %d", v + 1);
        break;
    case F_NOTE:
        snprintf(buf, sizeof(buf), "Note %d", v + 1);
        break;
    case F_CAT:
        snprintf(buf, sizeof(buf), "Cat %d", v + 1);
        break;
    case F_BALLOON:
        snprintf(buf, sizeof(buf), "Balloon %d", v + 1);
        break;
    case F_SATIVA:
        snprintf(buf, sizeof(buf), "Sativa %d%s", 5 + (v % 3) * 2,
                 v < 3 ? "" : v < 6 ? " broad" : " fine");
        break;
    case F_INDICA:
        snprintf(buf, sizeof(buf), "Indica %d%s", 5 + (v % 3) * 2,
                 v < 3 ? "" : v < 6 ? " broad" : " fine");
        break;
    case F_ARROW: {
        static const char *const dir[] = {
            "N", "NE", "E", "SE", "S", "SW", "W", "NW"
        };

        snprintf(buf, sizeof(buf), "Arrow %s", dir[v]);
        break;
    }
    default:
        snprintf(buf, sizeof(buf), "Letter %c",
                 v < 26 ? (char)('A' + v) : (char)('0' + (v - 26)));
        break;
    }
    return buf;
}

int decor_pack_count(void)
{
    return K_COUNT;
}

const char *decor_pack_name(int pack)
{
    return (pack < 0 || pack >= K_COUNT) ? "?" : k_pack[pack];
}

const char *decor_pack_hint(int pack)
{
    return (pack < 0 || pack >= K_COUNT) ? "" : k_pack_hint[pack];
}

int decor_pack_of(int i)
{
    int f, v;

    if (decor_is_custom(i))
        return K_CUSTOM;

    split(i, &f, &v);
    return family_pack(f);
}

int decor_pack_first(int pack)
{
    return decor_pack_items(pack) > 0 ? decor_pack_at(pack, 0) : -1;
}

int decor_pack_items(int pack)
{
    int n = 0, f;

    if (pack == K_CUSTOM)
        return s_custom_n;

    for (f = 0; f < F_COUNT; f++)
        if (family_pack(f) == pack)
            n += k_variants[f];
    return n;
}

int decor_pack_at(int pack, int k)
{
    int f, i, seen = 0;

    if (pack == K_CUSTOM)
        return (k >= 0 && k < s_custom_n) ? DECOR_CUSTOM_BASE + k : -1;

    /* Walk the packs in family order so the gallery reads in a stable order and
     * the index is the same after a restart. */
    for (f = 0; f < F_COUNT; f++) {
        if (family_pack(f) != pack)
            continue;
        for (i = 0; i < k_variants[f]; i++, seen++)
            if (seen == k)
                return first_of(f) + i;
    }
    return -1;
}

static int inside(int id, float u, float v, float r, float th);

/* ---- geometry ----------------------------------------------------------- */

/* Regular star: fills between two radii that alternate. */
static int star(int points, float inner, float r, float th)
{
    float step = 6.2831853f / (float)points;
    float a = fmodf(th + 1.5707963f, step);

    if (a < 0)
        a += step;
    {
        float t = a / step;                 /* 0..1 around one point */
        float edge = inner + (1.0f - inner) *
                     (1.0f - fabsf(1.0f - 2.0f * t));
        return r <= edge * 0.98f;
    }
}

static int regular(int sides, float r, float th)
{
    float step = 6.2831853f / (float)sides;
    float a = fmodf(th + 3.14159265f, step) - step * 0.5f;

    return r * cosf(a) <= 0.94f;
}

/* Letters: sample the display font's own coverage, so an initial is the app's
 * typeface and not a second library of outlines. */
static int letter(int v, float u, float vv)
{
    const Font *f = &fnt_body;
    int code = v < 26 ? 'A' + v : '0' + (v - 26);
    int gi = code - f->first;
    const Glyph *gl;
    float gw, gh;
    int px, py;

    if (gi < 0 || gi >= f->count)
        return 0;
    gl = &f->g[gi];
    if (!gl->w || !gl->h)
        return 0;
    /* Fit the glyph's own box into the sticker box, keeping the shape. */
    gw = (float)gl->w;
    gh = (float)gl->h;
    {
        float sx = (u + 1.0f) * 0.5f * gw;
        float sy = (1.0f + -vv) * 0.5f * gh;    /* v points up, glyphs down */

        px = (int)sx;
        py = (int)sy;
        if (px < 0 || py < 0 || px >= gl->w || py >= gl->h)
            return 0;
        return f->alpha[(gl->y + py) * f->aw + gl->x + px] > 96;
    }
}

static int inside(int id, float u, float v, float r, float th)
{
    int fam, var;
    float a = fabsf(u), b = fabsf(v);

    split(id, &fam, &var);

    switch (fam) {
    case F_STAR:
        /* 14 point counts x 3 waists: 0.30 sharp, 0.48 classic, 0.66 soft. */
        return star(3 + var / 3, var % 3 == 0 ? 0.66f
                              : var % 3 == 1 ? 0.48f : 0.30f, r, th);
    case F_BURST: {
        int rays = 5 + (var / 2) * 2;

        if (var % 2) {                      /* fine: thin long rays */
            float k = cosf((float)rays * th * 0.5f);

            return r < 0.95f && fabsf(k) > 0.72f;
        }
        return star(rays, 0.22f, r, th);
    }
    case F_FLOWER: {
        int petals = 3 + var;

        return r <= 0.28f + 0.66f * fabsf(cosf((float)petals * th * 0.5f)) * 0.9f;
    }
    case F_POLY:
        return regular(3 + var, r, th);
    case F_RING: {
        int rings = 1 + var / 2;
        float i;

        for (i = 0; i < rings; i++) {
            float rr = 0.9f - i * (0.9f / (float)rings);

            if (fabsf(r - rr) < (var % 2 ? 0.08f : 0.045f))
                return 1;
        }
        return 0;
    }
    case F_HEART: {
        float w = 0.95f + (var / 2) * 0.15f;
        float d = var % 2 ? 1.35f : 1.0f;
        float x = u * w, y = v * 1.05f + 0.12f;

        return (x * x + y * y - 0.55f) * (x * x + y * y - 0.55f) *
               (x * x + y * y - 0.55f) - x * x * y * y * y * d < 0.0f;
    }
    case F_SPARKLE: {
        int arms = 4 + (var / 2) * 2;
        int k, thin = var % 2;

        for (k = 0; k < arms; k++) {
            float ang = (float)k * 3.14159265f * 2.0f / (float)arms;
            float d = fabsf(sinf(th - ang)) * r;

            if (d < (thin ? 0.035f : 0.07f) && r < 0.95f)
                return 1;
        }
        return r < 0.18f;
    }
    case F_MOON: {
        float phase = (float)var / 8.0f;
        float cx = -0.15f + phase * 0.75f;
        float dx = u - cx, dy = v;
        float rr = sqrtf(dx * dx + dy * dy);
        float dx2 = u - (cx + 0.34f), dy2 = v;
        float r2 = sqrtf(dx2 * dx2 + dy2 * dy2);

        return rr < 0.82f && !(r2 < 0.80f);
    }
    case F_LEAF: {
        float w = 0.42f + var * 0.06f;

        if (v > 0.9f || v < -0.9f)
            return 0;
        return a <= w * cosf(v * 1.5708f) * 0.98f;
    }
    case F_DROP:
        return (var == 0) ? (r < 0.55f)
             : (var == 1) ? (r < 0.7f && r > 0.5f)
             : r < 0.62f + 0.2f * cosf(th);
    case F_CLOUD: {
        int k;

        for (k = 0; k < 3 + var; k++) {
            float cx = -0.5f + (float)k * 0.33f;
            float cy = 0.12f * sinf((float)k);

            if ((u - cx) * (u - cx) + (v - cy) * (v - cy) < 0.33f * 0.33f)
                return 1;
        }
        return a < 0.32f && b < 0.18f;
    }
    case F_CROSS:
        return (a < 0.16f + var * 0.03f && b < 0.9f) ||
               (b < 0.16f + var * 0.03f && a < 0.9f);
    case F_FRAME: {
        float t = 0.06f + var * 0.03f;

        return (a > 0.9f - t * 2 && a < 0.95f && b < 0.95f) ||
               (b > 0.9f - t * 2 && b < 0.95f && a < 0.95f);
    }
    case F_SHIELD:
        if (v > 0.35f)
            return a < 0.7f - var * 0.08f;
        return a < (0.7f - var * 0.08f) * (v + 0.95f) / 1.3f + 0.05f;
    case F_WAVE: {
        float amp = 0.18f + var * 0.07f;

        return fabsf(v - amp * sinf(u * 4.0f + (float)var)) < 0.1f && a < 0.95f;
    }
    case F_GHOST:
        if (v > 0.05f)
            return r < 0.6f + var * 0.03f;
        return a < 0.6f + var * 0.03f && v > -0.62f + 0.08f * sinf(u * 8.0f);
    case F_BAT: {
        float w = 0.2f + var * 0.05f;

        if ((u / w) * (u / w) + (v / 0.28f) * (v / 0.28f) < 1.0f)
            return 1;
        if (a > 0.14f && a < 0.96f) {
            float wing = 0.3f * (1.0f - (a - 0.14f) / 0.82f);

            if (b < wing + 0.05f * sinf(a * (10.0f + var * 3.0f)))
                return 1;
        }
        return v > 0.26f && v < 0.44f && a < 0.18f;
    }
    case F_SKULL:
        if (var == 0)
            return r < 0.6f || (a < 0.34f && v < -0.32f && v > -0.8f);
        return r < 0.55f && !(b < 0.18f && v > -0.1f && v < 0.12f) &&
               !(a < 0.1f && v > 0.1f && v < 0.3f);
    case F_PUMPKIN:
        return (u / (0.8f + var * 0.04f)) * (u / (0.8f + var * 0.04f)) +
               (v / 0.62f) * (v / 0.62f) < 1.0f ||
               (a < 0.08f && v > 0.55f && v < 0.9f);
    case F_GIFT: {
        float half = var ? 0.56f : 0.64f;

        if (a < half && b < 0.5f)
            return 1;
        if (a < 0.08f || b < 0.08f)
            return 1;
        return (u * u + (v - 0.58f) * (v - 0.58f)) < 0.13f * 0.13f;
    }
    case F_EGG:
        return (u / (0.4f + var * 0.04f)) * (u / (0.4f + var * 0.04f)) +
               (v / 0.62f) * (v / 0.62f) < 1.0f;
    case F_TREE: {
        float w = 0.72f + var * 0.06f;

        if (v > -0.35f && v < 0.75f && a < w * (0.75f - v) / 1.1f)
            return 1;
        return a < 0.11f && v < -0.35f && v > -0.85f;
    }
    case F_NOTE:
        if ((var == 0 || var == 2) &&
            ((u + 0.1f) * (u + 0.1f) + (v + 0.5f) * (v + 0.5f)) < 0.27f * 0.27f)
            return 1;
        if ((var == 1) &&
            ((u + 0.45f) * (u + 0.45f) + (v + 0.5f) * (v + 0.5f)) < 0.2f * 0.2f)
            return 1;
        if (a > 0.28f - var * 0.04f && a < 0.42f - var * 0.04f &&
            v > -0.5f && v < 0.7f)
            return 1;
        return v > 0.4f && v < 0.78f && u > 0.02f && u < 0.75f - (v - 0.4f);
    case F_CAT:
        if (r < 0.58f + var * 0.04f)
            return 1;
        return v > 0.34f && v < 0.96f - a * 0.85f && a < 0.58f;
    case F_BALLOON:
        if ((u / 0.46f) * (u / 0.46f) + (v / 0.56f) * (v / 0.56f) < 1.0f)
            return 1;
        return b < 0.02f + var * 0.02f && v < -0.5f && v > -0.95f;
    case F_SATIVA:
    case F_INDICA: {
        /* One leaf on a stem. The centre leaflet is the longest and the pairs
         * either side step down and lean out, which is the silhouette a
         * seven-fingered leaf actually has. Sativa is long and narrow, indica
         * short and broad: the two are separate families because that ratio is
         * the whole difference, and a width slider is not a shape. */
        int   long_leaf = fam == F_SATIVA;
        int   n = 5 + (var % 3) * 2;
        int   k, mid = (n - 1) / 2;
        float x = u, y = v + 0.9f;
        float len = long_leaf ? 1.72f : 1.26f;
        float wid = long_leaf ? 0.115f : 0.235f;
        float spread = long_leaf ? 0.56f : 0.44f;
        float extra = (float)(var / 3);
        float saw = 0.94f - 0.05f * extra;
        float depth = 0.10f + 0.04f * extra;

        if (fabsf(x) < 0.02f && y > -0.01f && y < 1.0f)
            return 1;                            /* the stem */
        for (k = 0; k < n; k++) {
            float a = ((float)(k - mid)) * spread;
            float dx = sinf(a), dy = cosf(a);
            float t = x * dx + y * dy;
            float s = fabsf(x * dy - y * dx);
            float ll = len * (1.0f - (long_leaf ? 0.075f : 0.115f) *
                            (float)(k > mid ? k - mid : mid - k));
            float hw = (wid + extra * 0.035f);
            float taper, teeth;

            if (t < 0.01f || t > ll)
                continue;
            taper = sinf(3.14159265f * t / ll);
            if (taper < 0.02f)
                continue;
            taper = sqrtf(taper);                /* a blade, not a diamond */
            teeth = 1.0f - depth * (0.5f + 0.5f * sinf(11.0f * t / ll * 6.283f));
            if (s < hw * taper * saw * teeth)
                return 1;
        }
        return 0;
    }
    case F_ARROW: {
        float ang = (float)var * 0.7853982f;
        float x = u * cosf(ang) + v * sinf(ang);
        float y = -u * sinf(ang) + v * cosf(ang);

        if (fabsf(x) < 0.14f && y > -0.2f && y < 0.9f)
            return 1;
        return y > 0.35f && fabsf(x) < (0.9f - y) * 0.9f;
    }
    default:
        return letter(var, u, v);
    }
}

void decor_draw(Canvas *c, const DecorDraw *d)
{
    int   half = d->size / 2;
    int   x0 = d->cx - half, y0 = d->cy - half;
    int   x1 = d->cx + half, y1 = d->cy + half;
    float ca = cosf(d->spin), sa = sinf(d->spin);
    int   x, y;

    if (half <= 0)
        return;
    if (x0 < c->cx0) x0 = c->cx0;
    if (y0 < c->cy0) y0 = c->cy0;
    if (x1 > c->cx1) x1 = c->cx1;
    if (y1 > c->cy1) y1 = c->cy1;

    for (y = y0; y <= y1; y++) {
        float v0 = (float)(y - d->cy) / (float)half;

        for (x = x0; x <= x1; x++) {
            float u0 = (float)(x - d->cx) / (float)half;
            float u =  u0 * ca + v0 * sa;
            float v = -u0 * sa + v0 * ca;
            float r = sqrtf(u * u + v * v);
            int   hit;

            if (decor_is_custom(d->id))
                hit = custom_inside(d->id - DECOR_CUSTOM_BASE, u, v);
            else
                hit = inside(d->id, u, v, r, atan2f(v, u));
            if (hit)
                cv_blend(c, x, y, d->rgb, d->alpha);
        }
    }
}
