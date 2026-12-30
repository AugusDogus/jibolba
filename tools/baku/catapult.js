// The Catapult. Work in the original Y-up bind space so the suspension,
// steering and four sections of the throwing arm can move independently.
import bpy from 'bpy';
import { start, mesh, publish, studio } from './studio.js';

start();
const { PI, cos, sin, abs } = Math;
const X = [1, 0, 0], Y = [0, 1, 0], Z = [0, 0, 1];
const rgb = c => [c >> 16, c >> 8 & 255, c & 255];
const mul = (a, s) => a.map(v => v * s);
const add = (a, b, s = 1) => a.map((v, i) => v + s*b[i]);
const sub = (a, b) => add(a, b, -1);
const mix = (a, b, t) => add(a, sub(b, a), t);
const unit = a => mul(a, 1 / Math.hypot(...a));
const cross = ([x,y,z], [a,b,c]) => [y*c-z*b, z*a-x*c, x*b-y*a];
const baku = ([x,y,z]) => [x, -z, y];
const [ink, knot, bark, oak, maple, honey, straw, cream, parchment, olive, rust, hide, peach] =
    [0x241429, 0x462132, 0x683320, 0x945224, 0xc37c31, 0xf6bd53, 0xf5d580,
     0xffefb6, 0xceb472, 0x867441, 0x843826, 0xc46542, 0xffb174].map(rgb);
const brush = (color, t) => mix(color, t < 0 ? ink : cream, abs(t));

// Build a closed skin around successive cross sections. Annular sections
// return to the first ring. A horn ends at a single, unrounded point.
function loft(name, n, rows, sample, tip = null, annular = false) {
    const points = [], colors = [], faces = [];
    function vertex([p, c]) {
        colors.push(c);
        return points.push(p)-1;
    }
    const rings = rows.map((row, k) => Array.from({length:n}, (_, i) =>
        vertex(sample(row, 2*PI*i/n, i, k))));
    function cap(ring, apex) {
        const center = field => mul(ring.map(v => field[v]).reduce((a,b) => add(a,b)), 1/n);
        const middle = vertex(apex ?? [center(points), center(colors)]);
        ring.forEach((v,i) => faces.push([v, ring[(i+1)%n], middle]));
    }
    for (let k = 1; k < rings.length + Number(annular); ++k) {
        const a = rings[k-1], b = rings[k%rings.length];
        for (let i = 0; i < n; ++i) {
            const j = (i+1)%n;
            faces.push([a[i],a[j],b[j]], [a[i],b[j],b[i]]);
        }
    }
    if (!annular) {
        cap(rings[0].slice().reverse());
        cap(rings[rings.length-1], tip);
    }
    return {name, points, colors, faces};
}

function frame(axis) {
    const v = unit(cross(axis, abs(axis[0]) < 0.9 ? X : Y));
    return [cross(v, axis), v];
}

// Axial cuts are [distance, radius, paint]. Recesses in the end grain
// are cuts in the wood, so they catch grazing light as the wheels turn.
function turn(name, center, axis, n, cuts, tip, annular = false) {
    const [u,v] = frame(axis);
    return loft(name, n, cuts, ([h,r,c], a, i) => {
        const p = add(add(add(center,axis,h), u, r*cos(a)), v, r*sin(a));
        return [p, brush(c, 0.075*sin(7.71*i+2*h)+0.08*cos(a-0.5))];
    }, tip, annular);
}

// Each branch follows a crooked line through oval sections. Twist the
// bark ridges around the bend and darken the channels between them.
function branch(name, axis, rows, n = 12) {
    const [u,v] = frame(axis);
    return loft(name, n, rows, ([[x,y,z],w,d,c], a, i, k) => {
        const angle = a + 0.14*sin(1.53*k + a);
        const ridge = sin(2.42*i+0.62*k) + 0.48*cos(4.41*i+0.38*k);
        const r = 1 + 0.059*ridge;
        const p = add(add([x,y,z], u, w*r*cos(angle)), v, d*r*sin(angle));
        return [p, brush(c, 0.24*ridge + 0.09*sin(a*3))];
    });
}

// Long, tapered chisel cuts follow the twisting ridges on the parent
// branch. Each begins and ends on the surface of that same branch.
function grain(branch, n, axis, column, first, widths) {
    const a = column*2*PI/n, [u,v] = frame(axis);
    const normal = add(mul(u,cos(a)),v,sin(a));
    const path = widths.map((w,i) => [branch.points[(first+i)*n+column],w]);
    return ridge('Chisel mark',normal,path,honey,knot);
}

// Scalloped dark collars, two bands of ochre, and a curved ivory point.
function horn(base, bend, end, radius) {
    const axis = unit(sub(end,base)), [,v] = frame(axis);
    const rows = [[0,0.78,knot],[0.12,1.06,ink],[0.155,1.08,olive],[0.2,1,bark],
                  [0.245,1.04,parchment],[0.28,0.98,knot],[0.49,0.76,olive],
                  [0.72,0.46,parchment],[0.88,0.21,straw]];
    const large = radius > 0.11;
    const cuts = large ? rows : rows.filter((_,i) => i%2 === 0);
    return loft('Ringed tusk', large ? 8 : 6, cuts, ([t,r,c],a) => {
        const p = mix(mix(base,bend,t), mix(bend,end,t), t);
        const tangent = unit(mix(sub(bend,base),sub(end,bend),t));
        const around = unit(cross(v,tangent)), up = cross(tangent,around);
        const tone = 0.21*sin(a-0.9) + 0.09*cos(3*a);
        return [add(add(p,around,r*radius*cos(a)),up,r*radius*sin(a)),brush(c,tone)];
    }, [end,cream]);
}

// A ridge with a dark and a sunlit flank. The fourth edge sits in the
// surface underneath it. Used for the whorls of grain and leather seams.
function ridge(name, normal, path, light, shade) {
    return loft(name, 4, path, ([p,w], a, i, k) => {
        const before = path[Math.max(0,k-1)][0], after = path[Math.min(k+1,path.length-1)][0];
        const side = unit(cross(normal, sub(after,before)));
        const q = add(add(p,side,w*cos(a)),normal,w*sin(a));
        return [q, [light,shade,knot,ink][i]];
    });
}

function burl(p, axis, r) {
    const cuts = [[-0.79,0.83,bark],[-0.076,1,oak],[0.049,0.86,honey],[0.121,0.657,oak],
                  [0.086,0.53,knot],[0.135,0.37,maple],[0.14,0.18,bark]];
    return turn('Knot',p,axis,8,cuts.map(([h,d,c]) => [r*h,r*d,c]));
}

function spindle(origin, axis, length, r, double) {
    const left = double ? [[-length/2,0.079*r,straw],[-length/2+1.35*r,r,honey],[-length/2+1.7*r,0.67*r,knot]]
                        : [[-length/2,0.58*r,knot]];
    const cuts = [...left, [length/2-2.4*r,0.68*r,bark],[length/2-1.71*r,0.75*r,ink],
                  [length/2-1.5*r,1.02*r,bark],[length/2-1.33*r,r,honey],
                  [length/2-1.18*r,0.91*r,oak],[length/2-0.65*r,0.48*r,maple]];
    return turn('Axle pin',origin,axis,8,cuts,[add(origin,axis,length/2),honey]);
}

function stud(root, axis, depth, radius) {
    const cuts = [[0,radius,knot],[0.292*depth,0.935*radius,maple]];
    const spike = turn('Flint tread',root,axis,4,cuts,[add(root,axis,depth),cream]);
    spike.smooth = false;
    return spike;
}

function wheel(side, front, hub, broken = false) {
    const r = front ? 0.451 : 0.31, w = front ? 0.177 : 0.139;
    const axis = mul(X,side), center = [side*(front ? 0.944 : 0.759),hub[1],hub[2]];
    const axle = [side*(front ? 0.91073 : 0.73654),hub[1],hub[2]];
    const length = broken ? (front ? 0.84092 : 0.63784) : (front ? 1.04492 : 0.8248);
    const parts = [spindle(broken ? center : axle, axis, length, front ? 0.125 : 0.092, broken)];
    const cuts = [
        [-0.84,0.26,knot],[-1,0.9,olive],[-0.94,0.98,cream],
        [-0.68,0.987,olive],[-0.44,0.995,olive],[0.42,0.995,parchment],
        [0.61,0.973,olive],[0.89,1,cream],[1,0.91,parchment],
        [0.85,0.83,olive],[0.87,0.76,straw],[0.86,0.44,parchment],
        [0.98,0.36,cream],[0.84,0.23,knot],
    ].map(([h,d,c]) => [h*w,r*d,c]);
    const teeth = 8;
    parts.push(turn('Scored rim',center,axis,2*teeth,cuts));
    const at = (h,d,a) => add(add(add(center,axis,w*h),Y,r*d*cos(a)),Z,r*d*sin(a));
    for (let i = 0; i < teeth; ++i) {
        const a = 2*PI*i/teeth;
        parts.push(stud(at(0,0.944,a), [0,cos(a),sin(a)], (front ? 0.57795 : 0.3852)-r*0.944, 0.168*r));
    }
    const curl = Array.from({length:17}, (_,i) => {
        const a = 0.76+0.5*i;
        return [at(0.868, 0.425+0.0197*i, side*a), (i === 0 || i === 16 ? 0.011 : 0.037)*r];
    });
    parts.push(ridge('End grain', axis, curl, cream, oak));
    return parts;
}

// The fork grows from two low runners. Their toe hooks turn in toward
// each other and the tall tines splay out past the sides of the fork.
function toe(s) {
    return [
        branch('Front root',Z,[
            [[0.44*s,0.42,0.33],0.21,0.18,bark], [[0.51*s,0.431,0.81],0.23,0.24,oak],
            [[0.6*s,0.405,1.21],0.197,0.213,maple], [[0.625*s,0.357,1.52],0.211,0.213,oak],
            [[0.61*s,0.335,1.63],0.16,0.161,knot],
        ],10),
        horn([0.614*s,0.34,1.548],[0.702*s,0.1995,2.105],[0.349*s,0.499,2.1993],0.149),
    ];
}

function fork(s) {
    const parts = [
        branch('Great tine',Y,[
            [[0.51*s,0.28,1.173],0.16,0.42,knot], [[0.525*s,0.44,1.156],0.247,0.51,oak],
            [[0.52*s,0.623,1.015],0.225,0.45,maple], [[0.59*s,0.768,0.899],0.238,0.35,oak],
            [[0.69*s,1.148,0.691],0.186,0.275,maple], [[0.79*s,1.413,0.612],0.17,0.213,honey],
            [[0.866*s,1.529,0.567],0.129,0.198,bark], [[0.882*s,1.623,0.544],0.113,0.123,ink],
        ],16),
        horn([0.848*s,1.489,0.565],[0.9787*s,2.148,0.245],[0.771*s,2.54599,0.413],0.123),
    ];
    const spot = parts[0].points[3*16+12+s];
    parts.push(burl(spot,unit([0.33*s,0.57,0.85]),0.096));
    for (const side of [-1,1]) {
        parts.push(grain(parts[0],16,Y,side === 1 ? 12 : 4,1,[0.005,0.021,0.013,0.024,0.007]));
        parts.push(grain(parts[0],16,Y,side === 1 ? 12+2*s : 4-2*s,2,[0.006,0.025,0.014,0.006]));
        parts.push(grain(parts[0],16,Y,side === 1 ? 12-s : 4+s,3,[0.003,0.014,0.008,0.003]));
    }
    return parts;
}

function spurs(s) {
    const parts = [
        branch('Rear tine',Y,[
            [[0.324*s,0.255,0.251],0.242,0.338,knot], [[0.435*s,0.492,0.233],0.252,0.458,oak],
            [[0.493*s,0.682,0.187],0.228,0.406,bark], [[0.561*s,0.882,0.131],0.228,0.329,maple],
            [[0.635*s,1.086,0.065],0.189,0.229,oak], [[0.733*s,1.265,-0.013],0.089,0.133,honey],
            [[0.761*s,1.324,-0.038],0.063,0.099,bark],
        ]),
        horn([0.725*s,1.211,-0.022],[0.796*s,1.353,-0.052],[0.79*s,1.69,-0.141],0.087),
        branch('Hock',Y,[
            [[0.32*s,0.284,-0.377],0.203,0.307,knot], [[0.422*s,0.439,-0.362],0.233,0.356,bark],
            [[0.516*s,0.682,-0.323],0.189,0.313,oak], [[0.614*s,0.911,-0.436],0.156,0.17,maple],
            [[0.673*s,1.052,-0.556],0.074,0.105,bark],
        ],10),
        horn([0.638*s,0.967,-0.504],[0.733*s,1.094,-0.57],[0.724*s,1.35,-0.671],0.077),
    ];
    parts.push(grain(parts[0],12,Y,3-s,1,[0.004,0.019,0.029,0.018,0.009,0.005]));
    parts.push(grain(parts[0],12,Y,9+s,1,[0.004,0.014,0.022,0.009,0.005]));
    parts.push(grain(parts[2],10,Y,2-s,1,[0.003,0.026,0.01,0.004]));
    return parts;
}

function tail(s) {
    return [
        branch('Runner',Z,[
            [[0.371*s,0.334,-1.412],0.087,0.078,knot], [[0.402*s,0.342,-1.247],0.094,0.143,oak],
            [[0.321*s,0.366,-0.898],0.221,0.195,maple], [[0.255*s,0.387,-0.532],0.277,0.214,oak],
            [[0.277*s,0.439,-0.171],0.245,0.289,bark], [[0.411*s,0.376,0.375],0.265,0.223,oak],
            [[0.455*s,0.446,0.674],0.178,0.245,knot],
        ],9),
        horn([0.37*s,0.34,-1.295],[0.422*s,0.286,-1.653],[0.239*s,0.448,-1.76871],0.098),
    ];
}

function spurEnd(s) {
    return [
        branch('Heel',Y,[
            [[0.345*s,0.325,-0.855],0.15,0.21,bark], [[0.358*s,0.486,-0.866],0.126,0.158,oak],
            [[0.371*s,0.553,-0.885],0.085,0.111,maple], [[0.386*s,0.573,-0.904],0.049,0.063,bark],
        ],8),
        horn([0.368*s,0.512,-0.891],[0.402*s,0.644,-0.946],[0.395*s,0.764,-1.077],0.05),
    ];
}

function seat() {
    const center = [0,0.509,1.132];
    return turn('Saddle',center,Y,14,[
        [-0.109,0.37,knot],[-0.041,0.436,oak],[0.042,0.456,bark],[0.112,0.425,oak],
        [0.153,0.403,maple],[0.168,0.354,honey],[0.146,0.329,oak],[0.084,0.303,knot],
        [0.007,0.287,bark],[-0.081,0.276,knot],
    ],null,true);
}

function crossbar(origin, half, r) {
    return turn('Ash beam',origin, X, 8, [
        [-half,0.85*r,knot],[-0.8*half,1.16*r,olive],[-0.71*half,r,parchment],
        [-0.28*half,0.9*r,cream],[0.343*half,0.925*r,straw],[0.64*half,r,parchment],
        [0.77*half,1.137*r,olive],[half,0.875*r,knot],
    ]);
}

// The leather dips under tension. Fold its edges over into rolled hems
// and gather the hide in a keeper at the middle of each strap.
function strap(front, half = false) {
    const s = front ? 1 : -1;
    const hem = [[0.069,0,oak],[0.081,0.037,peach],[0.055,0.043,hide],[-0.053,0.043,rust],
                 [-0.076,0.031,peach],[-0.065,-0.016,knot],[-0.051,-0.038,rust],[0.059,-0.038,hide]];
    const line = x => [x,(front ? 1.337 : 1.569)+(front ? 0.219 : -0.039)*abs(x),
                       (front ? 0.67 : 0.266)+(front ? -0.038 : 0.181)*abs(x)];
    const cuts = [-0.944,-0.752,-0.32,0,0.32,0.752,0.944].filter(x => !half || x >= 0);
    const belt = loft('Tension strap',8,cuts,(x,a,i) => {
        const [h,d,c] = hem[i];
        return [add(line(x),[0,h,d]),brush(c,0.097*sin(18*x+i))];
    });
    const parts = [belt, turn('Strap keeper',line(0),X,8,[
        [-0.062,0.076,knot],[-0.054,0.098,peach],[0.04,0.098,rust],[0.063,0.078,maple],
    ])];
    for (const side of half ? [1] : [-1,1]) {
        const lace = [-1,0,1].map(i =>
            [add(line(side*(0.21+i*0.035)),[0,0.066*i,0.044*s]),i ? 0.009 : 0.015]);
        parts.push(ridge('Saddle stitch',mul(Z,s),lace,cream,honey));
        const path = [0.145,0.342,0.689,0.806].map((x,i) =>
            [add(line(side*x),[0,0.033,0.042*s]), i === 0 || i === 3 ? 0.005 : 0.013]);
        parts.push(ridge('Seam',mul(Z,s),path,peach,knot));
    }
    return parts;
}

function yoke(s) {
    const center = [0.854*s,1.552,0.55];
    return [
        turn('Leather socket',center,Y,8,[
            [-0.14,0.135,knot],[-0.104,0.165,rust],[-0.092,0.165,peach],[-0.074,0.159,rust],
            [0.028,0.152,hide],[0.044,0.163,peach],[0.061,0.162,hide],[0.074,0.125,knot],
        ]),
        stud(add(center,[0,-0.016,0.141]),Z,0.061,0.058),
        // The dark socket sits behind the rotating root of the arm.
        turn('Hinge', [0,1.4138,0.43573],mul(X,s),7,[
            [0.076,0.068,knot],[0.146,0.107,oak],[0.167,0.108,honey],[0.186,0.087,bark],
            [0.563,0.087,olive],[0.659,0.087,knot],
        ]),
    ];
}

function body() {
    const keel = branch('Hollow log',Z,[
        [[0,0.383,-1.174],0.129,0.109,bark], [[0,0.393,-0.946],0.354,0.181,oak],
        [[0,0.444,-0.318],0.433,0.23,oak], [[0,0.502,0.26],0.59,0.308,maple],
        [[0,0.369,0.859],0.52,0.142,bark], [[0,0.332,1.287],0.523,0.153,oak],
        [[0,0.369,1.537],0.511,0.198,maple], [[0,0.381,1.66],0.366,0.166,oak],
        [[0,0.389,1.712],0.218,0.122,bark],
    ],12);
    const floor = turn('Seat well',[0,0.50883,1.1401],Y,14,[
        [-0.124,0.382,bark],[-0.014,0.325,knot],[0,0.265,bark],[0.002,0.176,oak],
    ]);
    const parts = [keel, seat(), floor, burl([0,0.384,1.727],Z,0.103),
                   crossbar([0,1.172,0.128],0.711,0.079), ...strap(true), ...strap(false)];
    for (const s of [-1,1]) {
        parts.push(...toe(s), ...fork(s), ...spurs(s), ...tail(s), ...spurEnd(s), ...yoke(s));
    }
    return parts;
}

// The short overlaps between sections conceal the hinge lines when the
// throwing arm flexes. The open mouth looks down +Z at the stone mount.
function shaft(base, end, r, foot = false) {
    const d = sub(end,base), length = Math.hypot(...d);
    const cuts = foot ? [
        [0,0.87,knot],[0.024,1.04,honey],[0.074,1.039,parchment],[0.099,0.955,olive],
        [0.254,0.88,straw],[0.29,0.931,knot],[0.332,1,oak],[0.366,0.95,ink],
        [0.439,0.92,olive],[0.516,0.874,cream],[length-0.063,0.657,parchment],
        [length+0.022,0.603,olive],
    ] : [
        [-0.023,0.83,bark],[-0.006,1.104,olive],[0.018,1.107,straw],[0.04,0.95,olive],
        [0.101,0.921,parchment],[length-0.043,0.884,straw],[length+0.023,0.813,olive],
    ];
    return turn('Ash spring',base,unit(d),8,cuts.map(([h,w,c]) => [h,r*w,c]));
}

function cup() {
    const spine = branch('Spoon handle', Y, [
        [[-0.002,2.508,0.401],0.059,0.056,knot], [[0,2.553,0.399],0.079,0.068,parchment],
        [[0,2.616,0.357],0.086,0.073,oak], [[0,2.798,0.251],0.104,0.061,olive],
        [[-0.006,2.972,0.222],0.115,0.051,parchment], [[0,3.11,0.223],0.096,0.053,honey],
        [[-0.01,3.272,0.289],0.067,0.049,straw], [[-0.02,3.338,0.369],0.044,0.036,olive],
    ],10);
    const center = [-0.01,3.0099,0];
    const cuts = [
        [0.212,0.101,knot],[0.251,0.213,olive],[0.319,0.309,parchment],[0.437,0.359,straw],
        [0.473,0.365,oak],[0.493,0.394,honey],[0.525,0.393,cream],[0.539,0.359,straw],
        [0.513,0.329,olive],[0.438,0.314,straw],[0.364,0.259,parchment],[0.311,0.142,oak],
        [0.298,0.106,bark],
    ];
    const bowl = loft('Throwing cup',12,cuts,([z,r,c],a,i) => {
        const size = r*(i%2 ? 0.896 : 1);
        return [add(center,[size*sin(a),-size*cos(a),z]),brush(c,0.13*sin(4.68*i)+0.07*cos(a))];
    });
    const parts = [spine, bowl];
    for (let i = 0; i < 6; ++i) {
        const a = PI*i/3;
        const radial = (d,z) => add(center,[d*sin(a),-d*cos(a),z]);
        const reach = i%3 ? 0.467 : 0.41857;
        parts.push(horn(radial(0.086,0.246),radial(0.389,0.219),radial(reach,i%3 ? 0.69669 : 0.629),0.059));
    }
    return parts;
}

function lever(base, end) {
    const d = sub(end,base), length = Math.hypot(...d);
    return turn('Steering grip',base,unit(d),7,[
        [-0.015,0.037,bark],[0.172,0.029,straw],[0.241,0.042,olive],
        [0.255,0.056,knot],[0.269,0.058,honey],[0.289,0.056,bark],[0.34,0.046,knot],
        [length-0.026,0.056,knot],[length-0.016,0.057,honey],[length,0.042,olive],
    ]);
}

const counts = {};
function asset(id, pivot, pieces) {
    const root = bpy.data.objects.new(id, null);
    C.scene.collection.objects.link(root);
    root.empty_display_size = 0.075;
    root.location = baku(pivot);
    const objects = pieces.map(({name,points,colors,faces,smooth}) => {
        const ob = mesh(name,points.map(p => baku(sub(p,pivot))),faces,colors,smooth);
        ob.parent = root;
        return ob;
    });
    counts[id] = publish(id,objects);
    return root;
}

const hubs = [
    [-0.69207,0.45097,0.54906],[0.69,0.45,0.55],
    [-0.62478,0.31194,-0.64082],[0.62,0.31,-0.64],
];
const pivots = [[0.000855,1.4138,0.43573],[-0.002503,1.9246,0.41863],
                [-0.002503,2.2242,0.41031],[-0.002503,2.532,0.40131]];
asset('catapult_2',[0,0.46655,-1.03],body());
hubs.forEach((p,i) => asset('catapult_'+(i+3),p,wheel(i%2 ? 1 : -1,i<2,p)));
asset('catapult_7',pivots[0],[shaft([0,1.02672,0.464],pivots[1],0.132,true)]);
asset('catapult_8',pivots[1],[shaft(pivots[1],pivots[2],0.078)]);
asset('catapult_9',pivots[2],[shaft(pivots[2],pivots[3],0.069)]);
asset('catapult_10',pivots[3],cup());
const right = [-0.13066,0.50828,1.3037], left = [0.13066,0.51097,1.2978];
asset('catapult_13',right,[lever(right,[-0.16517,0.90287,1.4329])]);
asset('catapult_14',left,[lever(left,[0.17018,0.90403,1.4348])]);

// In the studio only, tip the chassis by the difference in tread depth
// so all four wheels stand on the floor. The exports retain the bind pose.
const chassis = bpy.data.objects.new('Catapult', null);
C.scene.collection.objects.link(chassis);
chassis.empty_display_size = 0.15;
for (const id of Object.keys(counts)) bpy.data.objects.get(id).parent = chassis;
chassis.rotation_euler = [-0.0443,0,0];
chassis.location = [0,0,-0.0265];

// A shattered rim exposes darker heartwood beneath the pale outer wood.
function rimPiece(teeth, offset) {
    const cut = [[-0.11,0.081,bark],[0.113,0.074,oak],[0.136,0.241,maple],[0.153,0.371,parchment],
                 [0.176,0.412,cream],[0.153,0.449,straw],[0.067,0.438,olive],[-0.074,0.442,parchment],
                 [-0.136,0.451,straw],[-0.172,0.425,cream],[-0.15,0.359,olive],[-0.105,0.189,bark]];
    const arc = Array.from({length:2*teeth+1},(_,i) => offset + PI*(i-teeth)/8);
    const chunk = loft('Split rim',cut.length,arc,(a,_,i,k) => {
        const [x,r,c] = cut[i];
        const broken = k === 0 || k === arc.length-1;
        const angle = broken ? a+0.075*sin(2*i) : a;
        const paint = broken ? mix(c,oak,0.5) : c;
        return [[x,r*cos(angle),r*sin(angle)],paint];
    });
    const parts = [chunk];
    for (let i = 1; i < arc.length; i += 2) {
        const d = [0,cos(arc[i]),sin(arc[i])];
        parts.push(stud(mul(d,0.425),d,0.154,0.086));
    }
    return parts;
}

function snap(axis, w, light = false) {
    const [u,v] = frame(axis);
    const cuts = [[-0.5,0.85,honey],[-0.379,1,light ? olive : oak],[0.21,0.943,light ? straw : knot],
                  [0.438,1,light ? parchment : bark],[0.5,0.74,light ? cream : maple]];
    return loft('Broken timber',8,cuts,([h,r,c],a,i) => {
        const tear = h < 0 || h > 0.4 ? 0.051*cos(i*2.37) : 0;
        const p = add(add(mul(axis,h+tear),u,w*r*cos(a)),v,w*r*sin(a));
        return [p,brush(c,0.14*cos(3*a))];
    });
}

const axleChips = [0.45,-0.423,-0.59,0.584].map(x => [snap(unit([x,1,0.09]),0.201)]);
const fragments = [
    rimPiece(2,-1.429), rimPiece(3,1.143), ...axleChips,
    [horn([0,0.24,0],[0,-0.092,0],[0,-0.24,0.176],0.058)],
    [horn([0,0.23,0],[0,-0.094,0.01],[0,-0.23,0.186],0.068)],
    [snap(X,0.251,true)], [snap(X,0.129,true)],
    [snap(unit([-0.854,1,0.446]),0.313)], [snap(unit([0.33,0.046,1]),0.08)],
    [horn([0,0,0],[0,0.7,-0.035],[0,0.98,0.216],0.125)],
    strap(false,true), strap(true),
    [shaft([0,1.027,0.464],pivots[1],0.132,true)], cup(),
    [spindle([0,0,0],X,1.066,0.126,true)], [spindle([0,0,0],X,0.888,0.09,true)],
    wheel(1,true,hubs[1],true), rimPiece(3,1.622), wheel(1,false,hubs[3],true),
    fork(1), spurs(1), spurEnd(1), toe(1), tail(1), [seat()],
    [snap(unit([0.6,0.424,1]),0.374)], [snap(unit([0.305,0.725,1]),0.23)],
];

// Unlike the animated attachments, flying pieces have individual origins.
// Keep the offset of the splinters from their axes of rotation.
const limits = [
    [-0.17726,-0.38940,-0.34259,0.17726,0.38940,0.34259],
    [-0.13925,-0.33445,-0.34607,0.13925,0.33445,0.34607],
    [-0.09515,-0.13225,-0.05361,0.09515,0.13225,0.05361],
    [-0.06808,-0.12367,-0.05950,0.10270,0.10678,0.05224],
    [-0.11116,-0.20327,-0.06823,0.14568,0.14922,0.07210],
    [-0.13131,-0.17312,-0.07182,0.14401,0.20767,0.06425],
    [-0.05830,-0.24301,-0.10067,0.05830,0.24301,0.10067],
    [-0.06706,-0.23177,-0.11242,0.06706,0.23177,0.11242],
    [-0.18536,-0.10582,-0.09448,0.20129,0.10582,0.09448],
    [-0.44954,-0.12140,-0.11544,0.44144,0.12140,0.12186],
    [-0.17264,-0.18540,-0.15886,0.17264,0.18540,0.15886],
    [-0.24851,-0.08227,-0.50505,0.24851,0.08227,0.50505],
    [-0.12784,-0.54478,-0.16978,0.12784,0.42523,0.16978],
    [-0.44431,-0.11332,-0.13386,0.44431,0.11332,0.13386],
    [-0.83625,-0.16586,-0.08887,0.83625,0.16586,0.08887],
    [-0.14228,-0.48018,-0.29632,0.14228,0.51526,0.32443],
    [-0.38379,-0.42927,-0.32044,0.38379,0.49206,0.35047],
    [-0.53313,-0.12566,-0.12566,0.53313,0.12566,0.12566],
    [-0.44386,-0.08967,-0.08967,0.44386,0.08967,0.08967],
    [-0.42046,-0.57935,-0.57933,0.42046,0.57935,0.57933],
    [-0.17726,-0.51580,-0.41287,0.17726,0.51580,0.41287],
    [-0.31892,-0.38520,-0.38520,0.31892,0.38520,0.38520],
    [-0.45418,-1.16358,-0.55274,0.45418,1.16358,0.55274],
    [-0.28717,-0.70382,-0.54374,0.28717,0.70382,0.54374],
    [-0.17523,-0.15414,-0.30632,0.17523,0.15414,0.30632],
    [-0.24754,-0.36794,-0.66103,0.24754,0.36794,0.46955],
    [-0.13429,-0.14279,-0.40901,0.13429,0.14279,0.40901],
    [-0.46345,-0.19772,-0.44517,0.46345,0.19772,0.44517],
    [-0.18439,-0.15323,-0.23877,0.21795,0.20857,0.25504],
    [-0.18458,-0.30178,-0.24530,0.16966,0.22604,0.37257],
];
const debris = fragments.map((parts,i) => {
    const points = parts.flatMap(p => p.points);
    const b = limits[i];
    for (let axis = 0; axis < 3; ++axis) {
        const values = points.map(p => p[axis]);
        const lo = Math.min(...values), scale = (b[axis+3]-b[axis])/(Math.max(...values)-lo);
        for (const p of points) p[axis] = b[axis]+(p[axis]-lo)*scale;
    }
    const root = asset('catbreak_'+(i+1),[0,0,0],parts);
    for (const ob of root.children) ob.hide_render = true;
    root.location = [(i%6-2.5)*1.44,3.5+1.1*Math.floor(i/6),-b[1]-0.13];
    return root;
});

// The workshop copy keeps the spare pieces in numbered rows. Bring a
// handful to the foreground and rest the lowest point of each on the floor.
const view = [0.62,-1,0.419];
const across = unit([1,view[0],0]), towards = cross(across,Z);
function show(piece, x, depth, bank, lean, angle) {
    const root = debris[piece-1];
    for (const ob of root.children) ob.hide_render = false;
    root.rotation_euler = [bank,lean,angle];
    const bottom = Math.min(...fragments[piece-1].flatMap(part => part.points.map(([u,v,w]) =>
        cos(lean)*(v*cos(bank)-w*sin(bank))-u*sin(lean))));
    root.location = add(add(mul(across,x),towards,depth),Z,-0.13-bottom);
}
show(22,-2.218,-0.021,0,-1.002,-0.821);
show(7,-2.159,0.653,0.22,1.581,0.17);
show(21,2.022,-0.253,-0.35,-PI/2,0.743);
show(19,1.832,0.693,0.26,0,0.143);
show(8,2.52,0.573,0.27,-1.57,1.765);

const ground = [[-12,-12,-0.13],[12,-12,-0.13],[12,12,-0.13],[-12,12,-0.13]];
mesh('Studio floor',ground,[[0,1,2],[0,2,3]],ground.map(() => rgb(0x2c2435)));
studio([0,-0.201,1.456],6.23,view);
C.scene.view_settings.exposure = -1.58;
for (const screen of bpy.data.screens) {
    for (const area of screen.areas) {
        if (area.type === 'VIEW_3D') area.spaces.active.shading.color_type = 'VERTEX';
    }
}
C.scene.cycles.device = 'CPU';
C.scene.render.threads_mode = 'FIXED';
C.scene.render.threads = 4;
await ba.session.save({path: params.out + '/catapult.blend'});
const shot = await ba.render.frame({path: params.out + '/catapult.png'});
return {file: shot.path, counts, validation: await ba.scene.validate({})};
