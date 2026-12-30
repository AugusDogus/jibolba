// Alchemy fruit and seed cones. Their colors tell the player how much they are worth.
import { start, mesh, publish, studio } from './studio.js';

start();
const { sin, cos, PI } = Math;
const turn = 2 * PI;
const rgb = color => Array.isArray(color) ? color : [color >> 16, (color >> 8) & 255, color & 255];
const mix = (a, b, t) => rgb(a).map((v, i) => v + (rgb(b)[i] - v) * t);
const show = [];

function harvest(id, size, tilt, sculpt) {
    const points = [], colors = [], faces = [];
    function dot(x, y, z, color) {
        colors.push(rgb(color));
        return points.push([x, y, z]) - 1;
    }
    function quad(a, b, c, d) {
        faces.push([a, b, c], [a, c, d]);
    }

    // A row is height, radius, paint and optional sideways shift. The end rows close
    // at the axis. Vary the radius and paint together for the stripes on the rind.
    function lathe(n, profile, ribs = 0, depth = 0, stripe = 0, twist = 0) {
        const rings = [];
        for (const [z, radius, color, x = 0] of profile) {
            const row = [], last = rings[rings.length - 1];
            for (let i = 0; i < (radius ? n : 1); ++i) {
                const a = turn * i / n, angle = a + z * twist;
                const valley = ribs ? Math.pow(0.5 - 0.5 * cos(a * ribs), 2) : 0;
                const r = radius * (1 - depth * valley + 0.018 * sin(3 * angle + z));
                const fleck = 0.5 + 0.24 * sin(5 * a + z) + 0.26 * cos(13 * a + 2 * z);
                const tone = mix(mix(color, 0xffe695, 0.11 * fleck), 0x211040, 0.06 * (1 + sin(angle)));
                row.push(dot(x + r * cos(angle), r * sin(angle), z, mix(tone, stripe, valley * 0.72)));
            }
            if (last) {
                for (let i = 0; i < n; ++i) {
                    const j = (i + 1) % n;
                    if (last.length === 1) faces.push([last[0], row[j], row[i]]);
                    else if (row.length === 1) faces.push([last[i], last[j], row[0]]);
                    else quad(last[i], last[j], row[j], row[i]);
                }
            }
            rings.push(row);
        }
        return rings;
    }

    // The six edges out of this vertex keep the brushstroke on the skin,
    // including where a rib curves in two directions.
    function fleck(rings, row, col, width, height, color) {
        const n = rings[row].length;
        const p = points[rings[row][col]];
        const middle = dot(p[0] * 1.009, p[1] * 1.009, p[2], color);
        const rim = [];
        for (const [u, v] of [[1, 0], [1, 1], [0, 1], [-1, 0], [-1, -1], [0, -1]]) {
            const q = points[rings[row + v][(col + u + n) % n]];
            const t = 1 / Math.hypot(u / width, v / height);
            const edge = p.map((c, i) => c + (q[i] - c) * t);
            rim.push(dot(...edge, mix(color, 0xd8693b, 0.25 - 0.22 * v)));
        }
        for (let j = 0; j < 6; ++j) faces.push([middle, rim[j], rim[(j + 1) % 6]]);
    }

    // A curled blade with a raised yellow midrib. The halves cup in different
    // directions, so the tips catch light from above and from the side.
    function leaf(x, z, angle, length, width, rise, bow, sun = 0xd2ec46) {
        const c = cos(angle), s = sin(angle);
        let previous;
        for (let i = 0; i <= 6; ++i) {
            const row = [], t = i / 6, curve = sin(PI * t);
            for (const u of i === 0 || i === 6 ? [0] : [-1, -0.11, 0, 0.11, 1]) {
                const forward = length * t;
                const side = width * (u * Math.pow(curve, 0.72) + 0.28 * t * t);
                const height = z + rise * t + bow * curve + width * curve * (0.27 * u - 0.26 * u * u - 0.23 * Math.abs(u));
                const green = mix(0x09483f, sun, 0.25 + 0.5 * t + u * 0.16 + (i % 2) * 0.08);
                const tint = u === 0 ? mix(0x858729, 0xffef6a, t) : green;
                row.push(dot(x + c * forward - s * side, s * forward + c * side, height, tint));
            }
            if (previous) {
                for (let j = 0; j < 4; ++j) {
                    if (i === 1) faces.push([previous[0], row[j], row[j + 1]]);
                    else if (i === 6) faces.push([previous[j], row[0], previous[j + 1]]);
                    else quad(previous[j], row[j], row[j + 1], previous[j + 1]);
                }
            }
            previous = row;
        }
    }

    function twig(x, z, height, lean, green = false) {
        const bark = green ? 0x688b27 : 0x8b4521;
        const r = height * 0.21;
        lathe(7, [[z, 0, 0x36142a, x], [z, r * 1.4, 0x462421, x],
            [z + height * 0.4, r, bark, x - lean * 0.12], [z + height * 0.8, r * 0.75, bark, x + lean * 0.55],
            [z + height, r, 0xe79d32, x + lean], [z + height, 0, 0xffdd89, x + lean]], 3, 0.04, 0x41223a);
    }

    // A coiling tendril at the neck of the gourd, curved towards the player.
    function curl(x, z) {
        const path = [[0, 0], [0.026, 0.072], [0.106, 0.142], [0.204, 0.171], [0.282, 0.143],
            [0.32, 0.071], [0.303, -0.002], [0.24, -0.04], [0.177, -0.024], [0.161, 0.034],
            [0.19, 0.074], [0.231, 0.063], [0.24, 0.035]];
        let last;
        for (let i = 0; i < path.length; ++i) {
            const a = path[Math.max(i - 1, 0)], b = path[Math.min(i + 1, path.length - 1)];
            const angle = Math.atan2(b[1] - a[1], b[0] - a[0]);
            const t = i / (path.length - 1), r = 0.032 - 0.024 * t;
            const ring = [];
            for (let j = 0; j < 6; ++j) {
                const v = j * turn / 6;
                const base = mix(0x256238, 0xbedf30, t);
                ring.push(dot(x + path[i][0] - r * cos(v) * sin(angle), -0.17 * Math.sqrt(t) - r * sin(v),
                    z + path[i][1] + r * cos(v) * cos(angle), mix(base, 0xffef88, 0.3 * (1 + cos(v)))));
            }
            if (last) for (let j = 0; j < 6; ++j) quad(last[j], last[(j + 1) % 6], ring[(j + 1) % 6], ring[j]);
            last = ring;
        }
        for (let j = 1; j < 5; ++j) faces.push([last[0], last[j], last[j + 1]]);
    }

    // A shield with a raised keel. On open cones its underside is visible too.
    function shield(root, rows, end, back) {
        for (let j = 0; j < 2; ++j) {
            faces.push([root, rows[0][j + 1], rows[0][j]]);
            for (let k = 0; k < 2; ++k) quad(rows[k][j], rows[k][j + 1], rows[k + 1][j + 1], rows[k + 1][j]);
            faces.push([rows[2][j], rows[2][j + 1], end]);
        }
        if (back !== undefined) {
            const rim = [root, rows[0][2], rows[1][2], rows[2][2], end, rows[2][0], rows[1][0], rows[0][0]];
            for (let j = 0; j < rim.length; ++j) faces.push([back, rim[(j + 1) % rim.length], rim[j]]);
        }
    }

    // The acorn's scales lie flush against its curved cup. Each round
    // overlaps the upper edge of the last.
    function cup(n, offset, angle, span) {
        for (let i = 0; i < n; ++i) {
            function tile(u, t, lift, paint) {
                const a = (2 * (i + offset) + u - 0.26 * t) * PI / n;
                const arc = angle + t * span;
                const r = (0.316 + lift) * cos(arc);
                return dot(r * cos(a), r * sin(a), 0.585 + (0.259 + lift) * sin(arc), paint);
            }
            const color = mix(0x9f3f1a, 0xe07b25, 0.5 + 0.5 * sin(3 * i + angle * 5));
            shield(tile(0, 0, 0.033, 0xdf8933), [
                [tile(-0.7, 0.18, 0.025, color), tile(0, 0.19, 0.043, 0xf5b452), tile(0.7, 0.18, 0.024, 0x985027)],
                [tile(-1.04, 0.46, 0.004, 0x793021), tile(0, 0.46, 0.034, color), tile(1.04, 0.46, 0.004, 0x541b2c)],
                [tile(-0.81, 0.79, 0.003, 0x601c17), tile(0, 0.8, 0.019, 0x8a3420), tile(0.81, 0.79, 0.003, 0x512027)],
            ], tile(0, 1, -0.019, 0x351027));
        }
    }

    function scales(n, offset, z, radius, height, palette) {
        const [base, dark, main, tip] = palette;
        for (let i = 0; i < n; ++i) {
            const a = turn * (i + offset) / n;
            const length = height * (1 + 0.08 * sin(a * 3 + z));
            const paint = mix(main, tip, 0.10 * (1 + sin(a * 5)));
            function at(side, r, t, color) {
                const angle = a + (side + t * 0.15) * PI / n;
                return dot(radius * r * cos(angle), radius * r * sin(angle), z + length * t, color);
            }
            const rows = [];
            for (const [t, w, r, color] of [[0.32, 0.9, 0.75, dark], [0.64, 1.07, 0.92, paint], [0.86, 0.76, 1.01, tip]]) {
                rows.push([at(-w, r * 0.94, t, mix(color, dark, 0.46)), at(0, r * 1.06, t, color),
                    at(w, r * 0.94, t, mix(color, dark, 0.64))]);
            }
            shield(at(0, 0.51, 0, base), rows, at(0, 1.07, 1, mix(tip, paint, 0.32)), at(0, 0.65, 0.67, base));
        }
    }

    sculpt({ lathe, fleck, leaf, twig, curl, scales, cup });
    const rotated = points.map(([x, y, z]) => [x * cos(tilt) + z * sin(tilt), y, z * cos(tilt) - x * sin(tilt)]);
    const min = size.map((_, i) => Math.min(...rotated.map(p => p[i])));
    const max = size.map((_, i) => Math.max(...rotated.map(p => p[i])));
    const fitted = rotated.map(p => p.map((v, i) => size[i] * ((v - min[i]) / (max[i] - min[i]) - 0.5)));
    const fruit = mesh(id, fitted, faces, colors);
    const counts = publish(id, [fruit]);
    show.push({id, fruit, counts});
}

harvest('acorn', [0.77, 0.82, 1.13], -0.14, ({ lathe, fleck, twig, leaf, cup }) => {
    const nut = lathe(20, [
        [0, 0, 0x542139], [0.05, 0.055, 0xa4522c], [0.095, 0.137, 0xd56730],
        [0.21, 0.241, 0xe77a26], [0.34, 0.283, 0xffac38], [0.46, 0.30, 0xffc964],
        [0.56, 0.293, 0xce6226], [0.60, 0.27, 0x702531], [0.63, 0, 0x471832],
    ], 10, 0.012, 0xd25d26, 0.27);
    fleck(nut, 5, 13, 0.54, 0.74, 0xfff6a5);
    fleck(nut, 4, 12, 0.28, 0.24, 0xffcf64);
    lathe(18, [
        [0.565, 0, 0x231330], [0.56, 0.296, 0x401731], [0.575, 0.338, 0x6c3030],
        [0.615, 0.34, 0xeb953c], [0.635, 0.312, 0x642138], [0.71, 0.277, 0x7d3021],
        [0.794, 0.18, 0x9b4529], [0.835, 0.06, 0xce7132], [0.843, 0, 0x471832],
    ]);
    cup(11, 0, 0.159, 0.56);
    cup(9, 0.47, 0.48, 0.595);
    cup(6, 0.21, 0.835, 0.656);
    twig(0, 0.808, 0.194, 0.108);
    leaf(0.02, 0.884, 2.8, 0.31, 0.108, 0.062, 0.078);
});

function berry(blue) {
    const skin = blue
        ? [0x151143, 0x202082, 0x183cd8, 0x0878f5, 0x29b6ff, 0x98efff, 0x426bca]
        : [0x280d48, 0x6f115e, 0x9f239e, 0x8e23e1, 0xb454ff, 0xef8dff, 0x76229d];
    const size = blue ? [0.99, 0.86, 0.95] : [0.87, 1, 0.86];
    harvest(blue ? 'berry_blue' : 'berry_purple', size, blue ? 0.18 : -0.13, ({ lathe, fleck, leaf, twig }) => {
        const body = lathe(24, [
            [0.048, 0, skin[0]], [0, 0.12, skin[1]], [0.052, 0.256, skin[2]],
            [0.161, 0.373, skin[2]], [0.32, 0.426, skin[3]], [0.472, 0.433, skin[3]],
            [0.61, 0.385, skin[4]], [0.696, 0.3, skin[5]], [0.73, 0.199, skin[4]],
            [0.696, 0.101, skin[6]], [0.655, 0, skin[0]],
        ], blue ? 6 : 3, blue ? 0.045 : 0.08, skin[2], 0.28);
        for (const side of [0, 12]) {
            fleck(body, 6, side + 3, 0.62, 0.55, 0xffeced);
            fleck(body, 5, side + 2, 0.31, 0.23, 0xffdeff);
            fleck(body, 4, side + 6, 0.22, 0.15, skin[5]);
            fleck(body, 3, side + 7, 0.34, 0.14, skin[4]);
        }
        twig(0, 0.66, 0.205, -0.08, true);
        for (let i = 0; i < 5; ++i) {
            leaf(0, 0.705, i * turn / 5 + 0.65, 0.34, 0.136, i % 2 ? 0.03 : -0.052, 0.088);
        }
        if (blue) leaf(-0.03, 0.784, 0.27, 0.515, 0.205, 0.047, 0.147, 0x78eab3);
        else leaf(-0.033, 0.805, -2.8, 0.372, 0.128, 0.203, 0.05, 0xe9e934);
    });
}

berry(false);
berry(true);

harvest('pear', [0.955, 0.761, 1.036], 0.09, ({ lathe, fleck, leaf, twig }) => {
    const skin = lathe(24, [
        [0.045, 0, 0x422134], [0, 0.132, 0x275036], [0.035, 0.222, 0x3b9323],
        [0.112, 0.322, 0x67b81a], [0.224, 0.36, 0xa1db1b], [0.323, 0.35, 0xb6ef36],
        [0.456, 0.29, 0x93ea36, 0.022], [0.555, 0.221, 0x78d82a, 0.046],
        [0.682, 0.168, 0x95e936, 0.082], [0.78, 0.145, 0xc9f942, 0.09],
        [0.835, 0.078, 0xf7ed54, 0.065], [0.817, 0, 0x4c8522, 0.059],
    ], 4, 0.035, 0x37a638, 0.28);
    for (let i = 0; i < 24; ++i) {
        const row = 3 + i * 3 % 5;
        fleck(skin, row, i, 0.125, 0.162, i % 3 ? 0xfff36a : 0x827118);
    }
    fleck(skin, 6, 15, 0.64, 0.72, 0xffffa6);
    fleck(skin, 5, 14, 0.44, 0.31, 0xfffa71);
    twig(0.069, 0.8, 0.227, -0.142);
    leaf(0.06, 0.903, -0.32, 0.397, 0.162, -0.18, 0.143, 0x99df44);
});

function melon(red) {
    const size = red ? [1.265, 1.107, 0.836] : [0.936, 0.97, 0.927];
    const palette = red
        ? [0x3d182a, 0xaa1537, 0xe9283b, 0xff3c36, 0xff6653, 0xffac56, 0x940e36]
        : [0x102940, 0x106332, 0x249840, 0x6dbd22, 0x9ae337, 0xe6f16a, 0x116c47];
    harvest(red ? 'melon_red' : 'melon', size, red ? -0.16 : 0.08, ({ lathe, fleck, leaf, twig }) => {
        const skin = lathe(32, [
            [0.053, 0, palette[0]], [0.017, 0.153, palette[1]], [0.066, 0.301, palette[2]],
            [0.147, 0.394, palette[2]], [0.274, 0.467, palette[3]], [0.422, 0.474, palette[3]],
            [0.561, 0.415, palette[4]], [0.67, 0.315, palette[5]], [0.716, 0.177, palette[4]],
            [0.69, 0.071, palette[2]], [0.654, 0, palette[0]],
        ], 8, red ? 0.086 : 0.035, palette[6], red ? 0.24 : 0.46);
        for (let i = 0; i < 32; i += 4) {
            fleck(skin, 6, i, 0.21, 0.48, red ? 0xffdf80 : 0xfff282);
            fleck(skin, 4, i + 1, 0.18, 0.29, red ? 0xffab50 : 0xdbea43);
        }
        twig(0, 0.672, 0.167, 0.069, true);
        for (let i = 0; i < 5; ++i)
            leaf(0, 0.696, i * turn / 5 + 0.06, 0.22 + 0.045 * i, 0.087, -0.044, 0.096, red ? 0x94df50 : 0xe3cb33);
        leaf(0.02, 0.748, -2.63, 0.381, 0.138, 0.042, 0.08, red ? 0x7cedb1 : 0xdfef3d);
    });
}
melon(false);
melon(true);

harvest('squash', [1.338, 0.842, 0.623], 1.68, ({ lathe, leaf, curl }) => {
    lathe(32, [
        [0.05, 0, 0x7a2c20], [0, 0.142, 0xe77d10], [0.041, 0.235, 0xffab0b],
        [0.135, 0.31, 0xffc51d], [0.265, 0.353, 0xffe952], [0.42, 0.322, 0xffdc16],
        [0.559, 0.232, 0xffbe03, -0.014], [0.668, 0.163, 0xffd817, -0.071],
        [0.771, 0.148, 0xffed5a, -0.159], [0.855, 0.165, 0xf3c527, -0.219],
        [0.922, 0.127, 0xe8921d, -0.24], [0.953, 0, 0xab5528, -0.25],
    ], 8, 0.138, 0xcb5c17, 0.56);
    curl(-0.229, 0.915);
    leaf(-0.224, 0.93, -2.53, 0.24, 0.126, -0.176, 0.084);
    leaf(-0.213, 0.936, 0.46, 0.315, 0.103, -0.146, 0.01);
});

function cone(color, palette, size, angle) {
    harvest('cone_' + color, size, angle, ({ lathe, scales, twig, leaf }) => {
        const [low, dark, body] = palette;
        lathe(10, [
            [0, 0, low], [0.07, 0.158, dark], [0.273, 0.25, low], [0.48, 0.234, low],
            [0.68, 0.186, dark], [0.82, 0.09, dark], [0.93, 0, body],
        ]);
        scales(7, 0.0, 0.051, 0.304, 0.315, palette);
        scales(8, 0.5, 0.168, 0.344, 0.35, palette);
        scales(7, 0.3, 0.355, 0.313, 0.354, palette);
        scales(6, 0.8, 0.535, 0.231, 0.318, palette);
        scales(5, 0.2, 0.719, 0.135, 0.244, palette);
        twig(0, -0.128, 0.221, 0.065);
        for (let i = 0; i < 4; ++i)
            leaf(0, -0.012, i * turn / 4 + 0.44, 0.234, 0.076, 0.18, -0.049, 0xf2d56a);
    });
}

cone('green', [0x142d41, 0x087444, 0x4bd522, 0xdcff67],  [1.31, 0.775, 0.69], 1.45);
cone('blue', [0x151649, 0x233494, 0x097deb, 0x66f8ff],  [1.08, 0.831, 0.836], 1.22);
cone('purple', [0x201337, 0x622083, 0xac3fe9, 0xff9eff], [1.07, 0.841, 0.855], -1.21);
cone('yellow', [0x45102a, 0xb55f12, 0xffce10, 0xfffb83], [1.295, 0.78, 0.827], 1.34);
cone('red', [0x470e2b, 0xb6172b, 0xff1b20, 0xff9f39], [0.962, 1.204, 0.948], 0.25);

// Keep the display layout separate from the meshes published in object space.
for (let i = 0; i < show.length; ++i) {
    show[i].fruit.location = [(i % 4 - 1.5) * 1.48, 0, (1 - Math.floor(i / 4)) * 1.25];
}
studio([0, 0, 0], 6.03, [0.1, -1, 0.34]);
C.scene.view_settings.exposure = -1.15;
await ba.session.save({path: params.out + '/harvest.blend'});
const shot = await ba.render.frame({path: params.out + '/harvest.png'});
return { file: shot.path, models: show.map(({id, counts}) => ({id, ...counts})), problems: await ba.scene.validate({}) };
