// Fan-shaped prayer plants and arched hibiscus. Run with Baku's studio.js.
import { start, mesh, publish, studio } from './studio.js';

const { sin, cos, PI, abs } = Math;
const up = [0, 0, 1];
const add = (p, v, scale = 1) => p.map((x, i) => x + scale * v[i]);
const mix = (a, b, t) => a.map((x, i) => x + (b[i] - x) * t);
const unit = v => v.map(x => x / Math.hypot(...v));
const cross = ([x,y,z], [a,b,c]) => [y*c-z*b, z*a-x*c, x*b-y*a];
const radial = (angle, x, y) => add(x.map(v => v*cos(angle)), y, sin(angle));
const flat = angle => [cos(angle), sin(angle), 0];
const tangent = (path, t) => unit(add(path(t + 0.001), path(t - 0.001), -1));

// Each blade is a two-sided sheet. Its first and last rows taper to one vertex.
function plant() {
    const positions = [], colors = [], faces = [];
    function vertex(point, rgb) {
        positions.push(point);
        colors.push(rgb);
        return positions.length - 1;
    }
    function strip(rows, columns, sample) {
        let last;
        for (let row = 0; row <= rows; row++) {
            const edge = row === 0 || row === rows;
            const next = (edge ? [0] : columns).map(u => vertex(...sample(row / rows, u, row)));
            if (last) {
                for (let j = 0; j < columns.length - 1; j++) {
                    if (next.length > 1) faces.push([last.length === 1 ? last[0] : last[j], next[j], next[j+1]]);
                    if (last.length > 1) faces.push([last[j], next.length === 1 ? next[0] : next[j+1], last[j+1]]);
                }
            }
            last = next;
        }
    }
    function stem(steps, sides, path, radius, paint, across = [1,0,0]) {
        const base = vertex(path(0), paint(0)), end = vertex(path(1), paint(1));
        let last;
        for (let i = 0; i <= steps; i++) {
            const t = i/steps, axis = tangent(path, t);
            const y = unit(cross(axis, across)), x = cross(y, axis);
            const loop = [];
            for (let j = 0; j < sides; j++) {
                const angle = 2*PI*j/sides;
                const rgb = paint(t).map(c => c*(0.89 + 0.11*cos(angle)));
                loop.push(vertex(add(path(t), radial(angle, x, y), radius(t)), rgb));
            }
            for (let j = 0; j < sides; j++) {
                const k = (j+1)%sides;
                if (last) faces.push([last[j],last[k],loop[k]], [last[j],loop[k],loop[j]]);
                else faces.push([base,loop[k],loop[j]]);
                if (i === steps) faces.push([end,loop[j],loop[k]]);
            }
            last = loop;
        }
    }
    function make(name) {
        if (faces.length > 2400) throw new Error(name + ' exceeds the plant triangle budget');
        return mesh(name, positions, faces, colors);
    }
    return {strip, stem, make};
}

const shade = [9,41,46], fern = [40,137,69], lime = [186,218,71];

// Sweep a leaf along a leaning, drooping spine. The rows bend toward the tip at
// either side of the midrib so the bands of paint follow the secondary veins.
function leaf(plant, base, angle, reach, rise, arch, width, twist, index, gold, small) {
    const forward = flat(angle), across = flat(angle + PI/2);
    const path = t => add(add(add(base, up, t*rise + 4*t*(1-t)*arch),
        forward, reach*t*(0.46 + 0.54*t)), across, width*sin(PI*t)*sin(3*index+1)*0.25);
    const green = mix([12,85,73], [83,143,37], gold);
    const tip = mix([54,156,86], lime, gold);
    const columns = small ? [-1,-0.12,0,0.12,1] : [-1,-0.53,-0.11,0,0.11,0.53,1];
    plant.strip(small ? 8 : 10, columns, (s, u, row) => {
        const side = abs(u);
        const nick = !small && side === 1 && row >= 3 && row <= 8 && (row + index + u)%4 === 0;
        const offset = nick ? u*0.63 : u, t = s + abs(offset)*0.088*sin(PI*s);
        const spine = tangent(path,t), normal = unit(cross(spine,across)), axis = cross(normal,spine);
        const roll = twist*(t-0.27);
        const wave = sin(PI*t);
        const span = width * Math.pow(wave, small ? 0.82 : 0.70) * (0.80+0.40*t);
        const lip = offset === 0 ? 0.066 : abs(offset)*(0.48 - 0.55*abs(offset)) + 0.083*offset*sin(7*t+index);
        const p = add(add(path(t), radial(roll,axis,normal), offset*span),
            radial(roll,normal,axis.map(x => -x)), span*lip);
        let rgb = mix(mix(shade,green,Math.min(1,2*t)), tip, t*t);
        if (side === 0.53) rgb = mix(rgb, row%2 ? shade : tip, wave*0.74);
        if (side === 1) rgb = mix(rgb, tip, (row%2 ? 0.29 : 0.65)*wave);
        if (u < 0) rgb = mix(rgb,shade,0.17*wave);
        if (!u) rgb = mix(rgb, [225,239,106], (small ? 0.52 : 0.73)*wave);
        return [p,rgb];
    });
}

// A tapered fiddlehead. Keep the ring axis perpendicular to the whole spiral.
function curl(plant, base, angle, length, radius, lean) {
    const out = flat(angle);
    const path = t => {
        const s = (t-0.30)/0.70, r = radius*(1-0.78*s);
        if (s < 0) return add(add(base,up,length*(t/0.30)), out, lean*t/0.30);
        return add(add(base, up, length+r*sin(2.35*PI*s)), out, lean+radius-r*cos(2.35*PI*s));
    };
    plant.stem(20, 6, path, t => radius*(0.28-0.18*t), t => mix(fern,[244,210,58], t), cross(out,up));
}

function bush(alt) {
    const b = plant();
    // The root sits toward the back of the original, asymmetric footprint.
    const root = t => {
        const bend = t*t*(3-2*t);
        const heel = Math.max(0,1-4*t*t)**2;
        return [-0.16*bend + (alt ? -0.01 : 0.04)*heel, -0.62*bend + (alt ? 0.04 : 0.135)*heel, 0.62*t];
    };
    b.stem(7,7,root,t => 0.111-0.049*t,t => mix([41,63,40],fern,t));
    let i = 0;
    for (const [count, level, reach, rise, arch, width] of [
        [7,0.53,1.16,-0.16,0.32,0.30], [6,0.75,0.99,0.17,0.39,0.29], [3,1,0.64,0.61,0.23,0.26]
    ]) {
        for (let j = 0; j < count; j++, i++) {
            const a = 2*PI*j/count + 2.5*level + (alt ? 1 : 0) + 0.10*sin(4*i);
            const size = reach*(0.805+0.195*cos(2*a)+0.06*sin(8*i));
            const bend = arch*(1+0.29*cos(i*2.7));
            leaf(b,root(level),a,size,rise+0.14*sin(2*i),bend,width*(alt ? 0.77 : 1),
                0.58*sin(4*i+1),i,0.03+0.46*level+0.26*sin(i*5.2)+(alt ? 0.24 : 0),false);
        }
    }
    const crown = root(1);
    curl(b,crown,alt ? 2.7 : 0.28,0.85,0.162,0.20);
    curl(b,crown,alt ? -0.22 : 3.3,0.79,0.108,0.46);
    return b.make(alt ? 'Sunlit prayer plant' : 'Rainforest prayer plant');
}

const coral = [[140,16,65],[239,45,66],[255,152,114]];
const ivory = [[194,58,32],[255,161,22],[255,249,198]];

// The calyx opens under the flower but hugs the sides of an unopened bud.
function calyx(p, base, axis, open) {
    const x = unit(cross(axis,[0,1,0])), y = cross(axis,x);
    for (let i = 0; i < 5; i++) {
        const out = radial(2*PI*i/5,x,y), side = cross(axis,out);
        p.strip(6,[-1,0,1],(s,u) => {
            const fold = sin(PI*s);
            const reach = open ? 0.197*s : 0.076*sin(2.35*s)+0.022*fold;
            const height = open ? -0.023*s-0.038*fold : 0.156*s;
            const point = add(add(add(base,out,reach-0.01*fold*abs(u)),side,u*0.051*fold),axis,height);
            return [point, mix(shade, u ? fern : lime, s)];
        });
    }
}

function flower(p, heart, axis, palette, alt) {
    const x = unit(cross(axis,[0,1,0])), y = cross(axis,x);
    const [shadow, petal, hem] = palette;
    calyx(p,heart,axis,true);
    for (const outer of [true,false]) {
        const count = alt ? 6 : 5;
        for (let i = 0; i < count; i++) {
            const angle = 2*PI*(i+(outer ? 0.5 : 0))/count;
            const out = radial(angle,x,y), side = cross(axis,out);
            const length = (outer ? 0.32 : 0.286)*(1 + 0.09*sin(i*3));
            const spread = (outer ? 0.135 : 0.152)*(alt ? 0.84 : 1);
            p.strip(outer ? 6 : 8,[-1,-0.49,0,0.49,1],(s,u) => {
                const t = s*(1+0.26*(1-s)), wave = sin(PI*t);
                const bulk = Math.pow(wave, outer ? 0.66 : 0.48);
                const z = (outer ? 0.077 : 0.137)*wave + (outer ? -0.04 : 0.04)*t
                    + (0.039*u*u - 0.018*u + 0.018*sin(4*i+t*5))*bulk;
                const point = add(add(add(heart,out,0.024+length*t),side,bulk*spread*u+0.06*t*t),axis,z);
                let rgb = mix(shadow,petal,Math.min(1,t*2.2));
                rgb = mix(rgb,hem,Math.min(1,t*t+abs(u)*0.42*wave));
                if (u === 0) rgb = mix(rgb,[255,213,42],0.99*(1-t));
                if (abs(u) === 0.49) rgb = mix(rgb,shadow,0.49*wave);
                if (outer) rgb = mix(rgb,shadow,0.28);
                return [point,rgb];
            });
        }
    }
    p.stem(6,10,t => add(heart,axis,0.18*t),t => 0.03+0.061*sin(PI*t),
        t => mix(shadow,[255,173,25],t));
    for (let i = 0; i < 5; i++) {
        const dir = radial(2*PI*i/5,x,y);
        const strand = t => add(add(heart,axis,0.114+t*(0.115+0.022*cos(4*i))),dir,0.035+0.038*t*t);
        p.stem(2,4,strand,() => 0.008,t => mix([238,104,21],[255,224,67],t));
        p.stem(4,5,t => add(strand(1),axis,0.05*(t-0.5)),t => 0.005+0.018*sin(PI*t),
            t => mix([254,155,19],[255,252,156],t));
    }
}

function bloom(alt) {
    const b = plant(), palette = alt ? ivory : coral, dir = alt ? -1 : 1;
    const stalk = t => [(0.095-0.046*dir)*t+dir*0.09*sin(2*PI*t),0.048*t,0.985*t-0.03];
    b.stem(10,7,stalk,t => 0.033-0.011*t,t => mix(shade,[141,172,42],t));
    for (let i = 0; i < 9; i++) {
        const angle = 2.4*i+0.32*dir, d = i/9;
        leaf(b,stalk(0.08+0.26*d),angle,(0.41-0.2*d)*(1-0.1*cos(2*angle)),0.14+0.21*d,
            0.16+0.05*cos(5*i),0.097+0.028*sin(2*i),0.95*cos(i),i,0.25+0.5*d,true);
    }
    const branch = t => add(stalk(0.36),[alt ? -0.19 : 0.29,0.29*t,0.225],t);
    const bud = unit([0.29*dir,0.28,1]);
    b.stem(5,5,branch,t => 0.021-0.011*t,t => mix(shade,fern,t));
    b.stem(6,8,t => add(branch(1),bud,t*0.245), t => 0.007+0.073*sin(PI*t),
        t => mix(palette[0],palette[2],t));
    calyx(b,branch(1),bud,false);
    flower(b,stalk(1),unit([dir*0.23,-0.75,0.8]),palette,alt);
    return b.make(alt ? 'Saffron hibiscus' : 'Coral hibiscus');
}

start();
const counts = {};
for (const alt of [false,true]) {
    const foliage = bush(alt), blossom = bloom(alt), suffix = alt ? '_alt' : '';
    counts['bush'+suffix] = publish('jungle_bush'+suffix,[foliage]);
    counts['bloom'+suffix] = publish('jungle_bloom'+suffix,[blossom]);
    const x = alt ? 1.18 : -1.18;
    foliage.location = [x+0.16,0.44,0.12];
    blossom.location = [x-0.13,0,-1.68];
    blossom.rotation_euler = [0,0,alt ? 0.18 : -0.18];
    blossom.scale = [1.18,1.18,1.18];
}
studio([0,0,0],5.5,[0,-1,0.43]);
C.scene.cycles.samples = 12;
C.scene.view_settings.exposure = -0.95;
await ba.session.save({path: params.out + '/canopy.blend'});
const shot = await ba.render.frame({path: params.out + '/canopy.png'});
return { file: shot.path, counts, problems: await ba.scene.validate({}) };
