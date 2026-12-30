// GolumGrunt's brow and club joints. Sculpt in model-space millimetres,
// Y up and Z forward. All staging happens after publishing the two mounts.
import bpy from 'bpy';
import { start, mesh, publish, studio } from './studio.js';

start();
const { PI, sin, cos, abs, sign, pow } = Math;
const rgb = c => [c >> 16, c >> 8 & 255, c & 255];
const tone = (c, t) => rgb(c).map(x => x*t);
const average = points => [0, 1, 2].map(i => points.reduce((s, p) => s + p[i], 0) / points.length);

// Each profile runs from the first cap to the last. Viewed from the
// advancing end of the sweep the cross section winds counterclockwise.
function sweep(name, sides, rows, sample, bounds) {
    const positions = [], colors = [], faces = [];
    for (const [j, row] of rows.entries()) {
        for (let i = 0; i < sides; ++i) {
            const [p, color] = sample(row, i*2*PI/sides, i, j);
            positions.push(p);
            colors.push(color);
            if (j) {
                const a = (j-1)*sides+i, b = (j-1)*sides+(i+1)%sides;
                faces.push([a,b,b+sides], [a,b+sides,a+sides]);
            }
        }
    }
    for (const first of [0, (rows.length-1)*sides]) {
        const pole = positions.length;
        positions.push(average(positions.slice(first, first+sides)));
        colors.push(average(colors.slice(first, first+sides)));
        for (let i = 0; i < sides; ++i) {
            const a = first+i, b = first+(i+1)%sides;
            faces.push(first ? [pole,a,b] : [pole,b,a]);
        }
    }
    // Fit the six separate sockets before merging their batches. The club
    // instead keeps an explicit centreline through the closed hand.
    if (bounds) {
        for (let k = 0; k < 3; ++k) {
            const axis = positions.map(p => p[k]), lo = Math.min(...axis);
            const scale = (bounds[k+3]-bounds[k])/(Math.max(...axis)-lo);
            for (const p of positions) p[k] = bounds[k] + (p[k]-lo)*scale;
        }
    }
    return mesh(name, positions.map(([x,y,z]) => [x/1000,-z/1000,y/1000]), faces, colors);
}

// Uneven growth rings cut across long flutes. The two hooks turn through
// different angles and curl forward and back in depth around the arms.
// Centre, tangent in degrees, breadth, depth, pigment.
function horn(name, phase, bounds, rows) {
    return sweep(name, 32, rows, ([x,y,z,angle,w,d,c], a, i, j) => {
        const t = angle*PI/180;
        // Tapered shallow scratches trail off before the return of the hook.
        const line = i%8;
        const wear = pow(sin(PI*j/(rows.length-1)), 2) * (.65+.35*cos(j*.67+phase+i*.02));
        a += (line === 6 ? .105 : line === 0 ? -.105 : 0)*Math.min(1, w/20) + wear*.085;
        const stroke = a + .16*sin(j*.23+phase) + .05*cos(3*a+phase);
        const flute = cos(6*stroke+phase);
        const nick = pow(.5+.5*cos(9*a+.24*j+phase), 5);
        const r = 1 - (line === 7 ? .036*wear : 0) + .027*flute - .018*nick + .012*sin(3*stroke);
        const u = w*r*cos(a);
        const wave = d*(.029*sin(3*stroke+phase) + .018*cos(5*stroke));
        const p = [x-u*sin(t)+wave*cos(t), y+u*cos(t)+wave*sin(t), z+d*r*sin(a)];
        const ridge = pow(.5+.5*cos(5*a+phase-.11*j), 6);
        const sheen = .09*sin(a) + .15*flute - .23*nick + .14*ridge + .065*sin(4*a-.27*j);
        return [p, tone(c, .87+sheen + wear*(line === 7 ? -.35 : line === 6 ? .34 : 0))];
    }, bounds);
}

const brow = [
    horn('Deep curl', .7, [-495.128,576.949,-5.118, -322.650,848.560,145.129], [
        [-371,800,77,-135,57,56,0x352924],
        [-374,797,77,-135,69,66,0x463025],
        [-379,792,77,-135,73,70,0x775333],
        [-383,788,77,-135,74,71,0x947441],
        [-387,784,77,-135,72,70,0x523e26],
        [-392,779,77,-135,72,69,0x67522e],
        [-401,769,76,-132,74,71,0xa1924c],
        [-411,757,74,-127,73,70,0xb6ad65],
        [-421,742,70,-120,70,67,0x9d9959],
        [-424,735,67,-117,67,64,0x807e49],
        [-427,729,65,-114,68,64,0xa8ac70],
        [-433,714,61,-107,65,61,0x9e9e68],
        [-438,694,52,-97,58,53,0x828c62],
        [-439,679,46,-89,52,47,0x637a60],
        [-438,673,43,-85,49,44,0x516450],
        [-437,668,40,-82,49,44,0x708a6c],
        [-433,652,34,-68,43,38,0x4c7361],
        [-424,636,29,-52,38,34,0x396555],
        [-410,623,27,-36,32,30,0x355547],
        [-401,616,28,-30,28,28,0x26453b],
        [-396,613,29,-26,28,27,0x426455],
        [-379,606,33,-16,24,25,0x344d40],
        [-366,600,39,-6,22,21,0x293934],
        [-354,601,45,14,19,18,0x222d29],
        [-344,606,51,38,15,14,0x293a31],
        [-338,614,57,65,10,10,0x364332],
        [-337,621,63,97,6,6,0x47543c],
        [-342,626,69,131,2,2,0x899063],
    ]),
    horn('High curl', 2.1, [240.534,625.023,-9.714, 476.452,894.914,131.004], [
        [284,835,61,-36,62,55,0x352924],
        [287,833,61,-36,73,66,0x463025],
        [293,829,61,-36,78,70,0x795434],
        [298,825,61,-36,79,71,0x91713b],
        [303,822,61,-36,77,69,0x554126],
        [311,817,61,-35,77,69,0x6a532c],
        [327,807,61,-33,78,71,0x9c8e4c],
        [347,795,61,-31,76,70,0xb9b067],
        [363,785,61,-32,71,66,0xa49a58],
        [372,779,61,-33,66,62,0x85834b],
        [379,774,61,-34,66,62,0xa6a568],
        [398,762,62,-38,60,56,0x95996b],
        [416,747,64,-46,51,48,0x7f8961],
        [428,734,65,-54,43,41,0x687e60],
        [433,727,66,-59,38,37,0x536851],
        [437,720,66,-64,37,36,0x6b8a70],
        [443,706,65,-78,31,31,0x4b7361],
        [444,692,63,-93,28,28,0x396656],
        [441,677,58,-108,26,26,0x325849],
        [437,667,53,-116,23,24,0x27473e],
        [434,661,49,-121,23,24,0x416657],
        [428,652,42,-129,22,23,0x354f42],
        [421,646,35,-143,21,21,0x2c4038],
        [414,643,28,-159,18,18,0x23332b],
        [405,642,22,-180,15,15,0x283a31],
        [398,645,18,-210,11,11,0x354332],
        [395,651,15,-238,7,7,0x46543c],
        [394,661,12,-266,2,2,0x869063],
    ]),
];

// A different cant for each incisor. Square chewing edges roll over into
// a darker worn basin. Pinch one corner of each crown into a small chip.
function tooth(name, bounds, lean, cant, chip) {
    const profile = [
        [0,.60,0x463628], [.08,.84,0x654831], [.21,.97,0x57503b],
        [.43,1,0x676b54], [.69,.96,0x899079], [.83,.93,0xabb194],
        [.90,.88,0xc4c399], [.95,.74,0x9f9971], [.97,.61,0x777050],
        [.94,.44,0x5e533e], [.91,.22,0x524634],
    ];
    return sweep(name, 16, profile, ([t,r,c], a, i) => {
        const dent = i === chip ? pow(t,4) : 0;
        const glint = i === chip+1 ? .18*sin(t*PI) : 0;
        const square = u => sign(u)*pow(abs(u),.62);
        const x = square(cos(a))*(r-.18*dent), z = square(sin(a))*r;
        return [[x + lean*(t-.5), 1-t+cant*x-.08*z+.13*dent, z-.16*t+.08*x],
                tone(c, .89+.08*z+.105*cos(5*a+t)-.27*dent+glint)];
    }, bounds);
}

brow.push(
    tooth('Outsized canine', [77.481,716.256,10.418, 192.262,795.968,106.271], -.32,-.09,2),
    tooth('Canted incisor', [5.161,742.345,44.418, 85.727,810.194,116.393], -.62,-.17,5),
    tooth('Short incisor', [-69.740,747.286,53.508, 9.545,803.234,125.483], -.16,.06,3),
    tooth('Chipped canine', [-173.733,720.570,47.698, -85.696,781.220,118.375], .18,.21,6),
);

// The butt flares and bends off-axis. Follow the original grip at Z -92,
// then slope down into the blade socket. Paint grain around the bend.
const haft = sweep('Knotted haft', 32, [
    [636,645,-637.666, 8,0x29211d], [636,645,-637,17,0x473529],
    [636,645,-636,20,0x33271f], [636,645,-635,30,0x6f5135],
    [636,645,-634,36,0x856542], [636,645,-630,41,0x46362a],
    [636.691,644.849,-618,43.9,0x28282a], [637,645,-596,41,0x2d3230],
    [641,643,-553,39,0x373b37], [644,640,-521,37,0x414436],
    [645,641,-506,36,0x4f4739], [646,641,-495,35,0x50483b],
    [647,640,-485,35,0x544b3c], [649,640,-475,34,0x4b453a],
    [650,639,-464,33,0x49473b],
    [653,639,-447,32,0x464638], [656,638,-402,29,0x4c493c],
    [658,641,-330,27,0x555046], [660,644,-260,25,0x635748],
    [662,646,-202,23,0x6c5a4d], [664,649,-138,21,0x4b4139],
    [665,650,-92,20,0x372e28], [666,651,-73,19,0x372e28],
    [664,648,-35,20,0x5d5043], [661,643,25,21,0x665d4b],
    [660,641,57,22,0x443b32], [659,639,85,22,0x382621],
    [657,636,130,21,0x372622],
], ([x,y,z,r,c], a, i, j) => {
    const knot = Math.hypot(4.6*sin(a-.39), (z+485)/25);
    const eye = knot < .6 ? -.58 : knot < 1.06 ? .42 : knot < 1.4 ? -.35 : 0;
    const grain = a+.14*sin(z*.015)+.09*cos(3*a+z*.021);
    const groove = pow(.5+.5*cos(8*grain), 3);
    const streak = cos(9*a+.5*sin(z*.026)+.9*sin(3*a));
    const k = r*(1 + .035*sin(5*grain) - .046*groove + .012*streak);
    const cut = j < 7 ? -2.3*cos(a) : 0;
    const light = .17*cos(4*grain) - .36*groove + .23*sin(8*grain) + .14*streak;
    return [[x+k*cos(a), y+k*sin(a), z+cut], tone(c, 1+light+eye)];
});

// Wrapped hide. Slope each lap across the previous one with a rolled lip.
const wraps = [];
for (let i = 0; i < 5; ++i) {
    const z = 63+13*i, r = 24+i*.55;
    wraps.push([z,r-1,0x38231d], [z+2,r+1,0x663727], [z+5,r+2,0xac683a],
               [z+10,r+1.5,0x81402b], [z+12,r,0x4a2b25]);
}
const binding = sweep('Rawhide lashing', 16, wraps, ([z,r,c], a) => {
    const h = z+5*sin(a+.04*z)+1.5*sin(3*a);
    return [[663-.046*h+r*cos(a), 645-.078*h+r*sin(a), h],
            tone(c, 1+.13*cos(3*a)+.09*sin(8*a+.19*z))];
});

// Four knapped arrises throw a thin highlight down the flint all the
// way to the point. Offset the scallops on each facet to break symmetry.
const flint = sweep('Chipped flint', 24, [
    [656,636,105,20,0x33282a], [656,636,124,24,0x3d3231],
    [655,634,134,27,0x645547], [654,633,149,32,0x766453],
    [652,631,166,38,0x877365], [650,630,184,44,0x7b685b],
    [649.968,627.522,195,46.2,0x988675], [650,629,201,45,0xb09882],
    [652,630,210,43,0x78695c], [651,629,229,36,0x7e7066],
    [649,627,248,28,0x756353], [648,626,267,21,0x8f7d6a],
    [646,624,291,17,0xa39179], [645,623,312,13,0x877567],
    [643,621,336,9,0xb5a184], [641,619,362,5,0x9f8875],
    [640,618,380,2.6,0xc4a884], [640,617.6,388,1.5,0xceb592],
    [640,617.4,392.354,1,0xdfc79a],
], ([x,y,z,r,c], a, i, j) => {
    const edge = i%6;
    const chip = sin(5*i+1.46*j);
    a += (edge === 1 ? -.15 : edge === 5 ? .15 : 0)*Math.min(1, r/6);
    const k = r*([1,.93,.75,.76,.78,.94][edge]+.042*chip);
    const light = [1.56,1.05,.83,.7,.56,.70][edge]+.19*chip+.07*sin(a);
    const cut = (r-1)*.086*sin(3*a+j*.84);
    return [[x+k*cos(a), y+k*.94*sin(a), z+cut], tone(c, light)];
});
const spear = [haft, binding, flint];
const counts = {brow: publish('grunt_5', brow), spear: publish('grunt_17', spear)};

function stage(name, objects, offset, rotation) {
    const group = bpy.data.objects.new(name, null);
    C.scene.collection.objects.link(group);
    group.empty_display_size = .05;
    group.rotation_euler = rotation;
    group.location = offset;
    for (const ob of objects) ob.parent = group;
}
stage('Brow (5)', brow, [.01,0,-.63], [0,0,0]);
stage('Club (17)', spear, [-.073,.65,-.82], [.08,0,-PI/2]);

const board = [[-2,.19,-2],[2,.19,-2],[2,.19,2],[-2,.19,2]];
mesh('Slate backdrop', board, [[0,1,2],[0,2,3]], board.map(() => rgb(0x302939)));
studio([0,0,0], 1.17, [.04,-1,-.19]);
const bounce = bpy.data.lights.new('Bounce', 'AREA');
bounce.energy = 16;
bounce.size = 1.3;
bounce.color = [.78,.84,1];
const fill = bpy.data.objects.new('Bounce', bounce);
C.scene.collection.objects.link(fill);
fill.location = [.04,-.9,-.65];
fill.rotation_euler = [2.2,0,0];
C.scene.view_settings.exposure = -1.23;
C.scene.cycles.device = 'CPU';
C.scene.render.threads_mode = 'FIXED';
C.scene.render.threads = 4;
for (const screen of bpy.data.screens) {
    for (const area of screen.areas) {
        if (area.type === 'VIEW_3D') area.spaces.active.shading.color_type = 'VERTEX';
    }
}
await ba.session.save({path: params.out+'/grunt.blend'});
const shot = await ba.render.frame({path: params.out+'/grunt.png'});
return {file: shot.path, counts, validation: await ba.scene.validate({})};
