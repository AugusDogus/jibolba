// The four animal totems share a wood stain, a turned stump and a painted seal.
import { mesh, luminous } from './studio.js';

export const wood = {
    ink: [46,23,22], dark: [83,44,30], red: [123,68,38], amber: [159,100,54],
    honey: [199,139,72], sun: [238,182,103], cream: [255,225,165],
    coral: [213,57,31], jade: [37,139,98], lime: [173,255,51], ruby: [245,35,47],
    sky: [83,218,255], gold: [255,216,32],
};
const { PI, sin, cos } = Math;
export const mix = (a,b,t) => a.map((v,i) => v + (b[i]-v)*t);

// The puzzle colours carry across the full carving, even from a distance.
// Dye the warm wood, retaining the pale tusk tips and the enamel inlays.
const stains = {
    idol_bear: [0.93, [3,10,28], [17,81,108], [125,206,185]],
    idol_boar: [0.82, [22,7,17], [133,32,53], [246,133,115]],
    idol_frog: [0.60, [12,15,11], [76,103,31], [209,198,88]],
    idol_squirrel: [0.84, [18,8,4], [133,85,13], [250,206,67]],
};
export function dyeWood(id, parts) {
    const [strength, shadow, mid, glint] = stains[id];
    for (const part of parts) {
        if (part.active_material.name !== 'Paint') continue;
        const paint = part.data.color_attributes.get('Paint').data;
        const values = new Float32Array(4*part.data.vertices.length);
        paint.foreach_get('color_srgb',values);
        for (let i=0; i<values.length; i+=4) {
            const r = values[i], g = values[i+1], b = values[i+2];
            if (r <= g || g <= b) continue;
            const value = 0.35*r + 0.55*g + 0.10*b;
            const dye = value < 0.45 ? mix(shadow,mid,value/0.45) : mix(mid,glint,(value-0.45)/0.55);
            const amount = strength*Math.min(1, 5*(r-b), (1-g)*3.4);
            for (let j=0; j<3; ++j) values[i+j] += amount*(dye[j]/255-values[i+j]);
        }
        paint.foreach_set('color_srgb',values);
    }
}

// Cross sections run counterclockwise looking down from the tip of a carving.
// Keep the last ring on each end for the narrow highlight of the bevel.
export function carve(name, rows, sides, sample) {
    const points = [], paint = [], faces = [];
    for (let i = 0; i < rows.length; i++) {
        for (let j = 0; j < sides; j++) {
            const [p,c] = sample(rows[i], j * 2*PI/sides, j, i);
            points.push(p);
            paint.push(c);
            if (i === 0) continue;
            const a = (i-1)*sides+j, b = (i-1)*sides+(j+1)%sides;
            faces.push([a,b,b+sides], [a,b+sides,a+sides]);
        }
    }
    for (const first of [0,points.length-sides]) {
        const center = points.length;
        for (const list of [points,paint]) {
            const ring = list.slice(first,first+sides);
            list.push([0,1,2].map(k => ring.reduce((v,p) => v+p[k],0)/sides));
        }
        for (let j = 0; j < sides; j++) {
            const a = first+j, b = first+(j+1)%sides;
            faces.push(first ? [a,b,center] : [b,a,center]);
        }
    }
    return mesh(name, points, faces, paint);
}

// Follow a 2D brush stroke around a curved surface. The inside half sinks into
// the carving so even the ends of a painted line have a solid cross section.
export function stroke(name, surface, path, edge, fill, depth) {
    return carve(name, path, 4, ([x,z,r], a, j, i) => {
        const [u,v] = path[i-1] ?? path[i], [w,h] = path[i+1] ?? path[i];
        const span = cos(a)*r/Math.hypot(w-u,h-v);
        const p = surface(x-(h-v)*span,z+(w-u)*span,depth*sin(a));
        return [p, j === 1 ? fill : edge];
    });
}

// The pedestal doubles as the puzzle key. Match each face and inlay to the
// same swirl, split hoof or stem that the player sees around the shrine.
const seals = {
    squirrel: [[101,48,13], [233,151,32], wood.gold, [255,255,135]],
    bear: [[30,34,81], [34,129,189], wood.sky, [220,255,255]],
    boar: [[76,18,28], [194,45,40], wood.ruby, [255,231,211]],
    frog: [[43,53,18], [125,171,42], wood.lime, [234,255,134]],
};

function emblem(species, surface) {
    const [shadow,rim,edge,glow] = seals[species];
    const pieces = [];
    const border = [[-1,-0.77],[-0.87,-0.95],[-0.06,-1.04],[0.84,-0.95],[0.96,-0.81],
                    [1.04,0.85],[0.93,0.97],[0.08,1.04],[-0.9,0.98],[-1.06,0.84]];
    const frame = [[0.62,0.9,wood.ink],[0.88,1.02,wood.dark],[0.98,1,rim],[1.01,0.92,rim],
                   [1.02,0.80,rim],[1,0.75,wood.ink],[0.954,0.72,shadow],[0.954,0.54,mix(shadow,rim,0.35)]];
    pieces.push(carve(species+' • Chiseled bezel',frame,border.length, ([d,r,c], a, j) => {
        const [x,z] = border[j];
        return [surface(0.59*x*r,0.235*z*r,d), mix(c,wood.cream,0.08+0.07*sin(j*3.8+d))];
    }));
    function mark(name, points, lift=0) {
        const at = (x,z,t) => surface(0.37*x,0.165*z,0.966+t+lift);
        pieces.push(luminous(stroke(species+' • '+name, at, points, edge, glow,0.023)));
    }
    if (species === 'squirrel') {
        mark('Acorn cap',[[-0.88,0.42,0.08],[-0.66,0.49,0.19],[-0.12,0.55,0.22],
                          [0.52,0.56,0.17],[0.88,0.5,0.07]]);
        mark('Stem',[[-0.13,0.64,0.105],[-0.23,0.94,0.134]],0.008);
        mark('Kernel',[[-0.69,0.17,0.139],[-0.66,-0.22,0.164],[-0.48,-0.51,0.152],
            [-0.11,-0.71,0.148],[0.28,-0.65,0.177],[0.63,-0.34,0.20],[0.67,0.02,0.223],
            [0.38,0.12,0.181],[0.027,0.098,0.145],[-0.19,-0.066,0.12],[-0.16,-0.29,0.104],
            [0.059,-0.394,0.092],[0.255,-0.29,0.073],[0.215,-0.143,0.051],[0.09,-0.16,0.02]]);
        mark('Point',[[0.02,-0.73,0.118],[0.05,-0.965,0.016]],0.006);
    } else if (species === 'bear') {
        mark('Pad',[[-0.78,0.21,0.137],[-0.26,0.29,0.175],[0.32,0.28,0.194],
                     [0.68,0.15,0.229],[0.61,-0.21,0.242],[0.38,-0.56,0.202],[0,-0.711,0.143],
                     [-0.422,-0.584,0.143],[-0.61,-0.36,0.116],[-0.472,-0.176,0.103],
                     [-0.167,-0.12,0.097],[0.10,-0.225,0.066],[0.041,-0.349,0.044],
                     [-0.119,-0.34,0.017]]);
        for (let i=-2; i<=2; ++i) {
            const x = 0.346*i, z = 0.59-0.044*i*i;
            mark('Claw',[[x,z,0.132],[x*0.98,z+0.071,0.12],[x*0.9,z+0.31,0.015]]);
        }
    } else if (species === 'boar') {
        for (const s of [-1,1]) mark('Split hoof',[
            [0.22,-0.79,0.06],[0.435,-0.65,0.28],[0.52,-0.311,0.36],[0.59,-0.024,0.226],
            [0.418,0.255,0.151],[0.228,0.454,0.093],[0.259,0.698,0.081],[0.484,0.903,0.018],
        ].map(([x,z,r]) => [x*s,z,r]));
    } else if (species === 'frog') {
        mark('Shoots',[[-0.053,-0.876,0.135],[0.047,-0.384,0.102],[0.237,-0.111,0.071],
                       [0.284,0.122,0.065]]);
        mark('Leaf',[[0.284,0.061,0.072],[0.20,0.292,0.167],[0.084,0.628,0.192],
                     [-0.17,0.94,0.022]],0.006);
        mark('Bud',[[0.366,-0.88,0.071],[0.421,-0.506,0.067],[0.72,-0.239,0.069],
                    [0.9,0.102,0.028]]);
        mark('Tendril',[[0.026,-0.513,0.086],[-0.13,-0.259,0.074],[-0.449,-0.126,0.068],
            [-0.72,-0.168,0.064],[-0.852,-0.317,0.056],[-0.8,-0.497,0.048],
            [-0.637,-0.547,0.045],[-0.556,-0.412,0.033],[-0.624,-0.334,0.021]],0.006);
    }
    return pieces;
}

export function pedestal(species, radius, height, floor=0) {
    const {ink,dark,red,amber,honey,sun,cream} = wood;
    const bone = [208,183,134], sand = [169,132,87], braid = [63,44,41];
    // Pale root flare, two tight windings, bark and rings of exposed end grain.
    const rows = [
        [0,0.965,dark],[0.015,1,red],[0.057,0.968,sand],[0.178,0.849,bone],
        [0.303,0.775,sand],[0.352,0.762,dark],[0.365,0.787,ink],[0.395,0.818,braid],
        [0.409,0.805,sand],[0.429,0.777,ink],[0.452,0.798,braid],[0.464,0.781,dark],
        [0.484,0.757,ink],[0.513,0.878,red],[0.54,0.905,honey],[0.605,0.91,amber],
        [0.784,0.859,red],[0.886,0.875,amber],[0.964,0.915,honey],[0.989,0.889,sun],
        [1,0.829,sand],[1,0.707,bone],[1,0.605,amber],[1,0.558,honey],[1,0.37,sand],
    ];
    const base = carve(species+' • Bound stump', rows, 32, ([h,r,c], a, j) => {
        const grain = 0.74*sin(j*4.11+0.94*h)+0.49*sin(j*2.63-h*1.76);
        const cut = 0.045*(1-cos(8*a)) + 0.015*grain;
        const warp = (h===0 || h===1 ? 0 : 0.006*sin(3*a-1.37*h)+0.004*cos(7*a));
        // A few deep splits and their pale edges taper into the rim.
        const bark = h >= 0.51 && h < 1;
        const split = bark && j%6 === 0 && j !== 0 && j !== 30;
        const curl = bark && j%6 === 1 && j !== 1 && j !== 31;
        const bite = split ? (0.08+0.04*sin(12*h+j))*Math.min(1,30*(1-h)) : 0;
        const radiusHere = radius*r*(1-cut-bite);
        const angle = a + 0.035*sin(h*7.6 + 2*a);
        const p = [radiusHere*sin(angle), -radiusHere*cos(angle),floor+height*(h+warp)];
        const shade = mix(c,grain<0 ? ink : cream,Math.abs(grain)*(h < 0.5 ? 0.21 : 0.37));
        return [p,split ? mix(shade,ink,0.62) : curl ? mix(shade,sun,0.34) : shade];
    });
    const surface = (x,z,d) => [radius*x,-radius*d,floor+height*(z+0.746)];
    return [base,...emblem(species,surface)];
}
