// A high resolution diffuse map, made from the player's own disc. Portraits
// use the same small network as the title logo. Repeating surfaces get new
// brushwork in texture space, so all the detail moves with the mesh.
#include "gx_finish.h"
#include "options/painting.h"
#include "options/enlarger/enlarger.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>

namespace gx_finish {
using namespace painting;

Surface Classify(std::string_view n)
{
    auto has = [n](std::string_view part) { return n.find(part) != n.npos; };
    if (n == "takicon.tga" || n == "meterfill.tga" || n == "healthmeter.tga" || n == "bosshealthmeter.tga" ||
        n == "bosshealthmeterfill.tga") return Surface::Gauge;
    if (n.starts_with("daybg_") || n.starts_with("dreambg") || n == "background_trees.tga" ||
        n == "day2_foregroundtrees2.tga" || n == "nm_clouds_b.tga" || n == "alpine_bg.tga" ||
        n == "nm_cavern_bg.tga" || n == "sb_skymntnsa.tga") return Surface::Landscape;
    if (!n.ends_with(".tga") || has("icon") || has("background") || has("foreground") || has("midground") || has("_atx"))
        return Surface::Plain;
    if (n == "tk_eye.tga") return Surface::Eye;
    if (n == "mj_iris.tga") return Surface::Iris;
    if (n == "tk_skin.tga" || n == "mj_skin.tga") return Surface::Portrait;
    // Preserve the painted swirls and costume emblems without a linen weave.
    if (n == "tkcape.tga") return Surface::Cape;
    if (n == "mj_dress.tga" || (n.starts_with("tk_") && n.ends_with("_cape.tga")) ||
        n == "geode.tga" || n.starts_with("geode_")) return Surface::Illustration;
    // Cubic filtering keeps the long painted gradients on crystal facets smooth.
    if ((n.starts_with("tk_") && has("_cape")) || n.starts_with("crystalspawner") ||
        n == "crystala.tga" || n.starts_with("crystal_shard")) return Surface::Painted;
    if (has("hairstrip") || has("hairbun") || has("_hair.") || has("_fur")) return Surface::Hair;
    if (has("rope") || has("lashing") || has("_wrap") || has("_cord.")) return Surface::Rope;
    if (has("_cape") || has("_dress") || has("cloth") || has("backpack") || has("fabric") || has("_band.") ||
        has("_belt") || has("_diaper.") || n == "tk_bpacktop.tga") return Surface::Cloth;
    if (has("feather") || has("eagle_wing") || n == "tikifeth.tga") return Surface::Plume;
    if (n.starts_with("nmtumor") || has("nightmare_thorns") || has("scales.") || has("pitthorns")) return Surface::Scales;
    if (has("bobble") || n.starts_with("dreamswirl") || n == "dream_ground.tga" || n == "dream_sides.tga" ||
        n == "groundalpha.tga" || n == "glowystuff.tga" || has("mushroom")) return Surface::Pearl;
    if (has("skin.") || has("_eye.") || has("_eye_whites.") || has("_body.") || has("_face.") || has("eyelid") || has("teeth.") ||
        has("_head.") || has("_iris.") || has("_leather.") || has("tusk_") || has("_horns.") ||
        has("_main.") || n == "nm_eyeball.tga" || n == "rift_piece.tga" || n == "rift_piece_2.tga") return Surface::Painted;
    if (has("rvrwtr") || has("fallswater") || has("fallswtr") || n == "swampmuck.tga" || n == "anmlbwater.tga") return Surface::Water;
    if (has("cliff") || has("pillar") || has("rock") || has("stone.") || has("cavern") || has("cave") || has("wall.") ||
        has("icewall") || has("floor.") || n == "nightmareflr.tga" || n == "nightmare_decay.tga" ||
        has("bearsli") || has("tombwall")) return Surface::Stone;
    if (has("alpsnow") || has("sb_snow") || has("alpice") || has("glacier")) return Surface::Snow;
    if (has("leaves") || has("leavs") || has("leafy") || has("_leaf.") || has("leafball") || has("needles")) return Surface::Leaves;
    if (has("grass") || has("moss") || has("forestground") || has("greenground") || has("swampground") ||
        n == "jbground.tga" || n == "rr2grounda.tga" || n == "plground.tga" || n == "algae.tga" || n == "poppies.tga") return Surface::Grass;
    if (has("bark") || has("wood.") || has("planks") || has("trunk.") || has("branch.") || has("swamproot") ||
        has("swamptree.") || has("tree_roots") || has("logend") || has("day2_tree") || has("logbase") || has("_beams.") ||
        has("woodcut") || has("woodend") || has("wooddesign") || has("postdesign") || has("_bamboo.")) return Surface::Wood;
    if (has("dirt") || has("ground") || has("sand.") || has("riverbed") || has("bank.") || has("boarmud") ||
        has("waterbed")) return Surface::Earth;
    return Surface::Plain;
}

bool Source::Valid() const
{
    if (width < 8 || height < 8 || width > 512 || height > 512 ||
        !std::has_single_bit(unsigned(width)) || !std::has_single_bit(unsigned(height))) return false;
    const size_t count = width*height;
    switch (format) {
        case Format::RGBA8: return !split && indices.size() == count*4 && palette.empty();
        case Format::CMPR: return indices.size() == count/2 && palette.size() == (split ? count : 0);
        case Format::C4: return indices.size() == count/2 && palette.size() == (split ? 64 : 32);
        case Format::C8: return indices.size() == count && palette.size() == (split ? 1024 : 512);
    }
    return false;
}

int Source::Scale() const
{
    if (width > 256 || height > 256) return 2;
    if (width*height <= 16384) return 4;
    return surface == Surface::Painted || surface == Surface::Landscape || surface == Surface::Scales ? 2 : 4;
}

static bool Illustrated(Surface surface)
{
    return surface == Surface::Illustration || surface == Surface::Cape;
}

bool Source::Enlarge() const
{
    return surface == Surface::Gauge || surface == Surface::Landscape || Illustrated(surface) ||
           (surface == Surface::Portrait && !split);
}
size_t Source::Bytes() const
{
    // The colour vector reserves six bytes per full-size pixel, including
    // its mip chain. A separate alpha map takes at most as much again.
    return indices.size() + palette.size() + size_t(width)*height*Scale()*Scale() * (split ? 12 : 6);
}

namespace {
#include "brushes.inc"

float Bits(int word, int shift, int bits)
{
    const int mask = (1 << bits) - 1;
    return float((word >> shift) & mask) / mask;
}

Dot RGB565(int word)
{
    const unsigned r = word >> 11, g = (word >> 5) & 63, b = word & 31;
    return {(r*8 + r/4)/255.f, (g*4 + g/16)/255.f, (b*8 + b/4)/255.f, 1};
}

// Each 8x8 CMPR tile has four 4x4 blocks in reading order. Colour indices
// within one byte go from left to right, most significant pair first.
void Unpack(const Source& s, std::vector<Dot>& dots)
{
    for (int y = 0; y < s.height; y += 4) for (int x = 0; x < s.width; x += 4) {
        const int tile = (y/8*(s.width/8)+x/8)*32;
        const auto* p = s.indices.data()+tile+(y%8)*4+(x%8)*2;
        const int a = p[0]*256+p[1], b = p[2]*256+p[3];
        const Dot first = RGB565(a), second = RGB565(b);
        // GX truncates its 5:3 interpolation of the expanded endpoints.
        auto mix = [=](Dot u, Dot v) {
            Dot m = Mix(u,v,a > b ? 0.375f : 0.5f);
            auto cut = [](float f) { return std::floor(f*255+0.0001f)/255.f; };
            return Dot{cut(m.r),cut(m.g),cut(m.b),1};
        };
        Dot colors[] = {first,second,mix(first,second),mix(second,first)};
        if (a <= b) colors[3].a = 0;
        for (int j = 0; j < 4; ++j) for (int i = 0; i < 4; ++i) {
            Dot c = colors[(p[4+j] >> (6-2*i)) & 3];
            if (s.split) c.a = s.palette[((y+j)/4*(s.width/8)+x/8)*32+j*8+x%8+i]/255.f;
            dots[(y+j)*s.width+x+i] = c;
        }
    }
}

// On the 16-colour cape, alternating indices encode intermediate shades.
// Smooth each row and column before enlargement, with a 1:2:1 filter.
void Undither(std::vector<Dot>& dots, int width, int height)
{
    auto smooth = [](Dot* line, int count, int step) {
        Dot previous = *line;
        for (int i = 0; i < count; ++i) {
            Dot& center = line[i * step];
            const Dot next = i+1 < count ? line[(i+1) * step] : center;
            const Dot result = (previous + center*2.f + next) * 0.25f;
            previous = center;
            center = result;
        }
    };
    for (int y = 0; y < height; ++y) smooth(dots.data() + y*width, width, 1);
    for (int x = 0; x < width; ++x) smooth(dots.data() + x, height, width);
}

std::vector<Dot> Decode(const Source& s)
{
    std::vector<Dot> dots(s.width * s.height);
    if (s.format == Format::CMPR) {
        Unpack(s,dots);
        return dots;
    }
    if (s.format == Format::RGBA8) {
        // RGBA8 is stored in 4x4 tiles. Alpha/red come first, then green/blue.
        for (int y = 0; y < s.height; ++y) for (int x = 0; x < s.width; ++x) {
            const int tile = (y/4 * (s.width/4) + x/4)*64;
            const auto* p = s.indices.data()+tile+2*(y%4*4+x%4);
            dots[y*s.width+x] = {p[1]/255.f,p[32]/255.f,p[33]/255.f,p[0]/255.f};
        }
        return dots;
    }
    // Either a single RGB5A3 palette or a colour and an alpha palette
    // indexed by the same texels.
    const bool four = s.format == Format::C4;
    const int colours = four ? 16 : 256;
    std::array<Dot, 256> look;
    for (int i = 0; i < colours; ++i) {
        const int word = s.palette[2*i] * 256 + s.palette[2*i+1];
        if (s.split) {
            look[i] = RGB565(word);
            look[i].a = s.palette[2*(colours+i)]/255.f;
        }
        else if (word & 32768) look[i] = {Bits(word, 10, 5), Bits(word, 5, 5), Bits(word, 0, 5), 1};
        else look[i] = {Bits(word, 8, 4), Bits(word, 4, 4), Bits(word, 0, 4), Bits(word, 12, 3)};
    }
    const int rows = four ? 8 : 4;
    for (int y = 0; y < s.height; ++y) for (int x = 0; x < s.width; ++x) {
        const int offset = (y/rows * (s.width/8) + x/8) * 32;
        const int within = y%rows * 8 + x%8;
        const int i = four ? (s.indices[offset + within/2] >> (x%2 ? 0 : 4)) & 15 : s.indices[offset + within];
        dots[y*s.width + x] = look[i];
    }
    if (four && s.surface == Surface::Cape) Undither(dots, s.width, s.height);
    return dots;
}

std::vector<Dot> Portrait(const Source& src, const std::vector<Dot>& pixels)
{
    std::vector<float> input(pixels.size()*3);
    for (size_t i = 0; i < pixels.size(); ++i) {
        input[i*3] = pixels[i].r;
        input[i*3+1] = pixels[i].g;
        input[i*3+2] = pixels[i].b;
    }
    const auto enlarged = enlarger::Enlarge(input, src.width, src.height);
    // Large portraits would exceed GX's 1024-pixel limit at 4x. Keep
    // the detail from inference by filtering the output down to 2x.
    const int scale = src.Scale(), step = enlarger::kTimes / scale;
    const int width = src.width * scale, height = src.height * scale;
    std::vector<Dot> out(width*height);
    for (int y = 0; y < height; ++y) for (int x = 0; x < width; ++x) {
        Dot c{};
        for (int j = 0; j < step; ++j) for (int i = 0; i < step; ++i) {
            const int index = 3*((step*y+j)*width*step + step*x+i);
            c = c + Dot{enlarged[index],enlarged[index+1],enlarged[index+2],1};
        }
        out[y*width+x] = c * (1.f/(step*step));
    }
    return out;
}

// Keep the enlarged brush strokes within the colours of the four original
// texels around them. This also keeps solid fills flat near a texture border.
Dot LocalColours(Dot sample, Dot a, Dot b, Dot c, Dot d)
{
    auto keep = [&](float Dot::*channel) {
        const auto [lo,hi] = std::minmax({a.*channel,b.*channel,c.*channel,d.*channel});
        return std::clamp(sample.*channel,lo,hi);
    };
    return {keep(&Dot::r),keep(&Dot::g),keep(&Dot::b),sample.a};
}

// The green iris occupies a small part of a complete eye map. The violet
// one has its own map. Paint fibres and catchlights in the local disc so
// they continue to follow the animation, including the eyelids.
Dot Iris(Dot c, float u, float v, bool green)
{
    const float x = (u-0.5f)/(green ? 0.164f : 0.49f);
    const float y = (v-0.5f)/(green ? 0.142f : 0.49f);
    const float r = std::sqrt(x*x + y*y);
    if (r >= 1.07f) return c;
    const float t = std::atan2(y,x);
    const float spokes = 0.09f*std::sin(41*t+3*r)+0.06f*std::sin(77*t-4*r)+0.05f*std::sin(16*t+0.8f);
    const float arc = Smooth(-0.45f,0.65f,y) * Smooth(0.99f,0.69f,r);
    const Dot centre = green ? Dot{0.72f,0.53f,0.09f,1} : Dot{0.79f,0.26f,0.55f,1};
    const Dot outer = green ? Dot{0.053f,0.46f,0.28f,1} : Dot{0.22f,0.108f,0.52f,1};
    const Dot glow = green ? Dot{0.16f,0.52f,0.08f,0} : Dot{0.47f,0.22f,0.34f,0};
    Dot colour = Darker(Mix(centre,outer,Smooth(0.28f,0.73f,r)),0.69f+spokes+0.27f*y) + glow*arc;
    const float pupil = green ? 0.36f : 0.345f;
    colour = Mix({0.022f,0.012f,0.055f,1},colour,Smooth(pupil-0.02f,pupil+0.02f,r));
    colour = Mix(colour,{0.075f,0.05f,0.11f,1},Smooth(0.76f,0.962f,r));
    Dot paint = Mix(c,colour,(green ? 0.76f : 0.82f)*Smooth(1.065f,0.89f,r));
    auto spot = [&](float cx, float cy, float size) {
        const float a = (x-cx)/size, b = (y-cy)/size;
        return Smooth(1.3f,0.64f,a*a+b*b);
    };
    const float glint = spot(-0.4f,-0.38f,0.174f)+0.84f*spot(0.30f,0.4f,0.077f);
    paint = Mix(paint,{0.95f,1,1,1},glint);
    paint.a = c.a;
    return paint;
}

struct Brush {
    const uint8_t* tile;
    float strength;
    bool wraps;
};
Brush Select(Surface kind)
{
    switch (kind) {
        case Surface::Grass: return {kGrass, 0.84f, true};
        case Surface::Stone: return {kStone, 0.58f, true};
        case Surface::Earth: return {kEarth, 0.62f, true};
        case Surface::Snow: return {kSnow, 0.25f, true};
        case Surface::Water: return {kRipple, 0.64f, true};
        case Surface::Wood: return {kBark, 0.72f, true};
        case Surface::Hair: return {kBark, 0.78f, false};
        case Surface::Cloth: return {kLinen, 0.42f, false};
        case Surface::Leaves: return {kLeaves, 0.50f, false};
        case Surface::Plume: return {kPlume, 0.46f, false};
        case Surface::Pearl: return {kPearl, 0.55f, true};
        case Surface::Scales: return {kScales, 0.65f, true};
        case Surface::Rope: return {kRope, 0.72f, true};
        case Surface::Landscape: return {kLinen, 0.048f, false};
        default: return {nullptr, 0, false};
    }
}

float Relief(const uint8_t* tile, int x, int y) { return (tile[256*(y&255) + (x&255)] - 128) / 255.f; }
Dot Detail(Dot c, const Brush& brush, int x, int y)
{
    if (!brush.tile) return c;
    float height = Relief(brush.tile, x, y);
    // A second scale breaks up straight seams and repeated patterns. Moss in
    // the cliff painting gets the same loose strokes as the plateau above it.
    height += 0.44f * Relief(brush.tile, 2*x+83, 2*y+51);
    if (brush.tile == kStone) {
        const float moss = Smooth(0.02f, 0.15f, std::min(c.g - c.r, c.g - c.b));
        height += moss * (Relief(kGrass, x, y) - height*0.78f);
    }
    const float h = height * brush.strength;
    const float t = 1 + h;
    const float sun = std::max(0.f, h);
    return {c.r*t + sun*0.11f, c.g*t + sun*0.08f, c.b*t + sun*0.035f, c.a};
}

void Mips(Image& image, bool alpha = true)
{
    int width = image.width, height = image.height;
    size_t from = 0;
    // One more level beyond what most views need. Avoid colour bleeding
    // through the alpha of leaves when filtering the small levels.
    while (width > 2 && height > 2 && image.levels < 9) {
        const size_t next = image.pixels.size();
        image.pixels.resize(next + width*height);
        const uint8_t* top = image.pixels.data()+from;
        uint8_t* dst = image.pixels.data()+next;
        for (int y = 0; y < height; y += 2) for (int x = 0; x < width; x += 2, dst += 4) {
            const auto* a = top + 4*(y*width+x);
            const auto* b = a + 4*width;
            if (!alpha) {
                for (int j = 0; j < 4; ++j) dst[j] = (a[j]+a[j+4]+b[j]+b[j+4]+2)/4;
                continue;
            }
            const int w = a[3]+a[7]+b[3]+b[7];
            for (int j = 0; j < 3; ++j)
                dst[j] = (a[j]*a[3] + a[j+4]*a[7] + b[j]*b[3] + b[j+4]*b[7] + w/2) / std::max(1,w);
            dst[3] = (w+2)/4;
        }
        width /= 2;
        height /= 2;
        from = next;
        ++image.levels;
    }
}
}

Image ReliefMap()
{
    Image image{256, 256, 1};
    image.pixels.reserve(256*256*6);
    for (int i = 0; i < 256*256; ++i)
        image.pixels.insert(image.pixels.end(), {kGrass[i], kStone[i], kBark[i], kSnow[i]});
    Mips(image, false);
    return image;
}

Image Paint(const Source& src)
{
    if (!src.Valid()) return {};
    const int scale = src.Scale(), width = src.width*scale, height = src.height*scale;
    const Brush brush = Select(src.surface);
    const auto dots = Decode(src);
    const bool gauge = src.surface == Surface::Gauge;
    const bool portrait = src.Enlarge();
    const auto high = portrait ? Portrait(src, dots) : std::vector<Dot>();
    std::vector<Dot> coverage;
    if (gauge) {
        std::vector<Dot> alpha;
        for (const Dot& p : dots) alpha.push_back({p.a,p.a,p.a,1});
        coverage = Portrait(src,alpha);
    }
    // Separable cubic interpolation with periodic borders for repeating surfaces.
    const auto taps = [=](int x) { return TapsAt((x + 0.5f)/scale - 0.5f); };
    auto bound = [=](int x, int side) { return brush.wraps ? x & (side - 1) : std::clamp(x, 0, side-1); };
    std::vector<Dot> horizontal(width*src.height);
    for (int x = 0; x < width; ++x) {
        const Taps t = taps(x);
        for (int y = 0; y < src.height; ++y) {
            Dot sum{};
            for (int k = 0; k < 4; ++k) sum = sum + dots[y*src.width + bound(t.first+k, src.width)] * t.weights[k];
            horizontal[y*width+x] = sum;
        }
    }
    Image image = {width, height, 1};
    image.pixels.reserve(width*height*6);
    image.pixels.resize(width*height*4);
    uint8_t* out = image.pixels.data();
    for (int y = 0; y < height; ++y) {
        const Taps t = taps(y);
        const Dot* row[4];
        for (int k = 0; k < 4; ++k) row[k] = &horizontal[bound(t.first+k, src.height)*width];
        for (int x = 0; x < width; ++x, out += 4) {
            Dot c{};
            for (int k = 0; k < 4; ++k) c = c + row[k][x] * t.weights[k];
            if (portrait) {
                const float alpha = c.a;
                // Painted panoramas join edge to edge. The last few texels
                // retain their original border, free of network padding.
                const int edge = std::min({x, y, width-1-x, height-1-y});
                const float strength = src.surface == Surface::Landscape ? 0.76f*Smooth(0,10,float(edge)) : 0.91f;
                c = Mix(c, high[y*width+x], strength);
                c.a = gauge ? alpha*0.22f + 0.78f*coverage[y*width+x].r : alpha;
                if (Illustrated(src.surface)) {
                    const int left = taps(x).first+1;
                    const int x0 = bound(left,src.width), x1 = bound(left+1,src.width);
                    const int y0 = bound(t.first+1,src.height)*src.width, y1 = bound(t.first+2,src.height)*src.width;
                    c = LocalColours(c,dots[y0+x0],dots[y0+x1],dots[y1+x0],dots[y1+x1]);
                }
            }
            if (src.surface == Surface::Eye || src.surface == Surface::Iris)
                c = Iris(c,(x+0.5f)/width,(y+0.5f)/height,src.surface == Surface::Eye);
            c = Limited(Detail(c, brush, x, y));
            out[0] = uint8_t(c.r*255+0.5f);
            out[1] = uint8_t(c.g*255+0.5f);
            out[2] = uint8_t(c.b*255+0.5f);
            out[3] = uint8_t(c.a*255+0.5f);
        }
    }
    Mips(image);
    if (src.split) {
        image.mask.resize(image.pixels.size());
        for (size_t i = 0; i < image.pixels.size(); i += 4) {
            std::fill_n(image.mask.data()+i, 4, image.pixels[i+3]);
            image.pixels[i+3] = 255;
        }
    }
    return image;
}
}
