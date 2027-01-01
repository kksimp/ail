/* The generic GTK 3 host for std.app on Linux (ADR 0838). It draws whatever
 * view tree the AIL program sends on standard input and reports what the user
 * does on standard output, newline-delimited JSON with "v":1 on the first line
 * each way (spec std.app.7-9). It knows nothing about any one app, and speaks
 * the same protocol as tools/app-host/macos. Needs GTK 3 only (no other
 * packages): build with run.sh.
 */
#include <gtk/gtk.h>
#include <gdk/gdkkeysyms.h>
#include <gdk/gdkx.h>
#include <gio/gunixfdlist.h>
#include <fontconfig/fontconfig.h>
#include <pango/pangofc-fontmap.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <unistd.h>

/* ---- JSON (std.app.7-8): just enough to read a view line ---- */

typedef enum { J_NULL, J_BOOL, J_NUM, J_STR, J_ARR, J_OBJ } JKind;
typedef struct JVal JVal;
struct JVal {
    JKind kind;
    double num;
    char *str;       /* J_STR */
    int n;           /* J_ARR, J_OBJ: element count */
    char **keys;     /* J_OBJ */
    JVal **vals;     /* J_ARR, J_OBJ */
};

static void jfree(JVal *v) {
    if (!v) return;
    free(v->str);
    for (int i = 0; i < v->n; i++) {
        if (v->keys) free(v->keys[i]);
        jfree(v->vals[i]);
    }
    free(v->keys);
    free(v->vals);
    free(v);
}

static void jws(const char **p) { while (**p == ' ' || **p == '\t' || **p == '\r' || **p == '\n') (*p)++; }

static void put_utf8(GString *s, unsigned c) { g_string_append_unichar(s, c ? c : 0xfffd); }

static unsigned hex4(const char *p) {
    unsigned v = 0;
    for (int i = 0; i < 4; i++) {
        char c = p[i];
        v <<= 4;
        if (c >= '0' && c <= '9') v |= c - '0';
        else if (c >= 'a' && c <= 'f') v |= c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') v |= c - 'A' + 10;
        else return 0xfffd;
    }
    return v;
}

static char *jstring(const char **p) {
    GString *s = g_string_new("");
    (*p)++; /* opening quote */
    while (**p && **p != '"') {
        if (**p == '\\') {
            (*p)++;
            switch (**p) {
            case 'n': g_string_append_c(s, '\n'); break;
            case 't': g_string_append_c(s, '\t'); break;
            case 'r': g_string_append_c(s, '\r'); break;
            case 'b': g_string_append_c(s, '\b'); break;
            case 'f': g_string_append_c(s, '\f'); break;
            case 'u': {
                unsigned c = hex4(*p + 1);
                *p += 4;
                if (c >= 0xd800 && c < 0xdc00 && (*p)[1] == '\\' && (*p)[2] == 'u') {
                    unsigned lo = hex4(*p + 3);
                    if (lo >= 0xdc00 && lo < 0xe000) {
                        c = 0x10000 + ((c - 0xd800) << 10) + (lo - 0xdc00);
                        *p += 6;
                    }
                }
                put_utf8(s, c);
                break;
            }
            case 0: goto done;
            default: g_string_append_c(s, **p); break;
            }
            (*p)++;
        } else {
            g_string_append_c(s, **p);
            (*p)++;
        }
    }
done:
    if (**p == '"') (*p)++;
    return g_string_free(s, FALSE);
}

static JVal *jparse(const char **p) {
    jws(p);
    JVal *v = calloc(1, sizeof *v);
    if (**p == '{') {
        v->kind = J_OBJ;
        (*p)++;
        jws(p);
        int cap = 0;
        while (**p && **p != '}') {
            jws(p);
            if (**p != '"') { jfree(v); return NULL; }
            char *k = jstring(p);
            jws(p);
            if (**p != ':') { free(k); jfree(v); return NULL; }
            (*p)++;
            JVal *c = jparse(p);
            if (!c) { free(k); jfree(v); return NULL; }
            if (v->n == cap) {
                cap = cap ? cap * 2 : 8;
                v->keys = realloc(v->keys, cap * sizeof *v->keys);
                v->vals = realloc(v->vals, cap * sizeof *v->vals);
            }
            v->keys[v->n] = k;
            v->vals[v->n++] = c;
            jws(p);
            if (**p == ',') (*p)++;
        }
        if (**p == '}') (*p)++;
    } else if (**p == '[') {
        v->kind = J_ARR;
        (*p)++;
        jws(p);
        int cap = 0;
        while (**p && **p != ']') {
            JVal *c = jparse(p);
            if (!c) { jfree(v); return NULL; }
            if (v->n == cap) {
                cap = cap ? cap * 2 : 8;
                v->vals = realloc(v->vals, cap * sizeof *v->vals);
            }
            v->vals[v->n++] = c;
            jws(p);
            if (**p == ',') (*p)++;
        }
        if (**p == ']') (*p)++;
    } else if (**p == '"') {
        v->kind = J_STR;
        v->str = jstring(p);
    } else if (!strncmp(*p, "true", 4)) {
        v->kind = J_BOOL; v->num = 1; *p += 4;
    } else if (!strncmp(*p, "false", 5)) {
        v->kind = J_BOOL; v->num = 0; *p += 5;
    } else if (!strncmp(*p, "null", 4)) {
        *p += 4;
    } else if (**p == '-' || (**p >= '0' && **p <= '9')) {
        char *end;
        v->kind = J_NUM;
        v->num = g_ascii_strtod(*p, &end);
        *p = end;
    } else {
        jfree(v);
        return NULL;
    }
    return v;
}

static JVal *jget(const JVal *o, const char *k) {
    if (!o || o->kind != J_OBJ) return NULL;
    for (int i = 0; i < o->n; i++) if (!strcmp(o->keys[i], k)) return o->vals[i];
    return NULL;
}
/* Detaches member `k` of `o` so that freeing `o` keeps it; the caller frees it with jfree. */
static JVal *jtake(JVal *o, const char *k) {
    if (!o || o->kind != J_OBJ) return NULL;
    for (int i = 0; i < o->n; i++) if (!strcmp(o->keys[i], k)) { JVal *v = o->vals[i]; o->vals[i] = NULL; return v; }
    return NULL;
}
static double jnum(const JVal *o, const char *k) { JVal *v = jget(o, k); return v && (v->kind == J_NUM || v->kind == J_BOOL) ? v->num : 0; }
static const char *jstr(const JVal *o, const char *k) { JVal *v = jget(o, k); return v && v->kind == J_STR ? v->str : ""; }
static gboolean jflag(const JVal *o, const char *k) { return jnum(o, k) != 0; }

/* ---- Output: events to standard output, one JSON object per line (std.app.8) ---- */

static gboolean greeted = FALSE;

static void esc(GString *s, const char *t) {
    g_string_append_c(s, '"');
    for (const unsigned char *p = (const unsigned char *)t; *p; p++) {
        switch (*p) {
        case '"': g_string_append(s, "\\\""); break;
        case '\\': g_string_append(s, "\\\\"); break;
        case '\n': g_string_append(s, "\\n"); break;
        case '\r': g_string_append(s, "\\r"); break;
        case '\t': g_string_append(s, "\\t"); break;
        default:
            if (*p < 0x20) g_string_append_printf(s, "\\u%04x", *p);
            else g_string_append_c(s, *p);
        }
    }
    g_string_append_c(s, '"');
}

typedef struct { GString *s; } Ev;

static Ev ev_new(const char *kind) {
    Ev e = { g_string_new("{") };
    if (!greeted) { g_string_append(e.s, "\"v\":1,"); greeted = TRUE; }
    g_string_append(e.s, "\"kind\":");
    esc(e.s, kind);
    return e;
}
static void ev_str(Ev *e, const char *k, const char *v) { g_string_append_printf(e->s, ",\"%s\":", k); esc(e->s, v); }
static void ev_num(Ev *e, const char *k, double v) {
    char b[G_ASCII_DTOSTR_BUF_SIZE];
    g_ascii_formatd(b, sizeof b, "%.3f", v); /* never a decimal comma */
    g_string_append_printf(e->s, ",\"%s\":%s", k, b);
}
static void ev_int(Ev *e, const char *k, long v) { g_string_append_printf(e->s, ",\"%s\":%ld", k, v); }
/* More digits than ev_num, for times (a `vsync` `dx` is seconds, so 3 places lose a frame's length). */
static void ev_float(Ev *e, const char *k, double v) {
    char b[G_ASCII_DTOSTR_BUF_SIZE];
    g_ascii_formatd(b, sizeof b, "%.6f", v);
    g_string_append_printf(e->s, ",\"%s\":%s", k, b);
}
static void ev_bool(Ev *e, const char *k, gboolean v) { g_string_append_printf(e->s, ",\"%s\":%s", k, v ? "true" : "false"); }
static void ev_send(Ev *e) {
    g_string_append(e->s, "}\n");
    fwrite(e->s->str, 1, e->s->len, stdout);
    fflush(stdout);
    g_string_free(e->s, TRUE);
}
static GtkWidget *window; /* the app's window, defined further down */

/* std.app.31: the primary monitor's size in points, and the scale of the monitor the window is on. */
static void ev_screen(Ev *e) {
    GdkDisplay *d = gdk_display_get_default();
    GdkMonitor *m = d ? gdk_display_get_primary_monitor(d) : NULL;
    if (!m && d && gdk_display_get_n_monitors(d) > 0) m = gdk_display_get_monitor(d, 0);
    if (!m) return;
    GdkRectangle g;
    gdk_monitor_get_geometry(m, &g);
    ev_num(e, "screen_w", g.width);
    ev_num(e, "screen_h", g.height);
    ev_num(e, "scale", window && gtk_widget_get_realized(window) ? gtk_widget_get_scale_factor(window) : gdk_monitor_get_scale_factor(m));
}
/* std.app.25, std.app.33: in edge mode the window has no title bar and the host's own controls sit
   at the top-right, so `start` and `resize` carry what they take. */
#define EDGE_CTL_W 138.0 /* three buttons of 46 points */
#define EDGE_CTL_H 32.0
static gboolean edge_mode = FALSE;
static const char *app_name = NULL; /* AIL_APP_NAME (kksimp/ail#2334) */
static void ev_insets(Ev *e) {
    if (!edge_mode) return;
    ev_num(e, "inset_left", 0);
    ev_num(e, "inset_top", EDGE_CTL_H);
    ev_num(e, "inset_right", EDGE_CTL_W);
}
/* std.app.50: outside edge mode the window shows the app's menu bar. */
static void ev_menu_bar(Ev *e) { ev_bool(e, "menu_bar", !edge_mode); }
static void send_simple(const char *kind) { Ev e = ev_new(kind); ev_send(&e); }
static void send_id(const char *kind, const char *id) { Ev e = ev_new(kind); ev_str(&e, "id", id); ev_send(&e); }

/* ---- The view tree (std.app.2-3) ---- */

typedef enum { O_STR, O_FILL, O_SHADE, O_STROKE, O_PIC, O_BITMAP, O_CLIP, O_UNCLIP, O_ROUND, O_POLY, O_LINE, O_CURSOR, O_TIP, O_CARET } OpKind;
typedef struct {
    OpKind kind;
    double x, y, w, h, x2, y2, size, width, alpha;
    double r, stroke;        /* O_ROUND (std.app.32) */
    double spacing;          /* O_STR: letter-spacing in points (std.app.36) */
    double radii[4];         /* O_CLIP: corner radii tl, tr, br, bl (std.app.37); all 0 is a plain rectangle */
    double *pts; int npts;   /* O_POLY, O_LINE: x0, y0, x1, y1, ...; npts is the number of points */
    int color;
    char *text, *font;   /* O_STR: text, font; O_PIC: text is src; O_BITMAP: text is the id; O_CURSOR: the shape; O_TIP: the tooltip */
    gboolean bold, italic, underline;
    int weight;              /* O_STR: CSS weight 1-1000, 0 when only `bold` is given (std.app.39) */
    char *vars;              /* O_STR: font-variation-settings, "" for none (std.app.39) */
    char *feats;             /* O_STR: font-feature-settings, "" for none (std.app.43) */
} Op;

typedef enum { N_LABEL, N_BUTTON, N_FIELD, N_TOGGLE, N_COLUMN, N_ROW, N_SPACER, N_CANVAS } NodeKind;
typedef struct Node Node;
struct Node {
    NodeKind kind;
    char *id, *text, *hint;   /* text: label text, caption or field value */
    gboolean on;
    double w, h;
    Op *ops;
    int nops;
    Node **kids;
    int nkids;
    GtkWidget *widget;
};

static void node_free(Node *n) {
    if (!n) return;
    free(n->id); free(n->text); free(n->hint);
    for (int i = 0; i < n->nops; i++) { free(n->ops[i].text); free(n->ops[i].font); free(n->ops[i].vars); free(n->ops[i].feats); free(n->ops[i].pts); }
    free(n->ops);
    for (int i = 0; i < n->nkids; i++) node_free(n->kids[i]);
    free(n->kids);
    free(n);
}

/* Bitmaps are kept by id so a later view can omit the data (std.app.3). */
static gboolean debug = FALSE; /* AIL_HOST_DEBUG=FILE logs canvas sizes and clips to FILE (=1: stderr) */
static FILE *dbg;

static GHashTable *bitmaps; /* id -> cairo_surface_t* */
static GHashTable *reduced; /* "kind:src|WxH" -> cairo_surface_t*: an image already shrunk by halving (L1) */

/* Forget the shrunk copies of bitmap `id` (its pixels changed). */
static void reduced_forget(const char *id) {
    char *prefix = g_strdup_printf("b:%s|", id);
    GHashTableIter it;
    gpointer k;
    g_hash_table_iter_init(&it, reduced);
    while (g_hash_table_iter_next(&it, &k, NULL)) if (g_str_has_prefix(k, prefix)) g_hash_table_iter_remove(&it);
    g_free(prefix);
}

static void bitmap_store(const char *id, int w, int h, const char *b64) {
    if (!*b64 || w <= 0 || h <= 0) return;
    gsize len;
    guchar *data = g_base64_decode(b64, &len);
    if (len == (gsize)w * h * 4) {
        cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
        cairo_surface_flush(s);
        guchar *dst = cairo_image_surface_get_data(s);
        int stride = cairo_image_surface_get_stride(s);
        for (int y = 0; y < h; y++) {
            guint32 *row = (guint32 *)(dst + y * stride);
            for (int x = 0; x < w; x++) {
                const guchar *p = data + (y * w + x) * 4;
                guint a = p[3];
                row[x] = (a << 24) | (((p[0] * a + 127) / 255) << 16) | (((p[1] * a + 127) / 255) << 8) | ((p[2] * a + 127) / 255);
            }
        }
        cairo_surface_mark_dirty(s);
        g_hash_table_replace(bitmaps, g_strdup(id), s);
        reduced_forget(id);
    }
    g_free(data);
}

/* Web fonts are kept by id: the bytes go to a temp file that fontconfig loads
   for this process, and `web:<id>` draws in the family name found in it (std.app.3). */
static GHashTable *webfonts; /* id -> family name (char*) */

static void webfont_store(const char *id, const char *b64) {
    if (!*b64) return;
    gsize len;
    guchar *data = g_base64_decode(b64, &len);
    if (len > 0) {
        char *path = g_strdup_printf("%s/ail-webfont-%d-%u.ttf", g_get_tmp_dir(), (int)getpid(), g_str_hash(id));
        if (g_file_set_contents(path, (const char *)data, (gssize)len, NULL)) {
            FcFontSet *set = FcFontSetCreate();
            FcFileScan(set, NULL, NULL, NULL, (const FcChar8 *)path, FcFalse);
            if (set->nfont > 0) {
                FcChar8 *fam = NULL;
                if (FcPatternGetString(set->fonts[0], FC_FAMILY, 0, &fam) == FcResultMatch && fam) {
                    FcConfigAppFontAddFile(NULL, (const FcChar8 *)path);
                    /* Pango caches the font list: without this it never sees the added face (kksimp/ail#1862). */
                    PangoFontMap *fm = pango_cairo_font_map_get_default();
                    if (PANGO_IS_FC_FONT_MAP(fm)) pango_fc_font_map_config_changed(PANGO_FC_FONT_MAP(fm));
                    g_hash_table_replace(webfonts, g_strdup(id), g_strdup((const char *)fam));
                }
            }
            FcFontSetDestroy(set);
        }
        g_free(path);
    }
    g_free(data);
}

static Node *decode_node(const JVal *d) {
    Node *n = calloc(1, sizeof *n);
    n->id = strdup(""); n->text = strdup(""); n->hint = strdup("");
    const char *k = jstr(d, "kind");
    if (!strcmp(k, "Label")) { n->kind = N_LABEL; free(n->text); n->text = strdup(jstr(d, "text")); }
    else if (!strcmp(k, "Button")) { n->kind = N_BUTTON; free(n->id); n->id = strdup(jstr(d, "id")); free(n->text); n->text = strdup(jstr(d, "caption")); }
    else if (!strcmp(k, "Field")) {
        n->kind = N_FIELD;
        free(n->id); n->id = strdup(jstr(d, "id"));
        free(n->text); n->text = strdup(jstr(d, "value"));
        free(n->hint); n->hint = strdup(jstr(d, "hint"));
    } else if (!strcmp(k, "Toggle")) {
        n->kind = N_TOGGLE;
        free(n->id); n->id = strdup(jstr(d, "id"));
        free(n->text); n->text = strdup(jstr(d, "caption"));
        n->on = jflag(d, "on");
    } else if (!strcmp(k, "Column") || !strcmp(k, "Row")) {
        n->kind = k[0] == 'C' ? N_COLUMN : N_ROW;
        JVal *kids = jget(d, "kids");
        if (kids && kids->kind == J_ARR) {
            n->kids = calloc(kids->n ? kids->n : 1, sizeof *n->kids);
            for (int i = 0; i < kids->n; i++) n->kids[n->nkids++] = decode_node(kids->vals[i]);
        }
    } else if (!strcmp(k, "Spacer")) { n->kind = N_SPACER; }
    else if (!strcmp(k, "Canvas")) {
        n->kind = N_CANVAS;
        free(n->id); n->id = strdup(jstr(d, "id"));
        n->w = jnum(d, "w"); n->h = jnum(d, "h");
        JVal *ops = jget(d, "ops");
        if (ops && ops->kind == J_ARR) {
            n->ops = calloc(ops->n ? ops->n : 1, sizeof *n->ops);
            for (int i = 0; i < ops->n; i++) {
                const JVal *o = ops->vals[i];
                const char *ok = jstr(o, "kind");
                Op op = { 0 };
                op.text = strdup(""); op.font = strdup(""); op.vars = strdup(""); op.feats = strdup("");
                if (!strcmp(ok, "Str")) {
                    op.kind = O_STR; op.x = jnum(o, "x"); op.y = jnum(o, "y");
                    free(op.text); op.text = strdup(jstr(o, "text"));
                    free(op.font); op.font = strdup(jstr(o, "font"));
                    op.size = jnum(o, "size"); op.color = (int)jnum(o, "fg");
                    op.bold = jflag(o, "bold"); op.italic = jflag(o, "italic"); op.underline = jflag(o, "underline");
                    op.spacing = jnum(o, "spacing");
                    op.weight = (int)jnum(o, "weight");
                    free(op.vars); op.vars = strdup(jstr(o, "variations"));
                    free(op.feats); op.feats = strdup(jstr(o, "features"));
                } else if (!strcmp(ok, "Fill")) {
                    op.kind = O_FILL; op.x = jnum(o, "x"); op.y = jnum(o, "y"); op.w = jnum(o, "w"); op.h = jnum(o, "h"); op.color = (int)jnum(o, "color");
                } else if (!strcmp(ok, "Shade")) {
                    /* std.app.19: a translucent fill; alpha is clamped to 0..1. */
                    op.kind = O_SHADE; op.x = jnum(o, "x"); op.y = jnum(o, "y"); op.w = jnum(o, "w"); op.h = jnum(o, "h"); op.color = (int)jnum(o, "color");
                    op.alpha = CLAMP(jnum(o, "alpha"), 0.0, 1.0);
                } else if (!strcmp(ok, "Stroke")) {
                    op.kind = O_STROKE; op.x = jnum(o, "x1"); op.y = jnum(o, "y1"); op.x2 = jnum(o, "x2"); op.y2 = jnum(o, "y2");
                    op.color = (int)jnum(o, "color"); op.width = jnum(o, "width");
                } else if (!strcmp(ok, "Pic")) {
                    op.kind = O_PIC; op.x = jnum(o, "x"); op.y = jnum(o, "y"); op.w = jnum(o, "w"); op.h = jnum(o, "h");
                    free(op.text); op.text = strdup(jstr(o, "src"));
                } else if (!strcmp(ok, "Bitmap")) {
                    op.kind = O_BITMAP; op.x = jnum(o, "x"); op.y = jnum(o, "y"); op.w = jnum(o, "w"); op.h = jnum(o, "h");
                    free(op.text); op.text = strdup(jstr(o, "id"));
                    bitmap_store(op.text, (int)jnum(o, "pw"), (int)jnum(o, "ph"), jstr(o, "data"));
                } else if (!strcmp(ok, "Round")) {
                    op.kind = O_ROUND; op.x = jnum(o, "x"); op.y = jnum(o, "y"); op.w = jnum(o, "w"); op.h = jnum(o, "h");
                    op.r = jnum(o, "r"); op.color = (int)jnum(o, "color"); op.alpha = jnum(o, "alpha"); op.stroke = jnum(o, "stroke");
                } else if (!strcmp(ok, "Poly") || !strcmp(ok, "Line")) {
                    op.kind = ok[0] == 'P' ? O_POLY : O_LINE;
                    op.color = (int)jnum(o, "color"); op.alpha = jnum(o, "alpha"); op.width = jnum(o, "width");
                    JVal *pa = jget(o, "points");
                    if (pa && pa->kind == J_ARR) {
                        op.pts = calloc(pa->n ? pa->n : 1, sizeof *op.pts);
                        for (int k = 0; k < pa->n; k++) op.pts[k] = pa->vals[k]->kind == J_NUM ? pa->vals[k]->num : 0;
                        op.npts = pa->n / 2;
                    }
                } else if (!strcmp(ok, "Font")) {
                    webfont_store(jstr(o, "id"), jstr(o, "data"));
                    free(op.text); free(op.font); free(op.vars); free(op.feats);
                    continue;
                } else if (!strcmp(ok, "Clip")) {
                    op.kind = O_CLIP; op.x = jnum(o, "x"); op.y = jnum(o, "y"); op.w = jnum(o, "w"); op.h = jnum(o, "h");
                    JVal *ra = jget(o, "radii");
                    if (ra && ra->kind == J_ARR && ra->n >= 4)
                        for (int k = 0; k < 4; k++) op.radii[k] = ra->vals[k]->kind == J_NUM && ra->vals[k]->num > 0 ? ra->vals[k]->num : 0;
                } else if (!strcmp(ok, "Unclip")) {
                    op.kind = O_UNCLIP;
                } else if (!strcmp(ok, "Caret")) {
                    /* std.app.44: where the text caret is; the canvas is a text field. */
                    op.kind = O_CARET; op.x = jnum(o, "x"); op.y = jnum(o, "y"); op.h = jnum(o, "h");
                } else if (!strcmp(ok, "Cursor") || !strcmp(ok, "Tip")) {
                    /* std.app.41-42: a pointer shape or a tooltip over a rectangle; drawn as nothing. */
                    op.kind = ok[0] == 'C' ? O_CURSOR : O_TIP;
                    op.x = jnum(o, "x"); op.y = jnum(o, "y"); op.w = jnum(o, "w"); op.h = jnum(o, "h");
                    free(op.text); op.text = strdup(jstr(o, ok[0] == 'C' ? "shape" : "text"));
                } else { free(op.text); free(op.font); free(op.vars); free(op.feats); continue; }
                n->ops[n->nops++] = op;
            }
        }
    } else { n->kind = N_LABEL; free(n->text); n->text = g_strdup_printf("unknown node %s", k); }
    return n;
}

/* ---- Fonts (std.app.5, std.app.13) ---- */

/* The families behind `sans`, `serif` and `mono`: a Pango family list, first match wins. `sans` is
 * the desktop's UI font unless that is DejaVu or a bitmap face (set up in main). */
static char *sans_family = NULL;
#define SANS_LIST "Inter, Noto Sans, Cantarell, Ubuntu, Liberation Sans, DejaVu Sans, sans-serif"
#define SERIF_LIST "Noto Serif, Liberation Serif, DejaVu Serif, serif"
#define MONO_LIST "JetBrains Mono, Noto Sans Mono, Liberation Mono, DejaVu Sans Mono, monospace"

static void fonts_init(void) {
    char *name = NULL;
    g_object_get(gtk_settings_get_default(), "gtk-font-name", &name, NULL);
    PangoFontDescription *d = name ? pango_font_description_from_string(name) : NULL;
    const char *f = d ? pango_font_description_get_family(d) : NULL;
    gboolean ok = f && *f && g_ascii_strncasecmp(f, "DejaVu", 6) != 0 && g_ascii_strcasecmp(f, "Sans") != 0 &&
                  g_ascii_strcasecmp(f, "fixed") != 0 && g_ascii_strcasecmp(f, "misc") != 0 && g_ascii_strcasecmp(f, "terminal") != 0 &&
                  !strchr(f, ',');
    sans_family = ok ? g_strdup_printf("%s, " SANS_LIST, f) : g_strdup(SANS_LIST);
    if (d) pango_font_description_free(d);
    g_free(name);
}

/* One set of font options for drawing and measuring, so both agree at fractional positions. */
static cairo_font_options_t *fopts = NULL;

static void ctx_setup(PangoContext *pc) {
    if (!fopts) {
        fopts = cairo_font_options_create();
        cairo_font_options_set_antialias(fopts, CAIRO_ANTIALIAS_GRAY);
        cairo_font_options_set_hint_style(fopts, CAIRO_HINT_STYLE_SLIGHT);
        cairo_font_options_set_hint_metrics(fopts, CAIRO_HINT_METRICS_OFF);
    }
    pango_cairo_context_set_font_options(pc, fopts);
#if PANGO_VERSION_CHECK(1, 44, 0)
    pango_context_set_round_glyph_positions(pc, FALSE);
#endif
}

static GHashTable *installed; /* lower-cased family name -> family name (std.app.28) */

static void load_installed(void) {
    if (installed) return;
    installed = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
    PangoFontFamily **fams = NULL;
    int n = 0;
    pango_font_map_list_families(pango_cairo_font_map_get_default(), &fams, &n);
    for (int i = 0; i < n; i++) {
        const char *name = pango_font_family_get_name(fams[i]);
        g_hash_table_insert(installed, g_utf8_strdown(name, -1), g_strdup(name));
    }
    g_free(fams);
}

/* std.app.28: resolves a CSS `font-family` list to the first installed family, else the list's
   first generic (`serif`, `mono`, `sans`), else `sans`. The result is owned by the caller. */
static char *resolve_family(const char *list) {
    load_installed();
    const char *generic = NULL;
    char **parts = g_strsplit(list, ",", -1);
    for (int i = 0; parts[i]; i++) {
        char *f = g_strstrip(parts[i]);
        size_t n = strlen(f);
        if (n >= 2 && (f[0] == '"' || f[0] == '\'') && f[n - 1] == f[0]) { f[n - 1] = 0; f = g_strstrip(f + 1); }
        if (!*f) continue;
        char *low = g_utf8_strdown(f, -1);
        if (!strcmp(low, "serif")) { if (!generic) generic = "serif"; }
        else if (!strcmp(low, "monospace") || !strcmp(low, "ui-monospace") || !strcmp(low, "mono")) { if (!generic) generic = "mono"; }
        else if (!strcmp(low, "sans-serif") || !strcmp(low, "system-ui") || !strcmp(low, "ui-sans-serif") || !strcmp(low, "sans")) { if (!generic) generic = "sans"; }
        else {
            const char *name = g_hash_table_lookup(installed, low);
            if (name) { char *r = g_strdup(name); g_free(low); g_strfreev(parts); return r; }
        }
        g_free(low);
    }
    g_strfreev(parts);
    return g_strdup(generic ? generic : "sans");
}

/* The font description of `family` (std.app.3, std.app.28); `used`, when given, gets the host face
   or installed family chosen, owned by the caller. */
/* std.app.39: `variations` is CSS `font-variation-settings` (`"wdth" 25, "ROND" 0`); Pango wants `wdth=25,ROND=0`. */
static char *pango_variations(const char *css) {
    GString *o = g_string_new("");
    const char *p = css;
    while (*p) {
        while (*p == ' ' || *p == ',' || *p == '\t') p++;
        char q = *p;
        if (q != '"' && q != '\'') { while (*p && *p != ',') p++; continue; }
        const char *tag = ++p;
        while (*p && *p != q) p++;
        if (p - tag != 4) { while (*p && *p != ',') p++; continue; }
        char *t = g_strndup(tag, 4);
        if (*p) p++;
        while (*p == ' ') p++;
        char *end = NULL;
        double v = g_ascii_strtod(p, &end);
        if (end == p) { g_free(t); while (*p && *p != ',') p++; continue; }
        p = end;
        char b[G_ASCII_DTOSTR_BUF_SIZE];
        if (o->len) g_string_append_c(o, ',');
        g_string_append_printf(o, "%s=%s", t, g_ascii_formatd(b, sizeof b, "%g", v));
        g_free(t);
    }
    return g_string_free(o, FALSE);
}

static PangoFontDescription *font_desc_used(const char *family, double size, gboolean bold, gboolean italic, int weight, const char *variations, char **used) {
    PangoFontDescription *d = pango_font_description_new();
    const char *web = !strncmp(family, "web:", 4) ? (const char *)g_hash_table_lookup(webfonts, family + 4) : NULL;
    char *chosen = NULL;
    if (web) chosen = g_strdup(family);
    else if (!strncmp(family, "web:", 4)) chosen = g_strdup("sans"); /* a web font not sent yet */
    else if (!strcmp(family, "sans") || !strcmp(family, "serif") || !strcmp(family, "mono")) chosen = g_strdup(family);
    else chosen = resolve_family(family);
    const char *pango = web ? web : !strcmp(chosen, "sans") ? sans_family : !strcmp(chosen, "serif") ? SERIF_LIST : !strcmp(chosen, "mono") ? MONO_LIST : chosen;
    pango_font_description_set_family(d, pango);
    if (used) *used = chosen; else g_free(chosen);
    pango_font_description_set_absolute_size(d, (size > 0 ? size : 13) * PANGO_SCALE);
    /* std.app.39: a numeric weight wins over `bold`; Pango takes 100-1000. */
    pango_font_description_set_weight(d, weight > 0 ? (PangoWeight)(weight > 1000 ? 1000 : weight) : bold ? PANGO_WEIGHT_BOLD : PANGO_WEIGHT_NORMAL);
    if (variations && *variations) {
        char *v = pango_variations(variations);
        if (*v) pango_font_description_set_variations(d, v);
        g_free(v);
    }
    pango_font_description_set_style(d, italic ? PANGO_STYLE_ITALIC : PANGO_STYLE_NORMAL);
    return d;
}

static PangoFontDescription *font_desc(const char *family, double size, gboolean bold, gboolean italic, int weight, const char *variations) {
    return font_desc_used(family, size, bold, italic, weight, variations, NULL);
}

/* The size of one character of `mono` at 13 points (std.app.5). */
static void cell_size(PangoContext *pc, double *w, double *h) {
    ctx_setup(pc);
    PangoFontDescription *d = font_desc("mono", 13, FALSE, FALSE, 0, NULL);
    PangoFontMetrics *m = pango_context_get_metrics(pc, d, NULL);
    *w = pango_font_metrics_get_approximate_char_width(m) / (double)PANGO_SCALE;
    *h = ceil((pango_font_metrics_get_ascent(m) + pango_font_metrics_get_descent(m)) / (double)PANGO_SCALE);
    pango_font_metrics_unref(m);
    pango_font_description_free(d);
}

/* std.app.43: a measured run's OpenType features, the same attribute a drawn `Str` gets. */
static void set_features(PangoLayout *l, const char *css) {
    if (!css || !*css) return;
    PangoAttrList *al = pango_attr_list_new();
    pango_attr_list_insert(al, pango_attr_font_features_new(css));
    pango_layout_set_attributes(l, al);
    pango_attr_list_unref(al);
}

/* std.app.13: the advance width of each requested run, sent back as one `measured` event. */
static void answer_measure(const JVal *runs) {
    GtkWidget *w = gtk_label_new("");
    PangoContext *pc = gtk_widget_get_pango_context(w);
    ctx_setup(pc);
    GString *out = g_string_new("");
    GString *fonts = g_string_new("");
    for (int i = 0; runs && runs->kind == J_ARR && i < runs->n; i++) {
        const JVal *r = runs->vals[i];
        char *used = NULL;
        PangoFontDescription *d = font_desc_used(jstr(r, "font"), jnum(r, "size"), jflag(r, "bold"), jflag(r, "italic"), (int)jnum(r, "weight"), jstr(r, "variations"), &used);
        if (i) g_string_append_c(fonts, ',');
        for (char *p = used; *p; p++) if (*p == ',') *p = ' ';
        g_string_append(fonts, used);
        g_free(used);
        PangoLayout *l = pango_layout_new(pc);
        pango_layout_set_font_description(l, d);
        pango_layout_set_text(l, jstr(r, "text"), -1);
        set_features(l, jstr(r, "features"));
        PangoRectangle ink, logical;
        pango_layout_get_extents(l, &ink, &logical);
        if (i) g_string_append_c(out, ',');
        char b[G_ASCII_DTOSTR_BUF_SIZE];
        g_string_append(out, g_ascii_formatd(b, sizeof b, "%.3f", logical.width / (double)PANGO_SCALE));
        g_object_unref(l);
        pango_font_description_free(d);
    }
    Ev e = ev_new("measured");
    ev_str(&e, "text", out->str);
    ev_str(&e, "fonts", fonts->str); /* std.app.28 */
    ev_send(&e);
    g_string_free(out, TRUE);
    g_string_free(fonts, TRUE);
    g_object_ref_sink(w);
    g_object_unref(w);
}

/* ---- Canvas drawing and input (std.app.3-4) ---- */

static void set_color(cairo_t *cr, int c) {
    cairo_set_source_rgb(cr, ((c >> 16) & 0xff) / 255.0, ((c >> 8) & 0xff) / 255.0, (c & 0xff) / 255.0);
}

static GHashTable *pics; /* path -> GdkPixbuf* (or a NULL marker for a failed load) */

static void unref_pic(gpointer p) { if (p) g_object_unref(p); }

static GdkPixbuf *load_pic(const char *src) {
    if (g_hash_table_contains(pics, src)) return g_hash_table_lookup(pics, src);
    char *path = g_str_has_prefix(src, "file://") ? g_filename_from_uri(src, NULL, NULL) : g_strdup(src);
    GdkPixbuf *pb = path ? gdk_pixbuf_new_from_file(path, NULL) : NULL;
    g_free(path);
    g_hash_table_insert(pics, g_strdup(src), pb);
    return pb;
}

/* Images drawn at under half their size shimmer when one filter step samples sparsely, so they are
 * shrunk first by halving (a 2x2 average per step) down to between 1x and 2x the target and cached
 * per target size; the final step is CAIRO_FILTER_GOOD. Returns `src` when no reduction is needed. */
static cairo_surface_t *shrink(cairo_surface_t *src, const char *key, int tw, int th) {
    int cw = cairo_image_surface_get_width(src), ch = cairo_image_surface_get_height(src);
    if (tw < 1 || th < 1 || (cw < tw * 2 && ch < th * 2)) return src;
    char *k = g_strdup_printf("%s|%dx%d", key, tw, th);
    cairo_surface_t *hit = g_hash_table_lookup(reduced, k);
    if (hit) { g_free(k); return hit; }
    cairo_surface_t *cur = cairo_surface_reference(src);
    for (;;) {
        int nw = cw / 2 >= tw ? cw / 2 : cw, nh = ch / 2 >= th ? ch / 2 : ch;
        if (nw == cw && nh == ch) break;
        cairo_surface_t *next = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, nw, nh);
        cairo_t *c = cairo_create(next);
        cairo_scale(c, (double)nw / cw, (double)nh / ch);
        cairo_set_source_surface(c, cur, 0, 0);
        cairo_pattern_set_filter(cairo_get_source(c), CAIRO_FILTER_BILINEAR);
        cairo_pattern_set_extend(cairo_get_source(c), CAIRO_EXTEND_PAD);
        cairo_paint(c);
        cairo_destroy(c);
        cairo_surface_destroy(cur);
        cur = next; cw = nw; ch = nh;
    }
    if (g_hash_table_size(reduced) > 256) g_hash_table_remove_all(reduced);
    g_hash_table_insert(reduced, k, cur);
    return cur;
}

static void placeholder(cairo_t *cr, const Op *op) {
    cairo_set_source_rgba(cr, 0.5, 0.5, 0.5, 0.25);
    cairo_rectangle(cr, op->x, op->y, op->w, op->h);
    cairo_fill(cr);
}

static const char *cid(GtkWidget *w);
static void surface_draw(cairo_t *cr, GtkWidget *wd);
static void paint_ops(const Node *n, GtkWidget *wd, cairo_t *cr);
static void gpu_stale(const char *id);
static void gpu_due(const char *id);
static GHashTable *gpus; /* id -> Gpu* (std.gfx3d) */
static int back = -1;    /* the window's background colour (std.app.57), -1 for the theme's */

static void shot_arm(void);

/* std.app.37: the clip rectangle with a circular radius per corner (tl, tr, br, bl). Radii that would
   overlap on a side are scaled down together, as CSS does. */
static void clip_path(cairo_t *cr, const Op *op) {
    double r[4] = { op->radii[0], op->radii[1], op->radii[2], op->radii[3] };
    double w = op->w, h = op->h, f = 1;
    if (r[0] + r[1] > w && r[0] + r[1] > 0) f = fmin(f, w / (r[0] + r[1]));
    if (r[3] + r[2] > w && r[3] + r[2] > 0) f = fmin(f, w / (r[3] + r[2]));
    if (r[0] + r[3] > h && r[0] + r[3] > 0) f = fmin(f, h / (r[0] + r[3]));
    if (r[1] + r[2] > h && r[1] + r[2] > 0) f = fmin(f, h / (r[1] + r[2]));
    for (int i = 0; i < 4; i++) r[i] *= f;
    double x = op->x, y = op->y;
    cairo_new_path(cr);
    if (r[0] + r[1] + r[2] + r[3] <= 0) { cairo_rectangle(cr, x, y, w, h); return; }
    cairo_move_to(cr, x + r[0], y);
    cairo_line_to(cr, x + w - r[1], y);
    if (r[1] > 0) cairo_arc(cr, x + w - r[1], y + r[1], r[1], -G_PI / 2, 0);
    cairo_line_to(cr, x + w, y + h - r[2]);
    if (r[2] > 0) cairo_arc(cr, x + w - r[2], y + h - r[2], r[2], 0, G_PI / 2);
    cairo_line_to(cr, x + r[3], y + h);
    if (r[3] > 0) cairo_arc(cr, x + r[3], y + h - r[3], r[3], G_PI / 2, G_PI);
    cairo_line_to(cr, x, y + r[0]);
    if (r[0] > 0) cairo_arc(cr, x + r[0], y + r[0], r[0], G_PI, 3 * G_PI / 2);
    cairo_close_path(cr);
}

static void edge_round_clip(GtkWidget *w, cairo_t *cr);
static gboolean canvas_draw(GtkWidget *wd, cairo_t *cr, gpointer data) {
    Node *n = data;
    shot_arm();
    edge_round_clip(wd, cr);
    /* The canvas's own first fill is its background (so a dark app has no light flash); else the theme's. */
    gboolean painted = FALSE;
    for (int i = 0; i < n->nops && !painted; i++) {
        if (n->ops[i].kind != O_FILL) continue;
        set_color(cr, n->ops[i].color);
        cairo_paint(cr);
        painted = TRUE;
    }
    if (!painted) gtk_render_background(gtk_widget_get_style_context(wd), cr, 0, 0, gtk_widget_get_allocated_width(wd), gtk_widget_get_allocated_height(wd));
    PangoContext *pc = gtk_widget_get_pango_context(wd);
    ctx_setup(pc);
    /* std.gfx.8: the shared frame lies under the canvas's ops. */
    surface_draw(cr, wd);
    paint_ops(n, wd, cr);
    return FALSE;
}

/* The canvas's ops, in order. */
static void paint_ops(const Node *n, GtkWidget *wd, cairo_t *cr) {
    PangoContext *pc = gtk_widget_get_pango_context(wd);
    ctx_setup(pc);
    int sf = gtk_widget_get_scale_factor(wd);
    int depth = 0;
    if (debug) {
        double cx1, cy1, cx2, cy2;
        cairo_clip_extents(cr, &cx1, &cy1, &cx2, &cy2);
        fprintf(dbg, "draw canvas %s alloc %dx%d ops %d clip %.0f,%.0f-%.0f,%.0f\n", cid(wd),
                gtk_widget_get_allocated_width(wd), gtk_widget_get_allocated_height(wd), n->nops, cx1, cy1, cx2, cy2);
    }
    for (int i = 0; i < n->nops; i++) {
        const Op *op = &n->ops[i];
        switch (op->kind) {
        case O_FILL:
            set_color(cr, op->color);
            cairo_rectangle(cr, op->x, op->y, op->w, op->h);
            cairo_fill(cr);
            break;
        case O_SHADE:
            cairo_set_source_rgba(cr, ((op->color >> 16) & 0xff) / 255.0, ((op->color >> 8) & 0xff) / 255.0, (op->color & 0xff) / 255.0, op->alpha);
            cairo_rectangle(cr, op->x, op->y, op->w, op->h);
            cairo_fill(cr);
            break;
        case O_STR: {
            PangoFontDescription *d = font_desc(op->font, op->size, op->bold, op->italic, op->weight, op->vars);
            PangoLayout *l = pango_layout_new(pc);
            pango_layout_set_font_description(l, d);
            pango_layout_set_text(l, op->text, -1);
            if (op->underline || op->spacing != 0 || *op->feats) {
                PangoAttrList *al = pango_attr_list_new();
                /* std.app.43: OpenType features in CSS form, which HarfBuzz reads as it is. */
                if (*op->feats) pango_attr_list_insert(al, pango_attr_font_features_new(op->feats));
                if (op->underline) pango_attr_list_insert(al, pango_attr_underline_new(PANGO_UNDERLINE_SINGLE));
                /* std.app.36: letter-spacing is added after each grapheme by Pango's layout, so shaping holds. */
                if (op->spacing != 0) pango_attr_list_insert(al, pango_attr_letter_spacing_new((int)lround(op->spacing * PANGO_SCALE)));
                pango_layout_set_attributes(l, al);
                pango_attr_list_unref(al);
            }
            set_color(cr, op->color);
            cairo_move_to(cr, op->x, op->y);
            pango_cairo_show_layout(cr, l);
            g_object_unref(l);
            pango_font_description_free(d);
            break;
        }
        case O_STROKE:
            cairo_move_to(cr, op->x, op->y);
            cairo_line_to(cr, op->x2, op->y2);
            cairo_set_line_width(cr, op->width > 0 ? op->width : 1);
            set_color(cr, op->color);
            cairo_stroke(cr);
            break;
        case O_ROUND: {
            /* std.app.32: radius at most half the shorter side; a stroke is centred on the edge. */
            double rr = op->r < 0 ? 0 : op->r, lim = (op->w < op->h ? op->w : op->h) / 2;
            if (rr > lim) rr = lim;
            double a = op->alpha < 0 ? 0 : op->alpha > 1 ? 1 : op->alpha;
            if (rr <= 0) cairo_rectangle(cr, op->x, op->y, op->w, op->h);
            else {
                cairo_new_sub_path(cr);
                cairo_arc(cr, op->x + op->w - rr, op->y + rr, rr, -G_PI / 2, 0);
                cairo_arc(cr, op->x + op->w - rr, op->y + op->h - rr, rr, 0, G_PI / 2);
                cairo_arc(cr, op->x + rr, op->y + op->h - rr, rr, G_PI / 2, G_PI);
                cairo_arc(cr, op->x + rr, op->y + rr, rr, G_PI, 3 * G_PI / 2);
                cairo_close_path(cr);
            }
            cairo_set_source_rgba(cr, ((op->color >> 16) & 0xff) / 255.0, ((op->color >> 8) & 0xff) / 255.0, (op->color & 0xff) / 255.0, a);
            if (op->stroke > 0) { cairo_set_line_width(cr, op->stroke); cairo_stroke(cr); }
            else cairo_fill(cr);
            break;
        }
        case O_POLY:
            if (op->npts >= 3) {
                double a = op->alpha < 0 ? 0 : op->alpha > 1 ? 1 : op->alpha;
                cairo_new_path(cr);
                cairo_move_to(cr, op->pts[0], op->pts[1]);
                for (int k = 1; k < op->npts; k++) cairo_line_to(cr, op->pts[k * 2], op->pts[k * 2 + 1]);
                cairo_close_path(cr);
                cairo_set_fill_rule(cr, CAIRO_FILL_RULE_WINDING);
                cairo_set_source_rgba(cr, ((op->color >> 16) & 0xff) / 255.0, ((op->color >> 8) & 0xff) / 255.0, (op->color & 0xff) / 255.0, a);
                cairo_fill(cr);
            }
            break;
        case O_LINE:
            if (op->npts >= 2) {
                cairo_new_path(cr);
                cairo_move_to(cr, op->pts[0], op->pts[1]);
                for (int k = 1; k < op->npts; k++) cairo_line_to(cr, op->pts[k * 2], op->pts[k * 2 + 1]);
                cairo_set_line_width(cr, op->width > 0 ? op->width : 1);
                cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
                cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
                set_color(cr, op->color);
                cairo_stroke(cr);
                cairo_set_line_cap(cr, CAIRO_LINE_CAP_BUTT);
                cairo_set_line_join(cr, CAIRO_LINE_JOIN_MITER);
            }
            break;
        case O_PIC: {
            GdkPixbuf *pb = load_pic(op->text);
            if (!pb || gdk_pixbuf_get_width(pb) <= 0 || gdk_pixbuf_get_height(pb) <= 0) { placeholder(cr, op); break; }
            int tw = (int)(op->w * sf + 0.5), th = (int)(op->h * sf + 0.5);
            cairo_surface_t *img;
            if (gdk_pixbuf_get_width(pb) >= tw * 2 || gdk_pixbuf_get_height(pb) >= th * 2) {
                char *key = g_strdup_printf("p:%s", op->text);
                cairo_surface_t *full = gdk_cairo_surface_create_from_pixbuf(pb, 1, NULL);
                img = shrink(full, key, tw, th);
                if (img != full) cairo_surface_reference(img);
                cairo_surface_destroy(full);
                g_free(key);
            } else {
                img = gdk_cairo_surface_create_from_pixbuf(pb, 1, NULL);
            }
            cairo_save(cr);
            cairo_translate(cr, op->x, op->y);
            cairo_scale(cr, op->w / cairo_image_surface_get_width(img), op->h / cairo_image_surface_get_height(img));
            cairo_set_source_surface(cr, img, 0, 0);
            cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_GOOD);
            cairo_paint(cr);
            cairo_restore(cr);
            cairo_surface_destroy(img);
            break;
        }
        case O_BITMAP: {
            cairo_surface_t *s = g_hash_table_lookup(bitmaps, op->text);
            if (!s) { placeholder(cr, op); break; }
            char *key = g_strdup_printf("b:%s", op->text);
            s = shrink(s, key, (int)(op->w * sf + 0.5), (int)(op->h * sf + 0.5));
            g_free(key);
            cairo_save(cr);
            cairo_translate(cr, op->x, op->y);
            cairo_scale(cr, op->w / cairo_image_surface_get_width(s), op->h / cairo_image_surface_get_height(s));
            cairo_set_source_surface(cr, s, 0, 0);
            cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_GOOD);
            cairo_paint(cr);
            cairo_restore(cr);
            break;
        }
        case O_CLIP:
            if (debug) fprintf(dbg, "  op %d clip %.0f,%.0f %.0fx%.0f\n", i, op->x, op->y, op->w, op->h);
            cairo_save(cr);
            depth++;
            clip_path(cr, op);
            cairo_clip(cr);
            break;
        case O_UNCLIP:
            if (depth > 0) { cairo_restore(cr); depth--; }
            break;
        case O_CURSOR:
        case O_TIP:
        case O_CARET:
            break;
        }
    }
    while (depth-- > 0) cairo_restore(cr);
}

static void mods(Ev *e, guint state) {
    ev_bool(e, "ctrl", state & GDK_CONTROL_MASK);
    ev_bool(e, "alt", state & GDK_MOD1_MASK);
    ev_bool(e, "shift", state & GDK_SHIFT_MASK);
    ev_bool(e, "meta", state & (GDK_SUPER_MASK | GDK_META_MASK));
}

static const char *cid(GtkWidget *w) { return g_object_get_data(G_OBJECT(w), "ail-id"); }

/* std.app.41-42 (ADR 1629): the last op of kind `k` (O_CURSOR or O_TIP) of the canvas `w` shows whose
   rectangle holds (x, y), or NULL. */
static const Op *region_at(GtkWidget *w, OpKind k, double x, double y) {
    const Node *n = g_object_get_data(G_OBJECT(w), "ail-node");
    const Op *hit = NULL;
    if (!n) return NULL;
    for (int i = 0; i < n->nops; i++) {
        const Op *o = &n->ops[i];
        if (o->kind == k && x >= o->x && x < o->x + o->w && y >= o->y && y < o->y + o->h) hit = o;
    }
    return hit;
}

/* std.app.41: the pointer over (x, y) of canvas `w` takes the shape of the Cursor op there, by its CSS
   name (GDK's named cursors use the same names); the arrow outside every one. */
static void cursor_at(GtkWidget *w, double x, double y) {
    GdkWindow *win = gtk_widget_get_window(w);
    if (!win) return;
    const Op *o = region_at(w, O_CURSOR, x, y);
    const char *want = o && *o->text ? o->text : "default";
    const char *have = g_object_get_data(G_OBJECT(w), "ail-cursor");
    if (have && !strcmp(have, want)) return;
    g_object_set_data_full(G_OBJECT(w), "ail-cursor", g_strdup(want), g_free);
    GdkCursor *c = strcmp(want, "default") ? gdk_cursor_new_from_name(gdk_window_get_display(win), want) : NULL;
    gdk_window_set_cursor(win, c);
    if (c) g_object_unref(c);
}

/* After a new view: the shape under a pointer that has not moved. */
static void cursor_recheck(GtkWidget *w) {
    GdkWindow *win = gtk_widget_get_window(w);
    if (!win) return;
    GdkSeat *seat = gdk_display_get_default_seat(gdk_window_get_display(win));
    GdkDevice *dev = seat ? gdk_seat_get_pointer(seat) : NULL;
    if (!dev) return;
    int x = -1, y = -1;
    gdk_window_get_device_position(win, dev, &x, &y, NULL);
    if (x >= 0 && y >= 0 && x < gtk_widget_get_allocated_width(w) && y < gtk_widget_get_allocated_height(w)) cursor_at(w, x, y);
}

/* std.app.44 (ADR 1631): the canvas's Caret op, or NULL when it is not a text field. */
static const Op *caret_of(GtkWidget *w) {
    const Node *n = g_object_get_data(G_OBJECT(w), "ail-node");
    const Op *hit = NULL;
    for (int i = 0; n && i < n->nops; i++) if (n->ops[i].kind == O_CARET) hit = &n->ops[i];
    return hit;
}

/* Puts the input method's windows by the caret. */
static void im_place(GtkWidget *w) {
    GtkIMContext *im = g_object_get_data(G_OBJECT(w), "ail-im");
    const Op *c = caret_of(w);
    if (!im || !c) return;
    GdkRectangle r = { (int)floor(c->x), (int)floor(c->y), 1, (int)ceil(c->h > 0 ? c->h : 1) };
    gtk_im_context_set_cursor_location(im, &r);
}

/* Committed text (a composed word, an emoji, a dead-key accent): one `key` event per grapheme (std.ui.7). */
static void im_commit(GtkIMContext *im, const char *s, gpointer d) {
    (void)im;
    GtkWidget *w = d;
    int n = g_utf8_strlen(s, -1);
    if (n <= 0) return;
    PangoLogAttr *a = g_new0(PangoLogAttr, n + 1);
    pango_get_log_attrs(s, -1, -1, pango_language_get_default(), a, n + 1);
    const char *p = s, *start = s;
    for (int i = 1; i <= n; i++) {
        p = g_utf8_next_char(p);
        if (i < n && !a[i].is_cursor_position) continue;
        char *g = g_strndup(start, p - start);
        Ev ev = ev_new("key");
        ev_str(&ev, "id", cid(w));
        ev_str(&ev, "text", g);
        ev_send(&ev);
        g_free(g);
        start = p;
    }
    g_free(a);
}

/* `compose`: the text being composed and the caret in it, in characters; empty when it ends. */
static void im_preedit(GtkIMContext *im, gpointer d) {
    GtkWidget *w = d;
    gchar *s = NULL;
    gint at = 0;
    gtk_im_context_get_preedit_string(im, &s, NULL, &at);
    const char *was = g_object_get_data(G_OBJECT(w), "ail-preedit");
    if (!(was ? !strcmp(was, s) : !*s)) {
        Ev ev = ev_new("compose");
        ev_str(&ev, "id", cid(w));
        ev_str(&ev, "text", s);
        ev_num(&ev, "x", at);
        ev_send(&ev);
        g_object_set_data_full(G_OBJECT(w), "ail-preedit", g_strdup(s), g_free);
    }
    g_free(s);
}

static void im_realize(GtkWidget *w, gpointer d) {
    (void)d;
    GtkIMContext *im = g_object_get_data(G_OBJECT(w), "ail-im");
    if (im) gtk_im_context_set_client_window(im, gtk_widget_get_window(w));
    im_place(w);
}

static gboolean im_focus(GtkWidget *w, GdkEventFocus *e, gpointer d) {
    (void)d;
    GtkIMContext *im = g_object_get_data(G_OBJECT(w), "ail-im");
    if (im) { if (e->in) gtk_im_context_focus_in(im); else gtk_im_context_focus_out(im); }
    return FALSE;
}

/* A key for a text field goes to the input method first, shortcuts too (it passes on what it does not
   use, and Control-Shift-U starts a code point); TRUE when it took it. */
static gboolean im_filter(GtkWidget *w, GdkEventKey *e) {
    GtkIMContext *im = g_object_get_data(G_OBJECT(w), "ail-im");
    return im && caret_of(w) && gtk_im_context_filter_keypress(im, e);
}

/* std.app.42: GTK asks for the tooltip at (x, y); the Tip op there answers, its rectangle bounding it. */
static gboolean canvas_tip(GtkWidget *w, gint x, gint y, gboolean keyboard, GtkTooltip *t, gpointer d) {
    (void)d;
    if (keyboard) return FALSE;
    const Op *o = region_at(w, O_TIP, x, y);
    if (!o || !*o->text) return FALSE;
    gtk_tooltip_set_text(t, o->text);
    GdkRectangle r = { (int)floor(o->x), (int)floor(o->y), (int)ceil(o->w), (int)ceil(o->h) };
    gtk_tooltip_set_tip_area(t, &r);
    return TRUE;
}

/* A pointer event of `kind` for the button event `e` on canvas `w`. */
static void pointer_ev(const char *kind, GtkWidget *w, GdkEventButton *e) {
    Ev ev = ev_new(kind);
    mods(&ev, e->state);
    ev_str(&ev, "id", cid(w));
    ev_num(&ev, "x", e->x);
    ev_num(&ev, "y", e->y);
    ev_str(&ev, "text", e->button == 1 ? "left" : e->button == 3 ? "right" : "other");
    ev_num(&ev, "clicks", e->type == GDK_3BUTTON_PRESS ? 3 : e->type == GDK_2BUTTON_PRESS ? 2 : 1);
    ev_send(&ev);
}

/* std.app.27 (ADR 0983): `down` before `click`; GTK's implicit grab keeps the
   motion and the release on this canvas until the button is released. */
/* The last press, for the `drag` line (std.app.25): GTK moves a window from a press. */
static struct { guint button, time; gdouble x_root, y_root; gboolean valid; } last_press;

static void hold_press(GtkWidget *w);

static gboolean canvas_press(GtkWidget *w, GdkEventButton *e, gpointer d) {
    (void)d;
    if (e->type != GDK_BUTTON_PRESS) return TRUE;
    last_press.button = e->button; last_press.time = e->time;
    last_press.x_root = e->x_root; last_press.y_root = e->y_root; last_press.valid = TRUE;
    gtk_widget_grab_focus(w);
    hold_press(w); /* std.app.58 */
    pointer_ev("down", w, e);
    pointer_ev("click", w, e);
    return TRUE;
}

static void mv_send(void);
static gboolean canvas_release(GtkWidget *w, GdkEventButton *e, gpointer d) {
    (void)d;
    mv_send(); /* a waiting move goes before the up */
    pointer_ev("up", w, e);
    return TRUE;
}

/* `move` (std.app.16, std.app.27): while a button is held, or while the app asked for hover, at most
 * once per 16 ms; a move that comes sooner waits for a timer so the last position is always sent. */
static gboolean hover_on = FALSE;
static char *mv_id = NULL;
static double mv_x, mv_y;
static double mv_dx = 0, mv_dy = 0; /* std.app.58: a held pointer's movement, not yet sent */
static guint mv_timer = 0;
static gint64 mv_last = 0; /* microseconds, monotonic */

static void mv_send(void) {
    if (mv_timer) { g_source_remove(mv_timer); mv_timer = 0; }
    if (!mv_id) return;
    Ev ev = ev_new("move");
    ev_str(&ev, "id", mv_id);
    ev_num(&ev, "x", mv_x);
    ev_num(&ev, "y", mv_y);
    if (mv_dx != 0 || mv_dy != 0) {
        ev_num(&ev, "dx", mv_dx);
        ev_num(&ev, "dy", mv_dy);
        mv_dx = mv_dy = 0;
    }
    ev_send(&ev);
    mv_last = g_get_monotonic_time();
    g_free(mv_id);
    mv_id = NULL;
}

static gboolean mv_fire(gpointer d) { (void)d; mv_timer = 0; mv_send(); return G_SOURCE_REMOVE; }

/* std.app.58: the held pointer is hidden and grabbed, and goes back to the canvas's middle after each
 * movement, which is what `move` reports as `dx` and `dy`. Only X11 can put the pointer somewhere. */
static gboolean hold_want = FALSE;
static GtkWidget *hold_w = NULL; /* the canvas that holds it, or NULL */
static gboolean hold_due = FALSE; /* newly asked for and not yet taken */
static int hold_cx, hold_cy;     /* its middle, in root coordinates */
static double hold_x, hold_y;    /* where the pointer was when taken, in the canvas */

static void hold_warp(GdkDevice *dev) {
    gdk_device_warp(dev, gtk_widget_get_screen(hold_w), hold_cx, hold_cy);
}

static GtkWidget *first_canvas(GtkWidget *w) {
    if (GTK_IS_DRAWING_AREA(w) && g_object_get_data(G_OBJECT(w), "ail-node")) return w;
    if (!GTK_IS_CONTAINER(w)) return NULL;
    GtkWidget *found = NULL;
    GList *kids = gtk_container_get_children(GTK_CONTAINER(w));
    for (GList *k = kids; k && !found; k = k->next) found = first_canvas(k->data);
    g_list_free(kids);
    return found;
}

static void hold_end(void) {
    if (!hold_w) return;
    GdkSeat *seat = gdk_display_get_default_seat(gdk_display_get_default());
    gdk_seat_ungrab(seat);
    GdkWindow *win = gtk_widget_get_window(hold_w);
    if (win) gdk_window_set_cursor(win, NULL);
    g_object_remove_weak_pointer(G_OBJECT(hold_w), (gpointer *)&hold_w);
    hold_w = NULL;
}

static void hold_begin(GtkWidget *w) {
    GdkDisplay *display = gdk_display_get_default();
    GdkWindow *win = w ? gtk_widget_get_window(w) : NULL;
    if (hold_w || !hold_want || !win || !gtk_window_is_active(GTK_WINDOW(window))) return;
    if (g_strcmp0(G_OBJECT_TYPE_NAME(display), "GdkX11Display")) return;
    GdkSeat *seat = gdk_display_get_default_seat(display);
    GdkDevice *dev = gdk_seat_get_pointer(seat);
    int ox, oy, px, py;
    gdk_window_get_origin(win, &ox, &oy);
    gdk_window_get_device_position(win, dev, &px, &py, NULL);
    GdkCursor *blank = gdk_cursor_new_for_display(display, GDK_BLANK_CURSOR);
    GdkGrabStatus got = gdk_seat_grab(seat, win, GDK_SEAT_CAPABILITY_ALL_POINTING, TRUE, blank, NULL, NULL, NULL);
    if (got == GDK_GRAB_SUCCESS) {
        gdk_window_set_cursor(win, blank);
        hold_w = w;
        g_object_add_weak_pointer(G_OBJECT(w), (gpointer *)&hold_w);
        hold_due = FALSE;
        /* `x` and `y` stay where the pointer was, or at the middle when it was elsewhere. */
        gboolean inside = px >= 0 && py >= 0 && px < gtk_widget_get_allocated_width(w) && py < gtk_widget_get_allocated_height(w);
        hold_x = inside ? px : gtk_widget_get_allocated_width(w) / 2;
        hold_y = inside ? py : gtk_widget_get_allocated_height(w) / 2;
        hold_cx = ox + gtk_widget_get_allocated_width(w) / 2;
        hold_cy = oy + gtk_widget_get_allocated_height(w) / 2;
        hold_warp(dev);
    }
    g_object_unref(blank);
}

/* A press takes the pointer again. */
static void hold_press(GtkWidget *w) { hold_begin(w); }

static gboolean hold_late(gpointer d) {
    (void)d;
    if (hold_due) hold_begin(first_canvas(window));
    return G_SOURCE_REMOVE;
}

/* After a view: lets go when the app stopped asking, and takes when it has just started (at a
 * window's opening, once the window has the keyboard). */
static void hold_asked(gboolean on) {
    if (on && !hold_want) hold_due = TRUE;
    hold_want = on;
    if (!on) { hold_due = FALSE; hold_end(); }
    else if (hold_due) g_idle_add_full(G_PRIORITY_LOW, hold_late, NULL, NULL); /* once the canvas has its size */
}

/* Losing the keyboard lets go; only a press takes it again. */
static void hold_active(GObject *o, GParamSpec *p, gpointer d) {
    (void)o; (void)p; (void)d;
    if (!gtk_window_is_active(GTK_WINDOW(window))) hold_end();
    else if (hold_due) hold_begin(first_canvas(window));
}

static gboolean canvas_drag(GtkWidget *w, GdkEventMotion *e, gpointer d) {
    (void)d;
    if (hold_w) {
        double dx = e->x_root - hold_cx, dy = e->y_root - hold_cy;
        if (dx == 0 && dy == 0) return TRUE; /* the movement that put it back */
        hold_warp(e->device);
        if (g_strcmp0(mv_id, cid(hold_w))) { g_free(mv_id); mv_id = g_strdup(cid(hold_w)); mv_dx = mv_dy = 0; }
        mv_x = hold_x; mv_y = hold_y;
        mv_dx += dx; mv_dy += dy;
        gint64 waited = (g_get_monotonic_time() - mv_last) / 1000;
        if (waited >= 16) mv_send();
        else if (!mv_timer) mv_timer = g_timeout_add((guint)(16 - waited), mv_fire, NULL);
        return TRUE;
    }
    cursor_at(w, e->x, e->y);
    gboolean held = (e->state & (GDK_BUTTON1_MASK | GDK_BUTTON2_MASK | GDK_BUTTON3_MASK)) != 0;
    if (!held && !hover_on) return FALSE;
    g_free(mv_id);
    mv_id = g_strdup(cid(w));
    mv_x = e->x; mv_y = e->y;
    gint64 age = (g_get_monotonic_time() - mv_last) / 1000;
    if (age >= 16) mv_send();
    else if (!mv_timer) mv_timer = g_timeout_add((guint)(16 - age), mv_fire, NULL);
    return TRUE;
}

static gboolean canvas_leave(GtkWidget *w, GdkEventCrossing *e, gpointer d) {
    (void)d;
    if (!hover_on || e->detail == GDK_NOTIFY_INFERIOR) return FALSE;
    mv_send();
    send_id("leave", cid(w));
    return FALSE;
}

static gboolean canvas_scroll(GtkWidget *w, GdkEventScroll *e, gpointer d) {
    (void)d;
    /* Points, positive dy when the content should move up (scrolling down). */
    double dx = 0, dy = 0;
    switch (e->direction) {
    case GDK_SCROLL_SMOOTH: dx = e->delta_x * 16; dy = e->delta_y * 16; break;
    case GDK_SCROLL_UP: dy = -16; break;
    case GDK_SCROLL_DOWN: dy = 16; break;
    case GDK_SCROLL_LEFT: dx = -16; break;
    case GDK_SCROLL_RIGHT: dx = 16; break;
    }
    if (dx == 0 && dy == 0) return TRUE;
    Ev ev = ev_new("scroll");
    mods(&ev, e->state);
    ev_str(&ev, "id", cid(w));
    ev_num(&ev, "x", e->x);
    ev_num(&ev, "y", e->y);
    ev_num(&ev, "dx", dx);
    ev_num(&ev, "dy", dy);
    ev_send(&ev);
    return TRUE;
}

/* The key as std.ui names it (std.ui.7): a name for special keys, else the typed
 * character, unshifted while Control or Meta is held. */
static const char *key_name(guint kv) {
    switch (kv) {
    case GDK_KEY_Return: case GDK_KEY_KP_Enter: case GDK_KEY_ISO_Enter: return "enter";
    case GDK_KEY_Tab: case GDK_KEY_ISO_Left_Tab: return "tab";
    case GDK_KEY_BackSpace: return "backspace";
    case GDK_KEY_Delete: case GDK_KEY_KP_Delete: return "delete";
    case GDK_KEY_Insert: case GDK_KEY_KP_Insert: case GDK_KEY_Help: return "insert";
    case GDK_KEY_Escape: return "escape";
    case GDK_KEY_Up: case GDK_KEY_KP_Up: return "up";
    case GDK_KEY_Down: case GDK_KEY_KP_Down: return "down";
    case GDK_KEY_Left: case GDK_KEY_KP_Left: return "left";
    case GDK_KEY_Right: case GDK_KEY_KP_Right: return "right";
    case GDK_KEY_Home: case GDK_KEY_KP_Home: return "home";
    case GDK_KEY_End: case GDK_KEY_KP_End: return "end";
    case GDK_KEY_Page_Up: case GDK_KEY_KP_Page_Up: return "pageup";
    case GDK_KEY_Page_Down: case GDK_KEY_KP_Page_Down: return "pagedown";
    case GDK_KEY_F1: return "f1"; case GDK_KEY_F2: return "f2"; case GDK_KEY_F3: return "f3";
    case GDK_KEY_F4: return "f4"; case GDK_KEY_F5: return "f5"; case GDK_KEY_F6: return "f6";
    case GDK_KEY_F7: return "f7"; case GDK_KEY_F8: return "f8"; case GDK_KEY_F9: return "f9";
    case GDK_KEY_F10: return "f10"; case GDK_KEY_F11: return "f11"; case GDK_KEY_F12: return "f12";
    }
    return NULL;
}

/* Hardware key codes now held, so a press of one already down is an auto-repeat (std.app.20). */
static GHashTable *keys_down;

static gboolean canvas_key_release(GtkWidget *w, GdkEventKey *e, gpointer d) {
    (void)d;
    g_hash_table_remove(keys_down, GUINT_TO_POINTER((guint)e->hardware_keycode));
    im_filter(w, e); /* input methods see releases too; `keyup` is sent either way */
    const char *name = key_name(e->keyval);
    char buf[8] = { 0 };
    if (!name) {
        guint kv = e->keyval;
        if (e->state & (GDK_CONTROL_MASK | GDK_SUPER_MASK | GDK_META_MASK)) kv = gdk_keyval_to_lower(kv);
        gunichar u = gdk_keyval_to_unicode(kv);
        if (!u) return FALSE;
        buf[g_unichar_to_utf8(u, buf)] = 0;
        name = buf;
    }
    Ev ev = ev_new("keyup");
    mods(&ev, e->state);
    ev_str(&ev, "id", cid(w));
    ev_str(&ev, "text", name);
    ev_int(&ev, "code", e->hardware_keycode);
    ev_send(&ev);
    return TRUE;
}

static gboolean canvas_key(GtkWidget *w, GdkEventKey *e, gpointer d) {
    (void)d;
    gboolean again = !g_hash_table_add(keys_down, GUINT_TO_POINTER((guint)e->hardware_keycode));
    /* std.app.23 (ADR 0978): Control-V brings the clipboard's text as `paste`. */
    if ((e->state & GDK_CONTROL_MASK) && gdk_keyval_to_lower(e->keyval) == GDK_KEY_v) {
        gchar *s = gtk_clipboard_wait_for_text(gtk_clipboard_get(GDK_SELECTION_CLIPBOARD));
        if (s) {
            Ev ev = ev_new("paste");
            ev_str(&ev, "id", cid(w));
            ev_str(&ev, "text", s);
            ev_send(&ev);
            g_free(s);
            return TRUE;
        }
    }
    /* std.app.44: a text field's keys go through the input method, which commits text as `key` events. */
    if (im_filter(w, e)) return TRUE;
    const char *name = key_name(e->keyval);
    char buf[8] = { 0 };
    if (!name) {
        guint kv = e->keyval;
        if (e->state & (GDK_CONTROL_MASK | GDK_SUPER_MASK | GDK_META_MASK)) kv = gdk_keyval_to_lower(kv);
        gunichar u = gdk_keyval_to_unicode(kv);
        if (!u) return FALSE; /* a bare modifier or an unnamed key */
        buf[g_unichar_to_utf8(u, buf)] = 0;
        name = buf;
    }
    Ev ev = ev_new("key");
    mods(&ev, e->state);
    ev_str(&ev, "id", cid(w));
    ev_str(&ev, "text", name);
    ev_bool(&ev, "repeat", again);
    ev_int(&ev, "code", e->hardware_keycode);
    ev_send(&ev);
    return TRUE;
}

/* Last size reported per canvas id, so a rebuilt canvas does not repeat it. */
static GHashTable *reported; /* id -> double[2] */

/* std.app.34: the natural line height of `sans` at 13 points, whole points, as drawn: a layout's
   logical height is the line box a `Str` is placed in, so the glyph box is centred in it. */
static double sans_line_height(PangoContext *pc) {
    ctx_setup(pc);
    PangoFontDescription *d = font_desc("sans", 13, FALSE, FALSE, 0, NULL);
    PangoLayout *l = pango_layout_new(pc);
    pango_layout_set_font_description(l, d);
    pango_layout_set_text(l, "Mg", -1);
    PangoRectangle r;
    pango_layout_get_extents(l, NULL, &r);
    g_object_unref(l);
    pango_font_description_free(d);
    return ceil(r.height / (double)PANGO_SCALE);
}

static void canvas_alloc(GtkWidget *w, GdkRectangle *a, gpointer d);

static void gpu_set_aside(void);
static void gpu_put_back(void);

static void canvas_alloc(GtkWidget *w, GdkRectangle *a, gpointer d) {
    (void)d;
    const char *id = cid(w);
    double *r = g_hash_table_lookup(reported, id);
    if (!r) {
        r = g_new0(double, 2);
        g_hash_table_insert(reported, g_strdup(id), r);
    }
    if (r[0] == a->width && r[1] == a->height) return;
    r[0] = a->width; r[1] = a->height;
    double cw, ch;
    cell_size(gtk_widget_get_pango_context(w), &cw, &ch);
    Ev ev = ev_new("resize");
    ev_str(&ev, "id", id);
    ev_num(&ev, "dx", a->width);
    ev_num(&ev, "dy", a->height);
    ev_num(&ev, "cell_w", cw);
    ev_num(&ev, "cell_h", ch);
    ev_screen(&ev);
    ev_insets(&ev);
    ev_menu_bar(&ev);
    ev_num(&ev, "sans_line", sans_line_height(gtk_widget_get_pango_context(w)));
    ev_send(&ev);
}

/* ---- Widgets for the tree ---- */

static GHashTable *field_text; /* what each field shows: the user's typing, until the program sends a new value */
static GHashTable *last_sent;
static gboolean suppress = FALSE;
static GtkWidget *window, *content = NULL;
static void edge_round_clip(GtkWidget *w, cairo_t *cr);
static Node *current = NULL;
static GHashTable *by_id; /* id -> GtkWidget* for the focus */

/* std.app.31: the window went to a monitor with another scale, so every canvas reports again. */
static void scale_changed(GObject *o, GParamSpec *p, gpointer d) {
    (void)o; (void)p; (void)d;
    g_hash_table_remove_all(reported);
    GHashTableIter it;
    gpointer v;
    g_hash_table_iter_init(&it, by_id);
    while (g_hash_table_iter_next(&it, NULL, &v)) {
        if (!GTK_IS_DRAWING_AREA(v)) continue;
        GtkAllocation a;
        gtk_widget_get_allocation(v, &a);
        canvas_alloc(v, &a, NULL);
    }
}


/* The texts of the edits sent for a field since the program last answered with a value it chose
 * itself (as in the Windows host). A view that echoes an edit sent before the newest one is out of
 * date, since typing has gone on: it must not overwrite the box. One that echoes the newest edit is
 * in step. Any other value is the program's own choice and wins. */
static GHashTable *edits; /* id -> GPtrArray of char* */

static void edit_note(const char *id, const char *text) {
    GPtrArray *a = g_hash_table_lookup(edits, id);
    if (!a) {
        a = g_ptr_array_new_with_free_func(g_free);
        g_hash_table_insert(edits, g_strdup(id), a);
    }
    g_ptr_array_add(a, g_strdup(text));
}

/* TRUE when `text` is an echo of an edit, so the box keeps what it has. */
static gboolean edit_echo(const char *id, const char *text) {
    GPtrArray *a = g_hash_table_lookup(edits, id);
    if (!a || a->len == 0) return FALSE;
    for (int at = (int)a->len - 1; at >= 0; at--) {
        if (strcmp(g_ptr_array_index(a, at), text)) continue;
        if ((guint)at == a->len - 1) {
            g_ptr_array_set_size(a, 0);
            g_hash_table_insert(last_sent, g_strdup(id), g_strdup(text));
        } else {
            g_ptr_array_remove_range(a, 0, at + 1);
        }
        return TRUE;
    }
    g_ptr_array_set_size(a, 0);
    return FALSE;
}

static void sync_fields(const Node *n) {
    if (n->kind == N_FIELD && !edit_echo(n->id, n->text)) {
        const char *last = g_hash_table_lookup(last_sent, n->id);
        if (!last || strcmp(last, n->text)) {
            g_hash_table_insert(last_sent, g_strdup(n->id), g_strdup(n->text));
            g_hash_table_insert(field_text, g_strdup(n->id), g_strdup(n->text));
        }
    }
    for (int i = 0; i < n->nkids; i++) sync_fields(n->kids[i]);
}

static void on_button(GtkButton *b, gpointer d) { (void)d; send_id("press", cid(GTK_WIDGET(b))); }

static void on_changed(GtkEditable *e, gpointer d) {
    (void)d;
    if (suppress) return;
    const char *t = gtk_entry_get_text(GTK_ENTRY(e));
    g_hash_table_insert(field_text, g_strdup(cid(GTK_WIDGET(e))), g_strdup(t));
    edit_note(cid(GTK_WIDGET(e)), t);
    Ev ev = ev_new("edit");
    ev_str(&ev, "id", cid(GTK_WIDGET(e)));
    ev_str(&ev, "text", t);
    ev_send(&ev);
}

static void on_activate(GtkEntry *e, gpointer d) { (void)d; send_id("submit", cid(GTK_WIDGET(e))); }

static void on_toggled(GtkToggleButton *b, gpointer d) {
    (void)d;
    if (suppress) return;
    Ev ev = ev_new("toggle");
    ev_str(&ev, "id", cid(GTK_WIDGET(b)));
    ev_str(&ev, "text", gtk_toggle_button_get_active(b) ? "on" : "off");
    ev_send(&ev);
}

static void set_id(GtkWidget *w, const char *id) {
    g_object_set_data_full(G_OBJECT(w), "ail-id", g_strdup(id), g_free);
    g_hash_table_insert(by_id, g_strdup(id), w);
}

static void canvas_size(GtkWidget *w, const Node *n) {
    if (debug) fprintf(dbg, "canvas %s w %.0f h %.0f ops %d\n", n->id, n->w, n->h, n->nops);
    gtk_widget_set_size_request(w, n->w > 0 ? (int)n->w : -1, n->h > 0 ? (int)n->h : -1);
    gtk_widget_set_hexpand(w, n->w <= 0);
    gtk_widget_set_vexpand(w, n->h <= 0);
    gtk_widget_set_halign(w, n->w > 0 ? GTK_ALIGN_START : GTK_ALIGN_FILL);
    gtk_widget_set_valign(w, n->h > 0 ? GTK_ALIGN_START : GTK_ALIGN_FILL);
}

/* True when the tree has a canvas that fills the window: the app draws its
   own chrome, so the host adds no frame and no gaps (ADR 0888, as the
   Windows host does). */
static gboolean edge(const Node *n) {
    if (n->kind == N_CANVAS && (n->w <= 0 || n->h <= 0)) return TRUE;
    for (int i = 0; i < n->nkids; i++) if (edge(n->kids[i])) return TRUE;
    return FALSE;
}

static gboolean edge_tree = FALSE;

static GtkWidget *build(Node *n) {
    GtkWidget *w = NULL;
    switch (n->kind) {
    case N_LABEL:
        w = gtk_label_new(n->text);
        gtk_label_set_selectable(GTK_LABEL(w), TRUE);
        gtk_widget_set_halign(w, GTK_ALIGN_FILL);
        gtk_label_set_xalign(GTK_LABEL(w), 0);
        gtk_widget_set_hexpand(w, TRUE);
        break;
    case N_BUTTON:
        w = gtk_button_new_with_label(n->text);
        set_id(w, n->id);
        g_signal_connect(w, "clicked", G_CALLBACK(on_button), NULL);
        break;
    case N_FIELD: {
        w = gtk_entry_new();
        set_id(w, n->id);
        gtk_entry_set_placeholder_text(GTK_ENTRY(w), n->hint);
        const char *t = g_hash_table_lookup(field_text, n->id);
        suppress = TRUE;
        gtk_entry_set_text(GTK_ENTRY(w), t ? t : n->text);
        suppress = FALSE;
        gtk_widget_set_hexpand(w, TRUE);
        g_signal_connect(w, "changed", G_CALLBACK(on_changed), NULL);
        g_signal_connect(w, "activate", G_CALLBACK(on_activate), NULL);
        break;
    }
    case N_TOGGLE:
        w = gtk_check_button_new_with_label(n->text);
        set_id(w, n->id);
        suppress = TRUE;
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(w), n->on);
        suppress = FALSE;
        g_signal_connect(w, "toggled", G_CALLBACK(on_toggled), NULL);
        break;
    case N_COLUMN:
    case N_ROW:
        w = gtk_box_new(n->kind == N_COLUMN ? GTK_ORIENTATION_VERTICAL : GTK_ORIENTATION_HORIZONTAL, edge_tree ? 0 : 6);
        for (int i = 0; i < n->nkids; i++) {
            GtkWidget *k = build(n->kids[i]);
            gtk_box_pack_start(GTK_BOX(w), k, FALSE, TRUE, 0);
        }
        break;
    case N_SPACER:
        w = gtk_fixed_new();
        gtk_widget_set_hexpand(w, TRUE);
        gtk_widget_set_vexpand(w, TRUE);
        break;
    case N_CANVAS:
        w = gtk_drawing_area_new();
        set_id(w, n->id);
        gtk_widget_set_can_focus(w, TRUE);
        gtk_widget_add_events(w, GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK | GDK_BUTTON_MOTION_MASK | GDK_POINTER_MOTION_MASK | GDK_LEAVE_NOTIFY_MASK | GDK_SCROLL_MASK | GDK_SMOOTH_SCROLL_MASK | GDK_KEY_PRESS_MASK | GDK_KEY_RELEASE_MASK);
        gtk_style_context_add_class(gtk_widget_get_style_context(w), "view");
        canvas_size(w, n);
        g_signal_connect(w, "draw", G_CALLBACK(canvas_draw), n);
        g_object_set_data(G_OBJECT(w), "ail-node", n);
        gtk_widget_set_has_tooltip(w, TRUE);
        g_signal_connect(w, "query-tooltip", G_CALLBACK(canvas_tip), NULL);
        {
            /* std.app.44: an input method for when the canvas is a text field (it has a Caret op). */
            GtkIMContext *im = gtk_im_multicontext_new();
            g_object_set_data_full(G_OBJECT(w), "ail-im", im, g_object_unref);
            g_signal_connect(im, "commit", G_CALLBACK(im_commit), w);
            g_signal_connect(im, "preedit-changed", G_CALLBACK(im_preedit), w);
            g_signal_connect(im, "preedit-end", G_CALLBACK(im_preedit), w);
            g_signal_connect(w, "realize", G_CALLBACK(im_realize), NULL);
            g_signal_connect(w, "focus-in-event", G_CALLBACK(im_focus), NULL);
            g_signal_connect(w, "focus-out-event", G_CALLBACK(im_focus), NULL);
            gtk_widget_add_events(w, GDK_FOCUS_CHANGE_MASK);
        }
        g_signal_connect(w, "button-press-event", G_CALLBACK(canvas_press), NULL);
        g_signal_connect(w, "button-release-event", G_CALLBACK(canvas_release), NULL);
        g_signal_connect(w, "motion-notify-event", G_CALLBACK(canvas_drag), NULL);
        g_signal_connect(w, "leave-notify-event", G_CALLBACK(canvas_leave), NULL);
        g_signal_connect(w, "scroll-event", G_CALLBACK(canvas_scroll), NULL);
        g_signal_connect(w, "key-press-event", G_CALLBACK(canvas_key), NULL);
        g_signal_connect(w, "key-release-event", G_CALLBACK(canvas_key_release), NULL);
        g_signal_connect(w, "size-allocate", G_CALLBACK(canvas_alloc), NULL);
        break;
    }
    n->widget = w;
    return w;
}

/* The same widgets can show `b` when it has `a`'s shape: the same kinds, in the same places. */
static gboolean same_shape(const Node *a, const Node *b) {
    if (a->kind != b->kind || a->nkids != b->nkids) return FALSE;
    if ((a->kind == N_CANVAS || a->kind == N_BUTTON || a->kind == N_TOGGLE || a->kind == N_FIELD) && strcmp(a->id, b->id)) return FALSE;
    for (int i = 0; i < a->nkids; i++) if (!same_shape(a->kids[i], b->kids[i])) return FALSE;
    return TRUE;
}

/* Moves `a`'s widgets to `b` and brings them up to date. A canvas's draw callback reads
 * its node, so it is pointed at `b` (the old tree is freed afterwards). */
static void update_in_place(Node *a, Node *b) {
    GtkWidget *w = a->widget;
    b->widget = w;
    suppress = TRUE;
    switch (b->kind) {
    case N_LABEL:
        if (strcmp(a->text, b->text)) gtk_label_set_text(GTK_LABEL(w), b->text);
        break;
    case N_BUTTON:
        if (strcmp(a->text, b->text)) gtk_button_set_label(GTK_BUTTON(w), b->text);
        break;
    case N_FIELD: {
        const char *want = g_hash_table_lookup(field_text, b->id);
        if (!want) want = b->text;
        if (strcmp(gtk_entry_get_text(GTK_ENTRY(w)), want)) gtk_entry_set_text(GTK_ENTRY(w), want);
        if (strcmp(a->hint, b->hint)) gtk_entry_set_placeholder_text(GTK_ENTRY(w), b->hint);
        break;
    }
    case N_TOGGLE:
        if (strcmp(a->text, b->text)) gtk_button_set_label(GTK_BUTTON(w), b->text);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(w), b->on);
        break;
    case N_CANVAS:
        g_signal_handlers_disconnect_by_func(w, G_CALLBACK(canvas_draw), a);
        g_signal_connect(w, "draw", G_CALLBACK(canvas_draw), b);
        g_object_set_data(G_OBJECT(w), "ail-node", b);
        gpu_stale(b->id);
        gpu_due(b->id);
        canvas_size(w, b);
        gtk_widget_queue_draw(w);
        cursor_recheck(w);
        im_place(w);
        break;
    default: break;
    }
    suppress = FALSE;
    for (int i = 0; i < b->nkids; i++) update_in_place(a->kids[i], b->kids[i]);
}

static char *last_focus = NULL;

/* The colour of the first Fill in the tree, if any. */
static gboolean first_fill(const Node *n, int *c) {
    if (n->kind == N_CANVAS) {
        for (int i = 0; i < n->nops; i++) if (n->ops[i].kind == O_FILL) { *c = n->ops[i].color; return TRUE; }
    }
    for (int i = 0; i < n->nkids; i++) if (first_fill(n->kids[i], c)) return TRUE;
    return FALSE;
}

/* A dark window background (std.app.57), or else a dark first fill (luma under 50 %), puts GTK in its dark theme, so the window frame matches. */
static int dark = -1; /* the edge controls draw their glyphs to match (kksimp/ail#2303) */
static GtkWidget *ctl_btn[3];
static gboolean is_dark(int c) {
    return (0.2126 * ((c >> 16) & 0xff) + 0.7152 * ((c >> 8) & 0xff) + 0.0722 * (c & 0xff)) / 255.0 < 0.5;
}
static void follow_dark(const Node *tree) {
    int c = back;
    if (c < 0 && !first_fill(tree, &c)) return;
    int want = is_dark(c);
    if (want == dark) return;
    dark = want;
    g_object_set(gtk_settings_get_default(), "gtk-application-prefer-dark-theme", want ? TRUE : FALSE, NULL);
    for (int i = 0; i < 3; i++) if (ctl_btn[i]) gtk_widget_queue_draw(ctl_btn[i]);
}

/* The window holds `root`: the menu bar (std.app.50), then `frame`, whose border is the gap around the
   app's content, then the overlay with the content. */
static GtkWidget *root, *menubar, *frame;
static GtkWidget *overlay, *ctl_box, *grips[8];
static void menubar_sync(void);
/* kksimp/ail#2303: when the first view is in edge mode, the window opens with client-side decorations,
   so it keeps the desktop's shadow and gets rounded corners; its title bar is empty in edge mode and a
   header bar outside it. A window that enters edge mode later is undecorated instead (square, no shadow). */
static GtkWidget *csd_bar = NULL, *csd_header = NULL;
#define EDGE_RADIUS 10.0

static void set_edge(gboolean on) {
    if (edge_mode == on) return;
    edge_mode = on;
    if (csd_bar) {
        gtk_widget_set_visible(csd_header, !on);
        GtkStyleContext *sc = gtk_widget_get_style_context(window);
        if (on) gtk_style_context_add_class(sc, "ail-edge"); else gtk_style_context_remove_class(sc, "ail-edge");
    } else gtk_window_set_decorated(GTK_WINDOW(window), !on);
    gtk_widget_set_visible(ctl_box, on);
    for (int i = 0; i < 8; i++) gtk_widget_set_visible(grips[i], on);
    menubar_sync();
    g_hash_table_remove_all(reported); /* the next size-allocate sends `resize` with the insets */
}

static void toggle_max(void) {
    if (gtk_window_is_maximized(GTK_WINDOW(window))) gtk_window_unmaximize(GTK_WINDOW(window));
    else gtk_window_maximize(GTK_WINDOW(window));
}

/* The controls draw their own glyphs, so they show with no icon theme installed (kksimp/ail#2303), in the
   style of the Windows host: transparent over the app until hovered; close turns red. */
static int ctl_hot = -1, ctl_down = -1;
static gboolean on_ctl_draw(GtkWidget *w, cairo_t *cr, gpointer d) {
    int i = GPOINTER_TO_INT(d);
    double bw = gtk_widget_get_allocated_width(w), bh = gtk_widget_get_allocated_height(w);
    double fg = dark == 1 ? 0.92 : 0.10;
    if (i == 2) edge_round_clip(w, cr); /* close lies in the window's corner */
    if (i == ctl_hot || i == ctl_down) {
        gboolean press = i == ctl_down && i == ctl_hot;
        if (i == 2) { cairo_set_source_rgba(cr, 0xC4 / 255.0, 0x2B / 255.0, 0x1C / 255.0, press ? 0.9 : 1.0); fg = 1.0; }
        else cairo_set_source_rgba(cr, fg, fg, fg, press ? 0.06 : 0.10);
        cairo_rectangle(cr, 0, 0, bw, bh);
        cairo_fill(cr);
    }
    cairo_set_source_rgb(cr, fg, fg, fg);
    int sf = gtk_widget_get_scale_factor(w);
    cairo_set_line_width(cr, 1.0 / sf);
    double s = 10, x0 = floor((bw - s) / 2) + 0.5 / sf, y0 = floor((bh - s) / 2) + 0.5 / sf;
    if (i == 0) {
        cairo_move_to(cr, x0, y0 + s / 2); cairo_line_to(cr, x0 + s, y0 + s / 2);
    } else if (i == 1 && gtk_window_is_maximized(GTK_WINDOW(window))) {
        cairo_rectangle(cr, x0, y0 + 2, s - 2, s - 2);
        cairo_move_to(cr, x0 + 2, y0 + 2); cairo_line_to(cr, x0 + 2, y0);
        cairo_line_to(cr, x0 + s, y0); cairo_line_to(cr, x0 + s, y0 + s - 2); cairo_line_to(cr, x0 + s - 2, y0 + s - 2);
    } else if (i == 1) {
        cairo_rectangle(cr, x0, y0, s, s);
    } else {
        cairo_move_to(cr, x0, y0); cairo_line_to(cr, x0 + s, y0 + s);
        cairo_move_to(cr, x0 + s, y0); cairo_line_to(cr, x0, y0 + s);
    }
    cairo_stroke(cr);
    return TRUE;
}
static void ctl_set(int *v, int i) {
    if (*v == i) return;
    int was = *v;
    *v = i;
    if (was >= 0) gtk_widget_queue_draw(ctl_btn[was]);
    if (i >= 0) gtk_widget_queue_draw(ctl_btn[i]);
}
static gboolean on_ctl_cross(GtkWidget *w, GdkEventCrossing *e, gpointer d) {
    (void)w;
    ctl_set(&ctl_hot, e->type == GDK_ENTER_NOTIFY ? GPOINTER_TO_INT(d) : -1);
    return FALSE;
}
static gboolean on_ctl_press(GtkWidget *w, GdkEventButton *e, gpointer d) {
    (void)w;
    if (e->type == GDK_BUTTON_PRESS && e->button == 1) ctl_set(&ctl_down, GPOINTER_TO_INT(d));
    return TRUE;
}
static gboolean on_ctl_release(GtkWidget *w, GdkEventButton *e, gpointer d) {
    int i = GPOINTER_TO_INT(d), was = ctl_down;
    ctl_set(&ctl_down, -1);
    if (e->button != 1 || was != i || e->x < 0 || e->y < 0 || e->x >= gtk_widget_get_allocated_width(w) || e->y >= gtk_widget_get_allocated_height(w)) return TRUE;
    ctl_set(&ctl_hot, -1);
    if (i == 0) gtk_window_iconify(GTK_WINDOW(window));
    else if (i == 1) toggle_max();
    else gtk_window_close(GTK_WINDOW(window));
    return TRUE;
}
static gboolean on_window_state(GtkWidget *w, GdkEventWindowState *e, gpointer d) {
    (void)w; (void)e; (void)d;
    if (ctl_btn[1]) gtk_widget_queue_draw(ctl_btn[1]); /* maximise or restore glyph */
    return FALSE;
}

/* With client-side decorations and the window not maximised or tiled, what is drawn at the window's
   corners is clipped to their radius; the CSS rounds the frame's own background and shadow to match.
   Each draw handler clips itself: GTK saves and restores the cairo state around every handler. */
static gboolean shooting;
static void edge_round_clip(GtkWidget *w, cairo_t *cr) {
    if (!csd_bar || !edge_mode || shooting || !gtk_widget_get_realized(window)) return;
    if (!gdk_screen_is_composited(gtk_widget_get_screen(window))) return;
    GdkWindowState st = gdk_window_get_state(gtk_widget_get_window(window));
    if (st & (GDK_WINDOW_STATE_MAXIMIZED | GDK_WINDOW_STATE_FULLSCREEN | GDK_WINDOW_STATE_TILED)) return;
    int ox = 0, oy = 0;
    if (!gtk_widget_translate_coordinates(overlay, w, 0, 0, &ox, &oy)) return;
    double r = EDGE_RADIUS, x = ox, y = oy, w2 = gtk_widget_get_allocated_width(overlay), h2 = gtk_widget_get_allocated_height(overlay);
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w2 - r, y + r, r, -G_PI / 2, 0);
    cairo_arc(cr, x + w2 - r, y + h2 - r, r, 0, G_PI / 2);
    cairo_arc(cr, x + r, y + h2 - r, r, G_PI / 2, G_PI);
    cairo_arc(cr, x + r, y + r, r, G_PI, 3 * G_PI / 2);
    cairo_close_path(cr);
    cairo_clip(cr);
}

/* Called before the window is first shown: an edge-mode first view gets client-side decorations. */
static void use_csd(void) {
    GdkScreen *scr = gtk_widget_get_screen(window);
    GdkVisual *v = gdk_screen_get_rgba_visual(scr);
    if (v) gtk_widget_set_visual(window, v);
    GtkCssProvider *css = gtk_css_provider_new();
    char rule[1024];
    snprintf(rule, sizeof rule,
        "#ail-titlebar { min-height: 0; padding: 0; margin: 0; border: none; background: none; box-shadow: none; }\n"
        "window.ail-edge.csd:not(.maximized):not(.tiled):not(.fullscreen),"
        " window.ail-edge.csd:not(.maximized):not(.tiled):not(.fullscreen) decoration { border-radius: %gpx; }\n"
        /* no compositor: no shadow and square corners; drop the frame's resize border too (the grips resize) */
        "window.ail-edge.solid-csd decoration { margin: 0; padding: 0; border: none; box-shadow: none; }\n",
        EDGE_RADIUS);
    gtk_css_provider_load_from_data(css, rule, -1, NULL);
    gtk_style_context_add_provider_for_screen(scr, GTK_STYLE_PROVIDER(css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(css);
    csd_bar = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_name(csd_bar, "ail-titlebar");
    csd_header = gtk_header_bar_new();
    gtk_header_bar_set_show_close_button(GTK_HEADER_BAR(csd_header), TRUE);
    gtk_box_pack_start(GTK_BOX(csd_bar), csd_header, TRUE, TRUE, 0);
    gtk_widget_show(csd_bar);
    gtk_widget_set_no_show_all(csd_header, TRUE); /* edge mode is on below, so the header bar stays hidden */
    gtk_window_set_titlebar(GTK_WINDOW(window), csd_bar);
    gtk_style_context_add_class(gtk_widget_get_style_context(window), "ail-edge");
}

static gboolean on_grip(GtkWidget *w, GdkEventButton *e, gpointer edge) {
    (void)w;
    if (e->type != GDK_BUTTON_PRESS || e->button != 1 || gtk_window_is_maximized(GTK_WINDOW(window))) return FALSE;
    gtk_window_begin_resize_drag(GTK_WINDOW(window), (GdkWindowEdge)GPOINTER_TO_INT(edge), e->button, (gint)e->x_root, (gint)e->y_root, e->time);
    return TRUE;
}

/* The overlay holds the app's content, the controls at the top-right (46 by 32 points each) and
   thin edges that resize an undecorated window. Both stay hidden outside edge mode. */
static void build_edge_chrome(void) {
    overlay = gtk_overlay_new();
    g_signal_connect(window, "window-state-event", G_CALLBACK(on_window_state), NULL);
    root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    menubar = gtk_menu_bar_new();
    gtk_widget_set_no_show_all(menubar, TRUE);
    frame = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_set_border_width(GTK_CONTAINER(frame), 8);
    gtk_box_pack_start(GTK_BOX(root), menubar, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root), frame, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(frame), overlay, TRUE, TRUE, 0);
    gtk_container_add(GTK_CONTAINER(window), root);
    ctl_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    for (int i = 0; i < 3; i++) {
        GtkWidget *b = gtk_event_box_new();
        gtk_event_box_set_visible_window(GTK_EVENT_BOX(b), FALSE);
        gtk_widget_add_events(b, GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK | GDK_ENTER_NOTIFY_MASK | GDK_LEAVE_NOTIFY_MASK);
        gtk_widget_set_app_paintable(b, TRUE);
        gtk_widget_set_size_request(b, (int)(EDGE_CTL_W / 3), (int)EDGE_CTL_H);
        g_signal_connect(b, "draw", G_CALLBACK(on_ctl_draw), GINT_TO_POINTER(i));
        g_signal_connect(b, "enter-notify-event", G_CALLBACK(on_ctl_cross), GINT_TO_POINTER(i));
        g_signal_connect(b, "leave-notify-event", G_CALLBACK(on_ctl_cross), GINT_TO_POINTER(i));
        g_signal_connect(b, "button-press-event", G_CALLBACK(on_ctl_press), GINT_TO_POINTER(i));
        g_signal_connect(b, "button-release-event", G_CALLBACK(on_ctl_release), GINT_TO_POINTER(i));
        gtk_box_pack_start(GTK_BOX(ctl_box), b, FALSE, FALSE, 0);
        gtk_widget_show(b); /* show_all stops at ctl_box (no_show_all), so showing the box alone left them hidden */
        ctl_btn[i] = b;
    }
    gtk_widget_set_halign(ctl_box, GTK_ALIGN_END);
    gtk_widget_set_valign(ctl_box, GTK_ALIGN_START);
    gtk_widget_set_no_show_all(ctl_box, TRUE);
    gtk_overlay_add_overlay(GTK_OVERLAY(overlay), ctl_box);
    /* left, right, bottom and top edges, 5 points wide, then the four corners, 8 by 8. The controls are
       raised above them afterwards, so the top-right corner's grip lies under the close button. */
    GtkAlign ha[8] = { GTK_ALIGN_START, GTK_ALIGN_END, GTK_ALIGN_FILL, GTK_ALIGN_FILL, GTK_ALIGN_START, GTK_ALIGN_END, GTK_ALIGN_START, GTK_ALIGN_END };
    GtkAlign va[8] = { GTK_ALIGN_FILL, GTK_ALIGN_FILL, GTK_ALIGN_END, GTK_ALIGN_START, GTK_ALIGN_START, GTK_ALIGN_START, GTK_ALIGN_END, GTK_ALIGN_END };
    GdkWindowEdge ed[8] = { GDK_WINDOW_EDGE_WEST, GDK_WINDOW_EDGE_EAST, GDK_WINDOW_EDGE_SOUTH, GDK_WINDOW_EDGE_NORTH,
                            GDK_WINDOW_EDGE_NORTH_WEST, GDK_WINDOW_EDGE_NORTH_EAST, GDK_WINDOW_EDGE_SOUTH_WEST, GDK_WINDOW_EDGE_SOUTH_EAST };
    for (int i = 0; i < 8; i++) {
        GtkWidget *g = gtk_event_box_new();
        gtk_event_box_set_visible_window(GTK_EVENT_BOX(g), FALSE);
        gtk_widget_add_events(g, GDK_BUTTON_PRESS_MASK);
        gtk_widget_set_size_request(g, i < 2 || i > 3 ? (i > 3 ? 8 : 5) : -1, i == 2 || i == 3 ? 5 : (i > 3 ? 8 : -1));
        gtk_widget_set_halign(g, ha[i]);
        gtk_widget_set_valign(g, va[i]);
        gtk_widget_set_no_show_all(g, TRUE);
        g_signal_connect(g, "button-press-event", G_CALLBACK(on_grip), GINT_TO_POINTER(ed[i]));
        gtk_overlay_add_overlay(GTK_OVERLAY(overlay), g);
        grips[i] = g;
    }
    gtk_overlay_reorder_overlay(GTK_OVERLAY(overlay), ctl_box, -1);
    gtk_widget_show_all(root);
}

static void show_window(gboolean want_csd);
static void show_view(const char *title, const char *focus, Node *tree, gboolean want_edge) {
    gtk_window_set_title(GTK_WINDOW(window), title);
    show_window(want_edge && edge(tree));
    if (csd_header) gtk_header_bar_set_title(GTK_HEADER_BAR(csd_header), title);
    set_edge(want_edge && edge(tree));
    sync_fields(tree);
    follow_dark(tree);
    if (current && same_shape(current, tree)) {
        update_in_place(current, tree);
        node_free(current);
    } else {
        /* Keep the keyboard focus (and the cursor in a field) across a rebuild. */
        GtkWidget *fw = gtk_window_get_focus(GTK_WINDOW(window));
        char *fid = fw && cid(fw) ? g_strdup(cid(fw)) : NULL;
        int pos = fw && GTK_IS_EDITABLE(fw) ? gtk_editable_get_position(GTK_EDITABLE(fw)) : 0;
        gpu_set_aside();
        if (content) gtk_widget_destroy(content);
        g_hash_table_remove_all(by_id);
        node_free(current);
        edge_tree = edge(tree);
        gtk_container_set_border_width(GTK_CONTAINER(frame), edge_tree ? 0 : 8);
        content = build(tree);
        gtk_container_add(GTK_CONTAINER(overlay), content);
        gtk_widget_show_all(content);
        gpu_put_back();
        if (fid) {
            GtkWidget *w = g_hash_table_lookup(by_id, fid);
            if (w) {
                gtk_widget_grab_focus(w);
                if (GTK_IS_EDITABLE(w)) gtk_editable_set_position(GTK_EDITABLE(w), pos);
            }
            g_free(fid);
        }
    }
    current = tree;
    if (strcmp(focus, last_focus ? last_focus : "")) {
        g_free(last_focus);
        last_focus = g_strdup(focus);
        GtkWidget *w = *focus ? g_hash_table_lookup(by_id, focus) : NULL;
        if (w) gtk_widget_grab_focus(w);
    }
}

/* ---- System appearance (std.app.30, ADR 1008) ---- */

static char last_appearance[8] = "";

/* "dark" when GNOME's color-scheme says so, else when GTK's theme is dark. */
static const char *appearance_now(void) {
    GSettingsSchemaSource *src = g_settings_schema_source_get_default();
    GSettingsSchema *sc = src ? g_settings_schema_source_lookup(src, "org.gnome.desktop.interface", TRUE) : NULL;
    if (sc) {
        const char *dark = NULL;
        if (g_settings_schema_has_key(sc, "color-scheme")) {
            GSettings *st = g_settings_new("org.gnome.desktop.interface");
            gchar *v = g_settings_get_string(st, "color-scheme");
            if (!strcmp(v, "prefer-dark")) dark = "dark";
            else if (!strcmp(v, "prefer-light")) dark = "light";
            g_free(v);
            g_object_unref(st);
        }
        g_settings_schema_unref(sc);
        if (dark) return dark;
    }
    gboolean prefer = FALSE;
    gchar *theme = NULL;
    g_object_get(gtk_settings_get_default(), "gtk-application-prefer-dark-theme", &prefer, "gtk-theme-name", &theme, NULL);
    gboolean dark = prefer || (theme && strstr(theme, "dark") != NULL) || (theme && strstr(theme, "Dark") != NULL);
    g_free(theme);
    return dark ? "dark" : "light";
}

static void send_appearance(void) {
    const char *now = appearance_now();
    if (!strcmp(now, last_appearance)) return;
    snprintf(last_appearance, sizeof last_appearance, "%s", now);
    Ev e = ev_new("appearance");
    ev_str(&e, "text", now);
    ev_send(&e);
}

static void on_appearance_change(GObject *o, GParamSpec *p, gpointer d) {
    (void)o; (void)p; (void)d;
    send_appearance();
}

static void watch_appearance(void) {
    GtkSettings *gs = gtk_settings_get_default();
    g_signal_connect(gs, "notify::gtk-theme-name", G_CALLBACK(on_appearance_change), NULL);
    g_signal_connect(gs, "notify::gtk-application-prefer-dark-theme", G_CALLBACK(on_appearance_change), NULL);
    GSettingsSchemaSource *src = g_settings_schema_source_get_default();
    GSettingsSchema *sc = src ? g_settings_schema_source_lookup(src, "org.gnome.desktop.interface", TRUE) : NULL;
    if (sc) {
        if (g_settings_schema_has_key(sc, "color-scheme")) {
            GSettings *st = g_settings_new("org.gnome.desktop.interface");
            g_signal_connect(st, "changed::color-scheme", G_CALLBACK(on_appearance_change), NULL);
        }
        g_settings_schema_unref(sc);
    }
}

/* ---- Shared surfaces (std.gfx.6-8, ADR 0957) ---- */

/* The program writes RGBA8 frames into a file-backed shared mapping; the host maps the file by path
 * and shows the buffer each `present` line names, so pixels never go through JSON. Each drawn frame is
 * answered by a `vsync` event with the seconds since the previous one. The surface belongs to the
 * canvas of the same id. */
typedef struct {
    guchar *map, *base;       /* the whole mapping, and the first buffer after the guard */
    size_t bytes;
    int w, h, stride, count, cur;
    cairo_surface_t *img;     /* the current buffer as cairo's pixel order, rebuilt on each draw */
    gint64 last;              /* microseconds, monotonic */
} Surf;

static GHashTable *surfs;       /* id -> Surf* */
static GHashTable *surf_texts;  /* id -> JVal* (an array of {x, y, s, size, color}) */

static void pads_poll(void);
static void pads_asked(gboolean on);
static void pad_rumble(int i, double low, double high, int ms);

static void surface_draw(cairo_t *cr, GtkWidget *wd) {
    const char *id = cid(wd);
    Surf *m = id ? g_hash_table_lookup(surfs, id) : NULL;
    if (!m) return;
    cairo_surface_flush(m->img);
    guchar *dst = cairo_image_surface_get_data(m->img);
    int dstride = cairo_image_surface_get_stride(m->img);
    for (int y = 0; y < m->h; y++) {
        const guchar *s = m->base + (size_t)m->cur * m->stride * m->h + (size_t)y * m->stride;
        guint32 *d = (guint32 *)(dst + (size_t)y * dstride);
        for (int x = 0; x < m->w; x++, s += 4) d[x] = 0xff000000u | ((guint32)s[0] << 16) | ((guint32)s[1] << 8) | s[2];
    }
    cairo_surface_mark_dirty(m->img);
    double bw = gtk_widget_get_allocated_width(wd), bh = gtk_widget_get_allocated_height(wd);
    cairo_save(cr);
    cairo_scale(cr, bw / m->w, bh / m->h);
    cairo_set_source_surface(cr, m->img, 0, 0);
    cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_NEAREST);
    cairo_paint(cr);
    cairo_restore(cr);
    /* Text positions are in surface pixels; the canvas may scale them (std.gfx.7). */
    JVal *items = surf_texts ? g_hash_table_lookup(surf_texts, id) : NULL;
    double sx = bw / m->w;
    PangoContext *pc = gtk_widget_get_pango_context(wd);
    ctx_setup(pc);
    for (int i = 0; items && items->kind == J_ARR && i < items->n; i++) {
        const JVal *t = items->vals[i];
        double size = jnum(t, "size") > 0 ? jnum(t, "size") : 12;
        PangoFontDescription *d = font_desc("mono", size * sx, FALSE, FALSE, 0, NULL);
        PangoLayout *l = pango_layout_new(pc);
        pango_layout_set_font_description(l, d);
        pango_layout_set_text(l, jstr(t, "s"), -1);
        set_color(cr, (int)jnum(t, "color"));
        cairo_move_to(cr, jnum(t, "x") * sx, jnum(t, "y") * sx);
        pango_cairo_show_layout(cr, l);
        g_object_unref(l);
        pango_font_description_free(d);
    }
    pads_poll();
    gint64 now = g_get_monotonic_time();
    double dt = (now - m->last) / 1e6;
    m->last = now;
    char cur[16];
    snprintf(cur, sizeof cur, "%d", m->cur);
    Ev ev = ev_new("vsync");
    ev_str(&ev, "id", id);
    ev_float(&ev, "dx", dt);
    ev_str(&ev, "text", cur);
    ev_send(&ev);
}

static void surf_free(Surf *m) {
    if (!m) return;
    munmap(m->map, m->bytes);
    cairo_surface_destroy(m->img);
    g_free(m);
}

/* `AIL_GFX_REPORT=FILE`: appends one line once the window has settled, for tools/app-host/linux/smoke.sh. */
static gboolean gfx_report(gpointer data) {
    char *id = data;
    const char *path = g_getenv("AIL_GFX_REPORT");
    Surf *m = g_hash_table_lookup(surfs, id);
    GtkWidget *cv = g_hash_table_lookup(by_id, id);
    if (path && *path && m && cv) {
        int sf = gtk_widget_get_scale_factor(cv), cw = gtk_widget_get_allocated_width(cv), ch = gtk_widget_get_allocated_height(cv);
        FILE *f = fopen(path, "a");
        if (f) {
            fprintf(f, "gfx-surface id=%s surface=%dx%d canvas=%dx%d scale=%d pixels=%dx%d\n", id, m->w, m->h, cw, ch, sf, cw * sf, ch * sf);
            fclose(f);
        }
    }
    g_free(id);
    return G_SOURCE_REMOVE;
}

/* A 3D view asks with `fit`/`focus` false that the window keep its size and the keyboard stay where it is
 * (std.gfx3d.35, std.gfx3d.36). */
static gboolean jyes(const JVal *obj, const char *key) {
    JVal *v = jget(obj, key);
    return !(v && v->kind == J_BOOL && v->num == 0);
}

/* `{"t":"surface","id":I,"w":W,"h":H,"stride":S,"offset":O,"count":N,"path":P}` (std.gfx.8): map the file.
 * A surface that cannot be mapped is skipped, and the program then sees no `vsync` and fails with `no_host`. */
static void surface_attach(const JVal *obj) {
    const char *id = jstr(obj, "id"), *path = jstr(obj, "path");
    int w = (int)jnum(obj, "w"), h = (int)jnum(obj, "h"), stride = (int)jnum(obj, "stride");
    int count = MAX((int)jnum(obj, "count"), 1), offset = (int)jnum(obj, "offset");
    size_t bytes = (size_t)stride * h * count + offset;
    if (w <= 0 || h <= 0 || stride < w * 4 || offset < 0 || bytes == 0) { fprintf(stderr, "AIL App Host: cannot map the surface\n"); return; }
    int fd = open(path, O_RDWR | O_CLOEXEC);
    if (fd < 0) { fprintf(stderr, "AIL App Host: cannot map the surface\n"); return; }
    void *p = mmap(NULL, bytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    if (p == MAP_FAILED) { fprintf(stderr, "AIL App Host: cannot map the surface\n"); return; }
    /* std.gfx3d.10: a program that goes over to copied frames takes its GPU window away. */
    if (gpus) g_hash_table_remove(gpus, id);
    Surf *m = g_new0(Surf, 1);
    m->map = p; m->base = (guchar *)p + offset; m->bytes = bytes;
    m->w = w; m->h = h; m->stride = stride; m->count = count;
    m->img = cairo_image_surface_create(CAIRO_FORMAT_RGB24, w, h);
    m->last = g_get_monotonic_time();
    Surf *old = g_hash_table_lookup(surfs, id);
    g_hash_table_replace(surfs, g_strdup(id), m);
    surf_free(old);
    /* A game reads the keyboard at once: the canvas takes the focus, and the window is sized so the
     * canvas is exactly the surface, one point per pixel (std.gfx.6). */
    GtkWidget *cv = g_hash_table_lookup(by_id, id);
    if (cv) {
        if (jyes(obj, "focus")) gtk_widget_grab_focus(cv);
        int border = edge_tree ? 0 : 8;
        int bar = 0; /* the menu bar takes its height from the window, not from the surface */
        if (gtk_widget_get_visible(menubar)) gtk_widget_get_preferred_height(menubar, NULL, &bar);
        if (jyes(obj, "fit")) gtk_window_resize(GTK_WINDOW(window), w + 2 * border, h + 2 * border + bar);
        gtk_widget_queue_draw(cv);
        g_timeout_add(500, gfx_report, g_strdup(id));
    }
}

static void surface_present(const JVal *obj) {
    const char *id = jstr(obj, "id");
    Surf *m = g_hash_table_lookup(surfs, id);
    if (!m) return;
    m->cur = CLAMP((int)jnum(obj, "buf"), 0, m->count - 1);
    GtkWidget *cv = g_hash_table_lookup(by_id, id);
    if (cv) gtk_widget_queue_draw(cv);
}

/* ---- A window the program's GPU presents to (std.gfx3d.9, ADR 1692) ----
 *
 * The canvas gets a child window that the program draws with its own swapchain, so no pixel passes
 * through this process. The canvas's ops would be hidden under it, so the host draws them into a
 * mapping the program blends over each frame: premultiplied BGRA, two buffers, and a number that
 * grows each time they change. The child takes no input: events reach the canvas. X11 only. */
typedef struct {
    char *id;
    guchar *map, *base;
    size_t bytes;
    int w, h, stride, buf, asked;
    int want;                 /* the stamp of the ops a `gpuask` waits for, -1 for none (std.gfx3d.54) */
    double scale;             /* frame pixels for each point of the canvas (std.gfx3d.36) */
    unsigned gen;
    gboolean stale, told;
    gboolean owed;            /* a `gpupresented` not yet answered with a `vsync` */
    guint adopting;           /* the timeout that puts the child back after a rebuild, or 0 */
    GdkWindow *child;
    gint64 last;
} Gpu;

static Gpu *gpu_of(const char *id) { return gpus && id ? g_hash_table_lookup(gpus, id) : NULL; }

static void gpu_stale(const char *id) {
    Gpu *g = gpu_of(id);
    if (g) g->stale = TRUE;
}

static void gpu_reply(const char *id, double dt, const char *text) {
    Ev ev = ev_new("vsync");
    ev_str(&ev, "id", id);
    ev_float(&ev, "dx", dt);
    ev_str(&ev, "text", text);
    ev_send(&ev);
}

static void gpu_overlay(Gpu *g, GtkWidget *cv) {
    Node *n = g_object_get_data(G_OBJECT(cv), "ail-node");
    if (!n) return;
    cairo_surface_t *img = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, g->w, g->h);
    cairo_t *cr = cairo_create(img);
    cairo_scale(cr, g->scale, g->scale);
    paint_ops(n, cv, cr);
    cairo_destroy(cr);
    cairo_surface_flush(img);
    g->buf = 1 - g->buf;
    guchar *to = g->base + (size_t)g->buf * g->stride * g->h;
    const guchar *from = cairo_image_surface_get_data(img);
    for (int y = 0; y < g->h; y++) memcpy(to + (size_t)y * g->stride, from + (size_t)y * cairo_image_surface_get_stride(img), (size_t)g->w * 4);
    cairo_surface_destroy(img);
    g->gen++;
    g->stale = FALSE;
}

/* The child covers the canvas, wherever the layout has put it. */
static void gpu_place(Gpu *g, GtkWidget *cv) {
    GtkAllocation a;
    gtk_widget_get_allocation(cv, &a);
    /* A canvas with a window of its own is the child's parent, so its place in the layout is not added again. */
    if (gtk_widget_get_has_window(cv)) a.x = a.y = 0;
    gdk_window_move_resize(g->child, a.x, a.y, a.width, a.height);
}

/* std.app.57: what the X server shows in `w` where nothing was drawn yet, as in the room a window has
   just gained. A program's GPU draws the child window, so until its first picture this is all there is. */
static void back_window(GdkWindow *w) {
    GdkRGBA c = { ((back >> 16) & 0xff) / 255.0, ((back >> 8) & 0xff) / 255.0, (back & 0xff) / 255.0, 1 };
    G_GNUC_BEGIN_IGNORE_DEPRECATIONS /* GTK draws widgets by CSS; this is about windows it does not draw */
    if (back >= 0) gdk_window_set_background_rgba(w, &c);
    else gdk_window_set_background_pattern(w, NULL);
    G_GNUC_END_IGNORE_DEPRECATIONS
}

/* The app's own window. One with rounded corners and a shadow has pixels outside them that must stay clear. */
static void back_top(void) {
    if (!csd_bar && gtk_widget_get_window(window)) back_window(gtk_widget_get_window(window));
}

/* std.app.57: `c` behind everything the app draws, or the theme's own look again for -1. */
static void set_back(int c) {
    static GtkCssProvider *css = NULL;
    if (c == back) return;
    back = c;
    if (c < 0) { /* the desktop's own choice again, until a fill says otherwise */
        dark = -1;
        gtk_settings_reset_property(gtk_settings_get_default(), "gtk-application-prefer-dark-theme");
    }
    if (!css) {
        css = gtk_css_provider_new();
        gtk_style_context_add_provider_for_screen(gdk_screen_get_default(), GTK_STYLE_PROVIDER(css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    }
    char rule[200] = "";
    /* The canvases are the only widgets of class `view`. Labels take the text's colour from the window: not
       every theme has a dark form for `follow_dark` to ask for. */
    if (c >= 0) snprintf(rule, sizeof rule, "window.ail-app, window.ail-app .view { background-image: none; background-color: #%06x; }\nwindow.ail-app { color: %s; }", c, is_dark(c) ? "#eeeeec" : "#2e3436");
    gtk_css_provider_load_from_data(css, rule, -1, NULL);
    back_top();
    GHashTableIter it;
    gpointer v;
    if (gpus) g_hash_table_iter_init(&it, gpus);
    while (gpus && g_hash_table_iter_next(&it, NULL, &v)) if (((Gpu *)v)->child) back_window(((Gpu *)v)->child);
}

/* Makes the child once the canvas is on screen at its size, and tells the program. */
static gboolean gpu_open(gpointer data) {
    char *id = data;
    Gpu *g = gpu_of(id);
    GtkWidget *cv = g ? g_hash_table_lookup(by_id, id) : NULL;
    if (g && g->told) { g_free(id); return G_SOURCE_REMOVE; }
    gboolean ready = cv && gtk_widget_get_mapped(cv) && gtk_widget_get_allocated_width(cv) > 1;
    if (g && !ready && g->asked++ < 200) return G_SOURCE_CONTINUE;
    if (!g || !ready) {
        gpu_reply(id, 0, "nowindow");
        g_free(id);
        return G_SOURCE_REMOVE;
    }
    GdkWindow *parent = gtk_widget_get_window(cv);
    GdkWindowAttr at = { 0 };
    at.window_type = GDK_WINDOW_CHILD;
    at.wclass = GDK_INPUT_OUTPUT;
    at.width = g->w;
    at.height = g->h;
    g->told = TRUE;
    if (!g->child) {
        g->child = gdk_window_new(parent, &at, 0);
        if (!g->child || !gdk_window_ensure_native(g->child)) {
            gpu_reply(id, 0, "nowindow");
            g_free(id);
            return G_SOURCE_REMOVE;
        }
        cairo_region_t *nothing = cairo_region_create();
        gdk_window_input_shape_combine_region(g->child, nothing, 0, 0);
        cairo_region_destroy(nothing);
        if (back >= 0) back_window(g->child);
    } else if (gdk_window_get_parent(g->child) != parent) gdk_window_reparent(g->child, parent, 0, 0); /* it was set aside */
    gpu_place(g, cv);
    gdk_window_show(g->child);
    gdk_display_sync(gdk_display_get_default());
    gpu_overlay(g, cv);
    g->last = g_get_monotonic_time();
    char *text = g_strdup_printf("x11 %lu %d %s", (unsigned long)gdk_x11_window_get_xid(g->child), g->buf, gdk_display_get_name(gdk_display_get_default()));
    /* With the screen's density: a view drawn with fewer pixels than the screen has asks for its
     * overlay at that density (std.gfx3d.36). */
    Ev ev = ev_new("vsync");
    ev_str(&ev, "id", id);
    ev_float(&ev, "dx", 0);
    ev_str(&ev, "text", text);
    ev_float(&ev, "scale", gtk_widget_get_scale_factor(cv));
    ev_send(&ev);
    g_free(text);
    g_free(id);
    return G_SOURCE_REMOVE;
}

static void gpu_free(Gpu *g) {
    if (g->adopting) g_source_remove(g->adopting);
    if (g->child) gdk_window_destroy(g->child);
    munmap(g->map, g->bytes);
    g_free(g->id);
    g_free(g);
}

/* `{"t":"gpuwin",...}` with the fields of a `surface` line: the mapping is the overlay's. */
/* std.app.55: the smallest the window can be made, never more than the screen has room for. */
static void set_least(const JVal *z) {
    static int had_w = 320, had_h = 200;
    int w = z ? (int)jnum(z, "w") : 0, h = z ? (int)jnum(z, "h") : 0;
    GdkDisplay *d = gdk_display_get_default();
    GdkMonitor *m = gdk_display_get_primary_monitor(d);
    if (!m && gdk_display_get_n_monitors(d) > 0) m = gdk_display_get_monitor(d, 0);
    if (m) {
        GdkRectangle room;
        gdk_monitor_get_workarea(m, &room);
        w = MIN(w, room.width);
        h = MIN(h, room.height);
    }
    w = MAX(w, 320);
    h = MAX(h, 200);
    if (w == had_w && h == had_h) return;
    had_w = w;
    had_h = h;
    GdkGeometry g = { .min_width = w, .min_height = h };
    gtk_window_set_geometry_hints(GTK_WINDOW(window), NULL, &g, GDK_HINT_MIN_SIZE);
    int now_w, now_h;
    gtk_window_get_size(GTK_WINDOW(window), &now_w, &now_h);
    if (now_w < w || now_h < h) gtk_window_resize(GTK_WINDOW(window), MAX(now_w, w), MAX(now_h, h));
}

/* std.app.56: acted on when the app's wish changes, so leaving by the system's own means stands. */
static void set_fullscreen(gboolean on) {
    static gboolean was = FALSE;
    if (on == was) return;
    was = on;
    if (on) gtk_window_fullscreen(GTK_WINDOW(window));
    else gtk_window_unfullscreen(GTK_WINDOW(window));
}

static void gpu_attach(const JVal *obj) {
    const char *id = jstr(obj, "id"), *path = jstr(obj, "path");
    int w = (int)jnum(obj, "w"), h = (int)jnum(obj, "h"), stride = (int)jnum(obj, "stride"), offset = (int)jnum(obj, "offset");
    size_t bytes = (size_t)stride * h * 2 + offset;
    int fd = -1;
    void *p = MAP_FAILED;
    if (GDK_IS_X11_DISPLAY(gdk_display_get_default()) && w > 0 && h > 0 && stride >= w * 4 && offset >= 0 && (int)jnum(obj, "count") == 2)
        fd = open(path, O_RDWR | O_CLOEXEC);
    if (fd >= 0) {
        p = mmap(NULL, bytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        close(fd);
    }
    if (p == MAP_FAILED) { gpu_reply(id, 0, "nowindow"); return; }
    Gpu *g = g_new0(Gpu, 1);
    g->id = g_strdup(id);
    g->map = p; g->base = (guchar *)p + offset; g->bytes = bytes;
    g->w = w; g->h = h; g->stride = stride;
    g->scale = jnum(obj, "scale") > 0 ? jnum(obj, "scale") : 1;
    g->want = -1;
    /* A view that comes back at another size keeps its window, and with it the picture (ADR 1902). */
    Gpu *old = gpu_of(id);
    if (old) {
        g->child = old->child;
        old->child = NULL;
    }
    if (!gpus) gpus = g_hash_table_new_full(g_str_hash, g_str_equal, NULL, (GDestroyNotify)gpu_free);
    g_hash_table_replace(gpus, g->id, g);
    GtkWidget *cv = g_hash_table_lookup(by_id, id);
    if (cv) {
        if (jyes(obj, "focus")) gtk_widget_grab_focus(cv);
        int border = edge_tree ? 0 : 8;
        if (jyes(obj, "fit")) gtk_window_resize(GTK_WINDOW(window), w + 2 * border, h + 2 * border);
    }
    g_timeout_add(10, gpu_open, g_strdup(id));
}

/* The frame clock's next tick after a present: brings the overlay up to date and paces the next frame. */
static gboolean gpu_tick(GtkWidget *cv, GdkFrameClock *clock, gpointer data) {
    (void)clock;
    Gpu *g = gpu_of(data);
    if (!g || !g->child) return G_SOURCE_REMOVE;
    g->owed = FALSE;
    gpu_place(g, cv);
    if (g->stale) gpu_overlay(g, cv);
    pads_poll();
    gint64 now = g_get_monotonic_time();
    char text[64];
    snprintf(text, sizeof text, "w %u %d", g->gen, g->buf);
    gpu_reply(g->id, (now - g->last) / 1e6, text);
    g->last = now;
    return G_SOURCE_REMOVE;
}

static void gpu_presented(const JVal *obj) {
    const char *id = jstr(obj, "id");
    GtkWidget *cv = g_hash_table_lookup(by_id, id);
    Gpu *g = gpu_of(id);
    if (!g) return;
    g->owed = TRUE;
    if (cv && !g->adopting) gtk_widget_add_tick_callback(cv, gpu_tick, g_strdup(id), g_free);
}

/* A change of the tree's shape builds the controls anew (std.gfx3d.10). The program draws into the
 * child window, so it is set aside under the app's window before its canvas goes, and put into the new
 * canvas once that is on screen. */
static void gpu_set_aside(void) {
    if (!gpus) return;
    GHashTableIter it;
    gpointer v;
    g_hash_table_iter_init(&it, gpus);
    while (g_hash_table_iter_next(&it, NULL, &v)) {
        Gpu *g = v;
        if (!g->child) continue;
        gdk_window_hide(g->child);
        gdk_window_reparent(g->child, gtk_widget_get_window(window), 0, 0);
    }
}

static gboolean gpu_adopt(gpointer data) {
    Gpu *g = gpu_of(data);
    if (!g) return G_SOURCE_REMOVE;
    GtkWidget *cv = g_hash_table_lookup(by_id, g->id);
    if (cv && !(gtk_widget_get_mapped(cv) && gtk_widget_get_allocated_width(cv) > 1)) return G_SOURCE_CONTINUE;
    g->adopting = 0;
    /* Not in this tree: it waits, hidden, for a later one. */
    if (!cv) return G_SOURCE_REMOVE;
    GtkAllocation a;
    gtk_widget_get_allocation(cv, &a);
    if (gtk_widget_get_has_window(cv)) a.x = a.y = 0;
    gdk_window_reparent(g->child, gtk_widget_get_window(cv), a.x, a.y);
    gpu_place(g, cv);
    gdk_window_show(g->child);
    gpu_overlay(g, cv);
    if (g->owed) gtk_widget_add_tick_callback(cv, gpu_tick, g_strdup(g->id), g_free);
    return G_SOURCE_REMOVE;
}

static void gpu_put_back(void) {
    if (!gpus) return;
    GHashTableIter it;
    gpointer v;
    g_hash_table_iter_init(&it, gpus);
    while (g_hash_table_iter_next(&it, NULL, &v)) {
        Gpu *g = v;
        if (g->child && !g->adopting) g->adopting = g_timeout_add_full(G_PRIORITY_DEFAULT, 10, gpu_adopt, g_strdup(g->id), g_free);
    }
}

/* `{"t":"gpuask","id":I,"stamp":N}` (std.gfx3d.54): once the canvas has the ops stamped N, which may come
 * after this line, they are drawn into the overlay and the answer says which buffer holds them, so that
 * the program blends them over the frame they belong to. */
static void gpu_due(const char *id) {
    Gpu *g = gpu_of(id);
    GtkWidget *cv = g ? g_hash_table_lookup(by_id, id) : NULL;
    if (!g || !g->child || !cv || g->want < 0) return;
    /* The frame's ops end with a clear shade of no size whose color is the stamp. */
    Node *n = g_object_get_data(G_OBJECT(cv), "ail-node");
    int have = -1;
    for (int i = 0; n && i < n->nops; i++)
        if (n->ops[i].kind == O_SHADE && n->ops[i].w == 0 && n->ops[i].h == 0) have = n->ops[i].color;
    if (have != g->want) return;
    g->want = -1;
    if (g->stale) gpu_overlay(g, cv);
    char text[64];
    snprintf(text, sizeof text, "o %u %d", g->gen, g->buf);
    gpu_reply(g->id, 0, text);
}

static void gpu_asked(const JVal *obj) {
    Gpu *g = gpu_of(jstr(obj, "id"));
    if (!g) return;
    g->want = (int)jnum(obj, "stamp");
    gpu_due(g->id);
}

/* `{"t":"viewoff","id":I}` (std.gfx3d.35, std.gfx3d.37): takes away what lies under the canvas's ops. With
 * `"keep":true` the view comes back at another size: its picture stays until the lines that follow
 * replace it (ADR 1902). */
static void view_off(const JVal *obj) {
    const char *id = jstr(obj, "id");
    if (jflag(obj, "keep")) return;
    if (gpus) g_hash_table_remove(gpus, id);
    Surf *m = g_hash_table_lookup(surfs, id);
    if (m) {
        g_hash_table_remove(surfs, id);
        surf_free(m);
    }
    GtkWidget *cv = g_hash_table_lookup(by_id, id);
    if (cv) gtk_widget_queue_draw(cv);
}

/* `{"t":"text","id":I,"items":[...]}` (std.gfx.7): replaces the surface's text. */
static void surface_text(JVal *obj) {
    const char *id = jstr(obj, "id");
    if (!surf_texts) surf_texts = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, (GDestroyNotify)jfree);
    g_hash_table_replace(surf_texts, g_strdup(id), jtake(obj, "items"));
    GtkWidget *cv = g_hash_table_lookup(by_id, id);
    if (cv) gtk_widget_queue_draw(cv);
}

/* ---- Gamepads (std.gfx.11, ADR 0985) ---- */

/* Gamepads are read from evdev (/dev/input/event*, which needs the `input` group on most systems) and
 * polled with each drawn frame, as the macOS host does. A `pad` event goes to the program when a pad's
 * state changes; `text` is `buttons,lx,ly,rx,ry,lt,rt` (buttons as `pad_bit`, sticks -1...1 with right
 * and up positive, triggers 0...1), and empty once the pad is gone. */
#define MAX_PADS 4
typedef struct {
    int fd;
    char path[64];
    int buttons, hatx, haty;
    int ax[6], lo[6], hi[6];   /* ABS_X, ABS_Y, ABS_Z, ABS_RX, ABS_RY, ABS_RZ: value and range (hi == lo: absent) */
    gboolean trig_l, trig_r;   /* digital triggers (BTN_TL2, BTN_TR2) */
    gboolean rumbles;          /* opened for writing and has FF_RUMBLE */
    int effect;                /* the uploaded force-feedback effect, -1 before the first */
    char last[128];
} Pad;
static Pad pads[MAX_PADS];
static gboolean pads_ready = FALSE;
static gboolean pads_denied = FALSE; /* some /dev/input device could not be opened */
static guint pads_timer = 0;         /* std.app.59 */
static gint64 pads_scanned = 0;

#define BITS_LONG (8 * sizeof(unsigned long))
static gboolean test_bit(const unsigned long *a, int bit) { return (a[bit / BITS_LONG] >> (bit % BITS_LONG)) & 1; }

/* The `pad_bit` for an evdev button code (0 for one that has no place). */
static int pad_bit_of(int code) {
    switch (code) {
    case BTN_SOUTH: return 1;
    case BTN_EAST: return 2;
    case BTN_NORTH: return 4;
    case BTN_WEST: return 8;
    case BTN_TL: return 16;
    case BTN_TR: return 32;
    case BTN_SELECT: return 64;
    case BTN_START: return 128;
    case BTN_THUMBL: return 256;
    case BTN_THUMBR: return 512;
    case BTN_DPAD_UP: return 1024;
    case BTN_DPAD_DOWN: return 2048;
    case BTN_DPAD_LEFT: return 4096;
    case BTN_DPAD_RIGHT: return 8192;
    }
    return 0;
}

/* Sends the `pad` event of slot `i` with `text`. */
static void pad_say(int i, const char *text) {
    char id[8];
    snprintf(id, sizeof id, "%d", i);
    Ev ev = ev_new("pad");
    ev_str(&ev, "id", id);
    ev_str(&ev, "text", text);
    ev_send(&ev);
}

/* std.gfx.17: by the USB or Bluetooth vendor; the name for Xbox-like pads of other makers. */
static const char *pad_kind_of(int vendor, const char *name) {
    if (vendor == 0x054c) return "kind,playstation";
    if (vendor == 0x057e) return "kind,nintendo";
    if (vendor == 0x045e || strstr(name, "X-Box") || strstr(name, "Xbox")) return "kind,xbox";
    return "kind,other";
}

/* std.gfx.17: one uploaded effect a pad, replaced by the next. */
static void pad_rumble(int i, double low, double high, int ms) {
    if (!pads_ready || i < 0 || i >= MAX_PADS || pads[i].fd < 0 || !pads[i].rumbles) return;
    Pad *p = &pads[i];
    struct ff_effect e;
    memset(&e, 0, sizeof e);
    e.type = FF_RUMBLE;
    e.id = (short)p->effect;
    e.u.rumble.strong_magnitude = (__u16)(CLAMP(low, 0.0, 1.0) * 0xffff);
    e.u.rumble.weak_magnitude = (__u16)(CLAMP(high, 0.0, 1.0) * 0xffff);
    e.replay.length = (__u16)CLAMP(ms, 0, 0x7fff);
    if (ioctl(p->fd, EVIOCSFF, &e) < 0) return;
    p->effect = e.id;
    struct input_event play;
    memset(&play, 0, sizeof play);
    play.type = EV_FF;
    play.code = (__u16)e.id;
    play.value = ms > 0;
    if (write(p->fd, &play, sizeof play) < 0) p->rumbles = FALSE;
}

static void pad_close(int i) {
    if (pads[i].fd < 0) return;
    close(pads[i].fd);
    pads[i].fd = -1;
    if (pads[i].last[0]) {
        char id[8];
        snprintf(id, sizeof id, "%d", i);
        Ev ev = ev_new("pad");
        ev_str(&ev, "id", id);
        ev_str(&ev, "text", "");
        ev_send(&ev);
    }
    pads[i].last[0] = 0;
}

/* Opens `path` as a gamepad if it looks like one (a south button and a left stick); returns whether it did. */
static gboolean pad_open(const char *path, int slot) {
    gboolean writes = TRUE;
    int fd = open(path, O_RDWR | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) { writes = FALSE; fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC); }
    if (fd < 0) { if (errno == EACCES) pads_denied = TRUE; return FALSE; }
    unsigned long ev[EV_MAX / BITS_LONG + 1] = { 0 }, key[KEY_MAX / BITS_LONG + 1] = { 0 }, abs_[ABS_MAX / BITS_LONG + 1] = { 0 };
    if (ioctl(fd, EVIOCGBIT(0, sizeof ev), ev) < 0 || !test_bit(ev, EV_KEY) || !test_bit(ev, EV_ABS) ||
        ioctl(fd, EVIOCGBIT(EV_KEY, sizeof key), key) < 0 || !test_bit(key, BTN_SOUTH) ||
        ioctl(fd, EVIOCGBIT(EV_ABS, sizeof abs_), abs_) < 0 || !test_bit(abs_, ABS_X)) {
        close(fd);
        return FALSE;
    }
    Pad *p = &pads[slot];
    memset(p, 0, sizeof *p);
    p->fd = fd;
    snprintf(p->path, sizeof p->path, "%s", path);
    p->effect = -1;
    unsigned long ff[FF_MAX / BITS_LONG + 1] = { 0 };
    p->rumbles = writes && test_bit(ev, EV_FF) && ioctl(fd, EVIOCGBIT(EV_FF, sizeof ff), ff) >= 0 && test_bit(ff, FF_RUMBLE);
    /* std.gfx.17: the kind, before the first state. */
    struct input_id iid = { 0 };
    char name[128] = "";
    ioctl(fd, EVIOCGID, &iid);
    ioctl(fd, EVIOCGNAME(sizeof name - 1), name);
    pad_say(slot, pad_kind_of(iid.vendor, name));
    for (int a = 0; a < 6; a++) {
        struct input_absinfo ai;
        if (test_bit(abs_, a) && ioctl(fd, EVIOCGABS(a), &ai) == 0) { p->ax[a] = ai.value; p->lo[a] = ai.minimum; p->hi[a] = ai.maximum; }
    }
    struct input_absinfo hat;
    if (test_bit(abs_, ABS_HAT0X) && ioctl(fd, EVIOCGABS(ABS_HAT0X), &hat) == 0) p->hatx = hat.value;
    if (test_bit(abs_, ABS_HAT0Y) && ioctl(fd, EVIOCGABS(ABS_HAT0Y), &hat) == 0) p->haty = hat.value;
    unsigned long held[KEY_MAX / BITS_LONG + 1] = { 0 };
    if (ioctl(fd, EVIOCGKEY(sizeof held), held) == 0)
        for (int c = BTN_SOUTH; c <= BTN_DPAD_RIGHT; c++) if (test_bit(held, c)) p->buttons |= pad_bit_of(c);
    return TRUE;
}

static void pads_scan(void) {
    DIR *d = opendir("/dev/input");
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (strncmp(e->d_name, "event", 5)) continue;
        char path[64];
        snprintf(path, sizeof path, "/dev/input/%s", e->d_name);
        int free_slot = -1;
        gboolean have = FALSE;
        for (int i = 0; i < MAX_PADS; i++) {
            if (pads[i].fd >= 0 && !strcmp(pads[i].path, path)) have = TRUE;
            if (pads[i].fd < 0 && free_slot < 0) free_slot = i;
        }
        if (have || free_slot < 0) continue;
        pad_open(path, free_slot);
    }
    closedir(d);
    static gboolean said = FALSE;
    gboolean any = FALSE;
    for (int i = 0; i < MAX_PADS; i++) any = any || pads[i].fd >= 0;
    /* Keyboards and mice are refused too, so this is said only while the app asks for pads. */
    if (!said && !any && pads_denied && pads_timer) {
        said = TRUE;
        fprintf(stderr, "AIL App Host: cannot read /dev/input, so a gamepad would not be seen; add yourself to the `input` group and sign in again\n");
    }
}

static double axis_unit(const Pad *p, int a, gboolean signed_) {
    if (p->hi[a] <= p->lo[a]) return 0;
    double u = (double)(p->ax[a] - p->lo[a]) / (p->hi[a] - p->lo[a]);
    if (!signed_) return CLAMP(u, 0.0, 1.0);
    double v = CLAMP(u * 2 - 1, -1.0, 1.0);
    return fabs(v) < 0.08 ? 0 : v; /* a small dead zone: sticks rarely rest at exactly zero */
}

/* std.app.59: while the app asks, pads are read 60 times a second, surface or not. */
static gboolean pads_tick(gpointer d) { (void)d; pads_poll(); return G_SOURCE_CONTINUE; }

static void pads_asked(gboolean on) {
    if (on && !pads_timer) pads_timer = g_timeout_add(16, pads_tick, NULL);
    else if (!on && pads_timer) { g_source_remove(pads_timer); pads_timer = 0; }
}

static void pads_poll(void) {
    if (!pads_ready) {
        pads_ready = TRUE;
        for (int i = 0; i < MAX_PADS; i++) pads[i].fd = -1;
    }
    gint64 now = g_get_monotonic_time();
    if (now - pads_scanned > 2000000) { pads_scanned = now; pads_scan(); } /* a pad plugged in later */
    for (int i = 0; i < MAX_PADS; i++) {
        Pad *p = &pads[i];
        if (p->fd < 0) continue;
        struct input_event evs[32];
        for (;;) {
            ssize_t n = read(p->fd, evs, sizeof evs);
            if (n < 0 && errno == EINTR) continue;
            if (n <= 0) {
                if (n < 0 && errno != EAGAIN) pad_close(i);
                break;
            }
            for (size_t k = 0; k < (size_t)n / sizeof evs[0]; k++) {
                const struct input_event *e = &evs[k];
                if (e->type == EV_KEY) {
                    int bit = pad_bit_of(e->code);
                    if (bit) { if (e->value) p->buttons |= bit; else p->buttons &= ~bit; }
                    else if (e->code == BTN_TL2) p->trig_l = e->value != 0;
                    else if (e->code == BTN_TR2) p->trig_r = e->value != 0;
                } else if (e->type == EV_ABS) {
                    if (e->code <= ABS_RZ) p->ax[e->code] = e->value;
                    else if (e->code == ABS_HAT0X) p->hatx = e->value;
                    else if (e->code == ABS_HAT0Y) p->haty = e->value;
                }
            }
        }
        if (p->fd < 0) continue;
        int b = p->buttons | (p->hatx < 0 ? 4096 : 0) | (p->hatx > 0 ? 8192 : 0) | (p->haty < 0 ? 1024 : 0) | (p->haty > 0 ? 2048 : 0);
        double lt = p->hi[ABS_Z] > p->lo[ABS_Z] ? axis_unit(p, ABS_Z, FALSE) : (p->trig_l ? 1 : 0);
        double rt = p->hi[ABS_RZ] > p->lo[ABS_RZ] ? axis_unit(p, ABS_RZ, FALSE) : (p->trig_r ? 1 : 0);
        double v[6] = { axis_unit(p, ABS_X, TRUE), -axis_unit(p, ABS_Y, TRUE), axis_unit(p, ABS_RX, TRUE), -axis_unit(p, ABS_RY, TRUE), lt, rt };
        char num[6][G_ASCII_DTOSTR_BUF_SIZE], state[160];
        for (int k = 0; k < 6; k++) g_ascii_formatd(num[k], sizeof num[k], "%.3f", v[k] == 0 ? 0.0 : v[k]);
        snprintf(state, sizeof state, "%d,%s,%s,%s,%s,%s,%s", b, num[0], num[1], num[2], num[3], num[4], num[5]);
        if (!strcmp(state, p->last)) continue;
        snprintf(p->last, sizeof p->last, "%s", state);
        char id[8];
        snprintf(id, sizeof id, "%d", i);
        Ev ev = ev_new("pad");
        ev_str(&ev, "id", id);
        ev_str(&ev, "text", state);
        ev_send(&ev);
    }
}

/* ---- Native menu and chooser (std.app.18, std.app.22) ---- */

typedef struct { char *id, *chosen; } Popup;

static gboolean popup_finish(gpointer d) {
    Popup *p = d;
    Ev ev = ev_new("popup");
    ev_str(&ev, "id", p->id);
    ev_str(&ev, "text", p->chosen ? p->chosen : "");
    ev_send(&ev);
    g_free(p->id); g_free(p->chosen); g_free(p);
    return G_SOURCE_REMOVE;
}

static void popup_picked(GtkMenuItem *it, gpointer d) {
    Popup *p = d;
    g_free(p->chosen);
    const char *id = g_object_get_data(G_OBJECT(it), "ail-id");
    p->chosen = g_strdup(id ? id : gtk_menu_item_get_label(it));
}

/* The menu's selection is done before the item's own `activate` runs, so the answer waits for an idle turn. */
static void popup_done(GtkMenuShell *m, gpointer d) {
    (void)m;
    g_idle_add(popup_finish, d);
}

/* A key as `run` names it: `enter`, `f5` or the unshifted character. Empty for a bare modifier. */
static void key_text(guint kv, char out[16]) {
    const char *name = key_name(kv);
    if (name) { g_strlcpy(out, name, 16); return; }
    gunichar u = gdk_keyval_to_unicode(gdk_keyval_to_lower(kv));
    out[u ? g_unichar_to_utf8(u, out) : 0] = 0;
}

/* std.app.50: takes the modifiers off a shortcut (`cmd+shift+p`) and returns the key; `cmd` is Control here. */
static const char *shortcut_parts(const char *s, guint *mods_out) {
    static const struct { const char *name; guint mask; } M[] = {
        { "cmd+", GDK_CONTROL_MASK }, { "ctrl+", GDK_CONTROL_MASK }, { "alt+", GDK_MOD1_MASK }, { "shift+", GDK_SHIFT_MASK } };
    *mods_out = 0;
    for (int i = 0; i < 4; i++) {
        size_t n = strlen(M[i].name);
        if (!strncmp(s, M[i].name, n) && s[n]) { *mods_out |= M[i].mask; s += n; }
    }
    return s;
}

static guint shortcut_keyval(const char *key) {
    static const guint NAMED[] = { GDK_KEY_Return, GDK_KEY_Tab, GDK_KEY_BackSpace, GDK_KEY_Delete, GDK_KEY_Escape, GDK_KEY_Up,
        GDK_KEY_Down, GDK_KEY_Left, GDK_KEY_Right, GDK_KEY_Home, GDK_KEY_End, GDK_KEY_Page_Up, GDK_KEY_Page_Down, GDK_KEY_F1,
        GDK_KEY_F2, GDK_KEY_F3, GDK_KEY_F4, GDK_KEY_F5, GDK_KEY_F6, GDK_KEY_F7, GDK_KEY_F8, GDK_KEY_F9, GDK_KEY_F10, GDK_KEY_F11, GDK_KEY_F12 };
    for (size_t i = 0; i < G_N_ELEMENTS(NAMED); i++) if (!strcmp(key, key_name(NAMED[i]))) return NAMED[i];
    return g_utf8_validate(key, -1, NULL) ? gdk_unicode_to_keyval(g_utf8_get_char(key)) : 0;
}

/* One entry of a menu (std.app.18, std.app.50): a separator, a heading, or an item whose `activate` runs
   `cb`; the item holds its answer as `ail-id` and its shortcut as `ail-key`, shown beside the label. */
static GtkWidget *menu_entry(const JVal *e, GCallback cb, gpointer d) {
    const char *kind = jstr(e, "kind"), *label = jstr(e, "label"), *key = jstr(e, "key");
    if (!strcmp(kind, "separator")) return gtk_separator_menu_item_new();
    GtkWidget *mi;
    if (!strcmp(kind, "heading")) {
        mi = gtk_menu_item_new_with_label(label);
        gtk_widget_set_sensitive(mi, FALSE);
        return mi;
    }
    if (jflag(e, "checked")) {
        mi = gtk_check_menu_item_new_with_label(label);
        gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(mi), TRUE);
    } else {
        mi = gtk_menu_item_new_with_label(label);
    }
    g_object_set_data_full(G_OBJECT(mi), "ail-id", g_strdup(jstr(e, "id")), g_free);
    g_object_set_data_full(G_OBJECT(mi), "ail-key", g_strdup(key), g_free);
    JVal *en = jget(e, "enabled");
    gtk_widget_set_sensitive(mi, !en || en->num != 0);
    GtkWidget *text = gtk_bin_get_child(GTK_BIN(mi));
    if (*key && GTK_IS_ACCEL_LABEL(text)) {
        guint m;
        const char *k = shortcut_parts(key, &m);
        gtk_accel_label_set_accel(GTK_ACCEL_LABEL(text), shortcut_keyval(k), m);
    }
    g_signal_connect(mi, "activate", cb, d);
    return mi;
}

/* ---- The menu bar (std.app.50, ADR 1665) ---- */

/* The bar shows outside edge mode while the app has menus; its shortcuts work either way. */
static void menubar_sync(void) {
    GList *kids = gtk_container_get_children(GTK_CONTAINER(menubar));
    gtk_widget_set_visible(menubar, kids && !edge_mode);
    g_list_free(kids);
}

/* While a text field has the focus, the shortcuts of Cut, Copy, Paste and Select All act on it; Copy
   also on a label with a selection. `run` is FALSE to ask only, for a key the widget handles itself. */
static gboolean text_takes(const char *shortcut, gboolean run) {
    guint m;
    const char *k = shortcut_parts(shortcut, &m);
    if (m != GDK_CONTROL_MASK || strlen(k) != 1 || !strchr("xcva", *k)) return FALSE;
    GtkWidget *fw = gtk_window_get_focus(GTK_WINDOW(window));
    if (fw && GTK_IS_LABEL(fw) && *k == 'c' && gtk_label_get_selection_bounds(GTK_LABEL(fw), NULL, NULL)) {
        if (run) g_signal_emit_by_name(fw, "copy-clipboard");
        return TRUE;
    }
    if (!fw || !GTK_IS_EDITABLE(fw)) return FALSE;
    GtkEditable *ed = GTK_EDITABLE(fw);
    if (run) {
        if (*k == 'x') gtk_editable_cut_clipboard(ed);
        else if (*k == 'c') gtk_editable_copy_clipboard(ed);
        else if (*k == 'v') gtk_editable_paste_clipboard(ed);
        else gtk_editable_select_region(ed, 0, -1);
    }
    return TRUE;
}

static void bar_send(GtkWidget *mi) {
    Ev ev = ev_new("popup");
    ev_str(&ev, "id", "menubar");
    ev_str(&ev, "text", g_object_get_data(G_OBJECT(mi), "ail-id"));
    ev_send(&ev);
}

static void bar_picked(GtkMenuItem *it, gpointer d) {
    (void)d;
    static gboolean restoring = FALSE;
    if (restoring) return;
    if (GTK_IS_CHECK_MENU_ITEM(it)) { /* GTK cleared the mark; the app decides whether it goes */
        restoring = TRUE;
        gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(it), TRUE);
        restoring = FALSE;
    }
    if (!text_takes(g_object_get_data(G_OBJECT(it), "ail-key"), TRUE)) bar_send(GTK_WIDGET(it));
}

/* `{"t":"menus","menus":[{"title":T,"entries":[...]}]}`: the whole bar, each time it changes. */
static void show_menus(const JVal *obj) {
    GList *kids = gtk_container_get_children(GTK_CONTAINER(menubar));
    for (GList *k = kids; k; k = k->next) gtk_widget_destroy(k->data);
    g_list_free(kids);
    const JVal *menus = jget(obj, "menus");
    for (int i = 0; menus && menus->kind == J_ARR && i < menus->n; i++) {
        const JVal *m = menus->vals[i], *entries = jget(m, "entries");
        GtkWidget *top = gtk_menu_item_new_with_label(jstr(m, "title")), *menu = gtk_menu_new();
        for (int j = 0; entries && entries->kind == J_ARR && j < entries->n; j++)
            gtk_menu_shell_append(GTK_MENU_SHELL(menu), menu_entry(entries->vals[j], G_CALLBACK(bar_picked), NULL));
        gtk_menu_item_set_submenu(GTK_MENU_ITEM(top), menu);
        gtk_menu_shell_append(GTK_MENU_SHELL(menubar), top);
        gtk_widget_show_all(top);
    }
    menubar_sync();
}

/* Whether shortcut `s` is the key event: the key and the modifiers as they are; or the key without
   Shift (`ctrl+shift+/`); or a character that itself needs Shift (`ctrl++` where + is Shift and =). */
static gboolean shortcut_is(const char *s, const GdkEventKey *e, const char *plain, const char *typed) {
    guint want, have = e->state & gtk_accelerator_get_default_mod_mask();
    const char *k = shortcut_parts(s, &want);
    if (want == have && (!strcmp(k, typed) || !strcmp(k, plain))) return TRUE;
    return !k[1] && !g_ascii_isalnum(*k) && want == (have & ~GDK_SHIFT_MASK) && !strcmp(k, typed);
}

/* The window sees a key before the focused widget, so a menu's shortcut never also arrives as `key`. */
static gboolean on_shortcut(GtkWidget *w, GdkEventKey *e, gpointer d) {
    (void)w; (void)d;
    char typed[16], plain[16];
    guint base = e->keyval;
    gdk_keymap_translate_keyboard_state(gdk_keymap_get_for_display(gdk_display_get_default()), e->hardware_keycode,
                                        e->state & ~GDK_SHIFT_MASK, e->group, &base, NULL, NULL, NULL);
    key_text(e->keyval, typed);
    key_text(base, plain);
    if (!*typed) return FALSE;
    gboolean hit = FALSE;
    GList *tops = gtk_container_get_children(GTK_CONTAINER(menubar));
    for (GList *t = tops; t && !hit; t = t->next) {
        GtkWidget *menu = gtk_menu_item_get_submenu(GTK_MENU_ITEM(t->data));
        GList *items = menu ? gtk_container_get_children(GTK_CONTAINER(menu)) : NULL;
        for (GList *i = items; i && !hit; i = i->next) {
            const char *s = g_object_get_data(G_OBJECT(i->data), "ail-key");
            if (!s || !*s || !gtk_widget_get_sensitive(i->data) || !shortcut_is(s, e, plain, typed)) continue;
            if (text_takes(s, FALSE)) break;
            bar_send(i->data);
            hit = TRUE;
        }
        g_list_free(items);
    }
    g_list_free(tops);
    return hit;
}

/* ---- Files dropped on the window (std.app.51) ---- */

/* One `open` per file with the canvas under the pointer and the point in it; no `id` outside every canvas. */
static void on_drop(GtkWidget *w, GdkDragContext *ctx, gint x, gint y, GtkSelectionData *data, guint info, guint time, gpointer d) {
    (void)ctx; (void)info; (void)d;
    const char *id = "";
    int px = 0, py = 0;
    GHashTableIter it;
    gpointer v;
    g_hash_table_iter_init(&it, by_id);
    while (g_hash_table_iter_next(&it, NULL, &v)) {
        int cx, cy;
        if (!GTK_IS_DRAWING_AREA(v) || !gtk_widget_translate_coordinates(w, v, x, y, &cx, &cy)) continue;
        if (cx < 0 || cy < 0 || cx >= gtk_widget_get_allocated_width(v) || cy >= gtk_widget_get_allocated_height(v)) continue;
        id = cid(v); px = cx; py = cy;
    }
    gchar **uris = gtk_selection_data_get_uris(data);
    for (int i = 0; uris && uris[i]; i++) {
        char *path = g_filename_from_uri(uris[i], NULL, NULL);
        if (!path) continue; /* not a file on this computer */
        Ev ev = ev_new("open");
        ev_str(&ev, "id", id);
        ev_str(&ev, "text", path);
        ev_num(&ev, "x", px);
        ev_num(&ev, "y", py);
        ev_send(&ev);
        g_free(path);
    }
    g_strfreev(uris);
    gtk_window_present_with_time(GTK_WINDOW(window), time);
}

/* The view line's `drops`: the window takes files only while the app wants them. */
static void set_drops(gboolean on) {
    static gboolean now = FALSE;
    if (on == now) return;
    now = on;
    static const GtkTargetEntry FILES[] = { { (gchar *)"text/uri-list", 0, 0 } };
    if (on) gtk_drag_dest_set(window, GTK_DEST_DEFAULT_MOTION | GTK_DEST_DEFAULT_DROP, FILES, 1, GDK_ACTION_COPY);
    else gtk_drag_dest_unset(window);
}

/* std.app.18: a native menu at (x, y) of canvas `id`, answered with `popup` (`text` empty if dismissed). */
static void show_popup(const JVal *obj) {
    const char *id = jstr(obj, "id");
    JVal *items = jget(obj, "items");
    GtkWidget *cv = g_hash_table_lookup(by_id, id);
    Popup *p = g_new0(Popup, 1);
    p->id = g_strdup(id);
    JVal *entries = jget(obj, "entries");
    gboolean structured = entries && entries->kind == J_ARR && entries->n > 0;
    if (!cv || (!structured && (!items || items->kind != J_ARR || items->n == 0))) { popup_finish(p); return; }
    GtkWidget *menu = gtk_menu_new();
    if (!structured) {
        for (int i = 0; i < items->n; i++) {
            GtkWidget *mi = gtk_menu_item_new_with_label(items->vals[i]->kind == J_STR ? items->vals[i]->str : "");
            g_signal_connect(mi, "activate", G_CALLBACK(popup_picked), p);
            gtk_menu_shell_append(GTK_MENU_SHELL(menu), mi);
        }
    }
    /* std.app.18: entries with separators, headings, check marks and disabled items; the answer is the id. */
    for (int i = 0; structured && i < entries->n; i++)
        gtk_menu_shell_append(GTK_MENU_SHELL(menu), menu_entry(entries->vals[i], G_CALLBACK(popup_picked), p));
    gtk_widget_show_all(menu);
    g_signal_connect(menu, "selection-done", G_CALLBACK(popup_done), p);
    g_signal_connect(menu, "selection-done", G_CALLBACK(gtk_widget_destroy), NULL);
    GtkWidget *top = gtk_widget_get_toplevel(cv);
    gint tx = 0, ty = 0;
    gtk_widget_translate_coordinates(cv, top, (gint)jnum(obj, "x"), (gint)jnum(obj, "y"), &tx, &ty);
    GdkRectangle r = { tx, ty, 1, 1 };
    gtk_menu_popup_at_rect(GTK_MENU(menu), gtk_widget_get_window(top), &r, GDK_GRAVITY_NORTH_WEST, GDK_GRAVITY_NORTH_WEST, NULL);
}

static void pick_response(GtkDialog *dlg, gint resp, gpointer d) {
    char *id = d;
    char *path = resp == GTK_RESPONSE_ACCEPT ? gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dlg)) : NULL;
    Ev ev = ev_new("picked");
    ev_str(&ev, "id", id);
    ev_str(&ev, "text", path ? path : "");
    ev_send(&ev);
    g_free(path);
    g_free(id);
    gtk_widget_destroy(GTK_WIDGET(dlg));
}

/* std.app.22 (ADR 0971): a native open dialog for a file or a folder, answered with `picked`. */
/* std.app.47: a URL, or a file path, in its default app. */
static void open_target(const char *t) {
    if (!t || !*t) return;
    gchar *uri = t[0] == '/' ? g_filename_to_uri(t, NULL, NULL) : g_strdup(t);
    if (uri) g_app_info_launch_default_for_uri(uri, NULL, NULL);
    g_free(uri);
}

/* std.app.48: the file selected through org.freedesktop.FileManager1, else its folder opened. */
static void reveal_path(const char *p) {
    if (!p || !*p) return;
    gchar *uri = g_filename_to_uri(p, NULL, NULL);
    gboolean shown = FALSE;
    GDBusConnection *bus = uri ? g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, NULL) : NULL;
    if (bus) {
        const gchar *uris[] = {uri, NULL};
        GVariant *r = g_dbus_connection_call_sync(bus, "org.freedesktop.FileManager1", "/org/freedesktop/FileManager1",
            "org.freedesktop.FileManager1", "ShowItems", g_variant_new("(^ass)", uris, ""), NULL,
            G_DBUS_CALL_FLAGS_NONE, 2000, NULL, NULL);
        if (r) { shown = TRUE; g_variant_unref(r); }
        g_object_unref(bus);
    }
    if (!shown) {
        gchar *dir = g_path_get_dirname(p);
        open_target(dir);
        g_free(dir);
    }
    g_free(uri);
}

/* std.app.49: a logind "sleep:idle" inhibitor held while on; closing its fd lets the system sleep. */
static int awake_fd = -1;
static void keep_awake(gboolean on, const char *reason) {
    if (!on) {
        if (awake_fd >= 0) close(awake_fd);
        awake_fd = -1;
        return;
    }
    if (awake_fd >= 0) return;
    GDBusConnection *bus = g_bus_get_sync(G_BUS_TYPE_SYSTEM, NULL, NULL);
    if (!bus) return;
    GUnixFDList *fds = NULL;
    GVariant *r = g_dbus_connection_call_with_unix_fd_list_sync(bus, "org.freedesktop.login1", "/org/freedesktop/login1",
        "org.freedesktop.login1.Manager", "Inhibit",
        g_variant_new("(ssss)", "sleep:idle", app_name ? app_name : "AIL app", reason && *reason ? reason : "AIL app", "block"),
        G_VARIANT_TYPE("(h)"), G_DBUS_CALL_FLAGS_NONE, 2000, NULL, &fds, NULL, NULL);
    if (r && fds) {
        gint32 h = 0;
        g_variant_get(r, "(h)", &h);
        awake_fd = g_unix_fd_list_get(fds, h, NULL);
    }
    if (r) g_variant_unref(r);
    if (fds) g_object_unref(fds);
    g_object_unref(bus);
}

static void show_pick(const JVal *obj) {
    gboolean folders = jflag(obj, "folders");
    const char *prompt = jstr(obj, "prompt"), *start = jstr(obj, "start");
    GtkWidget *dlg = gtk_file_chooser_dialog_new(*prompt ? prompt : (folders ? "Choose a folder" : "Choose a file"), GTK_WINDOW(window),
        folders ? GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER : GTK_FILE_CHOOSER_ACTION_OPEN,
        "_Cancel", GTK_RESPONSE_CANCEL, "_Choose", GTK_RESPONSE_ACCEPT, NULL);
    if (*start) gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(dlg), start);
    /* `types` (ADR 1625): only files with these extensions, matched in either case. */
    JVal *types = jget(obj, "types");
    if (!folders && types && types->kind == J_ARR && types->n > 0) {
        GtkFileFilter *f = gtk_file_filter_new();
        GString *name = g_string_new("");
        for (int i = 0; i < types->n; i++) {
            const JVal *t = types->vals[i];
            if (!t || t->kind != J_STR || !*t->str) continue;
            gchar *lo = g_ascii_strdown(t->str, -1), *up = g_ascii_strup(t->str, -1);
            gchar *pl = g_strconcat("*.", lo, NULL), *pu = g_strconcat("*.", up, NULL);
            gtk_file_filter_add_pattern(f, pl);
            gtk_file_filter_add_pattern(f, pu);
            g_string_append_printf(name, "%s%s", name->len ? ", " : "", pl);
            g_free(lo); g_free(up); g_free(pl); g_free(pu);
        }
        gtk_file_filter_set_name(f, name->str);
        g_string_free(name, TRUE);
        gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(dlg), f);
    }
    g_signal_connect(dlg, "response", G_CALLBACK(pick_response), g_strdup(jstr(obj, "id")));
    gtk_window_set_modal(GTK_WINDOW(dlg), TRUE);
    gtk_widget_show(dlg);
}

/* `AIL_APP_SHOT=FILE.png` (kksimp/ail#1752): once the app has been idle (no protocol line and no draw) for
   a moment, the window is written to FILE as a PNG; with `AIL_APP_SHOT_EXIT=1` the host then exits. */
static guint shot_timer = 0;

static gboolean shot_now(gpointer d) {
    (void)d;
    shot_timer = 0;
    const char *path = g_getenv("AIL_APP_SHOT");
    if (!path || !*path || !gtk_widget_get_realized(window)) return G_SOURCE_REMOVE;
    GtkWidget *what = csd_bar ? root : window; /* with client-side decorations, the content without the shadow */
    int sf = gtk_widget_get_scale_factor(what), w = gtk_widget_get_allocated_width(what), h = gtk_widget_get_allocated_height(what);
    cairo_surface_t *img = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w * sf, h * sf);
    cairo_surface_set_device_scale(img, sf, sf);
    cairo_t *cr = cairo_create(img);
    shooting = TRUE;
    gtk_widget_draw(what, cr);
    shooting = FALSE;
    cairo_destroy(cr);
    cairo_status_t st = cairo_surface_write_to_png(img, path);
    cairo_surface_destroy(img);
    if (st != CAIRO_STATUS_SUCCESS) fprintf(stderr, "AIL App Host: cannot write %s\n", path);
    const char *ex = g_getenv("AIL_APP_SHOT_EXIT");
    if ((ex && !strcmp(ex, "1")) || st != CAIRO_STATUS_SUCCESS) gtk_main_quit();
    return G_SOURCE_REMOVE;
}

static void shot_arm(void) {
    if (shooting) return;
    const char *path = g_getenv("AIL_APP_SHOT");
    if (!path || !*path) return;
    if (shot_timer) g_source_remove(shot_timer);
    shot_timer = g_timeout_add(400, shot_now, NULL);
}

/* ---- Reading views from standard input (std.app.7) ---- */

static gboolean first_view = TRUE, started = FALSE, size_seen = FALSE, size_from_env = FALSE;

/* std.app.40: a `presented` event once the window has painted a frame that holds a `view` line. `view_seq`
   counts the view lines; views that arrive before one paint share its event, which carries the last. */
static long view_seq = 0, paint_seq = 0;
static gulong paint_hook = 0;
static void send_presented(long frame) {
    Ev e = ev_new("presented");
    ev_int(&e, "frame", frame);
    ev_float(&e, "at", g_get_monotonic_time() / 1000.0); /* milliseconds on the host's monotonic clock */
    ev_send(&e);
}
static void on_after_paint(GdkFrameClock *fc, gpointer d) {
    (void)d;
    g_signal_handler_disconnect(fc, paint_hook);
    paint_hook = 0;
    send_presented(paint_seq);
}
static gboolean presented_idle(gpointer d) { send_presented((long)GPOINTER_TO_SIZE(d)); return G_SOURCE_REMOVE; }
static void arm_presented(void) {
    paint_seq = ++view_seq;
    GdkFrameClock *fc = gtk_widget_get_realized(window) ? gtk_widget_get_frame_clock(window) : NULL;
    if (!fc) { g_idle_add(presented_idle, GSIZE_TO_POINTER((gsize)paint_seq)); return; }
    if (!paint_hook) paint_hook = g_signal_connect(fc, "after-paint", G_CALLBACK(on_after_paint), NULL);
    gtk_widget_queue_draw(window);
}

/* std.app.45: system notifications go through `notify-send` (libnotify), which talks to the desktop's
   notification daemon; with no notify-send the host can't post and says so in `start`. */
static gboolean can_notify(void) {
    gchar *p = g_find_program_in_path("notify-send");
    gboolean ok = p != NULL;
    g_free(p);
    return ok;
}

static void post_notification(const char *title, const char *body) {
    gchar *prog = g_find_program_in_path("notify-send");
    if (!prog) return;
    const char *name = g_get_application_name();
    gchar *argv[] = { prog, "-a", (gchar *)(name ? name : "AIL"), (gchar *)title, (gchar *)body, NULL };
    g_spawn_async(NULL, argv, NULL, G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL, NULL, NULL, NULL, NULL);
    g_free(prog);
}

static void handle_line(const char *line) {
    const char *p = line;
    JVal *obj = jparse(&p);
    if (!obj || obj->kind != J_OBJ) { jfree(obj); return; }
    const char *t = jstr(obj, "t");
    if (strcmp(t, "view") && strcmp(t, "measure") && strcmp(t, "menus") && strcmp(t, "rumble")) show_window(FALSE);
    if (!strcmp(t, "measure")) {
        answer_measure(jget(obj, "runs"));
    } else if (!strcmp(t, "clipboard")) {
        /* std.app.26 (ADR 0982): the app puts text on the system clipboard. */
        gtk_clipboard_set_text(gtk_clipboard_get(GDK_SELECTION_CLIPBOARD), jstr(obj, "text"), -1);
    } else if (!strcmp(t, "open")) {
        open_target(jstr(obj, "url"));
    } else if (!strcmp(t, "reveal")) {
        reveal_path(jstr(obj, "path"));
    } else if (!strcmp(t, "awake")) {
        keep_awake(jflag(obj, "on"), jstr(obj, "reason"));
    } else if (!strcmp(t, "notify")) {
        /* std.app.45: a system notification; `notify_ask` needs nothing here. */
        post_notification(jstr(obj, "title"), jstr(obj, "body"));
    } else if (!strcmp(t, "drag") || !strcmp(t, "zoom")) {
        /* std.app.25: the app's own strip moves the window (a press began it) or toggles maximise. */
        if (edge_mode && !strcmp(t, "zoom")) toggle_max();
        else if (edge_mode && last_press.valid) {
            last_press.valid = FALSE;
            gtk_window_begin_move_drag(GTK_WINDOW(window), (gint)last_press.button, (gint)last_press.x_root, (gint)last_press.y_root, last_press.time);
        }
    } else if (!strcmp(t, "pick")) {
        show_pick(obj);
    } else if (!strcmp(t, "menus")) {
        show_menus(obj);
    } else if (!strcmp(t, "popup")) {
        show_popup(obj);
    } else if (!strcmp(t, "surface")) {
        surface_attach(obj);
    } else if (!strcmp(t, "rumble")) {
        /* std.gfx.17 */
        pad_rumble((int)jnum(obj, "pad"), jnum(obj, "low"), jnum(obj, "high"), (int)jnum(obj, "ms"));
    } else if (!strcmp(t, "present")) {
        surface_present(obj);
    } else if (!strcmp(t, "text")) {
        surface_text(obj);
    } else if (!strcmp(t, "viewoff")) {
        view_off(obj);
    } else if (!strcmp(t, "gpuwin")) {
        gpu_attach(obj);
    } else if (!strcmp(t, "gpupresented")) {
        gpu_presented(obj);
    } else if (!strcmp(t, "gpuask")) {
        gpu_asked(obj);
    } else if (!strcmp(t, "view")) {
        if (first_view) {
            first_view = FALSE;
            if ((int)jnum(obj, "v") != 1) {
                fprintf(stderr, "AIL App Host: the program speaks another protocol version\n");
                jfree(obj);
                gtk_main_quit();
                return;
            }
        }
        JVal *title = jget(obj, "title");
        hover_on = jflag(obj, "hover");
        gboolean hold_now = jflag(obj, "hold"); /* std.app.58 */
        pads_asked(jflag(obj, "pads")); /* std.app.59 */
        set_drops(jflag(obj, "drops"));
        if (!size_seen) { /* the app's requested size, first view only; AIL_APP_SIZE wins */
            size_seen = TRUE;
            JVal *z = jget(obj, "size");
            int zw = z ? (int)jnum(z, "w") : 0, zh = z ? (int)jnum(z, "h") : 0;
            if (!size_from_env && zw >= 320 && zh >= 200 && zw <= 16384 && zh <= 16384) gtk_window_resize(GTK_WINDOW(window), zw, zh);
        }
        set_least(jget(obj, "min"));
        {
            JVal *b = jget(obj, "background");
            set_back(b && b->kind == J_NUM ? (int)b->num & 0xffffff : -1);
        }
        set_fullscreen(jflag(obj, "fullscreen"));
        Node *tree = decode_node(jget(obj, "tree"));
        show_view(title && title->kind == J_STR && *title->str ? title->str : app_name ? app_name : "AIL", jstr(obj, "focus"), tree, jflag(obj, "edge"));
        arm_presented();
        hold_asked(hold_now);
        if (!started) {
            started = TRUE;
            { Ev se = ev_new("start"); ev_screen(&se); ev_insets(&se); ev_menu_bar(&se); ev_num(&se, "sans_line", sans_line_height(gtk_widget_get_pango_context(window))); ev_bool(&se, "notify", can_notify()); ev_send(&se); }
            send_appearance();
            watch_appearance();
        }
    }
    jfree(obj);
    if (!first_view) shot_arm();
}

/* One line per main-loop pass, from a watch that sits just below GDK_PRIORITY_REDRAW: a
   stream of view lines no longer starves drawing (#2077). The frame clock paints when its
   frame is due, and lines keep being applied in between. A line already in the channel's
   buffer needs `more_stdin`: GLib's watch only sees the buffer after a poll that something else
   ended, and then every event of a higher priority goes first. The app waits for `measured`,
   so a `measure` that came in one read with the view before it froze both for good. */
static gboolean on_stdin(GIOChannel *ch, GIOCondition cond, gpointer d);
static guint more_id;
static gboolean more_stdin(gpointer ch) {
    more_id = 0;
    if (g_io_channel_get_buffer_condition(ch) & G_IO_IN) on_stdin(ch, G_IO_IN, NULL);
    return G_SOURCE_REMOVE;
}
static gboolean on_stdin(GIOChannel *ch, GIOCondition cond, gpointer d) {
    (void)d; (void)cond;
    gchar *line = NULL;
    gsize len;
    GIOStatus st = g_io_channel_read_line(ch, &line, &len, NULL, NULL);
    if (st == G_IO_STATUS_NORMAL) {
        if (!more_id) more_id = g_idle_add_full(GDK_PRIORITY_REDRAW + 1, more_stdin, ch, NULL);
        handle_line(line);
        g_free(line);
        return TRUE;
    }
    if (st == G_IO_STATUS_AGAIN) return TRUE;
    g_free(line);
    gtk_main_quit();
    return FALSE;
}

static gboolean on_delete(GtkWidget *w, GdkEvent *e, gpointer d) {
    (void)w; (void)e; (void)d;
    send_simple("close");
    return FALSE;
}

/* The window opens with the first `view` line, which decides its decorations (kksimp/ail#2303), or with
   any other line that needs it, or after 3 s with none. */
static gboolean window_shown = FALSE;
static void show_window(gboolean want_csd) {
    if (window_shown) return;
    window_shown = TRUE;
    if (want_csd) use_csd();
    gtk_widget_show(window);
    if (back >= 0) back_top();
}
static gboolean show_late(gpointer d) { (void)d; show_window(FALSE); return G_SOURCE_REMOVE; }

/* kksimp/ail#2334: AIL_APP_NAME is the app's name for the window list, the dock and the taskbar:
   the WM_CLASS and Wayland app id, and the title until the app sends its own. */
static void name_app(void) {
    const char *n = g_getenv("AIL_APP_NAME");
    if (!n || !*n || !g_utf8_validate(n, -1, NULL)) return;
    app_name = n;
    GString *id = g_string_new(NULL); /* the program name: lower case, letters, digits and '-' */
    for (const char *c = n; *c; c++) {
        if (g_ascii_isalnum(*c)) g_string_append_c(id, g_ascii_tolower(*c));
        else if (id->len && id->str[id->len - 1] != '-') g_string_append_c(id, '-');
    }
    while (id->len && id->str[id->len - 1] == '-') g_string_truncate(id, id->len - 1);
    if (id->len) g_set_prgname(id->str);
    g_string_free(id, TRUE);
    g_set_application_name(n);
}

int main(int argc, char **argv) {
    name_app();
    gtk_init(&argc, &argv);
    if (app_name) gdk_set_program_class(app_name); /* after gtk_init, which sets its own */
    webfonts = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
    bitmaps = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, (GDestroyNotify)cairo_surface_destroy);
    reduced = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, (GDestroyNotify)cairo_surface_destroy);
    fonts_init();
    pics = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, unref_pic);
    reported = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
    field_text = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
    last_sent = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
    by_id = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    keys_down = g_hash_table_new(g_direct_hash, g_direct_equal);
    surfs = g_hash_table_new(g_str_hash, g_str_equal);
    edits = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, (GDestroyNotify)g_ptr_array_unref);
    const char *dv = g_getenv("AIL_HOST_DEBUG");
    debug = dv && *dv;
    dbg = debug && strcmp(dv, "1") ? fopen(dv, "w") : stderr;
    if (!dbg) dbg = stderr;
    if (debug) setvbuf(dbg, NULL, _IOLBF, 0);

    window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(window), app_name ? app_name : "AIL");
    int win_w = 1000, win_h = 720;
    const char *sz = g_getenv("AIL_APP_SIZE"); /* WxH, in points (kksimp/ail#1752) */
    if (sz) {
        int sw, sh;
        if (sscanf(sz, "%dx%d", &sw, &sh) == 2 && sw >= 320 && sh >= 200 && sw <= 16384 && sh <= 16384) { win_w = sw; win_h = sh; size_from_env = TRUE; }
        else fprintf(stderr, "AIL App Host: AIL_APP_SIZE must be WIDTHxHEIGHT, at least 320x200; using 1000x720\n");
    }
    gtk_window_set_default_size(GTK_WINDOW(window), win_w, win_h);
    gtk_style_context_add_class(gtk_widget_get_style_context(window), "ail-app");
    const char *icon = g_getenv("AIL_APP_ICON"); /* a PNG; run.sh sets it for Garlic */
    if (icon && *icon) {
        /* X11 takes no icon that does not fit one request, so a large picture is shrunk first. */
        GdkPixbuf *small = gdk_pixbuf_new_from_file_at_size(icon, 256, 256, NULL);
        if (small) {
            gtk_window_set_icon(GTK_WINDOW(window), small);
            g_object_unref(small);
        }
    }
    GdkGeometry g = { .min_width = 320, .min_height = 200 };
    gtk_window_set_geometry_hints(GTK_WINDOW(window), NULL, &g, GDK_HINT_MIN_SIZE);
    g_signal_connect(window, "delete-event", G_CALLBACK(on_delete), NULL);
    g_signal_connect(window, "notify::is-active", G_CALLBACK(hold_active), NULL); /* std.app.58 */
    g_signal_connect(window, "notify::scale-factor", G_CALLBACK(scale_changed), NULL);
    g_signal_connect(window, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    build_edge_chrome();
    g_signal_connect(window, "key-press-event", G_CALLBACK(on_shortcut), NULL);
    g_signal_connect(window, "drag-data-received", G_CALLBACK(on_drop), NULL);
    g_timeout_add(3000, show_late, NULL);

    GIOChannel *in = g_io_channel_unix_new(0);
    g_io_channel_set_encoding(in, NULL, NULL);
    g_io_channel_set_flags(in, G_IO_FLAG_NONBLOCK, NULL);
    g_io_add_watch_full(in, GDK_PRIORITY_REDRAW + 1, G_IO_IN | G_IO_HUP | G_IO_ERR, on_stdin, NULL, NULL);
    gtk_main();
    return 0;
}
