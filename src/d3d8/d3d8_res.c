/* Textures, surfaces and buffers. The game locks a guest memory copy; GL work happens lazily on the
 * render thread (at bind or draw time), so a loader thread may create and fill resources. */
#include "d3d8.h"
#include "../mods/mods.h"

static Res *table[1 << 16];
static uint32_t next_slot = 1;

/* NULL for NULL, and for anything that is not a live resource object (a released texture the game
 * still has bound, say), which is logged once. */
Res *res_of(uint32_t obj) {
    if (!obj) return NULL;
    uint32_t slot = MEM32(obj + 4);
    Res *r = slot < (1u << 16) ? table[slot] : NULL;
    if (r && r->obj == obj) return r;
    static uint32_t warned;
    if (warned != obj) rt_log("D3D: %08X is not a live resource (slot %08X)", obj, slot), warned = obj;
    return NULL;
}

/* ---- formats ---- */
typedef struct { uint32_t fmt; int bpp, block; GLenum ifmt, gfmt, type; GLint swz[4]; } Fmt;
#define RGBA {GL_RED, GL_GREEN, GL_BLUE, GL_ALPHA}
#define RGB1 {GL_RED, GL_GREEN, GL_BLUE, GL_ONE}
static const Fmt fmts[] = {
#ifdef __ANDROID__
    /* ES 3.0 has no GL_UNSIGNED_SHORT_*_REV types: those four 16-bit formats are expanded to RGBA8 on the CPU
     * (es_row_rgba below), so their Fmt entry describes the expanded texture. GL_BGRA uploads need
     * GL_EXT_texture_format_BGRA8888 and are swapped on the CPU when the driver lacks it (es_bgra). */
    {FMT_A8R8G8B8, 4, 0, GL_RGBA8, GL_BGRA, GL_UNSIGNED_BYTE, RGBA},
    {FMT_X8R8G8B8, 4, 0, GL_RGBA8, GL_BGRA, GL_UNSIGNED_BYTE, RGB1},
    {FMT_R5G6B5, 2, 0, GL_RGB565, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, RGB1},
    {FMT_X1R5G5B5, 2, 0, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, RGB1},
    {FMT_A1R5G5B5, 2, 0, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, RGBA},
    {FMT_A4R4G4B4, 2, 0, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, RGBA},
    {FMT_X4R4G4B4, 2, 0, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, RGB1},
#else
    {FMT_A8R8G8B8, 4, 0, GL_RGBA8, GL_BGRA, GL_UNSIGNED_BYTE, RGBA},
    {FMT_X8R8G8B8, 4, 0, GL_RGBA8, GL_BGRA, GL_UNSIGNED_BYTE, RGB1},
    {FMT_R5G6B5, 2, 0, GL_RGB565, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, RGB1},
    {FMT_X1R5G5B5, 2, 0, GL_RGB5_A1, GL_BGRA, GL_UNSIGNED_SHORT_1_5_5_5_REV, RGB1},
    {FMT_A1R5G5B5, 2, 0, GL_RGB5_A1, GL_BGRA, GL_UNSIGNED_SHORT_1_5_5_5_REV, RGBA},
    {FMT_A4R4G4B4, 2, 0, GL_RGBA4, GL_BGRA, GL_UNSIGNED_SHORT_4_4_4_4_REV, RGBA},
    {FMT_X4R4G4B4, 2, 0, GL_RGBA4, GL_BGRA, GL_UNSIGNED_SHORT_4_4_4_4_REV, RGB1},
#endif
    {FMT_A8, 1, 0, GL_R8, GL_RED, GL_UNSIGNED_BYTE, {GL_ZERO, GL_ZERO, GL_ZERO, GL_RED}},
    {FMT_L8, 1, 0, GL_R8, GL_RED, GL_UNSIGNED_BYTE, {GL_RED, GL_RED, GL_RED, GL_ONE}},
    {FMT_A8L8, 2, 0, GL_RG8, GL_RG, GL_UNSIGNED_BYTE, {GL_RED, GL_RED, GL_RED, GL_GREEN}},
    {FMT_V8U8, 2, 0, GL_RG8_SNORM, GL_RG, GL_BYTE, {GL_RED, GL_GREEN, GL_ONE, GL_ONE}},
    {FMT_P8, 1, 0, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, RGBA},  /* expanded through the palette */
    {FMT_DXT1, 0, 8, 0x83F1, 0, 0, RGBA},
    {FMT_DXT2, 0, 16, 0x83F2, 0, 0, RGBA},
    {FMT_DXT3, 0, 16, 0x83F2, 0, 0, RGBA},
    {FMT_DXT4, 0, 16, 0x83F3, 0, 0, RGBA},
    {FMT_DXT5, 0, 16, 0x83F3, 0, 0, RGBA},
    {FMT_D16, 2, 0, GL_DEPTH24_STENCIL8, 0, 0, RGBA}, {FMT_D16_LOCKABLE, 2, 0, GL_DEPTH24_STENCIL8, 0, 0, RGBA},
    {FMT_D24S8, 4, 0, GL_DEPTH24_STENCIL8, 0, 0, RGBA}, {FMT_D24X8, 4, 0, GL_DEPTH24_STENCIL8, 0, 0, RGBA},
    {FMT_D24X4S4, 4, 0, GL_DEPTH24_STENCIL8, 0, 0, RGBA}, {FMT_D32, 4, 0, GL_DEPTH24_STENCIL8, 0, 0, RGBA},
    {FMT_D15S1, 2, 0, GL_DEPTH24_STENCIL8, 0, 0, RGBA},
};
static const Fmt *fmt_info(uint32_t f) {
    for (size_t i = 0; i < sizeof fmts / sizeof *fmts; i++)
        if (fmts[i].fmt == f) return &fmts[i];
    rt_fatal("unsupported D3D format %u (0x%08X)", f, f);
}
static int is_depth_fmt(uint32_t f) { return f >= FMT_D16_LOCKABLE && f <= FMT_D16; }

#ifdef __ANDROID__
/* ---- OpenGL ES 3.0 format conversion ---------------------------------------------------------------------
 * The guest formats ES 3.0 cannot hand to GL as they are get converted on the CPU, here instead of in every
 * caller: the four 16-bit packed formats (no *_REV types in ES), DXT levels when the driver has no
 * GL_EXT_texture_compression_s3tc, BGRA8 when it has no GL_EXT_texture_format_BGRA8888, and readbacks (ES
 * only guarantees GL_RGBA). */
static int es_expand16(uint32_t fmt) {
    return fmt == FMT_X1R5G5B5 || fmt == FMT_A1R5G5B5 || fmt == FMT_X4R4G4B4 || fmt == FMT_A4R4G4B4;
}
static int es_bgr(uint32_t fmt) { return fmt == FMT_A8R8G8B8 || fmt == FMT_X8R8G8B8; }
static int es_convert(uint32_t fmt) { return es_expand16(fmt) || (es_bgr(fmt) && !es_bgra); }

/* Guest pixels -> RGBA8, w pixels from s to d. */
static void es_row_rgba(uint32_t fmt, const uint8_t *s, uint8_t *d, uint32_t w) {
    if (es_bgr(fmt)) {
        for (uint32_t x = 0; x < w; x++, s += 4, d += 4) {
            d[0] = s[2]; d[1] = s[1]; d[2] = s[0]; d[3] = s[3];
        }
    } else if (fmt == FMT_X1R5G5B5 || fmt == FMT_A1R5G5B5) {
        for (uint32_t x = 0; x < w; x++, s += 2, d += 4) {
            uint32_t c = s[0] | (uint32_t)s[1] << 8;
            d[0] = (uint8_t)(((c >> 10) & 31) * 255 / 31);
            d[1] = (uint8_t)(((c >> 5) & 31) * 255 / 31);
            d[2] = (uint8_t)((c & 31) * 255 / 31);
            d[3] = fmt == FMT_A1R5G5B5 ? ((c & 0x8000) ? 255 : 0) : 255;
        }
    } else if (fmt == FMT_A4R4G4B4 || fmt == FMT_X4R4G4B4) {
        for (uint32_t x = 0; x < w; x++, s += 2, d += 4) {
            uint32_t c = s[0] | (uint32_t)s[1] << 8;
            d[0] = (uint8_t)(((c >> 8) & 15) * 17);
            d[1] = (uint8_t)(((c >> 4) & 15) * 17);
            d[2] = (uint8_t)((c & 15) * 17);
            d[3] = fmt == FMT_A4R4G4B4 ? (uint8_t)(((c >> 12) & 15) * 17) : 255;
        }
    }
}

/* RGBA8 rows -> guest pixels (readback in res_read_front and readback). */
static int es_packable(uint32_t fmt) { return es_bgr(fmt) || es_expand16(fmt) || fmt == FMT_R5G6B5; }
static void es_row_from_rgba(uint32_t fmt, const uint8_t *s, uint8_t *d, uint32_t w) {
    if (es_bgr(fmt)) {
        for (uint32_t x = 0; x < w; x++, s += 4, d += 4) {
            uint8_t r = s[0], g = s[1], b = s[2], a = s[3];
            d[0] = b; d[1] = g; d[2] = r; d[3] = a;
        }
    } else if (fmt == FMT_X1R5G5B5 || fmt == FMT_A1R5G5B5) {
        for (uint32_t x = 0; x < w; x++, s += 4, d += 2) {
            uint32_t c = (uint32_t)(s[0] >> 3) << 10 | (uint32_t)(s[1] >> 3) << 5 | (s[2] >> 3);
            if (fmt == FMT_A1R5G5B5 && s[3] >= 128) c |= 0x8000;
            d[0] = (uint8_t)c; d[1] = (uint8_t)(c >> 8);
        }
    } else if (fmt == FMT_A4R4G4B4 || fmt == FMT_X4R4G4B4) {
        for (uint32_t x = 0; x < w; x++, s += 4, d += 2) {
            uint32_t c = (uint32_t)(s[0] >> 4) << 8 | (uint32_t)(s[1] >> 4) << 4 | (s[2] >> 4);
            if (fmt == FMT_A4R4G4B4) c |= (uint32_t)(s[3] >> 4) << 12;
            d[0] = (uint8_t)c; d[1] = (uint8_t)(c >> 8);
        }
    } else if (fmt == FMT_R5G6B5) {
        for (uint32_t x = 0; x < w; x++, s += 4, d += 2) {
            uint32_t c = (uint32_t)(s[0] >> 3) << 11 | (uint32_t)(s[1] >> 2) << 5 | (s[2] >> 3);
            d[0] = (uint8_t)c; d[1] = (uint8_t)(c >> 8);
        }
    }
}

/* S3TC blocks -> RGBA8 (DXT1, DXT3, DXT5; DXT2/DXT4 decode as DXT3/DXT5, as desktop GL does when it does not
 * premultiply them). Rows are written top-down, the same order the compressed data has. */
static void dxt_decode(uint32_t fmt, uint32_t w, uint32_t h, const uint8_t *src, uint8_t *dst) {
    int dxt1 = fmt == FMT_DXT1, dxt5 = fmt == FMT_DXT4 || fmt == FMT_DXT5;
    uint32_t bw = (w + 3) / 4, bh = (h + 3) / 4, bs = dxt1 ? 8 : 16;
    for (uint32_t by = 0; by < bh; by++)
        for (uint32_t bx = 0; bx < bw; bx++) {
            const uint8_t *blk = src + ((size_t)by * bw + bx) * bs;
            uint8_t alpha[16];
            if (dxt1) memset(alpha, 255, sizeof alpha);
            else if (dxt5) {
                int a0 = blk[0], a1 = blk[1];
                uint8_t pal[8];
                pal[0] = (uint8_t)a0; pal[1] = (uint8_t)a1;
                if (a0 > a1) for (int k = 1; k <= 6; k++) pal[1 + k] = (uint8_t)(((7 - k) * a0 + k * a1) / 7);
                else { for (int k = 1; k <= 4; k++) pal[1 + k] = (uint8_t)(((5 - k) * a0 + k * a1) / 5); pal[6] = 0; pal[7] = 255; }
                uint64_t bits = 0;
                for (int k = 0; k < 6; k++) bits |= (uint64_t)blk[2 + k] << (8 * k);
                for (int k = 0; k < 16; k++) alpha[k] = pal[(bits >> (3 * k)) & 7];
            } else {
                for (int k = 0; k < 16; k++) alpha[k] = (uint8_t)(((blk[k / 2] >> (4 * (k & 1))) & 15) * 17);
            }
            const uint8_t *cb = blk + (dxt1 ? 0 : 8);
            uint32_t c0 = cb[0] | (uint32_t)cb[1] << 8, c1 = cb[2] | (uint32_t)cb[3] << 8;
            uint8_t col[4][3];
            for (int k = 0; k < 2; k++) {
                uint32_t c = k ? c1 : c0;
                col[k][0] = (uint8_t)(((c >> 11) & 31) * 255 / 31);
                col[k][1] = (uint8_t)(((c >> 5) & 63) * 255 / 63);
                col[k][2] = (uint8_t)((c & 31) * 255 / 31);
            }
            int four = !dxt1 || c0 > c1;
            if (four) {
                for (int k = 0; k < 3; k++) {
                    col[2][k] = (uint8_t)((2 * col[0][k] + col[1][k]) / 3);
                    col[3][k] = (uint8_t)((col[0][k] + 2 * col[1][k]) / 3);
                }
            } else {
                for (int k = 0; k < 3; k++) col[2][k] = (uint8_t)((col[0][k] + col[1][k]) / 2), col[3][k] = 0;
            }
            uint32_t ib = (uint32_t)cb[4] | (uint32_t)cb[5] << 8 | (uint32_t)cb[6] << 16 | (uint32_t)cb[7] << 24;
            for (int k = 0; k < 16; k++) {
                uint32_t x = bx * 4 + (k & 3), y = by * 4 + (k >> 2);
                if (x >= w || y >= h) continue;
                int idx = (ib >> (2 * k)) & 3;
                uint8_t *d = dst + ((size_t)y * w + x) * 4;
                d[0] = col[idx][0]; d[1] = col[idx][1]; d[2] = col[idx][2];
                d[3] = (idx == 3 && !four) ? 0 : alpha[k];
            }
        }
}

static uint8_t *es_alloc(uint32_t w, uint32_t h) {
    uint8_t *p = malloc((size_t)w * h * 4);
    if (!p) rt_fatal("out of memory converting a %ux%u texture on the CPU", w, h);
    return p;
}

/* Uploads a whole guest level as the texture ES 3.0 expects; 0 when the plain glTexSubImage2D/compressed call
 * is right (the caller makes it). */
static int es_upload_level(GLenum target, int level, uint32_t w, uint32_t h, uint32_t fmt, const uint8_t *src) {
    const Fmt *f = fmt_info(fmt);
    if (f->block) {
        if (es_s3tc) return 0;
        uint8_t *rgba = es_alloc(w, h);
        dxt_decode(fmt, w, h, src, rgba);
        glTexSubImage2D(target, level, 0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        free(rgba);
        return 1;
    }
    if (!es_convert(fmt)) return 0;
    uint8_t *rgba = es_alloc(w, h), *d = rgba;
    for (uint32_t y = 0; y < h; y++, d += (size_t)w * 4) es_row_rgba(fmt, src + (size_t)y * w * f->bpp, d, w);
    glTexSubImage2D(target, level, 0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    free(rgba);
    return 1;
}

/* A rectangle out of guest memory with its own row pitch (res_copy_rects into a render target). */
static int es_upload_rect(GLenum target, int level, uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t fmt,
                          const uint8_t *src, uint32_t src_w) {
    const Fmt *f = fmt_info(fmt);
    if (f->block || !es_convert(fmt)) return 0;
    uint8_t *rgba = es_alloc(w, h), *d = rgba;
    for (uint32_t row = 0; row < h; row++, d += (size_t)w * 4) es_row_rgba(fmt, src + (size_t)row * src_w * f->bpp, d, w);
    glTexSubImage2D(target, level, x, y, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    free(rgba);
    return 1;
}
#endif /* __ANDROID__ */

static void level_size(const Fmt *f, uint32_t w, uint32_t h, uint32_t *pitch, uint32_t *size) {
    if (f->block) {
        *pitch = (w + 3) / 4 * f->block;
        *size = *pitch * ((h + 3) / 4);
    } else {
        *pitch = w * f->bpp;
        *size = *pitch * h;
    }
}

/* ---- objects ---- */
static uint32_t vt_tex, vt_cube, vt_surf, vt_vb, vt_ib;

static Res *new_res(int kind, uint32_t vtable) {
    uint32_t slot = 0;
    for (uint32_t i = 0; i < (1u << 16) && !slot; i++) {
        uint32_t s = (next_slot + i) & 0xFFFF;
        if (s && !table[s]) slot = s;
    }
    if (!slot) rt_fatal("too many D3D resources");
    next_slot = slot + 1;
    Res *r = calloc(1, sizeof *r);
    r->kind = kind;
    r->refs = 1;
    r->obj = com_new(vtable, 16);
    MEM32(r->obj + 4) = slot;
    table[slot] = r;
    return r;
}

static void free_res(Res *r) {
    if (r->tex && !r->parent) glDeleteTextures(1, &r->tex);
    if (r->buf) glDeleteBuffers(1, &r->buf);
    if (r->mem) gfree(r->mem);
    for (int f = 0; f < 6; f++)
        for (int l = 0; l < 14; l++)
            if (r->surf[f][l]) free_res(res_of(r->surf[f][l]));
    table[MEM32(r->obj + 4)] = NULL;
    gfree(r->obj);
    free(r);
}

void res_addref(uint32_t obj) {
    Res *r = res_of(obj);
    if (!r) return;
    if (r->parent) r = r->parent;  /* a texture level shares its texture's count */
    r->refs++;
}
void res_release(uint32_t obj) {
    Res *r = res_of(obj);
    if (!r) return;
    if (r->parent) r = r->parent;
    /* ponytail: objects are freed at zero, but GL names deleted off the render thread would leak;
     * all game releases seen so far come from the render thread. */
    if (--r->refs == 0) free_res(r);
}

uint32_t res_surface(uint32_t w, uint32_t h, uint32_t fmt, int is_rt, int is_depth) {
    Res *r = new_res(RES_SURFACE, vt_surf);
    r->fmt = fmt;
    r->w = w;
    r->h = h;
    r->is_rt = is_rt;
    r->is_depth = is_depth || is_depth_fmt(fmt);
    level_size(fmt_info(fmt), w, h, &r->pitch, &r->size);
    if (!r->is_rt && !r->is_depth) r->mem = galloc(r->size);  /* image surfaces live in guest memory only */
    return r->obj;
}

uint32_t res_texture(uint32_t w, uint32_t h, uint32_t levels, uint32_t usage, uint32_t fmt, uint32_t pool, int cube) {
    Res *t = new_res(cube ? RES_CUBE : RES_TEXTURE, cube ? vt_cube : vt_tex);
    uint32_t max = 1;
    while ((w >> max) || (h >> max)) max++;
    if (!levels || levels > max) levels = max;
    if (levels > 14) levels = 14;
    *t = (Res){t->kind, t->obj, 1, fmt, usage, pool, w, h, levels};
    t->is_rt = usage & 1;
    t->is_depth = (usage & 2) || is_depth_fmt(fmt);
    const Fmt *f = fmt_info(fmt);
    for (int face = 0; face < (cube ? 6 : 1); face++)
        for (uint32_t l = 0; l < levels; l++) {
            Res *s = new_res(RES_SURFACE, vt_surf);
            s->fmt = fmt;
            s->w = w >> l ? w >> l : 1;
            s->h = h >> l ? h >> l : 1;
            s->parent = t;
            s->level = l;
            s->face = face;
            s->is_rt = t->is_rt;
            s->is_depth = t->is_depth;
            level_size(f, s->w, s->h, &s->pitch, &s->size);
            if (!s->is_rt && !s->is_depth) s->mem = galloc(s->size);
            t->surf[face][l] = s->obj;
        }
    return t->obj;
}

uint32_t res_buffer(int kind, uint32_t size, uint32_t usage, uint32_t fmt_or_fvf, uint32_t pool) {
    Res *b = new_res(kind, kind == RES_VB ? vt_vb : vt_ib);
    b->size = size;
    b->usage = usage;
    b->fmt = fmt_or_fvf;
    b->pool = pool;
    b->mem = galloc(size);
    b->dirty = 1;
    return b->obj;
}

/* ---- GL side ---- */

static GLenum face_target(Res *t, int face) {
    return t->kind == RES_CUBE ? GL_TEXTURE_CUBE_MAP_POSITIVE_X + face : GL_TEXTURE_2D;
}

/* Creates the GL texture of a texture or standalone surface, with every level allocated. */
static void gl_ensure(Res *t) {
    if (t->tex) return;
    const Fmt *f = fmt_info(t->fmt);
    GLenum target = t->kind == RES_CUBE ? GL_TEXTURE_CUBE_MAP : GL_TEXTURE_2D;
    glGenTextures(1, &t->tex);
    glBindTexture(target, t->tex);
    uint32_t levels = t->kind == RES_SURFACE ? 1 : t->levels;
    glTexParameteri(target, GL_TEXTURE_MAX_LEVEL, levels - 1);
    glTexParameteriv(target, GL_TEXTURE_SWIZZLE_RGBA, f->swz);
    for (int face = 0; face < (t->kind == RES_CUBE ? 6 : 1); face++)
        for (uint32_t l = 0; l < levels; l++) {
            uint32_t w = t->w >> l ? t->w >> l : 1, h = t->h >> l ? t->h >> l : 1, pitch, size;
            if (t->is_depth)
                glTexImage2D(face_target(t, face), l, GL_DEPTH24_STENCIL8, w, h, 0, GL_DEPTH_STENCIL,
                             GL_UNSIGNED_INT_24_8, NULL);
            else if (f->block) {
                level_size(f, w, h, &pitch, &size);
#ifdef __ANDROID__
                if (!es_s3tc)  /* no S3TC extension: the levels hold decoded RGBA8 (dxt_decode) */
                    glTexImage2D(face_target(t, face), l, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
                else
#endif
                glCompressedTexImage2D(face_target(t, face), l, f->ifmt, w, h, 0, size, NULL);
            } else {
#ifdef __ANDROID__
                /* Without GL_EXT_texture_format_BGRA8888, GL_BGRA is not a valid format even for an empty
                 * allocation: allocate RGBA8; upload_level and readback convert the guest bytes (es_bgr). */
                if (es_bgr(t->fmt) && !es_bgra)
                    glTexImage2D(face_target(t, face), l, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
                else
#endif
                glTexImage2D(face_target(t, face), l, f->ifmt, w, h, 0, f->gfmt, f->type, NULL);
            }
        }
}

static GLuint surface_tex(Res *s) { if (s->parent) { gl_ensure(s->parent); return s->parent->tex; } gl_ensure(s); return s->tex; }

/* ---- HD texture packs and texdump (src/mods) ----
 * A texture is identified by a hash of the pixels the game uploads, not by a name: the game reads .tex archives
 * by offset, so no name reaches this layer. texdump=1 writes every uploaded texture as texdump/<key>.png; a
 * pack holds the upscaled image under the same name, and it is swapped in here at its own resolution with a
 * generated mip chain. Nothing of the pack is game data: the player makes it from their own copy. */
static uint64_t tex_key(Res *s) {
    uint64_t h = 1469598103934665603ull;  /* FNV-1a */
    const uint8_t *p = GPTR(s->mem);
    for (uint32_t i = 0; i < s->size; i++) h = (h ^ p[i]) * 1099511628211ull;
    uint32_t desc[3] = {s->fmt, s->w, s->h};
    for (int i = 0; i < 3; i++) h = (h ^ desc[i]) * 1099511628211ull;
    if (s->fmt == FMT_P8) {  /* the same indices under another palette are another image */
        const uint32_t *pal = dev->palette[dev->cur_palette];
        for (int i = 0; i < 256; i++) h = (h ^ (pal ? pal[i] : 0u)) * 1099511628211ull;
    }
    return h;
}

/* One level of the guest copy as RGBA8, for texdump. NULL for what it cannot express (DXT, V8U8), which is
 * logged once: a pack can still replace those textures, it just cannot dump them. */
static uint8_t *level_rgba(Res *s) {
    if (!s->mem) return NULL;
    const uint8_t *p = GPTR(s->mem);
    uint32_t n = s->w * s->h;
    uint8_t *o = malloc((size_t)n * 4);
    if (!o) return NULL;
    switch (s->fmt) {
    case FMT_A8R8G8B8: case FMT_X8R8G8B8:  /* guest memory is B,G,R,A */
        for (uint32_t i = 0; i < n; i++) {
            o[4 * i] = p[4 * i + 2], o[4 * i + 1] = p[4 * i + 1], o[4 * i + 2] = p[4 * i];
            o[4 * i + 3] = s->fmt == FMT_X8R8G8B8 ? 255 : p[4 * i + 3];
        }
        return o;
    case FMT_R8G8B8:
        for (uint32_t i = 0; i < n; i++) {
            o[4 * i] = p[3 * i], o[4 * i + 1] = p[3 * i + 1], o[4 * i + 2] = p[3 * i + 2], o[4 * i + 3] = 255;
        }
        return o;
    case FMT_R5G6B5:
        for (uint32_t i = 0; i < n; i++) {
            uint16_t c = ((const uint16_t *)p)[i];
            o[4 * i] = (uint8_t)(((c >> 11) & 31) * 255 / 31), o[4 * i + 1] = (uint8_t)(((c >> 5) & 63) * 255 / 63);
            o[4 * i + 2] = (uint8_t)((c & 31) * 255 / 31), o[4 * i + 3] = 255;
        }
        return o;
    case FMT_X1R5G5B5: case FMT_A1R5G5B5: case FMT_X4R4G4B4: case FMT_A4R4G4B4: {
        int four = s->fmt == FMT_A4R4G4B4 || s->fmt == FMT_X4R4G4B4;
        for (uint32_t i = 0; i < n; i++) {
            uint16_t c = ((const uint16_t *)p)[i];
            if (four) {
                o[4 * i] = (uint8_t)(((c >> 8) & 15) * 17), o[4 * i + 1] = (uint8_t)(((c >> 4) & 15) * 17);
                o[4 * i + 2] = (uint8_t)((c & 15) * 17), o[4 * i + 3] = (uint8_t)(((c >> 12) & 15) * 17);
            } else {
                o[4 * i] = (uint8_t)(((c >> 10) & 31) * 255 / 31), o[4 * i + 1] = (uint8_t)(((c >> 5) & 31) * 255 / 31);
                o[4 * i + 2] = (uint8_t)((c & 31) * 255 / 31), o[4 * i + 3] = 255;
            }
        }
        return o;
    }
    case FMT_A8:
        for (uint32_t i = 0; i < n; i++) o[4 * i] = o[4 * i + 1] = o[4 * i + 2] = 0, o[4 * i + 3] = p[i];
        return o;
    case FMT_L8:
        for (uint32_t i = 0; i < n; i++) o[4 * i] = o[4 * i + 1] = o[4 * i + 2] = p[i], o[4 * i + 3] = 255;
        return o;
    case FMT_A8L8:
        for (uint32_t i = 0; i < n; i++) o[4 * i] = o[4 * i + 1] = o[4 * i + 2] = p[2 * i], o[4 * i + 3] = p[2 * i + 1];
        return o;
    case FMT_P8: {  /* PALETTEENTRY is R,G,B,alpha in memory: the same expansion upload_level does */
        const uint32_t *pal = dev->palette[dev->cur_palette];
        static const uint32_t none[256];
        if (!pal) pal = none;
        uint32_t has_alpha = 0;
        for (int i = 0; i < 256; i++) has_alpha |= pal[i] & 0xFF000000u;
        for (uint32_t i = 0; i < n; i++) {
            uint32_t c = pal[p[i]] | (has_alpha ? 0 : 0xFF000000u);
            o[4 * i] = (uint8_t)c, o[4 * i + 1] = (uint8_t)(c >> 8), o[4 * i + 2] = (uint8_t)(c >> 16), o[4 * i + 3] = (uint8_t)(c >> 24);
        }
        return o;
    }
    default:
        free(o);
        static uint32_t warned;
        if (warned != s->fmt) rt_log("texdump: format %08X cannot be dumped (a pack can still replace it)", s->fmt), warned = s->fmt;
        return NULL;
    }
}

/* Replaces a texture's GL copy with a pack's image: its own size, RGBA, and a full mip chain. */
static void upload_hd(Res *t, int w, int h, const unsigned char *rgba) {
    GLint ident[4] = {GL_RED, GL_GREEN, GL_BLUE, GL_ALPHA};
    glBindTexture(GL_TEXTURE_2D, t->tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_RGBA, ident);  /* a pack's pixels are RGBA already */
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    int levels = 1;
    while ((w >> levels || h >> levels) && levels < 14) levels++;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, levels - 1);
    glGenerateMipmap(GL_TEXTURE_2D);  /* so a bigger texture does not shimmer where the small one did not */
}

/* 1 when the texture was replaced by a pack (or is being dumped), so its guest copy must not be uploaded. */
static int hd_upload(Res *t) {
    if (t->kind != RES_TEXTURE || t->is_rt || t->is_depth || !t->levels) return 0;
    if (!mods_hd_enabled() && !mods_dumping()) return 0;
    Res *s0 = res_of(t->surf[0][0]);
    if (!s0 || !s0->mem || !s0->size) return 0;
    uint64_t key = tex_key(s0);
    if (mods_dumping()) {
        uint8_t *rgba = level_rgba(s0);
        if (rgba) { mods_dump_texture(key, s0->w, s0->h, s0->fmt, rgba); free(rgba); }
    }
    int w = 0, h = 0;
    unsigned char *hd = mods_hd_texture(key, &w, &h);
    if (!hd) return 0;
    upload_hd(t, w, h, hd);
    free(hd);
    t->hd = 1;
    for (uint32_t l = 0; l < t->levels; l++) {
        Res *s = res_of(t->surf[0][l]);
        if (s) s->dirty = 0;
    }
    return 1;
}

/* Uploads one level from its guest copy. */
static void upload_level(Res *t, Res *s) {
    const Fmt *f = fmt_info(s->fmt);
    GLenum target = face_target(t, s->face);
    glBindTexture(t->kind == RES_CUBE ? GL_TEXTURE_CUBE_MAP : GL_TEXTURE_2D, t->tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
#ifdef __ANDROID__
    if (es_upload_level(target, s->level, s->w, s->h, s->fmt, GPTR(s->mem))) { s->dirty = 0; return; }
#endif
    if (f->block) glCompressedTexSubImage2D(target, s->level, 0, 0, s->w, s->h, f->ifmt, s->size, GPTR(s->mem));
    else if (s->fmt == FMT_P8) {
        /* The indices through the current palette. PALETTEENTRY is R,G,B,flags in memory, and flags
         * is the alpha (D3DPTEXTURECAPS_ALPHAPALETTE, as on the GeForce-class cards the game was made
         * for); it used to be forced opaque, which turns any alpha-masked P8 texture into solid blocks
         * (issue #1, Heather's hair in the real-time cutscenes). A palette with no alpha set at all is
         * opaque, not invisible. */
        uint32_t *rgba = malloc(4u * s->w * s->h);
        const uint8_t *src = GPTR(s->mem);
        static const uint32_t none[256];
        const uint32_t *pal = dev->palette[dev->cur_palette] ? dev->palette[dev->cur_palette] : none;
        uint32_t has_alpha = 0;
        for (int i = 0; i < 256; i++) has_alpha |= pal[i] & 0xFF000000u;
        uint32_t opaque = has_alpha ? 0 : 0xFF000000u;
        for (uint32_t i = 0; i < s->w * s->h; i++) rgba[i] = pal[src[i]] | opaque;
        glTexSubImage2D(target, s->level, 0, 0, s->w, s->h, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        free(rgba);
    } else glTexSubImage2D(target, s->level, 0, 0, s->w, s->h, f->gfmt, f->type, GPTR(s->mem));
    s->dirty = 0;
}

void res_upload_dirty(Res *t) {
    gl_ensure(t);
    if (t->hd) { t->dirty = 0; return; }
    if (t->fmt == FMT_P8) {
        /* D3D resolves a paletted texture at draw time, with the palette then current: a GL copy
         * expanded under another palette, or one SetPaletteEntries has changed since, is redone. */
        uint32_t ver = dev->pal_version[dev->cur_palette];
        if (t->pal_idx != dev->cur_palette || t->pal_ver != ver) {
            t->pal_idx = dev->cur_palette;
            t->pal_ver = ver;
            t->dirty = 1;
            for (int face = 0; face < (t->kind == RES_CUBE ? 6 : 1); face++)
                for (uint32_t l = 0; l < t->levels; l++) res_of(t->surf[face][l])->dirty = 1;
        }
    }
    if (!t->dirty) return;
    if (hd_upload(t)) { t->dirty = 0; return; }
    t->dirty = 0;
    for (int face = 0; face < (t->kind == RES_CUBE ? 6 : 1); face++)
        for (uint32_t l = 0; l < t->levels; l++) {
            Res *s = res_of(t->surf[face][l]);
            if (s->dirty) upload_level(t, s);
        }
}

static void mark_dirty(Res *s) {
    s->dirty = 1;
    if (s->parent) s->parent->dirty = 1;
}

/* A depth surface smaller than the render target clips a GL framebuffer to their intersection, where D3D8
 * drivers drew the whole target: SH3 renders its scene into 512x512 with the 640x480 auto depth, which left
 * the bottom 32 rows black. Such a pass gets a depth texture as big as both instead.
 * ponytail: one spare, re-made when the size changes. */
static GLuint spare_depth(uint32_t w, uint32_t h) {
    static GLuint tex;
    static uint32_t sw, sh;
    if (!tex || sw != w || sh != h) {
        if (!tex) glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH24_STENCIL8, w, h, 0, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, NULL);
        sw = w;
        sh = h;
    }
    return tex;
}

void res_bind_targets(void) {
    Res *rt = res_of(dev->rt), *ds = res_of(dev->ds);
    GLuint depth = ds ? surface_tex(ds) : 0;
    int depth_level = ds ? ds->level : 0;
    if (ds && (ds->w < rt->w || ds->h < rt->h)) {
        depth = spare_depth(ds->w > rt->w ? ds->w : rt->w, ds->h > rt->h ? ds->h : rt->h);
        depth_level = 0;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, dev->fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, rt->parent ? face_target(rt->parent, rt->face) : GL_TEXTURE_2D,
                           surface_tex(rt), rt->level);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, depth, depth_level);
    GLenum st = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (st != GL_FRAMEBUFFER_COMPLETE) rt_log("framebuffer incomplete: %04X (rt %ux%u fmt %u)", st, rt->w, rt->h, rt->fmt);
}

/* Reads a render target back into the surface's guest copy, for locks of rendered images. */
static void readback(Res *s) {
    if (!s->mem) s->mem = galloc(s->size);
    GLuint fb;
    glGenFramebuffers(1, &fb);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fb);
    glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, surface_tex(s), s->level);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
#ifdef __ANDROID__
    /* ES 3.0 only guarantees an RGBA readback: the rows are packed to the guest format on the CPU. */
    uint8_t *rgba = es_alloc(s->w, s->h);
    glReadPixels(0, 0, s->w, s->h, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    if (es_packable(s->fmt)) {
        for (uint32_t y = 0; y < s->h; y++)
            es_row_from_rgba(s->fmt, rgba + (size_t)y * s->w * 4, GPTR(s->mem + y * s->pitch), s->w);
    } else {
        memset(GPTR(s->mem), 0, s->size);
        static uint32_t warned;
        if (warned != s->fmt) rt_log("readback: format %08X is not converted on OpenGL ES", s->fmt), warned = s->fmt;
    }
    free(rgba);
#else
    const Fmt *f = fmt_info(s->fmt);
    glReadPixels(0, 0, s->w, s->h, f->gfmt, f->type, GPTR(s->mem));
#endif
    glDeleteFramebuffers(1, &fb);
    glBindFramebuffer(GL_FRAMEBUFFER, dev->fbo);
}

/* The last presented frame. Direct3D's front buffer is what was last shown, not the back buffer the game has
 * already cleared for the next frame; the game uses it for the transition cross-fades and the save thumbnail. */
static GLuint front_tex, front_fbo;
static uint32_t front_w, front_h;

void res_snapshot_front(void) {  /* called by Present with the back buffer bound for reading */
    Res *bb = res_of(dev->backbuffer);
    if (!bb) return;
    if (!front_tex || front_w != bb->w || front_h != bb->h) {
        if (front_tex) { glDeleteTextures(1, &front_tex); glDeleteFramebuffers(1, &front_fbo); }
        front_w = bb->w;
        front_h = bb->h;
        glGenTextures(1, &front_tex);
        glBindTexture(GL_TEXTURE_2D, front_tex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, front_w, front_h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glGenFramebuffers(1, &front_fbo);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, front_fbo);
        glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, front_tex, 0);
    }
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, front_fbo);
    glBlitFramebuffer(0, 0, front_w, front_h, 0, 0, front_w, front_h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
}

/* GetFrontBuffer: the last presented image into an A8R8G8B8 image surface. */
uint32_t res_read_front(uint32_t dst_o) {
    Res *src = res_of(dev->backbuffer), *dst = res_of(dst_o);
    if (!dst || !dst->mem || dst->fmt != FMT_A8R8G8B8) return D3DERR_INVALIDCALL;
    GLuint fb;
    glGenFramebuffers(1, &fb);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fb);
    /* the presented frame when there is one, else the back buffer */
    glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                           front_tex && front_w == src->w && front_h == src->h ? front_tex : surface_tex(src), 0);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glPixelStorei(GL_PACK_ROW_LENGTH, dst->pitch / 4);
#ifdef __ANDROID__
    {
        int w = src->w < dst->w ? src->w : dst->w, h = src->h < dst->h ? src->h : dst->h;
        glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, GPTR(dst->mem));
        for (int y = 0; y < h; y++) {
            uint32_t row = dst->mem + y * dst->pitch;
            es_row_from_rgba(FMT_A8R8G8B8, GPTR(row), GPTR(row), w);
        }
    }
#else
    glReadPixels(0, 0, src->w < dst->w ? src->w : dst->w, src->h < dst->h ? src->h : dst->h, GL_BGRA,
                 GL_UNSIGNED_BYTE, GPTR(dst->mem));
#endif
    glPixelStorei(GL_PACK_ROW_LENGTH, 0);
    glDeleteFramebuffers(1, &fb);
    for (uint32_t i = 0; i < dst->size; i += 4) *(uint8_t *)GPTR(dst->mem + i + 3) = 0xFF;
    mark_dirty(dst);
    res_bind_targets();
    return 0;
}

uint32_t res_copy_rects(uint32_t src_o, uint32_t rects, uint32_t n, uint32_t dst_o, uint32_t points) {
    Res *src = res_of(src_o), *dst = res_of(dst_o);
    if (src->fmt != dst->fmt && !(src->is_rt && dst->is_rt)) return D3DERR_INVALIDCALL;
    int32_t whole[4] = {0, 0, (int32_t)src->w, (int32_t)src->h};
    if (!n) n = 1;
    for (uint32_t i = 0; i < n; i++) {
        const int32_t *r = rects ? (const int32_t *)GPTR(rects + 16 * i) : whole;  /* RECT l t r b */
        int32_t dx = points ? ((int32_t *)GPTR(points + 8 * i))[0] : r[0];
        int32_t dy = points ? ((int32_t *)GPTR(points + 8 * i))[1] : r[1];
        int w = r[2] - r[0], h = r[3] - r[1];
        if (src->is_rt && dst->is_rt) {  /* GPU to GPU */
            GLuint fb[2];
            glGenFramebuffers(2, fb);
            glBindFramebuffer(GL_READ_FRAMEBUFFER, fb[0]);
            glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, surface_tex(src), src->level);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fb[1]);
            glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, surface_tex(dst), dst->level);
            glDisable(GL_SCISSOR_TEST);
            glBlitFramebuffer(r[0], r[1], r[2], r[3], dx, dy, dx + w, dy + h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
            glDeleteFramebuffers(2, fb);
            res_bind_targets();
            continue;
        }
        if (src->is_rt) readback(src);
        const Fmt *f = fmt_info(src->fmt);
        if (dst->mem) {  /* row copies between guest copies */
            int bpp = f->block ? f->block : f->bpp, div = f->block ? 4 : 1;
            for (int y = 0; y < h / div; y++)
                memcpy(GPTR(dst->mem + (dy / div + y) * dst->pitch + dx / div * bpp),
                       GPTR(src->mem + (r[1] / div + y) * src->pitch + r[0] / div * bpp), w / div * bpp);
            mark_dirty(dst);
        } else {         /* guest copy into a render target */
            glBindTexture(GL_TEXTURE_2D, surface_tex(dst));
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
#ifdef __ANDROID__
            if (!es_upload_rect(GL_TEXTURE_2D, dst->level, dx, dy, w, h, src->fmt,
                                GPTR(src->mem + r[1] * src->pitch + r[0] * f->bpp), src->w)) {
#endif
            glPixelStorei(GL_UNPACK_ROW_LENGTH, src->w);
            glTexSubImage2D(GL_TEXTURE_2D, dst->level, dx, dy, w, h, f->gfmt, f->type,
                            GPTR(src->mem + r[1] * src->pitch + r[0] * f->bpp));
            glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
#ifdef __ANDROID__
            }
#endif
        }
    }
    return 0;
}

/* ---- COM methods ---- */

#define RES ((Res *)res_of(THIS))
METHOD(r_QueryInterface, 3) { return E_NOINTERFACE; }
METHOD(r_AddRef, 1) { res_addref(THIS); return RES->parent ? RES->parent->refs : RES->refs; }
METHOD(r_Release, 1) {
    Res *r = RES->parent ? RES->parent : RES;
    uint32_t left = r->refs - 1;
    res_release(THIS);
    return left;
}
METHOD(r_GetDevice, 2) { MEM32(ARG(1)) = dev->obj; return 0; }
METHOD(r_SetPrivateData, 5) { return 0; }
METHOD(r_GetPrivateData, 4) { return D3DERR_NOTAVAILABLE; }
METHOD(r_FreePrivateData, 2) { return 0; }
METHOD(r_SetPriority, 2) { return 0; }
METHOD(r_GetPriority, 1) { return 0; }
METHOD(r_PreLoad, 1) { return 0; }
METHOD(r_GetType, 1) {
    static const uint32_t type[] = {0, 3, 5, 1, 6, 7};
    return type[RES->kind];
}
METHOD(t_SetLOD, 2) { return 0; }
METHOD(t_GetLOD, 1) { return 0; }
METHOD(t_GetLevelCount, 1) { return RES->levels; }

static void surface_desc(Res *s, uint32_t d) {
    uint32_t usage = s->is_rt ? 1 : s->is_depth ? 2 : 0;
    uint32_t v[8] = {s->fmt, 1, usage, s->parent ? s->parent->pool : 0, s->size, 0, s->w, s->h};
    memcpy(GPTR(d), v, 32);
}
static Res *level_of(Res *t, int face, uint32_t l) { return l < t->levels ? res_of(t->surf[face][l]) : NULL; }

static uint32_t lock_surface(Res *s, uint32_t locked, uint32_t rect) {
    if (!s) return D3DERR_INVALIDCALL;
    if (!s->mem) readback(s);
    uint32_t off = 0;
    if (rect) {
        const int32_t *r = GPTR(rect);
        const Fmt *f = fmt_info(s->fmt);
        off = f->block ? r[1] / 4 * s->pitch + r[0] / 4 * f->block : r[1] * s->pitch + r[0] * f->bpp;
    }
    MEM32(locked) = s->pitch;
    MEM32(locked + 4) = s->mem + off;
    return 0;
}
static uint32_t unlock_surface(Res *s) {
    if (!s) return D3DERR_INVALIDCALL;
    if (s->parent || !s->is_rt) mark_dirty(s);
    else {  /* a locked render target: push the guest copy back */
        const Fmt *f = fmt_info(s->fmt);
        glBindTexture(GL_TEXTURE_2D, surface_tex(s));
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
#ifdef __ANDROID__
        if (!es_upload_level(GL_TEXTURE_2D, 0, s->w, s->h, s->fmt, GPTR(s->mem)))
#endif
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, s->w, s->h, f->gfmt, f->type, GPTR(s->mem));
    }
    return 0;
}

METHOD(t_GetLevelDesc, 3) { Res *s = level_of(RES, 0, ARG(1)); if (!s) return D3DERR_INVALIDCALL; surface_desc(s, ARG(2)); return 0; }
METHOD(t_GetSurfaceLevel, 3) {
    Res *s = level_of(RES, 0, ARG(1));
    if (!s) return D3DERR_INVALIDCALL;
    res_addref(s->obj);
    MEM32(ARG(2)) = s->obj;
    return 0;
}
METHOD(t_LockRect, 5) { return lock_surface(level_of(RES, 0, ARG(1)), ARG(2), ARG(3)); }
METHOD(t_UnlockRect, 2) { return unlock_surface(level_of(RES, 0, ARG(1))); }
METHOD(t_AddDirtyRect, 2) { RES->dirty = 1; return 0; }

METHOD(c_GetCubeMapSurface, 4) {
    Res *s = level_of(RES, ARG(1) % 6, ARG(2));
    if (!s) return D3DERR_INVALIDCALL;
    res_addref(s->obj);
    MEM32(ARG(3)) = s->obj;
    return 0;
}
METHOD(c_LockRect, 6) { return lock_surface(level_of(RES, ARG(1) % 6, ARG(2)), ARG(3), ARG(4)); }
METHOD(c_UnlockRect, 3) { return unlock_surface(level_of(RES, ARG(1) % 6, ARG(2))); }
METHOD(c_AddDirtyRect, 3) { RES->dirty = 1; return 0; }

METHOD(s_GetContainer, 3) {
    Res *p = RES->parent;
    if (!p) return E_NOINTERFACE;
    res_addref(p->obj);
    MEM32(ARG(2)) = p->obj;
    return 0;
}
METHOD(s_GetDesc, 2) { surface_desc(RES, ARG(1)); return 0; }
METHOD(s_LockRect, 4) { return lock_surface(RES, ARG(1), ARG(2)); }
METHOD(s_UnlockRect, 1) { return unlock_surface(RES); }

METHOD(b_Lock, 5) {
    Res *b = RES;
    MEM32(ARG(3)) = b->mem + (ARG(1) < b->size ? ARG(1) : 0);
    return 0;
}
METHOD(b_Unlock, 1) { RES->dirty = 1; return 0; }
METHOD(vb_GetDesc, 2) {
    Res *b = RES;
    uint32_t v[6] = {FMT_VERTEXDATA, 6, b->usage, b->pool, b->size, b->fmt};
    memcpy(GPTR(ARG(1)), v, 24);
    return 0;
}
METHOD(ib_GetDesc, 2) {
    Res *b = RES;
    uint32_t v[5] = {b->fmt, 7, b->usage, b->pool, b->size};
    memcpy(GPTR(ARG(1)), v, 20);
    return 0;
}

#define RESOURCE(i) \
    {i "::QueryInterface", r_QueryInterface}, {i "::AddRef", r_AddRef}, {i "::Release", r_Release}, \
    {i "::GetDevice", r_GetDevice}, {i "::SetPrivateData", r_SetPrivateData}, {i "::GetPrivateData", r_GetPrivateData}, \
    {i "::FreePrivateData", r_FreePrivateData}, {i "::SetPriority", r_SetPriority}, {i "::GetPriority", r_GetPriority}, \
    {i "::PreLoad", r_PreLoad}, {i "::GetType", r_GetType}
static const ComEntry tex_vt[] = {
    RESOURCE("IDirect3DTexture8"), {"IDirect3DTexture8::SetLOD", t_SetLOD}, {"IDirect3DTexture8::GetLOD", t_GetLOD},
    {"IDirect3DTexture8::GetLevelCount", t_GetLevelCount}, {"IDirect3DTexture8::GetLevelDesc", t_GetLevelDesc},
    {"IDirect3DTexture8::GetSurfaceLevel", t_GetSurfaceLevel}, {"IDirect3DTexture8::LockRect", t_LockRect},
    {"IDirect3DTexture8::UnlockRect", t_UnlockRect}, {"IDirect3DTexture8::AddDirtyRect", t_AddDirtyRect},
};
static const ComEntry cube_vt[] = {
    RESOURCE("IDirect3DCubeTexture8"), {"IDirect3DCubeTexture8::SetLOD", t_SetLOD},
    {"IDirect3DCubeTexture8::GetLOD", t_GetLOD}, {"IDirect3DCubeTexture8::GetLevelCount", t_GetLevelCount},
    {"IDirect3DCubeTexture8::GetLevelDesc", t_GetLevelDesc},
    {"IDirect3DCubeTexture8::GetCubeMapSurface", c_GetCubeMapSurface},
    {"IDirect3DCubeTexture8::LockRect", c_LockRect}, {"IDirect3DCubeTexture8::UnlockRect", c_UnlockRect},
    {"IDirect3DCubeTexture8::AddDirtyRect", c_AddDirtyRect},
};
static const ComEntry surf_vt[] = {
    {"IDirect3DSurface8::QueryInterface", r_QueryInterface}, {"IDirect3DSurface8::AddRef", r_AddRef},
    {"IDirect3DSurface8::Release", r_Release}, {"IDirect3DSurface8::GetDevice", r_GetDevice},
    {"IDirect3DSurface8::SetPrivateData", r_SetPrivateData}, {"IDirect3DSurface8::GetPrivateData", r_GetPrivateData},
    {"IDirect3DSurface8::FreePrivateData", r_FreePrivateData}, {"IDirect3DSurface8::GetContainer", s_GetContainer},
    {"IDirect3DSurface8::GetDesc", s_GetDesc}, {"IDirect3DSurface8::LockRect", s_LockRect},
    {"IDirect3DSurface8::UnlockRect", s_UnlockRect},
};
static const ComEntry vb_vt[] = {
    RESOURCE("IDirect3DVertexBuffer8"), {"IDirect3DVertexBuffer8::Lock", b_Lock},
    {"IDirect3DVertexBuffer8::Unlock", b_Unlock}, {"IDirect3DVertexBuffer8::GetDesc", vb_GetDesc},
};
static const ComEntry ib_vt[] = {
    RESOURCE("IDirect3DIndexBuffer8"), {"IDirect3DIndexBuffer8::Lock", b_Lock},
    {"IDirect3DIndexBuffer8::Unlock", b_Unlock}, {"IDirect3DIndexBuffer8::GetDesc", ib_GetDesc},
};

void res_init_vtables(void) {
    vt_tex = com_vtable(tex_vt, sizeof tex_vt / sizeof *tex_vt);
    vt_cube = com_vtable(cube_vt, sizeof cube_vt / sizeof *cube_vt);
    vt_surf = com_vtable(surf_vt, sizeof surf_vt / sizeof *surf_vt);
    vt_vb = com_vtable(vb_vt, sizeof vb_vt / sizeof *vb_vt);
    vt_ib = com_vtable(ib_vt, sizeof ib_vt / sizeof *ib_vt);
}
