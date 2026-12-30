// Alchemy pickups and the carved key. All the highlights are cut into the
// shapes or painted into their vertices, so the colors survive at a distance.
import { start, mesh, publish, studio } from './studio.js';

start();
const { PI, cos, sin } = Math;
const ring = (n, f) => Array.from({ length: n }, (_, i) => f(i * 2 * PI / n, i));
const rgb = c => typeof c === 'number' ? [c >> 16, c >> 8 & 255, c & 255] : c;
const scale = (v, k) => v.map(x => x * k);
const tint = (c, k) => scale(rgb(c), k);
const mix = (a, b, t) => a.map((x, i) => x + (b[i] - x) * t);
const add = (a, b, t = 1) => a.map((x, i) => x + t * b[i]);
const unit = p => p.map(x => x / Math.hypot(...p));
const cross = ([x, y, z], [a, b, c]) => [y * c - z * b, z * a - x * c, x * b - y * a];

class Form {
    constructor() {
        this.points = [];
        this.faces = [];
        this.colors = [];
    }
    point(p, color) {
        this.colors.push(rgb(color));
        return this.points.push(p) - 1;
    }
    strip(a, b, closed = true) {
        for (let i = 0; i < a.length - (closed ? 0 : 1); i++) {
            const j = (i + 1) % a.length;
            this.faces.push([a[i], a[j], b[j]], [a[i], b[j], b[i]]);
        }
    }
    cap(a, center) {
        for (let i = 0; i < a.length; i++)
            this.faces.push([a[i], a[(i + 1) % a.length], center]);
    }
    finish(name, smooth = true) {
        return mesh(name, this.points, this.faces, this.colors, smooth);
    }
}

// Each stone has its own reflected color as well as its body color.
const stones = {
    blue:   [0x180d5a, 0x1f38ac, 0x0065ff, 0x12deff, 0xb2faff, 0x6695ff],
    red:    [0x440d35, 0x9f0941, 0xf52331, 0xff681c, 0xffe4a2, 0xff819e],
    green:  [0x042e48, 0x007566, 0x04d96e, 0x85ff45, 0xe9ffb6, 0x23ffda],
    purple: [0x230c51, 0x5c1ca6, 0x9a38fd, 0xfa79fc, 0xf9e8ff, 0x8bb1ff],
    yellow: [0x641c26, 0xbb5712, 0xf89b04, 0xffdb0a, 0xfffdb6, 0xffeb74],
};

// Two corners for every ridge. The little planes between them catch the
// opposite hue to the one in the large, almost transparent-looking facets.
function crystal(g, foot, tip, radius, palette, phase, size = 6) {
    const axis = unit(add(tip, foot, -1));
    const side = unit(cross([0, 1, 0], axis)), up = cross(axis, side);
    const [ink, dark, body, fire, ice, reflection] = palette;
    const base = g.point(foot, ink);
    const profile = [];
    for (let i = 0; i < size; ++i) {
        const h = 0.72 + 0.075 * sin(2.5 * i + phase);
        for (const bevel of [-0.028, 0.028]) {
            const a = (i + bevel) * 2 * PI / size + phase;
            const dir = add(scale(side, cos(a)), up, 0.92 * sin(a));
            const at = (t, r) => add(mix(foot, tip, t), dir, radius * r);
            profile.push([at(0.21, 0.86), at(0.29, 0.98), at(h - 0.043, 1), at(h, 0.956)]);
        }
    }
    const colors = [
        [dark, fire, reflection, ice], [body, fire, dark, body],
        [ink, body, fire, reflection], [dark, ink, body, fire],
        [ink, dark, body, reflection], [dark, body, dark, fire],
    ];
    for (let i = 0; i < profile.length; ++i) {
        const j = (i + 1) % profile.length, face = Math.floor(i / 2);
        const a = profile[i], b = profile[j];
        const paletteA = i % 2 ? colors[face % colors.length] : [dark, reflection, fire, ice];
        const paletteB = i % 2 ? colors[(face + 1) % colors.length] : [body, fire, ice, ice];
        const left = a.map((p, k) => g.point(p, paletteA[k]));
        const right = b.map((p, k) => g.point(p, paletteB[k]));
        g.strip(right, left, false);
        const cap = i % 2 ? [fire, ice, body, reflection, ice, body][face] : ice;
        const peak = g.point(tip, i % 2 ? ice : 0xfffaff);
        g.faces.push([right[0], left[0], base], [g.point(a[3], cap), g.point(b[3], paletteA[1]), peak]);
        if (i % 2) {
            // A fractured reflection and a narrow lick of reflected light.
            const normal = unit(cross(add(b[1], a[1], -1), axis));
            const onFace = (s, t, lift = 0.012) => add(mix(mix(a[1], b[1], s), mix(a[2], b[2], s), t),
                normal, radius * lift);
            const streak = face % 2 ? reflection : ice;
            g.faces.push([g.point(onFace(0.06, 0.11), dark), g.point(onFace(0.55, 0.53), fire),
                g.point(onFace(0.10, 0.46), streak)]);
            if (size === 6 && face === 4) {
                const glint = ring(8, (angle, k) => {
                    const r = k % 2 ? 0.082 : 0.29;
                    return g.point(onFace(0.63 + r * cos(angle), 0.66 + r * sin(angle)), ice);
                });
                g.cap(glint, g.point(onFace(0.63, 0.66, 0.02), 0xffffff));
            } else {
                g.faces.push([g.point(onFace(0.81, 0.4), body), g.point(onFace(0.95, 0.98), 0xffffff),
                    g.point(onFace(0.72, 0.92), ice)]);
            }
        }
    }
}

function shard(name, palette) {
    const g = new Form();
    crystal(g, [0.115, 0.008, 0.025], [-0.13, -0.016, 0.115], 0.087, palette, 0.31);
    g.points = g.points.map(([x, y, z]) => [x, y, z * 0.67]);
    return g.finish('Prism • ' + name, false);
}

function geode() {
    const g = new Form();
    // A weathered stone shell split by a vein of ochre and lapis.
    let last;
    for (const [r, z, c] of [[0.68, -0.035, 0x201735], [0.94, 0.018, 0x322a47],
        [1, 0.078, 0x505575], [0.994, 0.089, 0xd99c49], [0.96, 0.097, 0x45266f],
        [0.83, 0.145, 0x613a92], [0.72, 0.15, 0x364980], [0.61, 0.13, 0x351c66]]) {
        const edge = ring(15, (a, i) => {
            const ripple = 1 + 0.105 * sin(3 * a) + 0.18 * cos(7 * a + z * 11);
            return g.point([0.38 * r * ripple * cos(a), 0.337 * r * ripple * sin(a),
                z + Math.max(z, 0) * 0.37 * sin(i * 4 + 0.42)], tint(c, 0.87 + 0.43 * sin(i * 2.54)));
        });
        if (last) g.strip(last, edge);
        else g.cap(edge.slice().reverse(), g.point([0, 0, z], c));
        last = edge;
    }
    g.cap(last, g.point([0, 0, 0.125], 0x211341));
    const violet = stones.purple, lilac = [0x251454, 0x4147a3, 0x6753dc, 0xb887fb, 0xece9ff, 0x70ecf4];
    crystal(g, [-0.052, 0, 0.02], [-0.108, 0.051, 0.57], 0.123, violet, 0.42);
    crystal(g, [0.08, 0.05, 0.065], [0.265, 0.11, 0.48], 0.11, lilac, 0.2);
    crystal(g, [0.065, -0.051, 0.06], [0.136, -0.137, 0.425], 0.082, violet, -0.31);
    for (let i = 0; i < 8; i++) {
        const a = i * 2 * PI / 8 + 0.21, x = 0.225 * cos(a), y = 0.205 * sin(a);
        crystal(g, [x * 0.6, y * 0.6, 0.06], [x * 1.76, y * 1.76, 0.354 + 0.09 * cos(i * 2.33)],
            0.078 + 0.018 * sin(i * 5), i % 3 ? violet : lilac, i * 1.71, 5);
        crystal(g, [x, y, 0.097], [x * 1.39 - y * 0.56, y * 1.39 + x * 0.56, 0.224 + 0.04 * sin(i * 5)],
            0.045, i % 2 ? lilac : violet, i * 2.31, 4);
    }
    crystal(g, [-0.14, -0.19, 0.07], [-0.13, -0.34, 0.224], 0.061, lilac, 0.52, 3);
    crystal(g, [0.19, -0.15, 0.07], [0.265, -0.232, 0.195], 0.042, violet, 2.25, 3);
    return g.finish('Amethyst • Lapis seam', false);
}

const ink = 0x522136, bronze = 0xb04f23, gold = 0xffb32b, butter = 0xffed9c;
const red = 0xd42d27, jade = 0x058d85, pool = 0x33eddd;

// Turn a painted profile around its local axis. Ring order runs from the
// base to the tip, and the frame can bend along a hanging strand.
function turn(g, profile, count, place) {
    let last;
    for (const [t, radius, c] of profile) {
        const edge = ring(count, (a, i) => {
            const k = 0.93 + 0.12 * sin(a * 2.0) + 0.13 * sin(a * 3.0 + 1);
            return g.point(place(t, radius * cos(a), radius * sin(a), i), tint(c, k));
        });
        if (last) g.strip(last, edge);
        else g.cap(edge.slice().reverse(), g.point(place(t, 0, 0, 0), c));
        last = edge;
    }
    const [t, , c] = profile[profile.length - 1];
    g.cap(last, g.point(place(t, 0, 0, 0), c));
}

function scroll() {
    const g = new Form();
    const curl = (x, z) => z * 0.23 + 0.007 * sin(18 * z) + 0.004 * cos(21 * x - z * 10);
    // Two bands of dyed fiber and the raw umber edge of the parchment.
    const half = [[0.113, 0xffdfa1], [0.145, 0xffd27b], [0.15, ink], [0.155, 0xc54d21],
        [0.16, 0xffbd4f], [0.17, 0xffd484], [0.181, 0x974727], [0.194, 0x6d3623]];
    const mirror = profile => profile.slice().reverse().map(([x, ...rest]) => [-x, ...rest]);
    const widths = [...mirror(half), [0, 0xffefab], ...half];
    let lower;
    for (const z of [-0.19, -0.15, -0.10, -0.078, -0.037, 0.009, 0.026, 0.08, 0.126, 0.15, 0.19]) {
        const upper = widths.map(([x, c]) => {
            const rough = Math.abs(x) > 0.19 ? 0.007 * cos(182 * z + 10 * x) : 0;
            const patina = 1 - 0.20 * (z * z / 0.0361) + 0.07 * sin(37 * x + 118 * z);
            return g.point([x + rough, curl(x, z), z], tint(c, patina));
        });
        if (lower) g.strip(lower, upper, false);
        lower = upper;
    }

    for (const end of [-1, 1]) {
        const silk = end > 0 ? red : jade;
        const rod = [[0.16, 0.058, 0xd69142], [0.163, 0.062, ink],
            [0.178, 0.064, silk], [0.185, 0.064, 0xffd65b], [0.192, 0.061, bronze],
            [0.20, 0.06, 0xffe6a1], [0.21, 0.056, 0x893c25], [0.214, 0.029, ink],
            [0.232, 0.033, bronze], [0.24, 0.046, gold], [0.247, 0.045, butter],
            [0.266, 0.012, bronze]];
        turn(g, [...mirror(rod), [0, 0.058, 0xffe7b0], ...rod], 9,
            (x, y, z) => [x, y + 0.062 * end, z + 0.205 * end + 0.004 * sin(x * 12)]);
    }
    for (const side of [-1, 1]) {
        const silk = side < 0 ? red : jade, light = side < 0 ? 0xff7532 : pool;
        const length = side < 0 ? 0.23 : 0.31;
        const tassel = (t, x, y, i) => [
            x + side * (0.222 + 0.024 * sin((length - t) * 11)),
            y + 0.05 - 0.11 * sin((length - t) * 7),
            0.203 - length + t + (t < 0.025 ? 0.012 * sin(i * 5) : 0),
        ];
        turn(g, [[0, 0.021, ink], [0.018, 0.024, silk], [0.074, 0.015, light],
            [0.095, 0.010, silk], [0.101, 0.015, bronze], [0.113, 0.015, gold],
            [0.117, 0.011, butter], [0.124, 0.012, ink], [0.136, 0.018, silk],
            [0.148, 0.012, light], [0.151, 0.005, ink], [length - 0.044, 0.006, silk],
            [length, 0.008, gold]], 6, tassel);
        // A fringe of spun threads, uneven at the tips.
        for (let i = 0; i < 6; i++) {
            const a = i * PI / 3;
            const thread = (t, r, delta, c) => g.point(tassel(t, r * cos(a + delta), r * sin(a + delta), i), c);
            const hem = [thread(0.004, 0.024, -0.18, ink), thread(-0.011, 0.026, 0.23, silk)];
            const neck = [thread(0.088, 0.014, -0.1, silk), thread(0.088, 0.014, 0.05, light)];
            g.strip(hem, neck, false);
        }
    }

    // A folded sun seal in raised copper, with a turquoise center.
    const mark = (x, z, lift, c) => g.point([x, curl(x, z) - lift, z], c);
    let rim;
    for (const [radius, ray, lift, c] of [[0.062, 0.051, 0.006, ink], [0.059, 0.039, 0.009, red],
        [0.051, 0.023, 0.011, gold], [0.046, 0, 0.012, butter], [0.042, 0, 0.013, ink],
        [0.036, 0, 0.017, 0x085459], [0.025, 0, 0.024, jade]]) {
        const band = ring(16, (a, i) => {
            const r = radius + (i % 2 ? 0 : i % 4 ? ray * 0.52 : ray);
            return mark(cos(a) * r, sin(a) * r, lift, tint(c, 0.95 + 0.22 * cos(2.3 * i)));
        });
        if (rim) g.strip(rim, band);
        rim = band;
    }
    g.cap(rim, mark(-0.008, 0.011, 0.028, pool));
    // A narrow four-pointed star and short calligraphic flourishes.
    const star = ring(8, (a, i) => mark(cos(a) * (i % 2 ? 0.008 : 0.019),
        sin(a) * (i % 2 ? 0.008 : 0.034), 0.029, gold));
    g.cap(star, mark(0, 0, 0.034, 0xfffdd4));
    const seal = ring(16, (a, i) => mark((i % 2 ? 0.06 : 0.099) * cos(-a),
        (i % 2 ? 0.06 : 0.099) * sin(-a), -0.008, ink));
    const center = ring(16, (a, i) => mark(0.044 * cos(-a), 0.044 * sin(-a), -0.01, i % 2 ? bronze : red));
    g.strip(seal, center);
    g.cap(center, mark(0, 0, -0.016, butter));
    for (const s of [-1, 1]) {
        for (const [x, z, w] of [[0.01, 0.129, 0.092], [0.077, 0.151, 0.047], [0.116, 0.089, 0.022],
            [-0.046, 0.151, 0.034], [-0.115, 0.104, 0.021], [0.097, 0.036, 0.027]]) {
            const top = [mark(x - w, s * z, 0.005, bronze), mark(x, s * z + 0.004, 0.006, ink),
                mark(x + w, s * z + 0.003, 0.005, bronze)];
            const bottom = [mark(x - w * 0.85, s * z - 0.002, 0.005, bronze),
                mark(x, s * z - 0.008, 0.006, ink), mark(x + w * 0.94, s * z, 0.005, bronze)];
            g.strip(bottom, top, false);
            const reverse = row => row.map(i =>
                mark(g.points[i][0], g.points[i][2], -0.006, g.colors[i]));
            g.strip(reverse(top), reverse(bottom), false);
        }
    }
    return g.finish('Scroll • Ring of the sun');
}

// A bevel on both sides of a polygon. The profiles give the rise of each
// step above the middle of the key, its outline scale and the exposed paint.
function carve(g, outline, profile) {
    const [cx, cz] = outline.reduce((p, v) => add(p, v, 1 / outline.length), [0, 0]);
    let last;
    for (const [t, s, c] of profile) {
        const points = outline.map(([x, z]) =>
            g.point([cx + s * (x - cx), -t, cz + s * (z - cz)], tint(c, 1 + 1.4 * (z - cz))));
        if (last) g.strip(last, points);
        else g.cap(points.slice().reverse(), g.point([cx, -t, cz], c));
        last = points;
    }
    const [t, , c] = profile[profile.length - 1];
    g.cap(last, g.point([cx, -t, cz], c));
}

function key() {
    const g = new Form();
    // Silk between the bronze ferrules leaves the wood grain visible.
    const wood = 0xba6030, honey = 0xfca747, umber = 0x693023;
    const shaft = [[-0.4, 0.046, ink], [-0.33, 0.087, bronze], [-0.28, 0.119, honey],
        [-0.218, 0.119, umber], [-0.204, 0.154, bronze], [-0.17, 0.158, butter],
        [-0.14, 0.135, gold], [-0.127, 0.099, ink], [-0.096, 0.1, red],
        [-0.068, 0.092, 0xf95b2b], [-0.046, 0.098, red], [-0.034, 0.118, bronze],
        [-0.012, 0.115, gold], [0.003, 0.097, butter], [0.02, 0.09, umber],
        [0.13, 0.076, wood], [0.282, 0.085, honey], [0.318, 0.087, ink],
        [0.333, 0.114, bronze], [0.372, 0.112, gold], [0.394, 0.094, umber],
        [0.648, 0.084, honey], [0.824, 0.104, wood], [0.858, 0.108, gold],
        [0.883, 0.089, butter], [0.9, 0.07, bronze], [0.95, 0.028, honey]];
    turn(g, shaft, 8, (x, y, z) => [x, y, z + 0.012 * sin(x * 9)]);
    // Carve the three wards with unequal depths and a fork in the silhouette.
    const wards = [[-0.063, 0.75, wood], [-0.054, 0.98, gold], [-0.036, 1, umber],
        [0.034, 1, umber], [0.052, 0.97, gold], [0.065, 0.77, honey], [0.065, 0.51, wood]];
    carve(g, [[0.401, -0.02], [0.376, -0.249], [0.405, -0.321], [0.506, -0.323],
        [0.53, -0.266], [0.506, -0.035]], wards);
    carve(g, [[0.532, -0.033], [0.551, -0.176], [0.628, -0.242],
        [0.654, -0.189], [0.642, -0.034]], wards);
    carve(g, [[0.675, -0.018], [0.68, -0.295], [0.738, -0.359],
        [0.85, -0.345], [0.873, -0.262], [0.819, -0.036]], wards);
    for (const [x, z] of [[0.45, -0.21], [0.766, -0.231]]) {
        const inlay = ring(4, a => [x + 0.042 * cos(a), z + 0.072 * sin(a)]);
        carve(g, inlay, [[-0.075, 0.57, gold], [-0.072, 0.8, ink], [-0.055, 1, bronze],
            [0.066, 1, ink], [0.074, 0.81, gold], [0.075, 0.53, umber]]);
    }
    for (const face of [-1, 1]) {
        for (const [x, y, z, w] of [[0.13, 0.082, 0.009, 0.079], [0.65, 0.09, -0.007, 0.12]]) {
            const groove = ring(4, a => [x + w * cos(a), z + 0.029 * sin(a)]);
            const rim = groove.map(([u, v]) =>
                g.point([u, -face * (y + 0.008 * Math.abs(u - x) / w), face * v], bronze));
            g.cap(rim, g.point([x, -face * (y + 0.005), face * z], ink));
        }
    }
    // Hollow lobed bow. The star-cuts run all the way around the wood.
    const edge = [[0.159, 0.069, bronze], [0.18, 0.091, butter],
        [0.20, 0.099, gold], [0.232, 0.11, ink], [0.269, 0.112, wood],
        [0.291, 0.089, honey], [0.305, 0.058, umber]];
    const profile = [...edge.map(([r, t, c]) => [r, -t, c]),
        [0.314, 0, bronze], ...edge.slice().reverse()];
    let last, first;
    for (const [r, t, c] of profile) {
        const band = ring(24, (a, i) => {
            const swell = 1 + (r - 0.19) * (0.73 * cos(4 * a) + 0.27 * cos(8 * a));
            return g.point([-0.595 + r * cos(a) * swell, -t, r * sin(a) * swell],
                tint(c, 0.97 + 0.12 * sin(i * 2.61) + 0.13 * sin(a)));
        });
        if (last) g.strip(last, band);
        else first = band;
        last = band;
    }
    g.strip(last, first);
    // A lapis setting at the neck, and three turquoise cuts in the bow.
    for (const a of [0, PI / 2, PI, 3 * PI / 2]) {
        const neck = a === 0, r = neck ? 0.32 : 0.259;
        const petals = ring(6, angle => {
            const x = r + (neck ? 0.132 : 0.077) * cos(angle);
            const z = (neck ? 0.14 : 0.088) * sin(angle);
            return [-0.595 + cos(a) * x - sin(a) * z, sin(a) * x + cos(a) * z];
        });
        carve(g, petals, [[-0.148, 0.41, pool], [-0.129, 0.66, jade],
            [-0.123, 0.82, gold], [-0.098, 1, bronze], [0.095, 1, ink],
            [0.123, 0.81, butter], [0.124, 0.69, bronze], [0.146, 0.59, jade],
            [neck ? 0.17 : 0.154, 0.28, pool]]);
    }
    // Place the handle toward positive game Z, with the bit below the shaft.
    g.points = g.points.map(([x, y, z]) => [-y * 0.1, x * 0.1, z * 0.1]);
    return g.finish('Key • Heartwood');
}

const counts = {};
function stage(id, object, location, scale, rotation) {
    counts[id] = publish(id, [object]);
    object.location = location;
    object.scale = [scale, scale, scale];
    object.rotation_euler = rotation;
}
stage('scroll', scroll(), [-1.69, 0, 0.59], 3.5, [0.09, -0.18, 0.28]);
stage('key', key(), [0.15, 0, 0.54], 11.3, [-1.07, 0.09, -PI / 2]);
stage('amethyst', geode(), [1.82, 0, -0.10], 2.35, [0.13, -0.12, -0.31]);
for (const [i, name] of Object.keys(stones).entries()) {
    stage('shard_' + name, shard(name, stones[name]), [(i - 2) * 1.08, 0, -1.38],
        3.95, [0.10, 0.35, 0.1]);
}
studio([0, 0, 0], 5.9, [0.045, -1, 0.31]);
C.scene.view_settings.exposure = -1.15;
await ba.session.save({path: params.out + '/charms.blend'});
const shot = await ba.render.frame({path: params.out + '/charms.png'});
return { counts, file: shot.path, problems: await ba.scene.validate({}) };
