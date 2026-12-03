#ifndef KAMEHAMEHA_MESH_H
#define KAMEHAMEHA_MESH_H
static ALIGNED16 Vtx drawKameOuterVertices[] = {
    { { { 100, 0, 0 }, 0, { 0, 0 }, { 30, 165, 255, 190 } } },
    { { { 71, 71, 0 }, 0, { 0, 0 }, { 30, 165, 255, 190 } } },
    { { { 0, 100, 0 }, 0, { 0, 0 }, { 30, 165, 255, 190 } } },
    { { { -71, 71, 0 }, 0, { 0, 0 }, { 30, 165, 255, 190 } } },
    { { { -100, 0, 0 }, 0, { 0, 0 }, { 30, 165, 255, 190 } } },
    { { { -71, -71, 0 }, 0, { 0, 0 }, { 30, 165, 255, 190 } } },
    { { { 0, -100, 0 }, 0, { 0, 0 }, { 30, 165, 255, 190 } } },
    { { { 71, -71, 0 }, 0, { 0, 0 }, { 30, 165, 255, 190 } } },
    { { { 100, 0, 100 }, 0, { 0, 0 }, { 38, 155, 255, 165 } } },
    { { { 71, 71, 100 }, 0, { 0, 0 }, { 38, 155, 255, 165 } } },
    { { { 0, 100, 100 }, 0, { 0, 0 }, { 38, 155, 255, 165 } } },
    { { { -71, 71, 100 }, 0, { 0, 0 }, { 38, 155, 255, 165 } } },
    { { { -100, 0, 100 }, 0, { 0, 0 }, { 38, 155, 255, 165 } } },
    { { { -71, -71, 100 }, 0, { 0, 0 }, { 38, 155, 255, 165 } } },
    { { { 0, -100, 100 }, 0, { 0, 0 }, { 38, 155, 255, 165 } } },
    { { { 71, -71, 100 }, 0, { 0, 0 }, { 38, 155, 255, 165 } } },
};
static void drawKameOuter(void) {
    gSPVertex(gDisplayListHead++, (uintptr_t)drawKameOuterVertices, 16, 0);
    gSP2Triangles(gDisplayListHead++, 0, 1, 9, 0, 0, 9, 8, 0);
    gSP2Triangles(gDisplayListHead++, 1, 2, 10, 0, 1, 10, 9, 0);
    gSP2Triangles(gDisplayListHead++, 2, 3, 11, 0, 2, 11, 10, 0);
    gSP2Triangles(gDisplayListHead++, 3, 4, 12, 0, 3, 12, 11, 0);
    gSP2Triangles(gDisplayListHead++, 4, 5, 13, 0, 4, 13, 12, 0);
    gSP2Triangles(gDisplayListHead++, 5, 6, 14, 0, 5, 14, 13, 0);
    gSP2Triangles(gDisplayListHead++, 6, 7, 15, 0, 6, 15, 14, 0);
    gSP2Triangles(gDisplayListHead++, 7, 0, 8, 0, 7, 8, 15, 0);
    gSP2Triangles(gDisplayListHead++, 0, 2, 1, 0, 8, 9, 10, 0);
    gSP2Triangles(gDisplayListHead++, 0, 3, 2, 0, 8, 10, 11, 0);
    gSP2Triangles(gDisplayListHead++, 0, 4, 3, 0, 8, 11, 12, 0);
    gSP2Triangles(gDisplayListHead++, 0, 5, 4, 0, 8, 12, 13, 0);
    gSP2Triangles(gDisplayListHead++, 0, 6, 5, 0, 8, 13, 14, 0);
    gSP2Triangles(gDisplayListHead++, 0, 7, 6, 0, 8, 14, 15, 0);
}
static ALIGNED16 Vtx drawKameCoreVertices[] = {
    { { { 63, 0, 0 }, 0, { 0, 0 }, { 225, 255, 255, 255 } } },
    { { { 45, 45, 0 }, 0, { 0, 0 }, { 225, 255, 255, 255 } } },
    { { { 0, 63, 0 }, 0, { 0, 0 }, { 225, 255, 255, 255 } } },
    { { { -45, 45, 0 }, 0, { 0, 0 }, { 225, 255, 255, 255 } } },
    { { { -63, 0, 0 }, 0, { 0, 0 }, { 225, 255, 255, 255 } } },
    { { { -45, -45, 0 }, 0, { 0, 0 }, { 225, 255, 255, 255 } } },
    { { { 0, -63, 0 }, 0, { 0, 0 }, { 225, 255, 255, 255 } } },
    { { { 45, -45, 0 }, 0, { 0, 0 }, { 225, 255, 255, 255 } } },
    { { { 63, 0, 100 }, 0, { 0, 0 }, { 235, 255, 255, 255 } } },
    { { { 45, 45, 100 }, 0, { 0, 0 }, { 235, 255, 255, 255 } } },
    { { { 0, 63, 100 }, 0, { 0, 0 }, { 235, 255, 255, 255 } } },
    { { { -45, 45, 100 }, 0, { 0, 0 }, { 235, 255, 255, 255 } } },
    { { { -63, 0, 100 }, 0, { 0, 0 }, { 235, 255, 255, 255 } } },
    { { { -45, -45, 100 }, 0, { 0, 0 }, { 235, 255, 255, 255 } } },
    { { { 0, -63, 100 }, 0, { 0, 0 }, { 235, 255, 255, 255 } } },
    { { { 45, -45, 100 }, 0, { 0, 0 }, { 235, 255, 255, 255 } } },
};
static void drawKameCore(void) {
    gSPVertex(gDisplayListHead++, (uintptr_t)drawKameCoreVertices, 16, 0);
    gSP2Triangles(gDisplayListHead++, 0, 1, 9, 0, 0, 9, 8, 0);
    gSP2Triangles(gDisplayListHead++, 1, 2, 10, 0, 1, 10, 9, 0);
    gSP2Triangles(gDisplayListHead++, 2, 3, 11, 0, 2, 11, 10, 0);
    gSP2Triangles(gDisplayListHead++, 3, 4, 12, 0, 3, 12, 11, 0);
    gSP2Triangles(gDisplayListHead++, 4, 5, 13, 0, 4, 13, 12, 0);
    gSP2Triangles(gDisplayListHead++, 5, 6, 14, 0, 5, 14, 13, 0);
    gSP2Triangles(gDisplayListHead++, 6, 7, 15, 0, 6, 15, 14, 0);
    gSP2Triangles(gDisplayListHead++, 7, 0, 8, 0, 7, 8, 15, 0);
    gSP2Triangles(gDisplayListHead++, 0, 2, 1, 0, 8, 9, 10, 0);
    gSP2Triangles(gDisplayListHead++, 0, 3, 2, 0, 8, 10, 11, 0);
    gSP2Triangles(gDisplayListHead++, 0, 4, 3, 0, 8, 11, 12, 0);
    gSP2Triangles(gDisplayListHead++, 0, 5, 4, 0, 8, 12, 13, 0);
    gSP2Triangles(gDisplayListHead++, 0, 6, 5, 0, 8, 13, 14, 0);
    gSP2Triangles(gDisplayListHead++, 0, 7, 6, 0, 8, 14, 15, 0);
}
static ALIGNED16 Vtx drawKameChargeOrbVertices[] = {
    { { { 0, 100, 0 }, 0, { 0, 0 }, { 230, 255, 255, 255 } } },
    { { { 0, -100, 0 }, 0, { 0, 0 }, { 225, 255, 255, 255 } } },
    { { { 100, 0, 0 }, 0, { 0, 0 }, { 40, 180, 255, 255 } } },
    { { { 71, 0, 71 }, 0, { 0, 0 }, { 40, 180, 255, 255 } } },
    { { { 0, 0, 100 }, 0, { 0, 0 }, { 40, 180, 255, 255 } } },
    { { { -71, 0, 71 }, 0, { 0, 0 }, { 40, 180, 255, 255 } } },
    { { { -100, 0, 0 }, 0, { 0, 0 }, { 40, 180, 255, 255 } } },
    { { { -71, 0, -71 }, 0, { 0, 0 }, { 40, 180, 255, 255 } } },
    { { { 0, 0, -100 }, 0, { 0, 0 }, { 40, 180, 255, 255 } } },
    { { { 71, 0, -71 }, 0, { 0, 0 }, { 40, 180, 255, 255 } } },
};
static void drawKameChargeOrb(void) {
    gSPVertex(gDisplayListHead++, (uintptr_t)drawKameChargeOrbVertices, 10, 0);
    gSP2Triangles(gDisplayListHead++, 0, 2, 3, 0, 1, 3, 2, 0);
    gSP2Triangles(gDisplayListHead++, 0, 3, 4, 0, 1, 4, 3, 0);
    gSP2Triangles(gDisplayListHead++, 0, 4, 5, 0, 1, 5, 4, 0);
    gSP2Triangles(gDisplayListHead++, 0, 5, 6, 0, 1, 6, 5, 0);
    gSP2Triangles(gDisplayListHead++, 0, 6, 7, 0, 1, 7, 6, 0);
    gSP2Triangles(gDisplayListHead++, 0, 7, 8, 0, 1, 8, 7, 0);
    gSP2Triangles(gDisplayListHead++, 0, 8, 9, 0, 1, 9, 8, 0);
    gSP2Triangles(gDisplayListHead++, 0, 9, 2, 0, 1, 2, 9, 0);
}
#endif
