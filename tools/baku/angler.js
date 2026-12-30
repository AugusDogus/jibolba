// Nightmare Angler. Work in bind-space millimetres, Y up, Z out of the mouth.
// Each rigid batch keeps its own reach, even on the short side of the grin.
import bpy from 'bpy';
import { start, mesh, publish, studio } from './studio.js';

start();
const { sin, cos, PI, min, max } = Math;
const rgb = c => [c >> 16, (c >> 8) & 255, c & 255];
const add = (a, b, k = 1) => a.map((x, i) => x + k*b[i]);
const mix = (a, b, t) => add(a, add(b, a, -1), t);
const unit = a => a.map(x => x/Math.hypot(...a));
const cross = ([x,y,z], [u,v,w]) => [y*w-z*v, z*u-x*w, x*v-y*u];
const place = ([x,y,z]) => [x/1000, -z/1000, y/1000];
const parts = new Map();

// Sections are wound around the tangent, with the crest facing the guide.
// Close both ends, then fit the individual carving before grouping by joint.
function carve(bone, name, bounds, guide, section, rings, tip, seed) {
    const points = [], faces = [], colors = [];
    const n = section.length;
    const first = rings[0];
    const glint = rgb(bone > 15 ? 0xc4c5f4 : 0xffebd0), shadow = rgb(0x140c26);
    points.push(first.p);
    colors.push(rgb(first.color));
    for (let i = 0; i < rings.length; ++i) {
        const {p, axis, width, depth, color} = rings[i];
        const u = unit(cross(guide, axis)), v = cross(axis, u);
        for (let j = 0; j < n; ++j) {
            const [x, y, stroke] = section[j];
            const k = 1 + 0.035*sin(2*j + seed + 0.43*i);
            points.push(add(add(p, u, x*width*k), v, y*depth*k));
            const light = stroke*(0.70+0.30*cos(0.69*i+j+seed)) + 0.045*sin(2*i+seed+3*j);
            colors.push(mix(rgb(color), light > 0 ? glint : shadow, Math.abs(light)));
            const a = 1+i*n+j, b = 1+i*n+(j+1)%n;
            if (i === 0) faces.push([0,b,a]);
            else faces.push([a-n,b-n,b], [a-n,b,a]);
            if (i === rings.length-1) faces.push([a,b,1+rings.length*n]);
        }
    }
    points.push(tip);
    colors.push(rgb(rings[rings.length-1].color));
    const lo = [0,1,2].map(i => min(...points.map(p => p[i])));
    const hi = [0,1,2].map(i => max(...points.map(p => p[i])));
    const fitted = points.map(p => place(p.map((x,i) =>
        bounds[i] + (bounds[i+3]-bounds[i])*(x-lo[i])/(hi[i]-lo[i]))));
    const ob = mesh(name, fitted, faces, colors);
    if (!parts.has(bone)) parts.set(bone, []);
    parts.get(bone).push(ob);
    return ob;
}

// Fluted plum horns. The two hooks bend back at different heights. Narrow
// bands interrupt the long strokes just above the root and inside the elbow.
const flutes = Array.from({length: 16}, (_,j) => {
    const a = j*PI/8 + 0.12;
    const r = [1.04, 0.93, 1, 0.99][j%4];
    return [r*cos(a), r*sin(a), [-0.04,-0.38,0.13,-0.09,0.26,-0.42,0.09,-0.08][j%8]];
});
function horn(side, bounds, path, tip) {
    const rings = path.map(([x,y,z,width,depth,color], i) => {
        const p = [x,y,z];
        const before = i ? path[i-1].slice(0,3) : p;
        const after = path[i+1]?.slice(0,3) ?? tip;
        return {p, axis:unit(add(after,before,-1)), width,depth,color};
    });
    return carve(15, 'Hook | '+side, bounds, [0,0,1], flutes, rings, tip, tip[0]);
}
const short = horn('Short', [-310.4,1545.2,-151.7, -85.1,1913.2,27.1], [
    [-175,1597,-61, 89,90,0x211127],
    [-186,1616,-65, 93,90,0x391835],
    [-206,1639,-71, 84,78,0x552740],
    [-216,1652,-74, 73,70,0x351732],
    [-224,1662,-76, 75,71,0x704454],
    [-237,1684,-78, 63,64,0x553341],
    [-249,1710,-79, 54,60,0x714c56],
    [-249,1739,-74, 48,55,0x896270],
    [-241,1765,-66, 39,48,0x76505c],
    [-222,1787,-54, 34,43,0x633946],
    [-194,1801,-41, 29,37,0x462438],
    [-177,1808,-32, 23,32,0x2d182b],
    [-163,1817,-26, 23,30,0x563249],
    [-151,1832,-20, 19,24,0x30142b],
    [-148,1851,-17, 16,21,0x422035],
    [-152,1872,-17, 12,16,0x61394d],
    [-165,1892,-20, 10,12,0x966471],
    [-181,1903,-26, 7,8,0x65394b],
    [-194,1907,-32, 3,4,0x361c32],
], [-206,1907,-36]);
const tall = horn('Tall', [39.1,1545.2,-153.4, 303.2,1980.4,21.7], [
    [190,1599,-61, 91,90,0x211127],
    [200,1618,-66, 92,91,0x401e33],
    [216,1645,-74, 87,86,0x5d3145],
    [221,1658,-76, 79,79,0x341732],
    [226,1669,-78, 81,80,0x774955],
    [234,1696,-81, 68,72,0x533043],
    [237,1727,-82, 62,67,0x704856],
    [232,1755,-79, 58,65,0x875f6b],
    [219,1780,-74, 49,58,0x815861],
    [197,1803,-66, 42,53,0x704153],
    [168,1824,-54, 36,49,0x5d364b],
    [131,1837,-37, 30,41,0x4c253a],
    [105,1846,-27, 25,35,0x33162c],
    [83,1856,-17, 25,32,0x5d3446],
    [63,1875,-11, 21,27,0x2c1227],
    [56,1898,-9, 17,22,0x3e2135],
    [56,1921,-9, 15,17,0x5b3749],
    [64,1947,-12, 12,14,0x8c626e],
    [76,1964,-18, 9,11,0x976978],
    [89,1973,-24, 5,6,0x542b40],
], [104,1980,-30]);

// A broad back, a narrow ridge and two knife edges. Keep a darker lip
// under the crown and pull the glint out along one side of the ridge.
const blade = [
    [1,0,-0.09],[0.91,0.42,0.08],[0.52,0.77,-0.18],[0.23,0.91,0.06],
    [0.08,1.09,0.46],[-0.1,0.94,-0.15],[-0.65,0.59,0.10],[-1,0,0.02],
    [-0.88,-0.24,-0.25],[-0.44,-0.70,-0.14],[0.13,-0.88,-0.02],[0.72,-0.51,-0.19],
];
const gold = [
    [0,0.86,0x9d4b21],[0.056,1,0xdb832e],[0.14,0.98,0xf6b942],
    [0.26,0.86,0xf5c357],[0.38,0.79,0xffde78],[0.54,0.66,0xd99f3a],
    [0.69,0.52,0xffdb71],[0.84,0.29,0xffe98d],[0.94,0.11,0xfff2b3],
];
const ink = [
    [0,0.88,0x39283f],[0.09,1,0x796885],[0.18,1.02,0x645777],
    [0.33,0.90,0x57516c],[0.47,0.76,0x484360],[0.56,0.63,0x332d4b],
    [0.69,0.46,0x302e53],[0.83,0.26,0x1c1939],[0.94,0.12,0x100c27],
];
function hook(bone, name, bounds, root, tip, bow, width, depth, guide, paint) {
    const line = add(tip, root, -1);
    const rings = paint.map(([t,r,color]) => {
        const p = add(mix(root,tip,t), bow, 4*t*(1-t));
        // Keep the buried end square to the socket as the point curls away.
        const axis = unit(add(line,bow,(4-8*t)*min(1,0.4+2*t)));
        return {p,axis,width:width*r,depth:depth*r,color};
    });
    return carve(bone,name,bounds,guide,blade,rings,tip,root[0]);
}

// Jaw order from the long front pair towards each cheek. Root, tip,
// displacement at mid-length and half-widths are independent of the bite.
function fang(side, index, bounds, root, tip, bow, width, depth) {
    const reflect = ([x,y,z]) => [side*x,y,z];
    const box = side > 0 ? bounds : [-bounds[3],bounds[1],bounds[2],-bounds[0],bounds[4],bounds[5]];
    hook(6, (side > 0 ? 'Left' : 'Right')+' | Fang '+index, box,
         reflect(root), reflect(tip), reflect(bow), width, depth, [0,0,1], gold);
}
fang(-1,1,[26.6,588.3,565,150,840,697.1],[87,827,620],[129,588,573],[4,0,60],61,48);
fang( 1,1,[41.2,649.6,582.1,132.5,835.8,679.9],[86,826,623],[117,650,588],[3,0,44],45,36);
fang(-1,2,[196.9,704.6,557.7,260.3,829.1,620.8],[225,823,586],[240,705,558],[9,0,29],29,24);
fang( 1,2,[196.9,726,557.7,260.3,828.6,620.8],[225,823,586],[240,726,558],[9,0,29],29,24);
fang(-1,3,[313.8,683.7,445.5,396.6,872.4,522.8],[339,860,494],[371,684,446],[22,0,30],30,26);
fang( 1,3,[313.8,728.6,445.5,396.6,871.9,522.8],[339,863,494],[371,729,446],[22,0,30],30,26);
fang(-1,4,[412.4,767.9,319.6,521.2,929.5,400.9],[436,912,366],[499,768,320],[31,12,26],29,33);
fang( 1,4,[410.8,739.2,315.5,530.3,933.1,405],[436,912,367],[506,740,316],[36,14,29],34,36);
for (const side of [-1,1]) {
    fang(side,5,[453.9,893.5,228.1,531.2,985.2,299.6],[471,968,271],[518,894,229],[17,13,9],23,28);
    fang(side,6,[467.4,989.5,147.3,534.1,1061.2,208],[480,1042,181],[523,990,148],[16,8,4],22,27);
    fang(side,7,[455.8,1104,82.1,521.1,1144.2,133.2],[462,1127,109],[521,1104,83],[9,10,8],19,24);
}

// Each foot has a pair of heel spurs and four splayed toes. Only the toes
// follow the second joint. Mirror across the body, not across the foot.
function talon(bone, label, bounds, root, tip, radius) {
    for (const side of [1,-1]) {
        const box = side > 0 ? bounds : [-bounds[3],bounds[1],bounds[2],-bounds[0],bounds[4],bounds[5]];
        const joint = side > 0 ? bone : bone+8;
        const reflect = ([x,y,z]) => [side*x,y,z];
        const bow = [0,0.39*(root[1]-tip[1]),0];
        hook(joint, joint+' | '+label, box, reflect(root), reflect(tip), bow,
             radius, radius*0.94, [0,1,0], ink);
    }
}
talon(38,'Inner spur',[-43.7,1.8,0.8,75.8,73.7,74.9],[60,54,50],[-43,2,2],28);
talon(38,'Outer spur',[315.5,1.8,0.8,435.1,73.7,74.9],[332,54,50],[435,2,2],28);
talon(39,'Inner barb',[-54.5,-6.2,174.7,82.7,81.7,278.7],[67,57,209],[-54,-6,278],35);
talon(39,'Outer barb',[320.3,-6.2,174.7,457.5,81.7,278.7],[336,57,209],[457,-6,278],35);
talon(39,'First toe',[80.9,-13.1,276.3,181.2,88.5,441],[145,60,297],[82,-13,441],39);
talon(39,'Second toe',[218,-13.1,279.4,309.8,88.5,441.6],[256,60,294],[303,-13,442],39);
talon(42,'Inner spur',[-28.3,4,-433.2,83.7,71.4,-363.7],[68,53,-387],[-28,4,-433],26);
talon(42,'Outer spur',[308.3,4,-433.2,420.4,71.4,-363.7],[324,53,-387],[420,4,-433],26);
talon(43,'Inner barb',[-45.2,-0.2,-275.7,76.9,75.6,-201.7],[68,54,-244],[-45,0,-205],31);
talon(43,'Outer barb',[327.8,-2,-285.3,460.7,80.3,-206.4],[336,57,-251],[460,-2,-212],34);
talon(43,'First toe',[37.2,-3.9,-193.3,141.3,79.4,-67.4],[115,56,-171],[38,-4,-67],31);
talon(43,'Second toe',[235.4,-5.3,-184.4,343.9,81.6,-55.9],[263,57,-162],[344,-5,-56],34);

const counts = {};
for (const [bone, objects] of parts) counts[bone] = publish('angler_'+bone, objects);

// Display the two hooks and the grin above four footprints. All transforms
// from here on are studio-only, leaving the exports in the game's bind pose.
function stage(name, objects, offset, scale, tilt, turn) {
    const group = bpy.data.objects.new(name, null);
    C.scene.collection.objects.link(group);
    group.empty_display_size = 0.045;
    group.location = offset;
    group.scale = [scale,scale,scale];
    group.rotation_euler = [tilt,0,turn];
    for (const ob of objects) ob.parent = group;
}
stage('Crown', [short,tall], [-0.55,0,-2.047],1.35,0,-0.08);
stage('Bite', parts.get(6), [0.463,0.42,-0.565],0.975,-0.09,0.06);
for (const [i,bone] of [46,50,42,38].entries()) {
    const side = bone > 43 ? -1 : 1;
    const rear = bone === 42 || bone === 50;
    stage('Foot '+bone, [...parts.get(bone), ...parts.get(bone+1)],
          [0.514*(i-1.5)-0.19*side, rear ? -0.23 : -0.06, rear ? -0.55 : -0.15],
          0.94,1.04,0);
}
const wall = [[-3,0.55,-2],[3,0.55,-2],[3,0.55,2],[-3,0.55,2]];
mesh('Studio backdrop',wall,[[0,1,2],[0,2,3]],wall.map(() => rgb(0x273542)));
studio([0,0,0],2.14,[0,-1,0]);
C.scene.view_settings.exposure = -0.96;
C.scene.cycles.device = 'CPU';
C.scene.render.threads_mode = 'FIXED';
C.scene.render.threads = 4;
for (const screen of bpy.data.screens) {
    for (const area of screen.areas) {
        if (area.type === 'VIEW_3D') area.spaces.active.shading.color_type = 'VERTEX';
    }
}
await ba.session.save({path: params.out+'/angler.blend'});
const shot = await ba.render.frame({path: params.out+'/angler.png'});
return {file: shot.path, counts, validation: await ba.scene.validate({})};
