// Woody door. All 22 projectiles come from this carving, in wooddoorAShape order.
// Draw in centimetres, facing +Z. Convert to the studio's axes after fitting.
import bpy from 'bpy';
import { start, mesh, publish, studio } from './studio.js';

start();
const { PI, sin, cos, abs, max, min } = Math;
const rgb = c => [c >> 16, (c >> 8) & 255, c & 255];
const mix = (p, q, t) => p.map((v, i) => v + (q[i]-v)*t);
const mean = row => row[0].map((_, i) => row.reduce((s, p) => s + p[i], 0)/row.length);
const pieces = Array.from({length: 26}, () => ({points: [], faces: [], paint: [], eyes: new Set()}));

// A row winds counterclockwise when seen from the last cap. The caps close
// every individual splinter, even the faces normally hidden inside a joint.
function carve(id, rows, base = mean(rows[0]), tip = mean(rows[rows.length-1])) {
    const {points, faces, paint} = pieces[id];
    function vertex([x, y, z, r, g, b]) {
        paint.push([r, g, b]);
        return points.push([x, y, z])-1;
    }
    let prior = null;
    const a = vertex(base), b = vertex(tip);
    for (const row of rows) {
        const rim = row.map(vertex);
        for (let i = 0; i < rim.length; ++i) {
            const j = (i+1) % rim.length;
            if (prior) faces.push([prior[i], prior[j], rim[j]], [prior[i], rim[j], rim[i]]);
            else faces.push([a, rim[j], rim[i]]);
            if (row === rows[rows.length-1]) faces.push([b, rim[i], rim[j]]);
        }
        prior = rim;
    }
}

// Raised designs follow the bow of the board below them. Each layer has
// its own width, depth and gradient from shadow to sun.
function relief(id, outline, layers, surface) {
    const origin = mean(outline);
    const [cx, cy] = origin;
    const ys = outline.map(p => p[1]);
    const low = min(...ys), height = max(...ys)-low;
    const area = outline.reduce((s, [x,y], i) => {
        const [u,v] = outline[(i+1)%outline.length];
        return s+x*v-y*u;
    }, 0);
    const loop = area < 0 ? outline.slice().reverse() : outline;
    const rows = layers.map(([r, z, shade, sun = shade]) => loop.map(p => {
        const [x,y] = mix(origin, p, r);
        return [x,y,surface(x,y)+z, ...mix(shade, sun, (y-low)/height)];
    }));
    const cap = row => [cx, cy, surface(cx,cy)+row[1], ...mix(row[2], row[3] || row[2], 0.5)];
    carve(id, rows, cap(layers[0]), cap(layers[layers.length-1]));
}

function oval(x, y, w, h, count) {
    return Array.from({length: count}, (_, i) => {
        const a = 2*PI*i/count;
        return [x+w*cos(a), y+h*sin(a)];
    });
}

const names = [
    '', 'Big buck tooth', 'Left cheek', 'Tall horn', 'Left brow', 'Chin', 'Beak',
    'Right cheek', 'Right brow', 'Right snaggletooth', 'Right peg', 'Left peg',
    'Left snaggletooth', 'Chipped incisor', 'Right spearhead', 'Right stock', 'Tall right post',
    'Tall left post', 'Short horn', 'Left spearhead', 'Left stock', 'Middle spearhead',
    'Middle stock', 'Left outrigger', 'Right outrigger', 'Centre backing',
];
const [coal, soot, bark, oak, bronze, ochre, straw, butter, ivory] =
    [0x200f20, 0x361b24, 0x603025, 0x874626, 0xb27236, 0xd59947, 0xe8b866, 0xffda85, 0xffefb5].map(rgb);
const [wine, rust, clay, flame] = [0x551728, 0x963224, 0xbc4923, 0xdd722b].map(rgb);
const [mire, pine, leaf, moss, fern, lime] =
    [0x171621, 0x2c2922, 0x404324, 0x63672a, 0x858b39, 0xaeaf50].map(rgb);

// A broad convex face with the centre pushed out into the light.
const bow = (x, y) => 60 - 0.16*abs(x) - 0.0009*x*x - 0.0004*y*y;

// Raised knife cuts. The cross section follows the turn of the stroke.
function cutRows(path, colors, surface) {
    const section = colors.length === 4
        ? [[-1,0], [0,-0.6], [1,0], [0,1]]
        : [[-1,0], [-0.7,-0.45], [0.75,-0.45], [1,0], [0.88,0.57], [0.4,1], [-0.61,0.84], [-0.94,0.48]];
    return path.map(([x,y,r,h,z = 0], i) => {
        const [x1,y1] = path[max(0,i-1)], [x2,y2] = path[min(path.length-1,i+1)];
        const dx = x2-x1, dy = y2-y1, k = r/Math.hypot(dx,dy);
        return section.map(([u,v], j) => {
            const a = x-u*dy*k, b = y+u*dx*k;
            return [a,b,surface(a,b)+z+v*h, ...colors[j]];
        });
    });
}
function stroke(id, path, colors, surface = bow) {
    carve(id, cutRows(path, colors, surface));
}

const cheek = [[0.94,-17,bark,oak], [0.998,-13,coal,bark], [0.998,-1.2,oak,clay],
               [0.98,0,rust,clay], [0.64,0.5,rust,flame]];
const A = [-97,7], D = [0,22], G = [94,0], K = [0,-93], M = [-61,-72];
const P = [-59,-6], Q = [-26,-23], V = [0,-14], T = [23,-25], W = [60,-6], U = [-37,-49];
relief(4, [A,[-77,42],[-50,31],D,V,Q,P], cheek, bow);
relief(8, [D,[47,16],[74,26],G,W,T,V], cheek, bow);
relief(2, [A,P,Q,U,M,[-80,-57],[-98,-22]], cheek, bow);
relief(7, [G,[90,-34],[76,-57],[49,-76],K,T,W], cheek, bow);
relief(5, [Q,V,T,K,[-24,-86],M,U], cheek, bow);

// Bend the gilded frame continuously, then part it at the five
// fractures. Leave a fine saw cut between the end-grain faces.
const edging = [bark,coal,soot,bark,oak,straw,bronze,bark];
const gilding = [oak,bark,oak,bronze,ochre,ivory,straw,bronze];
const rim = [[0,12,10,16],[17,16,9,15],[38,18,7.8,13],[59,18,8,11],[74,23,9,11],
             [85,15,9,10],[92,1,7.5,10],[93,-12,7,10],[87,-30,7,10],[73,-53,8,10],
             [49,-71,7,9],[25,-81,7,10],[0,-87,6,9],[-22,-82,7,9],[-40,-74,7,10],
             [-61,-66,7,9],[-76,-53,8,11],[-92,-25,7,10],[-96,0,8,9],[-89,21,9,10],
             [-75,36,10,10],[-58,29,9,11],[-41,21,8,14],[-17,18,9,15]];
const band = cutRows([rim[rim.length-1], ...rim, rim[0], rim[1]], edging, bow).slice(1,-1);
for (const [i,row] of band.entries()) {
    const [x, y] = rim[i%rim.length];
    const top = min(1,max(0,(y+5)/18))*min(1,(100-abs(x))/30);
    for (const [j,p] of row.entries()) {
        p.splice(3,3,...mix(edging[j],gilding[j],top));
    }
}
for (const [id,a,b] of [[8,0,6],[7,6,12],[5,12,15],[2,15,18],[4,18,24]]) {
    const section = band.slice(a,b+1);
    function joint(i,k) {
        const center = mean(section[i]);
        return section[i].map((p,j) => mix(mix(p,center,0.058),section[k][j],0.004));
    }
    const left = joint(0,1), right = joint(b-a,b-a-1);
    section[0] = section[0].map((p,j) => mix(p,section[1][j],0.075));
    section[b-a] = section[b-a].map((p,j) => mix(p,section[b-a-1][j],0.075));
    carve(id, [left,...section,right]);
}

// Eyes have no pupils. Recess the reds in a black wing and pull the
// brow low over the inner corner. Keep the two sides slightly uneven.
for (const sign of [-1,1]) {
    const left = sign < 0, id = left ? 4 : 8;
    const side = pts => pts.map(([x,y,...rest]) => [sign*x,y,...rest]);
    const startEye = pieces[id].points.length;
    const red = [0x2c0d1c, 0x780a20, 0xbf0c14, 0xf00d12, 0xff3921, 0xff6441, 0xff886b].map(rgb);
    const socket = side([[-1,4],[12,10],[39,12],[57,11],[50,-3],[36,-20],
                         [21,-26],[9,-25],[-1,-17]]);
    relief(id, socket, [[0.96,-3,wine], [1,1.2,red[2],oak], [0.91,4,red[1],coal],
                       [0.67,3.8,red[2],red[0]]], bow);
    const lid = side([[1,-7],[12,-1],[25,left ? 7 : 5],[37,8],[33,-8],
                      [24,-17],[15,-19],[7,-17],[2,-13]]);
    relief(id, lid, [[1,3,red[1]], [0.96,5.3,red[2],red[1]], [0.83,7,red[3],red[2]],
                     [0.6,8.5,red[4],red[3]], [0.39,9,red[5],red[4]], [0.21,9.4,red[6],red[5]]], bow);
    const tilt = left ? 1.5 : -1.5;
    stroke(id, side([[-0.3,-3,4,9,1],[18,6+tilt,4.8,9,1],[36,11,5,6,1],[58,11,3,5,1]]),
           [red[1],coal,coal,soot,bark,oak,coal,red[0]]);
    for (let i = startEye; i < pieces[id].points.length; ++i) pieces[id].eyes.add(i);
    const flank = left ? 2 : 7;
    // A dry ochre brushstroke curls back beneath each temple.
    stroke(flank, side([[32,-58,1,1],[44,-34,6.5,3],[58,-20,6,4],[65,-3,3,3],[62,10,1,2]]),
           [oak,bark,ochre,butter]);
    stroke(flank, side([[43,-47,1,1],[62,-31,3,2],[71,-12,1,2]]), [rust,wine,flame,ochre]);
    stroke(flank, side([[25,-42,0.8,1],[34,-31,2.1,3],[48,-20,1,2]]), [rust,wine,oak,bronze]);
}

// Long ridged beak. Its centre catches a sharp streak of warm daylight.
const beak = [[-0.96,0,bark],[-0.79,-0.63,bark],[0.79,-0.63,soot],[0.96,0,oak],
              [0.81,0.22,bronze],[0.52,0.51,straw],[0.36,0.67,bronze],[0.28,0.77,straw],[0.05,1,butter],[-0.11,0.99,ivory],
              [-0.31,0.78,butter],[-0.39,0.72,ochre],[-0.51,0.63,straw],[-0.87,0.18,ochre]].reverse();
carve(6, [[-82,2,2,0.25],[-74,6,8,0.48],[-44,24,18,0.84],[-30,34,20,1],
          [-23,33,18,1],[-20,30,11,0.75]].map(([y,r,h,t]) =>
    beak.map(([u,v,c]) => {
        const x = r*u, b = y + (y > -31 ? 6*abs(u)**4 : 0);
        return [x,b,bow(x,b)+h*v, ...mix(oak,c,t)];
    })));

// Two unequal hooked horns. The stock is bound in a dark olive cuff,
// swollen at the shoulder, then pared back sharply at the tips.
function horn(id, sign, bend) {
    const cuff = [
        [76,-39,11,8,-8,bark], [86,-21,18,11,-16,bronze],
        [94,-5,22,12,-21,moss], [96,0,23,12,-21,pine], [96,4,25,14,-21,moss],
        [97,8,25,14,-21,leaf], [98,10,23,12,-21,mire], [98,12,23,12,-21,pine],
        [99,16,25,14,-21,fern], [99,19,24,13,-21,leaf], [100,22,23,11,-21,pine],
    ];
    const rows = cuff.concat(bend).map(([x,y,r,d,tilt,color]) => {
        return Array.from({length: 14}, (_, i) => {
            const a = 2*PI*i/14;
            const u = cos(a), v = -sign*sin(a);
            const groove = i === 3 || i === 9 || i === 12;
            const tint = 0.11 + 0.14*cos(3*a) + 0.2*sin(5*a);
            const ink = mix(color, groove ? pine : lime, groove ? 0.57 : max(0,tint));
            const z = 31 - 0.32*(x-75) - 0.18*r*u;
            return [sign*(x+u*r),y+tilt*u,z+v*d*(groove ? 0.86 : 1), ...ink];
        });
    });
    carve(id, rows);
}
horn(3, -1, [[105,43,28,13,-17,fern],[107,60,27,14,-11,moss],[110,86,18,11,-5,leaf],
             [104,111,12,9,4,pine],[98,125,9,7,6,mire],[92,131,4,5,3,moss]]);
horn(18, 1, [[105,36,24,12,-19,fern],[108,47,18,11,-11,moss],[107,60,12,9,-2,leaf],
             [103,70,9,7,3,pine],[97,77,6,5,5,mire],[92,79,3,3,3,leaf]]);

// Uneven pegs flare out under the jaw. A chipped corner and the little
// fissure on the left incisor break up the bright line of the teeth.
function tooth(id, outline) {
    const low = min(...outline.map(p => p[1]));
    const root = max(...outline.map(p => p[1]));
    const face = (x,y) => bow(x,y)-7 + 13*(root-y)/(root-low);
    relief(id, outline, [[0.84,-11,bronze,soot], [1,-8,ochre,bark], [1,-1,straw,oak],
                         [0.92,1.5,ivory,bronze],[0.64,2.5,ivory,oak]], face);
    if (id === 1) stroke(id, [[20,-122,0.8,1,1.5],[24,-112,2.2,1,2.5],[22,-100,0.6,1,2]],
                         [straw,bronze,butter,ivory],face);
    if (id === 13) stroke(id,[[-33,-119,1,1,1],[-31,-113,1.5,1,2],[-27,-102,0.6,1,2.5]],
                          [oak,bronze,ochre,bark],face);
}
tooth(1, [[7,-80],[39,-79],[66,-111],[63,-116],[13,-134],[8,-132]]);
tooth(13,[[-39,-79],[-5,-82],[-6,-119],[-11,-123],[-46,-117],[-53,-111]]);
tooth(12,[[-71,-65],[-53,-73],[-64,-113],[-73,-114],[-91,-100],[-90,-93]]);
tooth(9, [[55,-69],[72,-57],[95,-77],[94,-85],[78,-99],[72,-99]]);
tooth(11,[[-92,-38],[-82,-52],[-101,-68],[-111,-58],[-113,-46]]);
tooth(10,[[85,-38],[109,-45],[107,-54],[98,-62],[80,-52]]);

// The mask is worn high and a little to the right of the gate's centre.
const ids = Array.from({length: 22}, (_, i) => i+1);
const mask = ids.filter(i => i <= 13 || i === 18);
for (const id of mask) {
    for (const p of pieces[id].points) {
        p[0] = 17 + 1.21*p[0];
        p[1] = 44 + 1.19*p[1];
    }
}

// Sharpened swampwood. The elliptical section flattens at the front
// and kinks along one of the dark grooves running down the bark.
const section = [[-1,0],[-0.91,0.69],[-0.57,0.96],[-0.32,0.88],[-0.12,1.02],
                 [0.48,0.95],[0.86,0.76],[1,0.18],[0.91,-0.57],[0.45,-0.97],
                 [-0.07,-1],[-0.72,-0.81]];
const [shadow, root, timber, heart, glint, cut] =
    [0x241e23,0x453023,0x625533,0x998043,0xbfa95f,0xe2d07e].map(rgb);

function stake(id, x, z, foot, tip, w, d, lean, spike, sharpen, low, high, split) {
    const shoulder = tip-sharpen;
    const bend = sin(id*1.46)*8;
    function centre(y) {
        const t = (y-foot)/(shoulder-foot);
        return [x+lean*t+bend*sin(t*PI), z+2.6*cos(id+3*t)];
    }
    const hue = 0.5 + 0.49*cos(id*2.7);
    const wood = mix(timber,leaf,hue*0.58);
    function row(y, radius, dark, light, shift = 0, notch = 0, band = false) {
        const [cx,cz] = centre(y);
        return section.map(([u,v], i) => {
            const groove = i === 3 || i === 9;
            const phase = 2.4*i+1.7*id;
            const r = radius*(1+0.046*sin(phase+0.022*y));
            const grain = groove ? 0.1 : 0.52+0.35*sin(phase)+0.13*cos(phase+0.035*y);
            const paint = mix(dark,light,band ? 0.47+0.26*sin(phase) : grain);
            return [cx+r*w*u+shift, y+notch*sin(phase), cz+r*d*v, ...paint];
        });
    }
    // Two raised coils and a dark slot between them. Tint the bark
    // below the turn so the binding still reads in flat light.
    function tie(y, r) {
        const loops = [[-13,0,shadow,wood],[-10,0.06,mire,root],[-6,0.13,wood,glint],
                       [0,0.015,mire,pine],[5,0.13,wood,glint],[10,0.06,pine,root],[13,0,root,wood]];
        return loops.map(([dy,dr,a,b]) => row(y+dy,r+dr,a,b,0,1.4,true));
    }
    const stock = [row(foot,0.62,shadow,timber,0,3), row(foot+2,0.92,pine,heart,0,4),
                   row(foot+7,1.04,root,glint,0,4), row((foot+low)/2,0.99,leaf,fern),
                   ...tie(low,0.91)];
    const crown = [row(shoulder-7,1,pine,heart,0,4),
                   row(shoulder,1.08,wood,glint,0,6),row(shoulder+4,1.04,timber,cut,0,6),
                   row(shoulder+0.5*sharpen,0.46,heart,cut,0.4*spike,3),
                   row(tip-7,0.16,glint,butter,0.92*spike,1),row(tip,0.045,cut,ivory,spike)];
    const body = [...stock,row((low+high)/2,1,root,glint),...tie(high,0.94),...crown];
    if (split) {
        // Complementary sawtooth edges become exposed as the halves fly.
        const [at,bottom] = split;
        const seam = y => row(y,0.97,wood,heart,0,5.4);
        const lower = body.filter(ring => mean(ring)[1] < at-10);
        const upper = body.filter(ring => mean(ring)[1] > at+10);
        lower.push(seam(at-0.16));
        upper.unshift(seam(at+0.16));
        const cap = ring => [...mean(ring).slice(0,3), ...cut];
        carve(bottom, lower, mean(lower[0]), cap(lower[lower.length-1]));
        carve(id, upper, cap(upper[0]));
    } else carve(id, body);

    const shaft = split ? split[1] : id;
    function curve(x,y) {
        const [cx,cz] = centre(y);
        return cz+d*(1-0.44*((x-cx)/w)**2);
    }
    function barkMark(path, colors) {
        stroke(shaft, path.map(([u,y,r,h,k]) => [centre(y)[0]+u*w,y,r,h,k]), colors, curve);
    }
    if (id !== 25) {
        // A loop crosses over itself and tucks under the dark slot.
        const bind = abs(x)>180 ? high : low;
        const u = 0.23*cos(id*0.7);
        for (const s of [-1,1]) {
            barkMark([[u-0.48*s,bind-11,2.7,3.2,-1],[u,bind,3.3,4,2+s],
                      [u+0.49*s,bind+11,2.8,3.2,-1]], [root,pine,heart,glint]);
        }
    }
    if (!split) {
        const y = (high+low)/2, h = (high-low)*0.32;
        const q = 0.24+0.18*cos(id*1.2);
        barkMark([[q-0.15,y-h,0.4,1,-1],[q+0.05,y-3,2.2,2,0],
                  [q+0.12,y+h,0.6,1,-1]], [timber,root,glint,root]);
    }
    if (abs(x)<180) {
        const y = (low+foot)/2, h = (low-foot)*(0.2+0.06*hue);
        const u = 0.23 + 0.38*sin(id*1.8);
        barkMark([[u-0.04,y-h,0.6,1,-0.8],[u-0.12,y+bend,2.5,1.8,-0.2],
                  [u+0.04,y+h,0.8,1,-1]], [leaf,timber,moss,fern]);
    }
    if (id === 16 || id === 17 || id === 21) {
        const y = id === 17 ? -60 : low - 37;
        const x = centre(y)[0] - 0.27*w;
        relief(shaft, oval(x,y,5.8,11+2*hue,7),
               [[1,-4,root], [1.08,0,heart,root], [0.81,1.5,glint,timber], [0.59,1,pine,root]], curve);
    }
}

// Three broken shafts and two tall flanks. The two little outriggers
// and the centre backing are present only on the intact door.
stake(14,  90, -3,-183,  98,36,18,-5,  7,40, -95, 18,[-9,15]);
stake(16, 150, -8,-198, 145,32,18, 8,  9,73,-106, 25);
stake(17,-145, -9,-198, 130,34,19,-8, 1,59,-109, 22);
stake(19, -82, -5,-183,  78,38,18,-9, -9,36, -93,  5,[-47,20]);
stake(21,  27, 19,-190, 166,40,16,-5, 15,55,-100, 17,[54,22]);
stake(23,-201, -8,-102,  65,26,16,-5,  9,28, -68,  8);
stake(24, 203,-11,-104,  79,26,15, 2,-10,28, -69, 13);
stake(25, -17,-14,-198, 142,46,19,-4, -5,52, -94, 26);

// Fit each assembly once. The smaller parts retain their original place in
// the door. The arena uses the same face by itself with a different pivot.
function fit(indices, lo, hi) {
    const points = indices.flatMap(i => pieces[i].points);
    const axis = lo.map((_, k) => points.map(p => p[k]));
    const base = axis.map(v => min(...v));
    const scale = axis.map((v, k) => (hi[k]-lo[k])/(max(...v)-base[k]));
    return ([x, y, z]) => [
        lo[0] + (x-base[0])*scale[0],
        -lo[2] - (z-base[2])*scale[2],
        lo[1] + (y-base[1])*scale[1],
    ];
}

const whole = ids.concat(23,24,25);
const place = fit(whole, [-2.33312, -1.99087, -0.40601], [2.30962, 1.99087, 0.80318]);
const arena = fit(mask, [-0.97599, 0.59327, -0.07248], [0.94475, 2.52219, 0.35571]);
// Map the whole carving before fitting it to either doorway. Across the
// stakes the grain bends around the bark. On the gilded face it runs down
// the mask. A splinter keeps the exact same coordinates after a break.
function grainMap(id, [x,y,z], index) {
    if (mask.includes(id)) {
        if (pieces[id].eyes.has(index)) return [0,0,0];
        const isTooth = id === 1 || (id >= 9 && id <= 13);
        const strength = isTooth ? 0.39 : id === 6 ? 0.76 : 0.59;
        return [0.5 + (y + 0.52*z)/450, 0.5 + (x + 0.23*z)/365, strength];
    }
    // Each spearhead and its stock share a bend and a cut through the grain.
    const post = [15,20,22].includes(id) ? id-1 : id;
    const tilt = 0.115*sin(1.71*post);
    return [0.5 + (x + 0.6*z)/530, 0.5 + (y + 0.35*z + tilt*x + 18*cos(post))/526, 1];
}
function build(i, transform, label) {
    const {points, faces, paint} = pieces[i];
    const object = mesh(label + ' ' + i + ' • ' + names[i], points.map(transform), faces, paint);
    const grain = object.data.attributes.new('Grain', 'FLOAT_VECTOR', 'POINT');
    const values = new Float32Array(points.flatMap((p,j) => grainMap(i,p,j)));
    grain.data.foreach_set('vector',values);
    return object;
}
const gate = whole.map(i => build(i, place, 'Door'));
const face = mask.map(i => build(i, arena, 'Arena'));
const doorStats = publish('woody_door', gate);
for (let i = 0; i < ids.length; ++i) publish('woody_door_' + ids[i], [gate[i]]);
const maskStats = publish('woody_mask', face);

// Approximate the game's bark brush in the editable studio with Blender's
// wave texture. It follows the exported directions and leaves the eyes clear.
function previewWood(parts) {
    const wood = parts[0].active_material.copy();
    wood.name = 'Painted wood';
    const {nodes, links} = wood.node_tree;
    const shader = nodes.get('Principled BSDF');
    const paint = Array.from(nodes).find(node => node.bl_idname === 'ShaderNodeVertexColor');
    paint.location = [-620, 170];
    const map = nodes.new('ShaderNodeAttribute');
    map.attribute_name = 'Grain';
    map.location = [-1290, 20];
    const split = nodes.new('ShaderNodeSeparateXYZ');
    split.location = [-1020, 230];
    links.new(map.outputs.get('Vector'), split.inputs.get('Vector'));
    const wave = nodes.new('ShaderNodeTexWave');
    wave.location = [-1020, 0];
    wave.bands_direction = 'Y';
    wave.inputs.get('Scale').default_value = 16.1;
    wave.inputs.get('Distortion').default_value = 10.3;
    wave.inputs.get('Detail Scale').default_value = 1.5;
    links.new(map.outputs.get('Vector'), wave.inputs.get('Vector'));
    const ink = nodes.new('ShaderNodeMath');
    ink.location = [-620, -100];
    ink.operation = 'MULTIPLY_ADD';
    ink.inputs[1].default_value = 0.52;
    ink.inputs[2].default_value = 0.48;
    links.new(wave.outputs.get('Fac'), ink.inputs[0]);
    const wash = nodes.new('ShaderNodeMixRGB');
    wash.location = [-350, 120];
    wash.blend_type = 'MULTIPLY';
    links.new(split.outputs.get('Z'), wash.inputs[0]);
    links.new(paint.outputs.get('Color'), wash.inputs[1]);
    links.new(ink.outputs[0], wash.inputs[2]);
    links.new(wash.outputs[0], shader.inputs.get('Base Color'));
    for (const part of parts) part.active_material = wood;
}
previewWood(gate.concat(face));

// Independent groups in the editable studio view.
function arrange(name, parts, position, yaw, tilt = 0) {
    const root = bpy.data.objects.new(name, null);
    C.scene.collection.objects.link(root);
    root.empty_display_size = 0.15;
    root.location = position;
    root.rotation_euler = [0, tilt, yaw];
    for (const part of parts) part.parent = root;
}
arrange('Woody door', gate, [-0.97, 0, 1.991], -0.06);
arrange('Arena mask', face, [2.86, -0.76, -0.600], 0.55, -0.225);
const ground = [[-45,-45,0], [45,-45,0], [45,45,0], [-45,45,0]];
mesh('Studio floor', ground, [[0,1,2], [0,2,3]], ground.map(() => rgb(0x322c41)));
studio([0.09, -0.2, 1.94], 7.55, [0.10, -1, 0.19]);
C.scene.view_settings.exposure = -1.06;
for (const screen of bpy.data.screens) {
    for (const area of screen.areas) {
        if (area.type === 'VIEW_3D') area.spaces.active.shading.color_type = 'VERTEX';
    }
}
C.scene.cycles.device = 'CPU';
C.scene.render.threads_mode = 'FIXED';
C.scene.render.threads = 4;
await ba.session.save({path: params.out + '/doors.blend'});
const shot = await ba.render.frame({path: params.out + '/doors.png'});
return {file: shot.path, doorStats, maskStats, validation: await ba.scene.validate({})};
