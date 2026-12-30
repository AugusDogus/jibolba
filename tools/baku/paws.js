// Two wood carvings for the animal shrines.
import bpy from 'bpy';
import { start, mesh, luminous, publish, studio } from './studio.js';
import { wood, mix, carve, stroke, pedestal, dyeWood } from './idol.js';

start();
const { PI, sin, cos, abs, max, min } = Math;
const { ink, dark, red, amber, honey, sun, cream, gold, sky } = wood;
const square = (x, power) => Math.sign(x)*abs(x)**power;

// Broad, uneven cuts follow the wood grain. Each row gives the height,
// center (x, forward), two half widths and local stain.
function timber(name, rows, sides = 16, power = 0.82, smoothFront = false) {
    const cuts = [];
    for (let j=0; j<sides; ++j) {
        if (j%4 === 1) cuts.push([j-0.32,1],[j,-1],[j+0.29,2]);
        else cuts.push([j,0]);
    }
    return carve(name, rows, cuts.length, ([z,x,d,w,h,c], _, i) => {
        const [j,lip] = cuts[i];
        let a = j*2*PI/sides;
        const flat = smoothFront && z<2.6 && cos(a)>0.27;
        const grain = sin(1.87*j+z)+0.69*cos(4.6*j-3.6*z);
        const nick = 0.033+0.04*sin(12*z+Math.round(j))**2;
        if (!flat) a += 0.051*sin(z*8+Math.round(j)*2.1);
        const r = flat ? 1 : 1+0.023*grain-(lip < 0 ? nick : 0);
        const p = [x+w*r*square(sin(a),power), -d-h*r*square(cos(a),power), z];
        let color = mix(c, grain<0 ? ink : cream,abs(grain)*0.194);
        if (lip===-1) color = mix(color,ink,0.36+0.19*sin(8*z+j));
        if (lip===1) color = mix(color,sun,0.21+0.16*sin(7*z-j));
        if (lip===2) color = mix(color,dark,0.165);
        return [p,color];
    });
}

function face(x,d,z,angle=0,pitch=0) {
    return (u,v,t) => {
        const depth = t*cos(pitch)-v*sin(pitch);
        return [x+u*cos(angle)+depth*sin(angle), -d+u*sin(angle)-depth*cos(angle),
                z+v*cos(pitch)+t*sin(pitch)];
    };
}

function oval(name, surface, w, h, rows, sides=12, power=1) {
    return carve(name, rows, sides, ([depth,r,c], a) => {
        const p = surface(w*r*square(cos(a),power),h*r*square(sin(a),power),depth);
        return [p, mix(c, sin(a)>0 ? cream : ink, 0.21*abs(sin(a)))];
    });
}

// Fit the assembled statue to its local box before moving it to the studio.
const counts = {};
function statue(id, pieces, lo, hi, x, angle) {
    bpy.context.view_layer.update();
    const box = pieces.flatMap(ob => Array.from(ob.bound_box, p => Array.from(p)));
    const axes = [0,1,2].map(i => box.map(p => p[i]));
    const scale = axes.map((a,i) => (hi[i]-lo[i])/(max(...a)-min(...a)));
    const offset = axes.map((a,i) => lo[i]-min(...a)*scale[i]);
    const root = bpy.data.objects.new(id,null);
    C.scene.collection.objects.link(root);
    root.empty_display_size = 0.16;
    for (const part of pieces) {
        part.parent = root;
        part.scale = scale;
        part.location = offset;
    }
    dyeWood(id, pieces);
    counts[id] = publish(id,pieces);
    root.rotation_euler = [0,0,angle];
    root.location = [x,0,-lo[2]];
}

const blue = [38,114,197], blueInk = [16,36,88], pale = [208,162,96];
function claw(x,d,z,angle,pitch,length,r) {
    const at = face(x,d,z,angle,pitch);
    const surface = (u,v,t) => at(u,v-0.15*t*t/length,t);
    return oval('Tapered claw',surface,r,r*0.93,[
        [-0.4*length,0.69,dark],[0,1,amber],[0.28*length,0.95,pale],
        [0.79*length,0.48,sun],[length,0.1,cream],
    ],7);
}

// The eyes are little pools of color sunk under heavy overhanging brows.
// A tilted, flattened top edge gives the squirrel its particularly sharp stare.
function eyes(surface, side, squirrel) {
    const under = squirrel ? ink : blueInk, light = squirrel ? gold : sky;
    const rim = squirrel ? honey : blue, hot = squirrel ? [255,255,114] : [183,250,255];
    const w = squirrel ? 0.104 : 0.088, h = squirrel ? 0.066 : 0.052;
    const tilt = squirrel ? 0.23 : 0.17;
    const rings = [[-0.086,0.8,under],[-0.022,1.23,rim],[0.007,1.1,under],
                   [0.017,0.86,under],[0.031,0.86,light],[0.046,0.645,hot],[0.061,0.29,hot]];
    const eye = carve('Fire inlay',rings,12,([t,r,c],a) => {
        const u = r*w*cos(a), v = r*h*sin(a)*(sin(a)>0 ? 0.58 : 1)+u*side*tilt;
        return [surface(u,v,t), c];
    });
    const brow = [[-1.23,0.44,0.016],[-0.77,0.62,0.033],[0.33,0.965,0.043],
                  [1.24,1.31,0.024],[1.57,1.36,0.005]];
    const crest = stroke('Overhanging brow',(u,v,t) => surface(u,v,t*max(0.27,1-24*u*u)+0.019-1.43*u*u),
        brow.map(([u,v,r]) => [side*u*w,v*h,r]), squirrel ? red : dark,
        squirrel ? sun : pale,0.058);
    return [luminous(eye),crest];
}

// A wide ribbon of timber bends back onto itself. Each pair traces the
// outside and inside of the curl independently, all the way to the cut tip.
function plume() {
    const bends = [
        [0.01,1.30, 0.16,1.28,0.075,dark], [0.115,1.46, 0.28,1.4,0.115,red],
        [0.212,1.61, 0.418,1.555,0.157,amber], [0.249,1.831, 0.49,1.79,0.209,honey],
        [0.23,2.12, 0.541,2.026,0.273,amber], [0.186,2.483, 0.62,2.282,0.351,amber],
        [0.154,2.73, 0.666,2.524,0.405,red], [0.183,2.963, 0.73,2.727,0.416,amber],
        [0.333,3.251, 0.798,2.882,0.398,honey], [0.615,3.465, 0.88,2.951,0.361,amber],
        [0.921,3.484, 0.967,2.95,0.31,amber], [1.256,3.323, 1.033,2.912,0.275,red],
        [1.42,3.032, 1.074,2.832,0.23,amber], [1.423,2.786, 1.035,2.792,0.211,red],
        [1.244,2.564, 0.969,2.786,0.146,dark], [0.989,2.562, 0.936,2.812,0.119,red],
        [0.868,2.66, 0.914,2.84,0.094,honey], [0.864,2.77, 0.90,2.831,0.042,amber],
    ];
    function point(row,a,bump) {
        const [y,z,u,v,w] = row;
        const t = 0.5+0.5*square(sin(a),0.82)*(1+bump);
        return [-0.047*sin(2.16*z)+w*square(cos(a),0.83)*(1+bump), y+(u-y)*t,z+(v-z)*t];
    }
    const curl = carve('Plume • rolled heartwood',bends,32,(row,a,j,i) => {
        const grain = sin(j*2.23+0.284*i)+0.34*cos(4*a)+0.4*sin(7*a);
        const c = mix(row[5],dark,0.26+0.21*sin(a));
        return [point(row,a,0.036*grain),mix(c,grain<0 ? ink : sun,0.394*abs(grain))];
    });
    const pieces = [curl];
    // Long cuts turn with the grain and flare as they round the crest.
    for (const a of [-0.65,-0.13,0.37,PI-0.45,PI+0.075,PI+0.69]) {
        const rows = bends.slice(2,-2);
        const groove = carve('Plume • gouge', rows,4,(row,b,j,i) => {
            const r = 0.017+0.11*sin(PI*i/(rows.length-1));
            const angle = a+0.094*sin(0.68*i+a)+r*cos(b);
            const p = point(row,angle,0.01-0.048*sin(b));
            return [p, [dark,red,honey,ink][j]];
        });
        pieces.push(groove);
    }
    return pieces;
}

function squirrel() {
    const pieces = [...pedestal('squirrel',0.55,1.16),...plume()];
    pieces.push(timber('Squirrel • spine',[
        [1.302,0,0,0.099,0.079,dark],[1.36,0,0.028,0.171,0.151,red],
        [1.526,-0.005,0.02,0.182,0.175,amber],[1.855,-0.023,0.02,0.184,0.174,honey],
        [2.029,-0.01,0.064,0.22,0.175,amber],[2.242,0.008,0.114,0.259,0.184,honey],
        [2.432,0.008,0.172,0.244,0.184,dark],[2.49,0,0.18,0.14,0.101,ink],
    ]));
    pieces.push(timber('Squirrel • creamy bib',[
        [1.351,0,0.127,0.067,0.027,red],[1.458,0,0.142,0.125,0.091,pale],
        [1.577,0,0.133,0.121,0.104,sun],[1.828,-0.015,0.163,0.093,0.066,pale],
        [2.152,0,0.221,0.126,0.064,cream],[2.31,0,0.268,0.173,0.075,pale],
        [2.398,0,0.249,0.147,0.063,dark],
    ],12));
    pieces.push(timber('Squirrel • head',[
        [2.287,0.012,0.235,0.14,0.142,dark],[2.379,0.008,0.278,0.265,0.178,amber],
        [2.477,0.016,0.276,0.277,0.193,honey],[2.544,0.011,0.257,0.281,0.191,amber],
        [2.597,0,0.236,0.218,0.151,sun],[2.62,-0.018,0.246,0.118,0.093,honey],
    ],16,0.77));
    for (const s of [-1,1]) {
        pieces.push(timber('Squirrel • hind leg',[
            [1.19,0.104*s,0,0.044,0.052,dark],[1.257,0.126*s,-0.013,0.044,0.058,amber],
            [1.292,0.149*s,0.011,0.07,0.08,red],[1.387,0.144*s,0.03,0.084,0.084,honey],
            [1.523,0.119*s,0,0.065,0.076,red],
        ],9));
        pieces.push(timber('Squirrel • splayed foot',[
            [1.131,0.202*s,0.072,0.16,0.134,ink],[1.17,0.206*s,0.084,0.171,0.155,red],
            [1.203,0.205*s,0.064,0.138,0.134,honey],[1.234,0.15*s,0.012,0.064,0.073,amber],
        ],10));
        for (let j=-1; j<=1; j++) {
            pieces.push(claw((0.244+j*0.07)*s,0.177-j*0.036,1.183,(0.413+0.34*j)*s,-0.132,0.115,0.034));
        }
        pieces.push(timber('Squirrel • tucked arm',[
            [1.548,0.204*s,0.185,0.039,0.053,red],[1.598,0.24*s,0.154,0.079,0.073,amber],
            [1.676,0.246*s,0.12,0.078,0.095,honey],[1.838,0.24*s,0.019,0.063,0.072,amber],
            [1.966,0.193*s,0.056,0.052,0.075,honey],[2.035,0.161*s,0.047,0.047,0.067,amber],
        ],10));
        for (let j=-1; j<=1; j++) {
            pieces.push(claw((0.225+j*0.047)*s,0.193,1.631+0.027*j,-0.824*s,-0.911,0.104,0.026));
        }
        const ear = face(0.309*s,0.165,2.551+0.016*s,s*0.13);
        const outline = [[-0.132,-0.076],[-0.057,-0.106],[0.067,-0.057],[0.185,0.074],
                         [-0.027,0.081],[-0.116,0.057]];
        if (s<0) outline.reverse();
        pieces.push(carve('Squirrel • cupped ear',[
            [-0.076,0.74,dark],[-0.018,1,amber],[0.029,1.04,honey],[0.048,0.866,sun],
            [0.023,0.727,red],[-0.009,0.573,ink],[-0.017,0.367,dark],
        ],outline.length, ([d,r,c],a,j) => [ear(outline[j][0]*s*r,outline[j][1]*r,d),c]));
        pieces.push(oval('Squirrel • cheek',face(0.153*s,0.35,2.381,0.52*s),0.149,0.093,[
            [-0.111,0.74,dark],[-0.043,1.033,red],[0.023,1,honey],[0.074,0.68,sun],[0.097,0.29,pale],
        ],9,0.72));
        pieces.push(...eyes(face(0.174*s,0.407,2.504+s*0.012,0.635*s),s,true));
        pieces.push(timber('Squirrel • buck tooth',[
            [2.233+0.009*s,0.046*s,0.466,0.033,0.027,honey],
            [2.248+0.009*s,0.046*s,0.472,0.038,0.034,cream],
            [2.358,0.043*s,0.482,0.041,0.033,sun],[2.39,0.042*s,0.446,0.035,0.04,amber],
        ],8,0.51));
    }
    pieces.push(oval('Squirrel • nut nose',face(0,0.452,2.488),0.129,0.067,[
        [-0.038,0.72,red],[0.042,1.044,dark],[0.093,0.979,ink],
        [0.136,0.736,dark],[0.142,0.42,red],
    ],10,0.78));
    return pieces;
}

// The bear has the same blue paw print on his pot belly as on his pedestal.
// Wrap it around the convex chest so the claws follow the narrowing shoulders.
function chestMark(rows) {
    function skin(x,z,t) {
        const i = rows.findIndex(r => r[0] >= z);
        const a = rows[i-1], b = rows[i];
        const [,u,d,w,h] = mix(a.slice(0,5),b.slice(0,5),(z-a[0])/(b[0]-a[0]));
        const shape = max(0,1-abs((x-u)/w)**(2/0.82))**(0.82/2);
        return [x,-d-h*shape-0.005-t,z];
    }
    // Keep a broad, almost flat top on each brush mark. A narrow rolled
    // edge catches the light without making the paint look like tubing.
    function paint(name, path) {
        const brush = [[1,-0.003,blueInk],[0.83,0.009,blue],[0,0.01,blue],
                       [-0.83,0.009,blue],[-1,-0.003,blueInk],[0,-0.021,blueInk]];
        const run = [];
        for (let i=0; i<path.length; ++i) {
            if (i>0) run.push(mix(path[i-1],path[i],0.5));
            run.push(path[i]);
        }
        return carve(name,run,brush.length,([x,z,r],a,j,i) => {
            const [u,v] = run[i-1] ?? run[i], [w,h] = run[i+1] ?? run[i];
            const [off,d,c] = brush[j];
            const k = off*r/Math.hypot(w-u,h-v);
            return [skin(x-k*(h-v),z+k*(w-u),d), mix(c,blueInk,0.16+0.15*sin(i*2.1+2*j))];
        });
    }
    const pieces = [paint('Bear • painted palm',[
        [-0.299,2.13,0.051],[-0.151,2.174,0.076],[0.06,2.18,0.084],
        [0.236,2.113,0.098],[0.285,1.995,0.105],[0.224,1.86,0.092],
        [0.102,1.779,0.074],[-0.062,1.76,0.067],[-0.217,1.819,0.068],
        [-0.264,1.93,0.055],[-0.172,1.993,0.043],[-0.044,1.986,0.04],
        [0.025,1.925,0.032],[-0.019,1.877,0.018],[-0.088,1.881,0.009],
    ])];
    for (let i=-2; i<=2; i++) {
        const x = 0.119*i, z = 2.306-0.019*i*i;
        pieces.push(paint('Bear • painted claw',[
            [x,z,0.044],[x*0.957,z+0.043,0.047],[x*0.79,z+0.169,0.006],
        ]));
    }
    return pieces;
}

function bear() {
    const pieces = pedestal('bear',0.656,1.16);
    const body = [
        [1.504,0,-0.053,0.25,0.24,ink],[1.563,0,-0.05,0.382,0.387,dark],
        [1.737,0,0,0.479,0.509,red],[1.928,0,0.016,0.493,0.539,amber],
        [2.133,0,0.012,0.438,0.477,amber],[2.359,0,0.043,0.374,0.373,red],
        [2.546,0,0.042,0.297,0.272,dark],[2.639,0,0.083,0.259,0.238,red],
        [2.792,0,0.161,0.167,0.186,amber],[3.105,0.014,0.26,0.154,0.178,amber],
        [3.323,0.018,0.39,0.176,0.181,red],[3.449,0.016,0.429,0.175,0.158,dark],
    ];
    pieces.push(timber('Bear • pear and long neck',body,24,0.82,true),...chestMark(body));
    pieces.push(oval('Bear • tail',face(0,-0.451,1.78,PI,-0.43),0.085,0.07,[
        [-0.059,0.441,dark],[0.057,1,red],[0.154,0.72,amber],[0.263,0.18,honey],
    ],8));
    for (const s of [-1,1]) {
        pieces.push(timber('Bear • thick haunch',[
            [1.205,0.275*s,-0.043,0.13,0.19,dark],[1.275,0.277*s,-0.063,0.192,0.211,red],
            [1.344,0.282*s,-0.068,0.201,0.201,blueInk],[1.363,0.282*s,-0.069,0.208,0.214,blue],
            [1.409,0.285*s,-0.077,0.215,0.213,dark],[1.436,0.286*s,-0.081,0.221,0.219,blue],
            [1.457,0.29*s,-0.078,0.226,0.227,blueInk],[1.539,0.307*s,-0.066,0.222,0.256,red],
            [1.768,0.34*s,-0.04,0.243,0.312,amber],[1.955,0.331*s,-0.055,0.226,0.274,red],
            [2.092,0.274*s,-0.065,0.121,0.194,dark],
        ],14));
        pieces.push(timber('Bear • broad foot',[
            [1.121,0.284*s,0.038,0.222,0.251,ink],[1.177,0.291*s,0.045,0.263,0.297,red],
            [1.225,0.302*s,0.049,0.228,0.268,amber],[1.282,0.265*s,-0.05,0.164,0.189,dark],
        ],12));
        for (let j=-1.5;j<=1.5;j++) {
            pieces.push(claw((0.329+j*0.101)*s,0.263-0.058*j,1.195,(0.459+0.21*j)*s,-0.134,0.145,0.051));
        }
        pieces.push(timber('Bear • shoulder ruff',[
            [2.313,0.311*s,0.011,0.107,0.142,dark],[2.401,0.273*s,0.035,0.149,0.171,red],
            [2.541,0.222*s,0.09,0.136,0.19,amber],[2.702,0.157*s,0.132,0.097,0.132,red],
            [2.837,0.106*s,0.182,0.06,0.092,honey],
        ],10));
    }
    pieces.push(timber('Bear • low swinging arm',[
        [1.533,0.839,-0.092,0.113,0.083,dark],[1.597,0.796,-0.094,0.188,0.166,red],
        [1.734,0.777,-0.082,0.196,0.198,amber],[1.922,0.683,-0.056,0.181,0.173,red],
        [2.084,0.531,-0.028,0.14,0.133,amber],[2.176,0.45,-0.008,0.107,0.112,dark],
        [2.462,0.301,0.012,0.118,0.155,red],[2.546,0.282,0.041,0.077,0.104,dark],
    ],13));
    for (let i=-1.5; i<=1.5; ++i) {
        pieces.push(claw(0.784+0.083*i,0.007-0.012*i,1.617+0.014*i,-0.529+0.22*i,-1.141,0.133,0.044));
    }
    pieces.push(claw(0.682,0.034,1.708,-0.86,-0.513,0.147,0.056));
    pieces.push(timber('Bear • folded elbow',[
        [2.003,-0.451,0.232,0.077,0.129,dark],[2.089,-0.462,0.22,0.119,0.155,red],
        [2.178,-0.454,0.155,0.123,0.176,amber],[2.293,-0.389,0.039,0.106,0.156,red],
        [2.481,-0.294,0.031,0.096,0.139,dark],[2.532,-0.26,0.039,0.072,0.107,amber],
    ],11));
    pieces.push(oval('Bear • guarding paw',face(-0.387,0.356,2.114,0.513,0.167),0.162,0.182,[
        [-0.216,0.513,dark],[-0.122,0.868,red],[0,1.064,amber],[0.129,1.058,red],
        [0.176,0.91,amber],[0.22,0.562,dark],
    ],12));
    for (let i=-1.5;i<=1.5;i++) {
        pieces.push(claw(-0.227+0.019*i,0.507-0.029*i,2.153+0.08*i,1.252-0.083*i,0.156-0.087*i,
                         0.226-0.023*abs(i),0.046));
    }
    pieces.push(claw(-0.324,0.426,2.236,1.308,0.469,0.199,0.053));

    pieces.push(timber('Bear • crown',[
        [3.216,0.025,0.421,0.137,0.152,dark],[3.304,0.021,0.452,0.214,0.179,red],
        [3.418,0.008,0.465,0.235,0.206,blueInk],[3.504,0,0.444,0.24,0.226,blue],
        [3.576,-0.01,0.428,0.199,0.176,honey],[3.621,-0.012,0.424,0.098,0.122,pale],
    ],16,0.79));
    const jaw = [
        [0.431,3.349,0.154,0.092,dark],[0.569,3.349,0.187,0.14,red],
        [0.672,3.291,0.196,0.149,honey],[0.743,3.264,0.188,0.135,sun],
        [0.787,3.253,0.183,0.122,pale],[0.842,3.248,0.17,0.11,pale],
        [0.881,3.241,0.16,0.106,honey],[0.943,3.27,0.102,0.068,amber],
    ];
    pieces.push(carve('Bear • scooped muzzle',jaw,24,([d,z,w,h,c],a,j) => {
        const mask = sin(a)>0.48 && d < (j%2 ? 0.752 : 0.854);
        return [[0.017+w*square(cos(a),0.82),-d,z+h*square(sin(a),0.82)],
                mask ? mix(blue,sky,0.31+0.19*sin(j*5)) : mix(c,dark,max(0,-0.64*sin(a)))];
    }));
    pieces.push(oval('Bear • upturned nose',face(0.015,0.941,3.274,-0.05,0.331),0.176,0.093,[
        [-0.114,0.69,dark],[-0.059,0.98,red],[0.034,1.048,dark],[0.092,0.879,ink],
        [0.128,0.571,dark],
    ],12,0.77));
    for (const s of [-1,1]) {
        const ear = face(0.185*s,0.397,3.555,0.633*s,0.107);
        pieces.push(oval('Bear • round ear',ear,0.088,0.107,[
            [-0.054,0.66,dark],[-0.02,0.98,amber],[0.007,1.02,pale],[0.026,0.879,honey],
            [0.021,0.75,dark],[-0.012,0.612,ink],[-0.018,0.368,dark],
        ],10,0.85));
        pieces.push(...eyes(face(0.094*s,0.646,3.455+0.009*s,0.39*s),s,false));
        pieces.push(oval('Bear • nostril',face(0.015+0.073*s,1.039,3.344,0.35*s,0.48),0.046,0.021,[
            [-0.043,0.72,dark],[0.018,1,red],[0.033,0.84,ink],[0.025,0.54,ink],
        ],8));
    }
    return pieces;
}

statue('idol_squirrel',squirrel(),[-0.56292,-0.58840,0.00253],[0.53589,1.43542,3.48797],-1.136,0.785);
statue('idol_bear',bear(),[-0.67251,-1.06677,-0.00288],[0.99445,0.68072,3.66590],1.059,-0.267);

const floor = [[-32,-32,-0.006],[32,-32,-0.006],[32,32,-0.006],[-32,32,-0.006]];
mesh('Studio floor',floor,[[0,1,2],[0,2,3]],floor.map(() => [52,43,57]));
studio([0,0.03,1.799],6.23,[0,-1,0.185]);
C.scene.view_settings.exposure = -1.23;
for (const screen of bpy.data.screens) {
    for (const area of screen.areas) {
        if (area.type === 'VIEW_3D') area.spaces.active.shading.color_type = 'VERTEX';
    }
}
C.scene.render.resolution_percentage = 100;
C.scene.cycles.device = 'CPU';
C.scene.render.threads_mode = 'FIXED';
C.scene.render.threads = 4;
await ba.session.save({path:params.out+'/paws.blend'});
const shot = await ba.render.frame({path:params.out+'/paws.png'});
return {file: shot.path, counts, validation: await ba.scene.validate({})};
