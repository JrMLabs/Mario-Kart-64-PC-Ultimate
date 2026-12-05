// Generate extended rank textures from the game's loaded original I4
// resources. No ROM-derived bytes are included in this source file.
#ifndef RANK_PLACE_RUNTIME_H
#define RANK_PLACE_RUNTIME_H

#include <string.h>

#define RANK_ART_WIDTH 128
#define RANK_ART_HEIGHT 64
#define RANK_ART_PIXELS (RANK_ART_WIDTH * RANK_ART_HEIGHT)
#define RANK_ART_MAX 64
#define RANK_GLYPH_SIZE 64

typedef struct {
    s32 width;
    s32 height;
    u8 pixels[RANK_GLYPH_SIZE * RANK_GLYPH_SIZE];
} RankGlyph;

static ALIGNED16 u8 sGeneratedRankArt[RANK_ART_MAX - 8][RANK_ART_PIXELS / 2];
static bool sRankArtReady = false;

static u8 rank_i4_pixel(const u8* art, s32 index) {
    return (index & 1) ? art[index / 2] & 15 : art[index / 2] >> 4;
}

static void rank_i4_set(u8* art, s32 index, u8 value) {
    if (index & 1) art[index / 2] = (art[index / 2] & 0xF0) | (value & 15);
    else art[index / 2] = (art[index / 2] & 0x0F) | ((value & 15) << 4);
}

// Extract the first connected component (large digit) and the remaining
// components (small ordinal suffix). This also handles touching x ranges.
static bool rank_crop_component(const u8* art, const u8* seen,
                                bool digit, RankGlyph* out) {
    s32 minX = RANK_ART_WIDTH, minY = RANK_ART_HEIGHT, maxX = -1, maxY = -1;
    for (s32 y = 0; y < RANK_ART_HEIGHT; ++y) {
        for (s32 x = 0; x < RANK_ART_WIDTH; ++x) {
            const s32 i = y * RANK_ART_WIDTH + x;
            if ((seen[i] != 0) != digit || !rank_i4_pixel(art, i)) continue;
            if (x < minX) minX = x;
            if (y < minY) minY = y;
            if (x > maxX) maxX = x;
            if (y > maxY) maxY = y;
        }
    }
    out->width = maxX - minX + 1;
    out->height = maxY - minY + 1;
    if (out->width <= 0 || out->height <= 0 ||
        out->width > RANK_GLYPH_SIZE || out->height > RANK_GLYPH_SIZE) return false;
    memset(out->pixels, 0, sizeof(out->pixels));
    for (s32 y = 0; y < out->height; ++y) {
        for (s32 x = 0; x < out->width; ++x) {
            const s32 i = (minY + y) * RANK_ART_WIDTH + minX + x;
            if ((seen[i] != 0) == digit)
                out->pixels[y * RANK_GLYPH_SIZE + x] = rank_i4_pixel(art, i);
        }
    }
    return true;
}

static bool rank_split_original(const u8* art, RankGlyph* digit, RankGlyph* suffix) {
    // Scratch data is used only during the one-time texture initialization.
    static u8 seen[RANK_ART_PIXELS];
    static u16 queue[RANK_ART_PIXELS];
    memset(seen, 0, sizeof(seen));
    s32 seed = -1;
    for (s32 y = 0; y < 25 && seed < 0; ++y) {
        for (s32 x = 0; x < 64; ++x) {
            const s32 i = y * RANK_ART_WIDTH + x;
            if (rank_i4_pixel(art, i)) { seed = i; break; }
        }
    }
    if (seed < 0) return false;
    s32 head = 0, tail = 0;
    queue[tail++] = seed;
    seen[seed] = 1;
    while (head < tail) {
        const s32 i = queue[head++];
        const s32 x = i % RANK_ART_WIDTH, y = i / RANK_ART_WIDTH;
        const s32 neighbors[4] = {
            x > 0 ? i - 1 : -1,
            x + 1 < RANK_ART_WIDTH ? i + 1 : -1,
            y > 0 ? i - RANK_ART_WIDTH : -1,
            y + 1 < RANK_ART_HEIGHT ? i + RANK_ART_WIDTH : -1
        };
        for (s32 j = 0; j < 4; ++j) {
            const s32 k = neighbors[j];
            if (k < 0 || seen[k] || !rank_i4_pixel(art, k)) continue;
            seen[k] = 1;
            queue[tail++] = k;
        }
    }
    return rank_crop_component(art, seen, true, digit) &&
           (!suffix || rank_crop_component(art, seen, false, suffix));
}

static void rank_make_zero(RankGlyph* out) {
    // The original big artwork only has digits 1-8. Reconstruct the
    // missing zero with matching slant, height, thickness and I4 edges.
    out->width = 54;
    out->height = 58;
    memset(out->pixels, 0, sizeof(out->pixels));
    for (s32 y = 0; y < out->height; ++y) {
        for (s32 x = 0; x < out->width; ++x) {
            s32 hits = 0;
            for (s32 sy = 0; sy < 4; ++sy) {
                for (s32 sx = 0; sx < 4; ++sx) {
                    const f32 yy = y + (sy + 0.5f) * 0.25f - 29.0f;
                    const f32 xx = x + (sx + 0.5f) * 0.25f - 27.0f + yy * 0.20f;
                    if (xx*xx/(22.5f*22.5f) + yy*yy/(29.0f*29.0f) <= 1.0f &&
                        xx*xx/(8.5f*8.5f) + yy*yy/(18.0f*18.0f) >= 1.0f) ++hits;
                }
            }
            out->pixels[y * RANK_GLYPH_SIZE + x] = (hits * 15 + 8) / 16;
        }
    }
}

static void rank_rotate_digit(const RankGlyph* from, RankGlyph* to) {
    to->width = from->width;
    to->height = from->height;
    memset(to->pixels, 0, sizeof(to->pixels));
    for (s32 y = 0; y < to->height; ++y)
        for (s32 x = 0; x < to->width; ++x)
            to->pixels[y * RANK_GLYPH_SIZE + x] =
                from->pixels[(from->height - 1 - y) * RANK_GLYPH_SIZE + from->width - 1 - x];
}

static void rank_compose(s32 number, RankGlyph* digits, RankGlyph* suffixes, u8* out) {
    const s32 last = number % 10, lastTwo = number % 100;
    const s32 ordinal = (lastTwo >= 11 && lastTwo <= 13) ? 3 :
                         last == 1 ? 0 : last == 2 ? 1 : last == 3 ? 2 : 3;
    const RankGlyph* parts[3];
    s32 count = 0;
    if (number >= 10) parts[count++] = &digits[number / 10];
    parts[count++] = &digits[last];
    parts[count++] = &suffixes[ordinal];
    s32 width = 2 * (count - 1), height = 0;
    for (s32 i = 0; i < count; ++i) {
        width += parts[i]->width;
        if (height < parts[i]->height) height = parts[i]->height;
    }
    // A common height for the two-digit ranks prevents a jump in size
    // between, for example, 11th and 12th.
    const f32 desiredScale = number >= 10 ? 0.76f : 1.0f;
    const f32 scale = height * desiredScale > 60.0f ? 60.0f / height : desiredScale;
    const f32 sx = width * scale > 122.0f ? 122.0f / width : scale;
    const s32 destW = (s32)(width * sx), destH = (s32)(height * scale);
    const s32 left = (RANK_ART_WIDTH - destW) / 2, top = 60 - destH;
    memset(out, 0, RANK_ART_PIXELS / 2);
    for (s32 dy = 0; dy < destH; ++dy) {
        for (s32 dx = 0; dx < destW; ++dx) {
            // Four samples for smoother edges when shrinking the original art.
            s32 sum = 0;
            for (s32 sampleY = 0; sampleY < 2; ++sampleY) {
                for (s32 sampleX = 0; sampleX < 2; ++sampleX) {
                    s32 x = (s32)((dx + (sampleX + 0.5f)*0.5f) / sx);
                    const s32 y = (s32)((dy + (sampleY + 0.5f)*0.5f) / scale);
                    for (s32 j = 0; j < count; ++j) {
                        const RankGlyph* glyph = parts[j];
                        const s32 gy = y - (height - glyph->height);
                        if (x < glyph->width) {
                            if (x >= 0 && gy >= 0 && gy < glyph->height)
                                sum += glyph->pixels[gy * RANK_GLYPH_SIZE + x];
                            break;
                        }
                        x -= glyph->width + 2;
                        if (x < 0) break;
                    }
                }
            }
            rank_i4_set(out, (top + dy)*RANK_ART_WIDTH + left + dx, (sum + 2)/4);
        }
    }
}

// The factory helper reads the original I4 bytes even when the visible
// resource has been replaced by a high-resolution RGBA texture.
extern int RankPlace_CopyNativeI4(const char* name, u8* out);

// Emergency standalone glyphs: bold, slanted numerals and smaller ordinal
// suffixes, so an unavailable/corrupt source can never remove places 9-64.
static const char* const sRankFallbackDigits[10][7] = {
    {"01110","11011","11011","11011","11011","11011","01110"},
    {"00110","01110","00110","00110","00110","00110","01111"},
    {"01110","11011","00011","00110","01100","11000","11111"},
    {"11110","00011","00011","01110","00011","00011","11110"},
    {"00110","01110","11010","11010","11111","00010","00010"},
    {"11111","11000","11000","11110","00011","11011","01110"},
    {"01110","11000","11000","11110","11011","11011","01110"},
    {"11111","00011","00110","00110","01100","01100","01100"},
    {"01110","11011","11011","01110","11011","11011","01110"},
    {"01110","11011","11011","01111","00011","00011","01110"}
};
static const char* const sRankFallbackSuffixes[4][7] = {
    {"00000001000","00000001000","01110011100","11000001000","01100001000","00011001001","11110000110"},
    {"00000000001","00000000001","11010001111","11110011011","11011011011","11011011011","11011001111"},
    {"00000000001","00000000001","11010001111","11100011011","11000011011","11000011011","11000001111"},
    {"01000011000","01000011000","11100011110","01000011011","01000011011","01001011011","00110011011"}
};
static void rank_fallback_glyph(RankGlyph* out, const char* const* rows, s32 cols, s32 scale) {
    // Supersampling creates smooth I4 edges; italic shear resembles the
    // original ranking art. Each suffix is a single, independently sized glyph.
    memset(out->pixels, 0, sizeof(out->pixels));
    const s32 h = 7 * scale;
    const s32 w = cols * scale + (h + 4) / 5;
    out->width = w;
    out->height = h;
    for (s32 y = 0; y < h; ++y) {
        for (s32 x = 0; x < w; ++x) {
            s32 hits = 0;
            for (s32 sy = 0; sy < 2; ++sy) {
                for (s32 sx = 0; sx < 2; ++sx) {
                    const f32 fy = y + (sy + 0.5f) * 0.5f;
                    const f32 fx = x + (sx + 0.5f) * 0.5f - (h - fy) * 0.2f;
                    if (fx >= 0.0f && fx < cols * scale &&
                        rows[(s32)(fy / scale)][(s32)(fx / scale)] == '1') ++hits;
                }
            }
            out->pixels[y * RANK_GLYPH_SIZE + x] = (hits * 15 + 2) / 4;
        }
    }
}

static bool rank_generate_native_art(void) {
    static RankGlyph digits[10], suffixes[4];
    static u8 nativeArt[RANK_ART_PIXELS / 2];
    bool nativeReady = true;
    for (s32 i = 1; i <= 8; ++i) {
        const char* name = common_texture_hud_place[i - 1];
        if (!RankPlace_CopyNativeI4(name, nativeArt) ||
            !rank_split_original(nativeArt, &digits[i], i <= 4 ? &suffixes[i - 1] : NULL)) {
            nativeReady = false;
            break;
        }
    }
    if (nativeReady) {
        rank_make_zero(&digits[0]);
        rank_rotate_digit(&digits[6], &digits[9]);
    } else {
        for (s32 i = 0; i < 10; ++i)
            rank_fallback_glyph(&digits[i], sRankFallbackDigits[i], 5, 8);
        for (s32 i = 0; i < 4; ++i)
            rank_fallback_glyph(&suffixes[i], sRankFallbackSuffixes[i], 11, 3);
    }
    for (s32 n = 9; n <= RANK_ART_MAX; ++n)
        rank_compose(n, digits, suffixes, sGeneratedRankArt[n - 9]);
    return true;
}

static const char* rank_native_extended_texture(s32 rank) {
    if (rank < 8 || rank >= RANK_ART_MAX) return NULL;
    if (!sRankArtReady) sRankArtReady = rank_generate_native_art();
    return sRankArtReady ? (const char*)sGeneratedRankArt[rank - 8] : NULL;
}
#endif
