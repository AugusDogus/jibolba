#include "gx_props.h"
#include "game/level.h"
#include <charconv>
#include <initializer_list>

namespace gx_props {
namespace {
using Name = std::string_view;

// The number sometimes follows "Shape" and sometimes precedes it.
// Only accept a complete, canonical suffix from the corresponding set.
int Number(Name name, Name prefix, Name suffix = {})
{
    if (!name.starts_with(prefix)) return -1;
    name.remove_prefix(prefix.size());
    if (!name.ends_with(suffix)) return -1;
    name.remove_suffix(suffix.size());
    if (name.empty() || name.front() == '-' || (name.size() > 1 && name.front() == '0')) return -1;
    int n;
    const auto last = name.data() + name.size();
    const auto [end, error] = std::from_chars(name.data(), last, n);
    return error == std::errc{} && end == last ? n : -1;
}

// Entries are position counts indexed by the game's part number. Zero is
// an unused slot. Some levels assigned different numbers to the same parts.
std::string Piece(const char* id, int n, int positions, std::initializer_list<int> sizes,
                  std::initializer_list<int> order = {})
{
    if (unsigned(n) >= sizes.size() || positions <= 0 || sizes.begin()[n] != positions) return {};
    if (order.size()) {
        if (unsigned(n) >= order.size()) return {};
        n = order.begin()[n];
    }
    return id + std::to_string(n);
}

std::string Thorn(Name n, int p)
{
    if (p == 318) {
        if (n == "Tentacle_AShape") return "thorn_tent_a";
        if (n == "ThornA_010Shape" || n == "ThornA_017Shape" || n == "ThornA_03Shape" || n == "Brk_ThornAShape") return "thorn_a";
    }
    if (p == 338) {
        if (n == "Tentacle_CShape" || n == "Tentacle_OBB_0Shape2") return "thorn_tent_c";
        if (n == "ThornB_016Shape" || n == "ThornB_04Shape" || n == "ThornB_063Shape" || n == "Brk_ThornCShape") return "thorn_b";
    }
    if (p == 341) {
        if (n == "Tentacle_BShape") return "thorn_tent_b";
        if (n == "Brk_ThornBShape") return "thorn_c_brk";
        if (n == "ThornC_03Shape" || n == "ThornC_012Shape") return "thorn_c";
    }

    // The B and C labels swap between the intact vines and their debris.
    // The earlier stages also have less detailed versions of the pieces.
    if (n == "_temp_ThornApiece0Shape0" && p == 104) return "thorn_a_0";
    if (int i = Number(n,"ThornApiece","Shape"); i >= 0) {
        auto id = Piece("thorn_a_",i,p,{127,70,68,32,29,27,27,6,6});
        if (id.empty()) return Piece("thorn_a_",i,p,{104,76,115,57,51,46,41});
        return id;
    }
    if (int i = Number(n,"ThornBpiece","Shape"); i >= 0)
        return Piece("thorn_c_",i,p,{101,60,68,26,38,34,31,37,37,6,6,6,6});
    if (int i = Number(n,"ThornA_pc","Shape"); i >= 0)
        return Piece("thorn_a_",i,p,{127,68,32,29,27,27,70,6,6},{0,2,3,4,5,6,1,7,8});
    if (int i = Number(n,"ThornB_pc","Shape"); i >= 0)
        return Piece("thorn_c_",i,p,{101,60,6,6,6,68,26,38,34,31,37,37,6},{0,1,10,11,12,2,3,4,5,6,7,8,9});
    int i = Number(n,"ThornCpiece","Shape");
    if (i >= 0) {
        auto id = Piece("thorn_b_",i,p,{82,79,77,71,39,51,35,37,41,41});
        if (!id.empty()) return id;
    } else i = Number(n,"ThornC_pc","Shape");
    return Piece("thorn_b_",i,p,{93,68,68,56,29,32,23,24,19,21});
}

std::string Timber(Name n, Name paint, int p)
{
    if (paint.starts_with("cage")) {
        if ((n == "CageSmall1Shape" || n == "CageSmallShape1") && p == 313) return "cage_small";
        if (n == "CageLargeShape1" && p == 365) return "cage_large";
        if (n.starts_with("CageSmall"))
            return Piece("cage_small_",Number(n,"CageSmallAShape"),p,{0,14,18,40,42,45,48,12,17,12,16,16,17,36});
        return Piece("cage_large_",Number(n,"CageLargeAShape"),p,{0,18,18,17,17,18,21,9,17,17,40,47,36,44});
    }
    if (paint == "wgatemask.tga" || paint == "wgatewood.tga") {
        if (n == "faceShape" && paint == "wgatemask.tga" && p == 174) return "woody_mask";
        if (p == 417 && (n == "WoodyDoorShape" || n == "MainWoodyDoorShape" ||
                         n == "WoodyDoor_00Shape1" || n == "WoodyGate_WoodyDoor1Shape")) return "woody_door";
        return Piece("woody_door_",Number(n,"wooddoorAShape"),p,{0,12,20,30,35,17,25,34,33,12,9,9,12,12,43,63,60,60,30,46,34,30,36});
    }
    if (n == "ElephantGate_00Shape1" && p == 1197) return "elephant_gate";
    if (p == 927 && (n == "brk_woodygateShape" || n == "brk_woodygate1Shape" || n == "brk_woodygate2Shape" ||
                     n == "brk_woodygate3Shape" || n == "brk_woodygate7Shape")) return "woody_gate";
    if (n == "woody_BarracadeShape" && p == 460) return "woody_barricade";
    if (n.starts_with("hw_gateA"))
        return Piece("woody_gate_",Number(n,"hw_gateAShape"),p,{0,43,36,0,43,0,40,20,20,0,43,30,36,38,38,22,0,43,20});
    if (n.starts_with("hw_gateB"))
        return Piece("woody_gate_",Number(n,"hw_gateBShape"),p,{0,43,36,40,43,20,43,20,20,22,43,30,36,38,38},
                     {0,1,2,6,4,18,17,7,8,15,10,11,12,13,14});
    return {};
}

std::string Landmark(Name n, Name paint, int p)
{
    if (n == "ShrineShape" && p == 905 && paint.starts_with("shr_")) return "shrine";
    if ((n == "SquirrelTotem2Shape" || n == "SquirrelTotemShape") && (p == 1851 || p == 1859)) return "idol_squirrel";
    if (n == "BearTotem1Shape" && p == 1897) return "idol_bear";
    if ((n == "FrogTotem1Shape" || n == "FrogTotem5Shape") && p == 2129) return "idol_frog";
    if ((n == "BoarTotem1Shape" || n == "BoarTotem5Shape") && p == 1275) return "idol_boar";
    if (p == 1050 && paint == "vertstone.tga" &&
        (n == "polySurfaceShape666" || n == "NM_TowerShape" || n == "temp_NM_TowerShape")) return "nightmare_tower";
    if (n == "GondolaShape" && p == 469) return "planet_gondola";
    if (n == "GondolaPoleShape" && p == 168) return "planet_gondola_pole";
    if (n == "ProjectorShape" && p == 487) return "planet_projector";
    if (n == "Projector1Shape" && p == 58) return "planet_projector_1";
    if (n == "Projector3Shape" && p == 173) return "planet_projector_3";
    if (n == "Projector5Shape" && p == 90) return "planet_projector_5";
    if (n == "Projector6Shape" && p == 58) return "planet_projector_6";
    if (n == "Projector17Shape" && p == 72) return "planet_projector_17";
    if (n == "Projector105Shape" && p == 82) return "planet_projector_105";
    if (n == "Projector106Shape" && p == 33) return "planet_projector_106";
    if (n == "Projector107Shape" && p == 40) return "planet_projector_107";
    return {};
}
}

std::string Rigid(Name n, Name paint, int p)
{
    if (paint.starts_with("dreambob_")) {
        if (p == 263 && (n == "Brk_dream_bob15Shape" || n == "Brk_dream_bob73Shape" ||
                         n == "polySurfaceShape234" || n == "polySurfaceShape286" || n == "polySurfaceShape390"))
            return "dream_bob";
        return Piece("dream_bob_",Number(n,"Brkdreampc","Shape"),p,{18,34,18,18,14,15,17});
    }
    if (paint == "nightmare_thorns.tga") return Thorn(n,p);
    if (paint == "nightmare_thrnbsh.tga") {
        if (n == "Brk_NMTowerShape" && p == 170) return "nightmare_thorn";
        if (n == "Towerpiece0Shape" && p == 22) return "nightmare_thorn_0";
        return Piece("nightmare_thorn_",Number(n,"TowerpieceShape"),p,{0,22,17,21,28,33,50,41,17});
    }
    if (paint == "swirl.tga") {
        if (p == 119 && (n == "Curlies_Shape3" || n == "Curlies_Shape27" || n == "CurlA_A_20Shape34")) return "rift_curl";
        if (n == "CurlA_A_22Shape35" && p == 119) return "rift_curl_left";
        if (n == "CurlA_A_22Shape" && p == 112) return "rift_curl_high";
        return Piece("rift_curl_",Number(n,"Curl_","Shape"),p,{22,24,63,27,24});
    }
    if (paint == "nm_eyeball.tga") {
        if (p == 109 && (n == "eyeball_GShape" || n == "eyeballShape100" || n == "eyeball57Shape")) return "rift_eye";
        if (p == 276 && n == "eyeball_P_0Shape") return "rift_eye_float";
        if (p == 276 && n == "eyeballShape45") return "rift_eye_long";
    }
    if (paint == "tooth.tga") {
        if (p == 85 && (n == "Tooth_G1Shape" || n == "small_tooth_G152Shape" || n == "Tooth402Shape" ||
                        n == "Tooth57Shape107")) return "rift_tooth";
        if (p == 85 && n == "Tooth39Shape") return "rift_tooth_deep";
        if (p == 85 && (n == "TeethShape460" || n == "Teeth1Shape461")) return "rift_tooth_back";
        if (p == 85 && n == "Teeth2Shape462") return "rift_tooth_side";
        if (p == 150 && (n == "tooth_P_0Shape" || n == "smalltooth_P_0Shape")) return "rift_fang";
    }
    if (n.starts_with("catbreak")) {
        if (n == "catbreakShape20" && p == 117) return "catbreak_20";
        if (n == "catbreakShape22" && p == 117) return "catbreak_22";
        return Piece("catbreak_",Number(n,"catbreak","Shape"),p,
                     {0,35,55,18,18,18,18,25,25,18,26,14,12,31,12,24,25,141,33,33,0,55,0,57,55,25,34,30,40,18,18});
    }
    if (n.starts_with("EXBarrelA")) {
        if (n == "EXBarrelA7Shape" && p == 14) return "powder_barrel_7";
        return Piece("powder_barrel_",Number(n,"EXBarrelA","Shape"),p,{0,30,30,16,16,17,16,15,15,15,40,18});
    }
    if (n == "bola_headShape" && p == 159 && paint == "bolahead_gray.tga") return "bola_head";
    if (paint.starts_with("cage") || paint.starts_with("wgate") || paint.starts_with("swampwood") ||
        paint == "woodybridge_beams.tga") return Timber(n,paint,p);
    return Landmark(n,paint,p);
}

// Use the same pigment on an intact object, its moving parts and its
// splinters. Glows below one colour only the object, never its neighbours.
Paint Lighting(Name mesh, int level)
{
    if (mesh.starts_with("dream_bob")) return {0.97f, 0.49f};
    if (mesh.starts_with("rift_curl")) return {0.96f, 0.32f};
    if (mesh.starts_with("rift_eye")) return {0.72f, 0};
    if (mesh.starts_with("thorn_")) return {0.75f, 0};
    if (mesh.starts_with("idol_")) return {0.50f, 0};
    if (mesh.starts_with("woody_gate")) return {0.57f, 0};
    if (mesh.starts_with("woody_door") || mesh == "woody_mask")
        return {level == LEVEL_ST1D3 ? 0.50f : 0.74f, 0};
    // The last projector's pedestal is under the globe in a dark alcove.
    if (mesh == "planet_projector_105" || mesh == "planet_projector_106" || mesh == "planet_projector_107")
        return {0.39f, 0};
    if (mesh.starts_with("cage_") || mesh.starts_with("powder_barrel") || mesh.starts_with("hive_") ||
        mesh.starts_with("planet_projector") || mesh == "woody_barricade" || mesh == "shrine" || mesh == "elephant_gate")
        return {0.73f, 0};
    // A pale sling in the Dream Guardian scene, lit separately from a throw.
    if (mesh == "prop_bolas") return {1.16f, 0.54f};
    return {level == LEVEL_ST1D3 ? 0.62f : 0.88f, 0};
}

std::span<const Part> Rig(Name n, Name paint, int positions, int bones)
{
    // The seat and hand targets drive riders, not the visible catapult.
    static constexpr Part catapult[] = {{2,"catapult_2"}, {3,"catapult_3"}, {4,"catapult_4"}, {5,"catapult_5"},
        {6,"catapult_6"}, {7,"catapult_7"}, {8,"catapult_8"}, {9,"catapult_9"}, {10,"catapult_10"},
        {13,"catapult_13"}, {14,"catapult_14"}};
    static constexpr Part hive[] = {{1,"hive_1"}, {2,"hive_2"}};
    static constexpr Part barrel[] = {{1,"powder_barrel"}}, bolas[] = {{1,"bolas"}}, prop[] = {{1,"prop_bolas"}};
    if (bones == 15 && positions == 1321 && n == "Catapult" && paint == "smallhorn.tga") return catapult;
    if (bones == 3 && positions == 192 && n == "Beehive_meshShape" && paint == "beehive02.tga") return hive;
    if (bones == 2 && positions == 82 && n == "EXBarrel_meshShape" && paint == "tv_barkboards.tga") return barrel;
    if (bones == 2 && positions == 196 && paint == "tk_leather.tga") {
        if (n == "Bolas") return bolas;
        if (n == "propBolas") return prop;
    }
    return {};
}

// Keep the deforming skin, including the eyelids, jaw and tongue. Only
// the separate rigid carvings move to the scenery pass.
Attachments Enemy(Name name, int positions, int bones, int batches)
{
    using gx_curve::MaterialCount;
    if (bones == 39 && positions == 1547 && batches == 42 && name == "GolumGrunt") {
        static constexpr Part parts[] = {{5,"grunt_5"}, {17,"grunt_17"}};
        static constexpr MaterialCount paint[] = {{"golumgruntteeth.tga",4}, {"golumgrunthorns.tga",2}, {"golumgruntspear.tga",1}};
        return {parts,paint};
    }
    if (bones == 21 && positions == 1176 && batches == 33 && name == "NightmarePuffer") {
        static constexpr Part parts[] = {{2,"puffer_2"}, {13,"puffer_13"}, {14,"puffer_14"}};
        static constexpr MaterialCount paint[] = {{"thorns.tga",15}, {"teeth.tga",14}};
        return {parts,paint};
    }
    if (bones == 52 && positions == 1844 && batches == 41 && name == "NightmareAngler") {
        static constexpr Part parts[] = {{6,"angler_6"}, {15,"angler_15"}, {38,"angler_38"}, {39,"angler_39"},
            {42,"angler_42"}, {43,"angler_43"}, {46,"angler_46"}, {47,"angler_47"}, {50,"angler_50"}, {51,"angler_51"}};
        static constexpr MaterialCount paint[] = {{"nmangler_horn.tga",2}, {"nmangler_tooth.tga",14}, {"nmangler_claw.tga",24}};
        return {parts,paint};
    }
    return {};
}

// GX stores the first three columns of the bone-to-camera matrix as rows.
// Restore the artist's bind coordinates before rotating around the game's joint.
gx_scenery::Matrix Mount(const gx_scenery::Mesh& mesh, const float* pose, const gx_scenery::Matrix& eye)
{
    gx_scenery::Matrix result{};
    for (int j = 0; j < 3; ++j) {
        const auto world = [&](int i) {
            return pose[i]*eye[j] + pose[i+4]*eye[j+4] + pose[i+8]*eye[j+8];
        };
        result[12+j] = world(3) + eye[12+j];
        for (int i = 0; i < 3; ++i) {
            const float axis = world(i);
            result[4*i+j] = mesh.bounds[i+3] * axis;
            result[12+j] += mesh.bounds[i] * axis;
        }
    }
    result[15] = 1;
    return result;
}
}
