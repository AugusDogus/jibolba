// Two wayside guardians. Carve in local game coordinates (Y up, Z forward).
import bpy from 'bpy';
import { start, mesh, publish, studio } from './studio.js';

start();
const { PI, sin, cos, abs, min, max } = Math;
const rgb = c => Array.isArray(c) ? c : [c >> 16, c >> 8 & 255, c & 255];
const scale = (a, k) => a.map(x => x*k);
const add = (a, b, k = 1) => a.map((x, i) => x + k*b[i]);
const sub = (a, b) => add(a, b, -1);
const unit = a => scale(a, 1/Math.hypot(...a));
const cross = ([x, y, z], [u, v, w]) => [y*w-z*v, z*u-x*w, x*v-y*u];
const mean = a => scale(a.reduce((s, p) => add(s, p)), 1/a.length);
const arc = (n, fn) => Array.from({length: n}, (_, i) => fn(i*2*PI/n, i));
const round = (x, power) => Math.sign(x)*abs(x)**power;
const oval = (n, power = 1) => arc(n, a => [round(cos(a), power), round(sin(a), power)]);

const shrine = [], gate = [];
const vertices = [], colors = [], faces = [];
function part(group, name, place = p => p) {
    group.push({ name, points: vertices.splice(0).map(place), triangles: faces.splice(0), paint: colors.splice(0) });
}

function vertex(p, paint) {
    const [x, y, z] = p;
    const wash = 1 + 0.083*sin(x*8 + y*4 - z*11) + 0.048*cos(y*17 - z*5 + x*16);
    colors.push(scale(rgb(paint), wash));
    return vertices.push(p)-1;
}

// Join oriented rings and cap both ends. Each brushstroke is a solid carving.
function loft(rows, loop = false) {
    for (let i = 0; i < rows.length; ++i) {
        const a = rows[i], b = rows[(i+1)%rows.length];
        if (i+1 === rows.length && !loop) break;
        for (let j = 0; j < a.length; ++j) {
            const k = (j+1)%a.length;
            faces.push([a[j], a[k], b[k]], [a[j], b[k], b[j]]);
        }
    }
    if (!loop) for (const row of [rows[0].slice().reverse(), rows[rows.length-1]]) {
        const center = vertex(mean(row.map(i => vertices[i])), mean(row.map(i => colors[i])));
        row.forEach((i, j) => faces.push([i, row[(j+1)%row.length], center]));
    }
}

// Relief is cut from back to front. The local axes set the slant of each face.
function relief(origin, u, v, outline, profile) {
    const out = unit(cross(u, v));
    loft(profile.map(([s, depth, tone]) => outline.map(([x,y]) => {
        const p = add(add(add(origin, u, s*x), v, s*y), out, depth);
        return vertex(p, scale(rgb(tone), 1 + y*0.14 - x*0.03));
    })));
}

function pillar(center, rows, n, power = 1, wobble = 0.02) {
    loft(rows.map(([y, width, depth, color, dx = 0, dz = 0]) => arc(n, a => {
        const r = 1 + wobble*(sin(3*a-0.4*y) + 0.65*cos(5*a+y));
        const p = [dx + r*width*round(sin(a), power), y, dz + r*depth*round(cos(a), power)];
        const streak = 0.976+0.12*cos(3*a+y)-0.085*sin(a*5-y*0.75);
        return vertex(add(center, p), scale(rgb(color), streak));
    })));
}

// Carry the cross section along a curve, keeping the painted highlight on one side.
function sweep(path, n = 7, up = [0,0,1], collar = null) {
    const points = path.map(row => row.slice(0,3));
    let v = up;
    loft(path.map(([, , , rx, color, ry = rx], i) => {
        // Parallel cuts keep broad sockets from folding through a tight bend.
        const tangent = collar && i < collar.rings ? unit(collar.axis)
            : unit(sub(points[min(i+1,path.length-1)], points[max(0,i-1)]));
        const u = unit(cross(v, tangent));
        v = cross(tangent, u);
        return arc(n, a => {
            const p = add(add(points[i], u, rx*cos(a)), v, ry*sin(a));
            return vertex(p, scale(rgb(color), 0.92+0.16*sin(a)-0.08*cos(a)));
        });
    }));
}

const counts = {};
function display(id, parts, lo, hi, location, turn, size) {
    const points = parts.flatMap(p => p.points);
    const base = lo.map((_, i) => min(...points.map(p => p[i])));
    const ratio = hi.map((end, i) => (end-lo[i])/(max(...points.map(p => p[i]))-base[i]));
    function fit(p) {
        const [x, y, z] = p.map((v, i) => lo[i]+(v-base[i])*ratio[i]);
        return [x,-z,y];
    }
    const objects = parts.map(p => mesh(p.name, p.points.map(fit), p.triangles, p.paint));
    counts[id] = publish(id, objects);

    // Pose around the foot only after publishing in the original bind space.
    const root = bpy.data.objects.new(id, null);
    C.scene.collection.objects.link(root);
    root.location = location;
    root.rotation_euler = [0,0,turn];
    root.scale = [size,size,size];
    for (const ob of objects) {
        ob.parent = root;
        ob.location = [-(lo[0]+hi[0])/2,(lo[2]+hi[2])/2,-lo[1]];
    }
}

// Lichen spills over the lip of the stone in small lobes. Fold the leaves
// along their midrib, varying their reach and the size of the cut at the tip.
function moss(x, y, z, radius, phase) {
    const stem = 0x38513d, leaf = 0x82ac47, tip = 0xcddd63;
    for (let i = -1; i <= 1; ++i) {
        const r = radius*(1-0.35*abs(i)+0.16*sin(phase+i));
        pillar([x+radius*i, y-0.08*r, z+0.3*r*sin(phase+i*2)], [
            [-0.46*r, 0.7*r, 0.77*r, 0x263839], [0, r, 0.81*r, stem],
            [0.47*r, 0.61*r, 0.5*r, 0xb5bf4e],
        ], 5, 1, 0.1);
        const reach = i*1.1+sin(phase)*0.36, height = 1.2 + 0.4*cos(phase+i);
        const blade = (u, h, d, w, tint) =>
            [x+radius*u, y+radius*h, z+radius*d, w*radius, tint, 0.42*w*radius];
        sweep([
            blade(i*0.3, 0.1, 0, 0.12, stem),
            blade(i*0.4+reach*0.31, 0.75*height, 0.08, 0.28, leaf),
            blade(i*0.4+reach*0.72, height, 0.18, 0.20, leaf),
            blade(i*0.4+reach, 1.09*height, 0.46, 0.035, tip),
        ], 4);
    }
}

const ink = 0x171a2d, deep = 0x1d3535, pine = 0x305950, slate = 0x506c5f;
const rock = 0x819069, mint = 0xc0c482, sun = 0xe5dda4, patina = 0x69b398;
const cut = [[-0.92,-0.52],[-0.43,-1],[0.54,-0.97],[0.95,-0.43],
    [1,0.59],[0.48,1],[-0.59,0.94],[-1,0.57]];
const diamond = [[0,-1],[1,0],[0,1],[-1,0]];

// Twelve sloping petals around the well. Continue the outer joints down
// the sides of the dais, breaking the rim into alternating sizes of block.
function pavement() {
    pillar([0,0,0], [[-0.72961,3.11,2.76,deep],[-0.57,3.12,2.77,slate],
        [-0.24,3.08,2.7,pine],[-0.18,2.53,2.18,deep]], 20, 1, 0.005);
    function stone(a, span, inner, outer, slope, profile) {
        const outline = [[-0.96,0],[-1,0.85],[-0.81,1],[0.84,1],[1,0.88],[0.96,0]];
        loft(profile.map(([y, s, paint]) => outline.map(([u,v]) => {
            const r = inner+(outer-inner)*(0.5+s*(v-0.5));
            const angle = a+span*u*s;
            const p = [0.02+sin(angle)*r, y-slope*(r-inner), 0.872*cos(angle)*r];
            return vertex(p, scale(rgb(paint), 0.94-0.08*u+0.07*cos(7*a+v*3.3)));
        })));
    }
    for (let i=0; i<24; ++i) {
        const a = i*PI/12, y = -0.176+0.018*sin(i*11);
        stone(a, 0.128, 1.97, 3.245+0.012*sin(i*4), 0.005, [
            [-0.723,0.974,deep], [y-0.09,1,i%2 ? rock : slate],
            [y-0.023,0.93,i%2 ? mint : rock], [y,0.79,i%2 ? 0xa5a575 : slate],
        ]);
        const out = [sin(a),0,cos(a)], tangent = [cos(a),0,-sin(a)];
        if (i%2 === 0) {
            relief([2.71*sin(a),y,2.38*cos(a)], scale(tangent,0.21), scale(out,-0.265),
                diamond, [[1,-0.055,pine],[0.96,0.013,mint],[0.63,0.05,rock],[0.38,0.037,pine]]);
        }
    }
    part(shrine, 'Well • Split granite rim');
    for (let i=0; i<12; ++i) {
        const a = i*PI/6;
        stone(a,0.258,0.29,2.12,0.085, [
            [-0.20,0.87,deep], [-0.045,1,slate], [0.015,0.96,mint], [0.022,0.78,0x96a072],
        ]);
        const across = [cos(a),0,-0.876*sin(a)], inward = [-sin(a),0.085,-0.876*cos(a)];
        relief([1.36*sin(a),-0.064,1.191*cos(a)],scale(across,0.225),scale(inward,0.53),diamond,
            [[1,-0.039,slate],[0.92,0.019,i%3 ? 0x717d52 : 0xb8bc82],
             [0.52,0.026,i%3 ? mint : sun],[0.33,0.018,rock]]);
    }
    loft([[0.41,-0.132,deep],[0.376,0.009,slate],[0.292,0.05,sun],[0.209,0.032,mint],
        [0.172,-0.075,pine],[0.155,-0.162,ink]].map(([r,y,c]) =>
        arc(16,a => vertex([sin(a)*r,y,cos(a)*r],c))), true);
    part(shrine, 'Well • Sunburst and throat');
}

// Incised spiral with a broad root tapering towards the central curl.
function scroll(origin, u, v, size, colors) {
    const path = [], steps = size < 0.24 ? 10 : 12;
    for (let j=0; j<=steps; ++j) {
        const t = j/steps, r = (1-0.9*t)*size, a = 8.8*t-1.73;
        const p = add(add(origin,u,r*cos(a)),v,r*sin(a));
        const w = (0.165-0.094*t)*size;
        path.push([...p,w,colors[j<2 ? 0 : j<9 ? 1 : 2],w*0.71]);
    }
    sweep(path,4,unit(cross(u,v)));
}

pavement();

// Eyes are animated by the game. Build the carvings around the bridge of
// each nose, leaving the sloped sockets open for the original glowing eyes.
function guardian(side) {
    const main = side === 0;
    const name = main ? 'Elder' : side < 0 ? 'West sentinel' : 'East sentinel';
    const origin = main ? [0,4.54,-1.975] : [1.8*side,2.078,-1.079];
    const angle = -0.625*side;
    const size = main ? 1 : 0.555;
    function place([x,y,z]) {
        const u = x+0.065*side*max(0,y);
        return add(origin,[u*cos(angle)+z*sin(angle), y, z*cos(angle)-u*sin(angle)],size);
    }
    const base = main ? -5.22 : -4.21;
    const shift = main ? -0.89 : -0.57;
    pillar([0,0,shift], [
        [base,0.86,0.92,deep], [base+0.14,0.99,0.96,rock],
        [-4.02,0.88,0.91,mint], [-3.95,0.7,0.73,deep], [-3.78,0.74,0.77,rock],
        [-3.53,0.95,0.94,slate], [-3.41,1.11,1,0xa4ae78],
        [-3.18,1.04,0.92,rock], [-2.55,0.79,0.72,slate],
    ], main ? 10 : 8,0.54);
    pillar([0,0,-0.92], [
        [-3.42,0.79,0.74,deep],[-3.15,0.92,0.84,rock],[-2.39,0.83,0.82,slate],
        [-1.36,1,0.78,rock],[-0.59,0.87,0.793,pine],[-0.27,0.69,0.71,deep],
        [0.05,0.68,0.69,ink],[0.34,0.73,0.73,deep],[0.72,0.75,0.74,slate],
    ],main ? 12 : 10,0.88);
    // A long, dark tear either side of the raised nose.
    for (const s of [-1,1]) {
        relief([s*0.43,-1.4,-0.2],[0.39,0,-s*0.22],[0,1.02,0.058],
            cut,[[1,-0.18,pine],[1,0.074,deep],[0.83,0.142,pine]]);
        // The larger, outward eye on each sentinel sits on a flatter cut.
        const recess = main ? 0.177 : s === side ? 0.02 : 0.197;
        relief([s*0.26,main ? 0.012 : 0.054,-0.12-recess-(s === side ? 0.05 : 0)],
            [main ? 0.341 : 0.401,s*0.074,-s*recess],[0,main ? 0.269 : 0.331,0],
            cut,[[1.08,-0.11,slate],[1.06,0.042,deep],[0.83,0.049,ink]]);
        relief([s*0.37,main ? 0.484 : 0.64,-0.23],[0.4,s*0.15,-s*0.21],[0,0.144,0],
            cut,[[0.92,-0.25,deep],[1,0.1,pine],[0.72,0.158,rock]]);
    }
    part(shrine,name+' • Plinth and sockets',place);

    if (main) {
        pillar([0,0,0.18], [
            [-2.52,0.48,0.48,deep],[-2.34,0.67,0.66,slate],[-2.07,0.68,0.8,rock],
            [-1.96,0.56,0.81,0xacb681],[-1.58,0.37,0.76,0x839463],
            [-0.73,0.245,0.61,0xb7be85,0,-0.09],[-0.418,0.114,0.27,sun,0,-0.3],
            [-0.24,0.055,0.129,slate,0,-0.317],
        ], 10,0.67);
        for (const s of [-1,1]) {
            relief([s*0.81,-1.86,-0.98],[0,0,-s*0.7],[0,1.53,0],cut,
                [[1,-0.23,deep],[1,0.09,0x7c8b68],[0.91,0.18,mint],[0.72,0.2,rock]]);
            relief([s*0.37,-2.214,0.851],[0.142,-s*0.052,-s*0.099],[0,0.076,0.041],oval(6),
                [[1,-0.105,pine],[1,0.027,slate],[0.86,0.044,deep],[0.67,0.029,ink]]);
            relief([s*0.546,-1.23,-0.107],[0.119,0,-s*0.073],[0,0.56,0.034],diamond,
                [[1,-0.09,pine],[0.88,0.034,patina],[0.53,0.051,slate]]);
            scroll([s*1.02,-1.17,-1],[0,0,-s],[0,1,0],0.45,[deep,pine,deep]);
        }
        relief([0,-3.18,-0.06],[0.86,0,0],[0,0.71,-0.2],diamond,
            [[1,-0.25,slate],[1,0.18,rock],[0.83,0.28,mint],[0.4,0.39,rock]]);
        relief([0,-3.18,0.338],[0.441,0,0],[0,0.366,-0.124],diamond,
            [[1,-0.146,pine],[1,0.031,slate],[0.82,0.049,mint],[0.62,0.051,patina],
             [0.48,0.046,deep],[0.31,0.072,pine]]);
        for (const s of [-1,1]) {
            relief([s*0.428,-4.266,-0.019],[0.186,0,-s*0.06],[0,0.215,0],diamond,
                [[1,-0.094,deep],[1,0.03,rock],[0.7,0.061,mint],[0.42,0.052,slate]]);
        }
    } else {
        // Smaller faces carry a curled beak in place of the long nose.
        relief([0,-1.34,0.05],[0.71,0,0],[0,1.13,0.1],cut,
            [[0.7,-0.69,deep],[1,0.12,pine],[0.88,0.45,mint],[0.77,0.53,rock]]);
        scroll([0,-1.32,0.59],[side,0,0],[0,1,0.09],0.75,[deep,pine,0x3e6656]);
    }
    part(shrine,name+' • Nose and shell cuts',place);

    // Three tiers of hewn rock with a narrow blue-green band below the cap.
    pillar([0,0,-0.85], [
        [0.16,0.45,0.59,deep],[0.51,0.78,0.86,slate],[0.94,0.8,0.89,0x95a576],
        [1.073,0.83,0.9,mint],[1.14,0.7,0.77,deep],
        [1.41,0.77,0.82,main ? patina : slate],[1.85,0.85,0.86,deep],
    ],main ? 10 : 8,0.56);
    relief([0,main ? 0.884 : 0.969,-0.078],[0.62,0,0],[0,0.55,0.12],cut,
        [[0.9,-0.3,slate],[1,0.15,rock],[0.88,0.239,mint],[0.52,0.267,0x93a878]]);
    relief([0,0.88,0.187],[0.339,0,0],[0,0.378,0.075],diamond,
        [[1,-0.092,slate],[0.95,0.029,rock],[0.82,0.062,mint],[0.59,0.054,pine],[0.38,0.083,patina]]);
    if (main) {
        for (const s of [-1,1]) {
            scroll([s*0.435,1.455,-0.054],[s*0.92,0,-0.27],[0,1,0],0.236,[deep,patina,mint]);
            sweep([[s*0.89,2.83,-0.47,0.097,rock],[s*1.19,2.0,-0.64,0.113,deep],
                [s*1.04,1.82,-0.72,0.091,pine],[s*1.32,1.4,-0.76,0.061,slate],
                [s*1.22,1.09,-0.62,0.046,deep],[s*0.95,1.0,-0.47,0.024,rock]],6);
        }
        relief([0,1.48,-0.025],[0.25,0,0],[0,0.315,0],diamond,
            [[1,-0.13,deep],[1,0.061,patina],[0.66,0.113,mint],[0.25,0.17,sun]]);
    }
    const top = main ? 2.91 : 2.17;
    // A rough, broken edge where the moss grows over the weathered cap.
    loft([[1.126,0.81,deep],[0.93,0.99,pine],[0.86,1.044,mint],[0.776,1.022,slate],
        [0.645,1.047,rock],[0.29,1.118,mint],[0.257,1.148,pine],
        [0.179,1.17,0x678539],[0.058,1.092,0x9ca945],[0,0.76,0x789043]]
        .map(([depth,r,tone],j) => arc(main ? 18 : 12, a => {
            const droop = (j===5 || j===6 || j===7) ? 0.095*sin(5*a+side)+0.041*sin(8*a) : 0;
            const radius = r+0.036*sin(5*a+0.25)+0.025*cos(4*a+0.37);
            const p = [radius*round(sin(a),0.67),top-depth+droop+0.049*sin(a+side),
                -0.81+radius*0.958*round(cos(a),0.66)];
            return vertex(p,scale(rgb(tone),0.93+0.136*cos(6*a)));
        })));
    if (main) for (const s of [-1,1]) {
        relief([s*0.461,2.406,0.157],[0.266,0,-s*0.088],[0,0.172,0.012],diamond,
            [[1,-0.117,slate],[1,0.068,pine],[0.8,0.092,rock],[0.5,0.109,mint]]);
    }
    part(shrine,name+' • Chiseled crown',place);
    moss(side*0.53-0.34,top-0.061,-0.16,main ? 0.18 : 0.21,side+0.14);
    if (main) {
        moss(0.66,top-0.096,-0.63,0.148,1.6);
    }
    part(shrine,name+' • Lichen',place);
}

for (const side of [0,-1,1]) guardian(side);

// The little stones nearest the player look up and across the well.
for (const side of [-1,1]) {
    const place = ([x,y,z]) => [side*(2.338-z), 0.584+y, 0.16+side*x];
    pillar([0,0,-0.267], [
        [-0.818,0.49,0.434,deep],[-0.689,0.47,0.429,slate],[-0.47,0.369,0.398,rock],
        [-0.255,0.317,0.381,mint],[-0.128,0.276,0.32,rock],[0.028,0.264,0.167,deep],
        [0.141,0.178,0.158,ink],[0.18,0.171,0.142,rock],
    ],8,0.67);
    relief([0,0.011,-0.118],[0.307,0,0],[0,0.134,-0.077],cut,
        [[0.84,-0.15,deep],[1,0.018,slate],[0.88,0.025,ink]]);
    pillar([0,0,-0.25],[[0.11,0.167,0.172,deep],[0.326,0.194,0.198,rock],
        [0.413,0.168,0.179,0xb2c9a2]],8,0.56);
    for (const s of [-1,1]) {
        scroll([s*0.394,-0.447,-0.207],[0,0,-s],[0,1,0],0.162,[slate,pine,deep]);
    }
    part(shrine, (side < 0 ? 'West' : 'East')+' • Lookout',place);
}

const bark = 0x442738, cedar = 0x8b764f, timber = 0xc6b071;
const red = 0xb9281d, vermilion = 0xff6e31, cherry = 0x651e26;
const plum = 0x362438, umber = 0x643e39, ochre = 0xba7441, copper = 0xe79c50;
const bronze = 0x915222, gold = 0xe1a344, cream = 0xffeb98;
const stone = 0x82524a, clay = 0x9d6651, vein = 0xce9264;
const bone = 0xebd388, ivory = 0xffefb2;

// A square post hewn from one trunk. The two pale collars and faded red
// glyphs wrap around all four faces of the gate.
pillar([0,0,-0.772],[
    [0,0.639,0.641,bark],[0.076,0.674,0.687,cedar],[0.203,0.658,0.665,timber],
    [0.625,0.493,0.531,cedar],[0.764,0.43,0.48,bark],[0.783,0.416,0.444,bronze],
    [0.84,0.428,0.45,cream],[0.94,0.405,0.448,gold],[0.97,0.39,0.427,bark],
    [1.09,0.458,0.455,cedar],[1.72,0.43,0.479,0x8d8363,-0.018,0.02],
    [2.03,0.466,0.482,timber],[2.62,0.406,0.461,cedar],[2.98,0.383,0.39,bark],
    [3.018,0.438,0.425,bronze],[3.09,0.445,0.434,cream],[3.17,0.425,0.435,gold],
    [3.24,0.379,0.409,bark],[3.32,0.389,0.388,plum],
],20,0.305,0.015);
part(gate,'Gatepost • Weathered cypress');

for (let i=0; i<4; ++i) {
    const a = i*PI/2, u = [cos(a),0,-sin(a)], n = [sin(a),0,cos(a)];
    const at = (x,y,z) => add(add([0,y,-0.772],u,x),n,z);
    for (const s of [-1,1]) {
        relief(at(s*0.212,0.383,0.592),scale(u,0.218),add([0,0.136,0],n,-0.047),diamond,
            [[1,-0.064,cherry],[0.95,0.017,red],[0.45,0.038,vermilion]]);
        for (let j=0; j<2; ++j) {
            const p = at(s*(0.16+0.097*j),1.65+0.228*sin(a+s*j),0.451-0.008*j);
            relief(p,scale(u,0.036),[0,0.51-0.17*j,0],diamond,
                [[1,-0.052,bark],[0.94,0.019,cedar],[0.46,0.046,timber]]);
        }
    }
    const glyph = [[-0.334,2.284],[-0.099,2.435],[0.24,2.32],[0.321,2.086],
        [0.121,1.955],[-0.211,1.996],[-0.254,2.143],[-0.11,2.245],[0.121,2.156]];
    sweep(glyph.map(([x,y], j) =>
        [...at(x,y,0.469-0.24*x*x),j===0||j===8 ? 0.021 : 0.069,j%3 === 2 ? vermilion : red,0.031]),5,n);
    relief(at(0.04,1.79,0.482),scale(u,0.117),[0,0.277,0],diamond,
        [[1,-0.076,cherry],[1,0.022,red],[0.63,0.042,vermilion]]);
}
part(gate,'Gatepost • Ochre trail signs');

// Swept-back temples, a pitched brow and small ruby eyes. The reverse is
// carved too, with a pair of curling whorls above the neck.
pillar([0,0,-0.507],[
    [3.06,0.324,0.415,bark,0,-0.122],[3.28,0.379,0.462,stone,0,-0.09],
    [3.55,0.42,0.509,clay],[3.83,0.485,0.59,stone,0,0.115],
    [4.16,0.565,0.637,umber,0,0.245],[4.28,0.499,0.579,vein,0,0.287],
    [4.397,0.485,0.536,plum,0,0.296],[4.57,0.456,0.51,stone,0,0.32],
    [4.758,0.386,0.425,clay,0,0.39],[4.858,0.29,0.342,plum,0,0.382],
],12,0.75,0.012);
for (const s of [-1,1]) {
    const axis = [0.204,0,-s*0.107];
    relief([s*0.338,4.204,0.242],axis,[0,0.38,0],cut,
        [[0.89,-0.16,plum],[1.11,0.046,umber],[0.91,0.111,clay],[0.61,0.132,vein]]);
    relief([s*0.159,4.436,0.393],[0.162,s*0.096,-s*0.049],[0,0.123,0],cut,
        [[0.79,-0.098,plum],[1,0.068,cherry],[0.77,0.097,0x2a1221]]);
    relief([s*0.148,4.441,0.491],[0.103,s*0.063,-s*0.023],[0,0.079,0],diamond,
        [[0.86,-0.042,cherry],[1,0.013,0xed301f],[0.36,0.049,0xffb237]]);
    relief([s*0.29,4.689,0.278],[0.309,s*0.156,-s*0.168],[0,0.094,0.015],cut,
        [[1,-0.21,plum],[1.03,0.095,umber],[0.9,0.183,ochre],[0.76,0.206,copper]]);
    relief([s*0.24,4.063,-0.827],[0,0.322,0.067],[0.201,s*0.024,s*0.086],cut,
        [[0.94,-0.186,stone],[1,0.054,umber],[0.83,0.111,clay]]);
    scroll([s*0.255,4.071,-0.949],[s,0,s*0.39],[0,1,0.21],0.177,[plum,umber,ochre]);
}
part(gate,'Pachyderm • Brow, eyes and ears');

// The trunk curls down, then up into a flared bell. Recess the two
// nostrils behind its copper lip.
sweep([
    [0,4.489,0.24,0.153,plum,0.133],[0,4.341,0.341,0.202,clay,0.154],
    [0,4.228,0.364,0.245,vein,0.163],[0,4.161,0.386,0.249,stone,0.187],
    [0,4.04,0.447,0.312,clay,0.225],[0,3.877,0.433,0.363,clay,0.262],
    [0,3.68,0.368,0.372,stone,0.294],[0,3.554,0.31,0.313,umber,0.249],
    [0,3.49,0.26,0.308,vein,0.245],[0,3.43,0.217,0.29,stone,0.232],
    [0,3.258,0.078,0.251,clay,0.208],[0,3.159,0.008,0.225,umber,0.19],
    [0,3.111,-0.022,0.237,vein,0.2],[0,3.038,-0.057,0.196,stone,0.183],
    [0,2.889,-0.082,0.178,clay],[0,2.709,-0.032,0.161,stone],
    [0,2.595,0.099,0.149,umber],[0,2.55,0.205,0.154,vein],
    [0,2.53,0.311,0.151,stone],[0,2.549,0.462,0.16,clay],
    [0,2.61,0.605,0.177,vein],[0,2.69,0.715,0.203,stone],
    [0,2.794,0.788,0.258,clay],[0,2.922,0.847,0.388,stone],
    [0,2.962,0.865,0.422,vein],[0,3.012,0.889,0.401,ochre],
    [0,3.055,0.911,0.307,stone],
],12);
relief([0,3.049,0.91],[0.315,0,0],[0,0.14,-0.269],oval(12,0.79),
    [[1,-0.082,umber],[1.02,0.029,copper],[0.84,0.061,vein],[0.675,0.059,umber],[0.5,0.02,plum]]);
relief([0,3.862,0.618],[0.257,0,0],[0,0.365,0.065],cut,
    [[0.91,-0.166,stone],[0.98,0.022,umber],[0.83,0.084,vein],[0.68,0.091,clay]]);
scroll([0,3.852,0.715],[1,0,0],[0,1,0.178],0.192,[plum,umber,stone]);
for (const s of [-1,1]) {
    relief([s*0.096,3.067,0.918],[0.073,0,0],[0,0.059,-0.099],oval(8),
        [[1,-0.035,stone],[0.96,0.025,ochre],[0.74,0.024,plum],[0.47,0.013,ink]]);
    sweep([[s*0.269,4.128,0.458,0.018,stone],[s*0.296,3.996,0.545,0.038,ochre],
        [s*0.328,3.857,0.508,0.045,vein],[s*0.302,3.673,0.473,0.033,clay],
        [s*0.237,3.526,0.395,0.021,umber]],6);
}
part(gate,'Pachyderm • Trumpet');

for (const s of [-1,1]) {
    const path = [
        [0.325,4.048,0.014,0.226,plum],[0.431,4.063,0.136,0.272,umber],[0.468,4.061,0.168,0.278,vein],
        [0.507,4.054,0.212,0.275,bronze],[0.543,4.033,0.237,0.284,gold],
        [0.561,4.016,0.26,0.269,cream],[0.582,3.99,0.27,0.245,gold],
        [0.597,3.965,0.273,0.204,bronze],[0.634,3.9,0.246,0.218,bone],
        [0.689,3.815,0.171,0.209,ivory],[0.751,3.694,0.054,0.161,0xbca96f],
        [0.781,3.648,0.012,0.17,0x947150],[0.797,3.62,-0.015,0.166,bone],
        [0.816,3.574,-0.05,0.149,bone],[0.907,3.432,-0.127,0.129,ivory],
        [1.049,3.285,-0.13,0.123,bone],[1.179,3.123,-0.069,0.118,0xc6b578],
        [1.273,2.961,0.058,0.104,bone],[1.29,2.811,0.198,0.098,ivory],
        [1.244,2.668,0.353,0.085,bone],[1.137,2.537,0.53,0.081,0xcfb774],
        [0.991,2.458,0.662,0.068,bone],[0.825,2.426,0.769,0.054,ivory],
        [0.699,2.46,0.84,0.049,bone],[0.636,2.554,0.868,0.026,ivory],
        [0.646,2.671,0.872,0.009,0xfff7d3],
    ];
    sweep(path.map(([x,y,z,r,c]) => [s*x,y+0.046*s*sin(y*3),z+0.027*s,r,c]),
        10,[0,0,1],{rings:15,axis:[s,-1,0]});
    part(gate,(s<0 ? 'West' : 'East')+' • Hooked tusk and brass socket');
}

// Tilt the top of the broken branch towards the traveler. Concentric
// rings reveal the pale end grain above a jade and gilt headdress.
sweep([
    [0,4.599,-0.201,0.33,bark],[0,4.727,-0.091,0.383,bronze],
    [0,4.79,-0.017,0.406,gold],[0,4.866,0.054,0.379,deep],
    [0,5.026,0.227,0.417,pine],[0,5.186,0.367,0.386,patina],
    [0,5.22,0.406,0.384,pine],[0,5.254,0.451,0.397,mint],
    [0,5.39,0.585,0.328,pine],[0,5.537,0.757,0.32,slate],
    [0,5.613,0.84,0.334,bronze],[0,5.649,0.879,0.335,bone],
],12,[0,-1,1],{rings:12,axis:[0,1,1]});
relief([0,5.662,0.89],[0.341,0,0],[0,0.243,-0.231],oval(12,0.85),
    [[0.94,-0.061,ochre],[1,0.006,cream],[0.85,0.028,timber],
     [0.72,0.031,bone],[0.58,0.035,timber],[0.37,0.038,bone],[0.21,0.04,ochre]]);
relief([0,4.954,0.768],[0.252,0,0],[0,0.309,0.284],diamond,
    [[0.99,-0.19,deep],[1,0.018,bronze],[0.79,0.049,gold],
     [0.53,0.059,cream],[0.45,0.054,deep],[0.31,0.078,patina]]);
for (const s of [-1,1]) {
    sweep([[s*0.295,4.607,0.264,0.025,bronze],[s*0.339,4.83,0.426,0.036,gold],
        [s*0.323,5.026,0.578,0.039,mint],[s*0.217,5.159,0.817,0.023,pine]],6);
}
part(gate,'Pachyderm • Jade crest and end grain');

display('shrine',shrine,[-3.20553,-0.72961,-3.92260],[3.24378,7.703,2.80872],
    [-2.345,0.14,0],0.216,1);
display('elephant_gate',gate,[-4.0265,-16.06087,-1.45518],[-1.27022,-10.13268,1.37524],
    [3.64,0.48,0],-0.514,1.329);

const ground = [[-95,-95,-0.006],[95,-95,-0.006],[95,95,-0.006],[-95,95,-0.006]];
mesh('Studio floor',ground,[[0,1,2],[0,2,3]],ground.map(() => rgb(0x322b38)));
studio([0,0,4.16],15.96,[0,-1,0.267]);
C.scene.view_settings.exposure = -1.37;
for (const screen of bpy.data.screens) {
    for (const area of screen.areas) {
        if (area.type === 'VIEW_3D') area.spaces.active.shading.color_type = 'VERTEX';
    }
}
C.scene.cycles.device = 'CPU';
C.scene.render.threads_mode = 'FIXED';
C.scene.render.threads = 4;
await ba.session.save({path: params.out + '/shrines.blend'});
const shot = await ba.render.frame({path: params.out + '/shrines.png'});
return {file:shot.path, counts, validation:await ba.scene.validate({})};
