// Hand-painted geodes. Each outcrop grows out of the stone at its own
// angle, cut short enough to leave the silhouette of the rock intact.
import bpy from 'bpy';
import { start, mesh, publish, studio } from './studio.js';

start();
const { PI, sin, cos, abs, max, min } = Math;
const rgb = c => [c >> 16, (c >> 8) & 255, c & 255];
const mix = (a, b, t) => a.map((v, i) => v + (b[i] - v) * t);
const add = (a, b, t = 1) => a.map((v, i) => v + b[i] * t);
const dot = (a, b) => a.reduce((s, v, i) => s + v * b[i], 0);
const mul = (a, s) => a.map(x => x*s);
const sub = (a, b) => add(a, b, -1);
const unit = a => mul(a, 1/Math.hypot(...a));
const cross = ([x, y, z], [u, v, w]) => [y*w-z*v, z*u-x*w, x*v-y*u];
const mean = a => mul(a.reduce((s, p) => add(s, p)), 1/a.length);
const sat = x => min(1, max(0, x));

const amethyst = [0x241433, 0x4c205f, 0x722e80, 0x9f4499, 0xcd68a7, 0xf8adbe, 0xffe1d5].map(rgb);
const sapphire = [0x171835, 0x24245c, 0x2f387f, 0x4354a6, 0x8086cd, 0xbeb8ee, 0xf4ebff].map(rgb);
const lichen = [0x1c2030, 0x38403b, 0x585f43, 0x747b4d, 0x939458, 0xcfc987].map(rgb);
const granite = [0x170f23, 0x312339, 0x493741, 0x654b46, 0x936757, 0xcca884].map(rgb);
const slate = [0x261939, 0x423548, 0x584560, 0x5f6961, 0x99a679, 0xcdd8a1].map(rgb);

// One large crystal, two shoulders and a smaller one below the fault.
// Chunk, azimuth, height, radius, reach, elevation and twist of the cut.
const growth = [
    [1, -0.82, 0.433, 0.142, 0.165, 0.51, -0.17],
    [6,  2.86, 0.355, 0.137, 0.145, 0.20,  0.31],
    [5,  1.46, 0.472, 0.128, 0.143, 0.84,  0.08],
    [4,  0.29, 0.213, 0.098, 0.116, 0.16, -0.37],
];

// A handful of broad chisel cuts define the silhouette. A short fillet
// between adjacent planes keeps their edges round in the sunlight.
// Azimuth and elevation in degrees, depth of the cut and paint value.
const cuts = [
    [  4,  6, 0.98, 0.01], [ 44, 14, 0.89, -0.12], [ 82, -9, 0.92, 0.04],
    [133,  7, 0.94, 0.09], [167, -11, 0.89, -0.06], [214, 19, 0.90, 0.11],
    [249, -3, 0.96, -0.10], [291,  7, 0.87, 0.08], [330, -7, 0.91, -0.04],
    [358, 44, 0.89, -0.02], [ 56, 53, 0.89, 0.08], [105, 31, 0.93, -0.08],
    [159, 48, 0.89, 0.03], [205, 51, 0.86, 0.09], [244, 32, 0.84, -0.04],
    [287, 47, 0.88, 0.05], [311, 71, 0.92, -0.08], [163, 79, 0.91, 0.12],
    [ 25, -41, 0.93, 0.12], [ 78, -31, 0.88, -0.09], [127, -60, 0.85, 0.02],
    [178, -37, 0.90, 0.04], [222, -38, 0.88, -0.12], [263, -57, 0.87, 0.02],
    [315, -44, 0.93, -0.05], [  0, -90, 0.81, -0.09],
];

// The seeds of eight Voronoi cells follow the order of the game's
// flying pieces. Their bisecting planes form the fractures.
const seeds = [
    [-0.05, 0.42, -0.50], [0.51, -0.37, 0.24], [-0.39, -0.23, 0.50],
    [ 0.29, -0.39, -0.43], [0.57, 0.37, -0.23], [ 0.18, 0.55, 0.36],
    [-0.68, 0.15, 0.26], [-0.39, -0.42, -0.19],
];

function boundaries(phase) {
    return cuts.map(([az, el, depth, tone]) => {
        const a = az*PI/180 + 0.083*sin(az+phase);
        const b = el*PI/180;
        const n = [cos(a)*cos(b), sin(a)*cos(b), sin(b)];
        return {n, d: depth+0.054*sin(3*a+phase)*cos(b), tone};
    });
}

function splits(index) {
    const origin = seeds[index];
    return seeds.filter(s => s !== origin).map(s => {
        const n = unit(sub(s, origin));
        return {n, d: dot(n, mix(s, origin, 0.5)) - 0.0012, inside: true};
    });
}

// Trace a horizontal ray to the nearest face, then sink the root
// into the stone. Keep the base narrow enough to stay in its cell.
function anchor([piece, azimuth, z, radius, reach, tilt, twist], planes, phase) {
    const a = azimuth + 0.086*sin(phase*2+piece);
    const roll = twist + 0.35*phase;
    const start = [0, 0, (z-0.274)/0.332];
    const out = [cos(a), sin(a), 0];
    let r = 1.3;
    for (const {n, d} of planes) {
        const facing = dot(out, n);
        if (facing > 0) r = min(r, (d-dot(start, n))/facing);
    }
    const base = place(add(start, out, 0.89*r));
    const axis = [cos(a)*cos(tilt), sin(a)*cos(tilt), sin(tilt)];
    const across = [-sin(a), cos(a), 0];
    return {piece, base, axis, across, up: cross(axis, across), radius, reach, roll};
}

function place([x, y, z]) {
    const tilt = 0.017*sin(4.3*x - 5.1*y + 2.2*z) + 0.019*sin(3.6*y + 2.4*z);
    return [0.354*x - 0.041*z + 0.022*sin(6*y+2*z),
            0.339*y + 0.018*z + 0.019*cos(3*x-4*z),
            0.274 + 0.332*z + tilt*sat(1+z)];
}

// Intersect three planes at a time. Keep only corners inside every
// half-space, then wind the corners of each face around its normal.
function polyhedron(planes, bevel) {
    const faces = planes.map(() => []);
    for (let i = 0; i < planes.length; ++i) for (let j = 0; j < i; ++j) for (let k = 0; k < j; ++k) {
        const a = planes[i], b = planes[j], c = planes[k];
        const bc = cross(b.n, c.n), det = dot(a.n, bc);
        if (abs(det) < 1e-6) continue;
        let p = mul(bc, a.d-bevel);
        p = add(p, cross(c.n, a.n), b.d-bevel);
        p = add(p, cross(a.n, b.n), c.d-bevel);
        p = mul(p, 1/det);
        if (planes.some(q => dot(q.n, p) > q.d-bevel+1e-6)) continue;
        const v = {p, sides: [i, j, k]};
        for (const side of v.sides) faces[side].push(v);
    }
    return faces.map((corners, i) => {
        const plane = planes[i];
        if (!corners.length) return null;
        const center = mean(corners.map(c => c.p));
        const x = unit(sub(corners[0].p, center)), y = cross(plane.n, x);
        const az = v => Math.atan2(dot(sub(v.p, center), y), dot(sub(v.p, center), x));
        corners.sort((a, b) => az(a)-az(b));
        return {plane, corners, center, i};
    });
}

function block(name, planes, index, palette, gem, stones) {
    const [ink, shadow, body, light, cap, wash] = palette;
    const points = [], paint = [], triangles = [];
    const bevel = 0.027 + 0.011*sin(2.4*index);
    const faces = polyhedron(planes, bevel);
    const edges = new Map(), tips = new Map();
    function vertex(p, plane, highlight) {
        const [x, y, z] = p;
        const stroke = 0.035*cos(12*y - 9*x + 7*z) + 0.056*sin(6*x+3*y+5*z);
        const base = sat(0.5 + 0.36*z + 0.085*sin(index*2.4) + stroke);
        const position = place(p);
        let color;
        if (plane.inside) {
            color = mix(ink, gem[2], 0.47 + 0.33*base);
        } else {
            const v = sat(base + plane.tone*0.77 + plane.n[2]*0.072);
            const cut = mix(ink, shadow, sat(v*3.9));
            color = mix(cut, mix(body, light, sat(2.35*v-1.12)), sat(2.74*v-0.59));
            color = mix(color, cap, sat(v*3.37 - 2.45));
            color = mix(color, wash, max(0, highlight));
            color = mix(color, ink, max(0, -highlight));
            for (const stone of stones) {
                const d = Math.hypot(...sub(position, stone.base))/stone.radius;
                color = mix(color, ink, sat(1.8-1.05*d));
            }
        }
        paint.push(color);
        return points.push(position)-1;
    }
    function tip(c) {
        if (!tips.has(c)) {
            const n = unit(mean(c.sides.map(i => planes[i].n)));
            const edge = c.sides.find(i => !planes[i].inside);
            tips.set(c, vertex(add(c.p, n, bevel), planes[edge ?? c.sides[0]], -0.09));
        }
        return tips.get(c);
    }
    for (const face of faces) {
        if (!face) continue;
        const {plane, center, corners, i} = face;
        const ring = corners.map(c => vertex(add(c.p, plane.n, bevel), plane, 0));
        const middle = vertex(add(center, plane.n, bevel), plane, 0.014);
        // After the surface bends, recenter long, thin faces inside
        // the ring so none of the fan triangles folds back on itself.
        points[middle] = mean(ring.map(v => points[v]));
        for (let j = 0; j < corners.length; ++j) {
            const k = (j+1)%corners.length, a = corners[j], b = corners[k];
            const side = a.sides.find(n => n !== i && b.sides.includes(n));
            const joint = planes[side];
            const key = min(i, side)*planes.length+max(i, side);
            // Walk the shared bevel in the opposite direction on the other
            // face. Close the two end caps while the winding is known.
            let edge = edges.get(key);
            if (!edge) {
                const n = unit(add(plane.n, joint.n));
                const edgePlane = joint.inside ? plane : joint;
                const tone = (joint.inside || plane.inside) ? -0.23 : 0.074+0.088*n[2];
                edge = [a, b].map(c => vertex(add(c.p, n, bevel), edgePlane, tone));
                edges.set(key, [edge[1], edge[0]]);
            }
            const [u, v] = edge;
            if (plane.inside) {
                // The freshly exposed mineral has sharp facets. Split the
                // colour at the hub so each catches a different reflection.
                const gleam = sin(4.1*j + 2*i + index);
                const hub = j ? points.push(points[middle])-1 : middle;
                paint[hub] = mix(gem[1], gem[5], sat(0.43 + 0.54*gleam));
                const far = points.push(points[ring[k]])-1;
                paint[far] = mix(gem[0], gem[4], sat(0.49 - 0.51*gleam));
                triangles.push([ring[j], far, hub]);
            } else {
                triangles.push([ring[j], ring[k], middle]);
            }
            triangles.push([ring[k], ring[j], u], [u, v, ring[k]],
                           [tip(a), u, ring[j]], [tip(b), ring[k], v]);
        }
    }
    return mesh(name + ' • Stone ' + index, points, triangles, paint);
}

// Irregular six-sided outcrops, dark at the base, with a thin bright
// shoulder and a broad sloping cut. Split normals along the facets.
function crystal(name, stone, palette) {
    const {base, axis, across, up, radius, reach, roll} = stone;
    const [root, dark, violet, mid, sky, glint, white] = palette;
    const points = [], paint = [], faces = [];
    function plane(corners, tones) {
        const start = points.length;
        points.push(...corners);
        paint.push(...tones);
        for (let i = 2; i < corners.length; ++i) faces.push([start, start+i-1, start+i]);
    }
    function at(u, v, h) {
        const x = radius * (u*cos(roll) - v*sin(roll) + 0.06*h);
        const y = radius * (v*cos(roll) + u*sin(roll) - 0.08*h);
        return add(add(add(base, across, x), up, y), axis, reach*h);
    }
    const cut = [[1, 0.16], [0.37, 0.94], [-0.64, 0.83], [-0.93, 0.09], [-0.53, -0.77], [0.32, -0.98]];
    const edges = cut.map(([x, y], i) => {
        const h = 0.58 + 0.12*sin(2.2*i+roll) - 0.08*y;
        const a = 0.52*x - 0.12, b = 0.48*y + 0.08;
        return [
            at(0.38*x, 0.39*y, -0.30),
            at(0.91*x, 0.91*y, 0.165),
            at(0.96*x, 0.96*y, h),
            at(0.84*x, 0.85*y, h + 0.055),
            at(a, b, 1.01 + 0.16*a - 0.1*b),
        ];
    });
    plane(edges.map(e => e[0]).reverse(), cut.map(() => root));
    plane(edges.map(e => e[4]), [mid, sky, glint, sky, mid, violet]);
    for (let i = 0; i < cut.length; ++i) {
        const a = edges[i], b = edges[(i+1)%edges.length];
        const body = [violet, mid, violet, dark, violet, dark][i];
        const high = [sky, glint, mid, violet, violet, mid][i];
        const edge = [glint, white, sky, mid, violet, mid][i];
        const face = [mid, sky, mid, violet, dark, violet][i];
        plane([a[0], b[0], b[1], a[1]], [root, root, mix(body, dark, 0.6), dark]);
        plane([a[1], b[1], b[2], a[2]], [mix(body, dark, 0.52), body, high, body]);
        plane([a[2], b[2], b[3], a[3]], [high, edge, high, mix(edge, body, 0.35)]);
        plane([a[3], b[3], b[4], a[4]], [face, mix(face, high, 0.7), face, high]);
    }
    return mesh(name, points, faces, paint);
}

const counts = {};
function geode(id, rock, gem, phase, x, y, angle) {
    const planes = boundaries(phase);
    const stones = growth.map(spec => anchor(spec, planes, phase));
    const chunks = seeds.map((_, i) => [block(id, planes.concat(splits(i)), i, rock, gem, stones)]);
    for (const stone of stones) {
        chunks[stone.piece].push(crystal(id + ' • Crystal ' + stone.piece, stone, gem));
    }
    // The intact draw and each flying piece share the same sculpt.
    counts[id] = publish(id, chunks.flat());
    for (let i = 0; i < chunks.length; ++i) publish(id + '_' + i, chunks[i]);

    // In the editable scene each crystal travels with its chunk.
    const root = bpy.data.objects.new(id, null);
    C.scene.collection.objects.link(root);
    root.empty_display_size = 0.10;
    root.location = [x, y, 0];
    root.rotation_euler = [0, 0, angle];
    for (const [rockPart, outcrop] of chunks) {
        rockPart.parent = root;
        if (outcrop) outcrop.parent = rockPart;
    }
}

geode('geode_plum', granite, amethyst, 2.25, -0.97, 0.06, 1.45);
geode('geode_dream', lichen, sapphire, 3.81, 0.00, 0.14, -0.45);
geode('geode_night', slate, amethyst, 1.02, 0.97, 0.09, 2.29);
geode('geode_lake', lichen, amethyst, 0.46, -0.52, -1.45, 2.66);
geode('geode_cobalt', granite, sapphire, 1.76, 0.53, -1.47, 0.45);

// The studio floor and lights stay out of the exported models.
const ground = [[-9, -9, -0.015], [9, -9, -0.015], [9, 9, -0.015], [-9, 9, -0.015]];
mesh('Studio floor', ground, [[0, 1, 2], [0, 2, 3]], ground.map(() => rgb(0x2e2737)));
studio([0, -0.69, 0.30], 3.07, [0, -1, 0.57]);
C.scene.view_settings.exposure = -1.64;
for (const screen of bpy.data.screens) {
    for (const area of screen.areas) {
        if (area.type == 'VIEW_3D') area.spaces.active.shading.color_type = 'VERTEX';
    }
}
C.scene.cycles.device = 'CPU';
C.scene.render.threads_mode = 'FIXED';
C.scene.render.threads = 4;
await ba.session.save({path: params.out + '/geodes.blend'});
const shot = await ba.render.frame({path: params.out + '/geodes.png'});
return {file: shot.path, counts, validation: await ba.scene.validate({})};
