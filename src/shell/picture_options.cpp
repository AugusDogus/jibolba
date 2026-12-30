// The settings of the picture and of the Look, carried out. window.cpp has the full screen.
#include "picture_options.h"
#include "options/options.h"
#include <stdlib.h>
#include <string.h>

namespace {
using gx_main::Look;

// Settings come in the middle of a picture; the Look counts from the next one on.
template <class F> void Change(F change)
{
    Look look = gx_main::CurrentLook();
    change(look);
    gx_main::SetLook(look);
}
template <float Look::*Member> void Strength(const char* value)       // "off" or 0.1 to 1
{
    Change([&](Look& l) { l.*Member = atof(value); });
}
}

void PictureOptions__Start()
{
    options::Provide("lighting", [](const char* v) { Change([&](Look& l) { l.light_by_pixel = !strcmp(v, "pixel"); }); });
    options::Provide("specular", [](const char* v) { Change([&](Look& l) { l.highlights = !strcmp(v, "on"); }); });
    options::Provide("remaster", [](const char* v) { Change([&](Look& l) { l.remaster = !strcmp(v, "on"); }); });
    options::Provide("anisotropy", [](const char* v) { Change([&](Look& l) { l.anisotropy = atoi(v); }); });
    options::Provide("resolution", [](const char* v) { Change([&](Look& l) { l.resolution = atof(v); }); });      // "window" is 0
    options::Provide("occlusion", Strength<&Look::occlusion>);
    options::Provide("bloom", Strength<&Look::bloom>);
    options::Provide("sharpening", Strength<&Look::sharpening>);
    options::Provide("colour", [](const char* v) {        // off, or natural, vivid or warm with a strength: natural:0.6
        const char* strength = strchr(v, ':');
        Change([&](Look& l) {
            l.colour = *v == 'v' ? Look::kVivid : *v == 'w' ? Look::kWarm : Look::kNatural;
            l.colour_strength = strength ? atof(strength + 1) : 0;
        });
    });
    options::Provide("msaa", [](const char*) {}, options::kAtNextStart);     // gx_main::Settings::msaa
}
