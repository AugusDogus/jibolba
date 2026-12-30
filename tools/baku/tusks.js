// The boar and frog share the carved stumps with the bear and squirrel.
import bpy from 'bpy';
import { start, mesh, luminous, publish, studio } from './studio.js';
import { pedestal, wood, carve, mix, dyeWood } from './idol.js';

start();
const { sin, cos, abs, sign } = Math;
const { ink, dark, red, amber, honey, sun, cream, jade, lime, ruby } = wood;
const add = (a, b, k = 1) => a.map((x, i) => x + k*b[i]);
const unit = a => a.map(v => v/Math.hypot(...a));
const cross = ([x,y,z], [u,v,w]) => [y*w-z*v, z*u-x*w, x*v-y*u];
const round = (x, n) => sign(x) * abs(x)**n;

// Sculpt in centimetres, Y up. Positive depth comes towards the viewer.
const place = ([x,y,z]) => [x/100, -z/100, y/100];
function stain(c, a, h) {
    const grain = 0.2*sin(7*a + 0.035*h) + 0.13*cos(11*a - 0.086*h);
    return mix(c, grain > 0 ? cream : ink, abs(grain));
}

// Each ring follows the path's tangent. Oval sections keep the outside
// of the bend broad and taper to the chisel cut at the end.
function sweep(name, path, guide, count = 10) {
    const axis = path.map((p, i) => {
        const start = path[i-1] ?? p, end = path[i+1] ?? p;
        const along = unit(add(end.slice(0,3), start, -1));
        const across = unit(cross(guide, along));
        return [across, cross(along, across)];
    });
    return carve(name, path, count, ([x,y,z,r,w,c], a, j, i) => {
        const [u,v] = axis[i];
        const p = add(add([x,y,z], u, r*cos(a)), v, w*sin(a));
        return [place(p), stain(c, a, y)];
    });
}

// Taper the grain along actual mesh edges, on vertical and forward cuts.
function pickOut(parts, block, sides, cuts, forward = false) {
    parts.push(block);
    for (const [column, start, end, width] of cuts) {
        const indices = Array.from({length:end-start+1}, (_,i) => i+start);
        const angle = column*2*Math.PI/sides;
        const outward = forward ? [cos(angle),0,sin(angle)] : [sin(angle),-cos(angle),0];
        parts.push(carve(block.name+' • Grain', indices, 4, (row,a,j,i) => {
            const at = k => block.data.vertices[row*sides+(column+k+sides)%sides].co.toArray();
            const t = i/(end-start);
            const r = width*(0.22+0.78*sin(t*Math.PI));
            const p = mix(at(0), at(j === 0 ? -1 : 1), r*abs(cos(a)));
            return [add(p,outward,0.026*r*sin(a)),[red,dark,sun,ink][j]];
        }));
    }
}

// Horizontal cuts. A low exponent squares off the sides of a billet.
function billet(name, rows, count = 16) {
    return carve(name, rows, count, ([x,y,z,w,d,c,n=0.78,slope=0], a) => {
        const u = round(sin(a), n), v = round(cos(a), n);
        const p = [x+w*u, y+slope*v, z+d*v];
        return [place(p), stain(c, a, y)];
    });
}

// A series of cuts into a face plane, from the buried back to the enamel.
function inlay(name, center, normal, rows, count = 12) {
    const out = unit(normal), u = unit(cross([0,1,0], out)), v = cross(out, u);
    return carve(name, rows, count, ([h,w,r,c,dx=0,dy=0], a) => {
        const p = add(add(add(center, out, h), u, w*cos(a)+dx), v, r*sin(a)+dy);
        return [place(p), mix(c, sin(a) > 0 ? cream : ink, abs(sin(a))*0.14)];
    });
}

const moss = [105,127,39], leaf = [84,210,4], glint = [255,255,220];

// The haunches and hands straddle a big knot in the end of the stump.
// Split the grain into flutes, leaving a wedge of pale sapwood at the front.
function knot() {
    const rows = [
        [115,36,33,dark], [121,44,38,red], [125,44,39,amber],
        [134,47,42,honey], [142,47,41,amber], [151,39,35,honey],
        [159,26,23,amber], [164,14,14,dark], [165,8,9,red],
    ];
    return carve('Frog | Split knot', rows, 40, ([y,w,d,c], a, j) => {
        const bend = 0.05*sin(a*6+y*0.13);
        const groove = j%4 === 1;
        const k = (groove ? 0.95 : 1) + 0.02*cos(a*7);
        const pale = cos(a+bend) > 0.82;
        const base = mix(c, cream, pale ? 0.65 : 0.04);
        const tint = mix(base, groove ? dark : sun, groove ? 0.48 : 0.12);
        return [place([w*k*sin(a+bend), y+sin(a*3), d*k*cos(a+bend)]), stain(tint, a, y)];
    });
}

function frog() {
    const parts = pedestal('frog',0.58162,1.215,-0.00441);
    pickOut(parts, knot(), 40, [
        [-18,1,6,0.24], [-14,3,7,0.23], [-11,1,5,0.16], [-8,2,6,0.21],
        [-6,1,6,0.29], [-3,1,5,0.23], [-1,3,7,0.19], [2,1,5,0.14],
        [4,2,6,0.26], [7,1,5,0.28], [9,3,6,0.18], [12,2,6,0.27],
        [16,1,4,0.28], [19,3,6,0.22],
    ]);
    const belly = [
        [167,9,9,-7,dark], [170,14,14,-6,moss], [177,16,16,-4,amber],
        [189,15,14,1,honey], [199,15,14,7,red], [207,18,17,11,dark],
        [214,17,15,13,amber],
    ];
    parts.push(carve('Frog | Throat', belly, 16, ([y,w,d,z,c], a) => {
        const t = Math.max(0,cos(a));
        return [place([w*sin(a), y, z+d*cos(a)]), stain(mix(c,cream,t*t*0.52),a,y)];
    }));

    // Raise the mouth corners along a single continuous profile. Darken
    // the deep cut between the lower lip and the long overhanging upper lip.
    const smile = [
        [196,12,12,12,dark], [199,18,19,13,amber], [201,20,20,14,sun],
        [202,19,18,14,red], [203,17,15,14,ink], [205,19,16,15,ink],
        [207,24,21,17,red], [211,30,24,19,amber], [216,31,25,19,honey],
        [220,30,24,19,sun], [223,27,21,18,honey], [228,16,15,17,moss],
        [229,10,10,16,red],
    ];
    pickOut(parts, carve('Frog | Upturned grin', smile, 24, ([y,w,d,z,c], a) => {
        const u = round(sin(a),0.81), v = round(cos(a),0.87);
        const upturn = 4.6*u*u + 0.9*u;
        const edge = y === 220 ? mix(c, lime, 0.12*v*v) : c;
        return [place([w*u, y + upturn, z + v*d]), stain(edge,a,y)];
    }),24,[[-10,7,11,0.12],[-6,6,9,0.19],[-4,7,11,0.17],[-2,6,9,0.1],
           [2,7,10,0.12],[4,7,11,0.21],[5,6,9,0.12],[8,6,11,0.16],[11,7,10,0.14]]);

    for (const s of [-1,1]) {
        const side = s < 0 ? ' L' : ' R';
        const eye = [s*9.7,239.5+s*0.8,14.8], gaze = [s*0.13,0.09,1];
        parts.push(inlay('Frog | Eye socket'+side, eye, gaze, [
            [-13,5,8,red], [-10,9,13,amber], [-5,11,15.5,honey],
            [0,11.6,16,sun], [4,11.4,14,moss], [6.2,10.5,12.4,lime],
            [6.6,9.9,11,jade], [5.6,9,10.6,ink], [4,7,9,dark],
        ], 16));
        parts.push(luminous(inlay('Frog | Firefly enamel'+side, eye, gaze, [
            [2,7,8,jade], [6,9.3,10.4,moss], [9.1,9,9.9,leaf],
            [12.4,7.9,8.8,leaf], [15.3,6.1,6.5,lime],
            [16.7,3.7,4.2,[209,255,37],-0.7,1], [17,1.8,2,glint,-1.4,1.65],
        ], 16)));
        parts.push(inlay('Frog | Nose notch'+side,[s*6,222.6,40],[s*0.2,0.58,1],[
            [-2,1.4,1.3,red],[0.4,2.1,1.6,sun],[0.8,1.5,1.1,red],[0.7,1,0.66,ink],
        ],8));

        const rise = -s*2.4;
        parts.push(sweep('Frog | Haunch'+side, [
            [s*7,173,-7,5,7,dark], [s*15,177,-9,7.6,8,red],
            [s*27,183+rise,-11,8.7,9.4,amber], [s*36,185+rise,-10,8,8.2,honey],
            [s*41,184+rise,-9,5.6,6,sun], [s*44,182+rise,-8,2.4,3,amber],
        ],[0,1,0]));
        parts.push(sweep('Frog | Folded shin'+side, [
            [s*39,183+rise,-9,4.8,5,amber], [s*37,179+rise,-12,6,5.9,moss],
            [s*27,173,-16,4.3,5,amber], [s*18,165,-16,3.4,3.7,red],
            [s*15,159,-16,4.2,4,dark],
        ],[0,0,1]));
        parts.push(sweep('Frog | Heel'+side, [
            [s*14,157,-16,4,5,dark], [s*20,159,-13,5,5.7,amber],
            [s*29,155,-8,7,4,honey], [s*36,151,-5,6.6,3.8,amber],
        ],[0,1,0]));
        parts.push(sweep('Frog | Foreleg'+side,[
            [s*12,201,6,4.2,4,red],[s*15.2,194,7,3.6,3.4,honey],
            [s*16,180,10,2.7,3,amber],[s*16,174,14,3.4,3.1,honey],
            [s*17,165,24,3.3,3,amber],[s*17,160,27,4.7,3.9,honey],
            [s*18,157,28,5.3,3,amber],
        ],[1,0,0]));
        for (const i of [-1,0,1]) {
            const t = i*i;
            parts.push(sweep('Frog | Long toe'+side+i, [
                [s*30,154,-7+i*3,2.5,3,red], [s*38,151,-4+i*5,3.4,3,honey],
                [s*(46-2*t),147,-1+i*8,2.7,3.3,amber],
                [s*(49-2*t),143,1+i*9,3,3.6,sun], [s*(50-2*t),141,2+i*9,2,2.1,honey],
            ], [0,1,0], 7));
            parts.push(sweep('Frog | Finger'+side+i, [
                [s*(17+i*2),161,25,2.6,2.7,amber], [s*(18+i*4),158,29-t,2.4,2.6,honey],
                [s*(18+i*6),154,34-t-i,1.7,2,amber], [s*(19+i*7),151+t,36-t-i,2.6,2.5,sun],
                [s*(19+i*7),149+t,36.5-t-i,1.6,1.6,honey],
            ], [1,0,0], 7));
        }
    }
    return parts;
}

// The snout kicks up at its end. Cut a triangular face on the bias so
// that both nostrils read from straight ahead and the lip reads in profile.
function muzzle() {
    const rows = [
        [34,161,19,21,dark,0], [48,160,29,26,amber,2],
        [58,157,26,25,amber,1], [68,151,21,21,amber,1],
        [79,149,18,18,red,2], [86,149,20,19,amber,3],
        [89,150,22.5,21,red,5], [94,151,23,21,honey,7],
        [101,151,21,19,amber,9], [103,151,18,16,red,7],
        [104,151,11,11,dark,5],
    ];
    return carve('Boar | Snout',rows,20, ([z,y,w,h,c,lift],a) => {
        const u = round(cos(a),0.8), v = round(sin(a),0.77);
        const tilt = Math.max(0,(z-69)/35);
        const p = [w*u*(1-0.32*v*tilt), y+h*v-5*tilt*u*u, z+lift*v];
        return [place(p), stain(mix(c,v<0 ? dark : sun,0.32*abs(v)),a,z)];
    });
}

function boar() {
    const parts = pedestal('boar',0.65637,1.182,-0.00288);
    pickOut(parts,muzzle(),20,[
        [1,2,5,0.16],[3,1,5,0.18],[4,2,4,0.13],[6,2,5,0.14],[7,1,4,0.21],[9,2,5,0.18],
    ],true);
    const bronze = [76,61,50], brass = [170,140,84], ivory = [255,237,186];
    pickOut(parts, billet('Boar | Barrel',[
        [0,122,-2,10,18,amber], [0,126,-1,22,36,honey], [0,131,-1,31,45,sun],
        [0,142,-1,36,54,red], [0,154,-3,38,53,amber], [0,167,-1,39,47,honey],
        [0,184,5,35,38,amber], [0,202,10,26,28,honey], [0,211,12,19,21,red],
        [0,216,14,12,10,dark],
    ],20),20, [[-6,2,6,0.16],[-7,5,8,0.12],[-9,2,7,0.21],[10,4,8,0.16],
              [9,2,6,0.11],[8,4,7,0.18],[6,2,7,0.15]]);
    parts.push(billet('Boar | Forehead',[
        [0,132,33,10,12,red], [0,146,36,22,22,amber], [0,173,37,29,26,honey],
        [0,183,36,30,25,honey], [0,189,34,23,24,dark],
        [0,199,34,19,24,ink], [0,211,33,17,22,red],
        [0,219,31,14,17,amber], [0,226,30,9,10,dark],
    ]));
    // Three chisel-cut locks form the tall crest and the stepped spine.
    for (const [z,y,h,w,d] of [[-14,177,221,8,16],[9,196,249,13,18],[37,198,256,11,15]]) {
        pickOut(parts, billet('Boar | Hackle',[
            [0,y,z,w,d,ink], [0,y+8,z,w*1.17,d*1.1,dark],
            [0,y+(h-y)*0.57,z+1,w*0.75,d*0.84,red],
            [0,h-9,z+6,w*0.42,d*0.7,dark,0.8,3],
            [-1,h-2,z+8,w*0.115,d*0.33,amber,0.8,2],
        ],10),10,[[-2,1,4,0.18],[0,0,3,0.13],[2,1,4,0.21]]);
    }
    parts.push(sweep('Boar | Crook tail',[
        [0,144,-50,3.7,3,ink], [0,149,-56,2.7,2.6,red],
        [0,155,-60,1.6,2,amber], [1,166,-63,1.6,1.6,red],
        [2,168,-67,2.2,2,dark], [2,168,-72,3.4,3,amber],
        [1,171,-77,3.8,3.3,red], [0,175,-78,1.8,1,amber],
    ],[1,0,0],8));

    for (const s of [-1,1]) {
        const side = s<0 ? ' L' : ' R';
        pickOut(parts, billet('Boar | Shoulder'+side,[
            [s*36,131,17,7,9,dark],[s*39,138,17,14,14,red],
            [s*38,152,18,19,22,amber],[s*34,170,18,18,21,honey],
            [s*28,182,17,15,21,amber],[s*21,204,17,11,16,sun],
            [s*17,213,16,8,12,red],
        ],14),14,[[-s,1,4,0.22],[0,2,5,0.14],[s,1,5,0.2],[2*s,3,6,0.21],
                   [3*s,1,4,0.24],[4*s,2,5,0.18],[5*s,1,4,0.17]]);
        parts.push(billet('Boar | Rump'+side,[
            [s*24,131,-35,6,7,red],[s*23,138,-33,11,14,amber],
            [s*22,151,-35,12,17,honey],[s*17,163,-30,9,12,amber],
        ],12));
        for (const [x,z] of [[25,-39],[36,24]]) {
            parts.push(billet('Boar | Fetlock'+side,[
                [s*x,118,z,4,4,red],[s*x,124,z-1,3.3,4,amber],
                [s*(x+1),130,z-2,4.1,5.3,red],[s*(x+2),140,z-2,5,7,ink],
            ],9));
            for (const split of [-1,1]) {
                const toe = s*x + split*3.25;
                parts.push(billet('Boar | Cloven hoof'+side,[
                    [toe,116,z+3,3,8,ink],[toe,119,z+4,3.1,8.5,dark],
                    [toe,121,z+4,2.8,7,red],[toe-0.9*split,125,z,2.3,3.6,dark],
                ],8));
            }
        }
        parts.push(sweep('Boar | Ear'+side,[
            [s*11,213,35,4.5,4,dark], [s*20,219,31,5.6,6,amber],
            [s*28,220,30,7,8,red], [s*34,215,29,7,9.4,dark],
            [s*39,210+s*2,28,4,6,ink], [s*41,211+s*2,28,2,3,red],
        ],[0,0,1],8));
        const center = [s*10.7,190.2-s*0.8,57.7], normal = [s*0.23,0,1];
        parts.push(luminous(inlay('Boar | Smolder'+side,center,normal,[
            [-5,7,7,red],[-2,11,8,dark],[0,10.8,7,[110,27,31]],
            [1.5,9,6,[168,23,40]],[2.2,8,5.6,ink],
            [3,6.6,4,ruby],[4.6,5.1,3.4,[255,63,58]],[5.3,2.3,2.3,[255,168,140],-s,0],
            [5.6,1.4,1.4,glint,-s*1.4,0.3],
        ],14)));
        parts.push(sweep('Boar | Scowl'+side,[
            [s*0.6,192,58,3.5,3,ink],[s*7,196,57,6.6,5.2,dark],
            [s*15,201,54,7.1,6.3,red],[s*21,205,49,4.8,4.4,amber],
            [s*23,206,43,3.5,3.3,dark],
        ],[0,1,0],9));
        parts.push(inlay('Boar | Nostril'+side,[s*7.4,149,104.6],[s*0.11,-0.45,1],[
            [-4,5.8,8.6,dark],[0.6,6.5,9.5,honey],[2.3,5.8,8.6,red],
            [2.5,4.7,7.5,ink],[1.5,3.6,6,[19,9,15]],
        ],12));

        // A bronze ferrule and two thin bands separate each tusk from the cheek.
        parts.push(sweep('Boar | Bound tusk'+side,[
            [s*14,143,74.6,8.8,9.2,ink],[s*18,143,76.2,11,11,dark],
            [s*20,143,77,11.6,11.6,brass],[s*22,143,77.8,11,11,bronze],
            [s*27,143,79.8,10,10,bronze],[s*29,143,80.6,10.4,10.4,brass],
            [s*31,143,81.4,9.8,9.8,bronze],[s*34,143.5,82.6,8.9,8.5,amber],
            [s*40,147,85,7.5,7.5,sun],[s*43,154,86,6.4,6,cream],
            [s*43,160,87,5,4.6,honey],[s*41,168,88,3.3,3.3,sun],
            [s*44,174,90,2.9,2.7,cream],[s*49,177,90,2.6,2.3,ivory],
            [s*54,176,89,1.9,1.8,cream],[s*56,174,89,0.86,0.8,sun],
        ],[0,0,1]));
    }
    return parts;
}

const counts = {};
function display(id, parts, min, max, x, tilt) {
    const parent = bpy.data.objects.new(id, null);
    C.scene.collection.objects.link(parent);
    parent.empty_display_size = 0.1;
    for (const part of parts) part.parent = parent;
    C.view_layer.update();

    // Fit the whole carving including its seal, preserving the in-game pivot.
    const corners = parts.flatMap(part => Array.from(part.bound_box));
    const low = [min[0], -max[2], min[1]], high = [max[0], -min[2], max[1]];
    const offset = [];
    for (let k = 0; k < 3; k++) {
        const values = corners.map(p => p[k]);
        const lo = Math.min(...values), span = Math.max(...values) - lo;
        parent.scale[k] = (high[k] - low[k])/span;
        offset.push(low[k] - parent.scale[k]*lo);
    }
    parent.location = offset;
    dyeWood(id, parts);
    counts[id] = publish(id, parts);

    parent.rotation_euler[2] = tilt;
    parent.location = [x, 0, offset[2]-low[2]];
}

display('idol_frog', frog(), [-0.59593,-0.00441,-0.53796], [0.56731,2.56298,0.62290], -0.88, 0.34);
display('idol_boar', boar(), [-0.67251,-0.00288,-0.79105], [0.64022,2.56040,1.10555], 0.90, -0.48);

const floor = [[-10,-10,0],[10,-10,0],[10,30,0],[-10,30,0]];
mesh('Studio floor', floor, [[0,1,2],[0,2,3]], floor.map(() => [53,44,61]));
studio([0,0,1.24], 4.52, [0,-1,0.13]);
C.scene.view_settings.exposure = -1.32;
for (const screen of bpy.data.screens) {
    for (const area of screen.areas) {
        if (area.type === 'VIEW_3D') area.spaces.active.shading.color_type = 'VERTEX';
    }
}
C.scene.cycles.device = 'CPU';
C.scene.render.threads_mode = 'FIXED';
C.scene.render.threads = 4;
await ba.session.save({path: params.out + '/tusks.blend'});
const shot = await ba.render.frame({path: params.out + '/tusks.png'});
return {file: shot.path, counts, validation: await ba.scene.validate({})};
