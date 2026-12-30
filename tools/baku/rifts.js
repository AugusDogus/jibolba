// Props from the nightmare rifts. Build the paint into the rings so the
// streaks follow the turn of each form, right through its broken ends.
import bpy from 'bpy';
import { start, mesh, publish, studio } from './studio.js';

start();
const { PI, sin, cos, abs, max, min } = Math;
const turn = 2*PI;
const rgb = n => [n >> 16, (n >> 8) & 255, n & 255];
const sat = n => max(0, min(1, n));
const add = (a, b, s = 1) => a.map((x, i) => x + s*b[i]);
const mix = (a, b, t) => a.map((x, i) => x + t*(b[i]-x));
const unit = p => p.map(x => x/Math.hypot(...p));
const cross = ([x,y,z], [u,v,w]) => [y*w-z*v, z*u-x*w, x*v-y*u];
const polar = (a, r, h) => [r*cos(a), r*sin(a), h];

// Rings run counterclockwise looking from the tip. Cap both poles even on
// the little tendrils, which the camera can see from underneath.
function shell(name, sides, foot, rows, tip) {
    const points = [], colors = [], faces = [];
    function vertex([p, c]) {
        colors.push(c);
        return points.push(p)-1;
    }
    const bottom = vertex(foot), top = vertex(tip);
    const rings = rows.map(sample =>
        Array.from({length: sides}, (_, i) => vertex(sample(turn*i/sides, i))));
    for (let i = 0; i < sides; ++i) {
        const j = (i+1)%sides;
        let last = rings[0];
        faces.push([bottom, last[j], last[i]]);
        for (let k = 1; k < rings.length; ++k) {
            const row = rings[k];
            faces.push([last[i], last[j], row[j]], [last[i], row[j], row[i]]);
            last = row;
        }
        faces.push([last[i], last[j], top]);
    }
    return {name, points, colors, faces};
}

// Fit all parts together, keeping the game pivot even on offset scenery.
// Boxes below use game coordinates. The studio is Z-up, looking along Y.
function fit(parts, [x0,y0,z0, x1,y1,z1]) {
    const low = [x0,-z1,y0], high = [x1,-z0,y1];
    const all = parts.flatMap(p => p.points);
    const lo = low.map((_, i) => min(...all.map(p => p[i])));
    const hi = low.map((_, i) => max(...all.map(p => p[i])));
    const place = p => p.map((v, i) => low[i] + (high[i]-low[i])*(v-lo[i])/(hi[i]-lo[i]));
    return parts.map(({name, points, faces, colors}) => mesh(name, points.map(place), faces, colors));
}

// Glassy blue eyes. The iris is the north pole, including on the eyes
// without stalks. Its fine strokes turn with the curvature of the lens.
function eye() {
    const rings = [
        // radius, height, body colour, accent
        [0.232,-0.617,0x55203f,0x622535], [0.303,-0.595,0x743957,0xbf6546],
        [0.386,-0.547,0x58613f,0x7c3447], [0.465,-0.484,0x377565,0x777343],
        [0.555,-0.374,0x237377,0x627a56], [0.627,-0.237,0x237692,0x359684],
        [0.665,-0.102,0x28779a,0x5188ac], [0.672, 0.000,0x378cba,0x7198be],
        [0.659, 0.132,0x459fd0,0x8ec5de], [0.617, 0.264,0x66b3dd,0x97dbef],
        [0.557, 0.372,0x89d2ef,0xc1efff], [0.492, 0.449,0x9bdcfc,0xd3fbff],
        [0.406, 0.527,0xa9eaff,0xe4fcff], [0.346, 0.566,0x8dd7ff,0xd3e4ff],
        [0.308, 0.593,0x69a6eb,0xabbbff], [0.288, 0.608,0x394584,0x5b77c9],
        [0.273, 0.617,0x10154b,0x2a408b], [0.254, 0.625,0x283e9a,0x7165ce],
        [0.232, 0.637,0x353ea6,0x76b7ff], [0.187, 0.651,0x302474,0x4f6ece],
        [0.157, 0.659,0x17113f,0x492c8d], [0.148, 0.660,0x0b0924,0x150d30],
        [0.111, 0.665,0x06071c,0x100b28], [0.058, 0.670,0x070817,0x0e0825],
    ];
    const skin = rings.map(([r, h, body, light], k) => a => {
        const stroke = sin(17*a - 4*h + sin(6*a+7*h));
        const spoke = 0.47 + 0.28*cos(21*a-14*r) + 0.25*cos(13*a+7*r);
        const glow = 0.42 + 0.29*cos(a*3-1.7+h*4) + 0.17*stroke + 0.1*sin(7*a-12*h);
        let c = mix(rgb(body), rgb(light), k >= 15 ? spoke : glow);
        if (k >= 15 && k <= 20) c = mix(c, rgb(0x7ae8ff), sat(-sin(a+0.58))*spoke*0.46);
        const width = r*(1 + (k >= 14 ? 0.009*stroke : 0.005*sin(4*a+3*h)));
        return [polar(a, width, h), c];
    });
    const globe = shell('Upturned eye', 48, [[0,0,-0.625], rgb(0x352139)], skin, [[0,0,0.672], rgb(0x070617)]);
    // Small brush-shaped catchlights conform to the domed cornea.
    function fleck(x,y,w,h,a) {
        function sample(u,v,lift,c) {
            const dx = x+w*u*cos(a)-h*v*sin(a), dy = y+w*u*sin(a)+h*v*cos(a);
            const z = 0.672 - 0.73*(dx*dx+dy*dy);
            return [[dx,dy,z+lift],rgb(c)];
        }
        const rows = [[0.88,-0.012,0x688ef7],[1,0.002,0xcefaff],[0.73,0.010,0xffffff]];
        return shell('Cornea glint', 14, sample(0,0,-0.02,0x344f99),
            rows.map(([r,l,c]) => t => sample(r*cos(t),r*sin(t),l,c)),
            sample(0,0,0.014,0xffffff));
    }
    return [globe, fleck(0.024,-0.211,0.029,0.094,0.11), fleck(-0.071,0.098,0.054,0.041,0.58),
        fleck(-0.145,0.047,0.020,0.015,-0.42)];
}

// A ridged collar gathers the trailing feelers before they fan out. The
// larger eye sweeps forward. The small hanging one trails almost straight.
function feelers(long) {
    const collar = [
        [0.165,-0.758,0x50223c], [0.202,-0.720,0x97365b], [0.191,-0.679,0x752444],
        [0.239,-0.603,0xbd5860], [0.329,-0.559,0x86404b], [0.335,-0.512,0x6a3446],
    ].map(([r,h,c]) => a => {
        const ridge = cos(7*a+3*h);
        return [polar(a, r*(1+0.059*ridge), h+0.012*sin(3*a)), mix(rgb(c),rgb(0xe78b74),0.18+0.16*ridge)];
    });
    const root = shell('Frilled collar', 35, [[0,0,-0.78],rgb(0x421436)], collar, [[0,0,-0.46],rgb(0x6a3446)]);
    // spread, sweep, tip height, thickness, turn
    const strands = [
        [-0.246,-0.408,1.647,0.095, 0.131], [-0.077,-0.632,1.746,0.058, 0.307],
        [ 0.110,-0.434,1.574,0.084, 0.122], [ 0.299,-0.018,1.631,0.059, 0.163],
        [ 0.094, 0.271,1.706,0.093, 0.182], [-0.099, 0.152,1.857,0.105, 0.302],
        [-0.218, 0.368,1.374,0.063, 0.196],
    ];
    const colors = [0x4c173a,0x992451,0xe85a79,0xb73065,0x922562,0x792565,0x59174d,0x371340].map(rgb);
    const arms = strands.map(([x,y,length,width,bend], i) => {
        const at = t => {
            const wave = sin(PI*t);
            const s = 0.35+0.58*t+0.39*wave*wave;
            const forward = long ? 0.38*y : y;
            const reach = (length-0.651)*(long ? 1.68 : 1);
            return [x*s + 0.033*sin(i+6*t)*wave, forward*(0.17+0.81*t+0.48*wave*wave)
                + bend*t**4*(long ? 0.09 : 1), -0.651-t*reach];
        };
        const rows = Array.from({length:16}, (_, j) => {
            const t = j/16, p = at(t);
            const axis = unit(add(at(t+0.01), at(t-0.01), -1));
            const u = unit(cross([0,1,0],axis)), v = cross(axis,u);
            const r = width*(1.02-0.90*t*t + 0.112*sin(10*t+i));
            const k = t*7;
            const c = mix(colors[Math.floor(k)], colors[Math.floor(k)+1], k%1);
            return a => {
                const stripe = sat(0.50+0.36*cos(3*a+2*t+i)+0.23*cos(a+1));
                const radius = r*(0.91+0.13*stripe);
                const ink = mix(c, rgb(0x290b35), (1-stripe)*0.64);
                const hue = mix(ink, rgb(0xffac81), stripe**4*(0.68-0.49*t));
                return [add(add(p,u,radius*cos(a)),v,radius*sin(a)),hue];
            };
        });
        return shell('Trailing filament '+(i+1), 10, [at(-0.05),colors[0]], rows, [at(1),colors[7]]);
    });
    return [root, ...arms];
}

// The tip leans back in local space. One of the ground clusters has two
// straight-on teeth and a third that cuts to the right across the player.
function tooth(kind) {
    const loose = kind === 'loose';
    const yaw = kind === 'side' ? -1.41 : 0;
    const at = (x,y,h) => [x*cos(yaw)-y*sin(yaw), x*sin(yaw)+y*cos(yaw), h];
    const tilt = kind === 'back' || kind === 'side' ? 0 : 0.129;
    const pits = [
        // Angle, height, width, cut depth
        [-1.51,0.306,0.085,0.041], [-1.18,0.251,0.043,0.021],
        [-0.403,0.280,0.062,0.023], [0.049,0.199,0.097,0.044],
        [1.201,0.323,0.076,0.037], [2.349,0.413,0.046,0.031],
        [-2.561,0.523,0.062,0.022], [-1.042,0.644,0.037,0.018],
    ];
    const tone = [0x512237,0x96442e,0xb46437,0xc7763e,0xe8944c,0xf2ab61,0xffda8f,0xffedbd].map(rgb);
    const rows = Array.from({length:28}, (_, i) => {
        const t = i/28, k = 7*t;
        const r = 0.622*(1-t)**0.86*min(1, 0.758+1.48*t);
        const core = mix(tone[Math.floor(k)],tone[Math.floor(k)+1],k%1);
        return a => {
            a += 0.027*sin(13*t+4*a);
            const ridge = cos(7*a+1.3*t+sin(4*a)) + 0.46*cos(12*a-2*t+0.4);
            const grain = 0.72*cos(5*a+2*t) + 0.36*sin(41*t+4*a) + 0.32*cos(9*a-7*t);
            let w = r*(1 + 0.028*ridge + 0.013*grain);
            let c = mix(core,rgb(0x6f2c29),sat(-grain)*0.29);
            c = mix(c,rgb(0xffeca2),sat(0.15*grain+0.17*ridge+0.16*t));
            // Dents with a warm worn lip and an ochre shadow inside.
            for (const [u,v,s,depth] of pits) {
                const dist = Math.hypot(2*r*sin(0.5*(a-u)),1.44*(t-v))/s;
                const pit = sat(1.23-dist), edge = sat(1-2.24*abs(dist-1.18));
                w += depth*(0.46*edge-pit*pit);
                c = mix(mix(c,rgb(0xfaba74),edge*0.67),rgb(0x451f2c),pit*0.88);
            }
            const x = w*cos(a)+tilt*t*t;
            const y = w*sin(a)+0.612*t*t*t-0.08*t;
            const h = 0.31 + 1.477*t + (1-t)*(0.067*sin(a)+0.036*cos(4*a));
            return [at(x,y,h), c];
        };
    });
    const crown = shell('Pitted amber crown', 48, [[0,0,0.205],tone[0]], rows,
        [at(tilt,0.532,1.787),tone[7]]);
    // Layers of slate and olive skin fold around the enamel. On a floating
    // tooth, the socket narrows again underneath to expose both roots.
    const rim = loose ? [
        [0.33,-0.292,0x435344], [0.422,-0.224,0x83905c], [0.467,-0.156,0x535b50],
        [0.576,-0.028,0x374048], [0.608,0.049,0x1f2533], [0.655,0.118,0x574752],
        [0.674,0.205,0x303242], [0.668,0.251,0x212633], [0.647,0.313,0x43464d],
    ] : [
        [0.893,kind === 'deep' ? -0.523 : -0.089,0x211b32],
        [1.041,kind === 'deep' ? -0.480 : -0.046,0x282234],
        [1.003,kind === 'deep' ? -0.279 : 0.005,0x4a4249],
        [0.903,0.098,0x34414a], [0.877,0.131,0x252435], [0.861,0.185,0x494052],
        [0.846,0.236,0x414346], [0.801,0.291,0x536052], [0.725,0.325,0x748060],
        [0.681,0.334,0x2c3740],
    ];
    rim.push([0.639,0.37,0x414846], [0.638,0.421,0x698451], [0.625,0.489,0x83a45c],
        [0.577,0.542,0xb4ca7b], [0.522,0.522,0x445035], [0.440,0.458,0x322131]);
    const socket = rim.map(([r,h,color]) => a => {
        const t = sat(2.45*h);
        const wrinkle = cos(a*5-2*h) + 0.47*sin(a*9+h*3);
        const w = r*(1+0.029*wrinkle);
        const z = h+t*(0.068*sin(a)+0.037*cos(4*a)+0.024*wrinkle);
        const ink = mix(rgb(color),rgb(0x1b1431),sat(-0.37*wrinkle));
        return [at(w*cos(a),w*sin(a),z), mix(ink,rgb(0xb3c87f),sat(0.16*wrinkle))];
    });
    const base = shell('Striped socket', 36, [[0,0,rim[0][1]],rgb(0x211a29)], socket, [[0,0,0.425],rgb(0x241428)]);
    if (!loose) return [base, crown];
    const roots = [-1,1].map(s => {
        const size = s > 0 ? 1 : 0.854;
        const atRoot = (t,a,r) => [r*cos(a)+0.054*s*t, r*sin(a)*0.87 + s*(0.157 + 0.153*sin(2.5*t)),
            -0.072 - t*size*1.16];
        const split = Array.from({length:10}, (_, i) => {
            const t = 0.94-0.104*i;
            return a => {
                const streak = sin(6*a + t*2.4) + 0.5*cos(4*a - t);
                const radius = 0.36*(1-t)**0.81*(1 + 0.056*streak);
                const c = mix(rgb(0x87412e),rgb(0xffdf9b),sat(0.22 + 0.77*t + 0.17*streak));
                return [atRoot(t,a,radius),c];
            };
        });
        return shell('Split root', 20, [atRoot(1,0,0),tone[7]], split, [atRoot(-0.09,0,0),tone[0]]);
    });
    return [base, crown, ...roots];
}

// A fiddlehead in the rift colours. Its fat base breaks on the bias.
// The two other joints run across the neck and the crest of the hook.
function curl(yaw, high = false) {
    function place(d,v,z) {
        return [d*cos(yaw)-v*sin(yaw), d*sin(yaw)+v*cos(yaw), z];
    }
    const stem = [
        // height, reach, girth, surface, ridges
        [0.00,-0.04,0.823,0x142f3b,0x214042], [0.04,-0.04,0.865,0x173746,0x37694f],
        [0.12,-0.04,0.880,0x194050,0x487758], [0.25,-0.02,0.894,0x155057,0x518855],
        [0.39, 0.01,0.912,0x195358,0x8d9f49], [0.52, 0.04,0.936,0x1b5a5c,0xbbba46],
        [0.66, 0.06,0.950,0x176866,0xc8cd4d], [0.79, 0.07,0.938,0x1a7f71,0xdcd657],
        [0.92, 0.06,0.893,0x239c83,0xe5df60], [1.04, 0.04,0.830,0x34ae8a,0xeee967],
        [1.16, 0.01,0.746,0x47bc91,0xe4e764], [1.27,-0.03,0.666,0x47b998,0xd5e854],
        [1.38,-0.06,0.598,0x45b394,0xd3e545], [1.49,-0.08,0.538,0x33a38e,0xb4d442],
        [1.58,-0.09,0.507,0x379786,0x9bc644], [1.62,-0.09,0.500,0x469477,0xacc74e],
    ];
    const widthAt = (a,q) => 1+0.04*cos(5*a+1.57*q)+0.025*(sin(3*a+5*q)+0.57*sin(7*a-4*q));
    const leanAt = q => high ? -0.37*q*q : 0;
    // Emboss the swirls as tapering ribbons. One edge catches the light
    // and the other sinks into the body, following the stem's flutes.
    function spiral(phase, level, size) {
        function section(t) {
            const b = 8.38*t+phase, r = size*(0.04+0.286*t);
            const width = size*(0.022+0.028*sin(PI*t));
            return a => {
                const distance = r+width*cos(a);
                const u = phase+1.14*distance*cos(b), z = level+distance*sin(b);
                const i = stem.findIndex(row => row[0] >= z);
                const prev = stem[i-1], next = stem[i];
                const k = (z-prev[0])/(next[0]-prev[0]);
                const center = prev[1]+k*(next[1]-prev[1])+leanAt(z/1.62);
                const base = (prev[2]+k*(next[2]-prev[2]))*widthAt(u,z/1.62);
                const rad = base-width*(0.24+0.78*sin(a));
                const hue = mix(rgb(0x175956),rgb(0xe8ee65),sat(0.47+0.47*cos(a)-0.18*sin(a)+0.16*cos(b)));
                return [place(center+rad*cos(u),rad*sin(u),z),hue];
            };
        }
        const rows = Array.from({length:32},(_,i) => section((i+1)/33));
        return shell('Inlaid whorl', 7, section(0)(PI/2), rows, section(1)(PI/2));
    }
    function shoulder(left) {
        function sample([h,d,r,base,ridge], inset, cut) {
            const q = h/1.62, bias = 2.31-1.40*q;
            const start = left ? bias : -bias, end = left ? turn-bias : bias;
            const center = 0.5*(cos(bias)+(left ? -1 : 1));
            const lean = leanAt(q);
            function skin(a) {
                const lobe = cos(5*a+1.57*q);
                const flow = sin(3*a+5*q) + 0.57*sin(7*a-4*q);
                const shape = widthAt(a,q);
                const gold = sat(0.27+0.28*flow+0.21*lobe-0.34*cos(a));
                const color = mix(rgb(base),rgb(ridge),gold);
                return [shape*cos(a),shape*sin(a),color];
            }
            return (_,i) => {
                let [u,v,c] = skin(start+(end-start)*i/24);
                if (i > 24) {
                    const t = (i-24)/8, p = skin(end), b = skin(start);
                    u = p[0]+(b[0]-p[0])*t;
                    v = p[1]+(b[1]-p[1])*t;
                    // Bands of sap inside the split stem.
                    const ring = Math.hypot(2*t-1+0.09*sin(6*q), 2*q-1);
                    c = mix(rgb(0x186455),rgb(0xd7d650),sat(1.02-0.78*ring+0.28*cos(14*ring)));
                    c = mix(c,rgb(0xffad44),sat(1.39-4.5*ring));
                }
                const trim = left ? -0.002 : 0.002;
                const pos = place(d+lean+r*(center+(u-center)*inset+trim), v*r*inset, h);
                return [pos,cut || c];
            };
        }
        const rows = [sample(stem[0],0.82,rgb(0x24334a)), ...stem.map(row => sample(row,1))];
        rows.push(sample(stem[15],0.91,rgb(0x408167)), sample(stem[15],0.71,rgb(0xe4d775)));
        const mid = row => {
            const [h,d,r] = row, q = h/1.62;
            return place(d+leanAt(q)+r*0.5*(cos(2.31-1.40*q)+(left ? -1 : 1)),0,h);
        };
        const body = shell(left ? 'Curl wedge' : 'Curl shoulder', 32, [mid(stem[0]),rgb(0x192640)], rows,
            [mid(stem[15]),rgb(0x93502e)]);
        const marks = left ? [spiral(2.39,1.01,0.87),spiral(3.98,0.86,0.94)] :
            [spiral(-0.79,1.03,1.04),spiral(0.83,0.94,0.97)];
        // Each whorl travels with its own fragment.
        for (const mark of marks) {
            const offset = body.points.length;
            body.faces.push(...mark.faces.map(f => f.map(i => i+offset)));
            body.points.push(...mark.points);
            body.colors.push(...mark.colors);
        }
        return body;
    }
    // The sweep angle measures clockwise from vertical. Integrate a series
    // of circular arcs, shortening the radius as the hook coils in.
    let d = high ? -0.46 : -0.09, h = 1.608, a = 0;
    const path = [];
    function arc(deg, steps, radius, width, hue, shine) {
        const da = (deg*PI/180-a)/steps, prev = path[path.length-1];
        for (let i = 1; i <= steps; ++i) {
            const t = i/steps;
            d += radius*(cos(a)-cos(a+da));
            h += radius*(sin(a+da)-sin(a));
            a += da;
            path.push({d,h,a, r: prev.r+(width-prev.r)*t, body: mix(prev.body,rgb(hue),t), light: mix(prev.light,rgb(shine),t)});
        }
    }
    path.push({d,h,a:0,r:0.503,body:rgb(0x429a7d),light:rgb(0xb8c451)});
    if (high) {
        arc(-30,6,-0.813,0.466,0x519e72,0xd3cb4a);
        arc(0,6,0.805,0.42,0x539d68,0xe9b944);
    }
    arc(18,4,0.981,0.453,0x943e29,0xffb72d);
    arc(42,5,0.872,0.434,0x996625,0xffe742);
    arc(67,5,0.834,0.416,0xc37826,0xfff47b);
    arc(91,5,0.801,high ? 0.307 : 0.407,0xa94b26,0xffb333);
    const joint = path.length-1;
    if (high) {
        arc(114,6,0.855,0.218,0xba992e,0xffdf50);
        arc(129,5,0.714,0.111,0x928b39,0xe3ee5c);
        arc(116,4,-0.317,0.037,0x2c916d,0xffeb73);
    } else {
        arc(129,6,0.601,0.371,0xb9832d,0xffee65);
        arc(167,6,0.568,0.279,0xb77024,0xffca3b);
        arc(216,6,0.502,0.201,0x657a35,0xffdc60);
        arc(257,5,0.288,0.145,0x1e7f66,0xa9dc53);
        arc(301,5,0.245,0.098,0x179780,0xb4ce39);
        arc(337,4,0.189,0.043,0x2c916d,0xffeb73);
    }
    function hook(end) {
        const chain = end ? path.slice(joint) : path.slice(0,joint+1);
        const first = chain[0], last = chain[chain.length-1];
        const point = (p,x,v,s) => place(p.d+x*cos(p.a)+s*sin(p.a),v,p.h-x*sin(p.a)+s*cos(p.a));
        function band(p, scale, s, cut) {
            return t => {
                const stroke = cos(6*t + 1.91*p.a)+0.53*cos(3*t+2.5*p.a);
                const r = scale*p.r*(1+0.036*stroke);
                const strength = sat(0.53-0.29*cos(t)+0.24*stroke+0.17*sin(8*p.a+t));
                const c = cut || mix(p.body,p.light,strength);
                return [point(p,r*cos(t),r*sin(t),s),c];
            };
        }
        const rows = [band(first,0.66,0,rgb(0xe6bf64)), band(first,0.92,0,rgb(0xad722f))];
        for (const p of chain) rows.push(band(p,1,p === first ? 0.012 : p === last ? -0.01 : 0));
        if (!end) rows.push(band(last,0.92,-0.003,rgb(0xd88532)),band(last,0.68,-0.003,rgb(0xffeb98)));
        return shell(end ? 'Curl tip' : 'Curl crest', 28,
            [point(first,0,0,0),rgb(0x9f5429)], rows,
            [point(last,0,0,end ? 0.07 : -0.003),rgb(end ? 0xf1f475 : 0xc9743f)]);
    }
    // The low flared skirt belongs to the intact stem.
    const foot = [[1.24,-0.023,0x243845],[1.288,0.023,0x335053],[1.07,0.061,0x3d6850],
        [0.914,0.092,0x224751],[0.809,0.168,0x173342]].map(([r,h,c]) => t =>
        [polar(t,r*(1+0.032*cos(7*t)+0.021*sin(3*t)),h),mix(rgb(c),rgb(0x769343),0.12+0.12*cos(6*t))]);
    const skirt = shell('Mossy skirt', 36, [[0,0,-0.023],rgb(0x25334b)], foot, [[0,0,0.18],rgb(0x183847)]);
    return [shoulder(true), shoulder(false), hook(true), hook(false), skirt];
}

// Studio arrangement. Publish in bind space before grouping the parts
// for the photograph. The game fits the static size variants to each box.
const counts = {};
function show(id, parts, box, location, scale = 1, tilt = 0, spin = 0) {
    const objects = fit(parts, box);
    counts[id] = publish(id, objects);
    if (id === 'rift_curl') {
        for (let i = 0; i < 4; ++i) counts[id+'_'+i] = publish(id+'_'+i,[objects[i]]);
    }
    const group = bpy.data.objects.new(id, null);
    C.scene.collection.objects.link(group);
    group.empty_display_size = 0.1;
    group.location = location;
    group.scale = [scale,scale,scale];
    group.rotation_euler = [tilt,0,spin];
    for (const ob of objects) {
        ob.parent = group;
        ob.location = [-(box[0]+box[3])/2, (box[2]+box[5])/2, -box[1]];
    }
}
const fiddlehead = curl(-0.55);
show('rift_curl', fiddlehead, [-1.34819,0.01295,-1.35196, 1.21002,3.14087,1.19916], [-3.02,2.25,0],0.95,0,0.25);
// The fifth flying piece repeats the shoulder at half scale.
show('rift_curl_4', [fiddlehead[1]], [-0.93741,-0.37827,-0.44694, -0.01938,0.37827,0.44694],
    [0.89,-2.71,0],1.17,0,1.08);
show('rift_curl_left', curl(-2.92), [-1.27596,0.00608,-0.98733, 0.79325,1.89304,0.77768], [2.84,2.43,0],1.47,0,-0.13);
show('rift_curl_high', curl(3.07,true), [1.37864,0.00018,-0.79629, 2.99008,2.41040,0.96871], [-0.056,2.50,0],1.22);
show('rift_eye', eye(), [-0.67201,-0.62528,-0.67201, 0.67201,0.67224,0.67201], [-0.87,-2.47,0.18],0.80,0.82);
show('rift_eye_float', [...eye(),...feelers(false)], [-0.67201,-1.85704,-0.67201, 0.67201,0.67224,0.68906],
    [-1.14,-0.49,0.38],0.95,0.18,-0.65);
show('rift_eye_long', [...eye(),...feelers(true)], [1.94476,-1.96932,5.34938, 2.61677,-0.29470,6.02139],
    [1.44,-0.72,0.12],1.59,0.12);
show('rift_tooth', tooth('ground'), [-1.03885,-0.08944,-1.03322, 1.03885,1.78587,1.04448],
    [-3.27,-0.89,0],0.86,0,0.82);
show('rift_tooth_deep', tooth('deep'), [-1.03885,-0.52299,-1.03322, 1.03885,1.78587,1.04448],
    [-2.22,-2.20,0],0.45,0,0.32);
show('rift_tooth_back', tooth('back'), [-1.05913,0.27687,4.32829, 1.05913,2.15218,6.44656],
    [3.30,-0.89,0],0.85);
show('rift_tooth_side', tooth('side'), [-1.62485,0.35143,4.36592, -0.65087,1.23959,5.33990],
    [2.14,-2.18,0],0.92);
show('rift_fang', tooth('loose'), [-0.66715,-1.22462,-0.78187, 0.67002,1.80783,0.58931],
    [0.053,-1.43,0.25],0.94,0,-0.97);

const ground = [[-18,-18,-0.015],[18,-18,-0.015],[18,18,-0.015],[-18,18,-0.015]];
mesh('Studio floor', ground, [[0,1,2],[0,2,3]], ground.map(() => rgb(0x312a42)));
studio([0,0,1.40],9.14,[0,-1,0.51]);
C.scene.view_settings.exposure = -1.61;
for (const screen of bpy.data.screens) {
    for (const area of screen.areas) {
        if (area.type === 'VIEW_3D') area.spaces.active.shading.color_type = 'VERTEX';
    }
}
C.scene.cycles.device = 'CPU';
C.scene.render.threads_mode = 'FIXED';
C.scene.render.threads = 4;
await ba.session.save({path: params.out + '/rifts.blend'});
const shot = await ba.render.frame({path: params.out + '/rifts.png'});
return {file: shot.path, counts, validation: await ba.scene.validate({})};
