// The windward lookout. Work in deck-local XY, with the same height as the landing surface.
import { start, mesh, publish, studio } from './studio.js';

const { sin, cos, sqrt, PI } = Math;
const turn = 2*PI, deck = 5.03;
const ink = 0x171a39, dusk = 0x30203c, bark = 0x592937, warm = 0x9b4e2c;
const copper = 0xc46a2d, honey = 0xe7953a, gold = 0xffc357, butter = 0xffdf89;
const bone = 0xffebbb, ivory = 0xfffcdf, teal = 0x1b6069, turquoise = 0x48cabc;
const points = [], paint = [], faces = [];
const rgb = c => [c >> 16, c >> 8 & 255, c & 255];
function tint(c, factor) {
    return rgb(c).map(x => Math.min(255, x * factor));
}
function point(x,y,z,c) {
    points.push([x-0.11,y-0.18,z]);
    paint.push(typeof c === 'number' ? rgb(c) : c);
    return points.length-1;
}
function radial(a,r,t,z,c) {
    return point(r*cos(a)-t*sin(a),r*sin(a)+t*cos(a),z,c);
}
function quad(a,b,c,d) { faces.push([a,b,c],[a,c,d]); }
function join(low, high) {
    for (let i = 0; i < low.length; i++) {
        const j = (i+1)%low.length;
        if (typeof high === 'number') faces.push([low[i],low[j],high]);
        else quad(low[i],low[j],high[j],high[i]);
    }
}

// The board faces are planar. Paint follows the grain around the eyes of the wood.
// Split the top normals from the bright bevels so the playing surface reads as flat.
function plank(index, y0, y1, knot, value) {
    const radius = 1.785, edge = index === 0 || index === 8;
    const ring = index === 1 || index === 4 || index === 6;
    const width = 0.052 + 0.011*sin(index);
    const middle = ring ? [knot-width*0.55,knot,knot+width*0.55] : [knot];
    const columns = edge ? [0,0.11,0.37,0.72,0.96,1] :
        [0,0.065,knot-0.22,knot-0.11,knot-width,...middle,knot+width,knot+0.11,knot+0.21,0.94,1];
    const rows = edge ? [0,0.18,0.33,0.72,0.9,1] : [0,0.12,0.26,0.42,0.49,0.56,0.68,0.89,1];
    const flat = edge ? [copper,honey,butter,honey,copper,gold] :
        [0xbf6732,0xfba644,0xdc7f2d,0xffc65d,0xefac52,0xd87b35,0xffbc54,0xf5ae48,gold];
    const eye = [copper,0xed8b2c,butter,0x662421,0xffcf76,0x58202d,0xffd362,0xf59936,gold];
    const extent = y => sqrt(radius*radius-y*y);
    const outline = [];
    let previous;
    for (const x of columns) {
        const dx = Math.abs(x-knot);
        const curl = edge ? 0 : Math.max(0,1-dx/0.13);
        const wave = 0.055*sin(x*10+index*7)+0.027*sin(22*x+index);
        const grain = rows.map((base,j) => {
            const t = base + 4*base*(1-base)*wave + (j === 3 ? -0.108 : j === 5 ? 0.084 : 0)*curl;
            const y = y0+(y1-y0)*t;
            const shade = (0.76+0.26*sin(PI*x))*value*(1+0.065*cos(23*x+j+index));
            const close = ring && dx<width*1.1;
            const endGrain = close && dx>width*0.8;
            const center = tint(endGrain ? (j === 4 ? bark : flat[j]) : eye[j],shade);
            const knotShade = close ? 0.92 : curl*(index === 5 || index === 2 ? 0.25 : 1);
            const c = tint(flat[j],shade).map((v,i) => v*(1-knotShade)+center[i]*knotShade);
            const u = (2*x-1)*extent(y);
            if (x === 0 || x === 1) {
                const end = base === 0 ? -1 : base === 1 ? 1 : 0;
                if (x === 0) outline.unshift([u,y,end]);
                else outline.push([u,y,end]);
            }
            return point(u,y,deck,c);
        });
        if (previous) {
            for (let i = 1; i < grain.length; i++) {
                // Run the diagonals along the outline of the knot.
                if (ring && i === (x < knot ? 4 : 5)) quad(previous[i],previous[i-1],grain[i-1],grain[i]);
                else quad(previous[i-1],grain[i-1],grain[i],previous[i]);
            }
        }
        previous = grain;
    }
    let low;
    for (const [z,offset,c] of [[4.80,0.014,dusk],[4.965,0.022,bark],[deck,0,gold]]) {
        const ring = outline.map(([x,y,end]) => {
            return point(x+Math.sign(x)*offset,y+end*offset,z,tint(c,value));
        });
        if (low) join(low,ring);
        low = ring;
    }
}

// Turn the thick rim, the stave skirt and the main trunk. Narrow flutes and facets
// of the bark pick up different colors at every level of the carved silhouette.
function timber(n, profile, phase, fluted = false) {
    let last;
    for (const [z,r,c] of profile) {
        const ring = [];
        for (let i = 0; i < n; i++) {
            const a = phase + turn*i/n;
            const shade = 0.95 + 0.14*sin(i*23) + 0.06*cos(i*5);
            if (fluted) {
                ring.push(radial(a,r*0.946,0,z,tint(c,0.52)));
                ring.push(radial(a+turn*0.085/n,r,0,z,tint(c,1.25*shade)));
                ring.push(radial(a+turn*0.90/n,r,0,z,tint(c,0.86*shade)));
            } else ring.push(radial(a,r,0,z,tint(c,shade)));
        }
        if (last) join(last,ring);
        else join(ring.slice().reverse(),point(0,0,z,ink));
        last = ring;
    }
    join(last,point(0,0,profile[profile.length-1][0],dusk));
}

// Twisted grass bindings sit proud of the wood. A slight diagonal and rolled edges
// distinguish each wrap even when looking across the top of the deck.
function wrap(z,r,w,phase,n) {
    let last;
    for (const [h,dr,c] of [[-1,-0.04,bark],[-0.38,0.02,copper],[0.54,0.028,gold],[1,-0.035,warm]]) {
        const ring = [];
        for (let i = 0; i < n; i++) {
            const a = turn*i/n + phase + h*0.035;
            const wave = 0.024*sin(a*2+phase)+0.009*cos(a*5);
            ring.push(radial(a,r+dr,0,z+w*h+wave,tint(c,1+0.11*sin(i*11))));
        }
        if (last) join(last,ring);
        last = ring;
    }
}

function support(a) {
    let last;
    for (const [h,r,w,c] of [[2.185,0.355,0.116,dusk],[2.81,0.78,0.19,warm],
            [3.4,1.21,0.175,bark],[3.87,1.28,0.145,ink]]) {
        const ring = [];
        for (const [x,y,v] of [[-1,-0.6,0.46],[-0.6,-1,0.87],[0.7,-1,1],[1,-0.7,1.5],
                [1,0.65,1.23],[0.7,1,0.89],[-0.67,1,0.71],[-1,0.54,0.43]]) {
            ring.push(radial(a,r+1.5*w*x,w*y,h,tint(c,v)));
        }
        if (last) join(last,ring);
        last = ring;
    }
}

// The double lash under the rim zigzags across the staves. Its ridged cross
// section catches light along the twisted edge of each slanting cord.
function lacing() {
    let last;
    for (let i = 0; i <= 64; i++) {
        const a = 0.042 + turn*i/64;
        const v = 1-Math.abs(i%4-2)*0.5;
        const z = 3.91+v*0.585;
        const r = 1.607+0.147*v+0.024*sin(PI*v);
        const line = [
            radial(a,r-0.015,0,z-0.055,bark),
            radial(a,r+0.036,0,z,copper),
            radial(a,r-0.01,0,z+0.047,butter),
        ];
        if (last) {
            quad(last[0],line[0],line[1],last[1]);
            quad(last[1],line[1],line[2],last[2]);
        }
        last = line;
    }
}

// Outer tangencies of the four cardinal tusks pin the horizontal bounds. The
// windward point and the buried foot likewise anchor the vertical fit.
function tusk(degrees, height, outer, width, tipRadius, lean) {
    const a = degrees*PI/180, rise = height-deck;
    const bow = outer-0.77*width-tipRadius;
    const rows = [
        [4.30,0.44,1.52,ink],[4.45,0.83,1.672,bark],
        [4.54,1.04,outer-0.037,copper],[4.62,0.96,outer-0.055,teal],
        [4.72,1,outer-0.035,turquoise],[4.77,1.06,outer-0.016,dusk],
        [4.86,1.05,outer-0.007,gold],[4.92,0.92,outer-0.059,0x884c36],
        [deck+0.04*rise,0.90,outer-0.085,0xb6784e],
        [deck+0.25*rise,0.77,outer,0xf3b86f],
        [deck+0.385*rise,0.717,outer-0.018,0xfde0a1],
        [deck+0.53*rise,0.61,outer-0.092,bone],
        [deck+0.77*rise,0.39,tipRadius+0.55*bow+0.39*width,0xfff1bf],
        [deck+0.91*rise,0.16,tipRadius+0.24*bow+0.16*width,ivory],
    ];
    let last;
    for (const [z,size,edge,c] of rows) {
        const t = Math.max(0,(z-deck)/rise);
        const section = [];
        const w = width*size;
        for (let i = 0; i < 9; i++) {
            const angle = turn*i/9, ridge = i === 4 || i === 8 ? 0.82 : 1;
            const shade = (0.968+0.16*cos(angle+2.1)+0.07*cos(3*angle))*ridge;
            const lift = 0.045*size*sin(angle+3*a+z*1.1);
            section.push(radial(a,edge-w+w*cos(angle),lean*t*t+1.06*w*sin(angle),z+lift,tint(c,shade)));
        }
        if (last) join(last,section);
        else join(section.slice().reverse(),radial(a,edge-w,0,z,dusk));
        last = section;
    }
    join(last,radial(a,tipRadius,lean,height,ivory));
}

start();
timber(10,[[-0.12,0.85,dusk],[0.19,0.78,bark],[0.94,0.63,warm],[1.74,0.566,bark],
    [2.26,0.555,dusk],[3.12,0.75,warm],[3.69,1.16,ink]],0.13,true);
for (let i = 0; i < 6; i++) support(0.22+turn*i/6);
for (let i = 0; i < 3; i++) wrap(1.88+i*0.145,0.589,0.081,0.23*i,12);
timber(16,[[3.47,1.25,ink],[3.62,1.475,dusk],[3.89,1.594,warm],
    [4.23,1.695,copper],[4.49,1.733,bark],[4.8,1.734,ink]],0.042,true);
wrap(3.68,1.534,0.09,0.2,24);
wrap(3.835,1.592,0.09,0.31,24);
lacing();
timber(24,[[4.476,1.702,ink],[4.58,1.779,warm],[4.714,1.786,0x843c25],
    [4.775,1.80,copper],[4.89,1.768,dusk]],0.043);

const knots = [0.44,0.38,0.565,0.31,0.665,0.48,0.351,0.60,0.37];
const hues = [0.81,0.98,0.88,1.01,0.92,1.04,0.89,1,0.86];
for (let i=0; i<9; i++) plank(i,-1.755+0.3975*i,-1.425+0.3975*i,knots[i],hues[i]);

tusk(-90,7.045,2.239,0.438,1.41,-0.35);
tusk(-41,6.25,2.11,0.339,1.54,0.095);
tusk(0,5.89,2.004,0.295,1.558,-0.135);
tusk(46,6.39,2.063,0.344,1.49,0.163);
tusk(90,6.013,1.998,0.305,1.499,-0.097);
tusk(139,6.24,2.069,0.335,1.52,0.12);
tusk(180,6.54,2.052,0.352,1.474,-0.173);

const tower = mesh('Windward lookout',points,faces,paint);
publish('lookout',[tower]);
studio([-0.11,-0.18,3.565],12.33,[-0.55,1,0.45]);
C.scene.world.use_nodes = true;
C.scene.world.node_tree.nodes.get('Background').inputs.get('Color').default_value = [0.026,0.044,0.090,1];
C.scene.view_settings.exposure = -1.41;
C.scene.cycles.device = 'CPU';
await ba.session.save({path:params.out+'/lookout.blend'});
const shot = await ba.render.frame({path:params.out+'/lookout.png'});
return {file:shot.path,triangles:faces.length,problems:await ba.scene.validate({})};
