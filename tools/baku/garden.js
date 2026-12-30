// Wetstone garden. The silhouette comes from the floor plans below. A
// chipped seam divides the stone, and the moss follows a second, higher
// contour. Cushions, lichen and sprouts grow in the local surface frame.
import { start, mesh, publish, studio } from './studio.js';

start();
const { cos, sin, PI } = Math;
const turn = 2 * PI;
const mix = (a, b, t) => a.map((x, i) => x + t * (b[i] - x));
const cross = ([x, y, z], [u, v, w]) => [y*w - z*v, z*u - x*w, x*v - y*u];
const unit = a => a.map(x => x / Math.hypot(...a));
const delta = (a, b) => a.map((v, i) => v - b[i]);
const seam = [18, 33, 47], slate = [53, 88, 95], quartz = [151, 148, 107];
const deep = [14, 54, 44], fern = [44, 95, 36], sun = [137, 164, 52];
const counts = {};

function sculpt(id, draw, location, scale = 1) {
    const points = [], colors = [], faces = [];
    function point(p, c) {
        colors.push(c);
        return points.push(p) - 1;
    }
    function loop(n, f) {
        return Array.from({length:n}, (_, i) => f(i * turn / n, i));
    }
    function solid(foot, rings, top) {
        for (let i = 0; i < rings[0].length; i++) {
            const j = (i + 1) % rings[0].length;
            faces.push([foot, rings[0][j], rings[0][i]]);
            for (let k = 1; k < rings.length; k++) {
                const r = rings[k - 1], s = rings[k];
                faces.push([r[i], r[j], s[i]], [s[i], r[j], s[j]]);
            }
            const last = rings[rings.length - 1];
            faces.push([last[i], last[j], top]);
        }
    }
    draw({point, loop, solid, points});
    const stone = mesh(id, points, faces, colors);
    counts[id] = publish(id, [stone]);
    stone.location = location;
    stone.scale = [scale, scale, scale];
}

function frame(p, x, y) {
    const u = unit(x), w = unit(cross(x, y)), v = cross(w, u);
    return (s, t, d) => p.map((c, i) => c + s*u[i] + t*v[i] + d*w[i]);
}

// A low rosette clinging to the stone. The root and lower ring lie
// inside the stone so the edges curl into it, even on a steep slope.
function mat({point, loop, solid}, at, radius, phase, moss) {
    const n = moss ? 7 : 5;
    const a = moss ? deep : [57, 90, 54];
    const b = moss ? mix(fern, sun, 0.07 + 0.22*cos(phase)) : [102, 128, 51];
    const c = moss ? mix(fern, sun, 0.47 + 0.29*sin(phase)) : [145, 155, 76];
    const rows = moss ? [[-0.39, 0.92, a], [0.032, 1, b], [0.204, 0.65, c]] : [[-0.27, 1, a], [0.059, 0.9, c]];
    const rings = rows.map(([z, width, pigment]) => loop(n, t => {
        const length = width * radius * (1 + 0.117*sin(3*t + phase) + 0.056*cos(5*t));
        const h = z * (moss ? 1 : 0.56) + 0.047*sin(t*2 + phase);
        return point(at(length*cos(t), length*sin(t)*0.83, radius*h), mix(pigment, b, 0.38 + 0.35*sin(t + phase)));
    }));
    solid(point(at(0, 0, -radius*0.62), a), rings, point(at(0, 0, radius*(moss ? 0.30 : 0.117)), c));
}

function shoots({point, loop, solid}, at, reach, phase, count) {
    for (let j = 0; j < count; ++j) {
        const angle = phase + 2.4*j;
        const height = reach * (0.72 + j/count * 0.48);
        const spread = reach * (1 - j/count * 0.52);
        const place = (s, t, z) => at(s*cos(angle) - t*sin(angle), s*sin(angle) + t*cos(angle), z);
        const ring = loop(4, a => {
            const x = sin(a), color = mix(fern, sun, 0.4 + 0.38*x);
            return point(place(0.37*spread - 0.11*height*x, 0.164*reach*cos(a), 0.68*height + 0.09*spread*x), color);
        });
        const tip = mix([118, 177, 52], [198, 205, 91], 0.42 + 0.40*cos(angle));
        solid(point(place(0, 0, -0.18*height), deep), [ring], point(place(spread, 0.07*reach, height), tip));
    }
}

function dew({point, loop, solid}, at, size) {
    const light = [188, 228, 202];
    const row = loop(5, t => point(at(size*cos(t), size*sin(t), size*0.32),
        mix([56, 109, 87], light, 0.46 + 0.39*cos(t))));
    solid(point(at(0, 0, -size*0.37), deep), [row], point(at(-size*0.25, 0, size), [245, 255, 218]));
}

// A quadratic fillet at each corner keeps the flat faces of the outline.
function plan(path, divisions, i) {
    const j = Math.floor(i / divisions), t = (i % divisions) / divisions;
    const corner = path[j], before = path[(j + path.length - 1) % path.length], after = path[(j + 1) % path.length];
    const a = mix(corner, before, 0.25), b = mix(corner, after, 0.25);
    if (t > 0.5) return mix(b, mix(after, corner, 0.25), 2*t - 1);
    return mix(mix(a, corner, 2*t), mix(corner, b, 2*t), 2*t);
}

function boulder(g, path, divisions, height, lean, phase) {
    const {point, points, solid} = g, n = path.length * divisions;
    const rows = Array.from({length:19}, () => []);
    for (let i = 0; i < n; i++) {
        const [x, y] = plan(path, divisions, i);
        const a = turn * i / n;
        const edge = 0.687 + 0.149*cos(a*3 + phase) + 0.094*sin(a*7 - phase);
        const fault = 0.133 + (edge - 0.221)*(0.42 + 0.28*sin(2*a + phase) + 0.12*cos(3*a));
        const chip = (0.5 + 0.5*cos(3*a + phase))**3;
        const flute = 0.087*sin(3*a - phase) + 0.124*sin(5*a + phase) - 0.044*cos(11*a);
        const cleft = Math.max(0, cos(4*a + phase))**12;
        const exposure = 0.44 + 0.23*cos(3*a + phase) + 0.12*sin(6*a) + 0.13*sin(10*a - phase);

        function row(k, h, width, color, strength) {
            const cut = cleft * (0.94 - h) + 0.24*chip;
            const radius = width * (1 + flute*(h - 0.32) - 0.176*cut);
            const u = radius*x + lean[0]*h, v = radius*y + lean[1]*h;
            const tilt = 0.087*sin(a + phase)*h*radius + 0.037*cos(a*3 + phase)*h*radius;
            // Brush marks run up the cliff and spread out over the turf.
            const s = u/height, t = v/height;
            const grain = sin(9*s - 11*t + 2*sin(7*t + 3*h) + phase);
            const patch = 0.28*sin(14*s + 3*sin(4*t) + h*7) + 0.16*cos(17*t - 5*h + phase) + 0.13*grain;
            const vein = 0.5 + 0.5*cos(16*s + 4*t + 11*h + 2*grain);
            const shade = mix(seam, slate, 0.14 + 0.32*vein);
            const mineral = mix(shade, quartz, 0.03 + exposure*0.64 + patch*0.67 - cut*0.21 + vein**3*0.28);
            const moss = mix(deep, sun, 0.56 + patch*0.74 + 0.19*cos((s + t)*18));
            const relief = k < 10 ? 0 : 0.042*patch + 0.016*(vein - 0.5);
            const p = [u, v, height*(h + tilt + relief)];
            rows[k].push(point(p, mix(k < 9 ? mineral : moss, color, strength)));
        }
        const face = 0.954 - edge*0.206 + 0.078*sin(a*2);
        const undercut = 0.5 + 0.5*sin(2*a - phase);
        row(0, 0, 0.89, seam, 0.73);
        row(1, 0.079, 1.02, fern, 0.21*chip);
        row(2, fault - 0.025, 1.011, slate, 0.15);
        row(3, fault, 0.983 - 0.076*chip, seam, 0.14 + 0.85*chip);
        row(4, fault + 0.024, 0.953 + chip*0.016, quartz, 0.57*chip);
        row(5, (fault + edge - 0.072)*0.5, 0.923 - 0.064*cleft, slate, 0.13);
        row(6, edge - 0.096, face + 0.067, deep, 0.38*undercut);
        row(7, edge - 0.047, face + 0.005, deep, 0.32 + 0.38*chip);
        row(8, edge, face + 0.042*undercut, deep, 0.44 + 0.45*undercut);
        row(9, edge*0.891 + 0.127, face + 0.055*undercut, deep, 0.76 - 0.43*chip);
        row(10, edge*0.73 + 0.263, face - 0.011, fern, 0.19);
        row(11, edge*0.52 + 0.46, face*0.932, fern, 0.09);
        row(12, edge*0.28 + 0.688, face*0.85, sun, 0.05);
        row(13, 0.951, face*0.746, fern, 0.09);
        row(14, 0.978, face*0.604, fern, 0.08);
        row(15, 0.986, face*0.477, sun, 0.18);
        row(16, 0.997, face*0.342, fern, 0.15);
        row(17, 0.996, face*0.198, sun, 0.14);
        row(18, 1, face*0.087, fern, 0.15);
    }
    solid(point([0, 0, -height*0.014], seam), rows, point([...lean, height], mix(fern, sun, 0.45)));
    // Anchor small growths on the actual triangle edges instead of
    // scattering floating patches around a guessed ellipsoid.
    function at(row, index) {
        const j = Math.floor(index) % n, r = rows[row], l = (j + 1) % n;
        const p = points[r[j]], next = points[r[l]];
        const slope = k => delta(points[rows[row + 1][k]], points[rows[row - 1][k]]);
        const vertical = mix(slope(j), slope(l), index % 1);
        return frame(mix(p, next, index % 1), delta(next, p), vertical);
    }
    for (let i = 0; i < n; i += 6) {
        const q = i*2.43 + phase, j = i + 1.54 + 1.4*cos(q);
        const size = height*(0.115 + 0.075*(0.5 + 0.5*sin(q)));
        const k = 10 + Math.round(1.94*sin(q + 0.71));
        mat(g, at(k, j), size, q, true);
        mat(g, at(k - 1, j + 0.64), size*0.73, q + 1, true);
        mat(g, at(k - 2, j + 1.04), size*0.47, q + 3, true);
        shoots(g, at(k, j + 1.86), size*0.44, q, 4);
    }
    for (let i = 0; i < n; i += 7) {
        const j = (i + 3) % n;
        const k = 4 + Math.round(1 + sin(phase + j));
        mat(g, at(k, j), 0.053*height, j, false);
        mat(g, at(k, j + 0.42), 0.037*height, j + 1, false);
        mat(g, at(k + 1, j + 0.27), 0.026*height, j + 2, false);
        dew(g, at(13, j), 0.013*height);
        dew(g, at(13, j + 0.27), 0.008*height);
    }
    for (const i of [0.23, 0.48, 0.82]) shoots(g, at(11, i*n), 0.126*height, i*turn, 7);
}

// The shoulder stones stand in crevices at the foot of a boulder. For
// pebbles use the same rounded bevel at a finer physical scale.
function stone({point, loop, solid}, [x, y], width, depth, height, angle, sides, moss) {
    const ring = (size, z, color) => loop(sides, t => {
        const ridge = sides >= 10 ? (0.5 + 0.5*cos(5*t + angle))**3 : 0;
        const r = size*(1 + 0.085*cos(3*t + angle) + 0.08*sin(5*t) - ridge*0.135);
        const u = width*(cos(t)*r + z*0.146), v = depth*sin(t)*r;
        const h = height*z*(1 + 0.12*cos(t) - 0.16*ridge);
        const p = [x + u*cos(angle) - v*sin(angle), y + u*sin(angle) + v*cos(angle), h];
        const pigment = mix(color, z > 0.8 && moss ? fern : slate, 0.17 + 0.17*sin(t*3));
        return point(p, mix(pigment, seam, 0.47*ridge));
    });
    const rings = [ring(0.845, -0.019, seam), ring(1, 0.31, slate), ring(0.94, 0.626, moss ? deep : [103, 120, 116]),
        ring(0.69, 0.89, moss ? [76, 128, 47] : [132, 147, 122])];
    solid(point([x, y, -height*0.032], seam), rings, point([x, y, height], moss ? [144, 175, 69] : [157, 161, 137]));
}

sculpt('boulder_large', g => {
    const plan = [[1.87, 0.52], [0.765, 1.56], [-0.726, 1.37], [-1.67, 0.73],
        [-1.88, -0.437], [-1.08, -1.34], [0.25, -1.59], [1.56, -0.97]];
    boulder(g, plan, 4, 2.54, [-0.48, 0.17], 0.74);
    stone(g, [1.4, -0.39], 0.835, 0.694, 1.54, -0.92, 13, true);
    stone(g, [1.08, -1.11], 0.673, 0.34, 0.52, -0.21, 10, false);
}, [-1.99, 0.72, 0]);

sculpt('boulder_medium', g => {
    const plan = [[1.47, 0.375], [0.66, 1.113], [-0.432, 1.23], [-1.39, 0.624],
        [-1.34, -0.398], [-0.97, -0.865], [0.04, -1.31], [1.12, -0.95]];
    boulder(g, plan, 3, 1.254, [0.245, 0.16], 3.81);
    stone(g, [-0.93, -0.64], 0.71, 0.41, 0.72, -0.79, 13, true);
}, [1.95, 1.46, 0]);

sculpt('boulder_small', g => {
    const plan = [[0.38, 0.26], [0.056, 0.465], [-0.30, 0.314], [-0.437, 0.012],
        [-0.37, -0.24], [-0.09, -0.436], [0.22, -0.39], [0.391, -0.16]];
    boulder(g, plan, 2, 0.553, [-0.064, -0.068], 1.94);
    stone(g, [0.316, 0.18], 0.204, 0.163, 0.32, 1.29, 10, false);
}, [1.37, -1.69, 0], 1.85);

sculpt('pebbles', g => {
    stone(g, [-0.078, 0.019], 0.109, 0.078, 0.088, 0.24, 8, true);
    stone(g, [0.074, -0.024], 0.068, 0.046, 0.058, -0.41, 7, false);
    stone(g, [-0.057, -0.059], 0.047, 0.032, 0.036, -0.53, 6, false);
    stone(g, [0.131, 0.077], 0.035, 0.023, 0.026, 0.17, 5, false);
    stone(g, [0.012, 0.109], 0.026, 0.017, 0.018, -1.22, 5, true);
    shoots(g, frame([0.053, 0.046, 0], [1, 0, 0], [0, 1, 0]), 0.069, 0.27, 5);
}, [-1.34, -2.04, 0], 7);

studio([0, 0, 1.18], 8.86, [0.13, -1, 0.58]);
C.scene.view_settings.exposure = -1.12;
await ba.session.save({path: params.out + '/garden.blend'});
const shot = await ba.render.frame({path: params.out + '/garden.png'});
return {counts, file:shot.path, problems:await ba.scene.validate({})};
