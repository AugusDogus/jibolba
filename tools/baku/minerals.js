// Baku mineral pickups. The stone seam follows the broken rim of the shell.
// Each jewel is cut and painted face by face, so its facets read in dim light.
import { start, mesh, publish, studio } from './studio.js';

start();
const { PI, sin, cos } = Math;
const turn = 2 * PI;
const colors = {
    blue:   [0x150f46, 0x183193, 0x235cf7, 0x159dff, 0x3ce9ff, 0xdfffff],
    purple: [0x28144c, 0x481196, 0x7c2be0, 0xbe55fc, 0xf68dff, 0xfbe6ff],
    red:    [0x37082b, 0xa70d31, 0xed1031, 0xff3531, 0xff8653, 0xffe0a7],
    yellow: [0x601831, 0xb64b09, 0xff9200, 0xffd213, 0xffed45, 0xfff9bb],
    green:  [0x082544, 0x006045, 0x04af42, 0x2ae656, 0xafff58, 0xe5ffcb],
};

const rgb = c => Array.isArray(c) ? c : [c >> 16, (c >> 8) & 255, c & 255];
const mix = (a, b, t) => a.map((v, i) => v + (b[i] - v) * t);
const add = (a, b, s = 1) => a.map((v, i) => v + b[i] * s);
const cross = ([x, y, z], [a, b, c]) => [y * c - z * b, z * a - x * c, x * b - y * a];
const unit = a => a.map(v => v / Math.hypot(...a));
const result = {};

function mineral(name, size, make, spot, scale) {
    const positions = [], faces = [], paint = [];
    // Splitting the vertices between cuts keeps the planes sharp. Quads share
    // vertices along their diagonal, to hide the triangulation in the export.
    function cut(points, shades) {
        const start = positions.length;
        positions.push(...points);
        paint.push(...shades.map(rgb));
        for (let i = 2; i < points.length; ++i) faces.push([start, start + i - 1, start + i]);
    }
    make(cut);
    const low = size.map((_, i) => Math.min(...positions.map(p => p[i])));
    const span = size.map((_, i) => Math.max(...positions.map(p => p[i])) - low[i]);
    const fitted = positions.map(p => p.map((v, i) => ((v - low[i]) / span[i] - 0.5) * size[i]));
    const item = mesh(name, fitted, faces, paint);
    result[name] = publish(name, [item]);
    item.location = spot;
    item.scale = [scale, scale, scale];
}

// Gold inlay standing slightly proud of a broad facet. The pointed hoop
// reflects light on opposite edges and shades the little fiery eye inside.
function inlay(cut, at, palette) {
    const [ink, , , body, flash, light] = palette;
    const umber = 0x6b2d15, bronze = 0xd46b0b, gold = 0xffbf30, silk = 0xfff7a5;
    const v = (x, y) => at(x, y, 0.018);
    const rim = [v(0.50, 0.19), v(0.97, 0.49), v(0.50, 0.87), v(0.03, 0.49)];
    const inner = [v(0.50, 0.31), v(0.76, 0.49), v(0.50, 0.71), v(0.24, 0.49)];
    const shade = [bronze, gold, silk, gold];
    for (let i = 0; i < 4; ++i) {
        const j = (i + 1) % 4;
        cut([rim[i], rim[j], inner[j], inner[i]], [shade[i], shade[j], i < 2 ? gold : bronze, i < 2 ? silk : umber]);
        cut([inner[i], inner[j], at(0.50, 0.49, 0.18)], [i % 2 ? ink : body, flash, light]);
    }
    cut([v(0.34, 0.16), v(0.50, 0.039), v(0.66, 0.16)], [gold, bronze, silk]);
    cut([v(0.39, 0.92), v(0.61, 0.92), v(0.5, 0.992)], [gold, silk, light]);
}

// Crystals have a darker foot, a prismatic shaft and a shoulder that breaks
// into facets below the apex. The hatched streaks sit in the shaft's plane.
function crystal(cut, palette, base, apex, radius, roll, sides = 6, ornate = false) {
    const [ink, dark, mid, body, flash, light] = palette;
    const z = unit(add(apex, base, -1));
    const x = unit(cross([0, 1, 0], z)), y = cross(z, x);
    function point(i, t, r) {
        const a = roll + turn * i / sides;
        const size = radius * r * (1 + 0.049 * sin(3 * a + roll));
        return add(add(mix(base, apex, t), x, size * cos(a)), y, size * sin(a));
    }
    for (let i = 0; i < sides; ++i) {
        const j = (i + 1) % sides;
        const edge = point(i, 0, 0.59), next = point(j, 0, 0.59);
        const l = point(i, 0.20, 0.92), r = point(j, 0.20, 0.92);
        const u = point(i, 0.70, 1), v = point(j, 0.70, 1);
        const a = point(i, 0.79 + 0.065 * sin(i * 2.6 + roll), 0.855);
        const b = point(j, 0.79 + 0.065 * sin(j * 2.6 + roll), 0.855);
        const pigment = [mid, dark, body, mid, body, dark][i % 6];
        const glow = mix(body, flash, 0.54 + 0.40 * cos(i * 2.63 + roll));
        cut([base, next, edge], [ink, dark, dark]);
        cut([edge, next, r, l], [ink, ink, dark, pigment]);
        cut([l, r, v, u], [dark, pigment, glow, mix(pigment, body, 0.6)]);
        cut([u, v, b, a], [glow, flash, light, pigment]);
        cut([a, b, apex], [i % 2 ? light : mid, i % 2 ? body : dark, light]);
        if (sides <= 4) continue;
        const normal = unit(cross(add(r, l, -1), add(u, l, -1)));
        function at(s, t, height = 0.006) {
            return add(mix(mix(l, r, s), mix(u, v, s), t), normal, height * radius);
        }
        cut([at(0, 0.13), at(0.092, 0.84), at(0, 1)], [body, light, flash]);
        if (ornate && i % 2 === 0) inlay(cut, at, palette);
        else {
            cut([at(0.15, 0.29), at(0.91, 0.71), at(0.91, 0.82)], [pigment, flash, light]);
            cut([at(0.26, 0.24), at(0.67, 0.40), at(0.87, 0.57)], [pigment, glow, flash]);
        }
    }
}

// Stones share the contours of the cut where the geode split. The front
// of the cup is lower so the little crystals inside it catch light.
function shell(cut, phase, crystalPaint) {
    const seam = mix(rgb(0xc0c49a), crystalPaint[4], 0.31);
    const strata = [
        [0.365, 0.0, 0x242535], [0.483, 0.081, 0x434544], [0.53, 0.17, 0x767761],
        [0.50, 0.176, 0x4e5247], [0.517, 0.199, 0xa0a374], [0.495, 0.23, 0x737756],
        [0.464, 0.277, 0x828864], [0.409, 0.31, 0xb5b683], [0.379, 0.316, seam],
        [0.350, 0.291, 0x48404b], [0.301, 0.226, crystalPaint[1]], [0.251, 0.151, crystalPaint[0]],
    ];
    const n = 12;
    function ridge(i, layer) {
        const [r, h] = strata[layer];
        const a = turn * i / n + 0.096 * cos(3.72 * i + phase) + 0.12 * sin(layer * 0.47 + phase);
        const bump = 1 + 0.125 * sin(3 * a + phase) + 0.068 * cos(5 * a + layer * 0.42);
        const height = h * (1 + 0.20 * sin(a) + 0.16 * cos(4 * a + phase) + 0.17 * sin(2.68 * i + phase));
        return [r * bump * cos(a), r * bump * sin(a), height];
    }
    for (let i = 0; i < n; ++i) {
        const j = (i + 1) % n;
        const tint = 0.21 + 0.17 * cos(i * 2.7);
        for (let k = 1; k < strata.length; ++k) {
            const lo = rgb(strata[k - 1][2]), hi = rgb(strata[k][2]);
            cut([ridge(i, k - 1), ridge(j, k - 1), ridge(j, k), ridge(i, k)],
                [mix(lo, rgb(0x141938), tint), lo, hi, mix(hi, rgb(0xf8ce7d), 0.17 - tint * 0.45)]);
        }
        const end = strata.length - 1;
        cut([[0, 0, 0], ridge(j, 0), ridge(i, 0)], [0x212132, 0x302834, 0x25213c]);
        cut([[0, 0, 0.11], ridge(i, end), ridge(j, end)], [crystalPaint[1], crystalPaint[0], crystalPaint[0]]);
    }

    for (let k = 0; k < 7; ++k) {
        const t = k * turn / 7 + phase + 0.18 * cos(3.26 * k), r = 0.087 + 0.054 * (1 + sin(4.12 * k));
        const foot = 0.446 + 0.063 * Math.max(0, sin(3 * t + phase));
        function pebble(i, h, s) {
            const a = turn * i / 5 + phase + 0.33 * k + 0.05 * h;
            const across = s * r * sin(a) * (1.23 + 0.15 * sin(t));
            const along = foot + s * r * cos(a) * (0.856 + 0.18 * cos(3 * k));
            return [along * cos(t) - across * sin(t), along * sin(t) + across * cos(t), h * r];
        }
        for (let i = 0; i < 5; ++i) {
            const j = (i + 1) % 5;
            const base = pebble(i, 0, 0.78), next = pebble(j, 0, 0.78);
            const shoulder = pebble(i, 0.72 + 0.24 * cos(i * 3), 1), side = pebble(j, 0.72 + 0.24 * cos(j * 3), 1);
            const top = pebble(i, 1.18 + 0.15 * sin(i * 2), 0.69), end = pebble(j, 1.18 + 0.15 * sin(j * 2), 0.69);
            cut([base, next, side, shoulder], [0x282434, 0x3b313f, 0x626352, 0x515555]);
            cut([shoulder, side, end, top], [0x595447, 0x807853, 0x999d66, 0x6e7657]);
            cut([top, end, pebble(1, 1.38, 0.18)], [0x857451, 0xaba973, 0xc9c784]);
            cut([next, base, pebble(0, 0, 0)], [0x26253a, 0x25253a, 0x33303e]);
        }
    }
}

function geode(kind, size, phase, x) {
    const paint = colors[kind].map(rgb);
    mineral('geode_' + kind, size, cut => {
        shell(cut, phase, paint);
        crystal(cut, paint, [0.0, 0.04, 0.14], [-0.08 * cos(phase), 0.067, 0.88], 0.161, phase);
        for (let i = 0; i < 7; ++i) {
            const a = turn * i / 7 + phase, size = 0.115 + 0.025 * sin(i * 3.17 + 0.7);
            const h = 0.556 + 0.114 * sin(a) + 0.073 * cos(a * 3.0);
            crystal(cut, paint, [0.14 * cos(a), 0.14 * sin(a), 0.126],
                [0.35 * cos(a), 0.35 * sin(a), h], size, a, i % 2 ? 6 : 5);
        }
        for (let i = 0; i < 6; ++i) {
            const a = turn * i / 6 + phase + 0.43;
            const reach = 0.416 - 0.095 * Math.max(0, sin(a));
            crystal(cut, paint, [0.27 * cos(a), 0.27 * sin(a), 0.204],
                [reach * cos(a), reach * sin(a), 0.366 + 0.077 * sin(a)], 0.057, a, 4);
        }
    }, [x, 0.55, 0.463], 0.91 / size[2]);
}

function vein(kind, size, phase, x) {
    const paint = colors[kind].map(rgb);
    mineral('vein_' + kind, size, cut => {
        crystal(cut, paint, [0, 0, 0.065], [-0.078 * sin(phase + 0.7), 0, 1.03], 0.177, -turn / 3, 6, true);
        // The taller spurs stand to either side of the inlay.
        for (let i = 0; i < 5; ++i) {
            const a = turn * i / 5 + 0.33;
            crystal(cut, paint, [0.051 * cos(a), 0.05 * sin(a), 0.009],
                [0.232 * cos(a), 0.317 * sin(a), 0.506 + 0.124 * sin(a) + 0.083 * cos(3 * a + phase)],
                0.099 + 0.017 * sin(i + phase), a + 0.08);
        }
        for (let i = 0; i < 8; ++i) {
            const a = turn * i / 8 + 0.42 * phase;
            crystal(cut, paint, [0.125 * cos(a), 0.133 * sin(a), 0.015],
                [0.271 * cos(a), 0.361 * sin(a), 0.262 + 0.08 * sin(3 * a + phase)],
                0.071 + 0.012 * cos(2 * a), a, 5);
        }
        for (let i = 0; i < 7; ++i) {
            const a = turn * i / 7 + phase;
            crystal(cut, paint, [0.129 * cos(a), 0.141 * sin(a), 0.018],
                [0.219 * cos(a), 0.26 * sin(a), 0.114 + 0.035 * cos(3 * a)], 0.049, a, 4);
        }
    }, [x, -0.55, -0.378], 1.024 / size[2]);
}

// Dimensions are in metres, in the studio's X, Y, Z order. Stage only after export.
geode('blue', [1.164, 1.061, 0.847], 0.17, -0.807);
geode('purple', [0.831, 0.758, 0.605], 2.68, 0.807);
vein('red', [0.542, 0.769, 1.05], 0.33, -1.033);
vein('yellow', [0.407, 0.578, 0.787], 2.74, 0);
vein('green', [0.3, 0.425, 0.587], 4.125, 1.033);

studio([0, 0, 0], 3.74, [0.076, -1, 0.39]);
C.scene.view_settings.exposure = -1.4;
C.scene.cycles.device = 'CPU';
await ba.session.save({path: params.out + '/minerals.blend'});
const shot = await ba.render.frame({path: params.out + '/minerals.png'});
return {file: shot.path, result, validation: await ba.scene.validate({})};
