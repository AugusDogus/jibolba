// Four collectible plumes. A swept, folded pair of vanes keeps the feather legible as it spins.
// The notches cut right through both sides. The chevrons follow the curl of each barb.
import { start, mesh, publish, studio } from './studio.js';

const plumes = [
    // Wingspan, bow and colors from root to tip, edge color, tip taper and bright barbs.
    ['ember',  0.193, 0.268, [0x82163f, 0xed2722, 0xff5d15, 0xff9c12, 0xffdb59, 0xfff7c8], 0xffde6a, 0.65, [3, 6]],
    ['blue',   0.211, 0.270, [0x271867, 0x4125be, 0x1060fc, 0x00c5ff, 0x65f7ff, 0xf4ffef], 0x83ffed, 0.78, [2, 5]],
    ['violet', 0.210, 0.267, [0x330d68, 0x6420ca, 0x9a2af6, 0xe050ff, 0xff9cec, 0xfff1ef], 0xffb1fd, 0.52, [4, 5]],
    ['gold',   0.425, 0.453, [0x9a3420, 0xed7404, 0xffbc06, 0xffdc05, 0xfffb66, 0xfffedd], 0xfffda9, 0.63, [2, 6]],
];

const rgb = n => [n >> 16, n >> 8 & 255, n & 255];
const mix = (a, b, t) => a.map((x, i) => x + (b[i] - x) * t);
const ink = rgb(0x230f48), sun = rgb(0xfff5ae);

function plume(name, width, bow, palette, flash, taper, streaks) {
    const points = [], colors = [], faces = [];
    const pigments = palette.map(rgb), edge = rgb(flash);
    function paint(t) {
        const k = Math.min(5, Math.max(0, (t - 0.19) * 6.55));
        const i = Math.min(4, Math.floor(k));
        return mix(pigments[i], pigments[i + 1], k - i);
    }
    function point(t, side, depth, color) {
        const bend = Math.sin(Math.PI * t);
        const a = -0.99 + 1.69 * t, c = Math.cos(a), s = Math.sin(a);
        points.push([
            width * (0.31 * t * t - 0.42 * bend + side * c - depth * s),
            bow * (0.60 * bend - 0.07 * t + side * s + depth * c),
            t,
        ]);
        colors.push(color.map(Math.round));
        return points.length - 1;
    }
    // Join horizontal rings in counterclockwise order, also allowing a single point for either cap.
    function join(a, b) {
        for (let i = 0; i < Math.max(a.length, b.length); i++) {
            const j = i + 1;
            if (a.length > 1) faces.push([a[i], a[j % a.length], b[j % b.length]]);
            if (b.length > 1) faces.push([a[i % a.length], b[j % b.length], b[i]]);
        }
    }

    for (const side of [-1, 1]) {
        let prev = [point(0.162, 0, 0, pigments[0])];
        function row(t, reach, shade) {
            const ring = [];
            // Lenticular section, beveled to a fine edge where front and back meet.
            for (const [u, face] of [[0, 0], [0.24, -1], [0.78, -1], [1, 0], [0.78, 1], [0.24, 1]]) {
                const r = u === 0.24 ? u : u * reach;
                const z = t + 0.101 * r * (1 - t ** 4);
                const fullness = Math.sin(Math.PI * (z - 0.162) / 0.838) ** taper;
                const x = side * r * fullness * (0.42 + 0.16 * z + 0.062 * side);
                const y = fullness * (0.19 * r * r + face * (0.073 - 0.05 * r));
                let color = paint(t + 0.045 * r + 0.023 * side);
                if (u === 0) color = mix(color, ink, 0.61);
                if (u === 0.24) color = mix(color, pigments[1], 0.17);
                if (u === 0.78 && shade > 0.45) color = mix(color, sun, 0.88);
                if (u === 1) color = mix(color, edge, 0.38);
                color = shade < 0 ? mix(color, ink, -shade) : mix(color, edge, shade);
                ring.push(point(z, x, y, color));
            }
            if (side < 0) ring.reverse();
            join(prev, ring);
            prev = ring;
        }
        row(0.186, 0.69, 0.07);
        // Separate rhythms on the two sides keep a turned feather from looking serrated.
        const cuts = side < 0 ? [0.83, 0.54, 0.96, 0.73, 0.94, 0.56, 0.9, 0.75]
                              : [0.55, 0.92, 0.67, 0.95, 0.61, 0.93, 0.77, 0.94];
        for (let i = 0; i < cuts.length; i++) {
            const t = 0.252 + i * 0.09 + 0.014 * side;
            const bright = streaks.includes(i);
            if (bright || i === 1) row(t - 0.035, 0.996, 0.01);
            row(t - 0.019, 1, bright ? 0.68 : i === 1 ? 0.42 : 0.11);
            row(t, cuts[i], bright ? -0.42 : -0.2);
            row(t + 0.022, 0.991, i % 3 === 0 ? 0.22 : 0);
        }
        row(0.956, 0.86, 0.06);
        join(prev, [point(1, 0, 0, pigments[5])]);
    }

    // A tapered rachis with an enamel collar picked out in two bands of gold.
    let prev = [point(0, 0, 0, ink)];
    const shaft = [
        [0.024, 0.033, 0x71243a], [0.093, 0.072, 0x511c36],
        [0.099, 0.098, 0x9c4616], [0.108, 0.107, 0xffdb52], [0.117, 0.096, 0xff9521],
        [0.122, 0.093, 0x602141], [0.137, 0.093, palette[1]], [0.143, 0.093, 0x431238],
        [0.148, 0.10, 0xd3691e], [0.16, 0.118, 0xffef78], [0.172, 0.099, 0xffa134],
        [0.179, 0.082, 0x9e3e13], [0.23, 0.081, 0xffbe53], [0.38, 0.074, 0xffdb66],
        [0.53, 0.067, 0xffec93], [0.68, 0.052, 0xfff0ae], [0.81, 0.038, 0xfff1bc],
        [0.93, 0.019, 0xfffac6],
    ];
    function turn(t, radius, gold) {
        const ring = [];
        for (let i = 0; i < 8; i++) {
            const angle = i * Math.PI / 4;
            const glint = [0, -0.2, 0.52, 0.03, -0.45, -0.2, 0.68, 0.05][i];
            const c = glint > 0 ? mix(rgb(gold), sun, glint) : mix(rgb(gold), ink, -glint);
            ring.push(point(t, radius * Math.cos(angle), radius * Math.sin(angle), c));
        }
        join(prev, ring);
        prev = ring;
    }
    for (let i = 0; i < shaft.length; i++) {
        const [t, radius, gold] = shaft[i];
        if (t > 0.30) {
            const [last, r] = shaft[i - 1];
            turn((last + t) * 0.5, (radius + r) * 0.5, gold);
        }
        turn(t, radius, gold);
    }
    join(prev, [point(0.99, 0, 0, sun)]);
    // The spin axis is vertical. Match the pickup's width and depth even when its curl changes.
    for (const [axis, size] of [[0, width], [1, bow]]) {
        const values = points.map(p => p[axis]);
        const lo = Math.min(...values), hi = Math.max(...values);
        for (const p of points) p[axis] = (p[axis] - (lo + hi) / 2) * size / (hi - lo);
    }
    return mesh('Plume ' + name, points, faces, colors);
}

start();
for (let i = 0; i < plumes.length; i++) {
    const o = plume(...plumes[i]);
    publish('plume_' + plumes[i][0], [o]);
    o.location = [[-0.71, -0.35, 0.07, 0.535][i], 0, 0];
    o.rotation_euler[2] = [0.21, -0.12, 0.06, -0.14][i];
}
studio([0, 0, 0.5], 1.91, [0.11, -1, 0.06]);
C.scene.world.use_nodes = true;
C.scene.world.node_tree.nodes.get('Background').inputs.get('Color').default_value = [0.016, 0.028, 0.060, 1];
C.scene.view_settings.exposure = -0.63;
await ba.session.save({path: params.out + '/plumes.blend'});
const shot = await ba.render.frame({path: params.out + '/plumes.png'});
return {file: shot.path, problems: await ba.scene.validate({})};
