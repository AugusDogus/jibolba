// empty_picture [FOLDER]: starts Aurora without a window, draws pictures that are only cleared and one with a square, and reads them back.
#include "sdk/gx_main.h"
#include <dolphin/gx.h>
#include <dolphin/gx/GXAurora.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int sFaults;
static void Expect(const char* what, const gx_main::Picture& p, unsigned x, unsigned y, GXColor c)
{
    const uint8_t* q = &p.rgba[(y * p.width + x) * 4];
    const uint8_t want[3] = { c.r, c.g, c.b };
    for (int i = 0; i < 3; i++) if (q[i] < want[i] - 1 || q[i] > want[i] + 1) {
        printf("%s: %u,%u has %d %d %d, not %d %d %d\n", what, x, y, q[0], q[1], q[2], c.r, c.g, c.b);
        sFaults++;
        return;
    }
}

int main(int argc, char** argv)
{
    gx_main::Settings settings;
    settings.msaa = 1;
    settings.look = gx_main::OriginalLook();
    settings.look.resolution = 0;
    settings.headless = settings.verbose = true;
    settings.pipelines = gx_main::Settings::kWait;
    settings.folder = argc > 1 ? argv[1] : nullptr;
    if (!gx_main::Start(settings)) return 1;

    gx_main::Picture p;
    const GXColor colors[] = { { 200, 40, 10, 255 }, { 0, 0, 0, 255 }, { 17, 99, 251, 255 } };
    for (GXColor c : colors) {
        if (!gx_main::BeginPicture()) { printf("no picture was begun\n"); return 1; }
        GXClear(GX_TRUE, GX_TRUE, GX_TRUE, c, 0xffffff);
        if (!gx_main::EndPictureAndRead(&p)) { printf("the picture could not be read\n"); return 1; }
        if (p.width != 640 || p.height != 480) { printf("the picture has %ux%u, not 640x480\n", p.width, p.height); return 1; }
        for (unsigned y = 0; y < p.height && !sFaults; y++) for (unsigned x = 0; x < p.width && !sFaults; x++) Expect("cleared", p, x, y, c);
    }

    if (!gx_main::BeginPicture()) return 1;
    const GXColor back = { 10, 20, 30, 255 }, front = { 240, 130, 60, 255 };
    GXClear(GX_TRUE, GX_TRUE, GX_TRUE, back, 0xffffff);
    const float projection[4][4] = { { 2 / 640.f, 0, 0, -1 }, { 0, -2 / 480.f, 0, 1 }, { 0, 0, -1, -1 }, { 0, 0, 0, 1 } }, view[3][4] = { { 1, 0, 0, 0 }, { 0, 1, 0, 0 }, { 0, 0, 1, 0 } };
    GXSetProjection(projection, GX_ORTHOGRAPHIC);
    GXSetViewport(0, 0, 640, 480, 0, 1);
    GXSetScissor(0, 0, 640, 480);
    GXLoadPosMtxImm(view, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXSetCullMode(GX_CULL_NONE);
    GXSetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
    GXSetNumTexGens(0);
    GXSetNumTevStages(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GXSetNumChans(1);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_REG, GX_SRC_VTX, 0, GX_DF_NONE, GX_AF_NONE);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    const float corners[4][2] = { { 100, 50 }, { 300, 50 }, { 300, 150 }, { 100, 150 } };
    for (const float* c : corners) { GXPosition3f32(c[0], c[1], -0.5f); GXColor4u8(front.r, front.g, front.b, front.a); }
    GXEnd();
    if (!gx_main::EndPictureAndRead(&p)) { printf("the picture could not be read\n"); return 1; }
    Expect("square", p, 100, 50, front); Expect("square", p, 299, 149, front); Expect("square", p, 200, 100, front);
    Expect("beside the square", p, 99, 100, back); Expect("beside the square", p, 300, 100, back); Expect("below the square", p, 200, 150, back); Expect("above the square", p, 200, 49, back);

    printf("%s, %s\n", gx_main::Backend(), sFaults ? "wrong pictures" : "all pictures good");
    gx_main::Stop();
    fflush(stdout);
    _exit(sFaults != 0);
}
