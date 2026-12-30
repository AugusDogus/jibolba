// Ground accents, in metres. Every plant, cap and crystal is drawn
// around its own planting point. Only the studio uses the staged offsets.
import { start, mesh, publish, studio } from './studio.js';

start();
const { sin, cos, hypot, PI } = Math;
const mix = (a, b, k) => a.map((v, i) => v + k*(b[i] - v));
const offset = ([x,y,z], a, r, t, h) => [x + r*cos(a) - t*sin(a), y + r*sin(a) + t*cos(a), z + h];
const pine = [5, 49, 43], fern = [28, 107, 53], kiwi = [157, 193, 49];
const garnet = [96, 6, 46], red = [212, 15, 35], orange = [251, 68, 15], honey = [255, 177, 47];
const cream = [255, 231, 134], ink = [29, 22, 58];
const counts = {};

function accent(id, draw, location, smooth = true, studioScale = 1) {
    const points = [], faces = [], colors = [];
    function point(p, color) {
        colors.push(color);
        return points.push(p) - 1;
    }
    function lathe(sides, f) {
        return Array.from({length: sides}, (_, i) => f(2*PI*i/sides, i));
    }
    function solid(base, rings, tip) {
        const first = rings[0], last = rings[rings.length - 1];
        for (let i = 0; i < first.length; ++i) {
            const j = (i + 1) % first.length;
            faces.push([base, first[j], first[i]]);
            for (let k = 1; k < rings.length; ++k) {
                const a = rings[k - 1], b = rings[k];
                faces.push([a[i], a[j], b[i]], [b[i], a[j], b[j]]);
            }
            faces.push([last[i], last[j], tip]);
        }
    }
    draw({point, points, lathe, solid});
    const object = mesh(id, points, faces, colors, smooth);
    counts[id] = publish(id, [object]);
    object.location = location;
    object.scale = [studioScale, studioScale, studioScale];
}

// In each cross-section the midrib follows the centreline. The two
// edges roll independently, so drooping leaves keep their folded shape.
function blade({point, solid}, root, angle, rows, tip, vein, twist, dry = false) {
    const at = (r, t, z) => offset(root, angle, r, t, z);
    const rings = rows.map(([run, h, bow, width, color], k) => {
        const prev = k === 0 ? [0, 0] : rows[k - 1];
        const next = k + 1 < rows.length ? rows[k + 1] : tip;
        const dr = next[0] - prev[0], dz = next[1] - prev[1];
        const side = (x, y, paint) => {
            const rise = (y + twist*x*(k/rows.length - 0.4))*width/hypot(dr, dz);
            return point(at(run - dz*rise, bow + width*x, h + dr*rise), paint);
        };
        const ring = [side(1, 0, color), side(0, 0.33, mix(color, vein, dry ? 0.84 : 0.66)),
            side(-0.92, 0, mix(color, vein, 0.06))];
        // Dry leaves have a crease and a flat underside.
        if (!dry) ring.push(side(0, -0.094, mix(color, pine, 0.22)));
        return ring;
    });
    solid(point(root, mix(rows[0][4], pine, 0.43)), rings, point(at(tip[0], tip[2], tip[1]), tip[3]));
}

function stalk({point, lathe, solid}, sides, foot, rows, end, shade) {
    const rings = rows.map(([p, width, paint]) => lathe(sides, a =>
        point(offset(p, a, width, 0, 0), mix(paint, shade, 0.18 + 0.18*sin(2*a)))));
    solid(point(foot, shade), rings, point(end, rows[rows.length-1][2]));
}

function orchid(g) {
    const heart = [0.03, -0.008, 0.425];
    stalk(g, 7, [0, 0, -0.022], [
        [[0, 0, -0.012], 0.031, pine],
        [[-0.018, 0, 0.14], 0.019, fern],
        [[-0.009, 0.014, 0.267], 0.014, kiwi],
        [[0.023, -0.004, 0.389], 0.018, fern],
        [heart, 0.035, garnet]
    ], [0.032, -0.01, 0.54], pine);

    // Radiating strap leaves: azimuth, reach, height, curl, breadth, sweep.
    for (const [a, r, h, drop, w, s] of [
        [-0.18, 0.354, 0.177, 0.81, 0.064, 0.054], [2.97, 0.353, 0.204, 0.65, 0.051, 0.061],
        [-1.63, 0.31, 0.146, 0.84, 0.056, -0.11], [1.73, 0.34, 0.212, 0.77, 0.065, 0.082],
        [-0.76, 0.255, 0.318, 0.32, 0.043, 0.048], [2.49, 0.276, 0.368, 0.19, 0.046, 0.031],
        [0.83, 0.242, 0.386, 0.38, 0.043, -0.069], [-2.25, 0.213, 0.254, 0.39, 0.044, -0.029]
    ]) {
        blade(g, offset([0,0,-0.011], a, 0.002, 0, 0), a, [
            [r*0.093, h*0.29, 0, w*0.34, pine],
            [r*0.31, h*0.77, s*0.055, w*0.81, [6, 69, 58]],
            [r*0.54, h*0.965, s*0.19, w, [5, 88, 48]],
            [r*0.76, h*(1 - drop*0.09), s*0.46, w*0.85, [26, 111, 39]],
            [r*0.912, h*(1 - drop*0.43), s*0.81, w*0.48, [36, 105, 50]]
        ], [r, h*(1 - drop), s, kiwi], kiwi, 1.48*sin(a*2));
    }
    // Overlapping tiers of scarlet bracts with yellow lips.
    for (const [n, phase, reach, rise, width, z] of [
        [6, 0.28, 0.165, 0.103, 0.067, -0.005], [5, 0.78, 0.123, 0.151, 0.061, 0.023],
        [3, 0.45, 0.057, 0.154, 0.04, 0.052]
    ]) {
        for (let i = 0; i < n; i++) {
            const a = phase + i*2*PI/n, r = reach*(1 + 0.08*cos(3*a));
            const h = rise*(0.92 + 0.12*sin(a*4));
            blade(g, offset(heart, a, 0.005, 0, z), a, [
                [r*0.29, h*0.29, 0, width*0.52, garnet],
                [r*0.63, h*0.52, 0.008, width, red],
                [r*0.89, h*0.677, 0.016, width*0.67, mix(red, orange, 0.6)]
            ], [r, h, 0.023, cream], orange, 0.83);
        }
    }
    for (const a of [0.14, 2.24, 4.33]) {
        stalk(g, 4, offset(heart, a, 0.005, 0, 0.039), [
            [offset(heart, a, 0.007, 0, 0.129), 0.014, orange],
            [offset(heart, a, 0.014, 0, 0.203), 0.011, honey]
        ], offset(heart, a, 0.011, 0, 0.217 + 0.008*cos(a)), cream);
    }
    for (const [a, root] of [[-2.82, [0.002, 0.009, 0.304]], [-0.74, [-0.01, 0.012, 0.249]]]) {
        const at = (r, h) => offset(root, a, r, 0, h);
        stalk(g, 5, at(0, 0), [[at(0.036, 0.011), 0.019, fern],
            [at(0.098, 0.037), 0.012, kiwi], [at(0.141, 0.082), 0.013, pine]], at(0.148, 0.094), pine);
        stalk(g, 5, at(0.123, 0.064), [[at(0.146, 0.093), 0.031, garnet],
            [at(0.156, 0.137), 0.026, red]], at(0.159, 0.169), honey);
    }
}

function litter(g) {
    const toast = [131, 55, 22], copper = [194, 89, 21], leaf = [82, 123, 37];
    const fallen = (x, y, angle, rows, tip, color, roll) =>
        blade(g, [x,y,-0.004], angle, rows, tip, color, roll, true);
    fallen(-0.071, -0.062, 2.17, [
        [0.022, 0.011, 0.001, 0.004, toast], [0.039, 0.012, 0.002, 0.006, copper],
        [0.064, 0.021, -0.003, 0.047, copper], [0.092, 0.016, 0.007, 0.038, toast],
        [0.12, 0.022, 0.013, 0.043, copper], [0.163, 0.032, 0.027, 0.018, honey]
    ], [0.174, 0.064, 0.036, cream], cream, 1.43);
    fallen(0.014, 0.039, -0.59, [
        [0.015, 0.011, 0, 0.004, pine], [0.039, 0.018, -0.007, 0.005, fern],
        [0.063, 0.024, -0.01, 0.033, fern],
        [0.116, 0.028, -0.015, 0.053, leaf], [0.148, 0.018, -0.004, 0.045, leaf],
        [0.177, 0.032, 0.016, 0.024, kiwi]
    ], [0.197, 0.055, 0.039, honey], kiwi, -1.04);
    fallen(-0.091, -0.079, -0.738, [
        [0.019, 0.009, 0.007, 0.004, toast], [0.035, 0.017, 0.011, 0.006, toast],
        [0.054, 0.025, 0.012, 0.035, garnet], [0.086, 0.03, 0.017, 0.044, red],
        [0.114, 0.028, 0.018, 0.032, copper], [0.157, 0.023, 0.036, 0.016, toast]
    ], [0.174, 0.053, 0.046, red], honey, 1.29);
    fallen(0.119, 0.091, 2.63, [
        [0.026, 0.01, -0.002, 0.004, toast], [0.042, 0.02, -0.006, 0.029, toast],
        [0.074, 0.031, 0, 0.034, copper], [0.104, 0.023, 0.01, 0.027, copper],
        [0.127, 0.019, 0.014, 0.018, honey]
    ], [0.142, 0.036, 0.032, cream], cream, 1.62);
}

// A cap is a single folded surface, from the pointed underside of the
// gills to its drooping scalloped edge and back up to the crown.
function fungi(g) {
    const {point, points, solid, lathe} = g;
    const lagoon = [9, 104, 119], jade = [11, 168, 132], mint = [96, 245, 188], lime = [211, 248, 83];
    function mushroom(x, y, dx, dy, h, r, sides, turn) {
        const p = (t, z) => [x + dx*t, y + dy*t, z];
        stalk(g, 5, p(0, -0.018), [
            [p(0, -0.009), r*0.235, lagoon],
            [p(0.23, h*0.41), r*0.134, mint],
            [p(1, h - 0.71*r), r*0.151, cream]
        ], p(1, h - 0.32*r), lagoon);
        const center = p(1, h);
        const cap = (size, height, a, i) => {
            const t = a + turn, flute = cos(3*t) + 0.44*sin(5*t);
            const reach = size*r*(1 + 0.067*flute);
            const curl = 0.168*sin(t + turn*2) + 0.072*flute + (i % 2)*0.038;
            return offset(center, t, reach, 0, r*(height + size*curl));
        };
        const rows = [
            [0.19, -0.803, lagoon, jade],
            [0.74, -0.601, lagoon, cream],
            [1, -0.658, mint, lime],
            [0.955, -0.556, lagoon, jade],
            [0.668, -0.247, jade, lime],
            [0.316, -0.046, lime, cream]
        ];
        const rings = rows.map(([size, height, a, b], k) => lathe(sides, (t, i) => {
            const mark = k < 3 ? i % 2 : 0.49 + 0.31*sin(3*t + turn) + 0.19*cos(5*t + k);
            return point(cap(size, height, t, i), mix(a, b, mark));
        }));
        solid(point(p(1, h - r*0.87), lagoon), rings, point(center, lime));
        for (let i = 0; i < sides; i += sides === 8 ? 3 : 2) {
            const j = i % 6 === 2 ? 5 : 4;
            const at = points[rings[j][i]], a = 2*PI*i/sides + turn;
            const size = r*(0.142 + 0.053*cos(3*a + 2*turn));
            const paint = (i % 4) ? honey : lagoon;
            const spot = lathe(4, t => point(offset(at, a, size*cos(t), size*sin(t)*1.09,
                size*(0.118 - (j === 4 ? 0.66 : 0.38)*cos(t))), paint));
            solid(point(offset(at, a, 0, 0, -size), jade), [spot],
                point(offset(at, a, 0, 0, 0.34*size), (i % 4) ? cream : mint));
        }
    }
    mushroom(-0.041, 0.027, -0.034, 0.019, 0.494, 0.139, 14, 0.31);
    mushroom(0.053, 0.019, 0.049, -0.022, 0.36, 0.114, 10, 2.61);
    mushroom(-0.013, -0.086, -0.017, -0.038, 0.247, 0.085, 8, 1.13);
}

function geode({point, points, lathe, solid}) {
    const violet = [62, 35, 102], plum = [103, 57, 127], lapis = [38, 63, 168];
    const sky = [43, 192, 253], lilac = [157, 104, 238], rose = [251, 89, 162], ice = [187, 238, 255];
    function basalt(r, h, color) {
        return lathe(14, (a, i) => {
            const size = r*(0.95 + 0.106*sin(3*a) + 0.053*cos(4*a) + 0.078*sin(6*a));
            const z = h*(0.96 + 0.28*cos(5*a + h*17) - 0.22*sin(3*a));
            const paint = i % 2 ? mix(color, ink, 0.59) : mix(color, plum, 0.17);
            return point([size*cos(a), size*sin(a)*0.77, z], paint);
        });
    }
    solid(point([0,0,-0.021], ink), [basalt(0.262, -0.009, ink), basalt(0.3, 0.046, violet),
        basalt(0.237, 0.103, plum), basalt(0.095, 0.119, violet)], point([0,0,0.16], ink));

    function crystal(x, y, dx, dy, h, r, sides, turn, flash) {
        const center = t => [x + dx*t, y + dy*t, 0.042 + (h - 0.042)*t];
        const ring = (t, size, a, b) => lathe(sides, s => {
            const k = t + 0.062*cos(2*s + turn) + 0.034*sin(3*s);
            const paint = mix(a, b, 0.46 + 0.31*cos(3*s + turn) + 0.21*sin(turn + s*2));
            return point(offset(center(k), s + turn, size*r, 0, 0), paint);
        });
        const rings = [ring(0, 0.78, violet, lapis), ring(0.253, 1, lapis, sky),
            ring(0.68, 0.974, sky, lilac), ring(0.824, 0.894, rose, ice)];
        solid(point(center(-0.087), ink), rings, point(offset(center(1), turn, r*0.22, 0, 0), ice));
        if (flash !== undefined) {
            // Inlay a tiny four-point glimmer across a long prism facet.
            const q = Math.floor((flash - turn + 2*PI)*sides/(2*PI)) % sides;
            const a = turn + (q + 0.5)*2*PI/sides;
            const anchor = mix(points[rings[1][(q + 1) % sides]], points[rings[2][q]], 0.55);
            const star = lathe(8, (s, i) => {
                const size = r*(i % 2 ? 0.097 : 0.33), dz = 1.94*size*sin(s);
                const [u,v,z] = offset(anchor, a, r*0.035, size*cos(s), dz);
                return point([u + dx*dz/(h - 0.042), v + dy*dz/(h - 0.042), z], ice);
            });
            solid(point(offset(anchor, a, -r*0.125, 0, 0), lilac), [star],
                point(offset(anchor, a, r*0.1, 0, 0), cream));
        }
    }
    crystal(-0.011, 0.048, 0.046, -0.014, 0.54, 0.104, 6, 0.21, 4.71);
    crystal(-0.112, -0.014, -0.081, 0.021, 0.387, 0.077, 6, 0.68, 2.21);
    crystal(0.112, -0.03, 0.081, -0.021, 0.32, 0.079, 5, 0.49, 5.14);
    crystal(0.05, 0.105, 0.126, 0.091, 0.306, 0.071, 5, 1.55);
    crystal(-0.105, 0.066, -0.072, 0.094, 0.241, 0.056, 5, 0.87);
    crystal(-0.036, -0.102, -0.032, -0.076, 0.229, 0.065, 5, 1.64);
    crystal(0.056, -0.115, 0.023, -0.07, 0.175, 0.054, 5, 0.44);

    for (const a of [-2.56, -2.28, -0.71, 0.36, 1.27, 2.66]) {
        const root = [0.18*cos(a), 0.152*sin(a), 0.039];
        const belt = lathe(5, (t, i) => point(offset(root, t, 0.034, 0, 0.059 + 0.012*sin(t + a)),
            i % 2 ? [171, 87, 18] : honey));
        solid(point(root, violet), [belt], point(offset(root, a, 0.013, 0, 0.111 + 0.018*cos(a*5)), cream));
    }
}

accent('jungle_orchid', orchid, [-0.39, 0.22, -0.115]);
accent('leaf_litter', litter, [-0.41, -0.48, -0.147], false, 1.67);
accent('bog_fungi', fungi, [0.36, 0.35, -0.07]);
accent('crystal_cluster', geode, [0.403, -0.36, -0.32], false);
studio([0, 0, 0], 2.19, [0, -1, 0.637]);
C.scene.view_settings.exposure = -1.47;
await ba.session.save({path: params.out + '/grove.blend'});
const shot = await ba.render.frame({path: params.out + '/grove.png'});
return {counts, file: shot.path, problems: await ba.scene.validate({})};
