// Dream Bob. The fruit opens along three meridians. The stalk first snaps
// across the two lower joints, then lengthwise at the neck.
import bpy from 'bpy';
import { Vector } from 'mathutils';
import { start, mesh, publish, studio } from './studio.js';

start();
const { PI, sin, cos, min, max } = Math;
const tau = 2 * PI;
const rgb = c => Array.isArray(c) ? c : [c >> 16, (c >> 8) & 255, c & 255];
const mix = (a, b, t) => rgb(a).map((v, i) => v + (rgb(b)[i] - v) * t);
const add = (a, b, t = 1) => a.map((v, i) => v + t*b[i]);
const unit = a => a.map(v => v / Math.hypot(...a));
const cross = ([x, y, z], [u, v, w]) => [y*w-z*v, z*u-x*w, x*v-y*u];
const sat = t => min(1, max(0, t));
const row = (n, f) => Array.from({length: n}, (_, i) => f(i));

function sculpt(name, draw) {
    const points = [], colors = [], faces = [];
    function put(p, color) {
        colors.push(rgb(color));
        return points.push(p) - 1;
    }
    // Circumferential rows run counterclockwise from the foot to the tip.
    // A row of one vertex is a pole.
    function strip(lower, upper) {
        const n = max(lower.length, upper.length);
        for (let i = 0; i < n; ++i) {
            const j = (i+1)%n;
            const a = lower[i] ?? lower[0], b = lower[j] ?? lower[0];
            const c = upper[j] ?? upper[0], d = upper[i] ?? upper[0];
            if (a !== b) faces.push([a, b, c]);
            if (c !== d) faces.push([a, c, d]);
        }
    }
    draw(put, strip);
    return {name, points, faces, colors};
}

// Hand bends, given by the center, width, depth, pitch and wash of each ring.
// The small flares at rings 6 and 13 are the two knuckles that snap apart.
const cane = [
    [ 0.031,-0.020,-0.011, 0.158, 0.136, 0.00, 0x114441],
    [ 0.031,-0.020, 0.011, 0.146, 0.127, 0.00, 0x209454],
    [ 0.022,-0.024, 0.032, 0.106, 0.104, 0.01, 0x3dbd68],
    [ 0.014,-0.032, 0.069, 0.081, 0.091, 0.22, 0x41ab51],
    [ 0.001,-0.031, 0.109, 0.071, 0.077, 0.44, 0x6cc139],
    [-0.030,-0.023, 0.145, 0.055, 0.056, 0.72, 0x91d147],
    [-0.057,-0.018, 0.165, 0.042, 0.045, 0.96, 0xb3e738],
    [-0.080,-0.009, 0.177, 0.026, 0.032, 1.25, 0x61a74d],
    [-0.125,-0.002, 0.185, 0.019, 0.026, 1.30, 0xcad551],
    [-0.166,-0.001, 0.202, 0.023, 0.032, 0.96, 0xf3d851],
    [-0.191,-0.003, 0.229, 0.031, 0.043, 0.58, 0xfac744],
    [-0.202,-0.007, 0.264, 0.042, 0.052, 0.21, 0xf3bd3f],
    [-0.203,-0.013, 0.292, 0.052, 0.062, 0.06, 0xffde60],
    [-0.199,-0.019, 0.316, 0.062, 0.070,-0.10, 0xf2c13a],
    [-0.194,-0.023, 0.343, 0.069, 0.076,-0.31, 0xe3af38],
    [-0.181,-0.026, 0.370, 0.078, 0.082,-0.52, 0xf5ce56],
    [-0.155,-0.031, 0.395, 0.088, 0.092,-0.75, 0xffd040],
    [-0.125,-0.035, 0.416, 0.101, 0.111,-0.93, 0xeeab32],
    [-0.071,-0.038, 0.452, 0.121, 0.125,-0.76, 0xe8a930],
    [-0.016,-0.034, 0.498, 0.067, 0.113,-0.61, 0x92402a],
];

function stalk(name, first, last, startAngle) {
    const split = startAngle !== undefined;
    const n = split ? 16 : 32;
    return sculpt(name, (put, strip) => {
        let previous;
        for (let i = first; i <= last; ++i) {
            const [x, y, z, w, d, pitch, base] = cane[i];
            const center = [x, y, z];
            const axis = [-sin(pitch), 0, cos(pitch)];
            const u = [w*cos(pitch), 0, w*sin(pitch)];
            function point(a) {
                const vein = 5*a + i*0.19;
                const rib = 1 + 0.048*sin(vein) + 0.028*cos(3*a + i*0.24);
                const bend = i ? 0.004*sin(3*a+0.2*i) : 0;
                return add(add(add(center, u, rib*cos(a)), [0,d,0], rib*sin(a)), axis, bend);
            }
            const ring = row(split ? n+1 : n, j => {
                const a = (startAngle ?? 0) + j*tau/32;
                const vein = cos(4*a - 0.43*sin(i*0.4));
                const green = sat((8-i)*0.5);
                const shade = mix(base, 0x3f1c44, 0.22*sat(-vein));
                const ink = mix(0x4cfff4, 0x446bfb, green);
                const paint = mix(shade, ink, sat(vein*2.5-0.77));
                return {p:point(a), paint};
            });
            if (split) {
                const left = ring[n].p, right = ring[0].p;
                for (const [t, flesh] of [[0.075, 0xbdde68], [0.23, 0xe1f68b], [0.48, 0xc3e44e],
                    [0.71, 0xfff7ae], [0.93, 0xd4e974]]) {
                    ring.push({p:add(mix(left, right, t), [0, cos(startAngle), 0], 0.001), paint:flesh});
                }
            }
            const edge = ring.map(v => put(v.p, v.paint));
            if (previous) strip(previous, edge);
            previous = edge;
            if (i === first || i === last) {
                const sign = i === first ? 1 : -1;
                const hub = split ? add(center, [0, d*cos(startAngle), 0], 0.46) : center;
                let rim = edge;
                for (const [radius, color] of [[0.9, 0x7eb857], [0.77, 0xefff97], [0.4, 0xd9ef5e]]) {
                    const inner = ring.map(({p}) => put(add(mix(hub, p, radius), axis, 0.004*sign), color));
                    if (sign > 0) strip(inner, rim);
                    else strip(rim, inner);
                    rim = inner;
                }
                const end = [put(add(hub, axis, 0.007*sign), 0xfff7bc)];
                if (sign > 0) strip(end, rim);
                else strip(rim, end);
            }
        }
    });
}
const pieces = [
    [stalk('Heel',0,6)], [stalk('Elbow',6,13)], [stalk('Near lip',13,19,PI)], [stalk('Far lip',13,19,0)],
];
const whole = [stalk('Stalk',0,19)];

// Squashed tapers with a single blue vein. Carry the frame around the
// bend so the vein stays on the outside of the curl.
function tendril(name, path, normal, crown = false) {
    return sculpt(name, (put, strip) => {
        let up = normal, previous;
        for (let i = 0; i < path.length; ++i) {
            const [x,y,z,r] = path[i];
            const t = i / (path.length-1);
            const a = path[max(0,i-1)], b = path[min(path.length-1,i+1)];
            const axis = unit(add(b.slice(0,3), a, -1));
            const side = unit(cross(up, axis));
            up = unit(cross(axis, side));
            const green = mix(0x289857, 0x9ce338, t);
            const sun = mix(green, crown ? 0x8974b6 : 0xffec5f, sat(3.4*t-2.35));
            const ring = row(r ? 12 : 1, j => {
                const a = j*tau/12;
                const h = sin(a), u = cos(a);
                const p = add(add([x,y,z], side, r*u), up, r*h*(crown ? 0.69 : 0.6));
                const base = mix(0x1d1d46, sun, sat(0.60 + 0.54*h));
                const blue = mix(0x4445ea, 0x53f4ff, 0.11 + 0.51*t);
                return put(p, j === 3 || j === 4 ? blue : base);
            });
            if (previous) strip(previous, ring);
            previous = ring;
        }
    });
}

whole.push(tendril('Skipper', [
    [0.034,0,0.032,0], [0.092,0.006,0.029,0.056], [0.139,0.002,0.015,0.043],
    [0.198,-0.019,0.004,0.029], [0.245,-0.042,0.001,0.023],
    [0.295,-0.055,0.003,0.028], [0.331,-0.051,0.006,0.023],
    [0.357,-0.037,0.015,0.016], [0.37,-0.015,0.032,0.011],
    [0.366,0.004,0.048,0.008], [0.347,0.018,0.053,0.005], [0.336,0.02,0.047,0],
], [0,0,1]));
whole.push(tendril('Hook', [
    [0,-0.043,0.038,0], [-0.054,-0.091,0.021,0.054], [-0.091,-0.140,0.012,0.046],
    [-0.121,-0.191,0.004,0.028], [-0.169,-0.231,0.008,0.034],
    [-0.234,-0.244,0.009,0.033], [-0.293,-0.255,0.004,0.024],
    [-0.327,-0.277,0.002,0.019], [-0.334,-0.308,0.004,0.015],
    [-0.317,-0.339,0.009,0.011], [-0.287,-0.357,0.018,0.011],
    [-0.262,-0.351,0.036,0.009], [-0.250,-0.331,0.044,0.006], [-0.26,-0.316,0.043,0],
], [0,0,1]));
whole.push(tendril('Fiddlehead', [
    [0.005,0.024,0.035,0], [0.018,0.086,0.024,0.06], [0.009,0.145,0.014,0.044],
    [-0.017,0.186,0.015,0.03], [-0.048,0.217,0.033,0.023],
    [-0.068,0.246,0.062,0.021], [-0.073,0.271,0.071,0.016],
    [-0.071,0.293,0.067,0.013], [-0.060,0.303,0.050,0.010],
    [-0.043,0.3,0.027,0.007], [-0.031,0.281,0.015,0.004], [-0.034,0.267,0.021,0],
], [0,0,1]));

// Height, sideways lean, depth and two radii. The heavy right cheek
// overhangs the neck while the left tucks in at the lip.
const profile = [
    [0.401,-0.059,-0.030, 0, 0],
    [0.419,-0.052,-0.032, 0.110,0.092],
    [0.441,-0.030,-0.034, 0.162,0.139],
    [0.486,-0.016,-0.037, 0.212,0.181],
    [0.533,-0.019,-0.041, 0.236,0.198],
    [0.571,-0.015,-0.044, 0.241,0.213],
    [0.626,-0.022,-0.044, 0.261,0.226],
    [0.671,-0.029,-0.041, 0.264,0.221],
    [0.742,-0.036,-0.036, 0.237,0.202],
    [0.789,-0.038,-0.035, 0.209,0.175],
    [0.843,-0.046,-0.038, 0.148,0.134],
    [0.874,-0.045,-0.048, 0.086,0.086],
    [0.887,-0.040,-0.052, 0.046,0.047],
    [0.894,-0.041,-0.052, 0,0],
];
function rind(a, z) {
    const k = profile.findIndex(v => z <= v[0]);
    const [h,x,y,w,d] = k === 0 ? profile[0] :
        mix(profile[k-1], profile[k], (z-profile[k-1][0]) / (profile[k][0]-profile[k-1][0]));
    const r = 1 + 0.016*sin(3*a+z*13) - 0.011*cos(6*a-9*z);
    return [x + w*r*sin(a), y - d*r*cos(a), h + 0.045*w*cos(3*a+z*11)];
}

// Follow the painted contours with the rings themselves. The turquoise
// lines fork around a red teardrop and reunite under the rolled tip.
function cheek(a) {
    const u = sin(a);
    const eye = Math.sqrt(sat(1-((u+0.085)/0.389)**2));
    const belt = 0.604+0.023*u-0.129*max(0,u)**3+0.026*max(0,-u)**3;
    const low = belt - 0.013 - 0.053*eye;
    const high = belt + 0.013 + 0.036*eye;
    const pool = mix(0xd4a73c, 0xa72714, sat(eye*4));
    const fleck = sin(5*a+0.4) * 0.072 + cos(11*a-0.88)*0.033;
    const rows = [
        [0.401,0x833733], [0.419,0xdd9430], [0.433,0xfbd650],
        [0.443,0x45ebeb], [0.452,0x0f9ba7],
        [0.452 + 0.37*(low-0.474),0xffba3c], [0.452 + 0.72*(low-0.474),0xffce44],
        [low-0.022,0xffea75], [low-0.015,0x12b6bd], [low-0.006,0x6affeb],
        [low,0xf5df56], [low+0.01,mix(0xb9812c,pool,0.69)],
        [belt,mix(pool,0xff6419,0.72)], [high-0.01,pool],
        [high,0xf6c248], [high+0.009,0x14bfc0], [high+0.019,0x8dffe4],
        [high+0.028,0xffeb74], [high+0.036,0xa94018],
    ];
    const side = Math.pow(Math.abs(u), 6);
    const edge = high+0.036;
    for (let j = 1; j <= 10; ++j) {
        const t = j/11;
        const bow = 0.17 * sat(1-1.67*Math.abs(cos(a))) * sin(t*PI);
        const z = edge + (0.887-edge)*(t+bow);
        const base = mix(0xe84215, 0xff9d23, sat(0.16+t+fleck));
        const ray = sat(cos(8*a+1.23*t+0.55*sin(t*PI)+0.26*sin(5*a))*0.76+0.23);
        const arc = j%3 === 2 ? 1 : 0.015;
        const sun = ray*(1-side)*sat((t-0.14)*4)*sat(3.9-4*t) + arc*side;
        rows.push([z, mix(base, 0xffe659, sun*0.88)]);
    }
    rows.push([0.879,0xffd851], [0.887,0xffbf3d], [0.894,0xff7830]);
    return rows.map(([z,paint],i) => {
        const teal = sat(1.4 - 13*Math.abs(u + 0.52 - 0.11*sin(z*25)));
        const vein = sat(1.6 - 17*Math.abs(u + 0.82 - 0.07*sin(z*26)));
        const color = i < 17 ? mix(paint,0x49fff3,max(teal,vein)) : paint;
        return {p:rind(a,z), color:mix(color, 0x742130, sat(fleck + 0.04 + 0.05*sin(17*z+9*a)))};
    });
}

// Short, asymmetric drops for the pips and little glossy flecks on the peel.
function drop(put,strip,p,axis,normal,length,width,depth,colors) {
    const side = unit(cross(axis,normal));
    let previous;
    for (const [t,r,tone] of [[-1,0,0],[-0.35,0.75,1],[0.39,1,2],[0.84,0.63,3],[1,0,2]]) {
        const ring = row(r ? 8 : 1, j => {
            const a = j*tau/8;
            const q = add(add(p,axis,length*t),side,width*r*sin(a));
            const paint = mix(colors[0],colors[tone],sat(0.74 + 0.41*cos(a)));
            return put(add(q,normal,depth*r*cos(a)),paint);
        });
        if (previous) strip(previous,ring);
        previous = ring;
    }
}

function bulb(name, first, last, whole = false) {
    const skin = row(last-first+(whole ? 0 : 1), i => cheek((i+first)*tau/64));
    return sculpt(name, (put, strip) => {
        let previous;
        for (let i = 0; i < skin[0].length; ++i) {
            const tip = i === 0 || i === skin[0].length-1;
            const ring = tip ? [put(skin[0][i].p, skin[0][i].color)] : skin.map(c => put(c[i].p, c[i].color));
            if (!whole && !tip) {
                const a = skin[0][i].p, b = skin[skin.length-1][i].p;
                const z = (a[2]+b[2])/2;
                const core = mix(rind(-PI/2,z), rind(PI/2,z), 0.39);
                // Fan into the poles at a steeper angle than the ridges
                // on the outside, to keep the inner triangles broad.
                const tipLift = i === 1 ? 0.003 : i === skin[0].length-2 ? -0.001 : 0;
                const cut = p => [
                    [0.938, 0xffaa25], [0.864, 0xe8f56b], [0.79, 0xffffc8],
                    [0.72, 0xe5f970], [0.46, 0xb3ec5b], [0.26, 0xfff9af], [0.17, 0xeea53a],
                ].map(([r,c]) => {
                    const juice = sat(0.6*sin(1.07*i+13*r)+0.29*cos(2.7*i-3*r));
                    const radius = tipLift ? r - 1.25*r*r*(1-r) : r;
                    const point = add(mix(core,p,radius),[0,0,tipLift],sat((1-r)*7));
                    return put(point,mix(c,0xfffef1,0.68*juice));
                });
                ring.push(...cut(b), put(add(core,[0,0,tipLift]),0xfff586), ...cut(a).reverse());
                if ([7,15,20,23].includes(i)) {
                    for (const [edge,sign] of [[a,-1],[b,1]]) {
                        const radial = add(edge,core,-1);
                        const out = unit(cross(radial,[0,0,-sign]));
                        const center = mix(core,edge,0.37+0.05*cos(i+sign));
                        const axis = unit(add(unit(radial),[0,0,1],(i-16)*0.05));
                        const size = 0.022 + 0.004*sin(2*i+sign);
                        drop(put,strip,center,axis,out,size,size*0.56,size*0.46,
                             [0xab5314,0xf58f13,0xffce32,0xfff5b3]);
                    }
                }
            }
            if (previous) strip(previous, ring);
            previous = ring;
        }
    });
}

pieces.push([bulb('Small cheek',-16,-7)], [bulb('Front cheek',-7,16)], [bulb('Back cheek',16,48)]);
whole.push(bulb('Sunstreak',-16,48,true));

// The raised tips of the two gold and turquoise scrolls ride up the peel.
function scroll(back) {
    const path = [
        [-0.666,0.442,0], [-0.53,0.467,0.012], [-0.317,0.493,0.019], [-0.07,0.522,0.023], [0.15,0.552,0.024],
        [0.315,0.584,0.030], [0.428,0.619,0.034], [0.47,0.654,0.033],
        [0.437,0.683,0.028], [0.35,0.702,0.025], [0.243,0.710,0.020],
        [0.165,0.702,0.009], [0.138,0.686,0.004], [0.17,0.677,0],
    ].map(([u,z,r]) => {
        const a = back ? PI-u : u;
        return {p:rind(a,z), r, up:unit([sin(a), -cos(a), (z-0.65)*4])};
    });
    return sculpt(back ? 'Far scroll' : 'Near scroll', (put,strip) => {
        let previous;
        const inks = [0xb66721, 0xffef78, 0x31b4b7, 0x96fff5, 0x1bd8de, 0xf1dc54,
                      0x8b4c20, 0x853c23, 0xc14722, 0xff812e, 0xbb5723, 0x8c3623];
        for (let i = 0; i < path.length; ++i) {
            const {p,r,up} = path[i];
            const tangent = add(path[min(i+1,path.length-1)].p, path[max(i-1,0)].p, -1);
            const side = unit(cross(up,tangent));
            const ring = row(r ? 12 : 1, j => {
                const a = j*tau/12;
                return put(add(add(p,side,r*cos(a)),up,0.38*r*sin(a)-0.003), inks[j]);
            });
            if (previous) strip(previous,ring);
            previous = ring;
        }
    });
}
pieces[5].push(scroll(false));
pieces[6].push(scroll(true), tendril('Crown', [
    [0.015,0.14,0.586,0], [0.007,0.17,0.606,0.018], [-0.029,0.185,0.643,0.026],
    [-0.075,0.184,0.687,0.033], [-0.120,0.159,0.739,0.038],
    [-0.161,0.113,0.792,0.042], [-0.186,0.061,0.838,0.044],
    [-0.188,0.005,0.873,0.041], [-0.164,-0.032,0.897,0.032],
    [-0.125,-0.072,0.911,0.024], [-0.094,-0.096,0.926,0.014], [-0.075,-0.092,0.935,0.008], [-0.07,-0.072,0.941,0],
], [0,1,0.28], true));
whole.push(...pieces[5].slice(1), ...pieces[6].slice(1));

function flecks(first,last) {
    const paint = [0xe96418,0xffac1e,0xffdc4f,0xfff0a6];
    const spots = [
        [-1.15,0.722,0.018], [-1.04,0.744,0.009], [-0.81,0.802,0.024],
        [-0.51,0.721,0.011], [-0.34,0.734,0.019], [-0.19,0.754,0.008],
        [0.13,0.789,0.032], [0.30,0.804,0.012], [0.42,0.775,0.008],
        [0.97,0.657,0.012], [1.13,0.683,0.023], [1.32,0.675,0.008],
        [2.03,0.762,0.023], [2.23,0.748,0.009], [2.73,0.791,0.018],
        [2.89,0.806,0.008], [3.31,0.748,0.014], [3.47,0.731,0.008],
        [3.65,0.820,0.023], [4.12,0.697,0.021], [4.25,0.672,0.008],
    ];
    return sculpt('Sun flecks', (put,strip) => {
        for (const [a,z,length] of spots) {
            if (a < first || a > last) continue;
            const p = rind(a,z);
            const axis = unit(add(rind(a+0.022,z+0.006),rind(a-0.022,z-0.006),-1));
            const normal = unit(cross(add(rind(a+0.015,z),p,-1),axis));
            drop(put,strip,p,axis,normal,length,length*0.49,0.0045,paint);
        }
    });
}
for (const [i,from,to] of [[4,-PI/2,-7*PI/32],[5,-7*PI/32,PI/2],[6,PI/2,3*PI/2]]) {
    const highlights = flecks(from,to);
    pieces[i].push(highlights);
    whole.push(highlights);
}

// Exports share the same local frame. Weld the rind in the intact model
// to carry its soft normals across the cuts and omit the hidden pulp.
const lo = [-0.34988,-0.36698,-0.01137], hi = [0.37868,0.31272,0.91938];
const raw = whole.flatMap(m => m.points);
const lower = lo.map((_,i) => min(...raw.map(p => p[i])));
const upper = hi.map((_,i) => max(...raw.map(p => p[i])));
const fit = p => p.map((v,i) => lo[i]+(v-lower[i])*(hi[i]-lo[i])/(upper[i]-lower[i]));
const counts = {};

function show(id, parts, location, rotation, size = 1) {
    const objects = parts.map(({name,points,faces,colors}) => mesh(id + ' • ' + name, points.map(fit), faces, colors));
    counts[id] = publish(id, objects);
    const group = bpy.data.objects.new(id, null);
    C.scene.collection.objects.link(group);
    group.empty_display_size = 0.05;
    group.rotation_euler = rotation;
    const cloud = parts.flatMap(part => part.points);
    const center = lo.map((_,i) => {
        const coords = cloud.map(p => p[i]);
        return (min(...coords) + max(...coords))/2;
    });
    const pivot = group.rotation_euler.to_matrix().matmul(Vector(fit(center)));
    group.location = Vector(location).sub(pivot.mul(size));
    group.scale = [size,size,size];
    for (const ob of objects) ob.parent = group;
}

show('dream_bob', whole, [-0.435,0,0.454], [0,0,0.07]);
const stages = [
    [[0.486,0,0.083], [0,0,-0.2]],
    [[0.265,0,0.202], [-0.23,-0.07,-0.68]],
    [[0.17,0,0.398], [0.02,-0.1,0.3]],
    [[0.559,0,0.357], [-0.42,0.27,-0.53]],
    [[0.073,0,0.701], [-0.18,0.11,0.12]],
    [[0.762,0,0.691], [0,-0.23,0.14]],
    [[0.414,0,0.814], [-0.27,0.22,-0.18]],
];
pieces.forEach((parts,i) => show('dream_bob_' + i, parts, ...stages[i], i<4 ? 0.85 : 0.68));

const floor = [[-6,-6,-0.012],[6,-6,-0.012],[6,6,-0.012],[-6,6,-0.012]];
mesh('Studio floor',floor,[[0,1,2],[0,2,3]],floor.map(() => rgb(0x272333)));
studio([0.042,0,0.488], 1.926, [0,-1,0.22]);
C.scene.view_settings.exposure = -1.48;
C.scene.cycles.device = 'CPU';
C.scene.render.threads_mode = 'FIXED';
C.scene.render.threads = 4;
for (const screen of bpy.data.screens)
    for (const area of screen.areas)
        if (area.type === 'VIEW_3D') area.spaces.active.shading.color_type = 'VERTEX';
await ba.session.save({path: params.out + '/bobs.blend'});
const shot = await ba.render.frame({path: params.out + '/bobs.png'});
return {file:shot.path, counts, validation:await ba.scene.validate({})};
