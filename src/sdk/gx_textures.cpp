// Pictures and palettes in the game's display lists (port/sdk.h), as commands of Aurora: they have 64 bits for an address and a number for the content.
#include <dolphin/gd.h>
#include <dolphin/gx.h>
#include <dolphin/gx/GXAurora.h>
#include "gx_main.h"

extern "C" {
GDLObj** Gd__CurrentList() { return &__GDCurrentDL; }

void Gd__LoadTexture(int unit, const void* image, int width, int height, int format, int palette, int mipmaps, unsigned content)
{
    GDWrite_u8(GX_AURORA);
    GDWrite_u16(GX_AURORA_LOAD_TEXOBJ);
    GDWrite_u8((u8)unit);
    GDWrite_u64((u64)(uintptr_t)image);
    GDWrite_u32(width);
    GDWrite_u32(height);
    GDWrite_u32(format);
    GDWrite_u32(palette);
    GDWrite_u8(mipmaps != 0);
    GDWrite_u32(content);
    GDWrite_u32(1);         // the version of this content
}

void Gd__LoadPalette(int slot, const void* colors, int count, int format, unsigned content)
{
    GDWrite_u8(GX_AURORA);
    GDWrite_u16(GX_AURORA_LOAD_TLUT);
    GDWrite_u8((u8)slot);
    GDWrite_u64((u64)(uintptr_t)colors);
    GDWrite_u32(format);
    GDWrite_u16((u16)count);
    GDWrite_u32(content);
    GDWrite_u32(1);
}

void Gx__ForgetCopy(const void* image)
{
    GXCmd1u8(GX_AURORA);
    GXCmd1u16(GX_AURORA_DESTROY_COPY_TEX);
    GXCmd1u64((u64)(uintptr_t)image);
}

static void (*sOnEndPicture)();
static void (*sOnPictureDrawn)();
void Gx__EndPicture() { if (sOnEndPicture) sOnEndPicture(); }
void Gx__PictureDrawn() { if (sOnPictureDrawn) sOnPictureDrawn(); }
}
void gx_main::OnEndPicture(void (*function)()) { sOnEndPicture = function; }
void gx_main::OnPictureDrawn(void (*function)()) { sOnPictureDrawn = function; }
