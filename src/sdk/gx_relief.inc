// Light the world's larger surfaces at a fixed scale, even where the old
// mapping stretches a handful of texels across an entire cliff.
R"(
struct Land {
    @builtin(position) clip: vec4f,
    @location(0) world: vec3f,
    @location(1) @interpolate(flat) kind: u32,
    @location(2) normal: vec3f,
};

fn land_normal(bytes: vec2f, corner: u32) -> vec3f {
    let xy = vec2f((vec2u(bytes) >> vec2u(corner*8u)) & vec2u(255u)) / 127.5 - 1.0;
    let z = 1.0 - abs(xy.x) - abs(xy.y);
    let unfold = (1.0-abs(xy.yx))*sign(xy);
    return normalize(vec3f(select(xy,unfold,z<0.0),z));
}

// The sun grid stores two inverted sides in light space. Recover the
// original sides for the camera and undo the shear by the sun direction.
@vertex fn earth(@builtin(vertex_index) i: u32, @location(0) a: vec4f,
                 @location(1) inv: vec4f, @location(2) rise: vec4f) -> Land {
    if (a.w >= 0.0) { return Land(vec4f(2,2,2,1),vec3f(0),0u,vec3f(0)); }
    let det = inv.x*inv.w-inv.y*inv.z;
    var p = a.xyz;
    if (i == 1u) { p += vec3f(vec2f(inv.w,-inv.z)/det,rise.x); }
    if (i == 2u) { p += vec3f(vec2f(-inv.y,inv.x)/det,rise.y); }
    let w = vec3f(p.xy + u.sun.xy*p.z, p.z).xzy;
    let v = (u.camera*vec4f(w,1.0)).xyz;
    let z = -dot(u.proj.zw,vec2f(v.z,1));
    let clip = vec4f(v.xy*u.proj.xy + u.shift*v.z,z+0.000012,-v.z);
    return Land(clip,w,u32(-a.w),land_normal(rise.zw,i));
}

// The centre of a half-size pixel can lie between depth samples. Move
// along the triangle's plane to the depth sample used by illuminate.
@fragment fn slopes(in: Land) -> @location(0) vec4f {
    let size = max(floor(u.size.xy*0.5),vec2f(1));
    let px = inside(vec2i(in.clip.xy*u.size.xy/size));
    let offset = (vec2f(px)+0.5)*size*u.size.zw - in.clip.xy;
    let slope = vec2f(dpdx(in.clip.z),dpdy(in.clip.z));
    let depth = in.clip.z + dot(offset,slope) - 0.000012*in.clip.w;
    let d = depth_at(px);
    if (d <= 0.0 || abs(depth-d) > max(0.0000003,0.00029*d)) { discard; }
    return vec4f(normalize(in.normal),1);
}

// Project across all three axes. Mip levels follow the footprint of
// the projected pixel, also on near-vertical and grazing surfaces.
fn relief_tile(p: vec3f, weight: vec3f) -> vec4f {
    let x = textureSample(layer,linear,p.yz);
    let y = textureSample(layer,linear,p.xz);
    let z = textureSample(layer,linear,p.xy);
    return (weight.x*x + weight.y*y + weight.z*z) / max(dot(weight,vec3f(1)),0.001) - 0.5;
}
fn material(kind: u32, moss: f32) -> vec4f {
    if (kind == 4u) { return vec4f(0,0,0,1); }
    if (kind == 3u) { return vec4f(0,0.53,0,0.47); }
    if (kind == 1u) { return vec4f(1,0,0,0); }
    return vec4f(moss,1.0-moss,0,0);
}
@fragment fn relief(in: Land) -> @location(0) vec4f {
    let p = in.world;
    let n = normalize(in.normal);
    let weight = n*n*n*n;
    let sun = normalize(vec3f(u.sun.x,1.0,u.sun.y));
    let step = 0.029 * (sun - n*dot(n,sun));
    let grain = relief_tile(p*0.31,weight);
    let fine = relief_tile(p.zxy*0.73+0.25,weight.zxy);
    // Project the sun onto the surface and take the directional
    // derivative over a fixed footprint. Derivatives of the sampled
    // heights in screen space would light whole 2x2 blocks together.
    let behind = relief_tile((p-step)*0.31,weight);
    let ahead = relief_tile((p+step)*0.31,weight);
    let px = inside(vec2i(in.clip.xy));
    let c = textureLoad(source,px,0).rgb;
    let moss = smoothstep(0.015,0.104,min(c.g-c.r,c.g-c.b));
    let brush = material(in.kind,moss);
    let ice = in.kind == 4u;
    let h = dot(grain + fine*0.33,brush);
    let slope = dot(behind-ahead,brush) * select(0.69,0.35,ice);
    let d = depth_at(px);
    let v = p - to_world(-u.camera[3].xyz);
    let distance = length(v);
    let dz = abs(distance_of(d) - 1.0/in.clip.w);
    let fade = (1.0-smoothstep(12.0,28.0,distance)) * (1.0-fog_at(d));
    if (fade <= 0.0 || dz > max(0.012,0.0015*distance)) { return vec4f(0,0,0,1); }
    let uv = clamp(in.clip.xy*u.size.zw,u.view.xy+u.size.zw,u.view.zw-u.size.zw);
    let key = textureSampleLevel(occlusion,linear,uv,0.0).g;
    let bent = normalize(n+step*slope*34.0);
    let shine = pow(saturate(dot(bent,normalize(sun-normalize(v)))),select(24.0,62.0,ice));
    let value = fade * (h*select(0.36,0.23,ice) + slope*(0.17+0.47*key));
    let lit = u.key.rgb*max(0.0,value)*(0.086+c) +
              mix(u.key.rgb,vec3f(0.8,0.93,1),0.55)*key*shine*fade*select(0.046,0.182,ice);
    return vec4f(lit,clamp(1.0+value,0.59,1.0));
}
)"
