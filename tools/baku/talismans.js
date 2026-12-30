// Dream orbs. Each carries one of five signs, repeated on three sides so
// its shape as well as its color can be read while it spins.
import { start, mesh, publish, studio } from './studio.js';

start();
const { PI, sin, cos, exp } = Math;
const circle = (n, f) => Array.from({length: n}, (_, i) => f(i * 2 * PI / n, i));
const blend = (a, b, t) => a.map((v, i) => v + (b[i] - v) * t);
const rgb = c => typeof c === 'number' ? [c >> 16, (c >> 8) & 255, c & 255] : c;

// Shadows, jewel, reflected light, glow.
const palettes = {
    green:  [0x012e47, 0x00c365, 0x42f935, 0xedff84],
    blue:   [0x211370, 0x094aff, 0x00aaff, 0x70faff],
    purple: [0x291268, 0x8a22ed, 0xcc4eff, 0xfca5ff],
    red:    [0x680c38, 0xfa0534, 0xff3213, 0xffad45],
    yellow: [0xb93c03, 0xffc802, 0xffed00, 0xffffa9],
};

function orb(name, palette) {
    const points = [], faces = [], colors = [];
    const [shadow, jewel, light, glow] = palette.map(rgb);
    const brass = 0xd56717, gold = 0xffcc3d, warm = 0xfff3aa, shine = 0xfffefa;
    const curl = a => 0.18 * sin(3 * a + 0.4) - 0.06 * cos(6 * a + 0.2);
    const paint = (a, b) => {
        // Colored wisps winding from horizon to horizon. A brighter wash
        // behind each sign and a return of the same light along the belly.
        const wave = b - curl(a);
        const core = exp(-6 * b * b - 1.7 * (1 - cos(3 * a)));
        const edge = exp(-34 * (wave + 0.56) ** 2);
        const t = 0.61 + 0.19 * sin(wave * 7) + 0.09 * cos(3 * a - b * 3) + 0.31 * core;
        const base = t < 0.55 ? blend(shadow, jewel, t / 0.55) : blend(jewel, light, (t - 0.55) / 0.55);
        const gleam = exp(-15 * (b - 0.61) ** 2 - 2.6 * (1 - cos(3 * a + 1.12)));
        return blend(base, glow, 0.72 * core + 0.8 * edge + 0.88 * gleam);
    };
    function point(a, b, lift, color) {
        const r = 0.1 * (1 + lift);
        colors.push(rgb(color));
        return points.push([r * sin(a) * cos(b), -r * cos(a) * cos(b), 0.104 + r * sin(b)]) - 1;
    }
    function band(before, after, closed = true) {
        for (let i = 0; i < before.length - (closed ? 0 : 1); ++i) {
            const j = (i + 1) % before.length;
            faces.push([before[i], before[j], after[j]], [before[i], after[j], after[i]]);
        }
    }
    function cap(border, center) {
        for (let i = 0; i < border.length; ++i)
            faces.push([border[i], border[(i + 1) % border.length], center]);
    }
    let last;
    for (let i = 1; i < 12; ++i) {
        // Bend the sphere's parallels to follow the painted wisps.
        const latitude = (i - 6) * PI / 12;
        const row = circle(24, a => {
            const b = latitude + 0.82 * curl(a) * cos(latitude);
            return point(a, b, 0, paint(a, b));
        });
        if (last) band(last, row);
        else cap(row.slice().reverse(), point(0, -PI / 2, 0, jewel));
        last = row;
    }
    cap(last, point(0, PI / 2, 0, glow));

    // Slender scalloped gold leaf around each pole. The color runs from
    // aged copper at the lip to warm shell where the bevel catches light.
    for (const pole of [-1, 1]) {
        let lower;
        for (const [s, lift, c] of [[-1, -0.002, 0x89293c], [0.18, 0.027, warm], [1, -0.001, brass]]) {
            const upper = circle(30, a => {
                const lobe = cos(3 * a);
                const mid = pole * (0.805 + 0.173 * lobe) + 0.096 * sin(3 * a);
                const b = mid + s * (0.047 - 0.017 * lobe);
                return point(a, b, lift, blend(rgb(c), rgb(gold), 0.19 + 0.17 * cos(a * 9)));
            });
            if (lower) band(lower, upper);
            lower = upper;
        }
    }

    // A calligraphic stroke is two bevels following a hand-drawn curve.
    // Each station gives longitude, latitude and brush radius in radians.
    function stroke(a, path, inks) {
        let previous;
        path.forEach(([x, y, width], i) => {
            const p = path[Math.max(i - 1, 0)], q = path[Math.min(i + 1, path.length - 1)];
            const dx = q[0] - p[0], dy = q[1] - p[1];
            const w = width / Math.hypot(dx, dy);
            const row = [
                point(a + x - w * dy, y + w * dx, 0.005, inks[0]),
                point(a + x, y, 0.024, inks[1]),
                point(a + x + w * dy, y - w * dx, 0.005, inks[2]),
            ];
            if (previous) band(previous, row, false);
            previous = row;
        });
    }
    function star(a, b, r, edge, lift = 0.002) {
        const outline = circle(8, (angle, i) => {
            const length = i % 2 ? 0.28 : 1;
            return point(a + r * length * cos(angle) / cos(b), b + r * length * sin(angle), lift, edge);
        });
        cap(outline, point(a, b, lift + 0.015, shine));
    }
    const flame = [brass, warm, shine], glint = [light, shine, glow];
    for (const a of [0, 2 * PI / 3, -2 * PI / 3]) {
        // The constellations on either side of the central sign.
        stroke(a, [[-0.81, 0.37, 0.009], [-0.68, 0.51, 0.044], [-0.51, 0.62, 0.051],
            [-0.35, 0.68, 0.034], [-0.23, 0.70, 0.005]], glint);
        star(a - 0.75, 0.39, 0.095, glow, 0.016);
        star(a + 0.62, -0.32, 0.084, glow);
        star(a + 0.69, 0.31, 0.031, warm);
        star(a - 0.64, -0.18, 0.025, warm);
        star(a + PI / 3, 0, 0.125, gold);
        if (name === 'green') {
            // The seedling.
            stroke(a, [[-0.086, -0.43, 0.011], [-0.05, -0.27, 0.038], [0, -0.12, 0.052],
                [0.046, 0.062, 0.113], [0.129, 0.21, 0.138], [0.25, 0.31, 0.097],
                [0.39, 0.405, 0.007]], flame);
            stroke(a, [[0.006, -0.163, 0.01], [-0.092, -0.12, 0.077], [-0.18, -0.056, 0.12],
                [-0.276, 0.033, 0.093], [-0.383, 0.136, 0.006]], flame);
            star(a - 0.163, 0.276, 0.093, warm);
        } else if (name === 'blue') {
            // A curling wave, crested with a single drop.
            stroke(a, [[0.41, -0.19, 0.004], [0.26, -0.271, 0.057], [0.061, -0.289, 0.103],
                [-0.111, -0.242, 0.113], [-0.243, -0.093, 0.123], [-0.259, 0.081, 0.102],
                [-0.172, 0.237, 0.087], [-0.02, 0.29, 0.075], [0.125, 0.216, 0.087],
                [0.15, 0.092, 0.07], [0.073, 0.016, 0.045], [-0.043, 0.042, 0.008]], flame);
            star(a + 0.336, 0.266, 0.093, warm);
        } else if (name === 'purple') {
            // A waning moon.
            stroke(a, [[0.269, -0.26, 0.006], [0.142, -0.317, 0.052], [-0.037, -0.304, 0.102],
                [-0.189, -0.21, 0.123], [-0.266, -0.053, 0.139], [-0.253, 0.126, 0.121],
                [-0.159, 0.273, 0.094], [-0.024, 0.374, 0.051], [0.123, 0.401, 0.006]], flame);
            star(a + 0.134, 0.054, 0.194, warm);
        } else if (name === 'red') {
            // A coal and a pair of curling tongues.
            stroke(a, [[0, -0.369, 0.008], [-0.114, -0.262, 0.094], [-0.174, -0.117, 0.117],
                [-0.115, 0.039, 0.112], [0.015, 0.186, 0.083], [0.062, 0.308, 0.049],
                [0.043, 0.46, 0.007]], flame);
            stroke(a, [[0.07, -0.34, 0.007], [0.172, -0.241, 0.074], [0.225, -0.112, 0.109],
                [0.206, 0.044, 0.056], [0.268, 0.186, 0.01]], flame);
            star(a - 0.267, 0.226, 0.09, warm);
        } else {
            // A sun with an amber heart.
            const rays = circle(16, (u, i) => {
                const r = i % 2 ? 0.16 : i % 4 ? 0.31 : 0.45;
                return point(a + r * cos(u), r * sin(u), 0.012, i % 2 ? 0xe86b10 : 0xffcc38);
            });
            const rim = circle(16, u => point(a + 0.108 * cos(u), 0.108 * sin(u), 0.036, shine));
            band(rays, rim);
            cap(rim, point(a, 0, 0.048, 0xff8009));
        }
    }
    return mesh('Dream • ' + name, points, faces, colors);
}

const counts = {};
for (const [name, x, z] of [['green', -2.25, 1], ['blue', 0, 1], ['purple', 2.25, 1],
    ['red', -1.125, -1], ['yellow', 1.125, -1]]) {
    const object = orb(name, palettes[name]);
    counts[name] = publish('orb_' + name, [object]);
    object.scale = [10, 10, 10];
    object.location = [x, 0, z - 1.04];
}
studio([0, 0, 0], 7.04, [0, -1, 0.04]);
C.scene.view_settings.exposure = -1.1;
await ba.session.save({path: params.out + '/talismans.blend'});
const shot = await ba.render.frame({path: params.out + '/talismans.png'});
return {counts, file: shot.path, problems: await ba.scene.validate({})};
