// Nightmare Puffer. All three draws use model bind space, Y up. These
// guides are in millimetres: socket, control point, tip and shoulder radius.
import { start, mesh, publish, studio } from './studio.js';

start();
const { PI, sin, cos, abs, max, min, sign } = Math;
const add = (a, b, s = 1) => a.map((v,i) => v + s*b[i]);
const mix = (a, b, t) => a.map((v,i) => v + t*(b[i]-v));
const unit = a => a.map(v => v / Math.hypot(...a));
const cross = ([x,y,z],[u,v,w]) => [y*w-z*v, z*u-x*w, x*v-y*u];
const place = ([x,y,z]) => [x/1000, -z/1000, y/1000];
const rgb = c => [c >> 16, (c >> 8) & 255, c & 255];

const thorns = [
    [[  11,572,-155], [   6,594,-162], [  17,610.6,-160], 22],
    [[-238,511, -22], [-260,547, -22], [-274,570, -13], 43],
    [[-141,519,-222], [-180,557,-259], [-179,605,-205], 28],
    [[-277,415,-239], [-313,439,-269], [-324,468,-260], 28],
    [[ 221,503,-159], [ 245,546,-185], [ 234,581,-154], 27],
    [[   0,499,-301], [ -14,537,-351], [   1,584,-333], 25],
    [[ 277,415,-239], [ 313,439,-269], [ 324,468,-260], 28],
    [[ 370,362, -89], [ 399,375, -96], [ 419,381,-100], 31],
    [[ 248,489,  70], [ 268,523,  76], [ 262,545,  81], 32],
    [[ 237,415, 189], [ 274,435, 229], [ 273,497, 218], 28],
    [[ -17,419, 301], [ -29,442, 343], [ -15,479, 338], 21],
    [[-257,395, 181], [-290,416, 212], [-300,447, 213], 28],
    [[-370,362, -89], [-399,375, -96], [-419,381,-100], 31],
    [[-102,528, 158], [-114,548, 166], [-112,564, 173], 22],
    [[  59,561,  74], [  64,611,  78], [  68,641.5, 91], 47],
];

// The lower middle pair reach down into the narrow shelf behind the tongue.
// Leave the crooked bite intact, especially the long right incisor.
const jaw = [
    [[ -48, 47,161], [ -56,106,199], [ -22,123,178], 13],
    [[ -84, 55,142], [ -84,120,188], [ -74,137,164], 19, 8],
    [[-140, 82, 96], [-145,138,154], [-123,160,138], 19, 12],
    [[  48, 47,161], [  56,106,199], [  22,123,178], 13],
    [[  84, 55,142], [  84,120,188], [  74,137,164], 19, 8],
    [[ 138, 82, 96], [ 145,138,154], [ 127,162,139], 19, 12],
];
const lip = [
    [[  24, 73,284], [  27, 12,296], [  31,  3,252], 17],
    [[  76, 73,275], [  88, -5,287], [  87,-16,238], 21],
    [[ 142, 82,240], [ 170, 16,251], [ 160,  3,204], 19],
    [[ 202,150,176], [ 251, 48,165], [ 229, -2,121], 33],
    [[ -24, 73,284], [ -27, 12,296], [ -31,  3,258], 17],
    [[ -77, 85,276], [ -87,  9,287], [ -84, -2,237], 21],
    [[-142, 82,240], [-170, 16,251], [-160,  3,204], 19],
    [[-202,150,176], [-251, 48,165], [-229, -2,121], 33],
];

// Height, width, paint. A small raised roll where the thorn breaks the
// skin. On teeth the dark gum stain gives way to yellow, then warm ivory.
const barb = [
    [0,    .65, 0x512044], [.11,  .98, 0x762954],
    [.21, 1.04, 0xb14981], [.28,  .96, 0x662651],
    [.34,  .89, 0x8c3b86], [.52,  .69, 0xb25097],
    [.68,  .46, 0xcd66a9], [.87,  .19, 0xef96bc],
    [.96,  .06, 0xffb8ca],
];
const enamel = [
    [0,    .65, 0x602436], [.09,  .95, 0x883648],
    [.18, 1.00, 0x9a4a34], [.27,  .98, 0xb8732b],
    [.42,  .92, 0xc58d44], [.58,  .78, 0xdd9f4f],
    [.72,  .55, 0xe9b46d], [.86,  .29, 0xf1cd8e],
    [.96,  .08, 0xffe2aa],
];

function sculpt(name, [base, elbow, tip, radius, depth = 0], profile, seed) {
    const tooth = profile === enamel;
    const sides = radius > 32 ? 20 : 12;
    const verts = [], colors = [], faces = [];
    const first = add(elbow, base, -1), last = add(tip, elbow, -1);
    const guide = abs(unit(first)[0]) > .72 ? [0,1,0] : [1,0,0];
    const glint = rgb(tooth ? 0xfff9ce : 0xffcde4);
    const shade = rgb(tooth ? 0x632235 : 0x3b1357);
    const vein = Math.floor(sides*(.25 + .06*sin(seed)));
    function vertex(p, color) {
        colors.push(color);
        return verts.push(place(p))-1;
    }
    // The outer jaw rides against a softer, partially moving cheek.
    const root = vertex(add(base, unit(first), -depth), rgb(profile[0][2]));
    const point = vertex(tip, glint);
    let prev;
    for (const [t, width, dye] of profile) {
        const center = mix(mix(base, elbow, t), mix(elbow, tip, t), t);
        const axis = unit(mix(first, last, t));
        const v = unit(cross(axis, guide)), u = cross(v, axis);
        const ring = [];
        for (let j = 0; j < sides; ++j) {
            const a = 2*PI*j/sides + .19*sin(seed) + .22*t;
            const flute = cos(4*a + .6*sin(seed));
            const r = radius*width*(1 + .064*flute + .035*sin(3*a + seed));
            // Squared shoulders taper to a round, hooked tip.
            const cut = x => sign(x)*abs(x)**(.72+.26*t);
            const p = add(add(center, u, r*cut(cos(a))), v, r*cut(sin(a)));
            // A long brushstroke on one ridge, broken by a short glint.
            const stripe = j % (sides/2) === vein;
            const wash = .09*sin(2*a + seed) + .23*flute + .11*sin(seed + 7*a - 4*t);
            const streak = max(0,cos(3*a + .65*t + seed))**8;
            const fleck = stripe ? .68*max(0, 1 - 6*abs(t-.59 + .08*sin(seed))) : 0;
            const light = min(1, wash + .48*streak*sin(PI*t)**2 + fleck);
            ring.push(vertex(p, mix(rgb(dye), light > 0 ? glint : shade, abs(light))));
        }
        for (let j = 0; j < sides; ++j) {
            const k = (j+1)%sides;
            if (prev) faces.push([prev[j],prev[k],ring[k]], [prev[j],ring[k],ring[j]]);
            else faces.push([root,ring[k],ring[j]]);
        }
        prev = ring;
    }
    for (let j = 0; j < sides; ++j) faces.push([prev[j],prev[(j+1)%sides],point]);
    return mesh(name, verts, faces, colors);
}

const counts = {};
function row(bone, label, shapes, paint) {
    const pieces = shapes.map((shape,i) => sculpt(label + ' ' + (i+1), shape, paint, bone + i*2.4));
    counts['puffer_' + bone] = publish('puffer_' + bone, pieces);
    return pieces;
}
const crown = row(2, 'Crown', thorns, barb);
const lower = row(13, 'Jaw', jaw, enamel);
const upper = row(14, 'Lip', lip, enamel);

// Open up the display after publishing. Leave each bone's bind coordinates
// on the mesh so clearing the transforms reassembles the bite.
function display(name, pieces, offset, scale) {
    const group = D.objects.new(name, null);
    C.scene.collection.objects.link(group);
    group.empty_display_size = .04;
    group.location = offset;
    group.scale = [scale,scale,scale];
    for (const ob of pieces) ob.parent = group;
    return group;
}
const dome = display('02 | Crown', crown, [0,0,-.11], .92);
dome.rotation_euler = [.24,0,0];
// Separate the overlapping back row in the portrait.
crown[0].location = [.113,0,.004];
crown[3].location = [-.057,0,-.016];
crown[5].location = [-.072,0,-.012];
crown[6].location = [.044,0,-.015];
crown[8].location = [-.065,0,.018];
crown[9].location = [-.03,0,.028];
crown[10].location = [.016,0,.05];
crown[11].location = [.054,0,.038];
crown[13].location = [-.028,0,.004];
display('13 | Lower teeth', lower, [0,0,-.236], 1.27);
lower[0].location = [.009,0,0];
lower[3].location = [-.009,0,0];
display('14 | Upper teeth', upper, [0,0,-.016], 1.27);
studio([0,0,.151], 1.11, [0,-1,.025]);
// Bounce warm light into the downward-facing points of the top row.
const bounce = D.objects.get('Sky').copy();
bounce.data = bounce.data.copy();
bounce.name = 'Bounce';
C.scene.collection.objects.link(bounce);
bounce.data.energy = 27;
bounce.data.color = [1,.89,.82];
bounce.location = [-.15,-.85,-.53];
bounce.rotation_euler = [2.24,0,-.16];
C.scene.world.use_nodes = true;
C.scene.world.node_tree.nodes.get('Background').inputs.get('Color').default_value = [.025,.033,.082,1];
C.scene.view_settings.exposure = -1.52;
for (const screen of D.screens) {
    for (const area of screen.areas) {
        if (area.type === 'VIEW_3D') area.spaces.active.shading.color_type = 'VERTEX';
    }
}
C.scene.cycles.device = 'CPU';
C.scene.render.threads_mode = 'FIXED';
C.scene.render.threads = 4;
await ba.session.save({path: params.out + '/puffer.blend'});
const shot = await ba.render.frame({path: params.out + '/puffer.png'});
return {file:shot.path, counts, validation:await ba.scene.validate({})};
