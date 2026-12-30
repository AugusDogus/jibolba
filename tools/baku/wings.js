// Three butterflies at game scale. The thorax is at the origin, the head points along +Y.
// Membranes are a single two-sided surface so both sides keep the markings when the wings bend.
import { start, mesh, publish, studio } from './studio.js';

const azure = {
    id: 'azure', span: 0.252,
    ink: 0x161640, rim: 0x30216e, root: 0x472bcd, body: 0x0133fb, light: 0x13dcff, pearl: 0xcdfffb, eye: 0xffb946,
    fore: [[48,-10],[74,-11],[83,-7],[81,-2],[92,6],[91,10],[97,18],[95,23],[100,33],[99,43],[91,51],[76,52],[47,42],[24,30],[5,13]],
    hind: [[1,4],[3,-21],[11,-39],[25,-48],[36,-46],[48,-51],[57,-47],[59,-41],[68,-35],[72,-25],[69,-7],[55,3]],
    spot: [42,-29],
};
const ember = {
    id: 'ember', span: 0.226,
    ink: 0x261334, rim: 0x521941, root: 0xce193a, body: 0xff5323, light: 0xffbf23, pearl: 0xfff6c0, eye: 0x42ffdd,
    fore: [[38,-7],[62,-9],[79,-7],[76,-1],[83,4],[81,11],[85,18],[82,25],[87,32],[92,40],[100,60],[79,57],[50,48],[21,31],[4,11]],
    hind: [[1,4],[5,-30],[18,-45],[31,-48],[42,-54],[52,-50],[60,-57],[57,-39],[73,-40],[66,-24],[78,-19],[66,2]],
    spot: [39,-30],
};
const moon = {
    id: 'moon', span: 0.29,
    ink: 0x2e1954, rim: 0x7942ae, root: 0x5466ea, body: 0x27adb1, light: 0x9bffb4, pearl: 0xffffd2, eye: 0xffba78,
    fore: [[44,-12],[65,-12],[79,-10],[91,-3],[100,6],[90,7],[83,14],[78,23],[72,34],[65,42],[54,46],[43,45],[28,39],[16,26],[3,16]],
    hind: [[1,4],[4,-18],[17,-33],[24,-42],[34,-50],[47,-49],[58,-44],[62,-35],[71,-26],[73,-17],[69,-5],[58,0]],
    spot: [39,-24],
};

function butterfly(p) {
    const s = p.span / 200;
    const positions = [], colors = [], faces = [];
    function point(x, y, z, color) {
        colors.push([color >> 16, color >> 8 & 255, color & 255]);
        positions.push([x * s, y * s, z * s]);
        return positions.length - 1;
    }
    for (const side of [-1, 1]) {
        function triangle(a, b, c) { faces.push(side === 1 ? [a,b,c] : [a,c,b]); }
        function strip(a, b, c, d) { triangle(a,b,c); triangle(a,c,d); }
        // Rows run away from the hinge. A second color at the same boundary makes a crisp painted edge.
        function wing(x, y, upper, color) {
            const arch = x * (0.16 - x * 0.00086) + y * (0.052 + y * 0.0007);
            return point(x * side, y, arch + (upper ? 1.2 : -1.2), color);
        }
        function band(inner, outer, closed) {
            const n = outer.length;
            for (let i = 0; i < (closed ? n : n - 1); i++) {
                const j = (i + 1) % n;
                if (typeof inner === 'number') triangle(inner, outer[i], outer[j]);
                else strip(inner[i], outer[i], outer[j], inner[j]);
            }
        }

        const root = wing(2, 1, true, p.ink);
        const ray = (i, t, c) => wing(2 + (p.fore[i][0] - 2) * t, 1 + (p.fore[i][1] - 1) * t, true, c);
        const vein = i => i === 0 || i === p.fore.length - 1 || (i % 2 === 1 && i <= 9);
        const cut = i => (i > 10 ? 0.89 : 0.8) - (vein(i) ? 0.058 : 0);
        const base = p.fore.map((_, i) => ray(i, 0.32, vein(i) ? p.ink : p.root));
        const iridescence = p.fore.map((_, i) => ray(i, cut(i), vein(i) ? p.body : p.light));
        const edge = p.fore.map((_, i) => ray(i, cut(i), p.ink));
        const jewels = p.fore.map((_, i) => ray(i, cut(i) * 0.42 + 0.58, i % 2 === 0 && i > 1 && i <= 10 ? p.pearl : p.rim));
        const border = p.fore.map((_, i) => ray(i, 1, p.ink));
        band(root, base, false);
        band(base, iridescence, false);
        band(edge, jewels, false);
        band(jewels, border, false);

        // The hindwing revolves around a concentric eyespot.
        const [cx, cy] = p.spot;
        const radial = (i, t, c) => wing(cx + (p.hind[i][0] - cx) * t, cy + (p.hind[i][1] - cy) * t, false, c);
        const iris = (i, r, c) => radial(i, r / Math.hypot(p.hind[i][0] - cx, p.hind[i][1] - cy), c);
        const pupil = p.hind.map((_, i) => iris(i, 6.4, i === 11 ? p.pearl : p.ink));
        const gold = p.hind.map((_, i) => iris(i, 10.7, p.eye));
        const inside = p.hind.map((_, i) => iris(i, 10.7, p.body));
        const outside = p.hind.map((_, i) => radial(i, 0.79, i % 3 === 1 ? p.root : p.light));
        const trim = p.hind.map((_, i) => radial(i, 0.79, p.ink));
        const fringe = p.hind.map((_, i) => radial(i, 1, i % 2 ? p.rim : p.ink));
        band(wing(cx, cy, false, p.ink), pupil, true);
        band(pupil, gold, true);
        band(inside, outside, true);
        band(trim, fringe, true);

        if (p === moon) {
            // The two trailing ribbons grow directly out of the scallops.
            let a = fringe[4], b = fringe[5];
            for (const [x,y,r,z,c] of [[40,-57,4,0,p.rim], [46,-70,2.6,-1,p.body], [49,-80,3,-2,p.light],
                [47,-91,4.8,0,p.body], [41,-96,4,2,p.eye], [34,-99,0.8,5,p.pearl]]) {
                const left = point((x-r)*side, y, z, c), right = point((x+r)*side, y, z, c);
                strip(a, left, right, b);
                a = left; b = right;
            }
        }

        // Curved antennae with a bright club at their ends.
        let a = point(1*side, 10, 2, p.ink), b = point(3*side, 10, 2, p.ink);
        for (const [x,y,r,z,c] of [[5,19,0.8,4,p.rim],[11,25,0.6,6,p.ink],[16,28,1.8,7,p.eye],[19,30,0.3,7,p.pearl]]) {
            const left = point((x-r)*side, y, z, c), right = point((x+r)*side, y, z, c);
            strip(a, b, right, left);
            a = left; b = right;
        }
    }

    // Fusiform abdomen, collar, thorax and head in a single sweep along the flight axis.
    let previous = [];
    const tail = point(0, -32, -2, p.ink);
    for (const [y,r,c] of [[-24,2.6,p.root],[-17,3.5,p.ink],[-14,3.7,p.eye],[-8,3.3,p.ink],
        [-2,5.8,p.body],[4,5.5,p.ink],[7,4.1,p.pearl],[11,4.6,p.ink]]) {
        const ring = [];
        for (let i = 0; i < 5; i++) {
            const angle = 2 * Math.PI * i / 5;
            ring.push(point(r * Math.sin(angle), y, r * Math.cos(angle), i === 2 || i === 3 ? p.ink : c));
        }
        for (let i = 0; i < 5; i++) {
            const j = (i + 1) % 5;
            if (!previous.length) faces.push([tail, ring[j], ring[i]]);
            else faces.push([previous[i], previous[j], ring[j]], [previous[i], ring[j], ring[i]]);
        }
        previous = ring;
    }
    const head = point(0, 15, 0, p.ink);
    for (let i = 0; i < 5; i++) faces.push([head, previous[i], previous[(i+1)%5]]);
    return mesh('Butterfly ' + p.id, positions, faces, colors);
}

start();
for (const [p, x, y, tilt] of [[azure,-0.164,0.079,0.24],[ember,-0.092,-0.115,-0.33],[moon,0.146,0.05,-0.22]]) {
    const o = butterfly(p);
    publish('butterfly_' + p.id, [o]);
    o.location = [x, y, 0];
    o.rotation_euler[2] = tilt;
}
studio([0, -0.014, 0], 0.68, [0.001, -0.35, 1]);
C.scene.world.use_nodes = true;
C.scene.world.node_tree.nodes.get('Background').inputs.get('Color').default_value = [0.014, 0.026, 0.053, 1];
C.scene.view_settings.exposure = -2.14;
await ba.session.save({path: params.out + '/wings.blend'});
const shot = await ba.render.frame({path: params.out + '/wings.png'});
return {file: shot.path, problems: await ba.scene.validate({})};
