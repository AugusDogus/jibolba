// Jibolba's Planetarium. Keep the pivots, bracket seats and platform in
// game space throughout construction. Only the finished mesh is Z-up.
import bpy from 'bpy';
import { start, mesh, publish, studio } from './studio.js';

start();
const { PI, cos, sin, abs } = Math;
const tau = 2 * PI, X = [1,0,0], Y = [0,1,0], Z = [0,0,1];
const add = (a, b, t=1) => a.map((x,i) => x+b[i]*t);
const sub = (a, b) => add(a,b,-1);
const scale = (a, t) => a.map(x => x*t);
const unit = a => scale(a, 1/Math.hypot(...a));
const cross = ([x,y,z], [u,v,w]) => [y*w-z*v,z*u-x*w,x*v-y*u];
const rgb = c => [c>>16,c>>8&255,c&255];
const radial = (u, v, a) => add(scale(u,cos(a)),v,sin(a));

function part(name) {
    return {name, points: [], faces: [], colors: []};
}

// Join two sections, or close one end of a solid.
function stitch(faces,a,b) {
    for (let i=0; i<a.length; ++i) {
        const j = (i+1)%a.length;
        if (typeof b === 'number') faces.push([a[i],a[j],b]);
        else faces.push([a[i],a[j],b[j]], [b[j],b[i],a[i]]);
    }
}

// Turn a painted section from heel to tip. Each station gives distance
// along the spindle, radius and paint. The bore of a cuff loops back.
function turn(piece,center,axis,section,sides,options={}) {
    const {points,faces,colors} = piece;
    const w = unit(axis);
    const v = unit(cross(w,options.across || (abs(w[0]) < 0.92 ? X : Z)));
    const u = cross(v,w);
    function point(p,c,gain) {
        colors.push(scale(rgb(c),gain));
        return points.push(p)-1;
    }
    const rings = section.map(([h,r,c],row) => {
        const p = add(center,w,h);
        const ring = [];
        for (let i=0; i<sides; ++i) {
            const a = tau*i/sides + (options.twist || 0)*h;
            const brush = 1 + 0.097*sin(a*3+1.7*h) + 0.072*cos(a*5-0.5*h) + 0.086*sin(a+0.4);
            const radius = r*(1 + (options.wobble || 0)*sin(3*a+2*h)*cos(2*a-h));
            const pos = add(p,radial(u,v,a),radius);
            if (options.shape) options.shape(pos,row,i,a);
            ring.push(point(pos,typeof c === 'function' ? c(i,a) : c,brush));
        }
        return ring;
    });
    const last = rings.length-1;
    for (let i=0; i<last; ++i) stitch(faces,rings[i],rings[i+1]);
    if (options.loop) stitch(faces,rings[last],rings[0]);
    else {
        for (const index of [0,last]) {
            const [h,,c] = section[index];
            const dye = typeof c === 'function' ? c(0,0) : c;
            stitch(faces,index ? rings[index] : rings[index].reverse(),point(add(center,w,h),dye,index ? 1.06 : 0.82));
        }
    }
}

// Round the bend of a horn or a shell seam. Follow the tangent
// with an elliptical section and a hand-painted ridge.
function sweep(piece,path,across,width,n) {
    let prev;
    for (let k=0; k<path.length; ++k) {
        const a = path[Math.max(0,k-1)][0], b = path[Math.min(path.length-1,k+1)][0];
        const normal = unit(cross(sub(b,a),across));
        const [p,r,c] = path[k];
        const ring = [];
        for (let i=0; i<n; ++i) {
            const t = i*tau/n;
            ring.push(piece.points.push(add(add(p,across,width*r*cos(t)),normal,r*sin(t)))-1);
            piece.colors.push(scale(rgb(typeof c === 'function' ? c(i) : c),0.95+0.18*sin(t)));
        }
        if (prev) stitch(piece.faces,prev,ring);
        else for (let i=1; i<n-1; ++i) piece.faces.push([ring[0],ring[i+1],ring[i]]);
        prev = ring;
    }
    for (let i=1; i<n-1; ++i) piece.faces.push([prev[0],prev[i],prev[i+1]]);
}

// Fit shared pieces before joining them. The individual draws and the
// assembled prop then have identical positions, even through a part swap.
function finish(pieces, lo, hi) {
    const points = pieces.flatMap(p => p.points);
    for (let i=0; i<3; ++i) {
        const values = points.map(p => p[i]);
        const base = Math.min(...values), span = Math.max(...values)-base;
        for (const p of points) p[i] = lo[i] + (p[i]-base)*(hi[i]-lo[i])/span;
    }
    return pieces.map(p => mesh(p.name,p.points.map(([x,y,z]) => [x,-z,y]),p.faces,p.colors));
}

const ink = 0x23172e, bark = 0x4d2734, gold = 0xd88446, straw = 0xffc471;
const bone = 0xffe9a6, rust = 0x92462d, soot = 0x24213e, plum = 0x572d62;
const iris = 0x9863aa, violet = 0x6a568e, lilac = 0xd2a2da;
const teal = 0x38828a, aqua = 0x72d9bd, green = 0x26465d, frost = 0xcdffe1;

function trim(piece,p,axis,r,length,colors=[ink,rust,straw,gold,bark],n=10) {
    turn(piece,p,axis,[[-0.5,0.86],[-0.34,1],[0.21,1.02],[0.4,0.99],[0.5,0.86]]
        .map(([z,w],i) => [z*length,w*r,colors[i]]),n);
}

function timber(piece,a,b,r,flare=1) {
    const length = Math.hypot(...sub(b,a)), tip = flare*r;
    const grain = i => [0x7e3f38,0xd08b4d,0x512637,0x834137,0xd78b5a][i%5];
    turn(piece,a,sub(b,a),[
        [0,r*0.8,bark],[0.03*length,r,rust],[0.52*length,(r+tip)*0.47,grain],
        [0.96*length,tip,grain],[length,tip*0.91,straw],[length,tip*0.42,0x914a32],
    ],7,{wobble:0.055});
}

// A shadow under the edge, a little lip of polished brass and a softly
// convex jewel. The larger ports have a second ring of dark enamel.
function port(piece,p,w,r,colors,n=10) {
    const [rim,lens,light] = colors;
    const profile = [[-0.29,0.94,ink],[0.056,1.02,ink],[0.19,0.96,rim],[0.247,0.87,straw],
        [0.216,0.77,bark],[0.232,0.70,soot],[0.322,0.57,lens],[0.374,0.26,light]];
    if (n<10) {
        profile.splice(1,2);
        profile.splice(2,1);
    }
    turn(piece,p,w,profile.map(([h,d,c]) => [h*r,d*r,c]),n);
    if (r>0.25) {
        // A pair of sharp reflected stars on the convex glass.
        const right = unit(cross(w,abs(w[1])<0.88 ? Y : Z));
        const up = cross(right,unit(w));
        for (const [x,y,size] of [[0.15,0.215,0.154],[0.35,0.025,0.05]]) {
            const a = add(add(p,right,x*r),up,y*r);
            turn(piece,a,w,[[0.318*r,size*r,light],[0.386*r,size*r,0xfff6dd]],size>0.1 ? 8 : 4,{
                across:up,
                shape(pos,row,i) {
                    if (size<0.1 || i%2===0) return;
                    const center = add(a,w,(row ? 0.386 : 0.318)*r);
                    for (let j=0; j<3; ++j) pos[j] += 0.67*(center[j]-pos[j]);
                },
            });
        }
    }
}

// Keep the three satellite sizes related, but paint them as separate
// pieces of fired ceramic. Darken the join between the hemispheres.
const dusk = [0x332745,0x4c4555,0x776574,0xdf966e,0x472642,0x753565,0x9b497f,0xbb65a2,0xeb96ad,0xfcbda3];
const comet = [0x251c39,0x473961,0x635178,0xb47665,0x472450,0x523572,0x754383,0x956391,0xd78c6e,0xeac075];
const tide = [0x202342,0x303b66,0x395a76,0x667f9c,0x402e61,0x384065,0x386884,0x568d93,0x82c5b1,0xc0e3bf];
const duskGlass = [0xa15070,0x34325b,0x88609e];
const blueGlass = [0x634476,0x3e5188,0x76e3de];
const sunGlass = [0x98609a,0xf38c5a,0xffe8ad];

function globe(name,p,r,palette,sides,windows,seams=[]) {
    const shell = part(name+' shell'), lamps = part(name+' optics');
    const axis = unit([-0.21,1,-0.19]);
    const heights = sides<16 ? [-0.97,-0.82,-0.45,-0.35,-0.05,0.34,0.71,0.96] :
        [-0.98,-0.85,-0.64,-0.40,-0.36,-0.31,-0.06,0.27,0.52,0.73,0.89,0.98];
    const steps = sides<16 ? [0,1,3,4,5,6,8,9] : [0,1,2,3,4,5,5,6,7,8,8,9];
    turn(shell,p,axis,heights.map((h,i) => [
        h*r,Math.sqrt(1-h*h)*r*(h===-0.36 ? 0.967 : 1),palette[steps[i]]
    ]),sides,{wobble:0.023});
    for (const [face,size,paint] of windows) {
        const w = unit(face);
        const pos = add(p,w,r*Math.sqrt(1-size*size));
        port(lamps,pos,w,r*size,paint,sides<16 ? 8 : size>0.37 ? 12 : size>0.23 ? 10 : 6);
    }
    // Carry the copper traces from one lens socket to the next.
    for (const [from,to] of seams) {
        const a = unit(windows[from][0]), b = unit(windows[to][0]);
        const trace = Array.from({length:7},(_,i) => {
            const d = unit(add(a,sub(b,a),i/6));
            return [add(p,d,0.999*r),0.036*r,j => [ink,0xf8bd8f,bark,plum][j]];
        });
        sweep(shell,trace,unit(cross(a,b)),0.66,4);
    }
    return [shell,lamps];
}

const main = [0.077,2.872,0.80], outer = [0.325,4.408,-2.139];
const sea = [1.45,1.856,2.37], spark = [0.80,2.417,3.026];
const pinkMoon = finish(globe('Rose moon',main,1.149,dusk,24,[
    [[1,0.09,-0.20],0.51,blueGlass], [[0.32,-0.05,1],0.31,duskGlass],
    [[-0.27,1,-0.03],0.45,sunGlass], [[-0.99,0.02,0.15],0.42,blueGlass],
    [[-0.13,-0.63,-0.80],0.38,duskGlass], [[-0.32,0.35,1],0.17,blueGlass],
    [[0.64,0.54,0.61],0.13,duskGlass], [[-0.54,0.73,-0.54],0.19,duskGlass],
    [[-0.68,-0.66,0.5],0.21,sunGlass], [[0.50,-0.82,-0.09],0.17,sunGlass],
],[[0,6],[6,1],[1,5],[5,3],[3,8],[2,7],[4,9]]),[-1.04892,1.72297,-0.32439],[1.20256,4.02065,1.92408]);
const purpleMoon = finish(globe('Twilight moon',outer,0.89,comet,18,[
    [[0,0.5,1],0.42,duskGlass], [[1,0.12,0.33],0.49,sunGlass],
    [[0.38,1,-0.43],0.25,duskGlass], [[-0.82,-0.26,0.10],0.35,blueGlass],
    [[0,-0.65,-1],0.42,duskGlass], [[0.93,0.42,-0.38],0.12,duskGlass],
],[[0,1],[1,5],[5,2],[3,4]]),[-0.56455,3.51886,-3.027435],[1.21381,5.29656,-1.25097]);

const plinth = part('Verdigris pedestal');
turn(plinth,[0,0,0],Y,[
    [0,0.935,ink],[0.025,0.99,plum],[0.085,1,teal],[0.112,0.99,aqua],
    [0.14,0.97,green],[0.17,0.945,0x395879],[0.32,0.85,0x588288],
    [0.50,0.665,0x69a9a4],[0.625,0.47,0x86cfb3],[0.686,0.31,green],
    [0.708,0.27,soot],
],20,{wobble:0.027});
for (let i=0; i<7; ++i) {
    const d = radial(X,Z,tau*i/7-0.57);
    const size = [0.23,0.13,0.17][i%3];
    port(plinth,add([0,0.31,0],d,0.85),add(d,Y,1.1),size,i%3 ? blueGlass : duskGlass,6);
}
const foot = finish([plinth],[-1.00235,0,-1.00235],[1.00235,0.70768,1.00235]);

// A pierced, scalloped cuff slides over the post. Its two seats use
// different offsets, since the loose spindle turns about its own pivot.
function cuff(p,w,r) {
    const collar = part('Moonstone bearing');
    turn(collar,p,w,[
        [-0.67,0.14,ink],[-0.67,0.92,soot],[-0.55,1,green],[-0.46,0.99,iris],
        [0.27,0.954,0x76618e],[0.49,1,lilac],[0.57,1.01,0xeabac1],[0.67,0.93,iris],
        [0.67,0.14,soot],
    ].map(([h,d,c]) => [h*r,d*r,c]),10,{loop:true});
    const v = unit(cross(w,X)), u = cross(v,w);
    for (let i=0; i<5; ++i) {
        const d = radial(u,v,i*tau/5-0.53);
        port(collar,add(p,d,0.94*r),d,r*(i%2 ? 0.29 : 0.44),duskGlass,6);
    }
    return collar;
}

function spindle(a,b,r) {
    const wood = part('Bell crank and lynchpin'), w = unit(sub(b,a));
    const crossbar = unit([0.21,0.04,-1]);
    const pivot = add(b,w,-0.70*r);
    timber(wood,a,add(b,w,-0.3*r),0.51*r,0.93);
    turn(wood,b,w,[
        [-2.2,0.53,bark],[-1.8,0.56,rust],[-1.0,0.70,0x622d3f],[-0.21,0.91,0x733337],
        [-0.16,0.95,bark],[-0.10,0.95,gold],[-0.06,0.94,straw],[0,0.89,rust],
        [0,0.76,bark],[-0.16,0.70,ink],[-1.12,0.49,ink],
    ].map(([h,d,c]) => [h*r,d*r,c]),10);
    timber(wood,add(pivot,crossbar,-1.38*r),add(pivot,crossbar,1.38*r),0.21*r,0.86);
    const pin = add(pivot,crossbar,1.03*r);
    timber(wood,add(pin,w,-0.49*r),add(pin,[-0.1,1,-0.29],r),0.18*r,0.81);
    trim(wood,pin,crossbar,r*0.39,r*0.61,[ink,bark,0x9d4862,0xe3a384,plum],8);
    return wood;
}
const post = finish([
    spindle([0.04,0.50,0.02],[0.065,2.03,0.72],0.35),
    cuff([0.04,1.103,0.345],unit([-0.05,1,0.34]),0.48),
],[-0.52056,0.49907,-0.52561],[0.62183,2.21111,1.04987]);
const smallCuff = finish([cuff([-0.02,0.663,0],unit([-0.08,1,0]),0.29)],
    [-0.32780,0.36498,-0.29118],[0.28749,0.96195,0.29136]);
const spare = finish([spindle([0.03,0,-0.02],[-0.06,1.48,-0.04],0.28)],
    [-0.303,-0.021,-0.44378],[0.192,1.57651,0.40524]).concat(smallCuff);

// Blue crescent with a tapered horn at either end. The lever and
// the two projecting wooden pins stay rigidly attached to the grip.
const moonGrip = part('Crescent handle');
const out = unit([-0.42,0,-0.91]), flank = unit(cross(out,Y));
const hub = [-0.594,0.91,-0.797];
timber(moonGrip,[-0.16,1.099,0.05],add(hub,out,0.11),0.082,1.25);
trim(moonGrip,add(hub,out,-0.185),out,0.127,0.137);
for (const sign of [-1,1]) {
    const tip = add(add(hub,Y,sign*0.49),out,0.57);
    timber(moonGrip,add(tip,Y,-0.182),add(tip,Y,0.17),0.044);
    const path = [[-0.04,0.185,green,0],[0.18,0.17,teal,0.065],[0.38,0.152,aqua,0.17],
        [0.509,0.124,teal,0.33],[0.56,0.099,aqua,0.518],[0.53,0.082,teal,0.65],
        [0.43,0.045,aqua,0.75],[0.36,0.012,frost,0.81]];
    sweep(moonGrip,path.map(([h,r,c,offset]) => [add(add(hub,Y,sign*h),out,offset),r,c]),flank,0.70,8);
    port(moonGrip,add(hub,flank,sign*0.112),scale(flank,sign),0.154,blueGlass,8);
}
const handle = finish([moonGrip],[-1.13378,0.18764,-1.54927],[-0.13524,1.66959,0.12205]);

const boom = part('Planet train');
const w = unit(sub(outer,main));
timber(boom,add(main,w,1.0),add(outer,w,-0.64),0.22,0.82);
trim(boom,add(main,w,1.32),w,0.386,0.42,[ink,gold,0xf0b361,straw,rust],8);
trim(boom,add(main,w,1.83),w,0.292,0.168,[bark,0x91455d,0xc56e64,0xee947a,plum],9);
trim(boom,add(outer,w,-0.986),w,0.423,0.44,[soot,0x453567,violet,iris,soot],10);
const v = unit(cross(w,X));
timber(boom,add(add(main,w,1.83),v,-0.18),add(add(main,w,1.83),v,0.431),0.074);
for (let i=0; i<5; ++i) {
    const side = radial(cross(v,w),v,tau*i/5+0.16);
    port(boom,add(add(main,w,1.32),side,0.34),side,0.166,blueGlass,6);
}
const smalls = globe('Lagoon',sea,0.455,tide,12,[
    [X,0.42,duskGlass],[[0.3,0.02,1],0.36,blueGlass],[[-0.65,0.5,-0.2],0.28,duskGlass],
]).concat(globe('Satellite',spark,0.30,comet,10,[[[0.35,0.9,0.55],0.46,sunGlass]]));
for (const [a,b,r] of [[main,sea,0.113],[sea,spark,0.074]]) {
    const axis = unit(sub(b,a)), seat = add(b,axis,-(b===sea ? 0.462 : 0.31));
    timber(boom,a,b,r,1.16);
    trim(boom,seat,axis,r*1.53,r*1.32);
}
const arm = finish([boom,...smalls],[-0.222,1.37,-1.581],[1.90773,4.228,3.32671]);

// A single hollow bowl. Pull the near rim down to form the boarding
// channel, keeping the far side and the passenger's footing level.
const bowl = part('Hollow gondola'), base = [0.55,0,0.01];
const rim = [
    [0.648,0.19,ink,plum],[0.66,0.315,plum,bark],[0.70,0.43,0x92514b,plum],
    [0.735,0.48,rust,plum],[0.758,0.50,ink,plum],[0.827,0.63,bark,0x994f86],
    [1.04,0.876,0xad6647,0xb45693],[1.21,0.964,0xc9804c,0xc56290],
    [1.31,1.005,0x834637,0x803d71],[1.341,1.022,bark,0x763866],
    [1.37,1.048,gold,0xb4578b],[1.448,1.062,0xf0aa60,0xca699c],
    [1.536,1.045,straw,0xe68aac],[1.57,1.01,0xffdd87,0xffb4cd],
    [1.557,0.962,0xe7a258,0xe984ad],[1.57,0.804,0xffd580,0xc36091],
    [1.538,0.748,0xf3b06b,0xb95183],[1.41,0.708,0xa5573c,0x853965],
    [1.332,0.714,ink,0x713260],[1.23,0.704,0x65353a,0x783968],
    [0.988,0.565,0x965645,0x804061],[0.887,0.47,bark,0x703558],
    [0.873,0.374,0x995532,0x995532],[0.878,0.313,gold,gold],[0.88,0.25,0xaa613b,0xaa613b],
];
const count = 40;
function opening(p,row,i,angle) {
    const [h,r] = rim[row];
    const n = Math.min(i,count-i);
    const drop = [0.69,0.616,0.365,-0.055][n] || 0;
    p[1] = h - drop*Math.max(0,h-0.70) + 0.012*r*sin(5*angle);
    const reach = n<4 ? (1.055-r)*Math.max(0,r-0.5)*0.25 : 0;
    p[0] += reach + 0.012*r*cos(4*angle);
}
turn(bowl,base,Y,rim.map(([h,r,c,pink]) => [h,r,i => i<4 || i>count-4 ? pink : c]),count,{shape:opening});

const fittings = part('Basket hammered copper');
// Set small copper lozenges into the rim between the larger bosses.
for (let i=0; i<8; ++i) {
    const d = radial(X,Z,0.566+(i+0.5)*(tau-1.13)/8);
    turn(fittings,add([0.55,1.457,0.01],d,1.052),d,[
        [-0.046,0.080,bark],[0.014,0.073,rust],[0.038,0.046,bone],
    ],4,{across:Y,shape(p) { p[1] = 1.457+(p[1]-1.457)*0.75; }});
}
for (let i=0; i<9; ++i) {
    const d = radial(X,Z,0.566+i*(tau-1.13)/8);
    const n = add(d,Y,-0.41);
    const r = i%2===0 ? 0.134 : 0.11;
    port(fittings,add([0.55,1.35,0.01],d,1.014),n,r,[rust,green,0x8cac83],8);
    if (i%2===1) {
        port(fittings,add([0.55,0.963,0.01],d,0.764),add(d,Y,-1.14),0.168,[bark,green,0x7eb3a6],9);
    }
}
trim(fittings,[0.55,0.702,0.01],Y,0.34,0.094,[soot,green,teal,straw,bark],14);

function peg(piece,origin,end,r) {
    const w = unit(sub(end,origin));
    timber(piece,origin,end,r*0.67,1.49);
    const p = add(end,w,-1.16*r);
    for (let k=-1; k<=1; ++k) {
        const d = add(w,Y,0.16*sin(k+end[0]*3));
        turn(piece,add(p,w,k*r*0.31),d,[
            [-0.235*r,0.78*r,0x572833],[0.037*r,1.045*r,0xffd780],[0.225*r,0.8*r,0x79412b],
        ],7);
    }
    return p;
}

// Turn the lay of the rope along its length. Two warm ridges roll
// around a dark core. A separate hitch cinches each end at its peg.
function rope(piece,a,b) {
    const w = unit(sub(b,a)), length = Math.hypot(...sub(b,a));
    const lay = i => [0x58312f,0xd08b46,0xf6d384][i%3];
    const path = Array.from({length:36},(_,i) => [i*length/35,0.036,lay]);
    turn(piece,a,w,path,6,{twist:-12.4,wobble:0.035});
    for (const [p,s] of [[a,1],[b,-1]]) {
        trim(piece,add(p,w,0.153*s),w,0.047,0.095,[bark,gold,bone,straw,bark],7);
    }
}

function pulley(p,axis,withLoop) {
    const jade = part('Polished malachite'), plate = part('Spoke plate');
    const r = withLoop ? 0.315 : 0.205;
    const w = unit(axis);
    const center = add(p,w,withLoop ? 0.068 : 0.15);
    turn(jade,center,w,[
        [-0.966,0.21,0x2c4850],[-0.795,0.61,0x36735f],[-0.664,0.74,0x58aa80],
        [-0.23,0.96,green],[0.24,0.98,0x337762],[0.61,0.804,0x49a177],
        [0.75,0.68,0x63bf8c],[0.914,0.389,0x8ad797],[0.965,0.25,0x5b9b72],
    ].map(([h,d,c]) => [h*r,d*r,c]),14,{twist:0.95,wobble:0.064});
    turn(plate,p,w,[
        [-0.095,0.32,ink],[-0.079,0.393,green],[-0.055,0.414,0xa26746],
        [0.033,0.412,0x875141],[0.060,0.404,straw],[0.082,0.38,0xcd7a48],
        [0.08,0.30,bark],[0.055,0.256,plum],
    ],12);
    const tangent = unit(cross(w,X));
    for (let i=0; i<5; ++i) {
        const d = radial(cross(tangent,w),tangent,tau*(i+0.25)/5);
        port(jade,add(add(center,w,0.51*r),d,0.835*r),unit(add(d,w,0.65)),0.17*r,[bark,teal,gold],6);
    }
    if (withLoop) {
        const q = add(center,w,0.328);
        const axis = unit([0.63,0,0.76]);
        trim(jade,add(q,w,-0.046),w,0.126,0.075);
        turn(jade,q,axis,[
            [-0.032,0.047,plum],[-0.029,0.082,0xc24d8b],[0,0.096,0xeb8a9e],
            [0.024,0.084,0xfdadbf],[0.034,0.050,0x8d3e71],
        ],10,{loop:true});
    }
    return [jade,plate];
}
const hubTop = [0.55,4.47,0.01];
const pegs = part('Lashed hardwood pegs'), ropes = part('Braided falls');
const ends = [
    [1.27,4.48,0.078],[0.816,4.43,0.625],[0.213,4.461,0.609],
    [-0.147,4.498,-0.013],[0.33,4.48,-0.59],[0.873,4.52,-0.564],
];
const lower = [
    null,[1.04,1.269,1.303],[-0.11,1.265,1.198],
    [-0.785,1.20,-0.047],[0.099,1.253,-1.19],[1.142,1.271,-1.202],
];
for (let i=0; i<ends.length; ++i) {
    const a = peg(pegs,hubTop,ends[i],0.088);
    if (!lower[i]) continue;
    const d = unit(sub(lower[i],[0.55,1.34,0.01]));
    const b = peg(pegs,add([0.55,1.34,0.01],d,0.847),lower[i],0.15);
    if (i%2===1) rope(ropes,b,a);
}
const gondola = finish([bowl,fittings,pegs,ropes,...pulley(hubTop,Y,true)],
    [-0.78818,0.64760,-1.28228],[1.62595,4.99587,1.34051]);

// Kinked two-footed pylon at the other end of the cable.
const fork = part('Forked iron support');
const knee = [0,1.914,0.023], elbow = [-0.489,2.557,-0.43], axle = [-0.72,3.202,-0.26];
const olive = [0x172a39,0x415047,0x8d9a58,0xe7ca63,0x765329];
for (const [a,b,r] of [
    [[-0.268,-0.071,-0.125],knee,0.099],[[0.36,0.014,0.399],knee,0.146],
    [knee,elbow,0.136],[elbow,axle,0.118],
]) {
    const w = unit(sub(b,a)), l = Math.hypot(...sub(b,a));
    turn(fork,a,w,[
        [0,r,soot],[0.11*l,r,green],[0.27*l,0.96*r,0x627378],[0.72*l,0.82*r,0xa5a493],
        [0.885*l,0.88*r,0x8b8079],[l,r,green],
    ],8,{twist:0.15});
    const center = add(a,w,a===knee || a===elbow ? 0.022 : 1.15*r);
    trim(fork,center,w,1.47*r,r*2.12,olive,8);
    trim(fork,center,w,1.505*r,r*0.60,[green,0x827140,0xc39642,straw,bark],8);
    port(fork,add(center,Z,r*1.41),Z,0.84*r,[rust,green,aqua],8);
}
const normal = unit([-0.043,1,0.325]);
const spindleAxis = unit(cross(normal,X));
const polePegs = part('Terminal spokes');
for (let i=0; i<6; ++i) {
    const d = radial(cross(spindleAxis,normal),spindleAxis,tau*i/6+0.078);
    peg(polePegs,axle,add(axle,d,0.727+0.032*sin(i)),0.092);
}
const pole = finish([fork,polePegs,...pulley(axle,normal,false)],
    [-1.45858,-0.08034,-0.96084],[0.56444,3.61691,0.60544]);

const core = [...pinkMoon,...post,...foot];
const projector = [...core,...handle,...purpleMoon,...arm];
const counts = {};
for (const [suffix,items] of [
    ['',projector],['_1',pinkMoon],['_3',core],['_5',post],['_6',purpleMoon],
    ['_17',handle],['_105',spare],['_106',foot],['_107',smallCuff],
]) {
    const id = 'planet_projector'+suffix;
    counts[id] = publish(id,items);
}
counts.planet_gondola = publish('planet_gondola',gondola);
counts.planet_gondola_pole = publish('planet_gondola_pole',pole);

function stage(name,items,x,y,z,yaw) {
    const root = bpy.data.objects.new(name,null);
    C.scene.collection.objects.link(root);
    root.empty_display_size = 0.12;
    root.location = [x,y,z];
    root.rotation_euler = [0,0,yaw];
    for (const ob of items) ob.parent = root;
    return root;
}
stage('Projector',projector,-1.74,0,0,-1.05);
stage('Gondola',gondola,2.85,-0.02,-0.18,-0.76);
stage('Terminal',pole,1.22,-1.12,0.031,-0.18).rotation_euler[1] = 0.162;
stage('Spare',spare,-0.16,-0.48,0.023,-0.86);
const floor = [[-60,-60,-0.02],[60,-60,-0.02],[60,60,-0.02],[-60,60,-0.02]];
mesh('Studio floor',floor,[[0,1,2],[0,2,3]],floor.map(() => rgb(0x3e324d)));
studio([0.08,0,2.465],9.85,[0,-1,0.275]);
C.scene.view_settings.exposure = -1.27;
C.scene.cycles.device = 'CPU';
C.scene.render.threads_mode = 'FIXED';
C.scene.render.threads = 4;
for (const screen of bpy.data.screens) {
    for (const area of screen.areas) {
        if (area.type === 'VIEW_3D') area.spaces.active.shading.color_type = 'VERTEX';
    }
}
await ba.session.save({path:params.out+'/orrery.blend'});
const shot = await ba.render.frame({path:params.out+'/orrery.png'});
return {file:shot.path,counts,validation:await ba.scene.validate({})};
