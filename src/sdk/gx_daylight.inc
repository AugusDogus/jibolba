// WGSL, appended to the Look. The first pass measures the light at half
// resolution. The last applies it to the full-resolution colour of each sample.
R"(
fn to_world(v: vec3f) -> vec3f {
    return (transpose(u.camera) * vec4f(v, 0.0)).xyz;
}
fn project(v: vec3f) -> vec2f {
    let n = v.xy * u.proj.xy / max(-v.z, 0.001) - u.shift;
    return mix(u.view.xy, u.view.zw, n * vec2f(0.5,-0.5) + 0.5);
}
fn in_bounds(uv: vec2f) -> bool {
    return all(uv >= u.view.xy) && all(uv < u.view.zw);
}
fn jitter(px: vec2f) -> f32 {
    return fract(52.9829189 * fract(dot(px, vec2f(0.06711056, 0.00583715))));
}

struct Caster {
    @builtin(position) clip: vec4f,
    @location(0) y: f32,
};
fn projected(w: vec3f) -> vec2f {
    return (w.xz - u.sun.xy*w.y - u.actors.xy) * u.actors.z;
}
@vertex fn pose_vertex(@location(0) point: vec3f) -> Caster {
    let rel = to_world(point);
    let p = (projected(rel)-0.5)*vec2f(2,-2);
    return Caster(vec4f(p,0,1),rel.y);
}
@fragment fn height(in: Caster) -> @location(0) f32 { return in.y; }

// A small, world-aligned filter over the posed silhouettes. Spread the
// footprint with height above the receiver, keeping the contact point crisp.
fn cast_shadow(relative: vec3f, normal: vec3f, r: f32) -> f32 {
    if (u.actors.z == 0.0) { return 0.0; }
    let p = relative + normal*0.028;
    let uv = projected(p);
    let edge = max(abs(uv.x-0.5),abs(uv.y-0.5));
    if (edge >= 0.49 || dot(p,p) >= 18.0*18.0) { return 0.0; }
    let coord = uv * vec2f(textureDimensions(silhouettes));
    let center = textureLoad(silhouettes,vec2i(coord),0).r - p.y;
    let spread = clamp(0.84+center*1.68,1.25,4.0);
    let angle = r*6.2831853;
    var dir = vec2f(cos(angle),sin(angle));
    var occlusion = 0.0;
    for (var i=0; i<8; i++) {
        let sample = coord + dir*spread*sqrt((0.35+f32(i))/8.0);
        let dz = textureLoad(silhouettes,vec2i(sample),0).r - p.y;
        occlusion += smoothstep(0.025,0.104,dz)*(1.0-smoothstep(3.7,7.5,dz));
        dir = mat2x2f(-0.73737,0.67549,-0.67549,-0.73737)*dir;
    }
    return (occlusion/8.0)*(1.0-smoothstep(0.39,0.49,edge))*(1.0-smoothstep(12.0,18.0,length(p)));
}
fn offset_at(p: vec2i, dx: vec2i, v: vec3f) -> vec3f {
    let q = p + dx;
    return place_of((vec2f(q)+0.5) * u.size.zw, depth_at(q)) - v;
}
fn normal_at(p: vec2i, v: vec3f) -> vec3f {
    // Use the nearer neighbour on each axis so the silhouettes of small
    // things don't acquire normals pointing to the scenery behind them.
    let a = offset_at(p, vec2i(1,0), v);
    let b = -offset_at(p, vec2i(-1,0), v);
    let c = offset_at(p, vec2i(0,1), v);
    let d = -offset_at(p, vec2i(0,-1), v);
    let n = cross(select(c,d,abs(c.z)>abs(d.z)),select(a,b,abs(a.z)>abs(b.z)));
    return n * inverseSqrt(max(dot(n,n),1e-15)) * select(1.0,-1.0,dot(n,v)>0.0);
}

// Horizon-based ambient occlusion. Six spokes at four distances look for
// nearby occluders. A surface rising above a horizon also returns some light.
fn horizon(uv: vec2f, v: vec3f, n: vec3f, r: f32) -> vec2f {
    let footprint = u.proj.xy * (u.view.zw-u.view.xy) / max(0.03,-2.0*v.z);
    let turn = 1.04719755*r;
    var spoke = vec2f(cos(turn),sin(turn));
    var hidden = 0.0;
    var bounce = 0.0;
    for (var i = 0; i < 6; i++) {
        var peak = 0.0;
        let ray = spoke * min(footprint,vec2f(0.135));
        for (var j = 0; j < 4; j++) {
            let s = f32(j) + 0.69 + 0.53 * r;
            let at = uv + ray * (0.073 * s*s);
            if (!in_bounds(at)) { continue; }
            let q = vec2i(at * u.size.xy);
            let delta = place_of((vec2f(q)+0.5)*u.size.zw, depth_at(q)) - v;
            let len = dot(delta,delta);
            let arc = (dot(n,delta) - 0.006) * inverseSqrt(max(0.0001,len));
            let rise = saturate(arc - 0.066) * saturate(1.0 - 0.48 * len);
            if (rise > peak) {
                let pigment = textureLoad(source, q, 0).rgb;
                bounce += dot(pigment, vec3f(0.28,0.54,0.18)) * (rise-peak);
                peak = rise;
            }
        }
        hidden += peak;
        spoke = mat2x2f(0.5,0.8660254,-0.8660254,0.5) * spoke;
    }
    return vec2f(hidden,bounce)/6.0;
}

// Short rays against the current depth also see moving actors, leaves,
// grass and other detail absent from the static map.
fn contact(v: vec3f, n: vec3f, sun: vec3f, r: f32) -> f32 {
    let start = v + n * max(0.013,-v.z*0.0013);
    var strongest = 0.0;
    for (var i = 0; i < 11; i++) {
        let t = (f32(i) + 0.68 + r*0.64) / 11.0;
        let s = start + sun * (0.033 + 1.28*t*t);
        let at = project(s);
        if (!in_bounds(at) || s.z > -0.02) { break; }
        let dz = -s.z - distance_of(depth_at(vec2i(at*u.size.xy)));
        let near = 0.009 - 0.001*v.z;
        let occ = smoothstep(near,near+0.022,dz) * (1.0-smoothstep(0.083,0.21+0.17*t,dz));
        strongest = max(strongest,occ*(1.0-t*t));
    }
    return strongest * (1.0-smoothstep(11.0,24.0,-v.z));
}

fn ray_coord(w: vec3f) -> vec2f {
    return (w.xz - u.sun.xy*w.y - u.window.xy) / max(u.window.z,0.0001);
}
fn shade(q: vec2f, y: f32) -> vec2f {
    let p = vec2i(q);
    if (any(p<vec2i(0)) || any(p>=vec2i(textureDimensions(ray_hits)))) { return vec2f(0.0); }
    let h = textureLoad(ray_hits, p, 0).rg - y;
    // The wind opens little gaps in the projected leaf clusters. Trunks and
    // cliffs behind the canopy still completely block a ray.
    let wind = u.time*0.71;
    let leaf = q + u.window.xy / u.window.z;
    let holes = sin(0.73*leaf.x + sin(leaf.y*0.48) + wind) + sin(0.58*leaf.y-0.34*leaf.x + 0.5*sin(wind));
    let foliage = smoothstep(0.05,0.22,h.y) * (0.42 + 0.34*smoothstep(-0.8,0.85,holes));
    return vec2f(max(foliage,smoothstep(0.038,0.104,h.x)), max(0.0,max(h.x, h.y)));
}
fn penumbra(w: vec3f, n: vec3f, r: f32) -> f32 {
    if (u.window.w == 0.0) { return 0.0; }
    let origin = w + n * 0.083;
    let q = ray_coord(origin);
    // At the edge of a tile a moving camera will switch to its neighbour.
    // Taper inside their guaranteed overlap in eye-relative coordinates.
    let eye = to_world(-u.camera[3].xyz);
    let offset = w - eye;
    let span = abs(offset.xz - offset.y*u.sun.xy);
    let reach = 1.0-smoothstep(28.0,35.0,max(span.x,span.y));
    if (reach == 0.0) { return 0.0; }
    let center = shade(q,origin.y);
    // The further the blocker from the receiving surface, the wider the penumbra.
    let width = 0.88 + min(6.0,center.y*0.55);
    let a = r*6.2831853;
    var spoke = vec2f(cos(a),sin(a));
    var hidden = center.x;
    for (var i = 0; i < 6; i++) {
        let jittered = spoke * (width * sqrt((0.65 + f32(i))/6.0));
        hidden += shade(q+jittered,origin.y).x;
        spoke = mat2x2f(-0.73737,0.67549,-0.67549,-0.73737) * spoke;
    }
    return reach * hidden / 7.0;
}
fn scattering(eye: vec3f, direction: vec3f, distance: f32, r: f32) -> f32 {
    if (u.window.w == 0.0) { return 0.0; }
    let range = min(distance,32.0);
    var light = 0.0;
    for (var i = 0; i < 10; i++) {
        let t = (f32(i)+r)*0.1;
        let pos = eye + direction * (t*range);
        light += 1.0 - shade(ray_coord(pos),pos.y).x;
    }
    let angle = dot(direction,normalize(vec3f(u.sun.x,1.0,u.sun.y)));
    return (range/32.0) * (light*0.1) * (0.58 + 1.82 * pow(saturate(0.5+0.5*angle),7.0));
}

@fragment fn illuminate(in: Corner) -> @location(0) vec4f {
    if (!in_bounds(in.uv)) { return vec4f(0); }
    let px = inside(vec2i(in.uv*u.size.xy));
    let uv = (vec2f(px)+0.5)*u.size.zw;
    let d = depth_at(px);
    if (is_done(px,d)) { return vec4f(0); }
    let r = jitter(in.pos.xy);
    let v = place_of(uv,d);
    let eye = to_world(-u.camera[3].xyz);
    let rel = to_world(v);
    let shafts = scattering(eye, normalize(rel), length(rel),r);
    if (d <= 0.000001 || d >= 0.999999 || -v.z > 85.0) { return vec4f(0,0,shafts,0); }
    let n = normal_at(px,v);
    let geometric = to_world(n);
    var up = geometric;
    if (u.terrain != 0u) {
        let land = textureLoad(occlusion,vec2i(in.pos.xy),0);
        if (land.w > 0.5) {
            up = land.xyz * select(1.0,-1.0,dot(geometric,land.xyz)<0.0);
        }
    }
    let sun = normalize(vec3f(u.sun.x,1.0,u.sun.y));
    let angle = dot(sun,up);
    var cover = 0.0;
    var actors = 0.0;
    if (angle > -0.08) {
        // Only the lighting normal bends. Shadow bias and contact rays
        // must still originate on the true plane of the receiver.
        cover = penumbra(eye+rel,geometric,r);
        let detail = contact(v,n,(u.camera*vec4f(sun,0.0)).xyz,r);
        actors = cast_shadow(rel,geometric,r)*smoothstep(0.0,0.42,angle);
        cover = max(cover,max(detail,actors));
    }
    let key = saturate(angle * 0.84 + 0.12) * (1.0 - cover);
    let h = horizon(uv,v,n,r);
    return vec4f(h.x+0.135*actors*u.sun.z,key,shafts,h.y);
}

@fragment fn smooth_light(in: Corner) -> @location(0) vec4f {
    let center = distance_of(depth_at(vec2i(in.uv*u.size.xy)));
    var sum = vec4f(0);
    var weight = 0.0;
    for (var y = -1; y <= 1; y++) {
        for (var x = -1; x <= 1; x++) {
            let uv = clamp(in.uv + vec2f(f32(x),f32(y))*u.step, u.view.xy + u.step*0.5, u.view.zw - u.step*0.5);
            let z = distance_of(depth_at(vec2i(uv*u.size.xy)));
            let edge = (z-center) / max(0.04,0.017*center);
            let w = (4.0-f32(x*x+y*y)) / (1.0 + edge*edge);
            sum += textureSampleLevel(occlusion,linear,uv,0.0)*w;
            weight += w;
        }
    }
    return sum / max(weight,0.0001);
}
@fragment fn apply_light(in: Corner) -> @location(0) vec4f {
    let px = vec2i(in.pos.xy);
    let d = depth_at(px);
    if (is_done(px,d)) { return vec4f(0,0,0,1); }
    let c = textureLoad(source,px,0).rgb;
    let uv = clamp(in.uv, u.view.xy+u.size.zw, u.view.zw-u.size.zw);
    let l = textureSampleLevel(occlusion,linear,uv,0.0);
    let surface = select(1.0 - fog_at(d),0.0,d <= 0.000001 || d >= 0.999999);
    let y = dot(c,vec3f(0.26,0.60,0.14));
    let fade = smoothstep(0.008,0.125,y);
    var sky = vec4f(0);
    var amount = 0.0;
    if (u.key.w > 0.0) {
        let mirror = u.key.w == 1.0;
        let extent = select(vec2f(34,68),vec2f(12,23),mirror);
        amount = smoothstep(extent.x,extent.y,distance_of(d));
        if (amount > 0.0) {
            let dir = normalize(to_world(place_of(in.uv,d)));
            let paint = select(1.0,0.81+0.19*smoothstep(-0.14,0.0,dir.y),mirror) * u.key.w;
            sky = vec4f((1.0-c)*firmament(dir,mirror)*paint,1.0-0.18*u.key.w);
            if (amount == 1.0) { return sky; }
        }
    }
    let ao = min(0.61,l.r*u.occlusion*1.86);
    let shadow = (1.0-l.g) * u.sun.z * 0.26;
    let lost = surface * (1.0 - (1.0-ao)*(1.0-shadow));
    let bounce = vec3f(0.42,0.78,1.0) * (0.023 + 0.205*l.a) * (1.0-l.g);
    // The level artists painted the shadow of the canopy into the vertex
    // colours. Let that shade attenuate the added sun and foreground haze.
    let open = smoothstep(0.075,0.52,y);
    let key = u.key.rgb * (0.014 + 0.32*c) * l.g * u.sun.z * (0.36+0.64*open);
    let mist = (0.036+0.031*open) * (0.77+0.55*smoothstep(0.40,0.95,l.b));
    let rays = mix(vec3f(0.40,0.68,0.86),u.key.rgb,smoothstep(0.22,0.72,l.b)) * l.b * u.sun.w * mist;
    let ground = vec4f(fade * ((1.0-c)*(key+bounce)*surface + (1.0-0.68*c)*rays),1.0-lost);
    return mix(ground,sky,amount);
}
)"
