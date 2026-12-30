// The exploding barrel. Work in millimetres around the foot of the main bone.
// The flying pieces each have their own pivot, with the bark facing game +Z.
import bpy from 'bpy';
import { start, mesh, publish, studio } from './studio.js';

start();
const { PI, sin, cos, abs, max, min } = Math;
const rgb = c => [c >> 16, c >> 8 & 255, c & 255];
const mix = (a, b, t) => a.map((x, i) => x + (b[i] - x) * t);
const polar = (a, r, h) => [r*sin(a), -r*cos(a), h];
const sector = PI/4;
const ink = rgb(0x261428), umber = rgb(0x522839), bark = rgb(0x723b2a);
const oak = rgb(0xb66834), wheat = rgb(0xe4ac57), flax = rgb(0xffdc92);
const hide = rgb(0x653341), saddle = rgb(0xa75938), rose = rgb(0xd18564);
const heart = rgb(0xa7694c), sand = rgb(0xe5b086);

function part(name) {
    const points = [], colors = [], faces = [];
    function dot(p, c) {
        colors.push(c);
        return points.push(p) - 1;
    }
    function bridge(a, b) {
        for (let i = 0; i < a.length; ++i) {
            const j = (i+1)%a.length;
            if (typeof b === 'number') faces.push([a[i], a[j], b]);
            else faces.push([a[i], a[j], b[j]], [a[i], b[j], b[i]]);
        }
    }
    return {name, points, colors, faces, dot, bridge};
}

// Both the intact cask and the debris use a softened octagonal cross section.
// The stave edges wander together. Varying the width of the bevel catches
// light on one lip of each joint and leaves the other in shadow.
function barrel(a, u, r, h) {
    const angle = a + u*sector/2;
    const lean = 0.014*sin(0.014*h + 2*angle) + 0.019*cos(0.006*h + 3*angle);
    return polar(angle + lean, r*(0.953 + 0.047*u*u), h);
}

// Height, radius, and the wash under the more local strokes of grain.
const profile = [
    [0, 221, bark], [8, 231, flax], [39, 244, flax], [157, 283, flax],
    [197, 292, umber], [246, 291, bark], [285, 294, oak], [373, 301, wheat],
    [456, 304, bark], [525, 305, umber], [565, 294, bark], [644, 262, oak],
    [708, 234, bark], [717, 230, umber], [722, 224, sand],
];

function radius(h) {
    for (let i = 1; i < profile.length; ++i) {
        const [z, r] = profile[i], [base, foot] = profile[i-1];
        if (z >= h) return foot + (r-foot)*(h-base)/(z-base);
    }
    return 224;
}

function stave(index, a, piece = 0) {
    const p = part('Stave ' + index);
    const crown = piece === 10, top = piece >= 3 && piece <= 6;
    const heel = piece >= 7 && piece <= 9;
    const seed = 2.27*index;
    const columns = [-0.993, -0.91, -0.65, -0.52, -0.29, 0.05, 0.32, 0.55, 0.67, 0.91, 0.993];
    const splits = [32, 39, -4, 12, -38, 8, 20, -49, -30, -26, -24];
    const rows = profile.filter(([h]) => crown ? h >= 644 : top ? h >= 456 : heel ? h <= 285 : true);
    if (crown) rows.unshift([626, 270, umber]);
    if (top) rows.unshift([385, 304, flax]);
    if (heel) rows.push([349, 300, flax]);

    let prior;
    for (const [h, r, wash] of rows) {
        const broken = h === 385 || h === 349;
        const lip = h === 722 || h === 0;
        const front = [], back = [];
        for (let i = 0; i < columns.length; ++i) {
            const x = columns[i];
            const u = x + (1 - x*x)*0.073*sin(seed + 0.018*h + 4*x);
            const wave = sin(i*5.2 + seed + h*0.009);
            const edge = abs(x) > 0.95;
            const splinter = splits[piece % 2 ? i : 10-i] + 7*wave;
            const z = h + (broken ? splinter : h > 600 ? 4*sin(seed) + 3*x : 0);
            let base = wash;
            if (piece && h < 170) base = h < 10 ? umber : oak;
            if (piece && h > 260 && h < 460) base = wheat;
            const light = 0.29*sin(seed + 4.4*i) + 0.19*wave + 0.07*cos(seed);
            let color = mix(base, light > 0 ? flax : umber, abs(light));
            if (edge) color = mix(ink, bark, 0.28);
            else if (i === 1) color = mix(color, flax, 0.36);
            else if (i === 9) color = mix(color, bark, 0.40);
            else if (i === 3 || i === 8) color = mix(color, bark, lip ? 0.7 : 0.29 + 0.14*wave);
            const d = edge ? -8 : 2*wave;
            front.push(p.dot(barrel(a, u, r + d, z), color));
            if (!top && !heel && !edge && i !== 5) continue;
            const inner = lip || broken ? mix(heart, sand, 0.48 + 0.41*wave) : mix(ink, bark, 0.43 + 0.2*wave);
            const depth = h > 600 ? 57 : 43;
            back.push(p.dot(barrel(a, u, r-depth + (edge ? 6 : 0), z), inner));
        }
        const row = front.concat(back.slice().reverse());
        if (prior) p.bridge(prior, row);
        // Bridge the end grain strip by strip, following every split tooth.
        if (!prior || h === rows[rows.length-1][0]) {
            const cap = (a,b,c) => p.faces.push(prior ? [a,b,c] : [a,c,b]);
            for (let i = 1; i < front.length; ++i) {
                // Only split staves need the full set of inner grooves.
                const j = Math.round(i*(back.length-1)/(front.length-1));
                const k = Math.round((i-1)*(back.length-1)/(front.length-1));
                cap(front[i-1], front[i], back[j]);
                if (j !== k) cap(front[i-1], back[j], back[k]);
            }
        }
        prior = row;
    }

    // Taper the grain to a point above and below each knot. The tips
    // follow the curve of the board instead of lying on a tangent plane.
    function stroke(x, h, width, height, lean, bright) {
        const at = (u, z, d) => barrel(a, u/110, radius(z)+d, z);
        const phase = seed + 5*x + h*0.009;
        const path = [-1, -0.36, 0.28, 1].map(t => [
            110*(x + t*lean + 0.064*sin(2.3*t+phase)),
            h + t*height*(0.84 + 0.16*cos(phase+t)),
        ]);
        const light = mix(wheat, flax, 0.52+0.47*sin(phase));
        ridge(p, path, at, width*(56+12*sin(phase)), bright ? oak : heart, bright ? light : bark);
    }
    if (!crown && !top) {
        stroke(-0.47, 92, 0.13, 69, 0.083, true);
        stroke(0.24+0.19*cos(seed), 91, 0.18, 64, -0.053, false);
    }
    if (!crown && !heel) {
        stroke(0.31+0.19*cos(seed), 638, 0.16, 72, -0.078, true);
        stroke(-0.41+0.22*sin(seed), 640, 0.19, 62, 0.065, false);
    }
    if (!crown && !top && !heel) {
        const x = 0.36*sin(seed+0.5);
        const knot = (u, z, d, c) => {
            const h = 363 + 14*cos(seed) + z*(77+9*sin(seed));
            const s = x + u*(0.28+0.08*cos(seed)) + 0.08*z*sin(seed) + 0.05*z*z;
            return p.dot(barrel(a, s, radius(h)+d, h), c);
        };
        const shape = [[-0.81,-0.23], [-0.17,-1], [0.66,-0.48], [1,0.11], [0.62,0.58],
                       [-0.11,1], [-0.66,0.54], [-0.93,0.21]];
        const edge = shape.map(([u,z]) => knot(u,z,-4,bark));
        const outer = shape.map(([u,z]) => knot(u*0.91, z*0.92, 4, z > 0 ? wheat : oak));
        const eye = shape.map(([u,z]) => knot(u*0.51, z*0.47+0.16, 5, u > 0 ? bark : heart));
        p.bridge(edge.slice().reverse(), knot(0,0,-10,umber));
        p.bridge(edge, outer);
        p.bridge(outer, eye);
        p.bridge(eye, knot(-0.11,0.23,6,umber));
        stroke(x < 0 ? 0.64 : -0.61, 361, 0.17, 97, -0.077, true);
        stroke(x < 0 ? 0.36 : -0.36, 353, 0.16, 84, 0.068, false);
    }
    return p;
}

// Cut a low, triangular ridge along a bent line. The two feet of the
// ridge sit just below the surface, with the light painted on its spine.
function ridge(p, path, at, width, shade, light) {
    let prev;
    for (let i = 0; i < path.length; ++i) {
        const [x, y] = path[i];
        const [a, b] = path[max(0, i-1)], [c, d] = path[min(i+1, path.length-1)];
        const end = i === 0 || i === path.length-1;
        const left = Math.hypot(x-a,y-b) || 1, right = Math.hypot(c-x,d-y) || 1;
        const nx = (b-y)/left + (y-d)/right, ny = (x-a)/left + (c-x)/right;
        const w = width * (end ? 0.37 : 1)/Math.hypot(nx,ny);
        const dx = nx*w, dy = ny*w;
        const row = [p.dot(at(x-dx, y-dy, -3), shade), p.dot(at(x+dx, y+dy, -3), shade),
                     p.dot(at(x, y, end ? 3 : 6), light)];
        if (prev) p.bridge(prev, row);
        else p.faces.push(row.slice().reverse());
        prev = row;
    }
    p.faces.push(prev);
}

// A rolled edge and a narrow russet binding over the dark leather.
// One continuous sweep on the whole barrel, capped arcs in the debris.
function strap(upper, fragment) {
    const p = part(upper ? 'Neck binding' : 'Foot binding');
    const h = upper ? 512 : 209, r = upper ? 305 : 292;
    const profile = [
        [-43, -10, ink], [43, -13, ink], [39, 4, bark], [30, 10, saddle],
        [21, 15, rose], [15, 15, bark], [10, 20, umber], [5, 22, hide],
        [-30, 22, hide], [-36, 21, saddle], [-41, 14, ink],
    ];
    const at = (a, u, z, d) => {
        const angle = a + u*sector/2;
        return barrel(a, u, r+d, h + z + 5.3*sin(angle*2+0.014*h) + 2*cos(angle*5));
    };
    const count = fragment ? 1 : 8;
    let first, prior;
    for (let i = 0; i < count; ++i) {
        const a = fragment ? 0 : (i+0.5)*sector;
        for (let j = 0; j <= 4; ++j) {
            if (i && !j) continue;
            const u = 2*j/4-1;
            const row = !fragment && i === 7 && j === 4 ? first :
                profile.map(([z,d,c]) => p.dot(at(a, u, z, d), mix(c, rose, 0.06 + 0.06*cos(4*i+j))));
            if (prior) p.bridge(prior, row);
            else first = row;
            prior = row;
        }
        const stamp = (x, z, d) => at(a, x/112, z-12, d+22);
        for (const side of [-1, 1]) {
            const curl = [[-34,-15], [-54,15], [-81,15], [-101,-2], [-94,-15], [-69,-15], [-61,0], [-78,1]];
            ridge(p, curl.map(([x,y]) => [x*side,y]), stamp, 7.9, hide, rose);
        }
        ridge(p, [[-31,14], [0,-14], [31,14], [-11,14]], stamp, 8.6, hide, sand);
    }
    if (fragment) {
        p.bridge(first.slice().reverse(), p.dot(at(0, -1, -6, 0), umber));
        p.bridge(prior, p.dot(at(0, 1, -6, 0), umber));
    }
    return p;
}

// An inset, single log round. The growth rings have an off-centre heart
// and a few deep checks across the grain.
function cap(lid) {
    const p = part(lid ? 'Recessed head' : 'Heel plug');
    const z = lid ? 688 : 5, radius = lid ? 177 : 199;
    const rings = lid ? [
        [0.93,-41, umber], [1,-35, bark], [1,-7, ink], [0.96,-1, bark],
        [0.9,0, heart], [0.82,1, sand], [0.77,0, heart], [0.65,0, rose],
        [0.57,2, sand], [0.51,1, heart], [0.33,0, rose], [0.25,1, sand], [0.18,0, bark],
    ] : [[0.28,0, heart], [0.35,0, bark], [0.68,0, heart], [0.77,0, bark],
         [0.94,0, rose], [1,5, umber], [1,24, ink]];
    let prev;
    for (const [f, dz, color] of rings) {
        const row = [];
        const steps = lid ? 3 : 2;
        for (let i = 0; i < 8*steps; ++i) {
            const a = i*sector/steps, offset = 1 - f;
            const wave = sin(3*a + 3*f) + 0.5*cos(7*a-2*f);
            const r = (i%steps ? 0.952 : 1)*radius*f + 8*offset*wave;
            const [x, y] = polar(a, r, z);
            const tint = mix(color, bark, 0.16+0.14*cos(5*a+f));
            row.push(p.dot([x-19*offset, y+11*offset, z+dz+wave], tint));
        }
        if (prev) p.bridge(prev, row);
        else p.bridge(row.slice().reverse(), p.dot([-15, 9, z+rings[0][1]], bark));
        prev = row;
    }
    p.bridge(prev, p.dot([-19, 11, z+(lid ? 0 : 24)], lid ? heart : ink));
    if (lid) {
        const mark = (x,y,d) => [x, y, z + 0.72*d];
        for (const path of [
            [[-61,144], [-48,106], [-54,95], [-35,56], [-28,30]],
            [[-50,106], [-83,97]], [[-36,55], [-15,64]], [[71,-132], [53,-93], [24,-59], [21,-32]],
            [[54,-94], [83,-81]], [[138,55], [111,50], [101,39]],
        ]) ridge(p, path, mark, 5.6, heart, umber);
    }
    return p;
}

// Local game extents in millimetres. Keep the intact pivot at the foot
// and the exposed faces of broken staves forward around their own pivot.
const bind = [-326.77, -0.35, -326.77, 326.77, 722.05, 326.77];
const full = [-132.23, -361.24, -73.61, 132.23, 361.16, 95.67];
const upper = [-132.23, -152.17, -73.61, 132.23, 152.17, 95.67];
const lower = [-124.65, -174.19, -51.12, 124.63, 174.19, 76.02];
const rim = [-264.04, -47.01, -264.04, 264.04, 49.59, 264.04];
const head = [-171.82, -20.68, -171.82, 171.82, 20.68, 171.82];
const counts = {}, roots = [];

function exportPart(i, parts, bounds) {
    const id = i ? 'powder_barrel_' + i : 'powder_barrel';
    const [x,y,z,X,Y,Z] = bounds;
    const origin = [x, -Z, y], span = [X-x, Z-z, Y-y];
    const points = parts.flatMap(p => p.points);
    const lo = origin.map((_,j) => min(...points.map(v => v[j])));
    const hi = origin.map((_,j) => max(...points.map(v => v[j])));
    const fit = v => v.map((t,j) => (origin[j] + span[j]*(t-lo[j])/(hi[j]-lo[j]))/1000);
    const objects = parts.map(p => mesh(id + ' • ' + p.name, p.points.map(fit), p.faces, p.colors));
    counts[id] = publish(id, objects);
    const root = bpy.data.objects.new(id, null);
    C.scene.collection.objects.link(root);
    root.empty_display_size = 0.05;
    for (const ob of objects) ob.parent = root;
    roots.push(root);
}

function sides(piece) {
    return Array.from({length: 8}, (_, i) => stave(i+1, (i+0.5)*sector, piece));
}

exportPart(0, [...sides(0), strap(true, false), strap(false, false), cap(true), cap(false)], bind);
for (let i = 1; i <= 9; ++i) {
    const parts = [stave(i, 0, i)];
    if (i < 7) parts.push(strap(true, true));
    if (i < 3 || i > 6) parts.push(strap(false, true));
    exportPart(i, parts, i < 3 ? full : i < 7 ? upper : lower);
}
exportPart(10, sides(10), rim);
exportPart(11, [cap(true)], head);

// Freeze the first instant of the break beside the whole barrel.
function pose(index, location, rotation, size) {
    const root = roots[index];
    root.location = location;
    root.rotation_euler = rotation;
    root.scale = [size, size, size];
}
pose(0, [-0.45, -0.04, 0], [0, 0, 0.29], 1.18);
pose(1, [0.105, 0.05, 0.39], [0.14, -0.18, -0.54], 0.69);
pose(2, [0.81, 0.08, 0.39], [0.19, 0.21, 0.56], 0.69);
pose(3, [0.096, 0.14, 0.78], [-0.08, -0.48, 0.18], 0.69);
pose(4, [0.794, 0.15, 0.78], [-0.23, 0.47, 0.34], 0.69);
pose(5, [0.325, -0.09, 0.257], [-0.48, -0.67, -0.66], 0.65);
pose(6, [0.568, -0.12, 0.273], [-0.31, 0.55, 0.42], 0.65);
pose(7, [0.09, -0.31, 0.15], [-0.36, -0.42, -0.51], 0.69);
pose(8, [0.81, -0.21, 0.14], [-0.31, 0.40, 0.66], 0.69);
pose(9, [0.45, -0.4, 0.15], [-0.29, 0.28, -0.12], 0.69);
pose(10, [0.44, 0.13, 0.74], [0.39, 0.28, 0.84], 0.72);
pose(11, [0.44, 0.02, 0.476], [0.91, -0.42, -0.44], 0.74);

const floor = [[-6,-6,-0.001],[6,-6,-0.001],[6,6,-0.001],[-6,6,-0.001]];
mesh('Studio floor', floor, [[0,1,2],[0,2,3]], floor.map(() => rgb(0x2e2737)));
studio([0, 0, 0.41], 2.02, [0, -1, 0.52]);
C.scene.view_settings.exposure = -1.64;
for (const screen of bpy.data.screens) {
    for (const area of screen.areas) {
        if (area.type === 'VIEW_3D') area.spaces.active.shading.color_type = 'VERTEX';
    }
}
C.scene.cycles.device = 'CPU';
C.scene.render.threads_mode = 'FIXED';
C.scene.render.threads = 4;
await ba.session.save({path: params.out + '/barrel.blend'});
const shot = await ba.render.frame({path: params.out + '/barrel.png'});
return {file: shot.path, counts, validation: await ba.scene.validate({})};
