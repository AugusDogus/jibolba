// Mountain plantings. Profiles and target bounds are in centimetres, with the soil at Z = 0.
import { start, mesh, publish, studio } from './studio.js';

start();
const { sin, cos, PI } = Math;
const turn = PI * 2;
const root = [0, 0, 0];
const ink = [13, 43, 49], pine = [25, 96, 76], green = [88, 150, 55], lime = [188, 213, 88];
const gold = [243, 154, 35], butter = [255, 227, 120], straw = [251, 215, 127];
const mix = (a, b, t) => a.map((x, i) => x + (b[i] - x) * t);
const shift = ([x, y, z], a, reach, up, side = 0) =>
    [x + reach * cos(a) - side * sin(a), y + reach * sin(a) + side * cos(a), z + up];
const counts = {};

function plant(id, name, size, place, draw) {
    const points = [], colors = [], faces = [];
    function dot(p, color) {
        colors.push(color);
        return points.push(p) - 1;
    }
    // A single vertex at either end closes a tapered leaf or stalk.
    function bridge(prev, row, sides, wrap) {
        for (let i = 0; i < sides; ++i) {
            const j = wrap ? (i + 1) % sides : i + 1;
            if (prev.length === 1) faces.push([prev[0], row[i], row[j]]);
            else if (row.length === 1) faces.push([prev[i], row[0], prev[j]]);
            else faces.push([prev[i], row[i], row[j]], [prev[i], row[j], prev[j]]);
        }
    }
    // Each section controls the middle rib, tint and twist of a broad folded blade.
    function leaf(foot, angle, sections) {
        let prev;
        for (const [r, h, width, fold, edge, vein = edge, drift = 0, twist = 0] of sections) {
            const mid = shift(foot, angle, r, h, drift);
            const spine = dot(shift(mid, angle, 0, fold), vein);
            const row = width ? [
                dot(shift(mid, angle, 0, -twist, -width), mix(edge, ink, 0.13)), spine,
                dot(shift(mid, angle, 0, twist, width), edge),
            ] : [spine];
            if (prev) bridge(prev, row, 2, false);
            prev = row;
        }
    }
    function stem(sides, rings, angle = 0) {
        let prev;
        for (const [p, r, color, groove = mix(color, ink, 0.1), depth = 0] of rings) {
            const row = [];
            if (r === 0) row.push(dot(p, color));
            for (let i = 0; r && i < sides; i++) {
                const radius = i % 2 ? r * (1 - depth) : r;
                row.push(dot(shift(p, angle - turn * i / sides, radius, 0), i % 2 ? groove : color));
            }
            if (prev) bridge(prev, row, sides, true);
            prev = row;
        }
    }
    draw({dot, faces, leaf, stem});
    // Scatter models keep their ground pivot. The flower bed has a fixed, off-center prop box.
    const low = root.map((_, i) => Math.min(...points.map(p => p[i])));
    const span = low.map((v, i) => Math.max(...points.map(p => p[i])) - v);
    const [width, depth, height, origin] = size;
    const scale = depth ? [width / span[0], depth / span[1], height / span[2]]
                        : [width / span[0], width / span[0], height / span[2]];
    const positions = points.map(p => p.map((v, i) =>
        (origin ? origin[i] + (v - low[i]) * scale[i] : v * scale[i]) / 100));
    const ob = mesh(name, positions, faces, colors);
    counts[id] = publish(id, [ob]);
    ob.location = place;
}

// Little drifts of amber cups and frosted edelweiss, each tilted toward a different patch of sun.
function flowers({leaf, stem}) {
    function rosette(x, y, a, size, h, white, count) {
        const base = [x, y, -2.6];
        const jade = mix([52, 138, 74], [49, 133, 120], white ? 0.9 : 0.1);
        const light = white ? [173, 215, 165] : lime;
        for (let i = 0; i < 8; i++) {
            const angle = a + 2.4 * i, length = size * (1.08 - 0.064 * i + 0.11 * cos(i * 4.3));
            const width = size * (0.225 - 0.009 * i), curl = 7.4 + i * 1.55 + 1.8 * sin(i * 1.7);
            const bend = cos(i * 3.7) * 3;
            leaf(base, angle, [
                [0, 0, 0, 0, ink],
                [length * 0.32, curl * 0.76, width * 0.76, 0.85, mix(ink, jade, 0.61), jade],
                [length * 0.66, curl, width, 1.34, jade, mix(light, lime, 0.27), bend, bend * 0.58],
                [length, curl * 0.71, 0, 0, light, light, bend * 1.8],
            ]);
        }
        const head = shift(base, a, size * 0.22, h);
        stem(4, [[base, 1.48, ink], [shift(base, a, 1.4, h * 0.62), 1.05, jade], [head, 1.73, light]]);
        const edge = white ? [209, 224, 247] : mix([240, 68, 18], [255, 198, 39], 0.51 + 0.49 * cos(a * 2.13));
        const sun = white ? [255, 255, 231] : mix([255, 149, 29], butter, 0.52 + 0.38 * cos(a * 2.13));
        const throat = white ? [69, 114, 157] : [171, 42, 28];
        for (let i = 0; i < count; ++i) {
            const k = a + turn * i / count;
            const reach = size * (white ? 0.52 - 0.09 * (i % 2) : 0.49) * (1 + 0.112 * sin(i * 3.9));
            const width = reach * (white ? 0.221 : 2.61 / count);
            const lift = 2.96 + 2.26 * sin(k - a) + 1.21 * sin(3 * k);
            leaf(head, k, [
                [0, 0, 0, 0, throat],
                [reach * 0.4, lift * 0.51, width * 0.68, -0.62, mix(throat, edge, 0.43), gold],
                [reach * (white ? 0.59 : 0.734), lift + 0.63, width, -0.64, edge, sun, 0.62, 1.04 * cos(4 * k)],
                [reach, lift + (white ? 1.21 : 0), 0, 0, sun],
            ]);
        }
        stem(7, [
            [head, 2.45, throat], [shift(head, a, 0, 2.8), 3.12, gold, [221, 117, 25]],
            [shift(head, a, 0.38, 4.17), 0, butter],
        ]);
    }
    rosette(-27, 52, 1.03, 29, 19, true, 9);
    rosette(17, 47, -0.74, 26, 23, false, 7);
    rosette(-5, 20, 3.41, 29, 17, false, 6);
    rosette(-39, 7, 1.98, 25, 20, false, 8);
    rosette(28, 0, 0.24, 33, 24, true, 10);
    rosette(-11, -18, -1.32, 30, 27, true, 8);
    rosette(18, -46, 1.92, 25, 20, false, 6);
    rosette(-31, -53, -2.02, 26, 17, false, 7);
}

// Hatchet-shaped blades rise from dark sheaths and fall into narrow, curling points.
function meadow({leaf, stem}) {
    for (let i = 0; i < 17; i++) {
        const a = 2.4 * i, reach = 33.4 - i * 1.21 + 3.2 * sin(i * 2.03);
        const h = 17 + 1.54 * i + 4.5 * cos(i * 3.8), bend = 5.3 * sin(i * 4);
        const w = 3.51 + 0.63 * cos(i * 2.1);
        const jade = mix(pine, green, 0.46 + 0.36 * sin(i * 4.1));
        const sun = mix([78, 170, 55], lime, 0.48 + 0.48 * cos(i * 4.2));
        leaf(root, a, [
            [3.5, -3, 0, 0, ink],
            [reach * 0.21, h * 0.41, w * 0.62, 0.69, mix(ink, jade, 0.56), jade],
            [reach * 0.33, h * 0.76, w, 1.22, jade, mix(jade, sun, 0.69), -bend * 0.18, bend * 0.21],
            [reach * 0.51, h * 0.96, w * 0.93, 1.12, mix(jade, sun, 0.36), sun, 0.52, bend * 0.31],
            [reach * 0.74, h, w * 0.51, 0.54, sun, lime, bend * 0.49, bend * 0.19],
            [reach, h * (0.67 + 0.019 * i), 0, 0, mix(lime, butter, 0.46), lime, bend],
        ]);
    }
    // The grains lean to alternate sides of each stalk.
    function ear(a, reach, h) {
        const sweep = t => shift(root, a, reach * t ** 2, h * t, 2.8 * sin(t * PI));
        stem(3, [[sweep(-0.05), 0.95, ink], [sweep(0.46), 0.74, green], [sweep(0.83), 0.46, lime]]);
        for (let i = 0; i < 5; i++) {
            const side = i === 4 ? 0 : (i % 2 ? 1 : -1);
            const t = 0.73 + 0.046 * i;
            stem(4, [
                [sweep(t), 0, [151, 80, 29]],
                [shift(sweep(t + 0.041), a, 0, 0, 0.81 * side), 1.59 - 0.062 * i, straw, gold],
                [shift(sweep(t + 0.086), a, 0, 0, 1.99 * side), 0, [255, 246, 179]],
            ], a);
        }
    }
    ear(-2.8, 18.6, 53);
    ear(1.21, 9, 67);
    ear(0.27, 21, 60);
    ear(-1.44, 16, 43);
}

function tussock({leaf, stem}) {
    const chestnut = [86, 44, 38], rust = [204, 78, 36], sage = [74, 142, 113];
    for (let i = 0; i < 12; i++) {
        const a = 2.4 * i + 0.38, r = 20 - i + 2.4 * sin(4 * i);
        const h = 8.7 + i + 2 * cos(2.6 * i), drift = 2.4 * cos(4.7 * i);
        const w = 2.57 - 0.07 * i;
        const tone = [rust, [192, 128, 47], sage, [179, 41, 24]][i % 4];
        const tip = mix(tone, straw, i % 4 === 2 ? 0.36 : 0.88);
        leaf(root, a, [
            [1, -1.9, 0, 0, chestnut],
            [r * 0.2, h * 0.58, w * 0.78, 0.6, mix(chestnut, tone, 0.56), tone],
            [r * 0.39, h * 0.88, w, 0.7, tone, mix(tone, tip, 0.64), -0.2, drift * 0.32],
            [r * 0.7, h, w * 0.71, 0.51, mix(tone, tip, 0.54), tip, drift * 0.6, -drift * 0.32],
            [r, h * (0.63 + 0.032 * i), 0, 0, tip, tip, drift],
        ]);
    }
    for (const [a, r, h] of [[3, 13, 24], [1.3, 7, 28], [-0.6, 12, 23]]) {
        const p = t => shift(root, a, r * t ** 2, h * t);
        stem(3, [[p(-0.06), 0.67, chestnut], [p(0.72), 0.42, gold]]);
        stem(4, [[p(0.7), 0.37, rust], [p(0.84), 1.59, gold, rust], [p(1), 0, butter]], a);
    }
}

function succulent({dot, faces, leaf, stem}) {
    const coral = [244, 52, 65], blush = [255, 145, 103], wine = [147, 31, 73];
    function barrel(x, y, a, r, height, ribs, fresh) {
        const base = [x, y, 0];
        const at = t => shift(base, a, r * 0.33 * t, t * height);
        const jade = mix([40, 149, 120], [112, 177, 92], fresh);
        const sun = mix([133, 206, 149], [206, 221, 110], fresh);
        stem(ribs * 2, [
            [at(-0.13), r * 0.58, ink, ink, 0.17],
            [at(0.34), r, jade, pine, 0.23],
            [at(0.69), r * 0.93, sun, mix(jade, pine, 0.62), 0.22],
            [at(0.9), r * 0.61, sun, jade, 0.18],
            [at(1), 0, lime],
        ], a);
        // Gold spines emerge from the high parts of the flutes.
        for (let i = 0; i < ribs; i++) {
            const angle = a + turn * i / ribs;
            for (const [t, scale] of [[0.34, 1], [0.69, 0.93]]) {
                const p = shift(at(t), angle, r * scale, 0);
                const tip = dot(shift(p, angle, 1.83, 1.49), butter);
                const heel = dot(shift(p, angle, -0.93, -1.09), [159, 105, 44]);
                const left = dot(shift(p, angle, -0.57, 0, -0.79), straw);
                const right = dot(shift(p, angle, -0.57, 0, 0.79), gold);
                faces.push([heel, tip, left], [heel, right, tip]);
            }
        }
        return at(0.947);
    }
    function bloom(base, size, phase) {
        for (let i = 0; i < 6; i++) {
            const a = phase + turn * i / 6;
            const h = size * (0.89 + 0.15 * sin(a * 3));
            leaf(base, a, [
                [0, 0, 0, 0, wine],
                [size * 0.27, h * 0.42, size * 0.26, -0.35, wine, coral],
                [size * 0.62, h * 0.91, size * 0.39, -0.67, coral, [255, 88, 32], 0, 0.52],
                [size, h, 0, 0, blush],
            ]);
        }
        stem(5, [[base, 1.2, wine], [shift(base, phase, 0, size * 0.8), 1.81, gold],
            [shift(base, phase, 0, size * 1.06), 0, butter]]);
    }
    const main = barrel(-2.1, 4.4, 2.2, 11.9, 23, 8, 0.14);
    const pup = barrel(12.1, -4.4, -0.12, 8.9, 16.3, 6, 0.86);
    const bud = barrel(-13.7, -6.8, -2.72, 7.5, 12.2, 6, 0.52);
    bloom(main, 7.71, 0.52);
    bloom(pup, 5.52, 1.18);
    stem(5, [[bud, 1.52, pine], [shift(bud, 2.7, 0.91, 2.82), 2.24, wine],
        [shift(bud, 2.7, 1.47, 4.86), 1.69, coral], [shift(bud, 2.7, 1.8, 6.4), 0, blush]]);
}

function snowberry({leaf, stem}) {
    const deep = [17, 73, 77], jade = [34, 137, 122], mint = [137, 214, 178];
    const ice = [137, 195, 225], snow = [224, 242, 255];
    stem(4, [
        [[0, 0, -2], 2.61, ink], [[0, 0, 17], 1.89, deep],
        [[0, 0, 24.8], 4.55, ice], [[0, 0, 27.64], 3.72, snow], [[0, 0, 28.73], 0, snow],
    ]);
    function bough(a, z, reach, width, bend, frost) {
        const base = [0, 0, z];
        leaf(base, a, [
            [0, 0, 0, 0, deep],
            [reach * 0.28, 3, width * 0.6, 0.91, deep, jade],
            [reach * 0.52, 3.4, width, 1.54, mix(deep, jade, 0.51), jade, 0, bend],
            [reach * 0.6, 2.5, width * 0.57, 1.46, deep, mint, bend * 0.2, bend * 0.71],
            [reach * 0.77, 1.3, width * 0.67, 1.1, jade, mint, bend, bend * 0.48],
            [reach, -1.86, 0, 0, mint, mint, bend * 1.8],
        ]);
        if (frost) leaf(base, a, [
            [reach * 0.09, 1.52, 0, 0, ice],
            [reach * 0.29, 3.02, width * 0.59, 2.71, ice, snow],
            [reach * 0.47, 3.67, width * 0.81, 2.33, snow, [255, 255, 247], 0, bend * 0.65],
            [reach * 0.62, 2.91, width * 0.48, 1.67, ice, snow, bend * 0.19, bend * 0.62],
            [reach * 0.81, 2.01, 0, 0, snow, snow, bend * 1.1],
        ]);
    }
    for (let i = 0; i < 5; i++) bough(i * turn / 5, 5 + sin(i), 21 + 1.39 * sin(i * 2), 7, 1.1 * cos(i), i % 2 === 0);
    for (let i = 0; i < 4; i++) bough(0.53 + i * turn / 4, 13 + sin(i), 16.7, 6.1, 1.28 * sin(i), i % 2 === 1);
    for (let i = 0; i < 3; i++) bough(0.07 + i * turn / 3, 21.4, 12.6, 5.7, 0.82 * sin(i), true);

    function berry(p, radius, sides) {
        stem(sides, [
            [shift(p, 0, 0, -radius), 0, [101, 25, 48]],
            [shift(p, 0, 0, -radius * 0.38), radius * 0.98, [221, 22, 44]],
            [shift(p, 0, 0, radius * 0.49), radius * 0.92, [255, 71, 43], [232, 37, 37]],
            [shift(p, 0, -0.46, radius), 0, [255, 184, 110]],
        ]);
    }
    for (const a of [0.74, 2.87, 4.98]) {
        const p = shift(root, a, 8.14, 21.4);
        stem(5, [[[0, 0, 14], 0.79, deep], [p, 0.49, pine]], a);
        berry(p, 3.32, 6);
        berry(shift(p, a, 1.2, -1.19, 4.01), 2.48, 5);
    }
}

plant('alpine_flowers', 'Cups and edelweiss', [120.5, 162.3, 29.4, [-65.5, -79.4, -2.6]], [-0.56, 0, 0], flowers);
plant('meadow_tuft', 'Honey oat', [52, 68, 67], [0.41, 0.27, 0], meadow);
plant('dry_tuft', 'Autumn blades', [40, 0, 28], [0.34, -0.43, 0], tussock);
plant('succulent', 'Coral crown', [52, 0, 32], [0.94, -0.39, 0], succulent);
plant('alpine_sprig', 'Snowberry', [43, 0, 32], [0.99, 0.31, 0], snowberry);

mesh('Ground', [[-5, -5, 0], [5, -5, 0], [5, 5, 0], [-5, 5, 0]],
    [[0, 1, 2], [0, 2, 3]], [[73, 94, 87], [49, 76, 79], [17, 29, 50], [37, 57, 61]]);
studio([0, 0, 0.138], 2.72, [0.01, -1, 0.91]);
C.scene.view_settings.exposure = -1.83;
await ba.session.save({path: params.out + '/springs.blend'});
const shot = await ba.render.frame({path: params.out + '/springs.png'});
return {file: shot.path, counts, problems: await ba.scene.validate({})};
