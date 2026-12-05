/* Compose enhanced HUD items from the user's loaded original CI8 resources.
 * Generated at runtime; no ROM-derived texture bytes are distributed. */
#ifndef NATIVE_SPECIAL_ITEM_ICONS_H
#define NATIVE_SPECIAL_ITEM_ICONS_H
#include <string.h>
#define SI_W 40
#define SI_H 32
#define SI_PIXELS (SI_W * SI_H)
typedef struct {
    u16 color[SI_PIXELS];
    u8 mask[SI_PIXELS];
    s32 x, y, w, h;
} NativeItemArt;
static ALIGNED16 u8 sNativeSpecialTex[7][SI_PIXELS];
static ALIGNED16 u8 sNativeSpecialPal[7][512];
static bool sNativeSpecialAttempted;

static u16 si_color(const u8* pal, u8 index) {
    return ((u16)pal[index*2] << 8) | pal[index*2+1];
}
static bool si_read(const char* texName, const char* palName, NativeItemArt* art,
                    const NativeItemArt* blank) {
    if (ResourceGetTexWidthByName(texName) != SI_W ||
        ResourceGetTexHeightByName(texName) != SI_H ||
        ResourceGetTexSizeByName(texName) != SI_PIXELS) return false;
    const u8* tex = (const u8*)LOAD_ASSET(texName);
    const u8* pal = (const u8*)LOAD_ASSET(palName);
    if (!tex || !pal) return false;
    s32 minX = SI_W, minY = SI_H, maxX = -1, maxY = -1;
    for (s32 y=0; y<SI_H; ++y) for (s32 x=0; x<SI_W; ++x) {
        const s32 i=y*SI_W+x;
        art->color[i] = si_color(pal, tex[i]);
        art->mask[i] = blank && x>=3 && x<37 && y>=3 && y<29 &&
                       (art->color[i]&1) && art->color[i]!=blank->color[i];
        if (art->mask[i]) {
            if (x<minX) minX=x; if (x>maxX) maxX=x;
            if (y<minY) minY=y; if (y>maxY) maxY=y;
        }
    }
    art->x=minX; art->y=minY; art->w=maxX-minX+1; art->h=maxY-minY+1;
    return !blank || (art->w>0 && art->h>0);
}
static void si_pixel(u16* dst,s32 x,s32 y,u16 c) {
    if (x>=3 && x<37 && y>=3 && y<29) dst[y*SI_W+x]=c;
}
static void si_rect(u16* dst,s32 x,s32 y,s32 w,s32 h,u16 c) {
    for(s32 j=0;j<h;++j) for(s32 i=0;i<w;++i) si_pixel(dst,x+i,y+j,c);
}
static void si_stamp(u16* dst,const NativeItemArt* src,s32 x,s32 y,s32 w,s32 h) {
    for(s32 j=0;j<h;++j) for(s32 i=0;i<w;++i) {
        const s32 n=(src->y+j*src->h/h)*SI_W+src->x+i*src->w/w;
        if(src->mask[n]) si_pixel(dst,x+i,y+j,src->color[n]);
    }
}
static void si_arrow(u16* dst,s32 x,s32 y,s32 dx,s32 dy) {
    const u16 c=0xFFFF;
    for(s32 k=0;k<4;++k) si_pixel(dst,x+k*dx,y+k*dy,c);
    for(s32 j=-2;j<=2;++j) si_pixel(dst,x+3*dx-j*dy-dx,y+3*dy+j*dx-dy,c);
    si_pixel(dst,x+4*dx,y+4*dy,c);
}
static void si_badge(u16* dst,s32 x,s32 y,bool ten) {
    // Compact quantity marker, white on black, drawn over the original art.
    si_rect(dst,x-1,y-1,ten?9:5,7,0x0001);
    if(ten) {
        si_rect(dst,x,y,1,5,0xFFFF);
        si_rect(dst,x+3,y,4,1,0xFFFF);
        si_rect(dst,x+3,y+4,4,1,0xFFFF);
        si_rect(dst,x+3,y,1,5,0xFFFF);
        si_rect(dst,x+6,y,1,5,0xFFFF);
    } else {
        const u8 rows[5]={7,4,7,1,7};
        for(s32 j=0;j<5;++j) for(s32 i=0;i<3;++i)
            if(rows[j]&(4>>i)) si_pixel(dst,x+i,y+j,0xFFFF);
    }
}
// Seven hand-drawn pixel glyphs, legible at the native 40x32 HUD size.
// Only the letters and their outline are painted; the item remains behind.
static void si_special(u16* dst) {
    static const u8 glyphs[7][7] = {
        {7,8,8,6,1,1,14},       // S
        {14,9,9,14,8,8,8},      // P
        {15,8,8,14,8,8,15},     // E
        {7,8,8,8,8,8,7},        // C
        {3,3,3,3,3,3,3},        // I (two pixels)
        {6,9,9,15,9,9,9},       // A
        {8,8,8,8,8,8,15},       // L
    };
    u8 mask[7][32] = {{0}};
    s32 x = 0;
    for (s32 g = 0; g < 7; ++g) {
        const s32 width = g == 4 ? 2 : 4;
        for (s32 y = 0; y < 7; ++y)
            for (s32 j = 0; j < width; ++j)
                if (glyphs[g][y] & (1 << (width - 1 - j))) mask[y][x+j] = 1;
        x += width + 1;
    }
    // Text occupies x=4..35; dark brown stroke fits within the existing frame.
    for (s32 y = 0; y < 7; ++y)
        for (s32 j = 0; j < 32; ++j)
            if (mask[y][j])
                for (s32 dy = -1; dy <= 1; ++dy)
                    for (s32 dx = -1; dx <= 1; ++dx)
                        si_pixel(dst, 4+j+dx, 19+y+dy, 0x3001);
    for (s32 y = 0; y < 7; ++y)
        for (s32 j = 0; j < 32; ++j)
            if (mask[y][j])
                si_pixel(dst, 4+j, 19+y, y < 2 ? 0xFFF1 : y < 5 ? 0xFFC1 : 0xFEC1);
}

static void si_encode(s32 slot,const u16* dst) {
    u16 colors[256]; s32 used=0;
    memset(sNativeSpecialPal[slot],0,512);
    for(s32 i=0;i<SI_PIXELS;++i) {
        u16 c=dst[i]; s32 j;
        for(j=0;j<used;++j) if(colors[j]==c) break;
        if(j==used && used<256) {
            colors[used++]=c;
            sNativeSpecialPal[slot][j*2]=c>>8;
            sNativeSpecialPal[slot][j*2+1]=c&255;
        } else if(j==used) {
            s32 best=0,dist=100000;
            for(s32 k=0;k<used;++k) {
                u16 p=colors[k];
                s32 r=(c>>11)-(p>>11),g=((c>>6)&31)-((p>>6)&31),b=((c>>1)&31)-((p>>1)&31);
                s32 d=r*r+g*g+b*b+((c&1)!=(p&1)?4000:0);
                if(d<dist){dist=d;best=k;}
            }
            j=best;
        }
        sNativeSpecialTex[slot][i]=(u8)j;
    }
}
static void si_bomb(u16* dst) {
    // The original ceremony Bob-omb is a 32x32 CI8 sprite, unlike 40x32 item HUD images.
    const u8* tex = (const u8*)LOAD_ASSET(common_texture_bomb_1);
    const u8* pal = (const u8*)LOAD_ASSET(common_tlut_bomb);
    if (tex && pal && ResourceGetTexWidthByName(common_texture_bomb_1) == 32 &&
        ResourceGetTexHeightByName(common_texture_bomb_1) == 32) {
        for (s32 y=0;y<26;++y) for (s32 x=0;x<26;++x) {
            u16 color = si_color(pal, tex[(y*32/26)*32+x*32/26]);
            if (color & 1) si_pixel(dst,7+x,3+y,color);
        }
    } else {
        // Readable fallback when an archive lacks the original texture.
        for (s32 y=5;y<21;++y) for (s32 x=5;x<27;++x) {
            const s32 dx=x-16, dy=y-14;
            if (dx*dx+dy*dy<80) si_pixel(dst,x+4,y+3,0x2109);
        }
        si_rect(dst,17,13,2,5,0xFFFF);
        si_rect(dst,23,13,2,5,0xFFFF);
        si_rect(dst,20,5,2,4,0xB4C1);
        si_rect(dst,22,4,3,2,0xFFC1);
    }
}
static void ItemIcons_InitNative(void) {
    if(sNativeSpecialAttempted) return;
    sNativeSpecialAttempted=true;
    // HD replacements may not be CI8. Fall back to the single banana instead of the old quantity badge.
    gItemWindowTextures[ITEM_GIANT_BANANA] = gItemWindowTextures[ITEM_BANANA];
    gItemWindowTLUTs[ITEM_GIANT_BANANA] = gItemWindowTLUTs[ITEM_BANANA];
    static NativeItemArt blank,green,red,banana;
    if(!si_read(common_texture_item_window_none,common_tlut_item_window_none,&blank,NULL) ||
       !si_read(common_texture_item_window_green_shell,common_tlut_item_window_green_shell,&green,&blank) ||
       !si_read(common_texture_item_window_red_shell,common_tlut_item_window_red_shell,&red,&blank) ||
       !si_read(common_texture_item_window_banana,common_tlut_item_window_banana,&banana,&blank)) return;
    static const s32 ids[7]={ITEM_TRIPLE_GREEN_SHELL,ITEM_TRIPLE_RED_SHELL,ITEM_GREEN_SHELL_SCATTER,
        ITEM_GREEN_SHELL_BURST,ITEM_GIANT_BANANA,ITEM_GIANT_GREEN_SHELL,ITEM_BONUS_BOMB};
    u16 dst[SI_PIXELS];
    for(s32 slot=0;slot<7;++slot) {
        memcpy(dst,blank.color,sizeof(dst));
        if(slot<2) {
            const NativeItemArt* shell=slot==0?&green:&red;
            for(s32 j=0;j<3;++j) si_stamp(dst,shell,3+j*11,5,12,10);
            for(s32 j=0;j<2;++j) si_stamp(dst,shell,9+j*12,17,12,10);
        } else if(slot==2) {
            si_stamp(dst,&green,10,9,20,16);
            si_arrow(dst,20,8,0,-1); si_arrow(dst,20,24,0,1);
            si_arrow(dst,10,16,-1,0); si_arrow(dst,30,16,1,0);
            si_badge(dst,29,23,true);
        } else if(slot==3) {
            si_stamp(dst,&green,4,10,23,17);
            // Silhouette of the rapid-fire barrel, not a replacement shell.
            si_rect(dst,20,5,12,5,0x8C63); si_rect(dst,32,6,5,3,0xDEB7);
            si_rect(dst,23,10,3,5,0x632D); si_rect(dst,18,6,2,3,0xFFFF);
            si_badge(dst,29,23,true);
        } else if(slot==4) {
            si_stamp(dst,&banana,3,3,34,26);
        } else if (slot == 5) {
            si_stamp(dst,&green,3,3,34,26);
        } else {
            si_bomb(dst);
        }
        if (slot == 4 || slot == 5) si_special(dst);
        si_encode(slot,dst);
        gItemWindowTextures[ids[slot]]=(const char*)sNativeSpecialTex[slot];
        gItemWindowTLUTs[ids[slot]]=(const char*)sNativeSpecialPal[slot];
    }
}
#endif
