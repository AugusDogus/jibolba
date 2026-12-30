// Wetstone Lake and Greenheart Forest. The intact traps and the thirteen
// pieces that fly off each one share the same carved and bound timbers.
import bpy from 'bpy';
import { start, mesh, publish, studio } from './studio.js';

start();
const { PI, sin, cos, min, max } = Math;
const turn = 2*PI;
const times = (n, make) => Array.from({length: n}, (_, i) => make(i));
const rgb = c => [c >> 16, c >> 8 & 255, c & 255];
const add = (p, v, k = 1) => p.map((x, i) => x + k*v[i]);
const sub = (a, b) => add(a, b, -1);
const mix = (a, b, k) => add(a, sub(b, a), k);
const cross = ([x,y,z], [u,v,w]) => [y*w-z*v, z*u-x*w, x*v-y*u];
const unit = v => {
    const length = Math.hypot(...v);
    return v.map(x => x/length);
};
const up = [0,0,1];

function fragment() {
    const points = [], colors = [], faces = [];
    function vertex(p, color) {
        colors.push(color);
        return points.push(p) - 1;
    }
    function join(bottom, top) {
        for (let i = 0; i < bottom.length; ++i) {
            const j = (i + 1) % bottom.length;
            if (typeof top === 'number') faces.push([bottom[i], bottom[j], top]);
            else faces.push([bottom[i], bottom[j], top[j]], [top[j], top[i], bottom[i]]);
        }
    }
    return {points, colors, faces, vertex, join};
}

// Keep the grain on the same side of a bent pole. On a length of rope
// the fixed reference points up and the section turns with the braid.
function section(path, i, reference, upright = 0) {
    const p = path[i];
    const before = path[max(i-1, 0)], after = path[min(i+1, path.length-1)];
    const axis = unit(mix(unit(sub(after, before)),up,upright));
    const y = unit(cross(axis, reference)), x = cross(y, axis);
    return (u,v,h = 0) => add(add(add(p,x,u),y,v),axis,h);
}

const [ink, umber, bark, honey, sap, straw] =
    [0x1f1627, 0x462933, 0x685c39, 0xaaa34e, 0xefbb50, 0xffeda3].map(rgb);

function wood(value) {
    if (value < 0.32) return mix(ink, umber, value/0.32);
    if (value < 0.62) return mix(umber, bark, (value-0.32)/0.30);
    if (value < 0.87) return mix(bark, honey, (value-0.62)/0.25);
    return mix(honey, sap, min(1, (value-0.87)/0.27));
}

// Three plies roll around one another. Shade the valleys between them
// and the entire underside of a strand, even where it hangs in space.
const hemp = [0x361822, 0x995032, 0xd58341, 0x412129, 0x81452a,
              0xbc6435, 0x331828, 0xa34e2e, 0xdc8c4f].map(rgb);

function rope(part, path, radius, pitch, reference = up, phase = 0, ends = []) {
    const {vertex, join} = part;
    let last;
    for (let i = 0; i < path.length; ++i) {
        if (i) phase -= Math.hypot(...sub(path[i], path[i-1])) / pitch * turn/3;
        const angle = i === 0 ? ends[0] : i === path.length-1 ? ends[1] : undefined;
        const at = angle === undefined ? section(path,i,reference) :
            (u,v) => add(path[i],[v*cos(angle),v*sin(angle),u]);
        const ring = hemp.map((paint,j) => {
            const a = turn*j/hemp.length + phase;
            const r = radius*(j%3 === 0 ? 0.78 : 1.07);
            const p = at(r*cos(a),r*sin(a));
            return vertex(p, mix(paint, ink, 0.17-0.16*(p[2]-path[i][2])/r));
        });
        if (last) join(last,ring);
        else join(ring.slice().reverse(), vertex(path[0], umber));
        last = ring;
    }
    join(last, vertex(path[path.length-1], umber));
    return phase;
}

// Each row gives distance from the centre, height, thickness, paint value,
// and drift across the pole. A new piece number splits it here at a bevel.
// The axial sections can turn sharply where the bars meet at the top.
function stake(parts, angle, seed, piece, rows) {
    const a = angle*PI/180;
    const tangent = [-sin(a),cos(a),0];
    const path = rows.map(([r,z,,,d = 0]) => add([r*cos(a),r*sin(a),z], tangent, d));
    const flute = [0.24,-0.25,-0.08,0.05,0.33,-0.06,-0.202,0.03,0.23,-0.19,-0.05,0.03];
    const tip = rows.length - 1;
    const pointedFoot = rows[0][2] === 0;
    const groove = Math.round((1.5*PI-seed)*flute.length/turn);
    const sides = flute.map((_,j) => (j-groove+flute.length+1)%flute.length);
    let part = parts[piece], last;
    for (let i = pointedFoot ? 1 : 0; i < tip; ++i) {
        const [,,radius,shade,,split] = rows[i];
        const at = section(path, i, tangent, pointedFoot ? 0.82 : 0);
        const twist = seed + 0.12*sin(seed + i*1.65);
        // A narrow gouge tapers into the bark, then shows again in the cut.
        const notch = 0.5 + 0.5*sin(1.25*i+seed);
        const edge = flute.map((v,j) => {
            const q = turn*j/flute.length + twist + 0.10*sin(3.1*j+seed+i*0.27);
            const side = sides[j];
            const pinch = (side === 0 ? 1 : side === 2 ? -1 : 0)*(0.12+0.085*notch);
            const r = 1 + 0.32*v + 0.047*cos(j*3.4+seed) - (side === 1 ? 0.086*notch : 0);
            const chip = i === tip-3 && pointedFoot ? 0.119*cos(j*2.33+seed) : 0;
            return [r*cos(q+pinch), r*sin(q+pinch)*0.94, chip];
        });
        function ring(size, rise, paint) {
            return edge.map(([u,v,h],j) =>
                part.vertex(at(u*size*radius,v*size*radius,(h+rise)*radius), paint(j)));
        }
        function cap(side, direction, z = 0) {
            const inner = ring(0.90,z+direction*0.029,j => mix(sap,straw,0.46+0.31*sin(j+seed)));
            const eye = ring(0.41,z+direction*0.032,j => mix(bark,sap,0.36+0.22*cos(j)));
            if (direction < 0) {
                side = side.slice().reverse();
                inner.reverse();
                eye.reverse();
            }
            part.join(side,inner);
            part.join(inner,eye);
            part.join(eye,part.vertex(at(0.09*radius,-0.12*radius,(z+direction*0.034)*radius), sap));
        }
        function paint(j) {
            const side = sides[j];
            const grain = side === 1 ? -0.40*notch : side === 2 ? 0.19*notch : flute[j];
            const stroke = grain + 0.078*sin(1.04*i+seed+2.86*j);
            if (shade >= 1) {
                const gold = mix(rgb(0xcc8032), straw, 0.44+stroke*1.32+(shade-1)*2.25);
                return j === 1 ? mix(gold,bark,0.23) : gold;
            }
            return wood(shade+stroke);
        }
        let side = ring(1, 0, paint);
        if (last) part.join(last,side);
        else if (pointedFoot) part.join(side.slice().reverse(),part.vertex(path[0], straw));
        else cap(side,-1);
        if (split) {
            cap(side,1);
            part = parts[split];
            side = ring(1,0.08,paint);
            cap(side,-1,0.08);
        }
        last = side;
    }
    part.join(last, part.vertex(path[tip],rgb(0xfff5cd)));
}

// A pale cross-cut log with three split faces. The growth rings wander
// around the same heart, including on the wedges exposed by a smash.
function floorSlice({vertex, join, faces}, start, finish) {
    const n = Math.round((finish-start)/13);
    const profile = [
        [0,-0.148,0x754230], [0.81,-0.136,0x915836], [0.97,-0.092,0xbd803a],
        [1.00,-0.068,0x5b352b], [1.01,0.023,0x86723f], [0.99,0.069,0x49302b],
        [0.95,0.087,0xe4ae4e], [0.90,0.098,0xffdf88], [0.79,0.090,0xb98549],
        [0.68,0.095,0xf7d786], [0.55,0.098,0xe8ba62], [0.52,0.092,0xb77943],
        [0.44,0.097,0xfad879], [0.30,0.103,0xe9ac56], [0.24,0.096,0xb87338],
        [0.16,0.101,0xe4b767], [0,0.098,0x9c522c],
    ];
    const angles = times(n+1, i => (start+0.32+(finish-start-0.64)*i/n)*PI/180);
    const rows = profile.map(([r,h,color], j) => r === 0
        ? Array(n+1).fill(vertex([0,0,h],rgb(color)))
        : angles.map(a => {
            const width = r*(0.773+0.024*sin(5*a-2*r)+0.021*cos(7*a+r));
            const rise = 0.014*r*sin(3*a) + 0.009*r*cos(8*a+1.7*r);
            const v = 0.5+0.5*sin(13*a+0.6*j);
            return vertex([width*cos(a), width*sin(a), h+rise],mix(rgb(color),ink,v*(j < 6 ? 0.42 : 0.125)));
        }));
    for (let i = 0; i < rows.length; ++i) {
        const a = rows[i], b = rows[(i+1)%rows.length];
        for (let j = 0; j < n; ++j) {
            if (a[j] !== a[j+1]) faces.push([a[j],a[j+1],b[j+1]]);
            if (b[j] !== b[j+1]) faces.push([a[j],b[j+1],b[j]]);
        }
    }
    for (const k of [0,n]) {
        const cut = rows.map(row => row[k]);
        const a = angles[k];
        join(k ? cut.reverse() : cut, vertex([0.42*cos(a),0.42*sin(a),-0.02],umber));
    }
}

// Each run bends around one stake and sags on its way to the next.
// End the strands inside a turn so the open ends show only after release.
function binding(parts, anchors, radius, hitch) {
    function bend([,angle,distance,z,width,drift = 0], offset) {
        const a = angle*PI/180;
        return [distance*cos(a) - drift*sin(a) + width*cos(a+offset),
                distance*sin(a) + drift*cos(a) + width*sin(a+offset), z];
    }
    let phase = 0;
    for (let i = 0; i < anchors.length; ++i) {
        const current = anchors[i], next = anchors[(i+1)%anchors.length];
        const p = bend(current,0.54), q = bend(next,-0.54);
        const n = Math.ceil(Math.hypot(...sub(p,q))/(radius*1.69));
        const line = times(n+1,j => add(mix(p,q,j/n), up, -radius*0.68*sin(j*PI/n)));
        const path = [bend(current,0.005), ...line, bend(next,-0.005)];
        const a = current[1]*PI/180;
        const part = parts[current[0]];
        phase = rope(part,path,radius,radius*6.1,up,phase,[a,next[1]*PI/180]);
        if (i !== hitch) continue;
        const tangent = [-sin(a),cos(a),0];
        const wrap = times(19,j => {
            const f = j/18;
            const t = 1.91*turn*f - 2.84;
            const r = radius*(1.21-0.14*cos(t));
            const side = add(bend(current,0),tangent,(f-0.5)*radius*1.58);
            return add(side,[cos(t)*cos(a),cos(t)*sin(a),sin(t)],r);
        });
        rope(part,wrap,radius*0.46,radius*2.4,tangent);
    }
}

function small(parts) {
    floorSlice(parts[9],-99,9);
    floorSlice(parts[5],9,102);
    floorSlice(parts[3],102,261);
    for (const [id,a,length] of [[10,-23,1.18],[11,109,1.18],[5,-127,1.30]]) {
        stake(parts,a,id,id,[
            [0.65,0.02,0.10,0.40], [0.79,-0.002,0.145,0.63],
            [0.92,0.053,0.123,0.82], [1.02,0.117,0.085,1.08], [length,0.266],
        ]);
    }

    stake(parts,-37,2.4,12,[
        [0.61,0.025,0.083,0.32], [0.66,0.15,0.127,0.50], [0.74,0.28,0.113,0.85],
        [0.78,0.49,0.094,0.57], [0.78,0.58,0.10,0.21], [0.74,0.70,0.093,0.70],
        [0.66,0.88,0.089,0.86,0.02,6], [0.39,1.133,0.071,0.62,0.038],
        [0.22,1.21,0.050,0.54], [0.125,1.33,0.058,0.20],
        [0.154,1.46,0.080,0.65], [0.225,1.57,0.091,0.84],
        [0.237,1.68,0.059,1.09,0.054], [0.14,1.84,0,0,0.069],
    ]);
    stake(parts,21,3.2,6,[
        [0.56,0.028,0.083,0.29], [0.61,0.17,0.126,0.53], [0.68,0.36,0.094,0.81],
        [0.67,0.49,0.091,0.53], [0.67,0.57,0.093,0.22], [0.64,0.69,0.088,0.64],
        [0.58,0.88,0.081,0.78], [0.44,1.143,0.074,0.81,-0.013],
        [0.2,1.25,0.061,0.49,0,3], [0.093,1.36,0.058,0.24],
        [0.075,1.48,0.09,0.72], [0.113,1.61,0.099,0.87],
        [0.132,1.79,0.063,1.05], [0.25,2.024,0,0,0.067],
    ]);
    stake(parts,86,1.2,4,[
        [0.56,0.022,0.081,0.32], [0.61,0.20,0.118,0.55], [0.62,0.41,0.093,0.77,0,1],
        [0.63,0.57,0.092,0.24], [0.62,0.68,0.090,0.61],
        [0.54,0.96,0.075,0.78,-0.064], [0.4,1.14,0.066,0.65,-0.033],
        [0.21,1.24,0.053,0.47,-0.024,8], [0.08,1.35,0.056,0.26],
        [0.084,1.47,0.082,0.76,-0.036], [0.093,1.56,0.102,0.87,-0.033],
        [0.115,1.678,0.055,1.07,-0.077], [0.04,1.812,0,0,-0.165],
    ]);
    stake(parts,161,0.36,13,[
        [0.52,0.024,0.085,0.26], [0.59,0.19,0.116,0.55], [0.60,0.38,0.093,0.79],
        [0.62,0.53,0.092,0.60], [0.62,0.63,0.092,0.25], [0.58,0.76,0.087,0.65],
        [0.5,0.99,0.078,0.84,0.024], [0.266,1.212,0.067,0.65,0.038],
        [0.124,1.36,0.054,0.26], [0.157,1.45,0.077,0.69,-0.01],
        [0.212,1.542,0.082,0.83,-0.016], [0.213,1.68,0.053,1.08,-0.05],
        [0.11,1.80,0,0,-0.117],
    ]);
    stake(parts,236,0.74,4,[
        [0.57,0.036,0.083,0.34], [0.63,0.177,0.124,0.49], [0.67,0.29,0.102,0.82],
        [0.69,0.54,0.10,0.52], [0.68,0.65,0.098,0.20], [0.62,0.76,0.091,0.65],
        [0.51,0.986,0.086,0.83,0.047], [0.30,1.193,0.063,0.63,0.025],
        [0.133,1.303,0.053,0.24,0,5], [0.095,1.43,0.078,0.48],
        [0.16,1.505,0.098,0.80,0.033], [0.145,1.615,0.071,1.03,0.085],
        [0.099,1.724,0,0,0.158],
    ]);
    binding(parts,[[7,-37,0.78,0.58,0.119],[6,21,0.67,0.57,0.116],[4,86,0.63,0.57,0.11],
                   [7,161,0.62,0.63,0.114],[4,236,0.68,0.65,0.12]],0.055,4);

    const crown = times(67, i => {
        const a = 2.27*turn*i/66;
        const r = 0.191 + 0.011*cos(3*a);
        return [r*cos(a),r*sin(a),1.281+0.159*i/66+0.019*sin(a-1)];
    });
    rope(parts[2],crown,0.043,0.18);
}

function large(parts) {
    floorSlice(parts[7],20,128);
    floorSlice(parts[11],128,300);
    floorSlice(parts[12],300,380);
    for (const [id,a,length] of [[9,-24,1.34],[13,110,1.39],[8,-124,1.37]]) {
        stake(parts,a,id,id,[
            [0.63,0.01,0.092,0.42], [0.81,0.005,0.141,0.57],
            [0.95,0.01,0.152,0.81], [1.06,0.025,0.104,1.02], [length,0.014],
        ]);
    }

    // The bars splay out under tension, then hook in towards the opening.
    // Scatter the points in height and vary the reach of each hooked end.
    const bars = [
        // foot, split, angle, heel height, shoulder radius, lower tie, upper tie, point
        [4,  3, -48,-0.31,1.248,0.54,1.64,2.79,0.88],
        [12, 0,  14,-0.23,1.436,0.63,1.75,3.17,0.81],
        [10,10,  84,-0.39,1.371,0.87,1.65,3.06,0.80],
        [6, 13, 147,-0.29,1.301,0.72,1.63,2.89,0.89],
        [5, 13, 220,-0.43,1.328,0.60,1.57,2.82,0.695],
    ];
    const low = [], middle = [], high = [];
    for (let i = 0; i < bars.length; ++i) {
        const [root, split, angle, heel, reach, belt, chest, height, point] = bars[i];
        const bend = 0.078*sin(1.78*i);
        const waist = 0.724 + 0.21*belt;
        const shoulder = reach - 0.124;
        const cuff = chest + 0.292 + 0.102*cos(2.14*i);
        const tip = 2.255 + 0.052*cos(2.6*i-2);
        stake(parts,angle,0.31 + 1.8*i,root,[
            [0.56,heel,0], [0.61,heel*0.59,0.074,1.10], [0.673,-0.08,0.108,0.79],
            [0.726,0.09,0.103,0.36,0,i === 2 ? 11 : 0], [0.755,0.25,0.104,0.74,0.03],
            [waist-0.05,belt-0.115,0.111,0.67,bend], [waist,belt,0.112,0.26,bend],
            [waist+0.072,belt+0.13,0.133,0.52,bend],
            [(waist+shoulder)/2,1.197,0.164,0.86,bend*0.25, i === 0 ? split : 0],
            [shoulder-0.045,chest-0.14,0.169,0.69,-bend],
            [shoulder,chest,0.182,0.27,-bend, i === 3 ? split : 0],
            [shoulder+0.052,(chest+cuff)/2,0.186,0.69,-bend],
            [reach-0.043,cuff,0.198,0.24,0, i === 2 || i === 4 ? split : 0],
            [reach,cuff+0.113,0.224,0.57,0.029],
            [reach-0.013,tip,0.224,0.82,0.045],
            [reach-0.146,tip+0.163,0.16,1.055,bend*0.25],
            [point+0.14,height-0.159,0.058,1.16,bend],
            [point,height,0,0,bend*1.6],
        ]);
        low.push([[2,1,11,2,10][i],angle,waist,belt,0.151,bend]);
        middle.push([[1,2,11,13,1][i],angle,shoulder,chest,0.219,-bend]);
        high.push([[13,10,1,13,11][i],angle,reach-0.043,cuff,0.236]);
    }
    binding(parts,low,0.062,4);
    binding(parts,middle,0.069,0);
    binding(parts,high,0.073,0);
}

// Fit all pieces together before exporting. Scaling an individual split
// timber would move its end away from the rest of the pole.
const counts = {};
function cage(id, build, low, high, offset, angle) {
    const parts = times(14, fragment);
    build(parts);
    parts.shift(); // The game's break indices start at one.
    const vertices = parts.flatMap(part => part.points);
    for (let i = 0; i < 3; ++i) {
        const values = vertices.map(p => p[i]);
        const base = min(...values), span = max(...values)-base;
        for (const p of vertices) p[i] = low[i] + (high[i]-low[i])*(p[i]-base)/span;
    }
    const objects = parts.map(({points, colors, faces}, i) =>
        mesh(id + '_' + (i+1), points, faces, colors));
    counts[id] = publish(id, objects);
    for (const ob of objects) publish(ob.name, [ob]);

    const root = bpy.data.objects.new(id,null);
    C.scene.collection.objects.link(root);
    root.location = offset;
    root.rotation_euler[2] = angle;
    root.empty_display_size = 0.12;
    for (const ob of objects) ob.parent = root;
}

cage('cage_small', small, [-0.80194,-1.03556,-0.15467], [1.09260,1.11872,2.02331],
     [-1.87,-0.56,0.14], -0.115);
cage('cage_large', large, [-1.42659,-1.18052,-0.43360], [1.63896,1.60511,3.16668],
     [1.00,0.26,0.273], 0.018);

const floor = [[-14,-14,0], [14,-14,0], [14,14,0], [-14,14,0]];
mesh('Studio floor', floor, [[0,1,2],[0,2,3]], floor.map(() => rgb(0x253342)));
studio([0,0,1.63], 6.41, [0,-1,0.305]);
C.scene.view_settings.exposure = -1.6;
for (const screen of bpy.data.screens) {
    for (const area of screen.areas) {
        if (area.type === 'VIEW_3D') area.spaces.active.shading.color_type = 'VERTEX';
    }
}
C.scene.cycles.device = 'CPU';
C.scene.render.threads_mode = 'FIXED';
C.scene.render.threads = 4;
await ba.session.save({path: params.out + '/cages.blend'});
const shot = await ba.render.frame({path: params.out + '/cages.png'});
return {file: shot.path, counts, validation: await ba.scene.validate({})};
