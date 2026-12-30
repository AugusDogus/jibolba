// Baku art tools. Model space is Z-up in the studio and Y-up in the game.
// Paint is sRGB at every vertex. The game adds its own light and fog.
import bpy from 'bpy';
import { Vector } from 'mathutils';

const data = bpy.data;
const context = bpy.context;
const paint = 'Paint';
const enamel = 'Luminous paint';

export function start() {
    for (const ob of Array.from(data.objects)) data.objects.remove(ob, {do_unlink: true});
    for (const collection of [data.meshes, data.lights, data.cameras, data.materials, data.worlds]) {
        for (const item of Array.from(collection)) if (!item.users) collection.remove(item);
    }
}

function paintMaterial(name = paint) {
    const old = data.materials.get(name);
    if (old) return old;
    const material = data.materials.new(name);
    material.use_nodes = true;
    const nodes = material.node_tree.nodes;
    const color = nodes.new('ShaderNodeVertexColor');
    color.layer_name = paint;
    const shader = nodes.get('Principled BSDF');
    shader.inputs.get('Roughness').default_value = 0.72;
    shader.inputs.get('Specular IOR Level').default_value = 0.24;
    material.node_tree.links.new(color.outputs.get('Color'), shader.inputs.get('Base Color'));
    if (name === enamel) {
        material.node_tree.links.new(color.outputs.get('Color'), shader.inputs.get('Emission Color'));
        shader.inputs.get('Emission Strength').default_value = 0.65;
    }
    return material;
}

export function mesh(name, positions, faces, colors, smooth = true) {
    if (!positions.length || !faces.length || positions.length !== colors.length)
        throw new Error(name + ' needs triangles and one color per vertex');
    if (positions.some(p => p.length !== 3 || !p.every(Number.isFinite)) ||
        faces.some(f => f.length !== 3 || f.some(i => !Number.isInteger(i) || i < 0 || i >= positions.length)))
        throw new Error('Invalid triangle geometry in ' + name);
    const model = data.meshes.new(name);
    model.from_pydata(positions, [], faces);
    model.update();
    if (smooth) model.shade_smooth();
    else model.shade_flat();
    const rgb = model.color_attributes.new(paint, 'BYTE_COLOR', 'POINT');
    const values = new Float32Array(4 * positions.length);
    for (let i = 0; i < positions.length; ++i) {
        for (let j = 0; j < 3; ++j) {
            const c = colors[i][j];
            if (!Number.isFinite(c)) throw new Error('Invalid paint in ' + name);
            values[i * 4 + j] = Math.max(0, Math.min(c / 255, 1));
        }
        values[i * 4 + 3] = 1;
    }
    rgb.data.foreach_set('color_srgb', values);
    model.materials.append(paintMaterial());
    const object = data.objects.new(name, model);
    context.scene.collection.objects.link(object);
    return object;
}

// Mark the eyes and puzzle symbols explicitly. Their light stays on the
// painted surfaces, separate from collectible lights in the scene.
export function luminous(object) {
    object.active_material = paintMaterial(enamel);
    return object;
}

// Read back Blender's own geometry, smoothing and colors, including the object transform.
export function publish(id, objects) {
    if (!/^[a-z][a-z0-9_]*$/.test(id) || !objects.length) throw new Error('Invalid asset ' + id);
    context.view_layer.update();
    const vertices = [], faces = [], grain = [];
    for (const ob of objects) {
        const model = ob.data, world = ob.matrix_world;
        const lit = ob.active_material.name === enamel;
        const wood = model.attributes.get('Grain');
        const strokes = new Float32Array(wood ? model.vertices.length * 3 : 0);
        if (wood) wood.data.foreach_get('vector', strokes);
        const normal = world.to_3x3().inverted().transposed();
        const seen = new Map();
        const colors = new Float32Array(4 * model.vertices.length);
        model.color_attributes.get(paint).data.foreach_get('color_srgb', colors);
        for (const f of model.polygons) {
            if (f.vertices.length !== 3) throw new Error(ob.name + ' must be triangulated');
            const tri = [];
            for (const i of f.vertices) {
                const key = f.use_smooth ? i : i + ':' + f.index;
                if (!seen.has(key)) {
                    const vertex = model.vertices[i];
                    const p = world.matmul(vertex.co);
                    const n = normal.matmul(f.use_smooth ? vertex.normal : f.normal).normalized();
                    const rgb = [0, 1, 2].map(c => Math.round(colors[i * 4 + c] * 255));
                    seen.set(key, vertices.length);
                    const v = [p.x, p.z, -p.y, n.x, n.z, -n.y, ...rgb];
                    if (lit) v.push(1);
                    if (wood) grain.push(Array.from(strokes.subarray(3*i, 3*i+3)));
                    vertices.push(v);
                }
                tri.push(seen.get(key));
            }
            faces.push(tri);
        }
    }
    if (grain.length && grain.length !== vertices.length) throw new Error('Incomplete grain map for ' + id);
    fs.write(id + '.json', JSON.stringify(grain.length ? {vertices, faces, grain} : {vertices, faces}));
    return {vertices: vertices.length, faces: faces.length};
}

export function studio(target, span, direction = [0.58, -1, 0.44]) {
    const scene = context.scene;
    scene.render.engine = 'CYCLES';
    scene.cycles.samples = 6;
    scene.cycles.max_bounces = 3;
    scene.cycles.use_denoising = true;
    scene.render.resolution_x = 1200;
    scene.render.resolution_y = 800;
    scene.render.resolution_percentage = 100;
    scene.view_settings.view_transform = 'Standard';
    const world = data.worlds.new('Twilight');
    world.color = [0.022, 0.037, 0.051];
    scene.world = world;
    function place(item, offset) {
        const object = data.objects.new(item.name, item);
        scene.collection.objects.link(object);
        object.location = Vector(target).add(Vector(offset).mul(span));
        object.rotation_euler = Vector(target).sub(object.location).to_track_quat('-Z', 'Y').to_euler();
        return object;
    }
    const lens = data.cameras.new('Portrait');
    lens.type = 'ORTHO';
    lens.ortho_scale = span;
    scene.camera = place(lens, Vector(direction).normalized().mul(2).toArray());
    function light(name, offset, color, power) {
        const area = data.lights.new(name, 'AREA');
        area.energy = power * span * span;
        area.color = color;
        area.size = 0.8 * span;
        place(area, offset);
    }
    light('Sun', [-0.6, -0.8, 1.1], [1, 0.86, 0.70], 46);
    light('Sky', [0.8, -0.4, 0.38], [0.56, 0.75, 1], 17);
    light('Edge', [0.1, 0.6, 0.7], [1, 0.94, 0.73], 45);
}
