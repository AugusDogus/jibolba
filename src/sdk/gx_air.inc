// WGSL. A fixed field of individual particles, wrapped about the eye only
// beyond their visible range. Both views see the same particle at a place.
R"(
struct Mote {
    @builtin(position) clip: vec4f,
    @location(0) point: vec2f,
    @location(1) tint: vec4f,
    @location(2) distance: f32,
};

fn corner_of_quad(i: u32) -> vec2f {
    let corners = array<vec2f,6>(vec2f(-1,-1),vec2f(1,-1),vec2f(1,1),
                                 vec2f(1,1),vec2f(-1,1),vec2f(-1,-1));
    return corners[i];
}
@vertex fn drift(@builtin(instance_index) id: u32, @builtin(vertex_index) i: u32) -> Mote {
    let q = corner_of_quad(i);
    let seed = seeds(vec3f(f32(id), 1.903, 3.241));
    let a = seeds(49.11*seed + 1.7);
    let beat = 6.2831853*a.x + u.time*(0.43+0.58*a.z);
    var size = 0.036 + a.y*0.023;
    var radiance = vec3f(1.0,0.89,0.52);
    var intensity = 0.28 + 0.25*cos(beat*3.0);
    var velocity = vec3f(0.23,-0.072,0.12);
    var wind = vec3f(0.28*sin(beat*1.4),0.15*cos(beat*1.9),0.16*sin(beat));
    let eye = to_world(-u.camera[3].xyz);
    var rel: vec3f;
    if (u.air == 2u) {
        // Three insects trade flashes over one plant. Elsewhere, loose
        // groups circle fixed points in the marsh, including over water.
        let group = id / 3u;
        let member = f32(id % 3u);
        let planted = group < 12u;
        var host = vec4f(0);
        if (planted) {
            host = u.colonies[group];
            if (host.w == 0.0) { return Mote(vec4f(0,0,-1,1),q,vec4f(0),0.0); }
        }
        let home = select(seeds(vec3f(f32(group),2.7,6.4)), seeds(host.xyz + host.w), planted);
        let bug = seeds(home*37.41 + member*9.27);
        let orbit = u.time*(0.81 + 0.74*bug.x) + 6.2831853*bug.y;
        // A slow turn, a quick dart across the stem, then a hover.
        let arc = orbit + 0.58*sin(orbit + 6.28*home.x);
        let radius = (0.36 + 0.48*bug.z)*select(1.35,0.86,planted);
        let offset = vec3f(radius*cos(arc), 0.51 + 0.29*sin(orbit*1.63) + 0.12*cos(arc*2.0),
                           radius*sin(arc*2.0 + home.z*3.1));
        let free = (fract(home + (offset-eye)/30.0 + 0.5) - 0.5)*30.0;
        rel = select(free,host.xyz + offset - eye,planted);

        // A quick call and a fainter echo. Phase comes from the host,
        // never its slot in this view's list of nearby plants.
        let call = u.time*(1.74 + 0.86*home.z) + 6.2831853*home.y - member*0.93 - 0.41*bug.x;
        let flash = smoothstep(0.46,1.0,cos(call)) + 0.46*smoothstep(0.78,1.0,cos(call - 1.22));
        intensity = (0.055 + 1.28*flash)*select(0.77,1.0,planted);
        radiance = mix(vec3f(0.50,1,0.36),vec3f(1,0.83,0.21),0.67*home.x + 0.33*bug.y);
        size = 0.135 + 0.046*bug.y + 0.032*flash;
    } else if (u.air == 3u) {
        radiance = mix(vec3f(0.61,0.78,1), vec3f(1),a.z);
        intensity = 0.57 + 0.28*sin(beat*2.3);
        velocity = vec3f(0.42+0.22*a.x,-0.86-0.89*a.y,0.27);
        size = 0.018 + 0.025*a.z;
        wind.x += 0.38*cos(beat*1.27);
    } else if (u.air == 4u) {
        radiance = mix(vec3f(1,0.23,0.03), vec3f(1,0.81,0.3),a.y);
        intensity = 0.81*smoothstep(-0.78,0.96,cos(beat*3.4));
        velocity = vec3f(0.21,0.39+0.56*a.z,0.14);
        wind *= 1.43;
        size = 0.066 + a.x*0.034;
    } else if (u.air == 5u) {
        radiance = mix(vec3f(0.16,0.93,1),vec3f(1,0.57,0.93),a.z);
        intensity = 0.67*smoothstep(-0.3,0.95,sin(beat*1.9));
        velocity = vec3f(0.09,0.097+0.13*a.x,-0.084);
        size = 0.059+0.045*a.y;
    }
    if (u.air != 2u) {
        rel = (fract(seed+(velocity*u.time + wind - eye)/26.0 + 0.5) - 0.5)*26.0;
    }
    let v = (u.camera * vec4f(rel,0.0)).xyz;
    let d = length(rel);
    intensity *= smoothstep(1.25,3.2,d)*(1.0-smoothstep(8.0,12.95,d));
    // Keep a subpixel core visible without changing its total energy.
    let pixels = u.size.y * (u.view.w-u.view.y) * u.proj.y / max(0.01,-2.0*v.z);
    let scale = max(1.0,1.65/(size*pixels));
    let xy = v.xy + q*size*scale;
    let z = -dot(u.proj.zw,vec2f(v.z,1.0));
    let clip = vec4f(xy*u.proj.xy+u.shift*v.z,z,-v.z);
    if (u.air == 2u) { intensity *= 1.0 - fog_at(z / max(0.01,-v.z)); }
    return Mote(clip,q,vec4f(radiance,intensity/(scale*scale)),-v.z);
}

@fragment fn glint(in: Mote) -> @location(0) vec4f {
    let r = dot(in.point,in.point);
    let gap = distance_of(depth_at(vec2i(in.clip.xy))) - in.distance;
    let strength = in.tint.a * smoothstep(0.0,0.19,gap);
    let snow = u.air == 3u;
    let core = exp2(-r * select(83.0,9.0,snow));
    let halo = exp2(-r * 7.4) * select(0.105,0.0,snow);
    let tint = mix(in.tint.rgb,vec3f(1),0.37*core);
    return vec4f(tint*(core+halo)*strength, core*strength*select(0.4,0.91,snow));
}

struct Lamp {
    @builtin(position) clip: vec4f,
    @location(0) point: vec2f,
    @location(1) @interpolate(flat) light: vec4f,
    @location(2) @interpolate(flat) tint: vec4f,
};
@vertex fn lamp(@location(0) light: vec4f, @location(1) tint: vec4f,
                @builtin(vertex_index) i: u32) -> Lamp {
    let q = corner_of_quad(i);
    let v = light.xyz;
    let xy = v.xy + light.w*q;
    let z = -dot(u.proj.zw,vec2f(v.z,1.0));
    let clip = vec4f(xy*u.proj.xy+u.shift*v.z,z,-v.z);
    let intensity = tint.w * smoothstep(0.45,1.48,-v.z) * (1.0-smoothstep(18.0,32.0,-v.z));
    return Lamp(clip,q,light,vec4f(tint.rgb,intensity*(1.0-fog_at(z / -v.z))));
}

// A light can fall on the floor behind the pickup. Its halo must also
// disappear when the camera puts a tree or the player in front of it.
@fragment fn radiate(in: Lamp) -> @location(0) vec4f {
    let r = dot(in.point,in.point);
    if (r >= 1.0) { return vec4f(0); }
    let l = in.light.xyz;
    let at = project(l);
    let radius = in.light.w;
    let center = distance_of(depth_at(vec2i(at*u.size.xy)));
    let seen = smoothstep(-0.31,-0.134,(center+l.z)/radius);
    let px = vec2i(in.clip.xy);
    let d = depth_at(px);
    let v = place_of(in.clip.xy*u.size.zw,d);
    let delta = (l-v) / radius;
    let d2 = dot(delta,delta);
    let screen = smoothstep(-0.16,0.013,delta.z);
    let haze = 0.17*exp2(-29.0*r) + 0.065*exp2(-6.8*r);
    var spill = 0.0;
    if (d2 < 1.0 && d2 > 0.018) {
        let f = saturate(dot(normal_at(px,v),delta) * inverseSqrt(d2));
        spill = 0.29*f*((1.0-d2)*(1.0-d2))/(1.0+5.0*d2);
    }
    let strength = in.tint.a * seen * (0.94 + 0.06*sin(3.7*u.time));
    return vec4f(in.tint.rgb*strength*(haze*screen*sqrt(u.bloom*2.5)+spill),0);
}
)"
