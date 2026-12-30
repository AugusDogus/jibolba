// Lighting by the pixel. The console lights the corners of a triangle and mixes their colours. Aurora writes a shader for each material that does the same; this file
// changes the text of those that light: the light is computed a second time for each pixel, from the normal and the place there. Everything else of the shader stays.
// Aurora has no switch for this, but it makes each shader by one function of WebGPU, and Gx__CreateShaderModule takes that function's place (extern/CMakeLists.txt).
// The colour of light 7, which the game does not use, tells the shaders what to do, so it can change from one picture to the next without new shaders. With red at 0
// the picture is Aurora's to the last bit. Orthographic draws (menus, texts, the jar and other things on the screen) always keep the light of the corners.
#include "gx_look.h"
#include <dolphin/gx.h>
#include <webgpu/webgpu.h>
#include <stdio.h>
#include <string.h>
#include <atomic>
#include <string>

namespace {
std::atomic<int> sChanged, sUnknown;

bool Insert(std::string& text, const char* behind, size_t from, const std::string& what)
{
    size_t at = text.find(behind, from);
    if (at == std::string::npos) return false;
    text.insert(at + strlen(behind), what);
    return true;
}

void Replace(std::string& text, const std::string& from, const std::string& to)
{
    for (size_t at = 0; (at = text.find(from, at)) != std::string::npos; at += to.size()) text.replace(at, from.size(), to);
}

const char kBlock[] = "\n    {\n      var lighting = ", kBlockEnd[] = "\n    }";
const char kSum[] = "lighting = lighting + (attn * diff * light.color);";

// Scattered light after the texture stages. The coloured rim can catch
// dark hair or cloth, where a multiplier on the vertex light would vanish.
const char kRim[] = R"(
    if (ubuf.lights[7].color.b > 0.0 && ubuf.lights[7].color.r > 0.0 && ubuf.proj[3].w == 0.0 &&
        dot(in.lit_nrm,in.lit_nrm) > 0.0001) {
        let n = normalize(in.lit_nrm);
        let eye = normalize(-in.lit_pos);
        let f = abs(dot(eye,n));
        let edge = pow(saturate(1.0-f),2.5);
        let light = normalize(vec3f(-0.68,0.84,0.45));
        let sun = saturate(dot(n,light)*0.76+0.42);
        let bounce = saturate(-n.y)*0.68+0.32;
        let pig = saturate(prev.rgb);
        let skin = smoothstep(0.052,0.24,pig.r-pig.b) * smoothstep(0.055,0.19,pig.g);
        let scatter = vec3f(0.125,0.05,0.022) * skin * (0.66*bounce + sun*0.48);
        let wrap = mix(vec3f(0.29,0.47,0.68),vec3f(1.0,0.78,0.55),sun);
        let rim = wrap*(0.16+0.18*sun)*edge*saturate(0.72+n.y*0.62);
        let soft = pow(saturate(dot(n,normalize(eye+light))),28.0)*mix(0.039,0.084,skin);
        let fill = smoothstep(0.015,0.12,dot(pig,vec3f(0.25,0.6,0.15)));
        let gain = (1.0-smoothstep(6.0,17.0,-in.lit_pos.z))*fill;
        prev = vec4f(pig + (1.0-pig)*gain*(scatter+rim+soft),prev.a);
    }
)";
}

namespace gx_lighting {
Shader LightByPixel(std::string& text)
{
    if (text.find("lightState0: u32") == std::string::npos) return kNotLit;
    if (text.find("let in_nrm = ") == std::string::npos) return kNotLit;        // the same light everywhere
    std::string pixel[2], out, varyings;
    for (int i = 0; i < 2; i++) {
        const std::string n = std::to_string(i), result = "out.cc" + n, color = "in_clr" + n;
        for (size_t at = 0; (at = text.find(kBlock, at)) != std::string::npos; at++) {
            size_t end = text.find(kBlockEnd, at + sizeof kBlock);
            if (end == std::string::npos) return kUnknown;
            std::string block = text.substr(at, end + strlen(kBlockEnd) - at);
            if (block.find(result) == std::string::npos) continue;
            const bool alpha = block.find(result + ".a = ") != std::string::npos;
            Replace(block, result, "rast" + n);
            if (block.find(kSum) == std::string::npos) return kUnknown;
            if (!alpha) {
                Insert(block, kSum, 0, "\n          if (ubuf.lights[7].color.g > 0.0) {"
                    "\n            shine += attn * pow(max(dot(mv_nrm, normalize(ldir + normalize(-mv_pos))), 0.0), 32.0) * light.color.rgb;\n          }");
                block = "\n    let alpha = rast" + n + ".a;\n    var shine = vec3f(0.0);" + block +
                    "\n    rast" + n + " = vec4f(min(rast" + n + ".rgb + 0.35 * shine, vec3f(1.0)), alpha);";
                // A broad fill and a cool edge from above. They follow the
                // animated surface normals and leave the material alpha alone.
                block += "\n    if (ubuf.lights[7].color.b > 0.0) {"
                    "\n        let view = normalize(-mv_pos);"
                    "\n        let facing = abs(dot(view,mv_nrm));"
                    "\n        let edge = pow(saturate(1.0-facing), 2.4) * saturate(0.66 + 0.6*mv_nrm.y - 0.28*mv_nrm.x);"
                    "\n        let lit = rast" + n + ".rgb;"
                    "\n        let fill = vec3f(0.16,0.115,0.11) * (0.62 + 0.38*facing);"
                    "\n        let wrap = (1.0 - lit) * fill + vec3f(0.25,0.36,0.5)*edge;"
                    "\n        rast" + n + " = vec4f(min(lit + wrap,vec3f(1)),alpha);"
                    "\n    }";
            }
            pixel[i] += block;
        }
        if (pixel[i].empty()) continue;
        if (pixel[i].find(color) != std::string::npos) {
            varyings += color + ' ';
            pixel[i] = "\n    let " + color + " = in.lit_clr" + n + ";" + pixel[i];
        }
        pixel[i] = "\n    if (ubuf.lights[7].color.r > 0.0 && ubuf.proj[3].w == 0.0) {\n    let mv_pos = in.lit_pos;"
            "\n    let mv_nrm = select(vec3f(0.0), normalize(in.lit_nrm), dot(in.lit_nrm, in.lit_nrm) > 1e-10);" + pixel[i] + "\n    }";
    }
    if (pixel[0].empty() && pixel[1].empty()) return kUnknown;

    // What the pixels need of the corners goes behind the other outputs.
    size_t members = text.find("struct VertexOutput {"), end = text.find("\n};", members);
    if (members == std::string::npos || end == std::string::npos) return kUnknown;
    int location = 0;
    for (size_t at = members; (at = text.find("@location(", at)) < end; at++) location++;
    std::string outputs, values;
    auto add = [&](const std::string& name, const char* type, const std::string& value) {
        outputs += "\n    @location(" + std::to_string(location++) + ") " + name + ": " + type + ",";
        values += "\n    out." + name + " = " + value + ";";
    };
    add("lit_pos", "vec3f", "mv_pos");
    add("lit_nrm", "vec3f", "mv_nrm");
    for (int i = 0; i < 2; i++) if (varyings.find("in_clr" + std::to_string(i)) != std::string::npos) add("lit_clr" + std::to_string(i), "vec4f", "in_clr" + std::to_string(i));
    std::string changed = text;
    changed.insert(end, outputs);
    size_t back = changed.find("\n    return out;", changed.find("fn vs_main("));
    if (back == std::string::npos) return kUnknown;
    changed.insert(back, values);
    size_t fragment = changed.find("fn fs_main(");
    for (int i = 0; i < 2; i++) {
        const std::string n = std::to_string(i);
        if (!pixel[i].empty() && !Insert(changed, ("\n    var rast" + n + " = in.cc" + n + ";").c_str(), fragment, pixel[i])) return kUnknown;
    }
    size_t paint = changed.find("\n    prev = vec4f(mix(prev.rgb, ubuf.fog", fragment);
    if (paint == std::string::npos) paint = changed.find("\n    var out: FragmentOutput;", fragment);
    if (paint == std::string::npos) paint = changed.find("\n    return ", fragment);
    if (paint == std::string::npos) return kUnknown;
    changed.insert(paint,kRim);
    text.swap(changed);
    return kChanged;
}

int Changed() { return sChanged; }
int Unknown() { return sUnknown; }

void Load(bool by_pixel, bool shine, bool remaster)
{
    GXLightObj light;
    memset(&light, 0, sizeof light);
    GXInitLightColor(&light, GXColor{ u8(by_pixel ? 255 : 0), u8(shine ? 255 : 0), u8(remaster ? 255 : 0), 0 });
    GXLoadLightObjImm(&light, GX_LIGHT7);
}
}

// Called on the threads of Aurora that make pipelines.
extern "C" WGPUShaderModule Gx__CreateShaderModule(WGPUDevice device, const WGPUShaderModuleDescriptor* descriptor)
{
    const WGPUChainedStruct* chain = descriptor->nextInChain;
    if (!chain || chain->sType != WGPUSType_ShaderSourceWGSL) return wgpuDeviceCreateShaderModule(device, descriptor);
    WGPUShaderSourceWGSL source = *(const WGPUShaderSourceWGSL*)chain;
    std::string text(source.code.data, source.code.length == WGPU_STRLEN ? strlen(source.code.data) : source.code.length);
    gx_lighting::Shader kind = gx_lighting::LightByPixel(text);
    if (kind == gx_lighting::kUnknown && !sUnknown++)
        fprintf(stderr, "gx_lighting: Aurora writes its lit shaders in another way than src/sdk/gx_lighting.cpp knows. These materials are lit by the corner, as on the console.\n");
    if (kind != gx_lighting::kChanged) return wgpuDeviceCreateShaderModule(device, descriptor);
    sChanged++;
    source.code = { text.data(), text.size() };
    WGPUShaderModuleDescriptor changed = *descriptor;
    changed.nextInChain = &source.chain;
    return wgpuDeviceCreateShaderModule(device, &changed);
}
