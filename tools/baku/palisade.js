// Crooked split stakes, lashed with jungle fibre. Work in game axes (Y up).
import bpy from 'bpy';
import { start, mesh, publish, studio } from './studio.js';

start();
const { sin, cos, PI, min, max } = Math;
const ring = (n, f) => Array.from({length: n}, (_, i) => f(2*PI*i/n, i));
const rgb = c => [c >> 16, c >> 8 & 255, c & 255];
const mix = (a, b, t) => a.map((v, i) => v+(b[i]-v)*t);
const add = (a, b, t = 1) => a.map((v, i) => v+b[i]*t);
function unit(a) {
    const length = Math.hypot(...a);
    return a.map(v => v/length);
}
const cross = ([x,y,z], [a,b,c]) => [y*c-z*b, z*a-x*c, x*b-y*a];
const clamp = v => max(0, min(1, v));

function carving(name) {
    const points = [], faces = [], colors = [];
    function point(p, color) {
        colors.push(color);
        return points.push(p.slice())-1;
    }
    function join(a, b) {
        for (let i = 0; i < a.length; ++i) {
            const j = (i+1)%a.length;
            if (typeof b === 'number') faces.push([a[i], a[j], b]);
            else faces.push([a[i], a[j], b[j]], [a[i], b[j], b[i]]);
        }
    }
    return {name, points, faces, colors, point, join};
}

const counts = {};
function assemble(id, groups, lo, hi) {
    const parts = Object.values(groups).flat();
    const points = parts.flatMap(p => p.points);
    for (let i = 0; i < 3; ++i) {
        const values = points.map(p => p[i]);
        const a = min(...values), scale = (hi[i]-lo[i])/(max(...values)-a);
        for (const p of points) p[i] = lo[i]+(p[i]-a)*scale;
    }
    const root = bpy.data.objects.new(id, null);
    C.scene.collection.objects.link(root);
    root.empty_display_size = 0.3;
    const all = [];
    for (const [number, group] of Object.entries(groups)) {
        const objects = group.map(({name, points, faces, colors}) =>
            mesh(name, points.map(([x,y,z]) => [x,-z,y]), faces, colors));
        if (number !== 'fixed') counts[id+'_'+number] = publish(id+'_'+number, objects);
        all.push(...objects);
        for (const ob of objects) ob.parent = number === 'fixed' || ob === objects[0] ? root : objects[0];
    }
    counts[id] = publish(id, all);
    return root;
}

// Rotate a band of pale fibres along the rope. Keep the darker twist visible
// between turns even in the game's unshadowed lighting.
const hemp = [0x301627, 0x663323, 0xab592a, 0xdb9a52, 0xffcf89].map(rgb);
function cord(part, path, radius, axis, loop = true) {
    const n = path.length;
    const sections = path.map((p,i) => {
        const a = path[i ? i-1 : loop ? n-1 : 0];
        const b = path[i+1 < n ? i+1 : loop ? 0 : n-1];
        const tangent = unit(add(b,a,-1));
        const u = unit(cross(axis, tangent)), v = cross(tangent, u);
        return ring(4, (angle, j) => {
            const normal = add(u.map(x => x*cos(angle)), v, sin(angle));
            const tone = (j+i)%4;
            const paint = mix(hemp[[1,3,2,4][tone]], hemp[0], clamp(0.2-0.38*normal[1]-0.17*normal[2]));
            return part.point(add(p, normal, radius*(tone ? 1 : 0.91)), paint);
        });
    });
    for (let i = 1; i < n; ++i) part.join(sections[i-1], sections[i]);
    if (loop) part.join(sections[n-1], sections[0]);
    else {
        part.join(sections[0].slice().reverse(), part.point(path[0], hemp[1]));
        part.join(sections[n-1], part.point(path[n-1], hemp[4]));
    }
}

const [ink, dark, bark, amber, cut, glint] =
    [0x1b1527, 0x302231, 0x68503d, 0xba965e, 0xf5c76c, 0xffedb7].map(rgb);

// An old branch scar. The bark curls up round the little dark heart.
function eye(part, at, h, azimuth, scale) {
    let last;
    for (const [depth, size, color] of [[0.72,1,dark], [1.08,0.88,ink], [1.16,0.61,amber], [1.19,0.32,cut]]) {
        const band = ring(7, a => {
            const y = size*scale*(sin(a)+0.1*sin(2*a));
            const t = azimuth + size*(0.41*cos(a)+0.12*sin(a));
            return part.point(at(h+y,t,depth), mix(color,bark,0.28-0.26*sin(a)));
        });
        if (last) part.join(last, band);
        else part.join(band.slice().reverse(), part.point(at(h,azimuth,0.59), ink));
        last = band;
    }
    part.join(last, part.point(at(h+0.11*scale,azimuth,1.15), ink));
}

// Cut the shoulder into staggered facets. A light sliver around its edge
// separates the long flutes of dark bark from the freshly shaved point.
function timber(part, at, phase, foot, top, spike, id) {
    const {point, join} = part;
    const shoulder = top-spike;
    let last;
    function row(h, radius, paint, shape = () => 0) {
        const band = ring(12, (a,i) => {
            const y = h+shape(a,i);
            const t = a+0.21*sin(y*1.93+phase+a)+0.065*cos(3*a+phase)+0.089*cos(i*PI)+phase;
            const r = radius*(1+0.036*sin(5*a+phase)+0.046*cos(i*PI));
            return point(at(y,t,r), paint(a,i,y));
        });
        if (last) join(last, band);
        else join(band.slice().reverse(), point(at(h,0,0), foot > 0 ? cut : ink));
        last = band;
    }
    const timberColor = mix(rgb(0xc59b69),rgb(0xb0ad77),0.43+0.34*sin(phase));
    function grain(a,i,y) {
        const light = 0.58+0.35*cos(i*PI)+0.13*sin(3*a+phase)+0.13*sin(y*2+phase+4*a);
        const brown = mix(dark, timberColor, clamp(light+0.14*sin(phase*2)));
        return mix(ink,brown,0.35+0.65*clamp(y*0.82));
    }
    const splinters = (a,i) => 0.13*sin(4*a+phase)+0.15*cos(i*PI)+0.1*sin(2*a+phase);
    if (foot > 0) {
        row(foot,0.93,() => bark,splinters);
        row(foot+0.08,1,grain,splinters);
    } else {
        row(foot,1.02,() => ink);
    }
    // The posts that fly away still tied have a turn under the lower cord.
    const tie = {1: 1.38, 4: 1.36, 10: 1.53, 15: 1.4, 17: 1.78, 18: 1.44}[id];
    const n = max(1, Math.round((shoulder-foot)/0.85));
    for (let i = 1; i < n; ++i) {
        if (tie && i === Math.round(tie*n/shoulder)) {
            const slant = a => 0.053*cos(a+phase);
            row(tie-0.12,1,(a,j,y) => mix(grain(a,j,y),hemp[0],0.39),slant);
            row(tie,1.13,(a,j) => hemp[j%2 ? 2 : 3],slant);
            row(tie+0.12,1,(a,j,y) => mix(grain(a,j,y),hemp[1],0.28),slant);
        } else row(foot+i*(shoulder-foot)/n,1,grain);
    }
    if (spike) {
        const chip = (a,i) => spike*(0.1*sin(3*a+phase)+0.064*cos(PI*i)+0.052*sin(a));
        row(shoulder,1,grain,chip);
        row(shoulder+0.036,0.99,() => dark,chip);
        row(shoulder+0.064,0.95,(a,i) => i%2 ? bark : cut,chip);
        row(shoulder+spike*0.52,0.57,(a,i) => mix(amber,glint,0.49+0.47*cos(2.8*i+phase)));
        if (top > 6.5) row(shoulder+spike*0.89,0.16,(a,i) => i%3 ? glint : cut);
        join(last,point(at(top,0,0),glint));
    } else {
        row(top-0.09,1,grain,splinters);
        row(top,0.93,() => bark,splinters);
        join(last,point(at(top,0,0),cut));
    }
}

// Knife marks follow the grain. Their narrow polished edges catch the light.
function score(part, at, a, y, span) {
    const band = [part.point(at(y,a-0.14,1.025),bark),
        part.point(at(y+0.46*span,a+0.11,1.03),dark),
        part.point(at(y+span,a+0.04,1.019),amber),
        part.point(at(y+0.57*span,a-0.12,1.041),bark)];
    part.join(band,part.point(at(y+0.51*span,a-0.03,1.074),cut));
    part.join(band.slice().reverse(),part.point(at(y+0.48*span,a,0.73),dark));
}

// Raised vermilion paint. Each stroke tapers to a brush point and follows
// the bow of the trunk, including around the far side of the gate.
const [wine, scarlet, flame] = [0x540d26, 0xd52021, 0xff6643].map(rgb);
const sigil = [
    [[0.29,3.89,0.037],[-0.17,3.54,0.10],[0.22,3.43,0.14],[0.50,3.04,0.080],
        [0.0,3.12,0.053],[-0.56,3.20,0.077],[-0.40,3.44,0.023]],
    [[-0.68,2.92,0.115],[-0.09,2.93,0.075],[0.38,2.85,0.075],[0.72,2.77,0.02]],
    [[0.3,2.78,0.052],[-0.16,2.67,0.113],[-0.53,2.46,0.125],[-0.73,2.14,0.015]],
    [[0.33,2.53,0.016],[-0.14,2.4,0.083],[-0.33,2.18,0.123],[-0.18,2.0,0.092],
        [0.19,2.03,0.074],[0.42,2.21,0.071],[0.19,2.29,0.049],[0.03,2.18,0.02]],
    [[0.47,2.42,0.026],[0.69,2.22,0.123],[0.09,1.81,0.11],[-0.38,1.49,0.125],
        [0.03,1.15,0.083],[0.34,1.42,0.078],[0.27,0.94,0.071],[-0.19,0.79,0.054],
        [0.23,0.49,0.051],[0.039,0.31,0.012]],
    [[-0.14,1.41,0.028],[0.13,1.65,0.06],[0.25,1.66,0.015]],
];
function crest(part, at, bottom, size, angle, width = 1) {
    for (const stroke of sigil) {
        let last;
        for (let i = 0; i < stroke.length; ++i) {
            const [x,y,r] = stroke[i];
            const prev = stroke[i-1], next = stroke[i+1];
            // Bisect the angle independently of segment length. Some strokes
            // turn abruptly just before the tip and a secant would fold over.
            const left = prev ? unit([prev[1]-y,x-prev[0]]) : [0,0];
            const right = next ? unit([y-next[1],next[0]-x]) : [0,0];
            const [u,v] = unit(add(left,right));
            function spot(offset, protrusion, paint) {
                return part.point(at(bottom+size*(y+v*r*offset),angle+width*(x+u*r*offset),protrusion),paint);
            }
            const band = [spot(-1,0.82,wine), spot(1,0.82,wine),
                spot(1,1.106, v > 0 ? flame : scarlet), spot(-1,1.106, v > 0 ? scarlet : flame)];
            if (last) part.join(last,band);
            else part.faces.push([band[0],band[2],band[1]],[band[0],band[3],band[2]]);
            last = band;
        }
        part.faces.push([last[0],last[1],last[2]],[last[0],last[2],last[3]]);
    }
}

// A compressed bundle of three turns sunk into the timber at either edge.
function binding(part, at, h, width, phase) {
    const sections = [[-1,1.04,0], [-0.74,1.21,3], [-0.39,1.13,0],
        [-0.06,1.24,3], [0.27,1.12,0], [0.65,1.21,3], [1,1.04,1]];
    let last;
    for (const [y,r,c] of sections) {
        const band = ring(8, (a,i) => {
            const k = h + width*(y+0.19*cos(a+phase)+0.08*sin(3*a+y));
            const paint = mix(hemp[c],hemp[0],0.20+0.19*sin(i*3.8+phase+y*2));
            return part.point(at(k,a+0.15*y,r),paint);
        });
        if (last) part.join(last,band);
        else part.join(band.slice().reverse(),part.point(at(h-width,0,0),hemp[0]));
        last = band;
    }
    part.join(last,part.point(at(h+width,0,0),hemp[0]));
}

// Debris IDs above and below the split, fracture height, base and tip X,
// centre depth, radius, height and length of the shaved end. A zero ID
// belongs only to the intact gate. The numbers are intentionally sparse.
const stakes = [
    [ 1, 0,0,   -3.74,-3.92,-0.32,0.251,5.14,1.39],
    [17, 0,0,   -3.16,-3.33, 0.11,0.404,6.92,1.53],
    [ 6, 8,2.82,-2.54,-2.66,-0.32,0.323,6.65,1.68],
    [ 4, 0,0,   -1.96,-2.14, 0.16,0.483,5.68,1.47],
    [ 0, 0,0,   -1.67,-1.75,-0.79,0.193,5.12,1.16],
    [ 2, 7,3.20,-0.92,-1.14,-0.07,0.607,7.79,2.04],
    [10, 0,0,   -0.12,-0.18, 0.01,0.283,5.24,1.46],
    [11, 0,3.52, 0.47, 0.54,-0.24,0.357,5.87,1.21],
    [13, 0,0.59, 0.65, 0.84, 0.32,0.236,4.85,1.24],
    [14,15,3.14, 1.33, 1.27,-0.12,0.565,7.78,1.58],
    [12,18,2.42, 1.90, 2.09, 0.25,0.278,6.75,1.43],
    [ 0, 0,0,    2.49, 2.65,-0.14,0.249,5.17,1.28],
    [ 0, 0,0,    3.07, 3.06,-0.51,0.212,4.48,1.19],
    [ 0, 0,0,    3.33, 3.41,-0.12,0.376,6.10,1.35],
];
const gateParts = {fixed: []};
function gatePart(id, name) {
    const ob = carving(name);
    (gateParts[id || 'fixed'] ??= []).push(ob);
    return ob;
}

stakes.forEach(([tip,base,split,x0,x1,z,r,top,spike],i) => {
    const phase = 2.52*i+0.33;
    function at(y,a,s) {
        const u = y/top, bow = 4*u*(1-u);
        const radius = s*r*(1+0.056*cos(y*1.8+phase)-0.047*u);
        const twist = 0.39*r*clamp(1-(top-y)/spike)**2;
        return [x0+(x1-x0)*u+0.094*bow*sin(phase)+twist*cos(phase)+radius*sin(a),y,
                z+0.052*sin(phase-3*u)+twist*sin(phase)+radius*cos(a)];
    }
    const stake = gatePart(tip,'Stake '+(i+1)+' • crown');
    timber(stake,at,phase,split,top,spike,tip);
    const foot = split ? gatePart(base,'Stake '+(i+1)+' • stump') : stake;
    if (split) timber(foot,at,phase,0,split-0.012,0,base);
    if (tip !== 13) {
        const tie = gatePart(split ? base : tip,'Stake '+(i+1)+' • foot binding');
        const width = 0.184+r*0.24;
        binding(tie,at,width*1.24,width,phase);
    }
    if ([1,3,5,9,10,13].includes(i)) {
        score(foot,at,-0.38+0.24*cos(phase),0.74,0.79);
        score(foot,at,0.32+0.21*sin(phase),1.49,min(1.13,(split || top)-1.92));
        score(stake,at,PI+0.85,top-spike-1.18,1.17);
        score(stake,at,-0.92,top-spike-1.48,1.41);
    }
    if (tip === 2 || tip === 14) {
        const glyph = gatePart(tip,'Stake '+(i+1)+' • spiral');
        for (const a of [0,PI]) crest(glyph,at,tip === 2 ? 3.34 : 3.50,tip === 2 ? 0.56 : 0.62,a);
    } else if ([1,3,6,8,10,13].includes(i)) {
        eye(stake,at,top-spike-0.63,0.62*sin(phase),0.48*r);
        if (i === 3 || i === 10) eye(foot,at,0.96,PI+0.18,0.56*r);
    }
});

// Two separate leaves. Trace the uneven outside of each bundle, returning
// behind the posts. The upper cord climbs over the central painted stakes.
const left = [
    [-4.04,-0.35,1.35,2.54],[-3.94,-0.09,1.39,2.56],[-3.38,0.47,1.75,2.72],
    [-3.07,0.55,1.79,2.91],[-2.58,0.49,1.62,2.68],[-2.14,0.67,1.37,2.79],
    [-1.86,0.69,1.32,2.86],[-1.29,0.53,1.49,3.19],[-0.94,0.62,1.31,3.34],
    [-0.57,0.47,1.41,3.24],[-0.16,0.34,1.53,2.67],[0.13,0.18,1.43,2.62],
    [0.15,-0.17,1.41,2.66],[-0.58,-0.58,1.73,3.27],[-0.94,-0.75,1.73,3.32],
    [-1.64,-1.06,1.36,2.81],[-2.08,-0.86,1.37,2.92],[-2.92,-0.67,1.57,2.84],
    [-3.73,-0.62,1.38,2.74],
];
const right = [
    [0.15,-0.38,1.4,2.74],[0.15,0.06,1.29,2.74],[0.55,0.52,1.5,2.55],
    [0.78,0.62,1.64,2.61],[1.32,0.55,1.43,2.88],[1.88,0.58,1.32,2.99],
    [2.19,0.52,1.47,2.78],[2.58,0.20,1.39,2.53],[3.01,0.26,1.55,2.67],
    [3.50,0.33,1.19,2.92],[3.79,0.09,1.06,2.85],[3.83,-0.22,1.1,2.79],
    [3.59,-0.49,1.31,2.7],[3.05,-0.81,1.37,2.58],[2.52,-0.7,1.43,2.82],
    [1.63,-0.71,1.2,2.65],[1.36,-0.76,1.18,2.84],[0.69,-0.69,1.53,2.72],
    [0.38,-0.60,1.43,2.64],
];
function hitch(part, [x,y,z], r, sign) {
    function p(u,v,d) { return [x+sign*r*u,y+r*v,z+r*d]; }
    for (const s of [-1,1]) {
        const path = [p(-1.7*s,1.4,-1.05),p(-1.43*s,2.21,0.35),p(-0.66*s,1.39,1.68),
            p(0.4*s,-0.3,s < 0 ? 2.04 : 1.27),p(1.65*s,-1.73,1.55),p(1.78*s,-2.04,-0.62)];
        cord(part,path,r*0.78,[0,0,1],false);
    }
    cord(part, [p(0.46,-0.41,1.42),p(1.83,-1.21,2.07),p(2.81,-2.93,1.38),
        p(3.04,-4.48,0.44),p(4.19,-5.17,1.55)],r*0.66,[0,0,1],false);
}
for (const leaf of [left,right]) {
    const part = gatePart(0,leaf === left ? 'West • hemp' : 'East • hemp');
    for (const band of [2,3]) {
        for (const s of [-1,1]) {
            cord(part,leaf.map(([x,z,a,b],i) => [x,(band === 2 ? a : b)+s*0.074+0.024*sin(1.7*i+s),z]),
                0.088,[0,1,0]);
        }
        const i = leaf === left ? (band === 2 ? 7 : 3) : (band === 2 ? 3 : 8);
        const [x,z] = leaf[i];
        hitch(part,[x,leaf[i][band],z],0.082,band === 2 ? -1 : 1);
    }
}
const gate = assemble('woody_gate',gateParts,[-4.1904,-0.04164,-1.03514],[3.86925,7.78551,0.75362]);

// Bent spars along Wetstone Lake, swept through successive cuts (X, Y, Z, radius).
const spars = [
    [[-4.07,0,-0.49,0.16],[-4.11,0.10,-0.51,0.15],[-4.15,0.20,-0.52,0.132],
     [-4.20,0.28,-0.56,0.113],[-4.29,0.36,-0.61,0.08],[-4.39,0.37,-0.66,0.052],
     [-4.52,0.45,-0.75,0]],
    [[-2.30,0,0.10,0.216],[-2.35,0.16,0.08,0.206],[-2.41,0.30,0.03,0.177],
     [-2.48,0.44,-0.07,0.142],[-2.63,0.66,-0.23,0.11],[-2.78,0.77,-0.40,0.088],
     [-2.99,0.81,-0.53,0.079],[-3.14,0.89,-0.62,0.056],[-3.21,1.03,-0.72,0.039],
     [-3.20,1.16,-0.81,0]],
    [[-1.00,0,0.28,0.335],[-1.01,0.24,0.23,0.316],[-1.05,0.47,0.19,0.283],
     [-1.10,0.69,0.10,0.234],[-1.20,0.97,-0.10,0.208],[-1.23,1.16,-0.23,0.163],
     [-1.30,1.51,-0.53,0.132],[-1.39,1.87,-0.79,0.108],[-1.50,2.11,-0.99,0.098],
     [-1.60,2.29,-1.35,0.064],[-1.74,2.27,-1.80,0]],
    [[0,0,-0.04,0.405],[0.01,0.27,-0.037,0.389],[0.02,0.50,-0.06,0.35],
     [0.05,0.77,-0.08,0.305],[0.18,1.09,-0.055,0.26],[0.39,1.39,0.02,0.204],
     [0.53,1.63,0.11,0.18],[0.59,2.14,0.18,0.148],[0.81,2.68,0.25,0.126],
     [1.17,3.07,0.28,0.095],[1.68,3.33,0.29,0.068],[2.19,3.36,0.27,0]],
];

// Interpolate the cut planes as well as the centres, so the binding follows
// a sweeping branch right up to the nearly horizontal ends.
function curved(path) {
    const end = path.length-1;
    const planes = path.map(([x,y,z,r],i) => {
        const a = path[max(i-1,0)], b = path[min(i+1,end)];
        const tangent = i ? unit([b[0]-a[0],b[1]-a[1],b[2]-a[2]]) : [0,1,0];
        const across = unit(cross(tangent,[0,0,1])), front = cross(across,tangent);
        return (angle,scale) => add(add([x,y,z],across,sin(angle)*r*scale),front,cos(angle)*r*scale);
    });
    return (h,t,s) => {
        const i = min(end-1,Math.floor(h));
        return mix(planes[i](t,s),planes[i+1](t,s),h-i);
    };
}
const rails = carving('Lake • stays'), fence = [rails];
const posts = spars.map((path,i) => {
    const part = carving('Lake • horn '+(i+1)), at = curved(path), end = path.length-1;
    fence.push(part);
    let last;
    function slice(h, radius, paint, wobble = () => 0) {
        const band = ring(16,(angle,j) => {
            const a = angle+0.085*sin(1.4*h+i);
            return part.point(at(h+wobble(a),a,radius*(1+0.037*cos(j*PI))),paint(a,j));
        });
        if (last) part.join(last,band);
        else part.join(band.slice().reverse(),part.point(at(0,0,0),ink));
        last = band;
    }
    slice(0,0.99,() => dark);
    slice(0.25,1,() => bark);
    slice(0.36,1.04,() => cut);
    // A run of red teeth around each foot, between pale brush lines.
    slice(0.62,1.06,(a,j) => j%2 ? wine : scarlet,a => 0.19*cos(8*a));
    slice(0.88,1.04,() => cut);
    slice(1.06,1,() => dark);
    const tip = end-1.67;
    const grain = (a,j) => mix(dark,amber,0.61+0.32*cos(PI*j)+0.086*sin(a*3+i));
    for (let j = 2; j < tip-0.5; ++j) slice(j,1,grain);
    const chip = a => 0.11*cos(a*3+i);
    slice(tip,1,grain,chip);
    slice(tip+0.08,0.98,(a,j) => j%2 ? amber : glint,chip);
    slice(end-0.84,1,(a,j) => j%2 ? cut : glint);
    part.join(last,part.point(at(end,0,0),glint));

    const wraps = carving('Lake • knots '+(i+1));
    fence.push(wraps);
    binding(wraps,at,2,0.74,i);
    if (i) {
        const mid = [0,6,4.8,6][i];
        binding(wraps,at,mid,0.49,i);
        if (i > 1) binding(wraps,at,8,0.44,i);
        for (const a of [0,PI]) crest(part,at,2.76,i === 2 ? 0.39 : 0.61,a,i === 2 ? 0.57 : 0.88);
    }
    return at;
});
function stay(from, h, k, radius) {
    const a = posts[from](h,0,0), b = posts[from+1](k,0,0);
    const path = [0,0.17,0.5,0.84,1].map(t => add(mix(a,b,t),[0,-0.036,0],sin(PI*t)));
    cord(rails,path,radius,[0,0,1],false);
}
stay(0,2,2,0.043);
stay(0,2,6,0.041);
stay(1,2,2,0.056);
stay(1,2,4.8,0.058);
stay(1,6,8,0.044);
stay(2,2,2,0.078);
stay(2,4.8,2,0.049);
stay(2,4.8,6,0.057);
stay(2,4.8,8,0.046);
stay(2,8,8,0.051);
const lake = assemble('woody_barricade',{fixed:fence},[-4.52317,-0.16895,-1.79567],[2.18896,3.21463,0.62177]);

// Arrange the editable models after exporting them in game space.
gate.location = [-2.70,1.25,0.04164];
gate.rotation_euler[2] = 0.088;
lake.location = [4.86,-1.73,0.16895];
lake.rotation_euler[2] = 0.25;
const ground = [[-28,-30,-0.015], [28,-30,-0.015], [28,80,-0.015], [-28,80,-0.015]];
mesh('Studio floor', ground, [[0,1,2], [0,2,3]], ground.map(() => rgb(0x313044)));
studio([0,0,3.78], 15.0, [0,-1,0.26]);
C.scene.view_settings.exposure = -1.50;
for (const screen of bpy.data.screens) {
    for (const area of screen.areas) {
        if (area.type === 'VIEW_3D') area.spaces.active.shading.color_type = 'VERTEX';
    }
}
C.scene.cycles.device = 'CPU';
C.scene.render.threads_mode = 'FIXED';
C.scene.render.threads = 4;
await ba.session.save({path: params.out+'/palisade.blend'});
const shot = await ba.render.frame({path: params.out+'/palisade.png'});
return {file: shot.path, counts, validation: await ba.scene.validate({})};
