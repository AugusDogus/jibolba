// Ridge pines and hoarfrost. Each bough is a fan of drooping, overlapping
// needle sprays. The winter coat follows their arch but hangs over the edges.
import { start, mesh, publish, studio } from './studio.js';

start();

const { sin, cos, PI } = Math;
const mix = (a, b, t) => a.map((v, i) => v + t * (b[i] - v));
const around = (p, a, reach, side, rise) =>
    [p[0] + reach * cos(a) - side * sin(a), p[1] + reach * sin(a) + side * cos(a), p[2] + rise];

// Connect a series of cross sections, wound counterclockwise toward the tip.
// Either end can close with a single vertex.
function sculpture(name) {
    const positions = [], colors = [], faces = [];
    function point(p, c) {
        colors.push(c);
        return positions.push(p) - 1;
    }
    function ring(n, sample) {
        return Array.from({ length: n }, (_, i) => sample(2 * PI * i / n, i));
    }
    function join(sections) {
        for (let k = 1; k < sections.length; k++) {
            const a = sections[k - 1], b = sections[k];
            const n = Math.max(a.length, b.length);
            for (let j = 0; j < n; j++) {
                const l = (j + 1) % n;
                if (a.length > 1) faces.push([a[j], a[l], b[j] ?? b[0]]);
                if (b.length > 1) faces.push([a[l] ?? a[0], b[l], b[j]]);
            }
        }
    }
    return { point, ring, join, finish: () => mesh(name, positions, faces, colors) };
}

function spine(z) {
    const t = z / 10;
    return [-1.52*t - 0.22*sin(6.4*t) + 0.06*sin(12*t), -0.36*t - 0.28*sin(4.4*t), z];
}

function wood(tree, snow) {
    const { point, ring, join } = tree;
    const shade = snow ? [50, 34, 76] : [66, 33, 49];
    const light = snow ? [172, 104, 104] : [221, 129, 74];
    const sections = [[point([0, 0, -0.012], shade)]];
    for (const [z, radius] of [[0, 0.68], [0.42, 0.48], [1.45, 0.365], [2.55, 0.33], [4.0, 0.29],
                               [5.36, 0.224], [6.7, 0.172], [7.86, 0.129], [9.2, 0.074], [9.93, 0.038]]) {
        sections.push(ring(16, (a, j) => {
            const flute = j % 2 === 0 ? 1 : -1;
            const bulge = (0.155 + 0.12 * Math.max(0, 1 - z)) * flute;
            const r = radius * (1 + bulge + 0.13 * sin(a * 3 + z * 0.4));
            const x = a + 0.16 * sin(z * 0.95 + a) + z * 0.11;
            const pigment = 0.45 + 0.285*flute + 0.16*cos(3*a - 0.4*z) + 0.12*sin(z * 1.44);
            const c = mix(shade, light, pigment);
            const moss = snow ? [88, 97, 131] : [94, 120, 55];
            return point(around(spine(z), x, r, 0, z > 0 ? Math.min(0.081, r*0.217)*sin(5*a + z) : 0), mix(c, moss, z < 0.5 ? 0.22 + 0.2 * sin(a*3) : 0));
        }));
    }
    sections.push([point(spine(10.15), light)]);
    join(sections);

    // One healed knot with a warm cut inside a dark ring of bark.
    const angle = snow ? -0.83 : -1.92;
    const scar = spine(1.1);
    const layers = [
        [0.21, 0.21, shade], [0.47, 0.147, light], [0.486, 0.117, shade], [0.482, 0.090, light]
    ];
    const knot = layers.map(([reach, size, color]) => ring(8, a => {
        const rise = sin(a)*size*1.54;
        return point(around(scar, angle, reach - 0.175*rise, size*cos(a) + 0.035*sin(2*a), rise + 0.26*reach), color);
    }));
    join([[point(scar, shade)], ...knot, [point(around(scar, angle, 0.485, 0.003, 0.126), shade)]]);
}

// Whorls get closer toward the summit. Change the position of the openings
// from one story to the next to let the light reach the lower fronds.
const whorls = [
    // height, span, branches, starting angle
    [3.22, 3.27, 5, 0.11], [4.44, 2.92, 5, 0.84], [5.55, 2.52, 4, -0.12],
    [6.58, 2.10, 4, 0.63], [7.61, 1.70, 4, 1.42], [8.47, 1.28, 3, 0.44],
    [9.24, 0.86, 3, -0.16], [9.96, 0.57, 3, 0.69]
];

function bough(tree, leaves, drifts, tier, i) {
    const [height, span, count, offset] = whorls[tier];
    const phase = 7.8*tier + 2.52*i;
    const snow = drifts !== null;
    const azimuth = offset + i*2*PI/count + 0.14*sin(phase*1.8) + (snow ? 0.19*sin(tier*1.8) : 0);
    const base = spine(height + (0.08 + 0.046*span)*sin(phase));
    const reach = span * (0.96 + 0.10*cos(phase));
    const width = reach * (0.33 + 0.024*tier + 0.048*cos(phase*1.3));
    const slope = 0.235 + 0.044*tier + 0.105*sin(phase*2.35) + (snow ? 0.06 : 0);
    function sweep(t, s, h) {
        const arc = 0.09 * sin(PI*t) - slope*t + 0.052*sin(2*PI*t + phase)*t;
        const bank = 0.135 * sin(phase*1.9) * s;
        return around(base, azimuth, t*reach, width*(s + 0.27*t*t*sin(phase)), reach*arc + width*(h + bank));
    }

    if (tier < 4) {
        const bark = snow ? [60, 35, 71] : [87, 39, 41];
        const limb = [0, 0.35].map(t => tree.ring(4, a =>
            tree.point(sweep(t, 0.116*(1-t)*cos(a), 0.114*(1-t)*sin(a) - 0.12),
                mix(bark, [187, 107, 63], 0.36 + 0.33*sin(a)))));
        tree.join([[tree.point(sweep(-0.045, 0, -0.11), bark)], ...limb, [tree.point(sweep(0.75, 0, -0.18), bark)]]);
    }

    const deep = snow ? [23, 27, 57] : [14, 39, 57];
    const jade = snow ? [40, 91, 116] : [21, 104, 75];
    const moss = snow ? [95, 176, 187] : [169, 204, 78];
    // The centre spine is tallest. Side sprays split out at different
    // angles, making broad tapering silhouettes with deep notches.
    const sprayCount = snow ? 5 : 7;
    for (let k = 0; k < sprayCount; k++) {
        const band = Math.floor((k + 1) / 2);
        const level = band > 2 ? band - 2.55 : band;
        const side = (k % 2 ? 1 : -1) * level;
        const wave = 1.41*k + phase;
        const length = 1.02 - level*0.095 + 0.085*sin(wave) - (band > 2 ? 0.015 : 0);
        const end = side*0.57 + 0.067*cos(wave*2.1);
        const lift = 0.33 - level*0.135 + 0.062*sin(wave*1.3) - (band > 2 ? 0.24 : 0);
        const brush = 0.48 + 0.234*sin(wave*5.7);
        const tipColor = mix(jade, moss, brush + 0.025*tier);
        const inside = mix(deep, jade, 0.22 + 0.11*cos(phase));
        const tuft = [[leaves.point(sweep(0.029, 0, 0.0), deep)]];
        for (const t of [0.34, 0.68]) {
            const girth = (band > 2 ? 0.27 : 0.38) * (t < 0.5 ? 0.94 : 1);
            const top = mix(jade, moss, 0.105 + 0.13*tier/7 + 0.155*sin(wave*2.54) + 0.24*t);
            tuft.push(leaves.ring(4, a => {
                const w = cos(a)*girth, h = sin(a);
                const pos = sweep(length*t - 0.108*side*w, t*end + w, lift*t + h*0.213 - 0.04);
                return leaves.point(pos, mix(inside, top, (0.5 + 0.5*h)*t + (0.18 + 0.17*w)));
            }));
        }
        tuft.push([leaves.point(sweep(length, end, lift - 0.36 + 0.14*sin(phase+2.5*k)), tipColor)]);
        leaves.join(tuft);

        // A smaller spray sits across the split in each blade. Through
        // the snow only the outer pair show. Alternate the light stripe.
        if (snow ? band === 2 && tier < 6 : band <= 2) {
            const sign = side < 0 ? -1 : 1;
            const gleam = mix(jade, moss, 0.55 + 0.29*cos(wave*2.4) + 0.018*tier);
            const p = (t, s, h, c) => leaves.point(sweep(length*t, t*end + sign*s, lift*t + h), c);
            const fork = [p(0.708, 0.37, 0.024, jade), p(0.708, 0.12, 0.20, gleam), p(0.708, 0.07, -0.05, inside)];
            if (sign < 0) fork.reverse();
            leaves.join([[p(0.235, 0, 0, inside)], fork, [p(0.979 + 0.054*sin(phase + k), 0.31, -0.229 - 0.138*cos(phase + 4*k), tipColor)]]);
        }
    }

    if (!snow) return;
    const belly = [88, 94, 164], side = [137, 149, 204], ivory = [239, 241, 245];
    const pillow = [[drifts.point(sweep(0.017, 0, 0.21), belly)]];
    for (const [t, r] of [[0.19, 0.59], [0.46, 0.98], [0.66, 0.87], [0.80, 0.59]]) {
        pillow.push(drifts.ring(8, (a, j) => {
            const curve = sin(a), x = cos(a);
            const s = x*r*(1 + 0.10*sin(t*8 + phase + a));
            const load = 0.473 - 0.167*s*s + 0.04*cos(phase + 6*t) - 0.43*Math.max(0, t - 0.65);
            const high = load + curve*r*0.34 - 0.075*x*x;
            const f = t + 0.025*sin(phase*1.5 + j*4 + t*8);
            const c = curve < 0 ? mix(side, belly, -curve) : mix(side, ivory, curve);
            return drifts.point(sweep(f, s, high), c);
        }));
    }
    pillow.push([drifts.point(sweep(0.89, 0.11*sin(phase), 0.30), side)]);
    drifts.join(pillow);
}

function pine(snow) {
    const name = snow ? 'Winter' : 'Summer';
    const tree = sculpture(name + ' | Chestnut bark');
    const leaves = sculpture(name + ' | Needle fans');
    const drifts = snow ? sculpture('Winter | Drifts') : null;
    wood(tree, snow);
    whorls.forEach((tier, row) => {
        for (let i = 0; i < tier[2]; i++) bough(tree, leaves, drifts, row, i);
    });
    // A curl of new growth crowns the summer tree.
    if (!snow) {
        for (let i = 0; i < 6; i++) {
            const a = 2.4*i, reach = 0.33 - 0.038*i;
            const base = spine(9.91);
            const bud = leaves.ring(5, angle => leaves.point(
                around(base, a, reach*0.44, 0.095*cos(angle), 0.133 + 0.093*sin(angle)),
                mix([27, 93, 78], [135, 184, 66], 0.52 + 0.46*sin(angle))));
            leaves.join([[leaves.point(base, [34, 101, 71])], bud,
                [leaves.point(around(base, a, reach, -0.05, 0.16 + 0.053*i), [203, 225, 108])]]);
        }
    }
    const objects = [tree.finish(), leaves.finish()];
    if (drifts) objects.push(drifts.finish());
    return objects;
}

function frost() {
    const ice = sculpture('Hoarfrost | Sapphire leaves');
    for (let i = 0; i < 13; i++) {
        const a = 2.40*i;
        const t = i / 12;
        const reach = 0.31 - t*0.256 + 0.022*sin(i);
        const z = 0.12 + t*0.25 + 0.025*sin(i*3.6);
        const base = [0, 0, -0.012];
        const deep = [37, 53, 130], gem = [58, 166, 208], white = [239, 250, 255];
        const facet = (distance, size, frost) => ice.ring(4, (angle, j) => {
            const c = [gem, [168, 233, 247], [76, 148, 216], [55, 103, 188]][j];
            const l = distance + 0.071*cos(angle);
            return ice.point(around(base, a, l*reach - 0.034*size*sin(angle), 0.048*size*cos(angle), z*l + 0.042*size*sin(angle)), mix(c, white, frost));
        });
        const blade = [[ice.point(base, deep)], facet(0.416, 1, 0)];
        if (i >= 5) blade.push(facet(0.733, 0.60, 0.40));
        blade.push([ice.point(around(base, a, reach, 0.016*sin(a), z+0.012), white)]);
        ice.join(blade);
    }
    return [ice.finish()];
}

const summer = pine(false), winter = pine(true), ice = frost();
const counts = { pine: publish('pine', summer), pine_snow: publish('pine_snow', winter), frost: publish('frost', ice) };

for (const part of summer) part.location = [-3.05, 0, 0];
for (const part of winter) part.location = [4.85, 0, 0];
ice[0].scale = [4, 4, 4];
ice[0].location = [0.46, -1.8, 0.07];
studio([0.04, 0, 5], 17.9, [0.12, -1, 0.26]);
C.scene.view_settings.exposure = -0.91;
await ba.session.save({path: params.out + '/alpine.blend'});
const shot = await ba.render.frame({path: params.out + '/alpine.png'});
return {counts, file:shot.path, problems:await ba.scene.validate({})};
