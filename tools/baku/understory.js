// Ground-cover studies for the forest floor. Shapes are drawn in centimetres.
// A plant's origin sits on the ground, with the base extending a little into the moss.
import { start, mesh, publish, studio } from './studio.js';

start();
const turn = 2 * Math.PI;
const { cos, sin } = Math;
const mix = (a, b, t) => a.map((x, i) => x + t * (b[i] - x));
const offset = ([x, y, z], angle, out, rise, side = 0) =>
    [x + out * cos(angle) - side * sin(angle), y + out * sin(angle) + side * cos(angle), z + rise];
const root = [0, 0, 0];
const deep = [23, 56, 46], moss = [91, 146, 48], lime = [193, 215, 91];
const counts = {};

function plant(id, name, draw, place) {
    const points = [], colors = [], faces = [];
    function dot(position, color) {
        colors.push(color);
        return points.push(position.map(x => x * 0.01)) - 1;
    }
    const tri = (a, b, c) => faces.push([a, b, c]);
    function quad(a, b, c, d) {
        tri(a, b, c);
        tri(a, c, d);
    }
    // A strip follows the leaf from base to tip. Each row runs across its width.
    function band(row, next) {
        for (let j = 1; j < row.length; j++) quad(row[j - 1], next[j - 1], next[j], row[j]);
    }
    draw({dot, tri, quad, band});
    const ob = mesh(name, points, faces, colors);
    counts[id] = publish(id, [ob]);
    ob.location = place;
}

// Two nested fans. Blades bend at different heights, with a yellow-green edge on the sunlit side.
function blades({dot, band, tri}) {
    for (let i = 0; i < 13; i++) {
        const a = 2.4 * i, reach = 22 - 1.24 * i, height = 10 + 1.26 * i + 2.7 * sin(4 * i);
        const bend = 3.2 * cos(i * 3.4), width = 1.54 + 0.32 * sin(4.3 * i);
        const tip = mix([218, 228, 112], [123, 188, 65], 0.46 + 0.45 * cos(i * 2.6));
        function row(d, h, w, sway, light, twist) {
            return [-1, 1].map(s => dot(
                offset(root, a, reach * d, height * h + twist * s, bend * sway + width * w * s),
                mix(deep, tip, light + s * 0.1)));
        }
        const foot = row(0.24, -0.1, 0.82, 0, 0.1, 0);
        const knee = row(0.41, 0.51 + 0.055 * cos(i), 1, -0.19, 0.5, 0.27);
        const curl = row(0.64, 0.85 + 0.11 * cos(i * 2.1), 0.57, 0.24, 0.79, -0.31);
        band(foot, knee);
        band(knee, curl);
        tri(curl[0], dot(offset(root, a, reach, height, bend), tip), curl[1]);
    }
}

// Folded leaves. The raised middle ribs and rolled sides catch different amounts of light.
function hosta({dot, tri, band}) {
    const base = [14, 53, 44], shade = [28, 108, 64], light = [164, 204, 68];
    for (let i = 0; i < 9; i++) {
        const a = i * 2.4 + 0.7, width = 7.3 - i * 0.39;
        const reach = i < 5 ? 26.4 + 1.72 * cos(i * 2) : 17 - 3 * (i - 5);
        const height = 10 + i * 1.69 + 1.9 * sin(i * 4);
        const lean = 4.8 * sin(5.4 * i);
        function row(t, h, w, mid, sun) {
            return [-1, 0, 1].map(s => {
                const p = offset(root, a, reach * t, height * h + (s ? s * lean * w * 0.48 : mid), s * w * width + t * t * lean);
                return dot(p, s ? mix(shade, light, sun + 0.2 * s) : mix(moss, lime, sun + 0.34));
            });
        }
        const stalk = dot(offset(root, a, 1, -2), base);
        const low = row(0.34, 0.65, 0.66, 0.52, 0.03);
        const wide = row(0.59, 0.91, 1, 1.65, 0.24);
        const fold = row(0.815, 1.02, 0.68, 1.13, 0.42);
        const point = dot(offset(root, a, reach, height * (i < 5 ? 0.7 : 1.01), lean), mix(lime, light, 0.5));
        tri(stalk, low[0], low[1]);
        tri(stalk, low[1], low[2]);
        band(low, wide);
        band(wide, fold);
        tri(fold[0], point, fold[1]);
        tri(fold[1], point, fold[2]);
    }
}

// Each frond has paired, forward-pointing pinnae and a continuous pale midrib.
function fern({dot, band, tri, quad}) {
    const spruce = [27, 97, 61], palm = [87, 169, 71], bud = [203, 216, 87];
    for (let i = 0; i < 6; i++) {
        const a = (i + 0.17 * sin(i * 9)) * turn / 6, length = 48 + 3 * cos(i * 4);
        const h = 13 + 7 * sin(i * 4.2), sweep = 7.1 * sin(i * 1.7);
        const crest = 15 + 7 * cos(i * 3.7);
        const path = t => offset(root, a, length * t, -2 + h * t + crest * sin(t * 2.72), sweep * t * t);
        const rib = t => [-1, 1].map(s =>
            dot(offset(path(t), a, 0, 0, s * (0.96 - 0.66 * t)), mix(deep, bud, t * 0.79 + 0.21)));
        let last = rib(0);
        for (let j = 0; j < 6; j++) {
            const t = 0.17 + j * 0.13, next = rib(t);
            band(last, next);
            if (j) {
                const width = 12.1 - 0.98 * (j - 2.2) ** 2 + cos(j * 7 + i);
                for (const s of [-1, 1]) {
                    const reach = width * (1 + 0.1 * sin(j * 3.7 + s * 1.7));
                    const shoulder = offset(path(t - 0.067), a, 0, 1.3, s * reach * 0.56);
                    const end = offset(path(t + 0.105 + 0.022 * s), a, 0, 1.15 - 0.18 * reach + s, s * reach);
                    const p = dot(shoulder, mix(spruce, palm, 0.01 + 0.46 * t));
                    const tip = dot(end, mix(palm, lime, 0.14 + 0.56 * t + 0.1 * sin(i + j)));
                    if (s < 0) quad(next[0], last[0], p, tip);
                    else quad(next[1], tip, p, last[1]);
                }
            }
            last = next;
        }
        const blade = [-1, 1].map(s => dot(offset(path(0.9), a, 0, 0.9, s * 3.1), palm));
        band(last, blade);
        tri(blade[0], dot(path(1), bud), blade[1]);
    }
    // A fresh fiddlehead. Follow the spiral with a single twisting ribbon.
    const a = 0.18;
    let last;
    for (let j = 0; j <= 17; j++) {
        const t = j / 17, arc = (j - 4) * 0.535;
        const r = 8.8 - 0.52 * (j - 4);
        const p = j < 4 ? [1.6 * sin(j * 1.25), 0, j * 10 - 2] : [8.8 - cos(arc) * r, 1.4, 39 + r * sin(arc)];
        const roll = j < 4 ? 0 : arc;
        const next = [-1, 1].map(s => dot(offset(p, a, s * 1.29 * cos(roll), -s * 1.29 * sin(roll), s * 0.51),
            mix(deep, bud, 0.11 + t * 0.78 + s * 0.11)));
        if (last) band(last, next);
        last = next;
    }
    for (let i = 0; i < 4; i++) {
        const angle = 0.34 + i * 2.4;
        const node = [1.6 * sin(i * 1.25), 0, 10 * i - 2];
        const foot = dot(node, deep);
        const left = dot(offset(node, angle, 6.7, 4, -2.8), spruce);
        const right = dot(offset(node, angle, 6.7, 4, 2.5), palm);
        const rib = dot(offset(node, angle, 9, 6.1), mix(palm, bud, 0.45));
        const end = dot(offset(node, angle, 14 - i, 8 - i), bud);
        quad(foot, left, rib, right);
        tri(left, end, rib);
        tri(rib, end, right);
    }
}

// The five-petalled blooms tip towards different gaps in the canopy.
function flowers({dot, tri, quad}) {
    function flower(x, y, h, size, angle, coral) {
        const axis = [x, y, h], tilt = 0.35 + 0.21 * sin(h);
        const node = [x * 0.77, y * 0.85, h * 0.53];
        const petal = coral ? [247, 114, 49] : [252, 179, 53];
        const edge = coral ? [255, 201, 116] : [255, 238, 156];
        const rust = [179, 67, 31];
        const head = offset(axis, angle, 0.27 * size * sin(tilt), 0.295 * size * cos(tilt));
        let last;
        for (const p of [[x * 0.42, y * 0.45, -2.8], node, head]) {
            const row = [0, 1, 2].map(i => dot(offset(p, angle + turn * i / 3, 0.62, 0), mix(deep, lime, 0.28 + 0.43 * p[2] / h)));
            if (last) for (let i = 0; i < 3; i++) quad(last[i], last[(i + 1) % 3], row[(i + 1) % 3], row[i]);
            last = row;
        }
        for (const s of [-1, 1]) {
            const a = angle + s * 1.48;
            const foot = dot(node, deep);
            const shoulder = [-1, 0, 1].map(i => dot(offset(node, a, 4.8, i ? 4 : 5.7, i * 2.45), i ? moss : [130, 184, 60]));
            const tip = dot(offset(node, a, 10, 6 + 1.5 * s), lime);
            for (let i = 0; i < 2; i++) {
                tri(foot, shoulder[i], shoulder[i + 1]);
                tri(shoulder[i], tip, shoulder[i + 1]);
            }
        }
        function face(a, r, z, side = 0) {
            const x = cos(a) * r - sin(a) * side, y = sin(a) * r + cos(a) * side;
            return offset(axis, angle, size * (x * cos(tilt) + z * sin(tilt)), size * (z * cos(tilt) - x * sin(tilt)), size * y);
        }
        const pollen = dot(face(0, 0, 0.38), [255, 234, 91]);
        const rim = [];
        for (let j = 0; j < 5; j++) {
            rim.push(dot(face((j - 0.5) * turn / 5 + h, 0.305, 0.14), rust));
        }
        for (let j = 0; j < 5; j++) {
            const a = j * turn / 5 + h, curl = 0.38 + 0.21 * sin(j * 4.3 + h);
            const left = dot(face(a, 0.59, 0.19, -0.42), petal);
            const right = dot(face(a, 0.59, 0.23, 0.42), petal);
            const tipL = dot(face(a, 0.95, curl, -0.33), edge);
            const tipR = dot(face(a, 0.97, curl + 0.08, 0.3), edge);
            const fold = dot(face(a, 0.7, 0.1), petal);
            tri(rim[j], left, fold);
            tri(left, tipL, fold);
            tri(tipL, tipR, fold);
            tri(tipR, right, fold);
            tri(right, rim[(j + 1) % 5], fold);
            tri(rim[(j + 1) % 5], rim[j], fold);
        }
        for (let j = 0; j < rim.length; j++) tri(rim[j], rim[(j + 1) % rim.length], pollen);
    }
    flower(-18, -2, 21, 5.4, -2.05, true);
    flower(-6, 9, 25.8, 5.7, 0.07, false);
    flower(6, -8, 18, 4.3, -1.12, false);
    flower(17, 5, 24, 5.3, -0.82, true);
    for (let i = 0; i < 5; i++) {
        const a = 2.4 * i, foot = dot(offset(root, a, 2, -2.5), deep);
        const low = dot(offset(root, a, 8, 8, -3.5), [47, 121, 55]);
        const high = dot(offset(root, a, 8, 9, 3.5), moss);
        const mid = dot(offset(root, a, 9, 11), [133, 174, 50]);
        const tip = dot(offset(root, a, 15, 9 + sin(i) * 4), [152, 189, 77]);
        quad(foot, low, mid, high);
        tri(low, tip, mid);
        tri(mid, tip, high);
    }
}

// Overhanging, scalloped caps carry little golden scales on their sunward faces.
function caps({dot, tri, quad}) {
    const milk = [247, 208, 136], gill = [172, 98, 67], bark = [95, 61, 42];
    function mushroom(x, y, h, radius, lean, slope, tint) {
        const crown = [x + lean, y, h];
        let last;
        for (const [t, width, sway, color] of [
            [0, 0.4, 0, bark], [0.23, 0.39, -0.24, [225, 155, 90]],
            [0.61, 0.24, 0.29, milk], [1, 0.29, 1, gill],
        ]) {
            const center = [x + sway * lean, y + sin(t * 4.1), -2 + (h + 2 - 0.66 * radius) * t];
            const row = [];
            for (let i = 0; i < 6; i++) {
                row.push(dot(offset(center, turn * i / 6, width * radius, 0), mix(color, bark, i % 2 * 0.21)));
            }
            if (last) for (let i = 0; i < 6; i++) quad(last[i], last[(i + 1) % 6], row[(i + 1) % 6], row[i]);
            last = row;
        }
        const n = 10;
        function profile(i, r, z) {
            const a = turn * i / n + x;
            const wave = 0.075 * cos(3 * a) + 0.03 * cos(5 * a);
            return offset(crown, a, radius * r * (1 + wave * 0.62), radius * (z + (slope * cos(a) + wave) * r));
        }
        const bottom = dot(profile(0, 0, -0.72), bark);
        const top = dot(profile(0, 0, 0), mix(tint, [255, 196, 76], 0.69));
        const shade = mix(tint, [119, 31, 38], 0.43);
        const ribs = [], skirt = [], rim = [], red = [], dome = [];
        for (let i = 0; i < n; ++i) {
            ribs.push(dot(profile(i, 0.79, -0.92), i % 2 ? milk : gill));
            skirt.push(dot(profile(i, 1, -0.81), milk));
            rim.push(dot(profile(i, 1, -0.81), [255, 180, 76]));
            red.push(dot(profile(i, 0.94, -0.64), i % 2 ? shade : tint));
            dome.push(dot(profile(i, 0.58, -0.15), mix(tint, [255, 167, 63], i % 2 ? 0.24 : 0.58)));
        }
        for (let i = 0; i < n; i++) {
            const j = (i + 1) % n;
            tri(bottom, ribs[j], ribs[i]);
            quad(ribs[i], ribs[j], skirt[j], skirt[i]);
            quad(rim[i], rim[j], red[j], red[i]);
            quad(red[i], red[j], dome[j], dome[i]);
            tri(dome[i], dome[j], top);
            if (i === 3 || i === 9) continue;
            // Barycentric marks stay on their own facet, even on the tilted and wavy caps.
            const upper = i % 2 === 1;
            const a = upper ? profile(i, 0.58, -0.15) : profile(i, 0.94, -0.64);
            const b = upper ? profile(j, 0.58, -0.15) : profile(j, 0.94, -0.64);
            const c = upper ? crown : profile(j, 0.58, -0.15);
            const t = 0.42 + sin(7 * i + x) * 0.09;
            const middle = mix(mix(a, b, 0.53), c, t);
            const side = turn * (i + 0.5) / n + x;
            const marks = [];
            const points = i === 0 || i === 6 ? 5 : 4;
            const r = 0.238 + 0.066 * cos(2 * i + x);
            for (let k = 0; k < points; ++k) {
                const angle = turn * k / points + i;
                const at = mix(mix(a, b, 0.53 + cos(angle) * r * 1.44), c, t + sin(angle) * r);
                marks.push(dot(offset(at, side, radius * 0.008, radius * 0.01), milk));
            }
            const pearl = dot(offset(middle, side, radius * 0.045, radius * 0.03), [255, 246, 168]);
            for (let k = 0; k < points; ++k) tri(marks[k], marks[(k + 1) % points], pearl);
        }
    }
    mushroom(-17.5, -4, 22, 10.4, -2.4, 0.16, [193, 59, 48]);
    mushroom(0, 4, 39, 14.1, 2.8, -0.17, [227, 63, 38]);
    mushroom(17.4, -6, 17.5, 8.8, 2.3, -0.24, [235, 119, 34]);
}

plant('fern', 'Unfurling fern', fern, [-0.4, 0.37, 0]);
plant('toadstools', 'Spice caps', caps, [0.49, 0.33, 0]);
plant('sprouts', 'Lime hosta', hosta, [-0.66, -0.39, 0]);
plant('grass', 'Swept grass', blades, [-0.042, -0.32, 0]);
plant('wildflowers', 'Orchard flowers', flowers, [0.62, -0.36, 0]);

// Only the studio shot has a floor.
mesh('Moss study board', [[-4, -4, 0], [4, -4, 0], [4, 4, 0], [-4, 4, 0]],
    [[0, 1, 2], [0, 2, 3]], [[40, 62, 60], [37, 62, 58], [13, 37, 39], [16, 39, 38]]);
studio([0, 0, 0.19], 2.19, [0.043, -1, 0.83]);
C.scene.view_settings.exposure = -1.82;
await ba.session.save({path: params.out + '/understory.blend'});
const shot = await ba.render.frame({path: params.out + '/understory.png'});
return {file: shot.path, counts, problems: await ba.scene.validate({})};
