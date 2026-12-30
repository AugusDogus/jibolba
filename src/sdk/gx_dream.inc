// The dream sky. Sample a volume by direction, with no seam behind the
// camera. Two constellations at different scales twinkle independently.
R"(
fn seeds(p: vec3f) -> vec3f {
    var a = fract(p*vec3f(0.1031,0.1030,0.0973));
    a += dot(a, a.yxz+33.33);
    return fract((a.xxy+a.yxx)*a.zyx);
}

fn cloud(p: vec3f) -> f32 {
    let f = fract(p);
    let w = f*f*(3.0-2.0*f);
    let i = floor(p);
    let ix = vec3f(1,0,0);
    let iy = vec3f(0,1,0);
    let iz = vec3f(0,0,1);
    let a = mix(seeds(i).x,seeds(i+ix).x,w.x);
    let b = mix(seeds(i+iy).x,seeds(i+iy+ix).x,w.x);
    let c = mix(seeds(i+iz).x,seeds(i+iz+ix).x,w.x);
    let d = mix(seeds(i+iy+iz).x,seeds(i+iy+iz+ix).x,w.x);
    return mix(mix(a,b,w.y),mix(c,d,w.y),w.z);
}

fn stars(angles: vec2f, count: f32, glare: f32) -> vec3f {
    let grid = angles*count;
    let cell = floor(grid);
    let choice = seeds(vec3f(cell, count));
    if (choice.z < 0.64) { return vec3f(0); }
    let offset = fract(grid) - (0.22 + 0.56*choice.xy);
    let r = 0.63 + 0.36 * sin(22.0 * choice.x + u.time * (1.0 + 1.47*choice.z));
    let size = (0.035 + 0.054*choice.y) * (0.65 + 0.37*r);
    let d = offset / size;
    let sharp = exp2(-3.9 * dot(d,d));
    let halo = exp2(-0.22 * dot(d,d));
    let k = smoothstep(0.96,1.0,choice.z)*glare;
    let rays = exp2(-4.5*min(abs(d.x),abs(d.y))-0.92*(abs(d.x)+abs(d.y)));
    let tint = mix(vec3f(0.36,0.82,1),vec3f(1,0.84,0.57),choice.x);
    return tint * (r*0.82+0.3) * (sharp + 0.055*halo + k*(0.43*halo + 2.0*rays));
}

fn firmament(incoming: vec3f, mirror: bool) -> vec3f {
    var dir = incoming;
    if (mirror && dir.y < 0.0) {
        // From the horizon down the world is a dark mirror.
        let ripple = 0.0021 * sin(dir.y*146.0 + 2.6*u.time + 8.1*dir.x);
        dir.y = -dir.y + ripple;
        dir = normalize(dir);
    }
    let angle = atan2(dir.z,dir.x);
    let latitude = asin(clamp(dir.y,-1.0,1.0));
    let angles = vec2f(angle,latitude) / 6.2831853 + 0.5;
    let t = u.time*0.029;
    let travel = vec3f(0.41*t,0.03*t,0.24*t);
    let p = dir*4.1;
    let curl = cloud(p+travel);
    let q = p + vec3f(0.82,-1.16,0.63)*(curl-0.5);
    let veil = 0.55*cloud(q*2.52+travel) + 0.26*cloud(q*6.7+13.8)
               + 0.13*cloud(q*15.1-travel) + 0.06*cloud(q*37.0);
    let stripe = latitude - 0.28 + 0.23*sin(angle*3.0 + 0.48*t) + 0.25*(curl - 0.5);
    let band = exp2(-9.0*stripe*stripe);
    let nebula = smoothstep(0.24,0.82,veil) * (0.14 + band*0.86);
    let pearl = smoothstep(0.53,0.87,veil + 0.085*band) * band;
    let blue = vec3f(0.004,0.18,0.36);
    let indigo = vec3f(0.20,0.052,0.33);
    let gas = mix(blue,indigo,smoothstep(-0.25,0.58,sin(4.0*angle)+curl-0.5));
    var glow = gas*nebula + vec3f(0.14,0.20,0.21)*pearl;
    // The base of a curtain is sharp, with a much longer veil above it.
    let arc = latitude - 0.14 - 0.13*sin(4.0*angle + 0.6*t) - 0.09*(curl-0.5);
    let rays = cloud(vec3f(dir.x*164.0, dir.z*164.0, t + 2.0*arc));
    let sheet = exp2(-abs(arc)*select(73.0,12.0,arc>0.0)) * smoothstep(0.29,0.75,curl);
    glow += vec3f(0.035,0.46,0.38) * sheet * (0.5 + rays*0.5);
    let specks = stars(angles, 136.0,1.1) + 0.56*stars(angles, 372.0,0.05);
    return glow + specks * (0.26 + 0.74*band) * (1.0-smoothstep(0.82,0.99,abs(dir.y)));
}
)"
