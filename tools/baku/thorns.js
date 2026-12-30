// The nightmare brambles split into two plaits at the roots. Farther up
// the hook both plaits fly off together. Work in the game's Y-up space.
import bpy from 'bpy';
import { start, mesh, publish, studio } from './studio.js';

start();
const { PI, cos, sin, min, max } = Math;
const rad = PI / 180;
const add = (a, b, t = 1) => a.map((x, i) => x + t*b[i]);
const mix = (a, b, t) => a.map((x, i) => x + t*(b[i] - x));
const unit = a => a.map(x => x / Math.hypot(...a));
const cross = ([x,y,z], [a,b,c]) => [y*c-z*b, z*a-x*c, x*b-y*a];
const rgb = c => [c >> 16, (c >> 8) & 255, c & 255];
const sat = x => max(0, min(1, x));
const studioPoint = ([x,y,z]) => [x,-z,y];

// Loft a closed skin from a series of counterclockwise cross sections.
function sweep(name, foot, rows, tip, scales = []) {
    const positions = [], colors = [], faces = [];
    function vertex([p, c]) {
        colors.push(c);
        return positions.push(p)-1;
    }
    const start = vertex(foot), end = vertex(tip);
    const rings = rows.map(row => row.map(vertex));
    const n = rings[0].length;
    const last = rings[rings.length-1];
    for (let i = 0; i < n; ++i) {
        const j = (i+1)%n;
        faces.push([start,rings[0][j],rings[0][i]], [last[i],last[j],end]);
    }
    // Join across the shorter diagonal on the inside of a tight bend.
    const span = (i,j) => Math.hypot(...add(positions[i],positions[j],-1));
    function strip(u,v,w,x) {
        if (span(u,x) < span(v,w)) faces.push([u,v,x],[u,x,w]);
        else faces.push([u,v,w],[v,x,w]);
    }
    for (let k = 0; k < rings.length-1; ++k) {
        const a = rings[k], b = rings[k+1];
        for (let i = 0; i < n; ++i) {
            const j = (i+1)%n;
            if (!scales[k] || i < 10 || i > 12) strip(a[i],a[j],b[i],b[j]);
        }
        // Pinch a dark crescent into the green rib. Both ends disappear
        // into the two grooves on either side of the lighter belly.
        if (scales[k]) {
            const [[c,d],[e,f]] = scales[k].map(pair => pair.map(vertex));
            faces.push([a[10],a[11],b[10]], [a[11],c,b[10]], [c,d,b[10]], [d,b[11],b[10]]);
            strip(a[11],a[12],c,e);
            strip(c,e,d,f);
            strip(d,f,b[11],b[12]);
            faces.push([a[12],a[13],b[13]], [a[12],b[13],e], [e,b[13],f], [f,b[13],b[12]]);
        }
    }
    return {name, positions, colors, faces};
}

// Catmull-Rom through the hand-placed bends, taper and turn of the bark.
function sample(path, t) {
    const last = path.length-1;
    const i = min(last-1, Math.floor(t)), s = t-i;
    const b = path[i], c = path[i+1];
    const a = path[i-1] ?? mix(b,c,-1), d = path[i+2] ?? mix(c,b,-1);
    return b.map((x, k) => x + 0.5*s*((c[k]-a[k]) + s*((2*a[k]-5*x+4*c[k]-d[k])
        + s*(3*x-3*c[k]+d[k]-a[k]))));
}

function frame({path, guide}, t) {
    const [x,y,z,r,twist] = sample(path,t);
    const before = sample(path,max(0,t-0.005)), after = sample(path,min(path.length-1,t+0.005));
    const axis = unit(add(after,before,-1).slice(0,3));
    const right = unit(cross(axis,guide)), front = cross(right,axis);
    const radial = a => add(front.map(x => x*cos(a)),right,sin(a));
    return {p:[x,y,z], r, axis, radial, roll:twist*rad};
}

// Each path has [x, y, z, girth, twist in degrees]. The cuts list the
// end of each section and which two pieces travel with its bark. Spines
// are placed by bend, angle and reach, with a piece ID for loose barbs.
const crook = {
    guide: [0,0,1],
    path: [
        [-1.24,-4.64, 0.62,1.15,-17], [-1.16,-3.24, 0.31,1.64,  8],
        [-1.25,-1.52,-0.27,1.60, 28], [-1.44, 0.37,-0.56,1.21, 42],
        [-1.39, 1.92,-0.39,0.93, 69], [-1.04, 3.42,-0.04,0.68,105],
        [-0.17, 4.94, 0.03,0.48,132], [ 0.32, 6.32,-0.53,0.40,174],
        [ 0.49, 7.63,-1.34,0.47,209], [ 0.03, 8.91,-1.58,0.43,238],
        [-1.33, 9.70,-1.15,0.35,276], [-2.41, 9.53,-0.74,0.23,305],
        [-2.65, 8.73,-0.08,0.13,339], [-2.33, 8.18, 0.66,0.035,375],
    ],
    cuts: [[2,6,5], [4,3,4], [6,2,2], [8,1,1], [13,0,0]],
    spines: [
        [0.52,230,0.41], [0.84,55,0.49], [1.09,157,0.55], [1.38,-30,0.47],
        [1.59,-106,0.47,7], [1.91, 88,0.51,8], [2.34,194,0.57], [2.58,22,0.47],
        [2.98,-138,0.48], [3.45,-24,0.40], [3.79,118,0.54], [4.07,-84,0.42],
        [4.45, 69,0.62], [4.68,186,0.45], [5.04,-42,0.47], [5.47,96,0.41],
        [5.87,-125,0.52], [6.31,57,0.53], [6.56,196,0.53], [7.07,-93,0.72],
        [7.38,115,0.57], [7.73, 9,0.62], [8.17,92,0.68], [8.49,218,0.62],
        [8.88,-76,0.71], [9.27,68,0.59], [9.70,-27,0.70], [9.95,194,0.73],
        [10.46,88,0.75], [10.83,-63,0.56], [11.21,174,0.69], [11.58,42,0.76],
    ],
};

const arch = {
    guide: [0,0,1],
    path: [
        [-1.46,-0.11,-0.21,1.41,-30], [-1.47, 1.33,-0.42,1.98,  0],
        [-1.38, 2.88,-0.67,1.83, 21], [-1.05, 4.56,-0.66,1.67, 40],
        [-0.51, 6.48,-0.68,1.62, 70], [-0.56, 8.07,-0.57,1.44,107],
        [-1.51, 9.76,-0.28,1.29,139], [-2.52,11.16,-0.01,1.23,163],
        [-4.12,12.11, 0.03,1.00,197], [-6.04,12.70,-0.99,0.85,224],
        [-7.75,11.99,-1.92,0.68,255], [-9.22,10.65,-1.63,0.50,287],
        [-10.21,9.31,-0.27,0.37,315], [-10.45,8.67,1.43,0.24,338],
        [-10.19,8.62,1.91,0.13,365], [-9.84,8.88,1.75,0.04,378],
    ],
    cuts: [[2,8,9], [4,6,7], [6,4,5], [7.5,3,3], [9.5,2,2], [11.25,1,1], [15,0,0]],
    spines: [
        [0.78,-84,0.46], [1.03,69,0.47], [1.37,-8,0.48], [1.68,188,0.49],
        [1.89,-34,0.53], [2.38,126,0.47], [2.77,-65,0.46], [3.32,42,0.46],
        [3.65,202,0.50], [4.03,-109,0.62], [4.44,84,0.59], [4.78,-11,0.54],
        [5.20,168,0.52], [5.68,-73,0.51], [6.23,96,0.68], [6.53,11,0.56],
        [6.92,199,0.57], [7.36,-91,0.52], [7.77,63,0.57], [8.18,169,0.52],
        [8.46,-27,0.49], [8.88,109,0.66], [9.34,-76,0.67], [9.64,38,0.57],
        [10.04,174,0.64], [10.4,-60,0.70], [10.79,93,0.69], [11.08,-19,0.60],
        [11.56,215,0.64], [11.99,-73,0.66], [12.36,68,0.73], [12.84,163,0.61],
    ],
};

// The low coil's break pieces use the orientation of Brk_ThornBShape.
// The standing ThornC models turn the entire coil by 55 degrees.
const coil = {
    guide: [0,1,0],
    path: [
        [ 3.52, 0.22, 1.99,1.02, 21], [ 2.41, 1.47, 1.65,1.36, 49],
        [ 0.89, 2.36, 1.37,1.38, 67], [-0.81, 2.81, 1.03,1.20, 96],
        [-2.14, 2.42, 0.21,1.04,125], [-2.76, 1.78,-1.18,0.89,158],
        [-2.45, 1.22,-2.67,0.73,181], [-1.44, 0.66,-3.42,0.60,218],
        [-0.15, 0.45,-3.72,0.50,244], [ 0.91, 0.52,-3.46,0.47,284],
        [ 1.64, 0.55,-2.75,0.37,312], [ 1.79, 0.51,-1.67,0.24,345],
        [ 1.44, 0.49,-0.94,0.14,371], [ 0.98, 0.54,-0.86,0.08,392],
        [ 0.68, 0.64,-1.04,0.03,410],
    ],
    cuts: [[1.5,7,8], [3,5,6], [4.5,3,4], [6.75,2,2], [8.5,1,1], [14,0,0]],
    spines: [
        [0.52,17,0.44], [0.81,191,0.51], [1.04,-60,0.52], [1.37,110,0.53,9],
        [1.74,23,0.52], [2.03,-86,0.49], [2.41,182,0.48], [2.69,95,0.61,10],
        [3.02,-12,0.48], [3.43,-103,0.53], [3.84,106,0.62], [4.17,14,0.51],
        [4.63,157,0.49], [4.92,-64,0.48], [5.28,37,0.51], [5.55,120,0.60,11],
        [5.98,-91,0.54], [6.31,202,0.51], [6.58,16,0.51], [6.89,116,0.53,12],
        [7.26,-43,0.56], [7.68,213,0.61], [8.03,29,0.52], [8.37,104,0.57],
        [8.82,-89,0.65], [9.19,170,0.56], [9.60,14,0.66], [9.96,-101,0.67],
        [10.30,119,0.69], [10.69,14,0.61], [11.05,174,0.70], [11.44,-11,0.61],
    ],
};

const [ink, indigo, pine, teal, jade, lime, mint] =
    [0x111329, 0x1e344f, 0x1d4c49, 0x3f737f, 0x509367, 0x95c984, 0xadd5bd].map(rgb);
const [loam, olive, brass, gold, pearl] =
    [0x292d2e, 0x555633, 0x98894f, 0xdec77a, 0xffefac].map(rgb);

// Unequal ribs twist together. The broadest one carries a wash of
// jade across the belly, the finer ribs catch a much cooler sidelight.
// Angle around a plait, radius, value and amount of green.
const bark = [
    [-151,0.81,0.12,0.2], [-123,0.94,0.18,0.3], [-101,1.00,0.41,0.6],
    [ -83,1.04,0.73,0.6], [ -67,0.96,0.33,0.2], [ -58,0.85,0.07,0.1],
    [ -45,0.99,0.39,0.1], [ -32,1.06,0.78,0.1], [ -18,0.98,0.43,0.0],
    [  -6,0.87,0.12,0.1], [   3,0.99,0.43,0.5], [  23,1.07,0.76,0.9],
    [  43,1.04,0.71,1.0], [  58,0.95,0.33,0.6], [  70,0.89,0.07,0.3],
    [  83,0.99,0.51,0.1], [  98,1.02,0.61,0.3], [ 121,0.94,0.22,0.3],
    [ 154,0.86,0.12,0.1],
];

function plait(name, vine, t0, t1, side) {
    const rows = [], scales = [];
    const steps = 4*(t1-t0);
    const poles = [];
    for (let k = 0; k <= steps; ++k) {
        const t = t0 + (t1-t0)*k/steps;
        const {p, r, radial, roll, axis} = frame(vine, t);
        const turn = roll + PI*side;
        const out = radial(turn), across = radial(turn+PI/2);
        const center = add(p,out,r*0.32);
        const edge = bark.map(([degrees, radius, tone, green]) => {
            const a = degrees*rad;
            const ripple = sin(10.7*t + 6.9*cos(a-0.43) + side*3);
            const stroke = cos(4.7*t + 3*a + side) + 0.72*sin(7.1*t - 2.7*a + side*4);
            const angle = a + 0.23*sin(2.3*t+side+0.38*a) + 0.044*sin(t*6.7-a);
            const width = r * radius * (1 + 0.057*stroke + 0.044*ripple*green);
            const fold = r * (0.030*cos(a*4.5-1.88) + 0.016*sin(3.6*t + 2*a));
            const q = add(add(add(center,axis,fold),out,0.70*width*cos(angle)),across,0.86*width*sin(angle));
            const light = sat(tone + 0.128*stroke + 0.20*ripple*green + 0.065*cos(t+7*a));
            const mid = mix(teal,jade,green);
            let c = mix(ink, mix(indigo,pine,green), sat(light*2.7));
            c = mix(c,mid,sat((light-0.35)*3.1));
            c = mix(c,mix(mint,lime,green),sat((light-0.66)*2.6));
            return [q,c];
        });

        if (k && t <= 9 && ((4*t+side)%3 !== 0)) {
            const before = rows[rows.length-1];
            scales[rows.length-1] = [11,12].map(i => {
                const [a,c] = before[i], [b,d] = edge[i];
                const q = 0.36 + 0.11*sin(4*t+i+side);
                const shade = mix(c,d,q);
                const crease = mix(mix(a,b,q),center,0.026);
                const ridge = mix(mix(a,b,q+0.23),center,-0.021);
                return [[crease,mix(shade,indigo,0.44)], [ridge,mix(shade,lime,0.49)]];
            });
        }

        // Inset the cut faces to leave a hairline seam. Torn fibres and a
        // growth ring become visible only when the two pieces pull apart.
        if (k === 0 || k === steps) {
            const inward = k ? -1 : 1;
            const inner = add(center,axis,inward*0.058*r);
            const ring = edge.map(([q],i) => {
                const f = sin(5*i+t);
                return [mix(inner,q,0.49 + 0.05*f),mix(indigo,teal,0.59+0.28*f)];
            });
            const lip = edge.map(([q,c],i) => [
                mix(add(q,axis,inward*0.032*r),inner,0.08), mix(ink,c,0.31+0.19*cos(i+t)),
            ]);
            poles.push([inner,pine]);
            rows.push(...(k ? [edge,lip,ring] : [ring,lip,edge]));
        } else rows.push(edge);
    }
    return sweep(name, poles[0], rows, poles[1], scales);
}

// Sharp, slightly recurved teeth grow from a flared socket. The narrow
// doubled facets catch a straw-coloured glint even on the smallest barbs.
function barb(name, vine, t, az, reach) {
    const {p,r,axis,radial,roll} = frame(vine,t);
    const a = az*rad, out = radial(a), across = cross(out,axis);
    const depth = 0.90+0.12*cos(2*(a-roll));
    const root = add(p,out,r*depth);
    const span = r*reach*1.16, width = r*(0.29+0.062*cos(t*1.7));
    const bend = 0.17+0.21*cos(4.1*t+a), lean = 0.29*sin(3.2*t+a);
    function at(h) {
        return add(add(add(root,out,h*span),axis,span*h*(bend+0.21*h)),across,span*h*h*lean);
    }
    const profile = [
        [-0.65,0.50,ink,indigo], [-0.11,1.28,ink,pine], [0.10,1.04,indigo,teal],
        [0.16,0.89,loam,olive], [0.38,0.68,olive,brass], [0.76,0.26,brass,gold],
    ];
    const rows = profile.map(([h,size,dark,light]) =>
        [0,31,92,149,183,240,270,303].map((theta,i) => {
            const angle = theta*rad + 0.19*sin(t)*h;
            const w = size*width*(i%2 ? 0.83 : 1);
            const q = add(add(at(h),axis,w*cos(angle)),across,0.86*w*sin(angle));
            let c = mix(dark,light,[1,0.53,0.72,0.20,0.38,0,0.56,0.39][i]);
            if ((i === 0 || i === 6) && h > 0.17) c = mix(c,pearl,0.58*h);
            return [q,c];
        }));
    return sweep(name,[at(-0.76),ink],rows,[at(1.07),pearl]);
}

function grow(id, vine) {
    const pieces = [], spines = [];
    // Join the same rows across the cuts on the intact plant. This keeps
    // the bevels and normals of the cut faces off the unbroken surface.
    const skin = [0,1].map(side => plait(id + ' • Plait ' + side,vine,0,vine.path.length-1,side));
    function insert(i, part) {
        if (!pieces[i]) pieces[i] = [];
        pieces[i].push(part);
    }
    let from = 0;
    for (const [to, first, second] of vine.cuts) {
        for (const side of [0,1]) {
            const i = side ? second : first;
            insert(i, plait(id + ' • Stem ' + i + (side ? 'b' : 'a'),vine,from,to,side));
        }
        from = to;
    }
    for (const [t,az,reach,loose] of vine.spines) {
        const [,first,second] = vine.cuts.find(([end]) => t < end);
        const i = loose ?? (cos(az*rad-frame(vine,t).roll) > 0 ? first : second);
        const spine = barb(id + ' • Spine ' + i + ' (' + t + ')',vine,t,az,reach);
        insert(i,spine);
        spines.push(spine);
    }
    return {whole: skin.concat(spines),pieces};
}

// Rotate before fitting, as several of the level artists planted the same
// hook facing a different direction. Fit the entire vine as a unit.
const counts = {};
function exportVine(id, {whole,pieces}, bounds, degrees = 0, lean = false, breakId = '') {
    const a = degrees*rad;
    const rotate = ([x,y,z]) => [
        x*cos(a)-z*sin(a)-(lean ? 0.14*y : 0), y, z*cos(a)+x*sin(a)+(lean ? 0.11*y : 0),
    ];
    const all = whole.flatMap(part => part.positions.map(rotate));
    const fit = [0,1,2].map(i => {
        const coords = all.map(p => p[i]);
        const lo = min(...coords);
        const scale = (bounds[i+3]-bounds[i]) / (max(...coords)-lo);
        return x => bounds[i]+(x-lo)*scale;
    });
    const objects = new Map();
    function instance(part) {
        if (!objects.has(part)) {
            const pts = part.positions.map(p => studioPoint(rotate(p).map((x,k) => fit[k](x))));
            objects.set(part,mesh(part.name,pts,part.faces,part.colors));
        }
        return objects.get(part);
    }
    counts[id] = publish(id,whole.map(instance));
    if (!breakId) {
        for (const ob of objects.values()) {
            const data = ob.data;
            bpy.data.objects.remove(ob,{do_unlink:true});
            bpy.data.meshes.remove(data);
        }
        return;
    }

    const root = bpy.data.objects.new(id,null);
    C.scene.collection.objects.link(root);
    for (const ob of objects.values()) ob.parent = root;
    pieces.forEach((group,i) => {
        publish(breakId + '_' + i,group.map(instance));
        for (const part of group) {
            if (whole.includes(part)) continue;
            const ob = instance(part);
            ob.parent = root;
            ob.hide_render = true;
            ob.hide_viewport = true;
        }
    });
    return root;
}

const tall = grow('Crook',crook), bent = grow('Arch',arch), low = grow('Coil',coil);
exportVine('thorn_tent_a',tall,[-5.52094,-0.40040,-5.18081, 5.08361,30.78543,4.04328],55,true);
exportVine('thorn_tent_b',low,[-4.86757,-0.11243,-14.66553, 10.34620,8.54013,1.45043],75);
exportVine('thorn_tent_c',bent,[-4.12777,-0.08277,-4.97953, 5.82416,20.13293,12.54350],-100);
exportVine('thorn_c',low,[-4.06051,-0.00009,-8.29364, 3.25705,4.38874,0.67666],55);
const a = exportVine('thorn_a',tall,[-3.33496,-4.64237,-2.33195, 1.23766,10.23208,1.99543],0,false,'thorn_a');
const b = exportVine('thorn_b',bent,[-10.78366,-0.10891,-3.29524, 1.71752,13.75072,2.16562],0,false,'thorn_b');
const c = exportVine('thorn_c_brk',low,[-3.61361,-0.32823,-4.46619, 3.96094,4.06060,3.48182],0,false,'thorn_c');

// Stage the low coil beneath the canopy so all three hooks read in profile.
a.location = [-7.58,0,4.51];
b.location = [7.56,0.45,-0.09];
c.location = [-1.75,-0.98,2.53];
c.rotation_euler = [0.93,0.07,0.15];
c.scale = [1.14,1.14,1.14];
const floor = [[-60,-60,-0.01],[60,-60,-0.01],[60,60,-0.01],[-60,60,-0.01]];
mesh('Studio floor',floor,[[0,1,2],[0,2,3]],floor.map(() => rgb(0x3d3445)));
studio([-0.88,0,7.02],25.8,[0,-1,0.30]);
C.scene.view_settings.exposure = -1.30;
for (const screen of bpy.data.screens) {
    for (const area of screen.areas) {
        if (area.type == 'VIEW_3D') area.spaces.active.shading.color_type = 'VERTEX';
    }
}
C.scene.cycles.device = 'CPU';
C.scene.render.threads_mode = 'FIXED';
C.scene.render.threads = 4;
await ba.session.save({path: params.out + '/thorns.blend'});
const shot = await ba.render.frame({path: params.out + '/thorns.png'});
return {file: shot.path, counts, validation: await ba.scene.validate({})};
