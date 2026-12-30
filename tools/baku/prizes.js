// Four prizes, built in normalized sculpting space then sized to the pickups.
import { start, mesh, publish, studio } from './studio.js';

start();
const { sin, cos, PI } = Math;
const turn = 2 * PI;
const circle = (n, f) => Array.from({length: n}, (_, i) => f(turn * i / n, i));
const rgb = c => typeof c === 'number' ? [c >> 16, (c >> 8) & 255, c & 255] : c;
const mix = (a, b, t) => rgb(a).map((v, i) => v + t * (rgb(b)[i] - v));
const sphere = (a, b, r = 1) => [r * sin(a) * cos(b), -r * cos(a) * cos(b), r * sin(b)];

function sculpt() {
    const xyz = [], colors = [], faces = [];
    function point(p, c) {
        colors.push(rgb(c));
        return xyz.push(p) - 1;
    }
    function distance(a, b) {
        return xyz[a].reduce((sum, v, i) => sum + (v - xyz[b][i]) ** 2, 0);
    }
    function bridge(lower, upper) {
        // Use the shorter diagonal across twisting ribbons and petal tips.
        for (let i = 0; i < lower.length; ++i) {
            const j = (i + 1) % lower.length;
            const a = lower[i], b = lower[j], c = upper[j], d = upper[i];
            if (distance(a, c) <= distance(b, d)) faces.push([a, b, c], [a, c, d]);
            else faces.push([a, b, d], [b, c, d]);
        }
    }
    function cap(ring, id) {
        ring.forEach((v, i) => faces.push([v, ring[(i + 1) % ring.length], id]));
    }
    function globe(n, rows, sample) {
        let lower;
        for (let k = 1; k <= rows; ++k) {
            const b = PI * (k / (rows + 1) - 0.5);
            const upper = circle(n, (a, i) => sample(a, b, i, k));
            if (lower) bridge(lower, upper);
            else cap(upper.slice().reverse(), sample(0, -PI / 2, 0, 0));
            lower = upper;
        }
        cap(lower, sample(0, PI / 2, 0, rows + 1));
    }
    function finish(name, size, center = [0, 0, 0]) {
        // Convert the game-space box to Blender's axes before fitting.
        const scale = [size[0], size[2], size[1]];
        const offset = [center[0], -center[2], center[1]];
        for (let k = 0; k < 3; ++k) {
            const axis = xyz.map(p => p[k]);
            const lo = Math.min(...axis), hi = Math.max(...axis);
            for (const p of xyz) p[k] = offset[k] + scale[k] * ((p[k] - lo) / (hi - lo) - 0.5);
        }
        return mesh(name, xyz, faces, colors);
    }
    return {point, bridge, cap, globe, finish};
}

function limeTwist() {
    const {point, globe, cap, finish} = sculpt();
    // Three strands of lime and tangerine taffy, pinched where they meet.
    // The angle and the radius drive both the carving and the color.
    const ridges = [
        [0, 0.94, 0x138854], [0.066, 1.01, 0x2ed21a], [0.22, 1.05, 0x73fc12],
        [0.355, 1.04, 0xb5ff29], [0.488, 1.02, 0x4bde15], [0.524, 0.98, 0xfffcca],
        [0.612, 1.04, 0xffe71e], [0.77, 1.05, 0xffad09], [0.94, 0.98, 0xfc5810],
    ];
    const tilted = (a, b, radius, paint) => {
        const [x, y, z] = sphere(a, b, radius);
        return point([x, y * sin(0.28) - z * cos(0.28), y * cos(0.28) + z * sin(0.28)], paint);
    };
    globe(3 * ridges.length, 17, (_, b, i) => {
        const [phase, r, ink] = ridges[i % ridges.length];
        const angle = turn / 3 * (Math.floor(i / ridges.length) + phase) - 1.62 * b + 0.6;
        const tint = 0.07 + 0.07 * sin(4 * b + angle);
        const color = Math.abs(b) === PI / 2 ? 0xffebb3 : mix(ink, 0xffed37, tint);
        return tilted(angle, b, 1 + (r - 1) * cos(b), color);
    });
    // A few raised candy flecks catch the light as it rolls.
    for (const b of [-1.31, 1.31]) {
        for (const a of [0, turn / 3, 2 * turn / 3]) {
            const s = a - 1.62 * b + 1.12;
            const fleck = circle(8, (u, i) => {
                const r = i % 2 ? 0.024 : 0.084;
                return tilted(s + r * cos(u) / cos(b), b + r * sin(u), 1.012, 0xfff571);
            });
            cap(fleck, tilted(s, b, 1.03, 0xfffdf2));
        }
    }
    return finish('Lime twist', [0.6, 0.6, 0.57]);
}

function frostMine() {
    const {point, globe, bridge, cap, finish} = sculpt();
    globe(16, 7, (a, b, i, k) => {
        const flash = i % 2 && k % 2 ? 0x10858f : 0x1f3883;
        const color = mix(0x0a0b34, flash, 0.54 - 0.27 * cos(8 * b));
        return point(sphere(a, b, 0.62), color);
    });
    // The six poles and twelve edge midpoints of an octahedron. Each
    // frozen thorn has a raised cyan socket and three alternating flutes.
    const facets = [
        [0.565, 0.229, 0x0e1236, 0x102860],
        [0.625, 0.192, 0x0facc3, 0x78ffeb],
        [0.657, 0.143, 0x101846, 0x155ab7],
        [0.747, 0.137, 0x0645a6, 0x19e5c3],
    ];
    function thorn(a, b) {
        const n = sphere(a, b);
        const x = [cos(a), sin(a), 0], y = sphere(a, b + PI / 2);
        function local(u, v, h, color) {
            return point(n.map((t, i) => t * h + x[i] * u + y[i] * v), color);
        }
        let last;
        for (const [h, w, shadow, edge] of facets) {
            const row = circle(6, (u, i) => {
                const f = u + 0.38 * sin(3 * a + b) + (h - 0.6) * 0.85;
                const r = w * (i % 2 ? 0.75 : 1);
                return local(r * cos(f), r * sin(f), h, i % 2 ? shadow : edge);
            });
            if (last) bridge(last, row);
            last = row;
        }
        cap(last, local(0.044 * cos(2 * a), 0.035 * sin(a + b), 1, 0xc4fffa));
    }
    for (const s of [-1, 1]) {
        thorn(0, s * PI / 2);
        for (let i = 0; i < 4; ++i) thorn(i * PI / 2 + 0.23, s * PI / 4);
    }
    for (let i = 0; i < 8; ++i) thorn(i * PI / 4 + 0.23, 0);
    return finish('Frost mine', [0.757, 0.757, 0.739], [-0.0095, -0.0035, -0.0005]);
}

function sunseed(mini) {
    const {point, bridge, cap, finish} = sculpt();
    const petals = mini ? 4 : 6;
    function seed(a, b, r, ink) {
        const [x, y, z] = sphere(a, b, r);
        const taper = 1 - 0.14 * sin(b);
        return point([x * taper, y * taper, z], ink);
    }
    // Build kernel and husk from one skin so the curled leaf tips hug the
    // seed. Each row paints a different band from a vein to the crest.
    // Latitude, curl height, radius, groove color, crest color.
    const rows = [
        [-1.26, 0.12, 0.99, 0xee4d0e, 0xffdf38, true],
        [-0.92, 0.24, 1.01, 0xff7707, 0xfff44a],
        [-0.63, 0.39, 1.06, 0xffaa07, 0xffdc14],
        [-0.33, 0.51, 1.08, 0xff8b03, 0xffed39],
        [-0.22, 0.56, 1.08, 0xffdd17, 0xffffa6],
        [-0.16, 0.54, 1.01, 0xed5004, 0xff9700],
        [-0.08, 0.51, 1, 0xffa207, 0xffb31f],
        [0.21, 0.38, 1, 0xffdd18, 0xffe34f],
        [0.55, 0.24, 1, 0xffff9e, 0xffdc00],
        [0.88, 0.12, 1, 0xfff678, 0xffcb14, true],
        [1.24, 0, 1, 0xffffbe, 0xffef4a],
    ];
    let last;
    for (const [b, curl, r, shade, light, fullOnly] of rows) {
        if (mini && fullOnly) continue;
        const row = circle(petals * 4, (a, j) => {
            const crest = [0, 0.32, 1, 0.32][j % 4];
            const sweep = 0.24 * Math.min(b, 0);
            const ridge = b < -0.17 ? 0.044 * crest : 0;
            return seed(a + sweep, b + curl * crest, r + ridge, mix(shade, light, crest));
        });
        if (last) bridge(last, row);
        else cap(row.slice().reverse(), seed(0, -PI / 2, 1, 0xffa411));
        last = row;
    }
    cap(last, seed(0, PI / 2, 1, 0xfffbc0));
    for (let i = 0; i < petals; ++i) {
        const a = turn * (i + 0.5) / petals;
        function glint(u, v, size) {
            const edge = circle(8, (x, k) => {
                const r = size * (k % 2 ? 0.28 : 1);
                return seed(u + r * cos(x) / cos(v), v + 1.29 * r * sin(x), 1.007, 0xfff798);
            });
            cap(edge, seed(u, v, 1.045, 0xfffffc));
        }
        glint(a - PI / petals, 0.39, 0.19);
        if (!mini) glint(a - 0.1, 0.72, 0.072);
    }
    const size = [0.254, 0.206, 0.264];
    return finish(mini ? 'Dawn drop' : 'Sunseed', mini ? size.map(x => x / 2) : size);
}

const counts = {};
function stage(id, object, scale, x, z) {
    counts[id] = publish(id, [object]);
    object.scale = [scale, scale, scale];
    object.location = [x, 0, z];
}
stage('dinky_good', limeTwist(), 4.4, -1.55, 0.65);
stage('dinky_bad', frostMine(), 4, 1.54, 0.65);
stage('dream_mana', sunseed(false), 7, -0.51, -1.47);
stage('dream_mana_mini', sunseed(true), 7, 1.04, -1.47);
studio([0, 0, 0], 7.04, [0, -1, 0.04]);
C.scene.view_settings.exposure = -1.05;
C.scene.cycles.device = 'CPU';
C.scene.cycles.samples = 5;
await ba.session.save({path: params.out + '/prizes.blend'});
const shot = await ba.render.frame({path: params.out + '/prizes.png'});
return {counts, file: shot.path, problems: await ba.scene.validate({})};
