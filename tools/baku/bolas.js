// Three river stones and their carved pickup. The bindings are drawn in
// millimetres, Z up, with the origin at the foot of the little handgrip.
import bpy from 'bpy';
import { start, mesh, publish, studio } from './studio.js';

start();
const { PI, cos, sin, max, min } = Math;
const circle = (n, f) => Array.from({length: n}, (_, i) => f(i * 2*PI/n, i));
const add = (a, b, t = 1) => a.map((v, i) => v + b[i]*t);
const mix = (a, b, t) => a.map((v, i) => v + (b[i] - v)*t);
const mul = (a, k) => a.map(v => v*k);
const unit = a => mul(a, 1/Math.hypot(...a));
const cross = ([x,y,z],[u,v,w]) => [y*w-z*v, z*u-x*w, x*v-y*u];
const rgb = c => typeof c === 'number' ? [c >> 16, c >> 8 & 255, c & 255] : c;
const tint = (c, k) => mul(rgb(c), k);
const up = [0,0,1], front = [0,-1,0];
const ink = 0x23192a, pitch = 0x371e29, hide = 0x682d23, russet = 0x96472c;
const copper = 0xc7743a, ochre = 0xe3a052, flax = 0xffd388;
const slate = 0x494656, moss = 0x777f73, pearl = 0xc6cca7;

// Rings wind around the tangent of each stroke. Close both ends, including
// the ones tucked inside the stone, so the clasps can be moved as units.
function sculpt(name, rows, bounds) {
    const points = [], colors = [], faces = [];
    function vertex([p, c]) {
        colors.push(rgb(c));
        return points.push(p) - 1;
    }
    const rings = rows.map(row => row.map(vertex));
    const n = rings[0].length;
    for (let k = 1; k < rows.length; k++) {
        const a = rings[k-1], b = rings[k];
        for (let i = 0; i < n; ++i) {
            const j = (i+1)%n;
            const rim = [a[i],a[j],b[j],b[i]];
            // Small planes of dry-brushed colour on the water-worn rock.
            // A narrow fillet lets each plane catch a different light.
            const stroke = cos(4.39*i+4.12*k+sin(1.56*i+k));
            if (bounds && k > 1 && k < rows.length-1 && stroke > -.84) {
                const mean = mul(rim.map(v => points[v]).reduce((a,b) => add(a,b)), .25);
                const u = add(points[b[j]],points[a[i]],-1);
                const v = add(points[b[i]],points[a[j]],-1);
                const relief = mul(unit(cross(u,v)),Math.hypot(...u)*.011);
                const flat = rim.map((index,l) => {
                    const p = add(mix(points[index],mean,.135),relief);
                    const pigment = .98 + .088*stroke + .048*cos(i+k+l);
                    return vertex([p,tint(colors[index],pigment)]);
                });
                for (let m = 0; m < 4; ++m) {
                    const l = (m+1)%4;
                    faces.push([rim[m],rim[l],flat[l]], [rim[m],flat[l],flat[m]]);
                }
                faces.push([flat[0],flat[1],flat[2]], [flat[0],flat[2],flat[3]]);
            } else {
                faces.push([a[i],a[j],b[j]], [a[i],b[j],b[i]]);
            }
        }
    }
    for (const end of [0, rings.length-1]) {
        const rim = rings[end];
        const mean = data => mul(rim.map(i => data[i]).reduce((a,b) => add(a,b)), 1/n);
        const center = vertex([mean(points), mean(colors)]);
        for (let i = 0; i < n; ++i) {
            const j = (i+1)%n;
            faces.push(end ? [rim[i],rim[j],center] : [rim[j],rim[i],center]);
        }
    }
    // Shape the individual stones to their own extents, keeping the
    // centre of the joint and the three different arm lengths intact.
    if (bounds) {
        for (let i = 0; i < 3; i++) {
            const column = points.map(p => p[i]);
            const lo = min(...column), hi = max(...column);
            for (const p of points)
                p[i] = bounds[0][i] + (p[i]-lo)/(hi-lo) * (bounds[1][i]-bounds[0][i]);
        }
    }
    return mesh(name, points.map(p => mul(p, .001)), faces, colors);
}

function sweep(name, path, sides = 9, guide = up, phase = 0) {
    return sculpt(name, path.map(([center, w, h, color, roll = 0], i) => {
        const d = unit(add(path[min(i+1,path.length-1)][0], path[max(i-1,0)][0], -1));
        const u = unit(cross(guide,d)), v = cross(d,u);
        return circle(sides, (a, j) => {
            const x = w*cos(a+phase), y = h*sin(a+phase);
            const p = add(add(center, u, x*cos(roll)-y*sin(roll)), v, x*sin(roll)+y*cos(roll));
            return [p, tint(color, .95 + .14*sin(a+phase) + .074*cos(5*j+i*.55))];
        });
    }));
}

function lathe(name, base, d, profile, sides = 10, guide = up) {
    return sweep(name, profile.map(([z,r,c]) => [add(base,d,z), r,r,c]), sides, guide);
}

// The leather changes from a folded strip to a flared boot at the stone.
// A raised welt along each edge continues under the turns of waxed cord.
function sling(name, center, phase) {
    const root = [0,4.5,86], d = unit(add(center, root, -1));
    const width = unit(cross(up,d)), high = cross(d,width);
    const joint = add(center,d,-96);
    const section = [
        [-1,0,.50],[-.84,-.72,.92],[-.55,-.74,.68],[0,-.88,.86],[.52,-.68,.65],
        [.85,-.70,.96],[1,0,.66],[.87,.68,1.41],[.61,.74,.70],[-.15,.91,1.09],
        [-.64,.70,.77],[-.87,.77,1.30],
    ];
    const path = [
        [0,13,hide],[.07,17,pitch],[.13,13,hide],[.2,11,russet],
        [.32,10,0x7b3428],[.52,10.5,0x8e412d],[.64,10,0x74342a],
        [.78,11,russet],[.86,12,hide],[1,15,pitch],
    ];
    function bend(t) {
        const lift = sin(PI*t)*(18+9*cos(3*t+phase));
        return add(add(mix(root,joint,t),high,lift),width,7*sin(PI*t)*cos(4*t+phase));
    }
    const band = sculpt(name+' • Folded sling', path.map(([t,w,c]) => {
        const roll = .47*sin(6*t+phase);
        const p = bend(t);
        return section.map(([x,y,s]) => {
            const a = x*w, b = y*w*.85;
            return [add(add(p,width,a*cos(roll)-b*sin(roll)),high,a*sin(roll)+b*cos(roll)),tint(c,s)];
        });
    }));
    const collar = lathe(name+' • Leather cup', center,d,[
        [-159,10,pitch],[-156,14,hide],[-151,16,copper],[-145,15,russet],[-130,16,hide],
        [-124,21,russet],[-116,28,copper],[-107,33,hide],[-104,40,pitch],
        [-100,42,russet],[-96,42,ochre],[-92,44,hide],[-82,37,pitch],
    ], 12);
    const tie = lathe(name+' • Yoke',bend(.118),unit(add(bend(.17),bend(.07),-1)),[
        [-11,14,pitch],[-8,17,russet],[-6,17,ochre],[1,16,hide],[6,15,copper],[9,12,pitch],
    ],8);
    const parts = [band,collar,tie];
    for (let i = 0; i < 3; ++i) {
        const a = -.09 + .08*i;
        parts.push(lathe(name+' • Whipping '+(i+1),add(center,d,-147+8*i),unit(add(d,width,a)),[
            [-5,14,pitch],[-3,18,i === 1 ? copper : russet],
            [1,19,i === 1 ? flax : ochre],[4,17,hide],[5,14,pitch],
        ],8));
    }
    // A pair of brass studs through the seam.
    for (const side of [-1,1]) {
        parts.push(lathe(name+' • Rivet', add(center,d,-114),mul(high,side),[
            [20,6,pitch],[30,10,pitch],[33,9,copper],[35,7,flax],[36,4,ochre],
        ],8,width));
    }
    return parts;
}

// A cut spiral with a dark bed and one pale lip. Both ends taper off
// before the chisel reaches the broken edge of the flat.
function whorl(name, center, radius, axis, phase) {
    const u = [1,0,0], v = cross(axis,u);
    const path = [];
    for (let i = 0; i <= 25; ++i) {
        const t = i/25, a = phase + 8.7*t, r = radius*(.029+.337*t);
        const p = add(add(center,u,r*cos(a)),v,r*sin(a));
        const w = radius*(.009 + .042*sin(PI*t)**.55 + .009*t);
        const side = unit(add(mul(u,-sin(a)*.337-8.7*r/radius*cos(a)),v,cos(a)*.337-8.7*r/radius*sin(a)));
        path.push([[-1,-3,slate],[1,-3,slate],[1,1,moss],[.68,1.9,pearl],
                   [.39,1.45,0x3a4148],[-1,1,0x484758]]
            .map(([x,y,c]) => [add(add(p,side,w*x),axis,y),c]));
    }
    return sculpt(name+' • Spiral',path);
}

function stone(name, lo, hi, phase) {
    const center = mix(lo,hi,.5);
    const rings = [
        [-1,.448,0x939c91],[-.98,.505,0xb7b89f],[-.905,.648,0x78867e],
        [-.62,.881,0x757d82],[-.21,.98,0x59636c],[.14,1,0x777875],
        [.52,.91,0x808c86],[.80,.734,0x9aa594],[.965,.548,0x9da698],[1,.454,0x899989],
    ];
    const joint = unit(add([0,4.5,86],center,-1));
    const body = sculpt(name+' • River stone', rings.map(([h,r,c],k) => circle(15,(a,j) => {
        const angle = a + .118*sin(4*a + phase)*r + .07*sin(2*k+a+phase);
        const tap = cos(3*a+phase+1.3*h);
        const radius = r*(1 + .038*tap + .045*cos(5*a-2*h+phase));
        const z = h + .103*(1-h*h)*sin(4*a+phase+k*.65);
        const p = [radius*cos(angle),radius*sin(angle),z];
        const toward = Math.hypot(...add(p,joint,-1));
        const paint = tint(c,1+.055*tap+.075*cos(4*j+1.8*k+phase));
        return [p, mix(paint,rgb(ink),max(0,.9-1.26*toward))];
    })), [lo,hi]);
    return [body, whorl(name,[center[0],center[1],hi[2]],96,up,phase),
            whorl(name,[center[0],center[1],lo[2]],96,mul(up,-1),phase+.5),
            ...sling(name,center,phase)];
}

function grip() {
    const base = [0,4.5,0];
    const core = lathe('Grip • Heel and pommel',base,up,[
        [3.177,8,hide],[5,13,copper],[8,16,flax],[13,18,ochre],[16,19,russet],
        [19,16,hide],[21,12,pitch],[27,13,hide],[61,14,russet],[67,18,pitch],
        [75,23,hide],[87,26,russet],[101,28,hide],[108,24,copper],
        [110,18,ochre],[113,12,pitch],[114,9,flax],[116,4,ochre],
    ],12,front);
    const wraps = [];
    for (let i = 0; i < 5; ++i) {
        const lean = i%2 === 0 ? .19 : .10;
        wraps.push(lathe('Grip • Stitch '+(i+1),add(base,up,25+9*i),unit([lean,.09,1]),[
            [-6,11,pitch],[-3,15,hide],[1,16,russet],[4,15,copper],[5,12,hide],
        ],9,front));
    }
    for (const h of [70,78]) {
        wraps.push(lathe('Grip • Knot',add(base,up,h),up,[
            [-5,17,pitch],[-2,23,copper],[1,24,flax],[5,22,russet],
        ],10,front));
    }
    return [core,...wraps];
}

const weapon = [
    ...grip(),
    ...stone('River',[-655.455,-92,165],[-467,106,352.042],.6),
    ...stone('Reed',[268,-434.027,100],[465.431,-235,297],2.22),
    ...stone('Reef',[76,318,44],[261,506.507,235],4.66),
];
const counts = {bolas: publish('bolas',weapon)};
// The Dream Tower prop has another rest orientation on its single bone.
for (const part of weapon) {
    part.rotation_euler = [PI/2,0,0];
    part.location = [.0026,-.000011,-.002258];
}
counts.prop_bolas = publish('prop_bolas',weapon);
for (const part of weapon) {
    part.rotation_euler = [0,0,0];
    part.location = [0,0,0];
}

// The loose pickup has a squint, a crooked bite and a big chipped nose.
// Carve the face from the front. Depth follows the curvature of the stone.
function head() {
    const parts = [];
    const dome = [
        [-154,48,0x5e6468],[-145,74,0x838f86],[-121,108,0x8c938d],
        [-72,140,0x7c8880],[-27,154,0x999d8e],[20,155,0x879287],
        [61,145,0x97a192],[95,124,0x798580],[118,101,0x5e6363],
        [135,74,0x3f3f48],[146,46,0x38343d],
    ];
    parts.push(sculpt('Pickup • Stone',dome.map(([depth,r,c],k) => circle(20,(a,i) => {
        const tap = .035*sin(3*a+k*.5) + .023*cos(6*a-k*.3);
        const v = a + .065*cos(4*a+k*.6) + .111*sin(k*1.47+a);
        const x = r*(1+tap)*cos(v), z = r*(1+tap)*sin(v);
        const d = depth + (k === 0 ? 0 : 10*cos(5*a+1.1*k));
        return [[x,-d,z],tint(c,1 + .205*z/154 + .053*sin(i*4+k*1.5))];
    })),[[-157.021,-147,-.493],[157.438,154,303.46]]));
    parts.push(whorl('Pickup',[0,154,151],100,[0,1,0],.5));

    function cut(name, outline, profile, crown = .004) {
        let area = 0;
        for (let i = 0; i < outline.length; ++i) {
            const [x,y] = outline[i], [u,v] = outline[(i+1)%outline.length];
            area += x*v-u*y;
        }
        if (area < 0) outline.reverse();
        const middle = mul(outline.reduce((a,b) => add(a,b)),1/outline.length);
        parts.push(sculpt('Pickup • '+name,profile.map(([d,k,c]) => outline.map((p,j) => {
            const [x,z] = mix(middle,p,k);
            const light = 1 + .006*(z-middle[1]) + .054*cos(j*4);
            return [[x,-d+crown*x*x,z],tint(c,light)];
        }))));
    }

    const bone = 0xd9d5ae, old = 0x89876b;
    cut('Grimace',[[-116,108],[-90,121],[-45,131],[29,140],[86,137],[106,124],
        [68,116],[9,99],[-50,91],[-94,91]],[
        [92,.76,slate],[144,1,slate],[152,.95,ink],[153,.69,0x291d2b],
    ]);
    parts.push(sweep('Pickup • Crooked lip',[
        [[-104,-106,110],4,4,slate],[[-86,-128,116],7,6,old],
        [[-45,-150,121],8,6,bone],[[-7,-156,126],8,7,old],
        [[37,-153,133],9,7,bone],[[72,-134,130],8,6,old],[[100,-111,121],5,4,slate],
    ],8));
    for (const [x,z,w,h] of [[-84,104,10,16],[-38,107,13,22],[3,111,11,16],[26,116,9,18]]) {
        cut('Chipped tooth',[[x-w,z+14],[x+w,z+12],[x+w-1,z-h+4],[x+2,z-h],[x-w+3,z-h+3]],[
            [135,.77,slate],[153,1,old],[160,.92,bone],[162,.63,0xbbb699],
        ]);
    }
    for (const s of [-1,1]) {
        const raised = s > 0;
        const offset = raised ? 0 : -9;
        const mirror = poly => poly.map(([x,z]) => [s*x,z+offset]);
        cut('Cheek',mirror([[12,159],[85,176],[125,155],[113,125],[61,130],[23,136]]),[
            [77,.77,slate],[138,1,slate],[150,.96,0x899081],[154,.73,0x888572],
        ]);
        const eye = mirror([[16,177],[34,192],[80,184],[115,156],[98,137],[66,137],[29,147]]);
        cut('Socket',eye,[[80,.8,slate],[154,1,0x383139],[159,.95,ink],[161,.7,0x37373d]]);
        cut('Squint',eye,[[142,.8,slate],[161,.82,old],[166,.74,bone],[169,.52,0xe2dfbc]]);
        const x = s*(raised ? 62 : 54), z = 162 + offset;
        cut('Pupil',circle(9,a => [x+8*cos(a),z+(raised ? 10 : 8)*sin(a)]),[
            [161,.68,slate],[171,1,0x514445],[174,.85,ink],[175,.62,0x1b1723],
        ]);
        cut('Brow',mirror([[1,208],[34,235],[98,205],[130,169],[121,150],[81,173],[34,180],[5,178]]),[
            [54,.90,slate],[138,1,0x686d64],[164,.97,0x62645f],[172,.84,0xadb29c],[173,.63,0x939b87],
        ]);
    }
    cut('Nose',[[-20,191],[9,198],[25,185],[40,146],[26,134],[-18,128],[-36,141]],[
        [127,.65,slate],[166,1,0x5d5c55],[185,1.06,0x9a9a7f],
        [201,.91,0xb4b395],[206.963,.63,0xb3b594],
    ],0);
    for (const x of [-15,16]) {
        cut('Nostril',circle(7,a => [x+5.5*cos(a),144+5*sin(a)]),[
            [188,.75,slate],[204,1,0x787065],[206.8,.8,0x38323a],
        ],0);
    }
    return parts;
}

// A triangular hardwood peg with a doubled cord, a short binding and
// two ends that kick apart where the knot pulls tight.
function lashing() {
    const bark = 0x50402f, cane = 0x9b8045, straw = 0xdebc6d;
    const foot = [0,43,246.922], d = unit([0,67,94]);
    const peg = sweep('Pickup • Hardwood toggle',[
        [foot,24,23,bark],[add(foot,d,50),30,26,bark],[add(foot,d,57),32,29,cane],
        [add(foot,d,80),26,23,bark],[add(foot,d,102),28,24,cane],
        [add(foot,d,111),31,21,bark],[add(foot,d,114),31,20,straw],
        [add(foot,d,115),25,16,0xa99554],
    ],3,up,PI/2);
    const knot = [-89,121,265];
    const cords = [
        [add(foot,d,84),[-10,102,331],[-38,108,309],[-63,115,291],knot,[-110,136,246],[-130,152.052,231]],
        [add(foot,d,89),[5,131,306],[0,145,291],[-31,137,282],knot,[-116,127,249],[-144,116,223]],
    ];
    const parts = [peg];
    for (const rope of cords) {
        parts.push(sweep('Pickup • Plait',rope.map((p,i) => [p,i === 6 ? 6 : 9,7,
            [bark,cane,straw,cane,bark,cane,straw][i],i*.6]),7));
    }
    const along = unit([-1,.16,-.76]);
    for (const i of [-1,0,1]) {
        parts.push(lathe('Pickup • Binding',add(knot,along,i*9),along,[
            [-6,10,bark],[-3,15,cane],[1,16,straw],[5,14,bark],[6,10,pitch],
        ],9));
    }
    return parts;
}

const pickup = [...head(),...lashing()];
counts.bola_head = publish('bola_head',pickup);

// Turn the weapon over to display the grip, resting it on the three
// stones. Keep both exports editable independently in the studio.
function group(name, parts, location, rotation) {
    const root = bpy.data.objects.new(name,null);
    C.scene.collection.objects.link(root);
    root.empty_display_size = .07;
    root.location = location;
    root.rotation_euler = rotation;
    for (const part of parts) part.parent = root;
}
group('Bolas',weapon,[-.115,0,.3003],[PI+.1089,.0972,.25]);
group('Carved pickup',pickup,[.475,-.17,.0415],[-.65,0,-.37]);
const ground = [[-8,-8,0],[8,-8,0],[8,8,0],[-8,8,0]];
mesh('Studio floor',ground,[[0,1,2],[0,2,3]],ground.map(() => rgb(0x30273d)));
studio([-.056,0,.134],1.64,[0,-1,1.2]);
C.scene.view_settings.exposure = -1.52;
C.scene.cycles.device = 'CPU';
C.scene.render.threads_mode = 'FIXED';
C.scene.render.threads = 4;
for (const screen of bpy.data.screens) {
    for (const area of screen.areas) {
        if (area.type === 'VIEW_3D') area.spaces.active.shading.color_type = 'VERTEX';
    }
}
await ba.session.save({path:params.out+'/bolas.blend'});
const shot = await ba.render.frame({path:params.out+'/bolas.png'});
return {file:shot.path, counts, validation:await ba.scene.validate({})};
