// Shoreline groups, drawn in centimetres. The water surface is at Z = 0.
import { start, mesh, publish, studio } from './studio.js';

start();
const {cos, sin, PI} = Math;
const turn = PI * 2;
const mix = (a, b, t) => a.map((v, i) => v + (b[i] - v) * t);
const move = ([x, y, z], a, out, up, side = 0) =>
    [x + cos(a) * out - sin(a) * side, y + sin(a) * out + cos(a) * side, z + up];
const ink = [12, 47, 51], pine = [23, 102, 73], moss = [91, 146, 54], lime = [189, 209, 85];
const honey = [250, 169, 40], butter = [255, 226, 119];
const counts = {};

function group(id, name, location, draw) {
    const positions = [], colors = [], faces = [];
    function dot(p, color) {
        positions.push(p.map(x => x / 100));
        colors.push(color);
        return positions.length - 1;
    }
    const tri = (a, b, c) => faces.push([a, b, c]);
    function quad(a, b, c, d) {
        tri(a, b, c);
        tri(a, c, d);
    }

    // Sweep a stem through successively higher rings. A zero radius closes the tip.
    function stem(sides, rings) {
        let prev;
        for (const [point, radius, color] of rings) {
            const row = [];
            if (radius === 0) row.push(dot(point, color));
            else for (let i = 0; i < sides; i++) {
                const p = move(point, i * turn / sides, radius, 0);
                row.push(dot(p, mix(color, ink, i % 2 * 0.11)));
            }
            if (prev) for (let i = 0; i < sides; i++) {
                const j = (i + 1) % sides;
                if (prev.length === 1) tri(prev[0], row[j], row[i]);
                else if (row.length === 1) tri(prev[i], prev[j], row[0]);
                else quad(prev[i], prev[j], row[j], row[i]);
            }
            prev = row;
        }
    }
    // Cross-sections from the root to a leaf or petal tip. The middle rib catches its own light.
    function blade(base, angle, twist, rows) {
        let prev;
        for (const [reach, height, width, fold, edge, vein] of rows) {
            const p = move(base, angle, reach, height);
            const spine = dot(move(p, angle, 0, fold), vein ?? edge);
            const row = width === 0 ? [spine] : [
                dot(move(p, angle, 0, width * twist, -width), mix(edge, ink, 0.11)),
                spine,
                dot(move(p, angle, 0, -width * twist, width), edge),
            ];
            if (prev) for (let i = 0; i < 2; i++) {
                if (prev.length === 1) tri(prev[0], row[i], row[i + 1]);
                else if (row.length === 1) tri(prev[i], row[0], prev[i + 1]);
                else quad(prev[i], row[i], row[i + 1], prev[i + 1]);
            }
            prev = row;
        }
    }
    draw({dot, tri, quad, stem, blade});
    const ob = mesh(name, positions, faces, colors);
    counts[id] = publish(id, [ob]);
    ob.location = location;
}

// Rippled, notched leaves. The center sits low while their golden rims curl up.
function pad({dot, tri, quad, stem}, center, radius, angle, steps, fresh, drops) {
    const shade = mix([13, 84, 65], [62, 113, 50], fresh);
    const surface = mix([37, 141, 91], [132, 176, 56], fresh);
    const edge = mix([135, 191, 83], [200, 211, 70], fresh);
    const pivot = move(center, angle, -0.11 * radius, 0);
    const heart = dot(pivot, mix(surface, lime, 0.85));
    const inner = [], outer = [], lip = [], sectors = [];
    for (let i = 0; i <= steps; i++) {
        const a = angle + 0.19 + (turn - 0.38) * i / steps;
        const notch = i === 0 || i === steps;
        const r = radius * (1 + 0.057 * sin(3 * a) + 0.037 * cos(7 * a) - (notch ? 0.124 : 0));
        const curl = 0.057 + 0.026 * cos(a * 5) + (i === 0 ? 0.093 : 0);
        const mid = move(center, a + 0.12, r * 0.74, r * 0.01);
        const rim = move(center, a, r, r * curl);
        sectors.push(mid);
        inner.push(dot(mid, i % 3 ? mix(shade, surface, 0.43 + 0.23 * sin(a)) : mix(surface, edge, 0.55)));
        outer.push(dot(rim, mix(surface, edge, 0.71 + 0.26 * sin(5 * a))));
        lip.push(dot(move(rim, a, -0.16, -0.62), ink));
        if (i) {
            tri(heart, inner[i - 1], inner[i]);
            quad(inner[i - 1], outer[i - 1], outer[i], inner[i]);
            quad(outer[i - 1], lip[i - 1], lip[i], outer[i]);
        }
    }
    // Each bead is anchored to the plane of a leaf facet.
    for (const [i, reach, r] of drops) {
        const at = mix(pivot, mix(sectors[i], sectors[i + 1], 0.5), reach);
        stem(6, [
            [move(at, 0, 0, -0.1), r * 0.82, [16, 83, 94]],
            [move(at, 0, 0, 0.4 * r), r, [70, 194, 184]],
            [move(at, 0, -0.24 * r, 0.95 * r), 0, [236, 255, 219]],
        ]);
    }
}

function lotus({blade, stem}, at) {
    const shell = [252, 145, 173], ivory = [255, 233, 214];
    // The petals rise more steeply towards the heart of the flower.
    for (let tier = 0; tier < 3; tier++) {
        const n = 9 - tier * 2, reach = 13.8 - 3.4 * tier, w = 4.14 - tier * 0.6;
        const blush = mix([196, 46, 118], shell, tier * 0.33);
        for (let i = 0; i < n; i++) {
            const a = i * turn / n + tier * 0.65, h = 5.6 + 3.65 * tier + 1.18 * sin(5 * i);
            blade(at, a, sin(i * 5) * 0.27, [
                [0, 0, 0, 0, [110, 47, 85]],
                [reach * 0.4, 2.8, w * 0.72, -0.9, blush, [255, 161, 96]],
                [reach * 0.7, h * 0.63, w, -1.46, mix(blush, shell, 0.35), ivory],
                [reach * 0.87, h * 0.84, w * 0.7, -0.8, shell, ivory],
                [reach, h, 0, 0, ivory],
            ]);
        }
    }
    stem(9, [
        [at, 0.9, [164, 74, 36]],
        [move(at, 0, 0, 8.75), 3.5, honey],
        [move(at, 0, 0, 10.72), 2.8, butter],
        [move(at, 0, 0, 11.36), 0, [255, 209, 32]],
    ]);
    for (let i = 0; i < 9; i++) {
        const base = move(at, turn * i / 9, 2.58, 9.96);
        stem(4, [[base, 0.62, honey], [move(base, 0, 0, 1.93), 0, [255, 249, 187]]]);
    }
}

function waterLeaves(g) {
    pad(g, [-9, 5, 1.43], 18.9, -1.14, 24, 0.2, [[2, 0.77, 1.6], [3, 0.56, 0.7], [14, 0.8, 0.93]]);
    pad(g, [23, 7, 1.58], 12.3, 0.1, 18, 0.78, [[8, 0.68, 1.1]]);
    pad(g, [9, -19, 1.31], 9.63, -2.2, 15, 0.39, []);
    pad(g, [-15, -23, 1.46], 6.4, -2.62, 12, 0.89, []);
}

function waterFlower(g) {
    const center = [6, 2.5, 1.65];
    pad(g, center, 17.9, -2.25, 24, 0.19, []);
    pad(g, [-22, -6, 1.3], 10.3, -1.2, 15, 0.72, [[1, 0.68, 0.81]]);
    pad(g, [18, -20, 1.45], 7.9, 0.27, 12, 0.38, []);
    lotus(g, center);
}

// Tall folded blades grow in little fans from under the water.
function rushes({blade}, root, direction, count, span, rise, tint) {
    for (let i = 0; i < count; i++) {
        const t = i / (count - 1), a = direction + i * 2.4;
        const r = span * (1 - 0.65 * t), h = rise * (0.53 + 0.47 * t) + 5 * sin(4.1 * i);
        const lean = 0.47 * sin(a * 2.7), w = 1.95 + 0.49 * cos(a);
        const middle = mix(pine, moss, tint + 0.17 * sin(2 * i));
        const edge = mix([74, 166, 118], lime, tint);
        blade(root, a, lean, [
            [0, -12, 0, 0, ink],
            [r * 0.09, h * 0.32, w, 0.65, mix(ink, middle, 0.53), middle],
            [r * 0.24, h * 0.68, w * 0.92, 0.77, middle, edge],
            [r * 0.46, h * 0.86, w * 0.7, 0.6, middle, edge],
            [r * 0.74, h * 0.96, w * 0.32, 0.22, edge, mix(lime, butter, 0.24)],
            [r, h * (0.88 + t * 0.24), 0, 0, mix(edge, lime, 0.48)],
        ]);
    }
}

function cattails(g) {
    function spike(x, y, angle, height, lean, width) {
        const base = [x, y, 0];
        const sweep = z => move(base, angle, lean * (z / height) ** 2, z, 2.2 * sin(z / height * PI));
        const cob = height - width * 8.6;
        g.stem(4, [
            [sweep(-12), 1.2, ink], [sweep(19), 0.91, pine],
            [sweep(cob * 0.72), 0.78, moss], [sweep(cob + 1.4), 0.66, lime],
        ]);
        g.stem(6, [
            [sweep(cob), 0.62, [86, 39, 36]],
            [sweep(cob + width), width * 0.87, [112, 50, 35]],
            [sweep(cob + width * 3.8), width, [166, 78, 31]],
            [sweep(cob + width * 6.3), width * 0.84, [206, 113, 37]],
            [sweep(cob + width * 6.95), 0.61, [238, 173, 82]],
            [sweep(height), 0, butter],
        ]);
        rushes(g, base, angle, 5, 26, 0.64 * height, 0.55 + 0.29 * cos(angle));
    }
    spike(-12, 4, 3.28, 74, 13.5, 2.87);
    spike(1, 7, 0.94, 85, 11, 3.14);
    spike(14, 0, 0.25, 64, 12, 2.55);
    spike(-1, -11, -1.03, 47, 11.5, 2.37);
}

// Three velvet falls with golden throats below three folded, upright standards.
function irises(g) {
    const plum = [64, 44, 120], indigo = [70, 86, 179], violet = [157, 132, 220], pearl = [226, 219, 255];
    function stalk(x, y, angle, reach, h) {
        const foot = [x, y, 0], head = move(foot, angle, reach, h);
        g.stem(4, [
            [move(foot, angle, 0, -12), 1.1, ink],
            [move(foot, angle, 0.4 * reach, h * 0.56), 0.82, pine],
            [move(foot, angle, 0.93 * reach, h - 5), 1.13, moss],
            [head, 0.92, lime],
        ]);
        return head;
    }
    function iris(x, y, angle, reach, h, fresh) {
        const at = stalk(x, y, angle, reach, h);
        const light = mix(violet, pearl, fresh);
        for (let j = 0; j < 3; j++) {
            const a = angle + turn * j / 3, twist = 0.21 * sin(5 * a);
            g.blade(at, a, twist, [
                [0, 0, 0, 0, plum],
                [2.9, 2.2, 1.8, 0.18, light, [253, 143, 28]],
                [5.4, 2.84, 3.4, 0.41, violet, butter],
                [7.3, 1.4, 4.31, 0.51, indigo, [250, 241, 184]],
                [8.65, -1.4, 3, 0.62, plum, violet],
                [9.2, -2.7, 0, 0, light],
            ]);
            g.blade(at, a + PI / 3, -twist, [
                [0, 0, 0, 0, plum],
                [2.1, 3.32, 1.72, 0.52, plum, light],
                [3.64, 6.92, 3.01, 0.52, violet, pearl],
                [3.27, 8.76, 1.98, 0.31, light, pearl],
                [2.52, 10.39 + 0.52 * sin(2 * a), 0, 0, pearl],
            ]);
        }
        g.stem(5, [[at, 1.33, plum], [move(at, 0, 0, 3.1), 1.03, honey], [move(at, 0, 0, 4.57), 0, butter]]);
        rushes(g, [x, y, 0], angle, 4, 21, h * 0.84, 0.38 - 0.28 * fresh);
    }
    iris(-12, -1, -2.93, 10.9, 34, 0.32);
    iris(-1, 9, 1.9, 6, 45, 0.69);
    iris(11, -3, -0.61, 9.4, 39, 0.2);
    const bud = stalk(1, -10, -1.33, 7.1, 24);
    rushes(g, [1, -10, 0], -0.73, 2, 14, 23, 0.28);
    g.stem(5, [
        [bud, 1.42, pine], [move(bud, -1.33, 1, 3.71), 2.4, lime],
        [move(bud, -1.33, 1.8, 6.11), 1.73, indigo], [move(bud, -1.33, 2.58, 9.36), 0, pearl],
    ]);
}

group('reeds', 'Honey reeds', [-0.46, 0.16, 0], cattails);
group('iris', 'Twilight iris', [0.445, 0.205, 0], irises);
group('lily_pad', 'Dew pools', [-0.421, -0.484, 0], waterLeaves);
group('lily_bloom', 'Rose lotus', [0.422, -0.446, 0], waterFlower);

// The studio plane shows exactly where the water meets the stems.
mesh('Pool', [[-4, -4, 0], [4, -4, 0], [4, 4, 0], [-4, 4, 0]],
    [[0, 1, 2], [0, 2, 3]], [[54, 96, 100], [27, 85, 80], [8, 39, 45], [6, 38, 47]]);
studio([0, 0, 0.216], 2.26, [0.013, -1, 0.94]);
C.scene.view_settings.exposure = -1.82;
await ba.session.save({path: params.out + '/shore.blend'});
const shot = await ba.render.frame({path: params.out + '/shore.png'});
return {file: shot.path, counts, problems: await ba.scene.validate({})};
