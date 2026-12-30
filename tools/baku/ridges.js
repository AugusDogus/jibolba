// Two mountain pines, one with its boughs combed by the wind and one
// bowed under fresh powder. Distances and canopy profiles are in metres.
import { start, mesh, publish, studio } from './studio.js';

start();
const { sin, cos, PI, hypot } = Math;
const mix = (a, b, t) => a.map((x, i) => x + (b[i] - x)*t);
const step = (p, x, y, z) => [p[0]+x, p[1]+y, p[2]+z];

// Plan each branch by its collar height, end point and half-width.
// Different silhouettes from the sides matter just as much as the front.
const ridge = {
    spine: z => [0.352*sin(z*0.54) - 0.022*z*z, -0.092*z + 0.22*sin(z*0.71), z],
    bark: [[44, 27, 57], [188, 102, 69]],
    needles: [[12, 29, 62], [18, 90, 122], [81, 192, 204]],
    powder: [[69, 95, 159], [142, 182, 218], [232, 247, 255]],
    limbs: [
        [2.82, -3.21, -0.98, 1.68, 0.96], [3.07, -0.86, 2.47, 2.33, 0.91],
        [3.41, 2.68, -0.29, 2.12, 0.93], [3.61, -0.29, -3.19, 2.04, 1.12],
        [3.95, -2.94, 1.36, 3.24, 0.96], [4.47, -2.88, -1.94, 3.24, 1.08],
        [4.74, 1.96, 1.31, 3.51, 0.86], [4.99, 1.13, -2.19, 3.78, 0.84],
        [5.18, -1.12, 2.06, 4.24, 0.85], [5.34, -3.55, -0.38, 4.24, 0.89],
        [5.82, -1.14, -2.63, 4.85, 0.83], [6.06, 0.75, 0.63, 5.21, 0.65],
        [6.21, -2.71, 1.09, 5.72, 0.8],
        [6.57, -3.79, -0.99, 6.62, 0.87, 'fan'],
        [6.86, -0.44, -2.13, 5.77, 0.76], [7.29, -1.74, 0.98, 6.73, 0.65],
        [7.62, 0.02, -0.58, 6.31, 0.54], [7.79, -2.91, -1.86, 6.93, 0.73],
        [8.02, -3.43, 0.03, 7.68, 0.69], [8.37, -1.32, -1.74, 7.47, 0.46],
        [8.62, -1.53, 0.54, 8.04, 0.53], [8.91, -3.18, -0.98, 8.28, 0.57],
        [9.34, -1.56, -1.2, 8.65, 0.37], [9.51, -2.6, 0.09, 9.01, 0.47],
        [9.88, -3.26, -0.92, 9.72, 0.38, 'fan'],
        [9.75, -2.29, -1.33, 9.22, 0.37],
        [8.85, -1.01, -0.66, 8.01, 0.486]
    ]
};

const dell = {
    spine: z => [-0.162*z - 0.286*sin(0.63*z) + 0.013*z*z, -0.26*sin(z*0.42) - 0.026*z, z],
    bark: [[39, 26, 59], [156, 91, 106]],
    needles: [[20, 31, 59], [30, 102, 98], [135, 188, 154]],
    powder: [[87, 79, 148], [149, 153, 206], [254, 242, 232]],
    limbs: [
        [2.66, -2.98, -1.67, 0.73, 1.06], [2.94, 0.33, -3.06, 0.68, 1.13],
        [2.52, 2.13, -1.14, 0.88, 0.95], [2.87, 1.74, 1.47, 0.95, 1.12],
        [2.62, -1.19, 2.42, 0.77, 1.16], [2.83, -3.42, 0.96, 0.91, 1.08],
        [3.89, -1.55, -2.93, 2.14, 1.39], [4.03, 1.88, -2.01, 2.21, 1.14],
        [4.17, 2.55, 0.57, 2.65, 1.19], [4.25, 0.14, 2.32, 2.33, 1.25],
        [3.98, -2.93, 1.6, 2.21, 1.12], [4.47, -3.58, -0.74, 2.62, 1.31],
        [5.62, -2.86, -1.92, 3.86, 1.04], [5.77, -0.37, -2.75, 4.08, 1.16],
        [5.47, 1.92, -0.79, 3.63, 1.12], [5.76, 1.16, 1.66, 4.51, 1.07],
        [5.44, -1.48, 1.61, 3.66, 1.09], [6.13, -2.83, 0.34, 4.62, 0.91],
        [6.81, -1.66, -1.98, 5.44, 1.04], [7.07, 1.63, -1.25, 5.76, 0.86],
        [6.88, 0.51, 1.46, 5.46, 0.94], [7.11, -2.09, 1.12, 5.87, 0.91],
        [7.98, -1.74, -0.27, 6.51, 0.76], [8.19, 0.16, -1.23, 6.91, 0.68],
        [8.03, 0.87, 0.64, 6.67, 0.72], [8.25, -0.78, 1.31, 7.12, 0.65],
        [8.97, -1.03, -0.64, 7.91, 0.59], [9.08, 0.56, 0.12, 8.42, 0.48],
        [9.23, -0.93, 0.66, 8.58, 0.43]
    ]
};

function model(id, profile) {
    const positions = [], colors = [], faces = [];
    const {spine, bark, needles, powder} = profile;
    const wind = profile === ridge;
    function paint(p, c) {
        colors.push(c);
        return positions.push(p) - 1;
    }
    function loop(n, draw) {
        return Array.from({length: n}, (_, i) => draw(2*PI*i/n, i));
    }
    function solid(foot, rows, tip) {
        const start = rows[0], end = rows[rows.length - 1];
        for (let j = 0; j < start.length; j++) {
            const l = (j + 1) % start.length;
            faces.push([foot, start[l], start[j]]);
            for (let i = 1; i < rows.length; i++) {
                const a = rows[i - 1], b = rows[i];
                faces.push([a[j], a[l], b[j]], [b[j], a[l], b[l]]);
            }
            faces.push([end[j], end[l], tip]);
        }
    }

    // Twisted grain thickens at ground level. A strip of the outer bark
    // is paler on the side that collects frost.
    const trunk = [[0, 0.718], [0.37, 0.456], [1.36, 0.37], [2.41, 0.344],
        [3.33, 0.311], [4.77, 0.269], [6.16, 0.237], [7.71, 0.18],
        [8.46, 0.139], [9.17, 0.108], wind ? [9.95, 0.049] : [9.55, 0.097]];
    const barkRings = trunk.map(([z, width]) => loop(14, (a, i) => {
        const rib = i % 2 ? 1 : -1, twist = a + 0.168*z + 0.153*sin(z);
        const contour = 0.11*cos(a*3 - 0.6*z) + (z < 1 ? 0.244 : 0.154)*rib;
        const r = width*(1+contour), p = step(spine(z), r*cos(twist), r*sin(twist), 0);
        const streak = 0.52 + 0.376*rib + 0.19*sin(0.7*z + 3*a);
        const frost = Math.max(0, cos(a + 1.8))**6 * (0.345 + 0.24*cos(z + a));
        return paint(p, mix(mix(...bark, streak), powder[1], frost));
    }));
    solid(paint([0,0,-0.012], bark[0]), barkRings, paint(spine(wind ? 10.04 : 9.67), bark[1]));

    function branch([z, x, y, h, width, kind], index) {
        const base = spine(z), dx = x - base[0], dy = y - base[1];
        const length = hypot(dx, dy), phase = 2.41*index + z;
        const fan = kind === 'fan';
        const bow = (fan ? -0.159 : 0.115 + 0.054*sin(phase))*length;
        const roll = 0.11*cos(2*phase);
        function arch(u, v, w) {
            const t = (v + 0.204*u*u*cos(phase))*width/length;
            const rise = (h-z)*u + bow*sin(PI*u) + (w + roll*v)*width;
            return step(base, u*dx - t*dy, u*dy + t*dx, rise);
        }
        if (z < 5 || fan) {
            const limb = [0.04, 0.39].map(u => loop(4, a => {
                const size = (fan ? 0.18 : 0.134)*(1-u);
                return paint(arch(u, size*cos(a), size*sin(a) - 0.106), mix(...bark, 0.42 + 0.35*sin(a)));
            }));
            solid(paint(base, bark[0]), limb, paint(arch(0.77, 0, -0.152), bark[0]));
        }

        // Feathered ends form a serrated outline underneath the blanket.
        const bands = fan ? 4 : 2;
        for (let k = -bands; k <= bands; k++) {
            const s = k/bands, wav = phase + k*2.14;
            const reach = 1.031 - 0.183*Math.abs(s) + 0.068*cos(wav);
            const side = s*(fan ? 1.23 : 1.054) + 0.066*sin(wav);
            const pitch = 0.223 - 0.162*s*s;
            const tint = mix(needles[1], needles[2], 0.47 + 0.145*z/10 + 0.37*cos(wav*1.71));
            const leaf = [0.33, 0.693].map(t => loop(4, a => {
                const spread = cos(a)*(fan ? 0.313 : 0.412);
                const u = t*reach - 0.168*s*spread, v = t*side + spread;
                const w = t*pitch + 0.231*sin(a) - 0.069 - 0.067*s*s;
                const light = 0.4 + 0.39*sin(a) + 0.21*t + 0.175*cos(a);
                const stripe = mix(needles[1], tint, 0.31 + 0.26*cos(wav + a*2));
                return paint(arch(u,v,w), mix(needles[0], stripe, light));
            }));
            const tip = pitch - 0.206 - 0.258*s*s + 0.155*sin(wav*2) + (fan ? 0.24 : 0);
            solid(paint(arch(0.041, s*0.042, 0), needles[0]), leaf, paint(arch(reach,side,tip), tint));
        }

        // A seam of reflected blue curves around the lip. Narrow shelves of
        // snow on the sheltered side break up the shape on the larger fans.
        function drift(start, end, shift, span, rise, sides, sections) {
            const rows = sections.map(([t, size]) => loop(sides, (a, i) => {
                const q = sin(a), u = start + (end-start)*(t + 0.024*sin(i + 8*t + phase));
                const shoulder = 1 + 0.119*cos(11*t + phase + a);
                const v = shift + size*span*cos(a)*shoulder;
                const crest = size*(0.456*q - 0.208*cos(a)**2) + 0.055*sin(phase + t*4);
                const w = rise + span*crest - 0.188*Math.max(0,t-0.6);
                const blush = 0.086*cos(phase*3 + t*8 + i*4) - 0.075*t;
                const c = q < 0 ? mix(powder[1], powder[0], -q + blush)
                    : mix(powder[1], powder[2], Math.min(1, 1.062*q + blush));
                return paint(arch(u,v,w), c);
            }));
            solid(paint(arch(start, shift*0.6, rise-0.18), powder[0]), rows,
                paint(arch(end, shift + 0.04*cos(phase), rise-0.16), powder[1]));
        }
        const size = (wind ? 0.794 : 1.042) + 0.111*cos(phase*2.21);
        drift(0.02, (fan ? 0.81 : 0.871) + 0.044*sin(2.1*phase), 0.072*cos(phase), size, wind ? 0.34 : 0.418, 7,
            [[0.182,0.56], [0.449,1], [0.714,0.86], [0.89,0.52]]);
        if ((wind && (index%2 === 0 || fan)) || (!wind && index%4 === 0)) {
            const bank = sin(phase) > 0 ? 1 : -1;
            drift(0.216, 0.779, bank*size*0.74, 0.518, 0.263, 6, [[0.228,0.81], [0.692,1]]);
        }
    }
    profile.limbs.forEach(branch);

    // Crown shoots and broken branches share the same pointed profile.
    function shard(foot, end, width, shadow, light) {
        const mid = mix(foot, end, 0.45);
        const [dx, dy, dz] = end.map((x,i) => x - foot[i]);
        const run = hypot(dx, dy), length = hypot(run, dz);
        // The plane of each ring faces the tip, including drooping shoots.
        const band = loop(5, a => {
            const u = width*cos(a), v = width*sin(a)/length;
            const x = (-dy*u - dx*v*dz)/run, y = (dx*u - dy*v*dz)/run;
            return paint(step(mid, x, y, v*run), mix(shadow, light, 0.37+0.3*cos(a)));
        });
        solid(paint(foot, shadow), [band], paint(end, light));
    }
    if (wind) {
        // Snow blown against the root on one side tapers away between ribs.
        const boot = [[0, 0.96, 0], [0.082, 1.04, 0.23], [0.208, 0.79, 0.65],
            [0.428, 0.583, 0.83], [0.61, 0.43, 0.71]].map(([h, radius, level]) =>
            loop(14, a => {
                const load = 0.56 + 0.39*cos(a + 1.94) + 0.107*cos(3*a);
                const z = h*(0.366 + 0.941*load), r = radius*(0.669 + 0.339*load + 0.086*sin(5*a));
                const p = step(spine(z), r*cos(a), r*sin(a), 0);
                return paint(p, mix(powder[0], powder[2], level + 0.115*cos(a*4)));
            }));
        solid(paint([0,0,-0.011], powder[0]), boot, paint(spine(0.847), powder[1]));
        for (const a of [-2.15, -0.66, 0.47, 2.8]) {
            const root = spine(9.63);
            const top = step(root, 0.353*cos(a)-0.17, 0.356*sin(a), 0.275 + 0.16*sin(a - 2));
            shard(root, top, 0.157, needles[0], needles[2]);
            shard(mix(root, top, 0.3), step(top, 0, 0, 0.105), 0.117, powder[0], powder[2]);
        }
        for (const z of [2.27, 4.09, 6.59]) {
            const trunk = spine(z);
            const tip = step(trunk, 0.672, -0.323, 0.42);
            const elbow = mix(trunk, tip, 0.63);
            shard(trunk, tip, 0.153, ...bark);
            shard(elbow, step(elbow, 0.067, -0.14, 0.24), 0.081, bark[0], powder[1]);
        }
    } else {
        // Short shoots grow around the exposed heartwood of a broken leader.
        const heart = [211, 128, 73], stem = spine(9.38);
        shard(stem, step(stem, -0.188, -0.017, 0.769), 0.092, bark[1], heart);
        shard(stem, step(stem, 0.184, 0.083, 0.46), 0.076, bark[0], heart);
        shard(stem, step(stem, -0.136, 0.137, 0.477), 0.061, bark[0], heart);
        for (let i = 0; i < 3; i++) {
            const a = i*2*PI/3 - 0.78;
            const tuft = step(spine(8.79), 0.422*cos(a), 0.422*sin(a), 0.842 - i*0.097);
            shard(spine(8.79), tuft, 0.166, needles[0], needles[2]);
            for (let j = 0; j < 6; j++) {
                const b = j*PI/3, r = 0.29 + 0.056*cos(b+a);
                const foot = mix(spine(8.79), tuft, 0.21 + 0.03*j);
                const tip = step(tuft, r*cos(b), r*sin(b), 0.34*cos(b-a) - 0.43);
                shard(foot, tip, 0.111, needles[1], j%2 ? powder[1] : needles[2]);
            }
            shard(mix(spine(8.79), tuft, 0.31), step(tuft, 0.091*cos(a), 0.091*sin(a), 0.114),
                0.278, powder[0], powder[2]);
        }
    }
    const tree = mesh(id, positions, faces, colors);
    const count = publish(id, [tree]);
    tree.location = [wind ? -3.49 : 4.36, 0, 0];
    return count;
}

const counts = { pine_snow_lean: model('pine_snow_lean', ridge), pine_snow_full: model('pine_snow_full', dell) };
studio([0, 0, 5.12], 17.72, [0.127, -1, 0.168]);
C.scene.cycles.device = 'CPU';
C.scene.view_settings.exposure = -1.19;
await ba.session.save({path: params.out + '/ridges.blend'});
const shot = await ba.render.frame({path: params.out + '/ridges.png'});
return {counts, file: shot.path, problems: await ba.scene.validate({})};
