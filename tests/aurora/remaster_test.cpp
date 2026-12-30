// Tiny GX fixtures for the optional art. No game data, window or GPU.
#include "gx_curve.h"
#include "gx_ground.h"
#include "game/level.h"
#include "gx_finish.h"
#include "gx_main.h"
#include "gx_paint.h"
#include "gx_scenery.h"
#include "gx_geode.h"
#include "gx_props.h"
#include "gx_slopes.h"
#include "gx_banks.h"
#include "game/gx.h"
#include "game/model.h"
#include "game/texture.h"
#include "port/between.h"
#include "port/sdk.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <span>

namespace {
using namespace gx_finish;
gx_main::Look look;
bool openPicture;
void Check(bool ok, const char* why)
{
    if (ok) return;
    std::fprintf(stderr,"remaster_test failed: %s\n",why);
    std::exit(1);
}

void Geodes()
{
    using gx_scenery::Geode;
    Check(Geode("ALCHMY_Crystal10Shape", "geode.tga", 73, LEVEL_ST1D1) == "geode_lake", "lake geode");
    Check(Geode("geode_purpleShape", "geode_purple.tga", 73, LEVEL_ST2RAA) == "geode_plum", "purple geode");
    Check(Geode("geode_blueShape", "geode_blue.tga", 73, LEVEL_ST2RAA) == "geode_cobalt", "blue geode");
    Check(Geode("geode_blueShape", "geode_blue.tga", 73, LEVEL_ST2RWA) == "geode_dream", "rift blue geode");
    Check(Geode("dream_geode1Shape", "geode_blue.tga", 73, LEVEL_ST2RWB) == "geode_dream", "dream geode");
    Check(Geode("geode_purple_ntmare19Shape", "geode_purple_nightmare.tga", 73, LEVEL_ST1N4) == "geode_night",
          "nightmare geode");
    Check(Geode("crystal_pc0Shape", "geode.tga", 10, LEVEL_ST1D1) == "geode_lake_0", "lake fragment");
    Check(Geode("geodeP_pc1Shape", "geode_blue.tga", 22, LEVEL_ST2RAA) == "geode_cobalt_1", "blue fragment with purple name");
    Check(Geode("geodeP_pc1Shape", "geode_purple.tga", 22, LEVEL_ST1D2) == "geode_plum_1", "purple fragment");
    Check(Geode("geodeB_pc7Shape", "geode_blue.tga", 5, LEVEL_ST2RWC) == "geode_dream_7", "rift fragment");
    Check(Geode("geodeP_nm_pc3Shape", "geode_purple_nightmare.tga", 16, LEVEL_ST1N4) == "geode_night_3",
          "nightmare fragment");
    Check(Geode("geodeP_pc8Shape", "geode_purple.tga", 5, LEVEL_ST1D2).empty(), "unknown fragment");
    Check(Geode("geode_blueShape", "geode_purple.tga", 73, LEVEL_ST2RAA).empty(), "mismatched geode paint");
    Check(Geode("ShardShape", "crystal_shard_purple.tga", 8, LEVEL_ST1D1).empty(), "loose drops stay original");
}

void Props()
{
    using namespace gx_props;
    Check(Rigid("Brk_dream_bob15Shape","dreambob_bubble.tga",263) == "dream_bob", "Dream Bob");
    Check(Rigid("polySurfaceShape234","dreambob_stem.tga",263) == "dream_bob", "Dream Bob alias");
    Check(Rigid("polySurfaceShape234","other.tga",263).empty(), "shared Maya names need matching paint");
    Check(Rigid("Brkdreampc-0Shape","dreambob_guts.tga",18).empty(), "reject a signed part index");
    Check(Rigid("Brkdreampc0Shape","dreambob_guts.tga",18) == "dream_bob_0", "valid zero-based fragment");
    Check(Rigid("Brkdreampc4Shape","dreambob_guts.tga",14) == "dream_bob_4", "broken bulb");
    Check(Rigid("CageSmallAShape13","cagewooda.tga",36) == "cage_small_13", "small cage last stake");
    Check(Rigid("CageLargeAShape2","cagerope.tga",18) == "cage_large_2", "large cage rope");
    Check(Rigid("CageLargeAShape02","cagerope.tga",18).empty(), "unknown cage numbering");
    Check(Rigid("CageLargeAShape14","cagerope.tga",18).empty(), "unknown cage debris");
    Check(Rigid("WoodyDoorShape","wgatemask.tga",417) == "woody_door", "masked door");
    Check(Rigid("Lrg_woodydoorShape","swampwood.tga",418).empty(), "keep the large arch");
    Check(Rigid("faceShape","wgatemask.tga",174) == "woody_mask", "arena mask");
    Check(Rigid("faceShape","other.tga",174).empty(), "leave other faces alone");
    Check(Rigid("wooddoorAShape22","wgatewood.tga",36) == "woody_door_22", "door stake");
    Check(Rigid("hw_gateAShape3","swampwood.tga",40).empty(), "gap in A gate numbering");
    Check(Rigid("hw_gateBShape3","swampwood.tga",40) == "woody_gate_6", "B gate renumbered");
    Check(Rigid("ThornBpiece12Shape","nightmare_thorns.tga",6) == "thorn_c_12", "thorn mesh letters differ");
    Check(Rigid("ThornB_pc2Shape","nightmare_thorns.tga",6) == "thorn_c_10", "river thorn order");
    Check(Rigid("TowerpieceShape8","nightmare_thrnbsh.tga",17) == "nightmare_thorn_8", "talon debris");
    Check(Rigid("polySurfaceShape666","vertstone.tga",1050) == "nightmare_tower", "nightmare tower");
    Check(Rigid("ShrineShape","shr_edge.tga",905) == "shrine", "shrine body");
    Check(Rigid("ElephantGate_00Shape1","swampwoodcut.tga",1197) == "elephant_gate", "elephant gate posts");
    Check(Rigid("eyesShape","shr_edge.tga",80).empty(), "separate shrine eyes");
    Check(Rigid("SquirrelTotemShape","squirreltotemlogo.tga",1859) == "idol_squirrel", "mountain totem");
    Check(Rigid("Projector105Shape","pt_wood01.tga",82) == "planet_projector_105", "projector strut");
    Check(Rigid("GondolaPoleShape","jbpost.tga",168) == "planet_gondola_pole", "gondola support");
    Check(Rigid("Curl_4Shape","swirl.tga",24) == "rift_curl_4", "curl shoulder");
    Check(Rigid("eyeball_P_0Shape","nm_eyeball.tga",276) == "rift_eye_float", "floating eye");
    Check(Rigid("Teeth2Shape462","tooth.tga",85) == "rift_tooth_side", "side teeth");
    Check(Rigid("DreamRiftShape","swirl.tga",48).empty(), "keep the portal layers");
    Check(Rigid("Tent_B_7Shape","tooth.tga",48).empty(), "keep tentacle teeth");
    Check(Rigid("catbreakShape20","catapultskin.tga",117) == "catbreak_20", "catapult wheel");
    Check(Rigid("catbreak20Shape","catapultskin.tga",117).empty(), "no guessed catapult aliases");
    Check(Rigid("EXBarrelA7Shape","exbarrel.tga",14) == "powder_barrel_7", "alternate barrel stave");
    Check(Rigid("EXBarrelA7Shape","tv_barkboards.tga",15) == "powder_barrel_7", "barrel stave");
    Check(Rigid("catbreak9ShapeX","log.tga",18).empty(), "no extra suffix");
    Check(Rigid("catbreak999999999999999999Shape","log.tga",18).empty(), "invalid index");
    Check(Rigid("bola_headShape","bolahead_gray.tga",159) == "bola_head", "loose bola head");

    const auto cat = Rig("Catapult","smallhorn.tga",1321,15);
    Check(cat.size() == 11 && cat.front().bone == 2 && cat.back().bone == 14, "catapult moving parts");
    Check(Rig("Catapult","smallhorn.tga",1321,14).empty(), "reject partial skeleton");
    Check(Rig("Catapult","smallhorn.tga",1320,15).empty(), "reject unknown body");
    Check(Rig("PropBolaHeads","tk_leather.tga",196,2).empty(), "cutscene arm stays");
    const auto launched = Rig("Bolas","tk_leather.tga",196,2);
    const auto cinematic = Rig("propBolas","tk_leather.tga",196,2);
    Check(launched.size() == 1 && launched[0].mesh == "bolas" && launched[0].bone == 1, "launched bolas");
    Check(cinematic.size() == 1 && cinematic[0].mesh == "prop_bolas" && cinematic[0].bone == 1, "cutscene orientation");
    Check(Rig("Bolas","other.tga",196,2).empty(), "only the leather sling");
    Check(Rig("EXBarrel_meshShape","tv_barkboards.tga",82,2).size() == 1, "barrel");
    const auto hive = Rig("Beehive_meshShape","beehive02.tga",192,3);
    Check(hive.size() == 2 && hive[0].bone == 1 && hive[1].bone == 2, "stalk and swinging nest");

    for (const char* id : {"powder_barrel", "cage_large", "woody_gate", "woody_door", "dream_bob", "rift_curl"}) {
        const auto whole = Lighting(id, LEVEL_ST1D1);
        const auto piece = Lighting(std::string(id) + "_1", LEVEL_ST1D1);
        Check(whole.tint == piece.tint && whole.glow == piece.glow, "fragments keep their parent's paint");
        Check(piece.glow < 1, "breaking a prop does not create pickup lights");
    }
    Check(Lighting("woody_door", LEVEL_ST1D3).tint < Lighting("woody_door", LEVEL_ANMLTMPL).tint,
          "masked door in the shade of Gloomleaf Swamp");
    const auto dome = Lighting("planet_projector_106", LEVEL_PLNTRM1B);
    Check(dome.tint < Lighting("planet_projector", LEVEL_PLNTRM1B).tint &&
          dome.tint == Lighting("planet_projector_105", LEVEL_PLNTRM1B).tint &&
          dome.tint == Lighting("planet_projector_107", LEVEL_PLNTRM1B).tint,
          "all three fittings share the shadow under the Planetarium globe");
    Check(Lighting("prop_bolas", LEVEL_DRMTWR).glow > Lighting("bolas", LEVEL_ST2RAB).glow,
          "pale sling against the Dream Guardian sky");

    // A GX pose and a rotated camera. Keep each mesh in its
    // own bind coordinates, including its offset from the turning joint.
    const gx_scenery::Mesh test{"joint",0,0,3,{-1,2,3, 2,4,5}};
    const float pose[] = {0,-1,0,20, 1,0,0,8, 0,0,2,-12};
    const gx_scenery::Matrix eye{0,0,-1,0, 0,1,0,0, 1,0,0,0, 7,3,2,1};
    const auto m = Mount(test,pose,eye);
    Check(m == gx_scenery::Matrix{0,2,0,0, 0,0,4,0, 10,0,0,0, 1,10,-16,1}, "packed mesh through bone and camera");
}

void PaintedDetails()
{
    // The painted designs should survive the upscale without a material overlay.
    for (auto name : {"mj_dress.tga","tk_dragon_cape.tga","tk_cat_capeinside.tga","geode.tga",
                      "geode_blue.tga","geode_purple_nightmare.tga","crystalspawnergreen.tga","crystal_shard_red.tga"}) {
        Source plain{Classify(name),8,8,Format::C4,false};
        plain.indices.resize(32);
        plain.palette.resize(32);
        plain.palette[0] = 0xb5;
        plain.palette[1] = 0xad;
        const Image image = Paint(plain);
        Check(plain.surface != Surface::Plain && image.width == 32, name);
        for (auto p = image.pixels.begin(); p != image.pixels.end(); p += 4)
            Check(p[0] == 107 && p[1] == 107 && p[2] == 107 && p[3] == 255, name);
    }

    // A checkerboard on the cape represents an intermediate shade of the cloth.
    Source cape{Classify("tkcape.tga"),8,8,Format::C4,false};
    cape.palette.resize(32);
    cape.palette[0] = 0xfc;
    cape.palette[2] = 0x80;
    cape.palette[3] = 0x1f;
    for (int y = 0; y < 8; ++y)
        cape.indices.insert(cape.indices.end(),4,y % 2 ? 0x01 : 0x10);
    const Image cloth = Paint(cape);
    Check(cloth.width == 32 && cloth.height == 32, "cape upscale");
    for (int y = 8; y < 24; ++y) for (int x = 8; x < 24; ++x) {
        const auto* p = cloth.pixels.data()+4*(y*32+x);
        Check(std::abs(p[0]-128) <= 1 && p[1] == 0 && std::abs(p[2]-128) <= 1 && p[3] == 255, "cape dither");
    }

    // The highlight on a crystal facet is a gradient across a tiny map.
    // A linear ramp in green should stay smooth, even across the alpha edge.
    Source vein{Classify("crystalspawneryellow.tga"),8,8,Format::C8,true};
    vein.indices.resize(64);
    vein.palette.resize(1024);
    for (int i = 0; i < 64; ++i) {
        vein.indices[i] = i;
        vein.palette[2*i] = 0xf8 | (i%8);
        vein.palette[2*i+1] = 0x60;
        vein.palette[512+2*i] = i < 32 ? 193 : 24;
    }
    const Image crystal = Paint(vein);
    Check(crystal.width == 32 && crystal.height == 32 && crystal.mask.size() >= 4*32*32 &&
          crystal.mask.front() == 193 && crystal.mask[4*31*32] == 24,
          "separate crystal coverage");
    for (int y = 0; y < 32; ++y) for (int x = 8; x < 24; ++x) {
        const auto* p = crystal.pixels.data()+4*(y*32+x);
        const int delta = p[1] - (p-4)[1];
        Check(p[0] == 255 && p[2] == 0 && p[3] == 255 && std::abs(delta-8) <= 1,
              "smooth crystal highlights");
    }
    vein.surface = Surface::Illustration;
    Check(crystal.mask == Paint(vein).mask,"crystal mask and all mip levels keep their coverage");
}

void Textures()
{
    // Even and odd texels use different halves of a C4 byte.
    Source c4{Surface::Painted,8,8,Format::C4,false};
    c4.indices.resize(32,0x12);
    c4.palette.resize(32);
    c4.palette[2] = 0xfc;  // opaque red (RGB555)
    c4.palette[4] = 0x40;  // 4/7 coverage, blue (A3RGB4)
    c4.palette[5] = 0x0f;
    const Image four = Paint(c4);
    Check(four.width == 32 && four.height == 32 && four.levels == 5,"C4 size and mip count");
    Check(four.pixels[0] == 255 && four.pixels[2] == 0 && four.pixels[3] == 255,"C4 high nibble");
    Check(four.pixels[4*5+2] > 235 && std::abs(int(four.pixels[4*5+3])-146) < 7,"C4 low nibble and A3");
    Check(four.pixels.size() == 4*(32*32+16*16+8*8+4*4+2*2),"mip extents");
    c4.palette[4] = 0;
    const Image edge = Paint(c4);
    Check(edge.pixels[edge.pixels.size()-4] > 170,"transparent blue kept out of red mip");

    Source c8{Surface::Painted,16,8,Format::C8,true};
    c8.indices.resize(128);
    std::fill_n(c8.indices.begin()+32,32,255);  // tile at (8,0)
    c8.palette.resize(1024);
    c8.palette[510] = 0x07;
    c8.palette[511] = 0xe0;
    c8.palette[1022] = 123;
    const auto eight = Paint(c8);
    const int right = 4*56;
    Check(eight.pixels[right+1] == 255 && eight.pixels[right+3] == 255 && eight.mask[0] == 0,"C8 tile and RGB565");
    Check(eight.mask.size() == eight.pixels.size() && eight.mask[right] == 123 && eight.mask[right+3] == 123,"IA8 mask");

    Source rgba{Surface::Painted,8,8,Format::RGBA8,false};
    rgba.indices.resize(256);
    for (int i = 0; i < 32; i += 2) {
        rgba.indices[128+i] = 29;
        rgba.indices[129+i] = 50;
        rgba.indices[160+i] = 71;
        rgba.indices[161+i] = 89;
    }
    const auto full = Paint(rgba);
    const int left = 4*32*28;
    Check(full.pixels[left] == 50 && full.pixels[left+1] == 71 && full.pixels[left+2] == 89 && full.pixels[left+3] == 29,
          "RGBA8 tile and plane order");

    Source block{Surface::Painted,8,8,Format::CMPR,true};
    block.indices.resize(32);
    block.indices[0] = 0xf8; // red, green, and their two mixtures
    block.indices[2] = 0x07;
    block.indices[3] = 0xe0;
    block.indices[8] = 0x00;
    block.indices[9] = 0x1f;
    block.palette.resize(64,101);
    std::fill_n(block.palette.begin()+32,32,211);
    const auto cmp = Paint(block);
    Check(cmp.pixels[0] == 255 && cmp.pixels[4*27+2] == 255, "CMPR block order");
    Check(cmp.mask[0] == 101 && cmp.mask[left] == 211, "CMPR second image has its own tiles");
    block.split = false;
    block.palette.clear();
    block.indices[11] = 0xff;  // second endpoint above first enables transparent index
    std::fill_n(block.indices.begin()+4,4,0xaa);
    std::fill_n(block.indices.begin()+12,4,0xff);
    const auto blend = Paint(block);
    Check(blend.pixels[0] == 159 && blend.pixels[1] == 95 && blend.pixels[4*27+3] == 0, "CMPR GX blend and transparent block");
    block.split = true;
    block.palette.resize(64,101);
    block.palette.pop_back();
    Check(!block.Valid(), "short alpha image rejected");
    c4.indices.pop_back();
    Check(!c4.Valid(), "short index image rejected");
    Check(Classify("tk_eye.tga") == Surface::Eye && Classify("bit04_001.tga") == Surface::Plain, "identity of named maps");
}

void Landscape()
{
    using namespace gx_geometry;
    gx_sun::Slopes slopes(5);
    const Point a{0,0,0}, b{0,0,1}, c{1,0,0}, d{-1,0.5f,0}, e{0,-1,0};
    const Point left = slopes.Add({0,1,2},a,b,c);
    const Point right = slopes.Add({1,0,3},b,a,d);
    const Point wall = slopes.Add({0,1,4},a,b,e);
    const Point smooth = slopes.At(0,left);
    Check(smooth.x > 0.2f && smooth.y > 0.95f, "round the slope between triangles");
    Check(Dot(smooth,slopes.At(0,right)) > 0.9999f, "same normal on both sides of a seam");
    Check(Dot(wall,slopes.At(0,wall)) > 0.9999f, "preserve a steep ledge");
    const auto packed = slopes.Pack({0,1,2},left);
    Check(unsigned(packed[0]) >> 16 == 128 && unsigned(packed[1]) >> 16 == 255, "upright third corner");
    Check((unsigned(packed[0])&255) > 145 && (unsigned(packed[0])&255) == (unsigned(packed[0])>>8&255), "packed smooth corners");
}

void Banks()
{
    // Two four-vertex strips meet on a vertical fold. They use the
    // same positions at the fold but start their textures independently.
    using gx_geometry::Point;
    Point xyz[]{{-3,-3,0},{-3,3,0},{0,-3,1.5f},{0,3,1.5f},{3,-3,0},{3,3,0}};
    float uv[][2]{{0,0},{0,1},{1,0},{1,1}};
    U8 colors[][4]{{10,20,30,250},{20,30,40,255}};
    void* set = colors;
    char name[32] = "alpsnow.tga";
    TexBind bind{};
    Gx__Material(1,&bind,name);
    Material mat{};
    mat.count = 1;
    mat.stages[0].texture = 1;
    struct Lists {
        ModelBatch b{};
        U8 list[27] = {0x99,0,4, 0,0,0,0,0,0, 0,1,0,1,0,1, 0,2,0,0,0,2, 0,3,0,1,0,3};
    } west, east;
    for (auto* side : {&west,&east}) {
        auto& b = side->b;
        b.material = &mat;
        b.hostList = offsetof(Lists,list);
        b.hostListSize = sizeof side->list;
        b.hostFormat = 0x33;
        b.hostCount = 4;
        b.hostStride = 6;
        b.hostVertices = b.hostList+3;
    }
    for (int i = 4; i < 27; i+=6) east.list[i] += 2;
    west.b.next = &east.b;
    Model m{};
    m.content = 1;
    m.flags = 0x4430;
    strcpy(m.name,"RAA_ParentShape Merged");
    m.positionCount = 6;
    m.positions = xyz;
    m.texCoordCount = 4;
    m.texCoords = uv;
    m.colorCount = 2;
    m.colorSetCount = 1;
    m.colorSets = &set;
    m.batchCount = 2;
    m.batches = &west.b;
    const auto* bank = gx_banks::Get(m);
    Check(bank && bank->points.size() > 6 && bank->lists.size()==2,"round the snow bank");
    Check(!memcmp(bank->points.data(),xyz,sizeof xyz),"outer sector edges stay fixed");
    unsigned shared = 0;
    for (unsigned side = 0; side < 2; ++side) {
        const auto& patch = bank->patches[side];
        const U8* list = patch.commands.data();
        Check(list[0] == 0x91 && gx_geometry::Index(list+1,3)==3*patch.triangles.size(),"submit all new triangles");
        unsigned found = 0;
        for (size_t i = 0; i < patch.triangles.size()*3; ++i) {
            auto* v = list+3+i*6;
            unsigned j = gx_geometry::Index(v,3);
            Check(j == patch.triangles[i/3][i%3],"light and camera agree");
            Point p = bank->points.at(j);
            if (std::abs(p.x)>0.01f || std::abs(p.y)>0.01f) continue;
            Check(p.z > 0.7f && p.z < 1.49f,"round the point of the fold");
            Check(bank->uv.at(gx_geometry::Index(v+4,3))[0] == 1-side,"preserve the texture seam");
            found = j;
        }
        Check(found && (!side || shared == found),"snow banks meet without gaps");
        shared = found;
    }
    // A second material on the west strip represents the ice slide.
    // Both snow strips must keep the shared edge flush with that overlay.
    Lists slide = west;
    Material ice{};
    ice.count = 1;
    ice.stages[0].texture = 2;
    slide.b.material = &ice;
    slide.b.next = nullptr;
    east.b.next = &slide.b;
    ++m.batchCount;
    ++m.content;
    bank = gx_banks::Get(m);
    Check(bank && bank->lists.size() == 3 && !bank->lists[2].list, "keep the original ice strip");
    Check(bank->points.size() == 6 && !memcmp(bank->points.data(),xyz,sizeof xyz), "keep the rock under the slide");
    Check(bank->patches[0].triangles.size() == 2 && bank->patches[1].triangles.size() == 2, "no cuts along the slide");
    ++m.content;
    m.flags &= ~kModelColors32;
    Check(!gx_banks::Get(m), "skip sectors with 16-bit colours");
    m.flags |= kModelColors32;
    east.list[4] = 9;
    ++m.content;
    Check(!gx_banks::Get(m),"invalid mountain index rejected");
    gx_banks::Clear();
    Gx__Material(1,&bind,nullptr);
}

void Rapids()
{
    // Meet at points two and three. A change of texture coordinates
    // still refers to the same stretch of river.
    gx_geometry::Point positions[]{{0,0,0},{1,0,0},{0,0,1},{1,0,1},{0,-1,2},{1,-1,2}};
    TexBind bind{};
    char name[32] = "rr1rvrwtra.tga";
    Gx__Material(1,&bind,name);
    Material mat{};
    mat.count = 1;
    mat.stages[0].texture = 1;
    struct Strip {
        ModelBatch b{};
        U8 indices[12];
    } one{{},{0,0,0, 1,0,1, 2,0,2, 3,0,3}}, two{{},{2,0,0, 3,0,1, 4,0,2, 5,0,3}};
    for (auto* b : {&one.b,&two.b}) {
        b->hostVertices = offsetof(Strip,indices);
        b->hostFormat = 0x22;
        b->hostStride = 3;
        b->hostCount = 4;
        b->material = &mat;
    }
    one.b.next = &two.b;
    U8 colors[][4]{{50,60,70,255},{50,60,70,128}};
    void* set = colors;
    Model m{};
    m.content = 1;
    m.positions = positions;
    m.positionCount = 6;
    m.flags = kModelColors32 | kModelColors;
    m.colorCount = 2;
    m.colorSetCount = 1;
    m.colorSets = &set;
    m.batches = &one.b;
    m.batchCount = 2;
    const float world[] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
    gx_scenery::Water river;
    river.ModelSurface(m,world,1);
    Check(river.vertices.size() == 6 && river.strips.size() == 10, "share river vertices between strips");
    Check(river.strips[4] == 65535 && river.strips[5] == 2 && river.strips[6] == 3, "restart without a gap");
    river.Smooth();
    const auto& points = river.vertices;
    Check(points[0].surface[1] == 255 && points[0].surface[2] == 128, "upright channel");
    for (int i : {2,3}) Check(points[i].surface[2] > 128 && points[i].surface[2] < points[5].surface[2],
                              "reflection bends across the shared crest");
    river = {};
    two.indices[1] = 1;
    river.ModelSurface(m,world,1);
    Check(river.vertices.size() == 7 && river.strips[5] != 2, "keep different coverage along the shore");
    river.Smooth();
    Check(river.vertices[river.strips[5]].surface[3] == 128, "smoothing preserves coverage");
    strcpy(name,"rr1rvrwtrb.tga");
    Gx__Material(1,&bind,name);
    river = {};
    river.ModelSurface(m,world,1);
    Check(river.vertices.size() == 6 && river.vertices[2].surface[3] == 255, "the clear parts of a wave still reflect");
    two.indices[0] = 6;
    river.ModelSurface(m,world,1);
    Check(river.vertices.size() == 6 && river.strips.size() == 10, "roll back a partial river mesh");
    strcpy(name,"fallswatera.tga");
    Gx__Material(1,&bind,name);
    float uv[][2]{{0,0},{0,1},{0.5f,0},{0.5f,1}};
    m.texCoords = uv;
    m.texCoordCount = 4;
    two.indices[0] = 2;
    two.indices[1] = 0;
    colors[1][3] = 0;
    two.indices[7] = two.indices[10] = 1;
    for (int i = 0; i < 6; ++i) positions[i] = {float(i%2),float(4-2*(i/2)),0};
    river = {};
    river.ModelSurface(m,world,0.5f);
    river.Smooth();
    Check(river.vertices.size() == 14 && river.strips.size() == 20, "spray only at the two feet of the drop");
    Check(river.vertices[0].surface[1] < river.vertices[1].surface[1] && river.vertices[4].surface[3] == 0,
          "fall follows painted width and keeps its transparent hem");
    for (int i = 6; i < 14; ++i) {
        const auto& p = river.vertices[i];
        Check(p.y == 0 && p.surface[1] == 0 && p.surface[3] == 128, "spray follows the fading instance at impact");
    }
    strcpy(name,"falls000_cv_atx.tga");
    Gx__Material(1,&bind,name);
    river = {};
    river.ModelSurface(m,world,1);
    river.Smooth();
    // This animated veil never writes depth and loses its material name
    // on the first image swap. Leave it to the original transparent draw.
    Check(river.vertices.empty(),"no second overlay on the animated front layer");
    strcpy(name,"rr2rvrwtrb.tga");
    Gx__Material(1,&bind,name);
    two.indices[7] = 0;
    river = {};
    river.ModelSurface(m,world,1);
    river.Smooth();
    Check(river.vertices.size() == 10 && river.vertices[6].x == 0, "only the painted whitecap throws spray");
    strcpy(name,"fallswatera.tga");
    Gx__Material(1,&bind,name);
    Check(river.reflectionCount == 10,"spray stays out of the reflection trace");
    positions[4].z = positions[5].z = 6;
    river = {};
    river.ModelSurface(m,world,1);
    river.Smooth();
    Check(river.vertices.size() == 6,"a continuing downhill slope is not a landing");
    positions[4].z = positions[5].z = 0;
    for (auto& p : positions) std::swap(p.y,p.z);
    river = {};
    river.ModelSurface(m,world,1);
    river.Smooth();
    Check(river.vertices.size() == 6 && river.strips.size() == 10, "flat river with the same paint has no spray");
    Gx__Material(1,&bind,nullptr);
}

std::array<TexBind,9> binds;
unsigned changed;
void Show(int id, const HostPicture* p)
{
    binds.at(id).picture = p;
    ++changed;
}

void Uploads()
{
    gx_paint::Start(true);
    look.remaster = true;
    char name[32] = "atlas\\ForestCliff.tga";
    char image[8*8*4]{};
    std::array<U8,9> used{};
    for (int id = 1; id <= 8; ++id) {
        TexBind& bind = binds[id];
        bind.image = image;
        bind.imageSize = sizeof image;
        bind.gxFormat[0] = GX_TF_RGBA8;
        bind.width = bind.height = 8;
        image[1] = char(id);
        Gx__Material(id,&bind,name);
        used[id] = id != 4;
    }
    Check(gx_paint::Name(2) == "forestcliff.tga","texture identity");
    for (int i=0; i<30; ++i) Gx__PaintTextures(Show,used.data());
    openPicture = true;
    Gx__PaintTextures(Show,used.data());
    Check(changed == 0,"skipped frames cannot accumulate uploads");
    Gx__PaintTextures(Show,used.data());
    Check(changed == 3 && binds[1].picture && binds[1].picture->width == 32,"three textures in a visible picture");
    openPicture = false;
    gBetweenOn = 1;
    Gx__PaintTextures(Show,used.data());
    Check(changed == 6 && !binds[4].picture && binds[7].picture, "recording counts and unused textures wait");
    Gx__Material(7,&binds[7],nullptr);
    Check(!binds[7].picture && gx_paint::Name(7).empty(),"releasing an id drops its painting");
    look.remaster = false;
    Gx__PaintTextures(Show,used.data());
    Check(changed == 11 && !binds[1].picture,"recover the original images at once");
    gBetweenOn = 0;
    gx_paint::Forget();
}

std::array<float,3> middle;
std::array<gx_geometry::Point,4> corners;
unsigned points;

void Irises()
{
    // Two concentric octagons with flat normals. The white of the eye
    // uses another texture on the opposite side of one outer edge.
    std::array<gx_geometry::Point,500> pos{};
    std::array<std::array<float,2>,18> uv{};
    S8 normal[][3] = {{0,0,64}};
    struct Strip {
        ModelBatch batch{};
        U8 data[15+18*7] = {8,0x50,0,0,0x1e,1, 8,0x60,0,0,0,3, 0x9b,0,0};
        void Add(unsigned point, unsigned tex)
        {
            U8* v = data+15+7*data[14]++;
            v[2] = U8(point);
            v[6] = U8(tex);
            batch.hostList = offsetof(Strip,data);
            batch.hostListSize = 15+7*data[14];
        }
    } iris, white;
    for (unsigned i = 0; i <= 8; ++i) for (unsigned j : {0,1}) {
        const unsigned id = i%8+8*j;
        const float angle = float(i%8)*0.78539816f, radius = j ? 0.5f : 0.16f;
        const float x = radius*std::cos(angle), y = radius*std::sin(angle);
        pos[id] = {x*0.04f,y*0.04f,0};
        uv[id] = {x+0.5f,y+0.5f};
        iris.Add(id,id);
    }
    pos[16] = {0.04f,0.01f,0};
    white.Add(9,16); white.Add(8,17); white.Add(16,0);
    TexBind bind{};
    Material mat{};
    mat.count = 1;
    mat.stages[0].texture = 1;
    iris.batch.material = &mat;
    iris.batch.next = &white.batch;
    Model m{};
    m.flags = kModelSkinned|kModelLit;
    m.content = 1;
    m.positions = pos.data(); m.positionCount = pos.size();
    m.normals = normal; m.normalCount = 1;
    m.texCoords = uv.data(); m.texCoordCount = uv.size();
    m.batches = &iris.batch; m.batchCount = 2;
    gx_curve::Begin(1,true);
    Check(!Gx__BindSkin(&m,1), "ordinary planar rims stay flat");
    char name[32] = "mj_iris.tga";
    Gx__Material(1,&bind,name);
    ++m.content;
    const auto* result = Gx__BindSkin(&m,1);
    Check(result && points == 516, "one point on each pupil and iris arc");
    Check(result[0].bytes == 15+32*21 && result[1].bytes == 15+2*21, "both sides of the iris are rounded");
    const auto* rim = static_cast<const U8*>(result[0].list)+15;
    const auto* other = static_cast<const U8*>(result[1].list)+15;
    unsigned shared = 0;
    for (int i = 0; i < 6; ++i) {
        const auto id = gx_geometry::Index(other+7*i+1,3);
        if (id < 500) continue;
        for (int k = 0; k < 96; ++k) if (id == gx_geometry::Index(rim+7*k+1,3)) ++shared;
    }
    Check(shared == 4, "same new position on both sides of the seam");
    const float r = std::hypot(middle[0],middle[1]);
    Check(std::abs(r-0.0064f)<1.e-6f || std::abs(r-0.02f)<1.e-6f, "midpoint lies on a circle");
    Gx__Material(1,&bind,nullptr);
    gx_curve::Clear();
}

// A lit skin. The two triangles share a curved edge across a UV seam.
// Their outer vertical edges are straight. The other edges curve forward.
void MoonPaint()
{
    gx_paint::Start(true);
    openPicture = look.remaster = true;
    std::array<U8,9> used{};
    used[1] = 1;
    TexBind& bind = binds[1];
    bind = {};
    std::array<char,256*256> image{};
    std::array<char,512> palette{};
    bind.image = image.data();
    bind.imageSize = 32*32;
    bind.width = bind.height = 32;
    bind.gxFormat[0] = GX_TF_C8;
    bind.flags = kTexBind_Palette;
    bind.tlut = palette.data();
    bind.tlutSize = palette.size();
    bind.tlutFormat[0] = GX_TL_RGB5A3;
    palette[0] = char(0x80);
    auto paint = [&](const char* file) {
        char name[32]{};
        std::strncpy(name,file,sizeof name-1);
        Gx__Material(1,&bind,name);
        Gx__PaintTextures(Show,used.data());
        return bind.picture;
    };
    Check(paint("MoonJuju\\Maps\\mj_iris.tga"),"regular iris still painted");
    Check(!paint("in\\MoonJujuAdd\\Maps\\mj_iris.tga"),"black additive iris has no second catchlight");
    palette[1] = 15;
    const auto* glow = paint("in\\MoonJujuAdd\\Maps\\MJ_skin.TGA");
    Check(glow && glow->width == 128,"additive skin enlarged");
    const auto* p = static_cast<const U8*>(glow->pixels);
    for (int i=0; i<128*128; ++i, p+=4)
        Check(p[0] == 0 && p[1] == 0 && p[2] == 123 && p[3] == 255,"glow stays pure blue");

    bind.width = bind.height = 256;
    bind.imageSize = image.size();
    palette[0] = char(0xca);
    palette[1] = char(0x5a);
    palette[2] = char(0xce);
    palette[3] = char(0x9b);
    // An eight-texel stripe in an otherwise flat patch of dye.
    for (int y=0; y<64; ++y) std::fill_n(image.begin() + (y*32+12)*32,32,1);
    const auto* dress = paint("Main\\MoonJuju\\Maps\\mj_dress.tga");
    Check(dress && dress->width == 1024,"dress enlarged");
    p = static_cast<const U8*>(dress->pixels)+4*512*1024;
    Check(p[4*128+1] == 148 && p[4*388+1] > 165 && p[4*380+1] < 148,"swirl contrast leaves flat dye alone");
    const auto* layer = paint("n\\MoonJujuAdd\\Maps\\mj_dress.tga");
    Check(layer && layer != dress && static_cast<const U8*>(layer->pixels)[4*(512*1024+388)+1] == 165,
          "the matching additive map receives no extra contrast");

    bind = {};
    bind.width = bind.height = 8;
    bind.image = image.data();
    bind.imageSize = 32;
    bind.gxFormat[0] = GX_TF_CMPR;
    bind.gxFormat[1] = GX_TF_I8;
    bind.state = kTexBind_SecondImage;
    std::fill_n(image.begin()+32,64,96);
    const auto* lashes = paint("ain\\MoonJuju\\Maps\\mj_lashes.tga");
    Check(lashes && lashes->mask != lashes->pixels && static_cast<const U8*>(lashes->mask)[0] == 96,
          "lashes retain their own soft alpha");
    Gx__Material(1,&bind,nullptr);
    bind = {};
    openPicture = look.remaster = false;
    gx_paint::Forget();
}

void HeroCurves()
{
    // A quarter turn across a finger pad. The two triangles use different
    // UVs and the far corner of each triangle follows a different joint.
    std::array<std::array<float,3>,500> pos{};
    pos[0] = {0.52f,0.59f,0}; pos[1] = {0.55f,0.59f,0};
    pos[2] = {0.52f,0.59f,0.02f}; pos[3] = {0.55f,0.59f,-0.02f};
    S8 normal[][3] = {{-45,45,0},{45,45,0}};
    float uv[][2] = {{0,0},{1,0},{0,1},{1,1}};
    struct Lists {
        ModelBatch batch{};
        U8 data[60] = {
            8,0x50,0,0,0x1e,1, 8,0x60,0,0,0,3,
            0x9b,0,3, 0,0,0,0,0,0,0, 0,0,1,0,1,0,1, 3,0,2,0,0,0,2,
            0x9b,0,3, 0,0,1,0,1,0,3, 0,0,0,0,0,0,2, 6,0,3,0,1,0,1
        };
    } lists;
    lists.batch.hostList = offsetof(Lists,data);
    lists.batch.hostListSize = sizeof lists.data;
    Material mat{};
    mat.count = 1;
    mat.stages[0].texture = 1;
    lists.batch.material = &mat;
    Model m{};
    m.flags = kModelSkinned|kModelLit;
    m.positions = pos.data(); m.positionCount = pos.size();
    m.normals = normal; m.normalCount = std::size(normal);
    m.texCoords = uv; m.texCoordCount = std::size(uv);
    m.batches = &lists.batch; m.batchCount = 1;
    TexBind bind{};
    char skin[32] = "TK_Dragon_skin.tga", eye[32] = "LOC_eye.tga";
    gx_curve::Begin(1,true);
    Gx__Material(1,&bind,skin);
    auto draw = [&] { ++m.content; return Gx__BindSkin(&m,2); };
    Check(!draw(),"ordinary right angle stays sharp");
    strcpy(m.name,"TakDragon");
    const auto* result = draw();
    Check(result && points == 501 && result->bytes == 18+4*21 &&
          middle[1] > 0.592f && middle[1] <= 0.59251f,"bounded finger pad shared across the texture seam");
    for (auto& n : normal) std::swap(n[1],n[2]);
    Check(!draw(),"keep narrow gaps between the sides of fingers");
    for (auto& n : normal) std::swap(n[1],n[2]);
    lists.data[15] = lists.data[46] = 9;
    Check(!draw(),"no pad across moving finger joints");
    lists.data[15] = lists.data[46] = 0;
    lists.data[50] = 1;
    Check(!draw(),"preserve a split normal at a crease");
    lists.data[50] = 0;
    // A 60 degree chord on an eye of radius 40 mm.
    strcpy(m.name,"Lok_prop");
    Gx__Material(1,&bind,eye);
    pos[0] = {-0.02f,0,0}; pos[1] = {0.02f,0,0};
    normal[0][0] = -32; normal[1][0] = 32;
    normal[0][1] = normal[1][1] = 55;
    result = draw();
    Check(result && points == 503 && result->bytes == 18+8*21 &&
          std::abs(middle[1]-0.00536f) < 0.0001f,"two shared arc halves on the rotating eye");
    strcpy(m.name,"TakDragon");
    Gx__Material(1,&bind,skin);
    pos[0] = {-0.02f,0.82f,0.14f}; pos[1] = {0.02f,0.82f,0.14f};
    Check(draw() && points == 503 && middle[1] > 0.824f && middle[1] < 0.825f,
          "second split on the brow keeps the skin profile");
    pos[0][1] = pos[1][1] = 0.4f;
    Check(draw() && points == 501,"torso keeps the ordinary single split");
    Gx__Material(1,&bind,nullptr);
    gx_curve::Clear();
}

void Costume()
{
    Model m{};
    Skeleton skeleton{};
    std::array<BoneDef,134> defs{};
    strcpy(m.name,"Tak");
    m.positionCount = 5562;
    m.batchCount = 65;
    m.skeleton = &skeleton;
    skeleton.defs = defs.data();
    skeleton.boneCount = defs.size();
    std::array<float,134*12> bind{};
    for (int i = 0; i < 134; ++i) bind[i*12] = bind[i*12+5] = bind[i*12+10] = 1;
    for (int i = 0; i < 3; ++i) {
        strcpy(defs[53+i].name,"robeb!1");
        strcpy(defs[111+i].name,"robea!1");
        defs[53+i].name[6] += i;
        defs[111+i].name[6] += i;
    }
    auto pose = [&](float t) {
        auto p = bind;
        gx_curve::Cape(m,p.data(),134,t);
        return p;
    };
    gx_curve::Begin(1,false);
    Check(pose(1) == bind,"no cloth motion outside Remaster");
    gx_curve::Begin(2,true);
    const auto real = pose(1);
    Check(real != pose(1-1.f/60) && real == pose(1),"cloth sampling independent of draw order");
    for (int i = 0; i < 134; ++i) {
        if ((i >= 53 && i <= 55) || (i >= 111 && i <= 113))
            Check(real[i*12+11] < 0 && real[i*12+11] > -0.015f,"hanging panel clears the back");
        else Check(!memcmp(&real[i*12],&bind[i*12],12*sizeof(float)),"only the six cloth matrices move");
    }
    defs[113].name[0] = 0;
    Check(pose(1) == bind,"a different costume keeps the entire animation");
    gx_curve::Clear();
}

void Enemies()
{
    using gx_props::Enemy;
    const auto grunt = Enemy("GolumGrunt",1547,39,42);
    const auto puffer = Enemy("NightmarePuffer",1176,21,33);
    const auto angler = Enemy("NightmareAngler",1844,52,41);
    Check(grunt.parts.size() == 2 && grunt.parts[1].bone == 17,"spear follows the weapon joint");
    Check(puffer.parts.size() == 3 && puffer.parts[2].bone == 14,"puffer has two independent jaws");
    Check(angler.parts.size() == 10 && angler.parts.back().bone == 51,"angler claws follow each foot");
    Check(Enemy("NightmareAngler",1844,51,41).parts.empty() &&
          Enemy("GolumGrunt",1547,39,41).parts.empty(),"reject different rigs");

    struct List {
        ModelBatch batch{};
        U8 data[40] = {8,0x50,0,0,0x1e,1, 0x20,0,2,0xb0,0,
                       0x9b,0,3, 0,0,0,0,0, 0,0,1,0,1, 0,0,2,0,2, 0x61,1,2,3,4};
    } a,b,c;
    for (auto* item : {&a,&b,&c}) {
        item->batch.hostList = offsetof(List,data);
        item->batch.hostListSize = 34;
    }
    a.batch.next = &b.batch;
    b.batch.next = &c.batch;
    c.batch.hostList += 11;
    c.batch.hostListSize = 18;
    Material teeth{};
    teeth.count = 1;
    teeth.stages[0].texture = 1;
    a.batch.material = c.batch.material = &teeth;
    Model m{};
    m.batches = &a.batch;
    m.batchCount = 3;
    m.content = 1;
    TexBind bind{};
    char name[] = "Teeth.tga";
    Gx__Material(1,&bind,name);
    gx_curve::MaterialCount paint[]{{"teeth.tga",2}};
    gx_curve::Begin(1,true);
    const auto* state = gx_curve::KeepState(m,paint);
    Check(state && state[0].bytes == 16 && !memcmp(state[0].list,a.data,11) &&
          !memcmp(static_cast<const U8*>(state[0].list)+11,a.data+29,5),"retain palette loads and trailing state");
    Check(!state[1].list && state[2].bytes == 1 && !*static_cast<const U8*>(state[2].list),
          "draw the mouth and omit even teeth without state");
    ++m.content;
    c.batch.material = nullptr;
    Check(!gx_curve::KeepState(m,paint),"leave an incomplete set of teeth alone");
    ++m.content;
    c.batch.material = &teeth;
    --c.batch.hostListSize;
    Check(!gx_curve::KeepState(m,paint),"reject a truncated skin strip");
    ++m.content;
    c.batch.hostListSize = 0;
    Check(!gx_curve::KeepState(m,paint),"reject a missing strip even with the right material");
    Gx__Material(1,&bind,nullptr);
    gx_curve::Clear();
}

void Curves()
{
    std::array<std::array<float,3>,500> pos{};
    pos[0] = {-0.09f,0,0}; pos[1] = {0.09f,0,0};
    pos[2] = {-0.09f,0.18f,0}; pos[3] = {0.09f,0.18f,0};
    S8 normal[][3] = {{-16,0,62},{16,0,62}};
    float uv[][2] = {{0,0},{1,0},{0,1},{1,1},{0.4f,0.5f}};
    struct Commands {
        ModelBatch batch{};
        U8 bytes[60] = {
            8,0x50,0,0,0x1e,1, 8,0x60,0,0,0,3,
            0x9b,0,3, 0,0,0,0,0,0,0, 0,0,1,0,1,0,1, 0,0,2,0,0,0,2,
            0x9b,0,3, 0,0,2,0,0,0,4, 0,0,1,0,1,0,1, 0,0,3,0,1,0,3
        };
    } commands;
    commands.batch.hostList = offsetof(Commands,bytes);
    commands.batch.hostListSize = sizeof commands.bytes;
    Model m{};
    m.content = 1;
    m.flags = kModelSkinned|kModelLit;
    m.positions = pos.data();
    m.positionCount = pos.size();
    m.normalCount = std::size(normal);
    m.normals = normal;
    m.texCoordCount = std::size(uv);
    m.texCoords = uv;
    m.batches = &commands.batch;
    m.batchCount = 1;
    gx_curve::Begin(1,false);
    Check(!Gx__BindSkin(&m,2),"unmodified look");
    gx_curve::Begin(2,true);
    Check(!Gx__BindSkin(&m,100),"distant skin bypass");
    const auto* result = Gx__BindSkin(&m,2);
    Check(result && points == 503 && middle[2] > 0,"one curved midpoint shared by the seam");
    Check(result->bytes == 12+2*(3+9*7),"curved triangle count");
    const auto* p = static_cast<const U8*>(result->list);
    Check(p[12] == 0x93 && p[14] == 9 && p[78] == 0x93 && p[80] == 9, "preserve strip state and emit triangle lists");
    int seams = 0;
    for (int start : {15,81}) for (int i = 0; i < 9; ++i) {
        const U8* v = p+start+i*7;
        if (256*v[1]+v[2] == 501) seams |= 1 << v[6];
    }
    Check(seams == ((1<<6)|(1<<7)), "shared positions with independent interpolated UVs");
    // The upper back of Tak's cape crosses his shoulder in the original
    // animation. Move it just once across a UV seam, leaving the hem fixed.
    char cape[32] = "TKCape.tga";
    TexBind bind{};
    Gx__Material(1,&bind,cape);
    Material mat{};
    mat.count = 1;
    mat.stages[0].texture = 1;
    commands.batch.material = &mat;
    strcpy(m.name,"Tak");
    auto capePos = pos;
    for (auto& v : std::span(capePos).first(4)) { v[1] += 0.43f; v[2] = -0.07f; }
    m.positions = capePos.data();
    ++m.content;
    Check(Gx__BindSkin(&m,2) && corners[0].z == capePos[0][2] && corners[1].z == capePos[1][2] &&
          corners[2].z < -0.075f && corners[2].z >= -0.083f && corners[2].z == corners[3].z,
          "shoulder clearance on the cape only");
    Check(capePos[2][2] == -0.07f,"leave the game's positions alone");
    const float shoulderZ = corners[2].z;
    m.name[0] = 0;
    ++m.content;
    Check(Gx__BindSkin(&m,2) && corners[2].z == capePos[2][2],"leave other skins sharing the cape map alone");
    m.positions = pos.data();
    commands.batch.material = nullptr;
    Gx__Material(1,&bind,nullptr);
    ++m.content;
    commands.bytes[15] = 3; // a different joint on the first point
    result = Gx__BindSkin(&m,2);
    Check(result && points == 502 && result->bytes == 12+6+15*7,"uncut joint boundary");
    ++m.content;
    commands.bytes[17] = 1; // same point as its neighbour but transformed by another bone
    commands.bytes[19] = 1;
    result = Gx__BindSkin(&m,2);
    Check(result && result->bytes == 12+6+15*7,"a different bone keeps the face alive");
    ++m.content;
    commands.batch.hostListSize--;
    Check(!Gx__BindSkin(&m,2),"truncated display list rejected");
    ++m.content;
    commands.batch.hostListSize++;
    commands.bytes[59] = 5;
    Check(!Gx__BindSkin(&m,2),"invalid texture index rejected");

    // Both strips name slot zero. Reload it between them to make the same
    // point animate on another bone, and shift the other pose sideways.
    struct CastLists {
        ModelBatch batch{};
        U8 data[70]{};
    } casts;
    commands.bytes[15] = commands.bytes[17] = commands.bytes[19] = 0;
    commands.bytes[59] = 3;
    const U8 first[] = {0x20,0,1,0xb0,0}, second[] = {0x20,0,0,0xb0,0};
    memcpy(casts.data,first,5);
    memcpy(casts.data+5,commands.bytes,36);
    memcpy(casts.data+41,second,5);
    memcpy(casts.data+46,commands.bytes+36,24);
    casts.batch.hostList = offsetof(CastLists,data);
    casts.batch.hostListSize = sizeof casts.data;
    m.batches = &casts.batch;
    ++m.content;
    float both[] = {1,0,0,0, 0,1,0,0, 0,0,1,0,  1,0,0,0, 0,1,0,1, 0,0,1,0};
    float half[24];
    memcpy(half,both,sizeof half);
    half[15] = 0.5f;
    gx_curve::Shadow shadow;
    shadow.Add(m,both,half,1);
    Check(shadow.points.empty(),"short bone array rejected");
    shadow.Add(m,both,half,2);
    Check(shadow.points.size() == 6 && shadow.indices.size() == 6 && shadow.half.size() == 6,"reload position slot");
    Check(shadow.points[0][1] == 1 && shadow.points[3][1] == pos[2][1] &&
          shadow.half[0][0] == pos[0][0] + 0.5f,"both poses use their own position matrices");
    shadow.Add(m,both,nullptr,2);
    Check(shadow.points.size() == 12 && shadow.half[6] == shadow.points[6] && shadow.indices[6] == 6,"still pose after moving one");
    ++m.content;
    casts.data[3] = 0x80;
    shadow.Add(m,both,half,2);
    Check(shadow.points.size() == 12,"malformed position load rejected");
    casts.data[3] = 0xb0;
    casts.batch.material = &mat;
    Gx__Material(1,&bind,cape);
    strcpy(m.name,"Tak");
    m.positions = capePos.data();
    ++m.content;
    gx_curve::Shadow capeShadow;
    capeShadow.Add(m,both,half,2);
    Check(capeShadow.points.size() == 6 && capeShadow.half.size() == 6 &&
          capeShadow.points[2][2] == shoulderZ && capeShadow.half[3][2] == shoulderZ,
          "both shadow poses follow the cape");
    Gx__Material(1,&bind,nullptr);
    gx_curve::Clear();
    Check(!Gx__BindSkin(&m,2),"world cleared");
}
}

int gBetweenOn;
const gx_main::Look& gx_main::CurrentLook() { return look; }
bool gx_main::PictureOpen() { return openPicture; }

extern "C" void Gx__SetModelArray(int attr, const void* data, unsigned size, int stride, unsigned)
{
    if (attr != GX_VA_POS) return;
    points = size / stride;
    if (points >= 4) memcpy(corners.data(),data,sizeof corners);
    if (points > 500) memcpy(middle.data(), (const U8*)data+500*stride, sizeof middle);
}

namespace gx_scenery {
// Only reeds and irises can grow on the fixture bank.
const Mesh* Find(std::string_view name)
{
    static constexpr Mesh reeds{"reeds",0,0,0,{-0.4f,-0.12f,-0.3f,0.8f,0.97f,0.6f}};
    static constexpr Mesh iris{"iris",0,0,0,{-0.3f,-0.12f,-0.3f,0.6f,0.68f,0.5f}};
    return name == "reeds" ? &reeds : name == "iris" ? &iris : nullptr;
}
}

void Swamp()
{
    using namespace gx_scenery;
    gx_geometry::Point points[150]{{-4,0,-4},{4,0,-4},{-4,0,-10},{4,0,-10}};
    struct Strip {
        ModelBatch b{};
        U8 indices[4]{0,1,2,3};
    } strip;
    char texture[32] = "swampbank.tga";
    TexBind bind{};
    Gx__Material(1,&bind,texture);
    Material mat{};
    mat.count = 1;
    mat.stages[0].texture = 1;
    strip.b.material = &mat;
    strip.b.hostVertices = offsetof(Strip,indices);
    strip.b.hostCount = 4;
    strip.b.hostFormat = 2;
    strip.b.hostStride = 1;
    Model m{};
    m.flags = kModelColors;
    m.content = 42;
    m.positionCount = 12;
    m.positions = points;
    m.batchCount = 1;
    m.batches = &strip.b;
    Matrix world{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
    auto view = [&](float shift, Air::Kind weather) {
        Batch batch{};
        batch.world.air.kind = weather;
        batch.world.camera = {1,0,0,0, 0,1,0,0, 0,0,1,0, shift,-2,0,1};
        float proj[]{1,0,1,0};
        gx_ground::Begin(LEVEL_ST1D3);
        gx_ground::Collect(m,world.data());
        gx_ground::Gather(batch,proj);
        return batch;
    };
    const auto first = view(0,Air::Fireflies);
    const auto second = view(0.1f,Air::Fireflies);
    Check(!first.models.empty() && first.world.air.colonies[0][3] > 0,"reeds host fireflies");
    for (const auto& host : first.world.air.colonies) {
        if (!host[3]) continue;
        const auto& others = second.world.air.colonies;
        Check(std::find(others.begin(),others.end(),host) != others.end(),"same plant and phase in both views");
        Check(std::any_of(first.models.begin(),first.models.end(),[&](const Placement& plant) {
            const auto top = gx_geometry::Transform({0.5f,1,0.5f},plant.world.data());
            return plant.wind > 0 && std::abs(top.x-host[0])+std::abs(top.y-host[1])+std::abs(top.z-host[2]) < 0.001f;
        }),"group anchored to the top of a planted stem");
    }
    Check(view(0,Air::Pollen).world.air.colonies == Air::Colonies{},"no fireflies in pollen");
    world[12] = 1;
    const auto moved = view(0,Air::Fireflies);
    Check(moved.models.empty() && moved.world.air.colonies == Air::Colonies{},"no stale group on a moving surface");
    char cap[32] = "tv_mushroombig.tga";
    Gx__Material(1,&bind,cap);
    m.positionCount = 150;
    m.box.hi.x = 4;
    m.box.hi.y = 0;
    m.box.hi.z = 5;
    world = {0,0,-1,0, 0,1,0,0, 1,0,0,0, -1,0,-8,1};
    const auto shelf = view(0,Air::Fireflies);
    const auto& lip = shelf.world.air.colonies.front();
    Check(shelf.models.empty() && lip[3] > 0 && std::abs(lip[0]-0.8f) < 0.001f &&
          std::abs(lip[2]+5.52f) < 0.001f,"fireflies follow the rotated shelf without growing grass");
    m.positionCount = 134;
    Check(view(0,Air::Fireflies).world.air.colonies == Air::Colonies{},"different model with the same mushroom paint");
    Mesh rosette{"dream_rosette"};
    Batch dream{};
    dream.world.air.kind = Air::Fireflies;
    dream.world.camera = first.world.camera;
    dream.models.push_back({&rosette,world,world});
    world[12] += 0.5f;
    dream.models.push_back({&rosette,world,world});
    float proj[]{1,0,1,0};
    gx_ground::Begin(LEVEL_D_FROGGER);
    gx_ground::Gather(dream,proj);
    Check(dream.world.air.colonies[0][3] > 0 && !dream.world.air.colonies[1][3],
          "nearby dream rosettes share one group");
    const auto ordered = dream.world.air.colonies;
    std::reverse(dream.models.begin(),dream.models.end());
    dream.world.air.colonies = {};
    gx_ground::Begin(LEVEL_D_FROGGER);
    gx_ground::Gather(dream,proj);
    Check(dream.world.air.colonies == ordered,"same rosette when the draw order changes");
    gx_ground::Clear();
    Gx__Material(1,&bind,nullptr);
}

int main()
{
    Textures();
    Geodes();
    Props();
    PaintedDetails();
    Landscape();
    Banks();
    Rapids();
    Swamp();
    Uploads();
    Irises();
    MoonPaint();
    HeroCurves();
    Costume();
    Enemies();
    Curves();
    std::puts("Remaster fixtures passed");
}
