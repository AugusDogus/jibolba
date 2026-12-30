// Nocturnal ground cover, sculpted in centimetres. The luminous edges and
// spore tips are painted into the mesh so they survive the jump to gameplay.
import { start, mesh, publish, studio } from './studio.js';

const { PI, sin, cos, abs } = Math;
const turn = 2 * PI;
const up = [0, 0, 1];
const add = (a, b, s = 1) => a.map((v, i) => v + b[i] * s);
const mix = (a, b, t) => a.map((v, i) => v + (b[i] - v) * t);
const unit = a => a.map(v => v / Math.hypot(...a));
const cross = ([x,y,z], [a,b,c]) => [y*c-z*b, z*a-x*c, x*b-y*a];
const polar = (a, r, z, side = 0) => [r*cos(a)-side*sin(a), r*sin(a)+side*cos(a), z];
const ink = [16,18,63], blue = [35,72,168], jade = [18,160,165], mint = [66,248,208];
const indigo = [60,37,133], orchid = [169,83,226], lilac = [240,165,253], ice = [199,255,250];

function sculpture() {
    const positions = [], colors = [], faces = [];
    function dot(p, rgb) {
        positions.push(p.map(v => v * 0.01));
        colors.push(rgb);
        return positions.length - 1;
    }
    // A closed profile has a pole on either end, e.g. a bell or a stem.
    // An open one has a pointed root and tip, e.g. a folded petal.
    function sweep(first, rows, last, closed) {
        const count = rows[0].length;
        // Petal rows run from left to right. Face their lit surface up.
        if (!closed) rows = rows.map(row => row.slice().reverse());
        for (let i = 0; i < (closed ? count : count-1); i++) {
            const j = (i+1)%count;
            let prev = rows[0];
            faces.push([first,prev[j],prev[i]]);
            for (let k = 1; k < rows.length; k++) {
                const next = rows[k];
                faces.push([prev[i],prev[j],next[j]], [prev[i],next[j],next[i]]);
                prev = next;
            }
            faces.push([prev[i],prev[j],last]);
        }
    }
    function ring(n, sample) {
        return Array.from({length:n}, (_,i) => dot(...sample(turn*i/n, i)));
    }
    // Each stem section has a centre, radius and tint. Transport the side
    // along the bend to keep the facets in order, even around a tight coil.
    function stem(sections, sides, end, guide = [0,1,0]) {
        let axis;
        const rings = sections.map(([p,r,c], i) => {
            const back = sections[Math.max(0,i-1)][0], next = sections[Math.min(i+1,sections.length-1)][0];
            axis = unit(add(next,back,-1));
            const across = unit(cross(guide,axis));
            guide = cross(axis,across);
            return ring(sides, a => [add(add(p,across,r*cos(a)),guide,r*sin(a)), c.map(v => v*(0.91 + 0.09*cos(a)))]);
        });
        const [tip,r] = sections[sections.length-1];
        sweep(dot(sections[0][0],sections[0][2]),rings,dot(add(tip,axis,r*0.73),end),true);
    }
    function finish(name, budget) {
        if (faces.length > budget) throw new Error(name + ' exceeds its triangle budget');
        return mesh(name,positions,faces,colors);
    }
    return {dot, sweep, ring, stem, finish};
}

function rosette() {
    const {dot, sweep, ring, finish} = sculpture();
    // A pair of counter-rotating whorls. The tips turn back toward the centre.
    for (const outer of [true,false]) {
        const profile = outer ? [
            [15,0,2,5], [28,2,2.6,11], [42,4,3,15], [52,8,4,15], [58,12,7.4,10], [59,16,11.8,5]
        ] : [
            [11,0,4,4.5], [19,0,7,8.5], [29,-2,10,12], [37,-5,12.2,11.6], [41,-9,15.3,6.8]
        ];
        const fold = outer ? [-1,-0.79,-0.29,0,0.29,0.79,1] : [-1,-0.69,0,0.69,1];
        for (let i = 0; i < 8; i++) {
            const a = turn*i/8 + (outer ? -0.23 : 0.17);
            const length = 0.967 + 0.033*cos(i*PI);
            const point = (r,s,z) => {
                const [x,y] = polar(a,r*length,0,s);
                return [x,y*0.93,z*(0.98 + 0.04*sin(i*2.4))];
            };
            const tip = outer ? mint : lilac;
            const body = outer ? mix(blue,jade,0.30+0.26*cos(5*i)) : mix(indigo,orchid,0.39+0.28*sin(2*i));
            const rows = profile.map(([r,s,z,w],k) => fold.map(u => {
                const t = (k+1)/(profile.length+1), edge = abs(u);
                const lift = (edge === 1 ? 0.25 : u === 0 ? 0.08 : -0.03) + 0.085*u;
                const p = point(r - 0.34*w*edge, s+u*w, z + w*lift);
                let color = mix(mix(ink,body,Math.min(1,t*2)),tip,t*t*0.60);
                if (edge === 1) color = mix(color,tip,Math.min(1,1.28*t));
                if (u === 0) color = mix(color,outer ? ice : mint,0.85*t);
                return dot(p,color);
            }));
            const apex = outer ? point(56.5,21.5,14.8) : point(40,-14,18.1);
            sweep(dot(point(3,0,outer ? 1.7 : 3),ink),rows,dot(apex,mix(tip,ice,0.45)),false);
        }
    }
    // A dark scalloped cup and a crown of little lanterns.
    const cup = [[5,1,ink],[16,5,indigo],[15,9,blue]].map(([r,z,c]) =>
        ring(12,(a,i) => [polar(a,r,z + i%2),c]));
    sweep(dot([0,0,0],ink),cup,dot([0,0,12],jade),true);
    for (let i = 0; i < 8; i++) {
        const centre = i === 7, axis = centre ? [0,0,0] : polar(turn*i/7,9.7,0);
        const shape = centre ? [[4,10,jade],[5.8,14,mint],[4,18,ice]] :
            [[3.8,11.2,[216,83,139]],[3.4,15+sin(i*4),[255,207,93]]];
        const rings = shape.map(([r,z,c]) => ring(centre ? 8 : 6,a => [add(axis,polar(a,r,z)),c]));
        sweep(dot(add(axis,up,7.3),indigo),rings,dot(add(axis,up,centre ? 19.5 : 17.6+sin(i*4)),[255,255,212]),true);
    }
    return finish('Tidepool crown',1200);
}

function fern() {
    const {stem, dot, sweep, finish} = sculpture();
    // Each fiddlehead turns through a full loop, ending with a mint bead.
    const spine = [
        [0,-1.4,1.05,ink], [1,7.3,0.98,blue], [2,14,0.90,jade], [4,21,0.85,jade],
        [7,27,0.81,jade], [8,34,0.78,jade], [10.4,38.3,0.74,mint], [14.8,39,0.70,mint],
        [17.3,35.7,0.66,mint], [15.8,32.7,0.63,mint], [12.8,33,0.72,mint], [12.4,35.6,1.98,ice]
    ];
    for (const [a,scale,twist] of [[0.14,1,1],[2.96,0.87,-1],[4.88,0.69,1]]) {
        const sections = spine.map(([r,z,w,c]) => [polar(a,r*scale,z*scale,twist*2.5*sin(z/9)),w*scale,c]);
        stem(sections,3,ice,polar(a+PI/2,1,0));
        for (let i = 1; i <= 4; i++) {
            for (const sign of [-1,1]) {
                const p = sections[i][0], angle = a+sign*(0.92 + 0.23*sin(i));
                const q = (r,z,s = 0) => add(p,polar(angle,r*scale,z*scale,s*scale));
                const w = 2.43 - 0.19*i;
                const blade = [-1,0,1].map(u => dot(q(4,4-abs(u)*1.6,w*u),u ? jade : mint));
                sweep(dot(p,blue),[blade],dot(q(11.5-0.94*i,5.5+cos(i),sign*2),ice),false);
            }
        }
    }
    return finish('Glow fiddleheads',319);
}

function caps() {
    const {stem, dot, sweep, ring, finish} = sculpture();
    function bell(x,y,height,radius,n,lean) {
        const rise = height-radius*1.23;
        const at = (r,z,a) => add([x+lean*z,y,rise+z],polar(a,r,0));
        const stalk = t => [x*(0.52+t*0.48)+cos(PI*t/2)*radius*0.26,y*t,rise*t-1.7*(1-t)];
        stem([[stalk(0),radius*0.26,indigo],[stalk(0.43),radius*0.13,orchid],
            [stalk(0.84),radius*0.12,lilac],[stalk(1.21),radius*0.26,mint]],n === 12 ? 6 : 5,ice);
        // The lip rolls inwards to a striped underside. Alternate the heights
        // of the ribs so light catches the scallops from below as well.
        const shell = [
            [0.28,0.29,jade], [0.91,0.02,mint], [1,0.09,ice], [0.94,0.18,mint],
            [0.79,0.43,indigo], [0.65,0.85,orchid], [0.38,1.12,lilac]
        ];
        function surface(a,i,j) {
            const [r,z] = shell[j];
            return at(radius*r*(1-0.065*(i%2)),radius*(z + (i%2)*0.06 + 0.056*sin(3*a)),a);
        }
        const rings = shell.map(([r,z,c],j) => ring(n,(a,i) => [surface(a,i,j),i%2 ? mix(c,indigo,j < 3 ? 0.19 : 0.3) : c]));
        sweep(dot(at(0,radius*0.32,0),blue),rings,dot(at(0,radius*1.23,0),ice),true);
        for (let i = 0; i < n; i += 2) {
            const a = turn*i/n, size = radius*(i%4 ? 0.10 : 0.155);
            const base = surface(a,i,i%4 ? 4 : 5);
            const normal = unit(polar(a,1,0.34)), side = polar(a+PI/2,1,0), along = cross(normal,side);
            const disc = ring(6,t => [add(add(base,side,size*cos(t)),along,size*sin(t)),mint]);
            sweep(dot(add(base,normal,-size),blue),[disc],dot(add(base,normal,0.72*size),ice),true);
        }
    }
    bell(-1,4,35.6,12.2,12,-0.18);
    bell(11.4,-4.3,24.7,8.55,10,0.32);
    bell(-13.5,-5.5,18,6.9,8,-0.26);
    return finish('Lantern caps',749);
}

function coral() {
    const {stem, finish} = sculpture();
    const root = [0,0,-1.3], fork = [-2,1,12], left = [-11,2,22], right = [10,1,25];
    const crown = [1,0,33], back = [-2,9,26], front = [3,-9,20];
    const tips = [[255,146,160],[255,169,246],[166,215,255]];
    const midtones = [[232,65,139],[217,68,209],[151,112,253]];
    function branch(path, width, tone, sides = 4) {
        stem(path.map((p,i) => {
            const t = i/(path.length-1), z = p[2];
            const pigment = mix(ink,orchid,Math.min(1,Math.max(z/31,0)));
            const c = mix(pigment,midtones[tone],t);
            const r = i === path.length-1 ? width*0.61 : width*(1-0.66*t);
            return [p,r,mix(c,tips[tone],t*t*t)];
        }),sides,[255,234,253]);
    }
    branch([root,[1,0,5],fork,[-3,0,21],[0,-1,26],crown,[-1.6,0,37],[-2,1,42],[0.5,2,48]],4,1,6);
    branch([fork,[-7,1,15],left,[-10,3,32],[-13,3,39]],2.85,0,5);
    branch([[-3,0,21],[4,0,22],right,[13,2,31],[12.5,4,43]],2.8,2,5);
    branch([fork,[-4,6,17],back,[2,13,32]],2.48,1);
    branch([[0,0,7],[1,-4,13],front,[6,-12,25]],2.5,0);
    branch([left,[-18,0,24],[-21,-1,29],[-20,-1,34]],2.12,2);
    branch([right,[18,-2,26],[22,-4,33]],2.25,0);
    branch([crown,[6,-2,37],[7,-3,43]],2.22,0);
    branch([back,[-9,12,28],[-11,14,35]],2.16,2);
    branch([front,[-4,-12,23],[-6,-15,30]],2.04,1);
    branch([[13,2,31],[9,8,34],[8.5,10,40]],1.95,1);
    branch([[-10,3,32],[-7,-3,34],[-7,-5,39]],1.83,2);
    return finish('Orchid antlers',449);
}

start();
const counts = {};
function show(id, model, x, z) {
    counts[id] = publish(id,[model]);
    model.location = [x,0,z];
    return model;
}
show('dream_rosette',rosette(),0,0.19).rotation_euler = [0.22,0,0];
show('dream_fern',fern(),-0.51,-0.67).rotation_euler = [0,0,2.75];
show('dream_caps',caps(),0,-0.67);
show('dream_coral',coral(),0.53,-0.69).rotation_euler = [0,0,0.52];
studio([0,0,0],2.12,[0,-1,0.62]);
C.scene.cycles.device = 'CPU';
C.scene.world.use_nodes = true;
C.scene.world.node_tree.nodes.get('Background').inputs.get('Color').default_value = [0.009,0.019,0.055,1];
C.scene.view_settings.exposure = -1.25;
await ba.session.save({path: params.out + '/reverie.blend'});
const shot = await ba.render.frame({path: params.out + '/reverie.png'});
return { file: shot.path, counts, problems: await ba.scene.validate({}) };
