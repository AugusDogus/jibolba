// The two-sided wood charms. Model in hundredths of the height. Offset the origin last,
// after fitting all the feathers, horns and raised relief to the pickup's local bounds.
import { start, mesh, publish, studio } from './studio.js';

const walnut = 0x542340, umber = 0x33172f, soot = 0x180f28, cedar = 0xa14b28;
const orange = 0xd97729, amber = 0xffb938, cream = 0xffefae, pearl = 0xfff8d9;
const jade = 0x146876, aqua = 0x49efdb, indigo = 0x342675, plum = 0x61148f;
const violet = 0xb256ff, lilac = 0xf9c3fe;
const turn = 2 * Math.PI;

function charm(grand) {
    const points = [], colors = [], faces = [];
    function point(x, y, z, c) {
        colors.push([c >> 16, c >> 8 & 255, c & 255]);
        points.push([x, y, z]);
        return points.length - 1;
    }
    function quad(a, b, c, d) { faces.push([a,b,c], [a,c,d]); }
    function join(a, b) {
        for (let i = 0; i < a.length; i++) {
            const j = (i + 1) % a.length;
            if (typeof b === 'number') faces.push([a[i], a[j], b]);
            else quad(a[i], a[j], b[j], b[i]);
        }
    }

    // Eight-sided billet, with gold end grain, deep undercuts and a turned foot.
    const section = [[-0.8,-1], [0.8,-1], [1,-0.53], [1,0.53], [0.8,1], [-0.8,1], [-1,0.53], [-1,-0.53]];
    let last;
    const body = [
        [0,10,6,umber], [1.3,13,8,orange], [3.1,13,8.1,amber], [4.4,11,7,cedar],
        [5.5,11,7,walnut], [6.1,12.4,8.3,orange], [8,12,8.3,amber], [9,10,7,umber],
        [22,13,7.9,cedar], [24,12,7.9,walnut], [25.4,14.2,9,orange], [27,15,9,amber],
        [28,14.6,8.7,walnut], [33,16,8.7,cedar], [42,17,8.7,orange], [50,17,8.7,walnut],
        [57,17.3,8.7,cedar], [59,19,10,umber], [60,19.5,10.4,amber], [63,19.4,10.4,orange],
        [64,18,9.7,umber], [65.8,19,10.3,cedar], [67,18,10,amber], [68,15,9,walnut],
    ];
    for (const [z, w, d, paint] of body) {
        if (!grand && z === 4.4) continue;
        const ring = section.map(([x,y]) => point(x*w, y*d, z, paint));
        if (last) join(last, ring);
        else join(ring.slice().reverse(), point(0, 0, z, umber));
        last = ring;
    }
    join(last, point(0, 0, 68, umber));

    // Chisel grooves on both narrow edges are tapered into the turned silhouette.
    for (const side of [-1,1]) {
        for (const [base,top,y,width] of [[9,22,-1.3,1.6],[9,22,1.4,0.85],[33,42,2.8,1.15],
                [33,42,-2.6,1.25],[50,57,-1.75,1.36],[50,57,1.4,0.88]]) {
            const [,a] = body.find(([z]) => z === base);
            const [,b] = body.find(([z]) => z === top);
            const cut = (u,t,h,c) => point(side*(a+(b-a)*t+h),side*(y+u),base+(top-base)*t,c);
            const rim = [cut(-0.4,0.03,-0.02,walnut),cut(width,0.53,-0.02,cedar),
                cut(0.4,0.98,-0.02,orange),cut(-width,0.41,-0.02,umber)];
            join(rim, cut(0,0.5,0.36,amber));
        }
    }

    // Cross sections of the swept crown. Each barb is creased along the quill.
    const fans = grand ? 7 : 5;
    for (let k = -(fans - 1) / 2; k <= (fans - 1) / 2; k++) {
        const f = 2 * k / (fans - 1), reach = Math.abs(f);
        const w = grand ? 4.25 : 5.5;
        const zTip = 100 - (grand ? 16 : 12) * reach ** 1.6;
        const tones = k % 2 === 0 ? [indigo, 0x523fe2, 0x8f50ff, 0xcb93ff] : [plum,0x9022d0,0xca61f3,0xffb7f9];
        let prev;
        const rake = k === 0 ? 1 : Math.sign(k);
        const rows = [[64,0.44,0,1],[72-reach*3,0.9,1,1],[76-reach*4,1,1,1],
            [78-reach*5,1,0,0.28],[80-reach*5,1.04,1,1],[87-reach*10,1,2,1],[zTip-4,0.7,2,1]];
        if (grand) {
            // A second barb and contrasting vane give the tall plumes a broken edge.
            const accent = 87 - reach*10;
            const span = zTip - 4 - accent;
            rows.splice(6, 0, [accent+span*0.22,0.96,1,1],[accent+span*0.34,0.98,1,0.38],
                [accent+span*0.5,0.95,2,1]);
        }
        for (const [z, r, tint, notch] of rows) {
            const t = (z - 64) / (zTip - 64);
            const x = f * (12.4 + 9.4 * t + 1.7 * Math.sin(Math.PI * t));
            const y = 1.8 * Math.cos(4*t + f*2) - reach*0.7;
            const row = [
                point(x-w*r*(rake < 0 ? notch : 1), y, z + 1.45*rake, tones[tint]),
                point(x, y-2.15*r, z, tones[tint+1]),
                point(x+w*r*(rake > 0 ? notch : 1), y, z - 1.45*rake, tones[tint]),
                point(x, y+2.15*r, z, tones[tint+1]),
            ];
            if (prev) join(prev, row);
            prev = row;
        }
        join(prev, point(f*21.8-rake*1.05, 1.8 * Math.cos(4+f*2), zTip, lilac));
    }

    // Bent ivory horns on either side. The sections rotate with the tangent of the horn.
    for (const s of [-1,1]) {
        let ring;
        const path = [[14,40,4,0,walnut],[18,41,4.2,0.3,orange],[20.3,43,3.5,1.0,cream],
            [21.7,47,2.7,1.42,0xf6ba7c],[22.1,51,1.9,1.7,cream],[21.9,54,1.0,1.82,pearl]];
        for (const [x,z,r,a,c] of path) {
            const circle = [];
            for (let i = 0; i < 6; i++) {
                const angle = i * turn / 6;
                const dz = r * Math.cos(angle);
                circle.push(point(s * (x - Math.sin(a)*dz), -r * Math.sin(angle), z + Math.cos(a)*dz, c));
            }
            if (s < 0) circle.reverse();
            if (ring) join(ring, circle);
            ring = circle;
        }
        join(ring, point(s * 20.5, 0, 58, pearl));
    }

    // The carved panels are identical on both broad faces. Positive depth comes out towards the viewer.
    for (const face of [-1,1]) {
        const dot = (x,z,d,c) => point(x * face, -d * face, z, c);
        // Carve a bevel around a convex outline. Decorative inlays need just the top surface.
        function panel(outline, depth, height, shade, color, light) {
            let cx = 0, cz = 0, area = 0;
            for (let i = 0; i < outline.length; i++) {
                const [x,z] = outline[i], [u,v] = outline[(i + 1) % outline.length];
                cx += x; cz += z; area += x*v - z*u;
            }
            cx /= outline.length; cz /= outline.length;
            if (area < 0) outline = [outline[0], ...outline.slice(1).reverse()];
            const outer = outline.map(([x,z],i) => {
                const grain = !height && (i === 0 || i === 2);
                return dot(x,z,depth,grain ? color : shade);
            });
            if (height > 0) {
                const inner = outline.map(([x,z]) => dot(x*0.76+cx*0.24,z*0.76+cz*0.24,depth+height*0.82,z > cz ? light : color));
                join(outer, inner);
                join(inner, dot(cx,cz,depth+height,color));
            } else {
                // Flat marquetry is split along its grain, with a lighter core.
                for (let i = 2; i < outer.length; i++) faces.push([outer[0],outer[i-1],outer[i]]);
            }
        }
        function oval(x,z,w,h,n=8) {
            return Array.from({length:n}, (_,i) => [x + w*Math.cos(turn*i/n), z + h*Math.sin(turn*i/n)]);
        }
        for (const side of [-1,1]) {
            const onSide = p => p.map(([x,z]) => [x*side,z]);
            // Long chisel marks in the wood grain. The ends thin to a point.
            const cuts = [[11.8,30.5,9.5,0.98],[2.7,51,6,0.56]];
            if (grand) cuts.push([13.02,38,4,0.38],[1.4,53,4,0.3]);
            for (const [x,z,length,dx] of cuts) {
                panel(onSide([[x-0.7,z],[x+dx,z+length*0.5],[x+0.2,z+length],[x-dx,z+length*0.58]]),8.756,0,cedar,amber);
            }
            // Eye sockets, enamel and punched centers.
            panel(onSide([[1.7,49],[6,44.5],[11.4,45.6],[14.2,51.8],[6,54]]),8.5,1.55,walnut,soot,umber);
            panel(oval(side*7.9,49.5,4.1,3.85),9.4,1.63,jade,aqua,cream);
            panel(oval(side*7.6,50,2.15,2.5,6),11.06,0,soot,indigo);
            panel(oval(side*6.95,51.1,0.88,1,4),11.11,0,pearl,pearl);
            // The brow forms a single low chevron across the whole mask.
            panel(onSide([[0,51.6],[3.2,56.7],[16.8,59.8],[14.7,54.9],[4.6,51]]),8.25,3.75,umber,orange,amber);
            panel(onSide([[7,43.5],[14.6,47],[14,43],[11.7,40.6]]),8.34,1.96,walnut,orange,amber);
            if (grand) {
                panel(onSide([[2.8,54.7],[4,56.4],[13.9,58],[9,56]]),11.9,0,orange,cream);
                panel(onSide([[10.6,39.8],[14.3,42.1],[12,35.4]]),8.2,2,umber,jade,aqua);
            }
            // Grain follows the upper and lower bevels of the headband.
            for (const [z, d, h] of [[60.5,10.46,1.5],[65.8,10.34,0.6]]) {
                panel(onSide([[3,z+0.2*h],[10,z],[15,z+0.5*h],[10,z+h]]),d,0,cedar,cream);
            }
        }

        // Crescent grin. The exposed tooth ends are cut back next to the corners.
        panel([[-11.7,41],[-5,39.7],[5,39.7],[11.7,41],[10,34],[6,30.7],[-6,30.7],[-10,34]],8.48,1.89,walnut,soot,umber);
        for (const side of [-1,1]) {
            for (const [x,w,z,bottom] of [[0.27,4.38,38.65,32.6],[5.15,4,39.25,34]]) {
                panel([[x*side,z],[(x+w)*side,z+0.42],[(x+w-0.9)*side,bottom+0.2],[(x+0.15)*side,bottom]],9.8,2,0xba6730,cream,pearl);
            }
        }
        panel([[-1.7,51],[1.7,51],[5.4,43.7],[0,40],[-5.4,43.7]],8.5,5.9,umber,cedar,amber);

        // Violet spiral inlaid into the collar. A dark bezel separates it from the wood.
        panel(oval(0,16.8,8.1,8.1,10),6.85,2.15,umber,indigo,orange);
        const steps = grand ? 35 : 22;
        let prior;
        for (let i = 0; i <= steps; i++) {
            const t = i/steps, a = turn * (1.38*t + 0.29), r = 0.91 + 4.7*t;
            const pair = [-1,1].map(side => {
                const radius = r + side*(0.59 + t*0.34);
                return dot(radius*Math.cos(a),16.8+radius*Math.sin(a),9.14,side > 0 ? violet : lilac);
            });
            if (prior) quad(prior[0], prior[1], pair[1], pair[0]);
            prior = pair;
        }
        if (grand) {
            panel(oval(0,60.6,4.8,5.7,6),9.2,2.8,walnut,amber,cream);
            panel(oval(0,60.6,3.3,4.5,4),11.3,2.2,indigo,violet,lilac);
            for (const side of [-1,1]) {
                for (const x of [6.6,10.9,15.2]) panel(oval(side*x,61.6,2.1,1.4,4),9.7,1.5,umber,plum,lilac);
                for (const [x,z] of [[8.8,19.7],[9.3,14.9],[8.5,10.9]])
                    panel(oval(side*x,z,1.6,1.7,4),6.7,2.13,jade,aqua,cream);
            }
        }
    }
    const bounds = grand ? [0.933,0.545,2.076] : [0.371,0.217,0.826];
    const origin = grand ? [-0.489,-0.394,0.008] : [-0.194,-0.157,-0.093];
    for (let i = 0; i < 3; i++) {
        const coordinates = points.map(p => p[i]);
        const lo = Math.min(...coordinates), size = Math.max(...coordinates)-lo;
        for (const p of points) p[i] = (p[i]-lo) * bounds[i] / size + origin[i];
    }
    return mesh(grand ? 'Grand charm' : 'Charm', points, faces, colors);
}

start();
for (const grand of [false,true]) {
    const object = charm(grand);
    publish(grand ? 'totem_grand' : 'totem', [object]);
    if (!grand) object.scale = [2.3,2.3,2.3];
    object.location = grand ? [0.68,0,0] : [-0.66,0,0.31];
    object.rotation_euler[2] = grand ? -0.18 : 0.4;
}
studio([0,-0.10,1.05],3.64,[0.04,-1,0.10]);
C.scene.world.use_nodes = true;
C.scene.world.node_tree.nodes.get('Background').inputs.get('Color').default_value = [0.016,0.028,0.060,1];
C.scene.view_settings.exposure = -0.63;
C.scene.cycles.device = 'CPU';
await ba.session.save({path: params.out + '/woodcraft.blend'});
const shot = await ba.render.frame({path: params.out + '/woodcraft.png'});
return {file: shot.path, problems: await ba.scene.validate({})};
