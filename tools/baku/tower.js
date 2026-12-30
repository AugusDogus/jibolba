// Nightmare Tower and its thorny echo in Rift River.
// Work at game scale, in studio coordinates. The doorway faces -Y.
import bpy from 'bpy';
import { start, mesh, luminous, publish, studio } from './studio.js';

start();
const { PI, sin, cos, abs, max, min, sqrt, hypot } = Math;
const rgb = c => typeof c === 'number' ? [c >> 16, c >> 8 & 255, c & 255] : c;
const light = (c, k) => rgb(c).map(x => x*k);
const mix = (a,b,t) => a.map((v,i) => v + (b[i]-v)*t);
const add = (a,b,t = 1) => a.map((v,i) => v + b[i]*t);
const unit = a => a.map(v => v/hypot(...a));
const cross = ([x,y,z],[u,v,w]) => [y*w-z*v,z*u-x*w,x*v-y*u];
const mean = values => values.reduce((a,b) => add(a,b)).map(v => v/values.length);
const sat = x => min(1,max(0,x));
const ink = 0x191a31, soot = 0x303044, shale = 0x434158, blue = 0x576476;
const stone = 0x727e82, sage = 0x94a193, gleam = 0xbad1ae, sky = 0xc4e1d7;

// Join successive cross sections, following the shorter diagonal at bends.
// Cap both ends, including the cut surfaces hidden in the intact tower.
function solid(name, n, rows, sample) {
    const points = [], colors = [], faces = [];
    const span = (i,j) => hypot(...add(points[j],points[i],-1));
    for (const row of rows) {
        const base = points.length;
        for (let i = 0; i < n; i++) {
            const [p,c] = sample(row,2*PI*i/n,i);
            points.push(p);
            colors.push(rgb(c));
        }
        for (let i = 0; base && i < n; i++) {
            const d = base+i, c = base+(i+1)%n, a = d-n, b = c-n;
            if (span(a,c) < span(b,d)) faces.push([a,b,c],[a,c,d]);
            else faces.push([a,b,d],[b,c,d]);
        }
    }
    for (const base of [0,points.length-n]) {
        const center = points.push(mean(points.slice(base,base+n)))-1;
        colors.push(mean(colors.slice(base,base+n)));
        for (let i = 0; i < n; i++) {
            const j = (i+1)%n;
            faces.push(base ? [base+i,base+j,center] : [j,i,center]);
        }
    }
    return mesh(name,points,faces,colors);
}

// Each knot carries a radius and a wash of paint. The ridge towards the
// guide catches a narrow streak of light on both sides of a hooked tip.
function hook(name, knots, guide, n = 8, depth = 1, fluting = 0) {
    const rows = knots.map(([x,y,z,r,c],i) => {
        const p = [x,y,z];
        const before = knots[max(0,i-1)].slice(0,3);
        const after = knots[min(i+1,knots.length-1)].slice(0,3);
        const w = unit(add(after,before,-1)), u = unit(cross(guide,w));
        return {p,r,c,u,v:cross(w,u)};
    });
    return solid(name,n,rows,({p,r,c,u,v},a) => {
        const streak = fluting*(sin(5*a+p[2]*1.09)+0.32*cos(6*a));
        const width = r*(1+0.085*streak);
        const q = add(add(p,u,width*cos(a)),v,width*depth*sin(a));
        return [q,light(c,0.94+0.24*sin(a)-0.14*cos(3*a)-0.12*cos(a)+0.29*streak)];
    });
}

const tower = [];
// The six knuckles splay in three different directions. At the top the
// stone turns sharply inward, like the chipped edge of a bird's talon.
// Elevation, half-width, front depth and radius along the centre line.
const digits = [
    [[-2.9053,13.2,-12.7,6.8],[7.5,14.4,-10.9,7.5],[13,12.1,-9.3,5.7],
     [30,16.6,-11,5.5],[43,23.5,-10.7,4.9],[53,31.4,-11.2,5.7],
     [59,34.6,-12.5,8.9],[67,31.2,-11.1,8.3],[80,29,-10.3,6.4],
     [94,25.9,-9.4,5.8],[103,23.9,-9.4,4.6],[116.5,21,-8.4,0.12]],
    [[-2.9053,14.8,-0.4,5.9],[7.5,15.1,-1.4,6.2],[13,12.3,-0.6,5.6],
     [30,16.2,0.2,5.7],[43,21.9,2.2,5.5],[53,28,5.4,5.2],
     [59.4,32.3,7.7,8.2],[67,29.5,7.5,7.7],[80,26.7,7,6.5],
     [94,23.4,6.6,5.6],[104.6,21.1,6.7,4.5],[119.60799,17.8,6.1,0.12]],
    [[-2.9053,11.4,12,6.9],[7.5,12.5,10.1,7.2],[13,10.8,8.8,5.3],
     [30,13.9,12.8,5.8],[43,17.8,17.1,5],[48.8,21.5,21.3,4.9],
     [55.7,26.2,27.39,7.7],[63,23.2,24.1,6.9],[76,21.1,22.2,5.7],
     [88,19.6,20.5,4.4],[95,16.1,18.7,4.3],[109.3,13.1,15.2,0.12]],
];
function finger(side,index) {
    const path = digits[index];
    const rows = [];
    function band(j,t,k,c) {
        const [z,x,y,r] = mix(path[j],path[j+1],t);
        rows.push([x,y,z,k*r,c,j+t]);
    }
    band(0,0,1,soot);
    band(0,0.92,1.03,shale);
    band(1,0,1.04,sage);
    band(1,0.29,1.01,stone);
    band(2,0,1,shale);
    band(2,0.47,0.96,soot);
    band(2,0.52,1.02,stone);
    band(3,0,1.13,stone);
    band(4,0,1,blue);
    band(5,0,1,stone);
    band(5,0.76,0.972,shale);
    band(6,0,1,gleam);
    band(6,0.23,0.99,sage);
    band(6,0.69,0.94,shale);
    for (let j = 7; j <= 9; j++) {
        band(j,0,1.02,stone);
        band(j,0.82,1,blue);
        band(j,0.90,0.95,soot);
        band(j,0.96,1,stone);
    }
    band(10,0.18,0.97,sage);
    band(10,0.65,1,stone);
    band(10,1,1,sky);
    const seed = side*1.3+index*2.65;
    return solid('Watchtower • Talon '+(side < 0 ? 'L' : 'R')+(index+1),14,rows,([x,y,z,r,c,t],a,i) => {
        const seam = 0.34*sin(3*a+seed+0.8*t)+0.74*cos(a+seed+0.96*t);
        const roll = a+0.14*sin(t*0.81+seed)+(i%2 ? -0.082 : 0.082);
        const edge = sin(i*2.8+index)*0.047+0.066*cos(3*a+t);
        const radius = r*(1+edge);
        const v = 0.97+0.25*sin(2.56*i+seed)+0.19*cos(a+t*3.7)+0.12*cos(6*a-t);
        const patina = mix([154,84,105],[105,161,122],0.5+0.5*sin(a*3.3+t+seed));
        const height = t === 0 || t === 11 ? z : z+seam*min(1.4,r*0.35);
        // A slight leftward lean at the broadest joints keeps the gate centred.
        const lean = 0.454*sin(PI*sat((z-28)/64));
        return [[side*x+radius*cos(roll)-lean,y+radius*sin(roll),height],light(mix(rgb(c),patina,0.24),v)];
    });
}
for (const side of [-1,1]) {
    for (let i = 0; i < digits.length; i++) tower.push(finger(side,i));
    for (const f of [-1,1]) {
        const path = [[15,-11,61,3.2,soot],[20,-14,64,3.9,blue],[22,-15,67,3.2,sage],
            [23.1,-15,72,2.4,blue],[22.9,-15,75,1.7,stone],[21,-14,80,0.12,sky]];
        tower.push(hook('Watchtower • Spur',path.map(([x,y,z,r,c]) =>
            [side*x,y*f,z+(f<0?-3:0),r,c]),[1,0,0]));
    }
}

// The pointed arch sits above the foot of the plinth. Warp the recessed
// violet diamonds around the same waist, leaving the back doorless.
const plinth = [
    [-2.85,16.3,14.2,-0.3,soot],[1,15.4,13.8,0,blue],[6,14,12.8,0.6,stone],
    [12,13.6,11.8,0.7,blue],[20,14,12.05,0.51,stone],[27,15,12.9,0.1,shale],
    [34,16.4,13.3,0.5,stone],[40,18.1,15.4,1.23,sage],[41,18,15.3,1.2,gleam],
    [42,16.8,14.3,1.2,shale],
];
tower.push(solid('Watchtower • Cupped foundation',24,plinth,([h,w,d,y,c],a,i) => {
    const lift = max(0,h-33)*0.63*abs(cos(a));
    const v = 0.91+0.19*cos(2.6*i)+0.08*sin(4*a+h);
    return [[w*cos(a),y+d*sin(a),h+lift],light(c,v)];
}));

function wall(f,x,z) {
    let i = 1;
    while (i+1 < plinth.length && plinth[i][0] < z) i++;
    const a = plinth[i-1], b = plinth[i];
    const [,w,d,y] = mix(a,b,sat((z-a[0])/(b[0]-a[0])));
    return y-f*d*sqrt(max(0,1-x*x/(w*w)));
}
const amulet = [[0.98,-0.7,ink],[1,0.12,shale],[0.85,0.64,stone],
    [0.73,0.52,0x505364],[0.67,0.19,ink],[0.56,0.28,0x292b43],[0.35,0.61,0x443f5b]];
function diamond(f,x,z,w,h,lean) {
    tower.push(solid('Watchtower • Vesper inlay',4,amulet,([r,d,c],a) => {
        const u = x+r*(f*w*cos(a)+lean*sin(a)), v = z+r*h*sin(a);
        return [[u,wall(f,u,v)-f*d,v],light(c,1+0.27*sin(a))];
    }));
}
for (const f of [-1,1]) {
    for (const side of [-1,1]) {
        diamond(f,6*side,4.7,2.15,7.4,0.68*side);
        diamond(f,6.45*side,24.7,3.72,9.05,2.24*side);
        diamond(f,2.97*side,31.3,2.28,7.45,1.24*side);
        diamond(f,7.49*side,37.7,2.22,3.7,0.55*side);
    }
    diamond(f,0,36.4,1.45,3.62,0);
    diamond(f,0,24.3,1.57,3.9,0);
}
diamond(-1,0,10.7,4.58,10.71,0);

// The crossed roots gripping the face of the tower form a loose web.
// Thicken them where they grow into the hand and dip behind the door.
for (const s of [-1,1]) {
    const roots = [
        [[-6,9,0.3],[-5.4,15,0.87],[-3,21,1.03],[2,28,0.93],[10,33,1.33],[19.3,39,1.74]],
        [[-11.8,19,1.5],[-9,23,1.03],[-5.7,29,0.96],[0,34,1.23],[8,36,1.07],[18.2,38,0.57]],
        [[4.9,14,0.62],[5.5,20,1.05],[4,26,0.76],[-2.6,32,1.18],[-6.2,35,0.95],[-11.3,40,0.62]],
        [[10.8,23,0.4],[9.2,28,0.69],[7.2,31,0.83],[6.5,35,1.05],[7.1,38,0.65],[10.5,42,0.27]],
    ];
    for (const [i,path] of roots.entries()) {
        const colors = [shale,sage,stone,gleam,stone,shale];
        const knots = path.map(([x,z,r],j) => {
            const u = x*s + 0.26*sin(j+i), h = z + 0.56*s*cos(j);
            const y = min(-11,wall(1,u,h)) - 0.83 - 0.68*sin(2.16*j+s+i);
            return [u,y,h,r,colors[j]];
        });
        tower.push(hook('Watchtower • Strangle root',knots,[0,-1,0],7,0.71,0.48));
    }
}

const arch = [[3.72,6],[4.12,12.18],[3.2,15.52],[1.53,18.87],[0,20.43],
    [-1.53,18.87],[-3.2,15.52],[-4.12,12.18],[-3.72,6]];
const jamb = [[0.94,-1.78,ink],[1.18,-0.49,shale],[1.19,0.05,stone],
    [1.11,0.23,gleam],[1.01,0.27,blue],[0.96,0.05,ink],[0.9,0.12,0x342f4a],[0.76,0.19,ink]];
const lintel = z => 13.39-0.073*(z-6);
tower.push(solid('Watchtower • Gothic door',arch.length,jamb,([r,d,c],a,i) => {
    const [x,h] = arch[i], z = 12.3+(h-12.3)*r;
    return [[r*x,-lintel(z)-d,z],light(c,1+0.12*sin(a))];
}));
for (const s of [-1,0,1]) {
    const rib = [[0.46,6.4,0.11,blue],[1.28,9.96,0.24,sage],[1.77,12.33,0.22,stone],
        [0.89,15.44,0.15,blue],[0.45,17.28,0.11,gleam]];
    tower.push(hook('Watchtower • Gate tracery',rib.map(([x,z,r,c]) =>
        [s*x,-lintel(z)-0.22,z,r,s ? c : 0x75a8a8]),[0,-1,0],6));
}

// The seed in the palm is bottom-heavy, with a pale, scaly brow. Its eyes
// wrap around the front and the back in the same asymmetric constellation.
const egg = [
    [34.9,6.8,7.2,ink],[37.4,13.4,10.3,0x22243b],[42,18.7,14.8,0x252f43],
    [46,22.5,17.9,0x354446],[49.7,23.9,19.3,0x546253],[53,23.36,19.35,0x5b7465],
    [57,22.1,19.1,0x6c897b],[61.1,20.7,18.35,0x849877],[65,18.66,16.91,0x879675],
    [69.2,15.97,14,0x91a99a],[72.6,12.68,11.94,0xa1b4a6],[76.8,7.4,7.15,0xb5cbc6],
    [78.54,3.5,3.25,sky],
];
tower.push(solid('Watchtower • The sleeper',30,egg,([z,w,d,c],a,i) => {
    const u = a+0.054*sin(z*0.71+i*0.4), rough = sin(3.71*i+z);
    const k = 1+0.025*rough+0.024*cos(5*u+0.42*z);
    const h = z+(z>77 ? 0 : 0.61*sin(i*3+z)+0.46*cos(3*a));
    return [[-0.44+w*cos(u)*k,-1.8+d*sin(u)*k,h],light(c,0.88+0.16*rough+0.121*cos(2.3*i-z))];
}));

// Stone lids, turquoise reflected light in the rims, then a glassy blue
// lens. Paint two unequal crescents into the surface to hold up in fog.
const lids = [
    [1.47,-0.55,0x182536],[1.49,-0.04,0x2e4448],[1.30,0.17,0x466468],[1.18,0.20,0x215375],
    [1.09,0.12,0x172747],[1.02,0.11,0x0e1b34],[0.98,0.19,0x103974],
    [0.90,0.34,0x1062a7],[0.76,0.49,0x0ba0d6],[0.6,0.58,0x0a81c2],
    [0.48,0.63,0x0b589f],[0.25,0.68,0x133273],
];
const eyes = [[-6.46,58.67,4.15,24],[5.32,61.83,2.33,16],[5.57,56.39,1.84,14],
    [-0.13,53.16,1.38,12],[0.94,62.96,0.91,10]];
function eye(f,x,z,r,n) {
    const rear = f < 0;
    if (rear) z -= 1.47;
    const face = (u,v) => {
        const t = (v-52)/27, w = 23.8-18*t*t-2*t;
        return 19.29*sqrt(max(0.22,1-t*t-((u+0.44)/w)**2*0.85));
    };
    const depth = (u,v) => -1.8-f*face(u,v);
    const outward = r < 1.6 ? 0.55 : 0.29;
    tower.push(luminous(solid('Watchtower • ' + (rear ? 'West' : 'East') + ' lens',rear ? max(7,n-3) : n,lids,([k,h,c],a,i) => {
        const b = a+0.05*sin(3*a+z), wobble = sin(5*i+z);
        const radius = r*k*(1+wobble*(k>1 ? 0.077 : 0.027));
        const u = x+f*radius*cos(b), v = z+0.94*radius*sin(b);
        const y = depth(u,v)-f*(h*r+(h<0 ? -0.57 : outward));
        let color = light(c,0.96+wobble*0.13-0.16*sin(a));
        if (k < 1) {
            const glow = max(0,cos(a-2.13))**4;
            const rim = max(0,cos(a+0.91))**8;
            color = mix(color,rgb(0x46edff),0.81*glow+0.34*rim);
            color = mix(color,rgb(0x8dffff),glow*sat(1-abs(k-0.63)*7.3));
        }
        return [[u,y,v],color];
    })));
    if (r > 1.5) {
        const shine = [[0.12,0.48,0x25b7ee],[0.17,0.68,0x65edff],[0.082,0.745,0xabfdff]];
        tower.push(luminous(solid('Watchtower • Catchlight',6,shine,([k,h,c],a) => {
            const u = x+f*r*(k*cos(a)-0.28), v = z+r*(k*sin(a)+0.39);
            return [[u,depth(u,v)-f*(h*r+outward),v],c];
        })));
    }
}
for (const f of [-1,1]) for (const spec of eyes) eye(f,...spec);

for (const s of [-1,1]) {
    const fang = [[10.1,-14,48.77,3.1,ink],[12.8,-17.3,49.61,3.7,0x304244],
        [13.8,-18.8,49.91,3.61,0x809078],[14.8,-20.3,50.1,2.81,0x39505d],
        [14.45,-23.6,49.6,2.22,0x527575],[13.01,-26.26,49.12,1.59,0x689392],
        [11.28,-27.93,48.94,0.91,0x8eb79f],[8.56,-28.23,49.5,0.12,sky]];
    tower.push(hook('Watchtower • Mandible',fang.map(([x,y,z,r,c]) => [s*x,y+0.44,z,r,c]),[0,0,1]));
}

// Rift River. The torn stalk, four quarters of the flared collar and
// two loose claws make up the nine pieces of the break animation.
const shards = Array.from({length:9},() => []);
const night = 0x0e1932, sea = 0x184256, moss = 0x308279, jade = 0x52a775;
const fern = 0x9bca6e, lemon = 0xdaed79, ash = 0x577e85, aqua = 0x5cb7ac;
const claws = [
    [0,[[0.14,1.43,5.29,0.37,moss],[0.17,1.51,5.94,0.28,jade],[0,1.94,6.71,0.21,sea],
        [-0.12,2.29,7.72,0.41,moss],[-0.19,2.49,8.52,0.59,ash],[-0.16,2.68,9.12,0.73,fern],
        [-0.24,2.33,9.81,0.46,moss],[-0.34,1.58,10.42,0.35,sea],
        [-0.37,0.91,10.73,0.33,0x16334a],[-0.47,0.52,10.69,0.21,night],
        [-0.52,0.25,10.26,0.11,night],[-0.6,0.02,9.65,0.026,0x061027]]],
    [1,[[1.7,0.29,5.92,0.37,moss],[1.68,0.28,6.36,0.27,jade],[1.98,0.24,7.06,0.35,ash],
        [2.26,0.14,7.47,0.49,jade],[2.52,0.1,7.91,0.61,fern],[2.48,0.05,8.34,0.51,moss],
        [2.43,-0.04,8.7,0.49,sea],[2.34,-0.24,9.07,0.39,0x143649],[2.08,-0.51,9.39,0.31,night],
        [1.78,-0.64,9.54,0.22,night],[1.45,-0.82,9.45,0.023,0x050f24]]],
    [4,[[-1.06,0,5.31,0.43,moss],[-1.36,-0.03,5.67,0.44,fern],[-1.63,-0.05,6.06,0.34,ash],
        [-1.97,-0.09,6.64,0.39,moss],[-2.41,-0.21,7.17,0.53,fern],
        [-2.34,-0.24,7.74,0.41,moss],[-2.25,-0.33,8.03,0.34,sea],
        [-2.09,-0.46,8.27,0.22,night],[-1.71,-0.58,8.66,0.024,0x070f21]]],
    [2,[[0.48,-1.07,5.09,0.31,sea],[0.62,-1.21,5.46,0.34,jade],
        [0.82,-1.32,6.15,0.2,aqua],[0.92,-1.49,7,0.02,fern]]],
    [3,[[-0.44,1.36,5.12,0.42,sea],[-0.57,1.44,5.52,0.27,jade],[-0.97,1.76,6.23,0.02,aqua]]],
];
for (const [i,knots] of claws) {
    const guide = i === 0 ? [1,0,0] : [0,-1,0];
    const tall = i === 0 || i === 1 || i === 4;
    shards[i].push(hook('Rift • Claw '+i,knots,guide,tall ? 12 : 8,0.89,tall ? 1 : 0));
}

// The hollow in the cut surface follows the pitch of the four lips.
const cup = [[4.09,0.84,sea],[4.36,1.18,moss],[4.92,1.8,sea],[5.09,2.01,fern],
    [5.18,2,lemon],[5.41,1.91,fern],[5.62,1.71,moss],[5.77,1.46,ash]];
for (const [i,angle] of [[8,0],[3,1],[4,2],[2,3]]) {
    shards[i].push(solid('Rift • Palm '+i,10,cup,([z,r,c],_,j) => {
        const theta = angle*PI/2;
        const t = (j-5)/4, a = theta+(j ? 0.78*t : 0);
        const ridge = j === 0 ? 0.05 : 1+0.037*sin(3*a)+0.058*cos(5*a+0.2);
        const radius = r*ridge;
        const flare = (z-4.09)*0.19;
        const lift = flare*(j ? 0.74*sin(3*a+0.9)+0.57*cos(a) : -0.58);
        const p = [radius*cos(a),0.15+0.87*radius*sin(a),z+lift];
        const wash = j ? 0.91+0.14*sin(11*a)+0.11*cos(a*6) : 0.57;
        return [p,light(c,wash)];
    }));
}

// Deep blue knots and raised green edges are part of the stalk itself.
// Tilt each break with a wave that both adjoining rings follow.
const stalk = [
    [7,[[-0.03,0.53,night],[0.33,0.94,sea],[0.96,1.43,sea],[1.18,1.52,0x235065],
        [1.54,1.48,0x24566b],[1.78,1.44,0x2c656d],[2.07,1.38,moss],[2.27,1.35,sea]]],
    [6,[[2.235,1.32,sea],[2.39,1.31,moss],[2.66,1.19,moss],[2.89,1.1,jade],
        [3.16,1.05,0x528864],[3.42,1.07,moss],[3.62,1.02,sea]]],
    [5,[[3.57,0.99,sea],[3.79,1.01,jade],[4.03,1.09,fern],[4.31,1.2,moss],
        [4.65,0.88,sea],[5.01,0.76,ash],[5.55,0.61,moss],[5.66,0.53,sea]]],
];
for (const [piece,rows] of stalk) {
    shards[piece].push(solid('Rift • Thornwood '+piece,30,rows,([z,r,c],a,i) => {
        const grain = 0.56*sin(7*a+1.5*z)+0.48*cos(5*a-z*0.9);
        const u = a+0.16*sin(a*3+z*1.25);
        const h = z+min(1,max(0,z))*0.139*sin(3*a+1.57*z);
        let radius = r*(1+0.105*grain), color = light(c,1+0.36*grain+0.15*sin(9*i+z));
        for (const [theta,height] of [[-2.03,1.84],[-0.98,2.92],[1.09,2.11],[2.61,2.81]]) {
            const v = (z-height)/0.85;
            const d = hypot(v,sin((u-theta-0.14*v)*0.5)*6.2);
            color = mix(color,rgb(fern),0.98*sat(1-abs(d-0.97)*3.1));
            color = mix(color,rgb(0x030520),sat(3.44-3.44*d));
            radius *= 1-0.31*sat(1.11-d)+0.072*sat(1-abs(d-0.84)*3);
        }
        return [[radius*cos(u),0.08+radius*sin(u),h],color];
    }));
}
const barbs = [[6,0.06,2.27,1.22],[6,-1.05,2.15,1.38],[6,2.93,2.64,1.09],
    [6,1.47,2.78,1.17],[6,-1.89,2.93,1.08],[5,-0.03,3.75,0.94],[5,2.66,3.69,0.98]];
for (const [i,a,z,r] of barbs) {
    const row = [[-0.15,-0.07,0.18,sea],[0.09,0,0.28,0x78844c],
        [0.19,0.07,0.26,lemon],[0.39,0.24,0.11,0xe9dc7c],[0.54,0.42,0.017,0xffed97]];
    shards[i].push(hook('Rift • Gilded thorn',row.map(([d,h,w,c]) =>
        [(r+d)*cos(a),0.08+(r+d)*sin(a),z+h,w,c]),[0,0,1],7));
}
const thorn = shards.flat();

// Put the extremities exactly on the local box without shifting the pivot.
// Apply the same scale to all the shards before exporting any one of them.
function fit(parts,lo,hi) {
    C.view_layer.update();
    const corners = parts.flatMap(part => Array.from(part.bound_box, p => Array.from(p)));
    const low = lo.map((_,i) => min(...corners.map(p => p[i])));
    const high = hi.map((_,i) => max(...corners.map(p => p[i])));
    const scale = lo.map((v,i) => (hi[i]-v)/(high[i]-low[i]));
    for (const part of parts) {
        part.scale = scale;
        part.location = lo.map((v,i) => v-low[i]*scale[i]);
    }
}
fit(tower,[-43.48190,-28.32270,-2.90530],[43.48150,34.98730,119.60799]);
fit(thorn,[-2.90125,-1.61638,-0.03285],[3.12141,3.50312,11.01882]);
const counts = {
    tower:publish('nightmare_tower',tower),
    thorn:publish('nightmare_thorn',thorn),
};
for (let i = 0; i < shards.length; i++) publish('nightmare_thorn_'+i,shards[i]);

// Leave the moving fragments grouped in the studio. Enlarge the smaller
// specimen only for this side-by-side view, after export.
function group(name,parts,x,y,z,scale) {
    const root = bpy.data.objects.new(name,null);
    C.scene.collection.objects.link(root);
    root.empty_display_size = 0.26;
    root.location = [x,y,z];
    root.scale = [scale,scale,scale];
    for (const ob of parts) ob.parent = root;
    return root;
}
group('Nightmare Tower',tower,-36,0,0,1);
const pieces = shards.map((parts,i) => group('Shard '+i,parts,0,0,0,1));
group('Rift River',pieces,58,-8,-2.65,9.45).rotation_euler = [0,0,-0.04];
const ground = [[-1000,-1000,-2.94],[1000,-1000,-2.94],[1000,1000,-2.94],[-1000,1000,-2.94]];
mesh('Studio floor',ground,[[0,1,2],[0,2,3]],ground.map(() => rgb(0x282a44)));
studio([0,0,58],220,[0.15,-1,0.19]);
C.scene.camera.data.clip_end = 6000;
C.scene.view_settings.exposure = -1.24;
for (const screen of bpy.data.screens) {
    for (const area of screen.areas) {
        if (area.type === 'VIEW_3D') area.spaces.active.shading.color_type = 'VERTEX';
    }
}
C.scene.cycles.device = 'CPU';
C.scene.render.threads_mode = 'FIXED';
C.scene.render.threads = 4;
await ba.session.save({path:params.out+'/tower.blend'});
const shot = await ba.render.frame({path:params.out+'/tower.png'});
return {file:shot.path,counts,validation:await ba.scene.validate({})};
