// A hanging forest hive. Both parts use the original model's bind space.
// Sketch the profile in millimetres, with angle zero facing game +Z.
import bpy from 'bpy';
import { start, mesh, publish, studio } from './studio.js';

start();
const { PI, sin, cos, max, min } = Math;
const rgb = c => Array.isArray(c) ? c : [c >> 16, (c >> 8) & 255, c & 255];
const mix = (a, b, t) => rgb(a).map((v, i) => v + (rgb(b)[i] - v) * t);
const sat = t => min(1, max(0, t));

// Sweep the folds from the underside up. A patch on the middle roll
// turns back into the wax to make a deep, round-ended flight tunnel.
function shell(name, n, profile, sample, door) {
    const points = [], paint = [], faces = [];
    function vertex(x, y, z, color) {
        paint.push(rgb(color));
        return points.push([x / 1000, y / 1000, z / 1000]) - 1;
    }
    function stitch(low, high) {
        const count = max(low.length, high.length);
        for (let i = 0; i < count; ++i) {
            const j = (i + 1) % count;
            if (low.length === 1) faces.push([low[0], high[j], high[i]]);
            else if (high.length === 1) faces.push([low[i], low[j], high[0]]);
            else if (min(low[i], low[j], high[i], high[j]) >= 0)
                faces.push([low[i], low[j], high[j]], [low[i], high[j], high[i]]);
        }
    }
    const rings = [];
    for (const row of profile) {
        const ring = [];
        for (let i = 0; i < (row[1] ? n : 1); ++i) {
            const x = i - n / 2;
            const cut = door && Math.abs(x) < 3 && row[0] > door[0] && row[0] < door[1];
            ring.push(cut ? -1 : vertex(...sample(row, 2*PI*x/n)));
        }
        if (rings.length) stitch(rings[rings.length - 1], ring);
        rings.push(ring);
    }
    if (door) {
        const [lo, hi] = door.map(h => profile.findIndex(row => row[0] === h));
        const rim = [], angles = [];
        function border(i, j, quarter) {
            rim.push(rings[j][n/2+i]);
            angles.push((quarter - 1.5)*PI/2);
        }
        for (let x = -3; x < 3; ++x) border(x, lo, (x+3)/6);
        for (let j = lo; j < hi; ++j) border(3, j, 1+(j-lo)/(hi-lo));
        for (let x = 3; x > -3; --x) border(x, hi, 2+(3-x)/6);
        for (let j = hi; j > lo; --j) border(-3, j, 3+(hi-j)/(hi-lo));
        let previous = rim;
        // The lower inside edge catches light bounced up from the honey.
        for (const [rx, rz, reach, shade, sun] of [
            [62, 50, 211, 0x9c4125, 0xee9a28],
            [56, 46, 230, 0xb85726, 0xffc448],
            [49, 42, 241, 0xef9227, 0xffea8a],
            [42, 36, 242, 0xffc848, 0xffd360],
            [37, 31, 234, 0xffb631, 0x944129],
            [35, 29, 219, 0xc76a1d, 0x45162c],
            [34, 27, 199, 0x672236, 0x270f23],
            [29, 24, 170, 0x310f22, 0x180c1d],
        ]) {
            const row = angles.map(a => {
                const bend = 1 + 0.052*sin(3*a+0.4) + 0.028*sin(6*a-0.6);
                const x = rx * (cos(a)*bend - 0.1*sin(a));
                const z = rz * sin(a)*bend;
                const y = -reach + 0.002*x*x + 2.8*cos(3*a) + 1.6*sin(a);
                return vertex(52+x, y, -276+z+0.34*x, mix(shade, sun, 0.5+0.5*sin(a-0.32)));
            });
            stitch(previous, row);
            previous = row;
        }
        stitch(previous, [vertex(52, -157, -276, 0x170b1c)]);
    }
    return mesh(name, points, faces, paint);
}

// Height, radius, drift to the right, incline of the roll and paint.
// The small end curls off the axis, tightening with each successive fold.
const nest = [
    [-496, 0, 169, 0, 0x7e3d27],
    [-502, 32, 169, 0.18, 0xc56c2e],
    [-499, 64, 170, 0.25, 0xf4a539],
    [-487, 91, 175, 0.27, 0xffc54d],
    [-474, 103, 175, 0.31, 0xffde78],
    [-456, 108, 173, 0.35, 0xed993a],
    [-443, 106, 166, 0.38, 0xe79036],
    [-431, 100, 159, 0.40, 0xffb641],
    [-422, 94, 151, 0.40, 0xc56929],
    [-415, 88, 144, 0.41, 0x83372b],

    [-410, 103, 132, 0.42, 0xb3582b],
    [-407, 122, 121, 0.42, 0xe7832b],
    [-400, 137, 112, 0.42, 0xffcd55],
    [-390, 146, 107, 0.43, 0xffdf72],
    [-372, 150, 102, 0.43, 0xf6a936],
    [-358, 148, 97, 0.43, 0xe99338],
    [-347, 141, 93, 0.42, 0xffc64b],
    [-339, 136, 89, 0.42, 0xc06029],
    [-334, 130, 84, 0.41, 0x813327],

    [-333, 149, 73, 0.41, 0xac4d25],
    [-327, 166, 66, 0.40, 0xd57624],
    [-316, 184, 60, 0.39, 0xffb63a],
    [-308, 196, 56, 0.38, 0xffda69],
    [-300, 202, 52, 0.37, 0xffed8a],
    [-288, 206, 50, 0.36, 0xffc347],
    [-272, 207, 47, 0.36, 0xf6ac37],
    [-256, 205, 45, 0.35, 0xe9982e],
    [-245, 202, 43, 0.35, 0xffc94b],
    [-234, 197, 41, 0.35, 0xe3922d],
    [-225, 191, 39, 0.35, 0xa84b28],
    [-219, 186, 37, 0.35, 0x803129],

    [-215, 208, 32, 0.35, 0x9e432b],
    [-207, 226, 29, 0.36, 0xb45527],
    [-190, 244, 25, 0.37, 0xe28a2e],
    [-179, 252, 21, 0.37, 0xffc840],
    [-170, 257, 19, 0.37, 0xffe477],
    [-161, 260, 16, 0.37, 0xffcb4c],
    [-143, 263, 13, 0.36, 0xf4a038],
    [-122, 265, 11, 0.35, 0xfdb93b],
    [-110, 263, 9, 0.35, 0xffdb62],
    [-101, 259, 8, 0.35, 0xf6a535],
    [-89, 251, 7, 0.34, 0xca6b2c],
    [-80, 243, 5, 0.33, 0x8c392b],

    [-74, 255, 4, 0.33, 0xaa4e27],
    [-64, 273, 3, 0.33, 0xb86229],
    [-45, 293, 2, 0.33, 0xd87b2a],
    [-30, 304, 0, 0.33, 0xf6a23a],
    [-19, 309.031, 0, 0.32, 0xffdf6d],
    [-10, 308, 0, 0.32, 0xffed97],
    [6, 303, 0, 0.31, 0xffc64e],
    [33, 293, -2, 0.30, 0xfab03d],
    [55, 281, -3, 0.28, 0xffc757],
    [67, 275, -4, 0.27, 0xffe594],
    [73, 268, -4, 0.26, 0xe69039],
    [84, 267, -4, 0.25, 0xffba44],
    [105, 252, -2, 0.22, 0xffda70],
    [125, 232, 1, 0.19, 0xffe786],
    [143, 200, 6, 0.17, 0xffc554],
    [158, 171, 10, 0.15, 0xee9a3a],
    [168, 148, 14, 0.14, 0xffc349],
    [176, 140, 17, 0.13, 0xffe17e],
    [187, 130, 19, 0.11, 0xf7a63a],
    [202, 115, 22, 0.09, 0xffcf59],
    [219, 95, 26, 0.07, 0xea8b2d],
    [245, 78, 30, 0.04, 0xa6482b],
    [266, 66, 31, 0.01, 0x7a3328],
    [294, 61, 31, 0, 0xa94728],
    [321, 42, 31, 0, 0xcb6f2c],
    [336, 25, 31, 0, 0xc97531],
    [344, 0, 31, 0, 0xa0482d],
];

function wax([h, radius, drift, slope, color], a) {
    const r = radius * (1 + 0.023*sin(3*a+h/172) + 0.013*cos(5*a-h/99) + 0.009*sin(8*a+h/72));
    const ripple = 0.025*cos(3*a+h/85) + 0.018*sin(5*a+h/77) + 0.011*cos(8*a-h/47) + 0.009*sin(11*a+h/78);
    const shoulder = sat((radius-185)/100);
    const x = drift + 8.345*shoulder + r*sin(a);
    const z = h + 0.997*sat((-h-465)/34) + r*(slope*sin(a) + ripple);
    // Carry the rim up into the next fold so no sharp crease pinches the entrance.
    const arch = sat(1 - Math.abs(h+219)/17) * sat(1.9 - 3*Math.abs(a));
    const y = 3.438*shoulder - 0.964204*r*cos(a) - 22*arch;
    const wash = 0.19*sin(4*a-h/128) + 0.15*cos(9*a+h/48) + 0.11*sin(14*a+h/17);
    const coat = mix(color, 0xad4542, sat(-wash));
    return [x, y, z, mix(coat, 0xfff9c3, sat(wash))];
}

// The stem forms a flexible collar around the pivot at (31, 294, 0).
const stem = [
    [247, 0, 0x803529], [245, 69, 0xa14d23], [251, 84, 0xd0782b],
    [260, 91, 0xffb940], [270, 89, 0xffe175], [286, 75, 0xf6b044],
    [307, 62, 0xe59334], [329, 53, 0xffcb53], [342, 48, 0xca6229],
    [350, 43, 0x94362b], [371, 43, 0xbe6025], [401, 49, 0xd57d29],
    [418, 56, 0xf0a138], [435, 71, 0xec9d36], [448, 93, 0xc4642e],
    [458, 104, 0xf99f42], [472, 101, 0xffd266], [489, 90, 0xffda77],
    [501, 74, 0xffe990], [497, 57, 0xc66226], [480, 49, 0x8b372a],
    [468, 24, 0x672533], [467, 0, 0x511f28],
];

const top = [shell('Hive • Stalk and bell', 24, stem, ([h, radius, color], a) => {
    const flare = sat((h-390)/67);
    const r = radius * (1 + 0.053*sin(5*a+h/62) + 0.025*cos(7*a-h/24));
    const x = 32 + 3.83*flare + 4*cos(h/46) + r*sin(a);
    const y = 16*flare - r*cos(a)*(0.94-0.29*flare);
    const z = h - 5.262*flare + r*(0.047*cos(3*a) - 0.032*sin(5*a+h/120) + (0.052+0.13*flare)*cos(2*a));
    return [x, y, z, mix(color, 0x6e2926, 0.14+0.14*cos(5*a+h/48))];
})];
const bottom = [shell('Hive • Five wax folds', 40, nest, wax, [-333, -219])];

// Little exposed wax cells follow the curvature and slant of the shoulder.
function comb(h, angle, width) {
    return shell('Hive • Wax cell', 6, [
        [-12, 0, 0x9a4823], [-4, 0.93, 0xc56826], [4, 1, 0xed9732],
        [8, 0.88, 0xffdf83], [9, 0.68, 0xffe995], [5, 0.55, 0xf6a135],
        [4, 0, 0xc3611e],
    ], ([depth, r, color], t) => {
        const a = angle + width*r*cos(t)/287;
        const height = h + width*r*sin(t);
        const i = nest.findIndex(row => row[0] >= height);
        const lo = nest[i-1], hi = nest[i];
        const q = (height-lo[0])/(hi[0]-lo[0]);
        const [x, y, z] = mix(wax(lo, a).slice(0, 3), wax(hi, a).slice(0, 3), q);
        return [x+depth*sin(a), y-depth*cos(a), z, mix(color, 0xab4422, 0.1*(1-sin(t)))];
    });
}
bottom.push(comb(28, 0.36, 25), comb(33, 0.54, 27), comb(81, 0.45, 23),
            comb(32, -2.58, 22), comb(24, -2.42, 25));

// A drop broadens into a pool where it clings to the underside of a roll.
// Pale, narrow strokes on the bulb and a dark neck give it a wet gloss.
function honey([x, y, z], angle, height, width) {
    return shell('Hive • Amber drop', 12, [
        [0, 0, 0xffb10a], [0.06, 0.7, 0xffef6b], [0.17, 1, 0xffcf04],
        [0.28, 0.95, 0xff8a0b], [0.4, 0.69, 0xe54b0d], [0.56, 0.49, 0xd74a12],
        [0.74, 0.61, 0xf87e04], [0.9, 1.15, 0xffad09], [1, 1.56, 0xffdc35],
        [1.12, 1.2, 0xffac07], [1.19, 0, 0xdc5417],
    ], ([t, radius, tone], a) => {
        const u = width*(radius*sin(a)+0.27*sin(5*t));
        const v = width*(radius*cos(a)*(1-0.42*t) + 0.28 - 0.54*t*t);
        const gleam = max(0, cos(a))**27;
        const color = mix(tone, 0xffffc0, gleam*(t > 0.2 && t < 0.42 ? 0.96 : 0.29));
        return [x+u*cos(angle)+v*sin(angle), y+u*sin(angle)-v*cos(angle), z+height*(t-1), color];
    });
}
const lip = nest.find(row => row[0] === -30);
bottom.push(honey(wax(lip, -0.50), -0.50, 97, 19),
            honey(wax(lip, -0.66), -0.66, 44, 10),
            honey(wax(lip, 2.68), 2.68, 79, 15),
            honey([69, -246, -310], 0.09, 58, 13));

// Keep the two moving groups independently editable in the studio.
const counts = {};
function hang(id, parts, pivot, parent) {
    counts[id] = publish(id, parts);
    const root = bpy.data.objects.new(id, null);
    C.scene.collection.objects.link(root);
    root.empty_display_size = 0.06;
    if (parent) {
        root.parent = parent;
        root.location = pivot.map((v, i) => v - parent.location[i]);
    } else root.location = pivot;
    for (const part of parts) {
        part.parent = root;
        part.location = pivot.map(v => -v);
    }
    return root;
}
const hanger = hang('hive_1', top, [0.033266, 0, 0.51144]);
hang('hive_2', bottom, [0.031045, 0, 0.29376], hanger);

const ground = [[-14, -14, -0.60], [14, -14, -0.60], [14, 14, -0.60], [-14, 14, -0.60]];
mesh('Studio floor', ground, [[0, 1, 2], [0, 2, 3]], ground.map(() => rgb(0x393145)));
studio([0, 0, -0.04], 1.91, [0.26, -1, 0.20]);
// Bounce a little warm light into the shadow of the hanging folds.
const lamp = bpy.data.lights.new('Bounce', 'AREA');
lamp.energy = 9;
lamp.color = [1, 0.77, 0.61];
lamp.size = 1.6;
const bounce = bpy.data.objects.new(lamp.name, lamp);
C.scene.collection.objects.link(bounce);
bounce.location = [0, -1, -0.36];
bounce.rotation_euler = [1.92, 0, 0];
C.scene.view_settings.exposure = -1.42;
for (const screen of bpy.data.screens) {
    for (const area of screen.areas) {
        if (area.type === 'VIEW_3D') area.spaces.active.shading.color_type = 'VERTEX';
    }
}
C.scene.cycles.device = 'CPU';
C.scene.render.threads_mode = 'FIXED';
C.scene.render.threads = 4;
await ba.session.save({path: params.out + '/hive.blend'});
const shot = await ba.render.frame({path: params.out + '/hive.png'});
return {file: shot.path, counts, validation: await ba.scene.validate({})};
