// Water overlays use the scene copy from before this draw. The regular GX
// material, including every animated layer and ripple, remains underneath.
R"(
struct Surface {
    @builtin(position) pos: vec4f,
    @location(0) world: vec4f,
    @location(1) normal: vec3f,
    @location(2) across: f32,
};
@vertex fn water_vertex(@location(0) point: vec3f, @location(1) flow: vec4f) -> Surface {
    // Water::Smooth packs the painted width into the unused lower
    // half of normal Y. Zero marks a camera-facing plume at a landing.
    var normal = flow.xyz*2.0-1.0;
    var across = -1.0;
    var p = point;
    if (flow.y == 0.0) {
        let seed = seeds(point);
        let size = 1.35+0.68*seed.y;
        let corner = vec3f(normal.x,normal.z,0.0)*size;
        // Lift the cloud from the pool and let it billow in front of
        // the sheet. Rebuild the facing in each player's current view.
        p += vec3f(0,0.47*size,0) + to_world(corner + vec3f(0,0,0.38));
        across = seed.x;
    } else if (flow.y < 0.5) {
        across = (flow.y*255.0-1.0)/126.0;
        normal.y = sqrt(max(0.0,1.0-dot(normal.xz,normal.xz)));
    }
    let v = (u.camera * vec4f(p, 1)).xyz;
    let z = -dot(u.proj.zw,vec2f(v.z,1.0));
    let xy = v.xy * u.proj.xy + u.shift*v.z;
    return Surface(vec4f(xy,z+0.000003,-v.z),vec4f(p,flow.a),normal,across);
}

// The late water can itself write depth and has a second surface just
// above it. Use the depth from before the river for the bed and the banks.
fn bed_depth(p: vec2i) -> f32 {
    if (u.again > 0.0) { return distance_of(textureLoad(depths_before,inside(p),0).r); }
    return distance_of(depth_at(p));
}

// Walk the reflected ray to the first crossing of the depth buffer. Reject
// discontinuities and taper the reflection at the edge of each player's view.
fn reflection(origin: vec3f, dir: vec3f, distortion: vec2f) -> vec4f {
    var last = origin;
    for (var i = 0; i < 24; i++) {
        let t = f32(i+1);
        let next = origin + dir * (0.044*t + 0.045*t*t);
        let at = project(next);
        if (next.z >= -0.2 || !in_bounds(at)) { break; }
        let z = bed_depth(vec2i(at*u.size.xy));
        if (-next.z > z) {
            var hi = next;
            var lo = last;
            for (var j = 0; j < 4; j++) {
                let m = (lo+hi)*0.5;
                let screen = project(m);
                let d = bed_depth(vec2i(screen*u.size.xy));
                if (-m.z > d) { hi = m; } else { lo = m; }
            }
            let uv = project(hi);
            let d = bed_depth(vec2i(uv*u.size.xy));
            let diff = abs(hi.z+d);
            let edge = min(uv-u.view.xy,u.view.zw-uv)/(u.view.zw-u.view.xy);
            let confidence = smoothstep(0.0,0.08,min(edge.x,edge.y)) * (1.0 - smoothstep(0.15,1.15,diff));
            // The longest waves steer the ray. The smaller ones displace
            // its footprint. Tracing those individually would turn the
            // edge of every overhang into alternating hits and misses.
            let distance = length(hi-origin);
            let offset = distortion * (u.view.zw-u.view.xy) * min(0.022,0.0039*distance);
            let at_hit = uv + offset;
            let blur = u.size.zw * min(1.95,0.44 + 0.12*distance);
            let c = (colour_at(at_hit) * 2.0 + colour_at(at_hit-blur) + colour_at(at_hit+blur))*0.25;
            return vec4f(c,confidence*smoothstep(0.04,0.48,distance));
        }
        last = next;
    }
    return vec4f(0);
}

// A network of bright edges in the shallow areas. Each centre drifts on
// its own orbit. The difference of the two shortest distances gives the edge.
fn caustic(p: vec2f) -> f32 {
    let cell = floor(p);
    let f = fract(p);
    var nearest = vec2f(9);
    for (var i = -1; i <= 1; i++) {
        for (var j = -1; j <= 1; j++) {
            let offset = vec2f(f32(i),f32(j));
            let phase = seeds(vec3f(cell+offset,3.1)).xy * 6.2831853;
            let d = offset + 0.5 + 0.44*sin(phase+u.time*0.97) - f;
            let x = dot(d,d);
            nearest = vec2f(min(nearest.x,x),min(nearest.y,max(nearest.x,x)));
        }
    }
    return exp2(-12.0*(nearest.y-nearest.x));
}

// Two streams of ripples travelling at different speeds. Smooth,
// non-periodic vector noise keeps long banks free of repeating crests.
fn waves(p: vec2f) -> vec2f {
    let f = fract(p);
    let w = f*f*(3.0-2.0*f);
    let i = vec3f(floor(p),7);
    let a = mix(seeds(i).xy,seeds(i+vec3f(1,0,0)).xy,w.x);
    let b = mix(seeds(i+vec3f(0,1,0)).xy,seeds(i+vec3f(1,1,0)).xy,w.x);
    return mix(a,b,w.y)*2.0-1.0;
}

// Store pre-multiplied hits in the half-resolution scratch texture after
// the lighting pass has finished with it. A miss then blends into its
// neighbours instead of leaving a hard outline at every depth jump.
@fragment fn trace_water(in: Surface) -> @location(0) vec4f {
    let p = in.world.xyz;
    let v = (u.camera*vec4f(p,1)).xyz;
    let face = normalize(cross(dpdx(p),dpdy(p)));
    if (abs(face.y) < 0.61 || v.z < -72.0 || in.world.w < 0.01) { discard; }
    let px = inside(vec2i(project(v)*u.size.xy));
    if (-v.z-distance_of(depth_at(px)) > 0.047) { discard; }
    let swell = waves(p.xz*vec2f(0.73,1.1)+u.time*vec2f(0.08,0.25));
    let q = p.xz+0.24*swell;
    let wave = waves(q*vec2f(1.72,3.45)-u.time*vec2f(0.35,0.59));
    let normal = normalize(in.normal + vec3f(swell.x,0,swell.y)*0.019);
    let direction = reflect(normalize(to_world(v)),normal);
    let eye_ray = (u.camera*vec4f(direction,0)).xyz;
    let normal_v = (u.camera*vec4f(normal,0)).xyz;
    let hit = reflection(v+normal_v*0.046,eye_ray,swell*0.69+wave);
    return vec4f(hit.rgb*hit.a,hit.a);
}

fn blurred_hit(uv: vec2f) -> vec4f {
    let t = u.size.zw*2.7;
    let other = vec2f(t.x,-t.y);
    var hit = textureSampleLevel(layer,linear,uv,0.0)*2.0;
    hit += textureSampleLevel(layer,linear,uv+t,0.0) + textureSampleLevel(layer,linear,uv-t,0.0);
    hit += textureSampleLevel(layer,linear,uv+other,0.0) + textureSampleLevel(layer,linear,uv-other,0.0);
    return vec4f(hit.rgb/max(hit.a,0.001),hit.a/6.0);
}

// Follow the painted width of a waterfall as it turns over the lip.
fn cascade(p: vec3f, across: f32, base: vec3f, fine: f32) -> vec4f {
    let fall = p.y+u.time*5.7;
    let bend = waves(p.xz*0.24 + vec2f(0.0,fall*0.16));
    let x = across*9.0 + bend.x*0.22 + dot(p.xz,vec2f(0.13,0.09));
    let folds = waves(vec2f(x,fall*0.26));
    let threads = waves(vec2f(x*3.7+0.42*folds.y,(p.y+u.time*8.3)*0.57));
    let vein = folds.x + 0.33*threads.x*fine;
    let crest = smoothstep(0.16,0.44,vein);
    let split = smoothstep(0.25,0.68,threads.y+0.46*folds.y)*fine;
    let white = saturate(crest*(0.48+0.52*split)+0.32*split);
    let blue = mix(base,vec3f(0.055,0.40,0.55),0.58);
    let foam = mix(vec3f(0.50,0.91,0.93),vec3f(0.94,1.0,1.0),white);
    return vec4f(mix(blue,foam,white),0.20+0.53*white);
}

// Rough, rising lobes behind a shorter burst of bright droplets. The
// depth gap softens the intersection with rocks and the surface below.
fn impact(in: Surface, distance: f32, fade: f32) -> vec4f {
    let gap = distance_of(depth_at(vec2i(in.pos.xy)))-distance;
    let visible = fade*smoothstep(0.0,0.34,gap)*smoothstep(1.0,3.6,distance);
    let q = in.normal.xz;
    let offset = in.across*27.0;
    let drift = waves(q*2.7 + vec2f(offset,-u.time*0.76));
    let curl = waves(q*6.0 + drift*0.62 + vec2f(offset,-u.time*1.45));
    let body = q*vec2f(1.05,1.0) + vec2f(0,0.19) + drift*0.18 + curl*0.07;
    let rim = 1.0-smoothstep(0.65,1.0,dot(q,q));
    let mist = (1.0-smoothstep(0.03,0.88,dot(body,body)))*(0.32+0.13*curl.x);
    let foam = (1.0-smoothstep(0.03,0.17,dot(body,body)))*0.31;
    // Keep small droplets round. Thresholding the noise alone leaves
    // square patches at the corners of its interpolation grid.
    let cell = q*vec2f(17,14) + vec2f(offset,-u.time*5.6) + drift*0.57;
    let jitter = seeds(vec3f(floor(cell),offset));
    let dotPos = fract(cell) - (0.21 + 0.58*jitter.xy);
    let fleck = 1.0-smoothstep(0.001,0.012+0.03*jitter.z,dot(dotPos,dotPos));
    let spray = fleck*smoothstep(0.24,0.85,curl.y + jitter.z - 0.5)*smoothstep(-0.36,0.12,q.y);
    let tint = mix(vec3f(0.58,0.86,0.91),vec3f(0.96,1.0,1.0),saturate(foam*3.0+spray));
    return vec4f(tint,visible*rim*saturate(mist+foam+spray*0.28));
}

@fragment fn reflect_water(in: Surface) -> @location(0) vec4f {
    let p = in.world.xyz;
    let v = (u.camera*vec4f(p,1)).xyz;
    let px = inside(vec2i(in.pos.xy));
    let base = textureLoad(source,px,0).rgb;
    let face = normalize(cross(dpdx(p),dpdy(p)));
    let footprint = max(length(dpdx(p)),length(dpdy(p)));
    let detail = 1.0-smoothstep(0.046,0.18,footprint);
    let fade = (1.0-smoothstep(30.0,72.0,-v.z)) * in.world.w;
    let clock = u.time;
    if (in.normal.y < 0.0) { return impact(in,-v.z,fade*(1.0-fog_at(in.pos.z))); }
    if (abs(face.y) < 0.61) {
        // An isolated triangle on a rolling river can be just as steep.
        // Reserve the opaque ribbons for mapped waterfall curtains.
        if (in.across >= 0.0) {
            let sheet = cascade(p,in.across,base,detail);
            return vec4f(sheet.rgb,sheet.a*fade*(1.0-fog_at(in.pos.z)));
        }
        let travel = vec3f(p.x*2.1,p.y*0.38+clock*1.84,p.z*2.1);
        let streak = cloud(travel) * cloud(travel*vec3f(3.8,1.46,3.8));
        return vec4f(0.69,0.96,1,0.27*fade*detail*smoothstep(0.22,0.61,streak));
    }
    let swell = waves(p.xz*vec2f(0.73,1.1)+clock*vec2f(0.08,0.25));
    let q = p.xz+0.24*swell;
    let wave = waves(q*vec2f(1.72,3.45)-clock*vec2f(0.35,0.59));
    let tiny = waves(q.yx*vec2f(8.7,3.25)+clock*vec2f(1.08,-0.4));
    let ripple = swell*0.69 + wave + tiny*0.45*detail;
    let normal = normalize(in.normal + vec3f(swell.x,0,swell.y)*0.019);
    let fine = normalize(normal + vec3f(ripple.x,0,ripple.y)*0.06);
    let travel = normalize(to_world(v));
    let hit = blurred_hit(in.pos.xy*u.size.zw + tiny*detail*u.size.zw*2.4);
    let sun = normalize(vec3f(u.sun.x,1,u.sun.y));
    let spark = pow(saturate(dot(reflect(travel,fine),sun)),190.0);
    let fresnel = pow(1.0-saturate(-dot(fine,travel)),3.2);
    let damp = smoothstep(-0.01,0.105,base.g-base.b);
    let sky = mix(vec3f(0.30,0.59,0.69),vec3f(0.27,0.44,0.32),damp);
    let clear = mix(vec3f(0.018,0.34,0.39),vec3f(0.11,0.22,0.095),damp);
    let reflected = mix(base*0.51 + sky*0.49,hit.rgb,hit.a*0.88);
    let liquid = mix(clear, reflected,0.57+0.40*fresnel);
    let floor_z = bed_depth(px);
    let depth = max(0.0,(floor_z+v.z)*abs(travel.y));
    let shallows = (1.0-smoothstep(0.19,1.42,depth))*smoothstep(0.012,0.10,depth);
    let beads = caustic(q*vec2f(2.5,3.14)+0.31*wave+clock*vec2f(0.086,0.024))*detail;
    let foam = (1.0-smoothstep(0.0,0.23+0.14*wave.y,depth))*smoothstep(0.006,0.024,depth);
    let glitter = smoothstep(0.63,0.96,dot(ripple,vec2f(0.27,0.55)))*detail;
    let shine = spark*0.65 + glitter*0.22 + beads*shallows*(0.12+0.10*wave.y) + foam*(0.19+0.30*beads);
    let weight = 0.24 + 0.37*fresnel + 0.12*hit.a;
    let tint = mix(vec3f(0.75,1.0,1.0),u.key.rgb,saturate(spark+glitter));
    let color = (liquid*weight+shine*tint)/(weight+shine);
    let whitecaps = smoothstep(0.28,0.72,min(base.g,base.b));
    let opacity = fade*min(0.94,weight+shine)*(1.0-0.67*whitecaps);
    // The bed has already been lit. Shading the two water layers as
    // solids casts a dark line along their otherwise transparent join.
    if (u.again > 0.0) { return vec4f(mix(base,color,opacity),1); }
    return vec4f(color,opacity);
}
)"
