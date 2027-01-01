# Standard library: `std.gfx3d` 3D rendering

Chapter key: `std`

> **Status:** Experimental (ADR 1692). Metal on macOS, Vulkan on Linux and
> Windows, and a CPU rasteriser everywhere. Windows copies each frame to the
> window through the CPU for now, as does Linux without X11.

**std.gfx3d.1** — `use std.gfx3d` imports the scene as plain values: `Vec3`
(`v3(x, y, z)`; `plus`, `minus`, `times`, `dot`, `cross`, `length`, `unit`),
`Mat4`, `Camera`, `Light`, `Mesh`, `Instance` and `Scene`. A `Mesh` holds
`positions` and `normals` (x, y, z per vertex) and `indices` (three vertex
numbers per triangle). Coordinates are right-handed with y up. *(ADR 1692)*

**std.gfx3d.2** — A `Mat4` is 16 numbers column by column; `a.mul(b)` applies
`b` first. `identity()`, `perspective(fov, aspect, near, far)` (vertical field
of view in degrees, depth 0 at `near` to 1 at `far`) and `look_at(eye, target,
up)` make one. A `Camera` is one world-to-clip matrix, so a program may supply
its own; `camera(eye, target, fov, aspect)` is the usual perspective camera
with y up. *(ADR 1692)*

**std.gfx3d.3** — An `Instance` draws the mesh with handle `mesh`: scaled by
`scale` (1 on each axis when `none`), turned `turn` radians about y, then moved to `at`, in color `color`
(`0xRRGGBB`). `glow` adds that fraction of the color whatever the light does.
A handle that names no mesh draws nothing. `model()` and `normal_matrix()` are
its matrices. *(ADR 1692)*

**std.gfx3d.4** — A surface's color is `color` times `ambient + diffuse *
max(0, -dot(n, dir)) + glow`, clamped to 1 per channel, where `n` is the unit
normal and `dir` the way the light travels. Lighting is per pixel.
`default_light()` comes from above and in front. *(ADR 1692)*

**std.gfx3d.5** — `box(sx, sy, sz)` is a box centred on the origin;
`triangulate(xz)` gives the triangles of a simple polygon (x, z per point, no
holes, concave allowed), three point numbers each; `extrude(xz, height)` is the
solid from height 0 to `height` over that outline, with a top, a bottom and one
side per edge. *(ADR 1692)*

**std.gfx3d.6** — `Renderer.pick(scene, x, y, w, h)` is the number in
`scene.items` of the nearest instance under pixel position `x`, `y` of a `w` by
`h` view, or `none`. A triangle that reaches behind the camera, such as the
floor the camera stands on, counts where it lies in front of the near plane,
as it is drawn. *(ADR 1692)*

**std.gfx3d.7** — `use std.gfx3d.render`: `open()` draws on the GPU where there
is a backend and on the CPU elsewhere (`AIL_3D=software` forces the CPU),
`software()` is the CPU, `open_gpu()` fails with `RenderError` without a GPU,
and `backend()` is `metal`, `vulkan` or `software`. `add_mesh(mesh)` keeps a mesh and
returns its handle. `render(scene, w, h)` is a `std.image.Image`;
`render_to(scene, w, h, dst)` writes RGBA rows at `dst`. A pixel shows the
nearest surface that covers its centre, else `background`; geometry nearer than
the near plane is cut off. The CPU draws one sample a pixel.
*(ADR 1692)*

**std.gfx3d.8** — On macOS the GPU renderer is a Metal render pipeline with a
depth buffer and 4 samples a pixel, so edges are smoothed and can differ from
the CPU's; inside a face the colors agree within 2 in 255. *(ADR 1692)*
On a GPU that draws in tiles (every Apple chip) the 4 samples of a frame that no
later pass reads are kept in the tiles' own memory and take none of the
machine's, 64 MB at 1920 by 1080; the picture is the same. `AIL_3D_TILE_MEMORY=0`
turns that off, for comparison. When `render.open()` gives the CPU because
Metal or Vulkan refused, `renderer.refused()` is what it said, and empty
otherwise.

**std.gfx3d.9** — `use std.gfx3d.viewport`: `new(id, w, h)` is a view in a
`std.app` window. `node(ops)` is the canvas to put in the tree, with `ops` drawn
over the 3D picture; its mouse, wheel and key events are the canvas's.
`tick(ev)` is the seconds since the last frame when `ev` asks for the next one
(`start`, then each `vsync`), else `none`; `show(mut renderer, scene)` renders
and presents; `lines()` are the protocol lines the app returns from
`std.app.21`. On macOS with a GPU the frame goes to the window in an IOSurface
with no copy (`{"v":1,"t":"gpu","id":I,"surface":N}`, answered by `vsync` with
`text` N); `renderer.shared(w, h)` and `render_shared(scene, w, h, target)` are
that route. A surface the host cannot take is sent again; if it still
cannot, the view copies its frames, sets `failed` and says so on stderr.
Otherwise, or with `AIL_3D_PRESENT=copy`, it goes through the shared
mapping of `std.gfx.8`, which lies under the canvas's ops. *(ADR 1692, ADR 0957)*

**std.gfx3d.10** — On Linux and Windows the GPU renderer is a Vulkan graphics
pipeline with a depth buffer and 4 samples a pixel, on the best device that can
draw (a software Vulkan device counts). Its shaders are SPIR-V built by
`std.gfx3d.spirv`, the same functions as the Metal ones, and it agrees with the
CPU inside a face within 2 in 255. `render` and `render_to` copy the frame back to the
program. A `Viewport` on an X11 display does not: the host makes a child window
inside the canvas (`{"v":1,"t":"gpuwin",...}`, the fields of a `surface` line),
the program presents a swapchain into it and blends over each frame the canvas's
ops, which the host draws into that mapping; `{"t":"gpupresented"}` asks for the
next `vsync`. A frame the window cannot take just now (it is minimised or being
resized) is dropped, and the swapchain follows the window's size. Where the host
cannot make the window (Wayland), the device cannot present to it, or presenting
fails later, the view copies its frames from then on and says so on stderr; its
first `surface` line takes the host's window away. The view and its picture stay through a change of the
tree around the canvas, and while a tree leaves the canvas out the view waits
for one that has it. Windows copies them too unless
`AIL_3D_PRESENT=direct` asks for the window: that route has not run on a Windows
GPU yet. *(ADR 1692)*

**std.gfx3d.11** — `Instance.alpha` (1 by default) below 1 lets what lies behind
show through: the color counts `alpha` and what is behind `1 - alpha`; 0 draws
nothing and cannot be picked. See-through instances are drawn after the opaque
ones, the farthest `at` first (`scene.draw_order()`), are hidden by nearer
opaque surfaces and hide nothing; particles and soft edges come between them
by distance (std.gfx3d.152), and `order` changes the order (std.gfx3d.154). Of a see-through mesh only the front faces
show: those whose corners run anticlockwise on screen, as `box` and `extrude`
build them. Two see-through instances that pass through each other are not
sorted within. Opaque instances may be drawn in any order, so that those of one
mesh and textures share a draw: where two lie at exactly the same depth, either
may show. *(ADR 1692)*

**std.gfx3d.12** — `camera.project(p, w, h)` is where the point `p` appears in a
`w` by `h` view, x and y in pixels from the top left and z its depth, or `none`
behind the near plane. `camera.on_plane(x, y, w, h, height)` is the point at
height `height` seen at pixel position `x`, `y`, or `none` when there is none in
front of the camera. `camera.depth_of(p)` grows with the distance of `p` in
front of the camera. *(ADR 1692)*

**std.gfx3d.13** — `arc(a, b, height, steps)` is the `steps + 1` points of an
arc from `a` to `b` that rises `height` above the straight line in its middle.
`tube(points, radius)` is a mesh of a solid line through the points, square in
cross-section and `2 * radius` thick, with closed ends and mitred bends:
borders, routes and arcs, drawn, lit, picked and made see-through like any
mesh. Repeated points are skipped; fewer than two give an empty mesh.
*(ADR 1692)*

**std.gfx3d.14** — With `Light.shadows` (off by default) a point that something
opaque hides from the light gets `ambient + glow` alone. The renderers draw a
shadow map of `SHADOW_SIZE` (2048) texels a side that
`scene.light_matrix(meshes)` fits to every drawn item, so shadows are sharpest
in a small scene, and take the share of the 2 by 2 texels around the
point that see the light, each of the 9 texels those may touch counted by how
much of it lies within them, so an edge is soft and moves smoothly. See-through instances
receive shadows and cast none. A lit surface does not shade itself, however
strong the light: the depth it is compared at is brought nearer the light by
more the more the light grazes it, and never by less than for a surface that
faces the light. It goes by how the surface is turned, not by how strong the
light is: a light stronger than 1 counts as 1 here. *(ADR 1692)*

**std.gfx3d.15** — `use std.gfx3d.model`: `model.obj(text, materials: mtl)` is
the `Model` in a Wavefront OBJ file: one `Part` (`name`, `mesh`, `color`,
`alpha`) per material used, with `Kd` and `d` of the MTL text, plain grey
without one. Faces may have any number of corners (split as a fan, so they
should be convex) and negative numbers; a face without normals is flat, also
where its first three corners lie on a line.
`vt` places each corner on the texture, and
`map_Kd` names the picture's file, after any options, in `Part.texture_file`,
which the program reads. The names of materials and files may hold spaces. Groups are ignored. A malformed line fails with
`ModelError` naming it. *(ADR 1692)*

**std.gfx3d.16** — `model.glb(data)` is the `Model` in a binary glTF 2.0 file:
a part per primitive of the scene's meshes, with each node's transform applied,
the material's base color (given in sRGB), and its alpha when `alphaMode` is
`BLEND`. A primitive without normals is flat. A base color texture stored in
the file as PNG or JPEG is decoded into `Model.pictures`, and `Part.picture` is
its number there; one kept in another file is named in `Part.texture_file`
(`%20` in its address is a space).
A stored `normalTexture` and `metallicRoughnessTexture` are read the same way
into `Part.normals` and `Part.roughness`, when they use the texture coordinates
of the material's first picture; their factors and scales are not applied.
Animation, skins, cameras, lights and the other material maps are not read;
only triangle lists with their geometry inside the file are accepted, else
`ModelError`, as is a scene that reaches one node twice. *(ADR 1692)*

**std.gfx3d.17** — `renderer.add_texture(img)` keeps an `image.Image` and
returns a handle for `Instance.texture`. The picture is laid on the mesh by
`Mesh.uvs` (u, v per vertex; 0, 0 is the top left) and repeats outside 0 to 1.
Its red, green and blue are multiplied by `color` and then lit; its alpha is
used only by a cut-out (std.gfx3d.25). A mesh without `uvs` shows the top left
pixel. `box` shows the picture
once on each face; `extrude` repeats it every unit of the world. *(ADR 1692)*

**std.gfx3d.18** — A texture is read by blending the four nearest pixels of the
two copies whose size is nearest the size on screen (`gfx3d.texture` makes each
copy half the one before), so distant surfaces do not sparkle. The CPU and the
GPU renderers do this alike, to within rounding. A side longer than
`TEXTURE_SIZE` (4096) is halved until it fits. *(ADR 1692)*

**std.gfx3d.19** — An `Instance` is scaled, rolled `roll` radians about z,
pitched `pitch` about x, turned `turn` about y and moved to `at`, which reaches
every orientation. `gfx3d.orbit(target, distance, yaw, pitch, fov, aspect)` is
a camera that circles `target`: `yaw` about the y axis, `pitch` above the level,
kept within 1.55 of it. *(ADR 1692)*

**std.gfx3d.20** — `renderer.update_mesh(handle, mesh)` replaces a mesh, on the
GPU too, and `renderer.remove_mesh(handle)` frees it: instances that still name
it draw and pick nothing. A handle is not given out again. A frame that is
still being drawn when its mesh or texture goes shows it as it was, and on
Vulkan the program does not wait for that frame: the memory is let go once the
card has finished with it, and the new mesh is copied to the card by the next
frame's own commands. When the GPU has no room for the new mesh,
`update_mesh` fails and the handle keeps the mesh it had. *(ADR 1692, ADR 1887,
ADR 1888)*

**std.gfx3d.138** — After `renderer.save_memory()` a renderer with a GPU keeps
of each mesh, once the GPU has it, only its points, triangles, joints, weights,
`sway`, `flutter` and solid box, and of each texture that is not surroundings no picture. Frames,
`pick` and replacing or removing a handle answer as before. It cannot be taken
back. It is off by default, and a renderer without a GPU keeps all, as it draws
from it. `mesh.for_picking()` is the mesh so reduced: it has no normals, uvs or
colors and is for no renderer to draw. With `save_memory(picking: false)` not
even that stays: of a mesh only `mesh.husk()`, which says whether it is empty,
bends or stands on stems and keeps the box it hides things behind, and `pick`
may not be called while a GPU draws. *(ADR 1847)*

**std.gfx3d.21** — `Light.points` holds `PointLight(at, color, strength, reach)`
lamps. A surface facing one gets `color * strength` scaled by the cosine of the
angle and by `(1 - distance / reach)` squared, added to the light it has; at
`reach` and beyond it gets nothing. Lamps cast no shadows, and a scene's first
`MAX_POINT_LIGHTS` (32) count. *(ADR 1692)*

**std.gfx3d.22** — An `Instance` with `shine` above 0 mirrors the sun and the
lamps: each adds its light times `shine` times `cos^gloss` of the angle between
the surface's normal and the direction halfway to the light and to the camera,
in the light's color whatever the surface's. `camera.eye()` is where the camera
stands, `none` for one that sees along parallel lines. *(ADR 1692)*

**std.gfx3d.23** — `Instance.normals` names a texture, from `add_texture`, that
holds a normal map laid out by `Mesh.uvs`. Its red, green and blue, taken from
0..255 to -1..1, are the surface's direction along u, up the picture (against v)
and out of the surface, the glTF convention, and lighting uses the normal so
turned. The directions come from each triangle's positions and uvs, so a mesh
carries no tangents; where uvs do not spread, the mesh's normal stands.
*(ADR 1692)*

**std.gfx3d.24** — `Instance.roughness` names a texture whose green channel is
the roughness at that place, 0 for as shiny as the instance says and 255 for
matte: the pixel's shine is `shine * (1 - r)` and its gloss
`1 + (gloss - 1) * (1 - r)`, `r` being green / 255. With `shine` 0 it changes
nothing. *(ADR 1692)*

**std.gfx3d.25** — An `Instance` with `cutoff` above 0 is a cut-out: a pixel
whose texture alpha (std.gfx3d.18) is below `cutoff` is not drawn and casts no
shadow, and a face seen from behind is lit with its normal reversed, or, with
`keep_normal`, with the normal the mesh gives it, as grass and leaves with bent
normals want; a material (std.gfx3d.81) keeps it the same way. The number an
item gives a device for its gloss says so (`Instance.look_code`, read back by
`look_of`): the gloss itself, 0 or more, or `-4 - gloss` with `keep_normal`,
and for a material the two ranges of std.gfx3d.81. Picking
still takes the whole triangle. In a texture whose pixels are not all opaque or
all clear, each smaller copy's colors are weighed by alpha, and its alpha is
scaled so that the share of pixels at least half opaque stays as near the
picture's as it can. `model.glb` gives a part of a `MASK` material its
`alphaCutoff`, 0.5 when the file names none, in `Part.cutoff`. *(ADR 1692)*

A device may draw the depth of a frame's cut-outs before their colors, so that
a cut-out hidden by another is not shaded (Vulkan does from 16 cut-outs with
lamps on; `AIL_3D_CUT_DEPTH=0` never, `1` always). The picture is the one
without it, with two things left open. The depth it leaves for a cut-out is
one step of the depth buffer farther, so a see-through item at exactly a
cut-out's depth may show over it; and of a plain cut-out and one that is bent
or has a shader, patches or layers, at exactly one depth, either may show
(std.gfx3d.11). `AIL_3D_CUT_EXACT=1` draws the exact depth once more after the
colors, which closes the first.

**std.gfx3d.26** — A `Mesh` with four `joints` (0 to 65535) and four `weights`
for every vertex bends. `Instance.pose` holds a matrix per joint: each vertex
and its normal go where the sum of its joints' matrices, each times its weight,
takes them, before the instance's own placing. A joint the pose does not have
moves nothing, and an empty pose draws the mesh as it is. `mesh.posed(pose)` is
the bent mesh. Picking, culling, shadows and every renderer follow the pose.
`model.glb` reads a file's skins into `Mesh.joints` and `weights` (the first
four joints of a vertex, their weights scaled to add to 1) and its animations
into `Model.clips`; a piece without a skin that an animation moves becomes a
mesh of one joint. `model.pose(clip, seconds)` is the matrices at a time of a
clip, linear, stepped or cubic as the file says, holding before the first key
and after the last; a clip the model lacks gives the file's rest pose. One pose
serves every part. A skinned part is stored as the file binds it, so draw it
with a pose. Morph targets are not read. *(ADR 1692)*

**std.gfx3d.139** — `packed_pose(pose)` is a pose as `bytes`, 64 bytes a joint,
its 16 numbers as `f32`, low byte first, and `Instance.bones` holds such a
pose, used in place of `pose` when it has at least one whole joint; bytes past
the last whole joint are ignored. It draws, picks and bounds as the list does,
to `f32` precision. Items that stand at most 16 apart in `Scene.items` and hold
equal bytes, as the pieces of one body do, are handed to the GPU once.
`instance.is_posed()` says whether an item has either, and `instance.joints()`
is the pose as matrices. *(ADR 1849)*

**std.gfx3d.27** — The shadow map is fitted around the drawn instances that
cast. `Instance.casts` false keeps an instance out of it: it still receives
shadows and casts none, so a sky or the land under everything need not widen
the map. `Light.shadow_reach` above 0 instead maps a square that far each way
from the camera's eye, across the light, with what casts into it: shadows stay
sharp in a large world, and beyond the square things are lit. A camera without
an eye ignores it. *(ADR 1692)*

**std.gfx3d.28** — `Mesh.colors` holds red, green and blue, 0 to 1, for every
vertex, blended across each triangle and multiplying the instance's color and
texture; a mesh without it is white. `model.glb` reads `COLOR_0` into it,
turned from linear light to screen colors like a material's color; its alpha is
not read. *(ADR 1692)*

**std.gfx3d.32** — `Light.sun_color` and `Light.ambient_color`, `0xRRGGBB` and
white unless set, multiply what the directional light and the ambient light give
a surface: its color times (`ambient` times the ambient color, plus `glow`,
plus the sun's share times the sun color). The sun's highlight has the sun
color. `glow` and the point lights are not changed by either.

**std.gfx3d.33** — `Instance.emissive` names a texture, laid out by the mesh's
`uvs`, whose colors the surface gives off: they are added to what the lights and
`glow` make of it, neither tinted by the instance's color nor darkened by a
shadow. A Vulkan device that binds only four descriptor sets at once draws
without them.

**std.gfx3d.34** — For ground, `Instance.layers` names two to four pictures of
one size kept by `renderer.add_layers`, and `Instance.weights` a picture kept by
`renderer.add_weights`, laid over the mesh by its `uvs`, while the layers repeat
`tile` times across it. A pixel is the mean of the layers, each weighed by its
channel of the weights (red, green, blue, alpha for the first to the fourth)
times its own alpha; where nothing weighs, the first layer shows, and without
`weights` they weigh the same. A channel without a layer is not counted. The
mean takes the place of `texture`, so `color`, vertex colors, lights and shadows
apply to it, and `roughness` (std.gfx3d.52) lies over the mesh by its `uvs` as
it does without layers; `texture`, `normals` and `cutoff` are not used, and a
see-through or bent instance is drawn without layers. The smaller sizes of a weight picture are
the plain mean of its numbers. A texture of layers cannot be updated, only
removed. *(ADR 1692)*

**std.gfx3d.38** — `Scene.fog` is haze between the eye and the surfaces: at a
distance past `start` from the camera a surface's color is mixed with the fog's
by `1 - exp(-density * (distance - start))`, the density multiplied by
`exp(-falloff * y)` at a surface `y` above 0. It applies to what the lights,
maps and `glow` make of a surface; the background is not fogged, so a program
gives it the fog's color. A camera without an eye has no fog. *(ADR 1692)*

**std.gfx3d.39** — A scene with a `grade` is lit in linear light and then tone
mapped. A surface's color (item, texture and vertex colors together) and its
emissive map are decoded as `v^2.2`; the lights' strengths and colors and `glow`
are linear amounts. The sum is multiplied by `exposure`, fitted by `tone`
(`Clamp`: `min(v, 1)`; `Reinhard`: `v / (1 + v)`; `Filmic`:
`(v(2.51v + 0.03)) / (v(2.43v + 0.59) + 0.14)`, no more than 1) and encoded as
`v^(1/2.2)`. Fog and see-through blending work on the encoded colors, and the
background stays as given. Without a `grade` pictures are as before.
*(ADR 1692)*

**std.gfx3d.100** — `Tone.AgX` and `Tone.Neutral` fit the three channels
together, so strong colored light goes to white where the tones of
std.gfx3d.39 end in a bare primary. `curved(light, exposure, tone)` is the
screen color of a linear one, `tone` being 4 or 5 as `Scene.graded` counts.
With `v` the light times the exposure:

- `AgX`: each channel becomes `0.8 v + s`, `s` the sum of the channels times
  `AGX_SHARES` (sRGB's primaries moved a fifth of the way to its white); then
  `x = clamp((log2(max(v, 1e-10)) - AGX_LOW) / AGX_STOPS, 0, 1)`, which is 10
  powers of 2 below a grey of 0.18 to 6.5 above it; then the polynomial
  `AGX_CURVE` of `x`; then the first step turned round and a clamp. That is
  the screen value already: `1/2.2` is not applied.
- `Neutral` is Khronos PBR Neutral: with `l` the least channel, at most 0.08,
  `l - 6.25 l^2` is taken from each. Where the most of what is left, `p`, is
  over 0.76, it becomes `n = 1 - 0.0576 / (p - 0.52)`, the color is scaled by
  `n / p` and mixed with a grey of `n` by `1 - 1 / (0.15 (p - n) + 1)`. The
  result is clamped and encoded as `v^(1/2.2)`. A surface color lit by a light
  of 1 is so shown nearly as it was picked, a little darker.

`untoned_color(c, exposure, tone)` turns every tone round for the mirrored
frame (std.gfx3d.84), without the top 0.02. Everything else is as under
std.gfx3d.39. Only shaders of a scene with one of the two hold their code
(`EXTRA_CURVES`); the others are as before to the bit. *(ADR 1811)*

```ail rules=std.gfx3d.100
use std.gfx3d

fn main()
    lamp := gfx3d.v3(16.0, 0.3, 0.0)
    for tone in [gfx3d.Tone.AgX, gfx3d.Tone.Neutral]
        mut scene := gfx3d.scene(gfx3d.camera(gfx3d.v3(0.0, 0.0, 5.0), gfx3d.v3(0.0, 0.0, 0.0), 60.0, 1.0), [], 0x000000)
        scene.grade = gfx3d.Grade(tone: tone)
        exposure, number := scene.graded()
        seen := gfx3d.curved(lamp, exposure, number)
        print("{number}: {seen.y > 0.4}")
```

**std.gfx3d.101** — With `Grade.dither`, false by default, the color a
surface or the drawn sky comes to is cut to a whole number of 0 to 255 after
adding `grain(x, y)`, from 0 to 1, where without it a half is added; `x` and
`y` are the pixel. `grain` is `fract(52.9829189 * fract(0.06711056 x +
0.00583715 y))`, whose mean over a few pixels is a half, so a slow change of
color shows no bands and keeps its mean. The pattern is the same in every
frame. A pixel moves by one level at most, by two where see-through items
lie over each other or fog is added by the processor. Veils (std.gfx3d.68),
particles, the background and the passes over the finished frame add none.
`Scene.graded` gives the tone a quarter higher when the grade dithers. Only
shaders of such a scene hold its code (`EXTRA_DITHER`). *(ADR 1812)*

```ail rules=std.gfx3d.101
use std.gfx3d

fn main()
    mut scene := gfx3d.scene(gfx3d.camera(gfx3d.v3(0.0, 0.0, 5.0), gfx3d.v3(0.0, 0.0, 0.0), 60.0, 1.0), [], 0x000000)
    scene.grade = gfx3d.Grade(dither: true)
    print(scene.graded().1)
    print(gfx3d.grain(3, 7) < 1.0)
```

**std.gfx3d.40** — `Scene.particles` are groups drawn after the solid items, in
the list's order, and among the see-through ones by distance
(std.gfx3d.152). Each `Particle` is a square of side `size` centered `at`, facing
the camera, in its `color` and `alpha` times its group's `texture` (color and
alpha), unlit, hidden by nearer surfaces and hiding none. A group's particles
are drawn farthest first, laid over what is behind by their alpha, or with `add`
added to it times their alpha. Fog applies by the particle's center (an adding
particle fades with it); a `grade` and shadows do not. A group's `soft` fades its
particles where they meet a surface (std.gfx3d.156). A particle without size
or alpha, or one whose center is outside the camera's near and far, is not
drawn. *(ADR 1692)*

**std.gfx3d.41** — `gfx3d.shader(f)` is a shader: `f` is a function, given by its
name, that takes a `gfx3d.Surface` and gives a `gfx3d.Color`.
`renderer.add_shader` returns the handle that `Instance.shader` names, and `f`'s
color then stands in for the surface's own (the item's color times its
texture's and corners'), before light, shadows, `grade` and fog; parts below 0
count as 0. `Surface` holds `u` and `v`, the place `at` and the `normal` in the
world, that `color`, and the scene's `time` and `params` as `time` and `p0` to
`p3`. The CPU rasteriser calls `f`; for a GPU the compiler builds its code from
its body and the functions it calls, which may use `float` and `bool`
arithmetic and comparisons, structs, locals, `if`, `for` between constants,
`return`, constants and the methods `abs`, `floor`, `ceil`, `sqrt`, `sin`,
`cos`, `tan`, `atan2`, `exp`, `ln`, `log2`, `pow`, `min` and `max`. Anything
else, such as a `mut` parameter or `mut self`, a function that calls itself, or
more than 4096 operations is a compile error at its line. `add_shader` asks the GPU's driver for nothing: the first
`prepare` (std.gfx3d.63) or frame after it compiles all shaders added so far
at once, and says there if the driver refuses one. A handle no shader has, or an item with `layers`, is drawn
without one. The GPUs' pictures agree with the CPU's closely but not to the
bit. *(ADR 1709)*

**std.gfx3d.42** — `scene.wind` is the direction the wind blows in and, as its
length, how hard; `Instance.sway` is how far an item gives to it. A point of a
swaying item, at `p` in the world, is drawn at `p` plus
`wind * sway * h * gust`, where `h` is how far `p` is above or below the item's
`at` and `gust` is `1 - share + share * sin(phase)`, `phase` is
`speed * scene.time - ripple * d`, and `d` is how far `p` lies along the wind's
level direction, so gusts travel downwind and a mesh whose origin is where it is
held (the foot of a blade, the top of hung cloth) stays fastened there. Shadows
move with it; normals do not turn. Nothing sways without `wind`, or with a
`sway` of 0. `scene.swayed(item, p)` is the moved point.

`speed`, `ripple` and `share` are `scene.gusts`, a `Gusts`; `none`, the
default, is `Gusts()`: 2.5 radians a second, 1.5 radians a unit and 0.35, so a
gust is `6.28 / ripple` units from the next. `ripple` counts in tenths up to
6.3 and `share` in hundredths from 0 to 1 (`Gusts.held`), on every renderer.
`scene.gust(p)` is `gust` at a place for a `sway` above 0, a number without a
unit from `1 - 2 * share` to 1, and 1 without wind: whatever else the wind
moves reads it or the three numbers, so that it leans in the same gusts.

**std.gfx3d.114** — a mesh of many plants in one, such as a field merged so
that it is drawn at once, has no origin for each plant. `Mesh.sway` gives it
one number a vertex, the vertex's height above its own plant's foot, and a
swaying item of such a mesh uses it as `h` of std.gfx3d.42 in place of the
distance above or below `at`. The number is in the mesh's units: it is taken
without its sign and stretched by the item's size along y. A list of another
length than the vertices counts as none. The gust is taken where the vertex
stands, as for any swaying point, so merged plants lean as the same plants
drawn one by one do, but for the last bits of their positions; a wide crown
takes each side's own gust, merged or not. A value above the mesh's own height
is drawn as given, and such a plant at the edge of the picture may be left
out. A GPU holds the number in the mesh's color stream (`Mesh.tints`), so it
costs no memory there; a mesh with `sway` holds its red and green in 1023rds,
up to 4. Picking and `Mesh.bounds` take the mesh as it stands.
`scene.gust_clock()` is what an item's record carries to a GPU.
*(ADR 1692, ADR 1809)*

**std.gfx3d.43** — `Light.shadow_steps` above 1, with a `shadow_reach`, shares
the shadow map between that many squares around the camera's eye, 4 at most,
each a quarter of the map: the last reaches `shadow_reach`, and each one before
it a third as far as the next. A surface reads the smallest square it lies in,
8 texels from its edge, so a shadow is sharp near the camera and still falls
far away. Each square moves a whole texel of its own at a time, and its depth
runs over only what casts into it. The least depth a surface must lie behind a
caster by is one texel of its square, and up to four more where the light
grazes it. Without a `shadow_reach`, or for a camera without an eye, there is
one square. `scene.shadow_steps()` is the number in use,
`scene.shadow_squares(lm, meshes)` the squares, nearest first, for `lm` from
`light_matrix`, and `gfx3d.shadow_slots(squares)` what a shader reads of them.
*(ADR 1712)*

**std.gfx3d.44** — `Light.ground_color`, `0xRRGGBB`, makes the ambient light a
sky's: a surface whose normal points up gets `ambient` times `ambient_color`,
one whose normal points down `ambient` times `ground_color`, and any other the
mix `0.5 + 0.5 * n.y` of the first, for its unit normal `n` (a normal map's,
where there is one). Without it the ambient light is the same from every side.
`light.under()` is what a surface facing down gets less than one facing up.
*(ADR 1692)*

**std.gfx3d.45** — `Scene.occlusion`, an `Occlusion(radius:, strength:)`,
darkens creases and the ground under things (ambient occlusion). After the solid
items and before the see-through ones and the particles, each pixel's color is
multiplied by the share of light it keeps, found from the frame's depth alone:
16 places on a ring of `radius` world units around the pixel, turned differently
at each pixel of any 4 by 4, each darkening by how far it rises above the
pixel's surface and fading to nothing at `radius`; the share is then the mean
over the 4 by 4 pixels around. The ring is at most 48 pixels wide, and the shade
fades out where `radius` covers under 6 pixels. The background is not darkened.
`radius` defaults to 0.5 and `strength`, which scales the shade, to 1; at 0 or
below for either, or with no `occlusion` (the default), the frame is drawn as
before. `scene.occlusion_block(w, h)` is the 32 floats a renderer works from;
its matrix gives a pixel's place counted from the eye, so that the shade is the
same wherever in the world the view is *(ADR 1792)*.
The renderers agree closely but not to the bit: a GPU takes the depth at a
pixel's middle from its four samples. *(ADR 1713)*

**std.gfx3d.46** — `Scene.bloom`, a `Bloom(threshold:, strength:, radius:)`,
adds a glow around what is bright, after everything the scene draws and before
a window's overlay. A pixel whose brightest channel `m` is above `threshold`
gives its color times `(m - threshold) / (1 - threshold) / m`. That is averaged
over 8 by 8 pixels into a small picture, blurred with a bell curve `radius`
times the picture's height wide (held to between 4 and 48 pixels), stretched
back smoothly and added `strength` times. The defaults are 0.8, 0.5 and 0.03.
With no `bloom` (the default), a `strength` or `radius` of 0 or below, or a
`threshold` of 1 or more, the frame is drawn as before.
`scene.bloom_block(w, h)` is the 32 floats a renderer works from. The colors
are the frame's own, after tone mapping (std.gfx3d.39), so nothing is brighter
than white, unless the frame's light is kept (std.gfx3d.162). Added means laid over: light `a` on a channel that holds `d`
(both from 0 to 1) leaves `d + (1 - d) * a`, so light on what is bright
already does not turn it white, and what is behind still shows. The halos
(std.gfx3d.59) and the shafts of light (std.gfx3d.62) are added the same way.
The renderers agree closely but not to the bit. *(ADR 1714, ADR 1753)*

**std.gfx3d.47** — On a GPU the edge of a solid cut-out (std.gfx3d.25) is
smoothed: of a pixel's four samples, as many are drawn as the share of the
pixel inside the edge, which is `(alpha - cutoff) / w + 0.5` held to 0 to 1,
where `w` is how much the texture's alpha changes over one pixel. A pixel whose
share is 0 is not drawn. So the edge lies where the alpha crosses `cutoff`, as
on the CPU rasteriser, which draws a pixel or not by its middle. A see-through
cut-out and the shadow map keep the plain test. *(ADR 1715)*

**std.gfx3d.48** — `Light.mirror`, 0 for none, is how much of the sky's light
shiny surfaces mirror. A surface with unit normal `n`, seen from the unit
direction `v`, adds `mirror * shine * f` times the ambient light
(std.gfx3d.44) at the height `t`, where `f = 0.25 + 0.75 * (1 - min(|n.v|, 1))^5`,
so more at a flat angle, and a normal that faces away from the eye (the far
cards of a crown, std.gfx3d.67) counts as its other side, and
`t = 0.5 + (2 * (n.v) * n.y - v.y) * (0.5 + gloss / 8)` held to 0 to 1: 1 is what
a surface facing up gets, 0 what one facing down gets, and a glossier surface
has a sharper horizon. `shine` and `gloss` are the pixel's, after a roughness
map (std.gfx3d.24) and rain (std.gfx3d.49). It is added with the lamps'
highlights, before a grade. Nothing of the scene's items is mirrored.
`gfx3d.sky_mirror(n.v, n.y, v.y, gloss)` is `f` and `t`. *(ADR 1719, ADR 1757)*

**std.gfx3d.49** — `Scene.wetness`, 0 dry to 1 soaked, is rain on what faces
up. With `w = wetness * n.y`, both held to 0 to 1 and `n` the pixel's unit
normal, the surface's color (in linear light under a grade) is multiplied by
`1 - 0.3 * w`, its shine becomes `shine + max(0.5 - shine, 0) * w` and its gloss
`gloss + max(g - gloss, 0) * w` with `g = 48 + (512 - 48) * w⁴`, before any
light is counted: a film of water at first, and standing water, which is
nearly a mirror and shows the sun as a small glint and not a wide sheet, as
`w` nears 1.
`gfx3d.soaked(wetness, n.y, shine, gloss)` is the three. Walls and what is
under a roof by its normal alone are not told apart: a program that wants a dry
porch sets `Scene.rain_cover` (std.gfx3d.85). *(ADR 1719, ADR 1756, ADR 1782)*

**std.gfx3d.50** — `renderer.add_environment(faces)` keeps six square
pictures of one size as the surroundings of a scene and returns their handle:
what is seen from the middle towards +x, -x, +y, -y, +z and -z, each the right
way up, the two for y with -z and +z at their top. With `Scene.environment`
naming them, what a shiny surface mirrors by `Light.mirror` (std.gfx3d.48) is
the surroundings towards `2 * (n.v) * n - v` in place of the ambient light at
the height `t`; the share `mirror * shine * f` is the same. A duller surface
mirrors a smaller copy: copy `(1 - g / 64)^2 * last`, with `g` the gloss held to
0 to 64, 0 the pictures as given, each next copy half as wide, and `last` the
last one at least four pixels wide (`gfx3d.mirror_level`); between two copies
it is their mix. The pictures' colors are screen colors, taken into linear
light under a grade (std.gfx3d.39). A handle that names no surroundings, or
removed ones, is `none`. Surroundings are not lit by anything and light
nothing but by being mirrored. *(ADR 1720)*

**std.gfx3d.29** — `renderer.timings()` is what the last frame drawn or
presented cost, or `none` before the first: `gpu_ms`, the passes `shadows_ms`,
`opaque_ms` and `see_through_ms`, `copy_ms` (getting the picture to the window
or into the program), `cpu_ms` (the program preparing it), `around_ms` (the
sides that `refresh_environment`, std.gfx3d.136, drew since the frame before,
which `gpu_ms` leaves out), and the `draws` and `triangles` the picture took,
without the shadow map's and without what the camera cannot see. A time is
`none` where the device cannot say: Metal gives no `opaque_ms` or `see_through_ms`, and the CPU
rasteriser gives `cpu_ms` alone, its whole drawing time. A tile-based GPU may
report a pass's share only roughly. Times are at the device's clock of the
moment, which a GPU with little to do lowers
([lighting costs](../design/gfx3d-lighting-costs.md)). `gpu_ms` runs from
when the GPU starts a frame to when it has finished it; with a frame under
way while the next is recorded (std.gfx3d.64) the GPU works on two frames at
once, and `gpu_ms` can be longer than the time from one frame to the next.
The first frames drawn with a set of effects take longer while their
pipelines are made (26 ms and 11 ms against 4.7 ms on an M2 in the lit world
of `tools/job3d/world.ail`); `renderer.prepare` makes them ahead
(std.gfx3d.63). *(ADR 1692)*

**std.gfx3d.30** — `renderer.update_texture(handle, img)` replaces a texture's
picture, on the GPU too, and keeps its anisotropy. `renderer.remove_texture(handle)`
frees it: instances that still name it are drawn as if they named none, for any
of `texture`, `normals` and `roughness`. A handle is not given out again, and a
removed one cannot be updated. On Vulkan a picture is copied to the GPU by the
next frame's own commands, and neither call waits for it. `add_texture` and
`update_texture` make the picture's smaller sizes in the call, some
milliseconds for one of 1024 by 1024 pixels: during play make them in a task
and use `add_prepared` or `update_prepared` (std.gfx3d.51). *(ADR 1692,
ADR 1890)*

**std.gfx3d.51** — `renderer.add_prepared(tex)` keeps a `gfx3d.Texture` and
returns its handle, and `renderer.update_prepared(handle, tex)` replaces one, as
`add_texture`, `add_layers`, `add_weights` and `update_texture` do for pictures,
but without making the smaller sizes: `gfx3d.texture(img)`, `gfx3d.layered(images)`
and `gfx3d.weight_texture(img)` make them, in a task if the program likes, so
that the frame that first shows the texture only copies it to the GPU. The
anisotropy is that of `tex`. Either fails with what `tex.fault()` says when the
texture is not well formed: a first picture of 1 to `TEXTURE_SIZE` pixels a
side, each size after it half as wide and tall (never below one pixel) with
four bytes a pixel, for layers three more such lists, and for a cube (`cube:
true`, its six sides) five more. Layers replace only
layers, and a removed handle cannot be updated. Rejected: an `add_texture`
that makes the sizes in a task of its own (a renderer that starts tasks hides
when a frame is whole), and a flag on `add_texture` saying the picture has its
sizes (an `image.Image` holds one size). *(ADR 1692)*

**std.gfx3d.52** — `renderer.set_detail(mesh, levels)` gives a mesh levels of
detail: each `gfx3d.Detail(from: d, mesh: m)` says that an item naming `mesh`
whose `at` is `d` or more from the camera's eye is drawn with the mesh `m`
instead, and with `mesh: none` not drawn. The farthest level that applies
wins; the distances rise from above 0, and every mesh named was added, else the
call fails. The item is the same in every other way (place, scale, color,
textures, pose), casts the shadow of the mesh it is drawn with, and is picked
by it; `renderer.timings()` counts what was drawn. The levels of the mesh that
stands in are not looked at. An empty list takes a mesh's levels away. A camera
that sees along parallel lines has no eye and draws every item as named. The
CPU, Vulkan and Metal pictures agree, since the mesh is chosen before any of
them draws. The distances are those at a scene `quality` of 1 and are
multiplied by `scene.quality` (std.gfx3d.89), so the levels of fixed things
follow the budget of `std.gfx3d.detail` (std.gfx3d.107). With
`set_detail(mesh, levels, zoom: z)`, `z` being the `Camera.zoom()` the
distances were chosen at, they are also multiplied by the camera's zoom over
`z`: through a lens twice as long a thing keeps its finer mesh twice as far.
Without `zoom` the camera's angle of view changes nothing. *(ADR 1815)*
Rejected: levels held by each `Instance` (thousands of items would
repeat them, and a renderer could not keep them beside the mesh), a renderer
that makes the coarser meshes itself (a later step: it needs a mesh simplifier),
and switching by the item's size on screen (it depends on the picture's size,
so two views of one scene would differ). *(ADR 1692)*

**std.gfx3d.31** — `renderer.add_texture(img, anisotropy: n)` reads a surface
seen at a low angle from up to `n` places along the way it is stretched, so it
stays sharp into the distance. `n` is 1 (the default: off) to 16; the GPU rounds
it down to a power of two and holds it to what the device allows. The renderers
agree closely but not to the bit. *(ADR 1692)*

**std.gfx3d.64** — Where a `Viewport` presents into a window of its own on
Linux or Windows (std.gfx3d.10), `show` returns once the frame is given to the
GPU, not once it is drawn, so the program builds the next frame while the GPU
draws this one. At most one frame is under way: the next `show` waits for it,
as does anything that changes or frees what it reads (a mesh or texture being
replaced or removed, another `render`, a resize, `close`). `renderer.timings()`
there is the last frame the GPU finished, one behind, and `none` after the first
`show`. `render`, `render_to` and copied frames still wait for their own
frame. On macOS a view's surface must not be shown before its frame is drawn,
so a frame is given to the GPU by one `show` and shown at the host's next
answer, one refresh later, when `tick` has waited for it; the first frame, and
any frame while no surface is on screen, is waited for as before. Replacing
or removing a mesh or texture there does not wait for that frame: the GPU keeps
what a frame under way draws with until it is done. That is one
refresh more between a `show` and its picture where the program's work and the
GPU's would have fitted one refresh together, and twice the frame rate where
they would not. The ops drawn over the view are then one frame newer than the
picture under them; `overlay_first` (std.gfx3d.54) keeps the two together.
`Viewport.set_ahead(false)`, or `AIL_3D_FRAMES=wait` in the
environment, makes every `show` wait for its frame instead. With
`AIL_3D_FRAMES=ahead2` (an experiment) the next `show` does not wait first: it
records its frame while the GPU draws the one before, into a second set of the
buffers the program writes, hands it over, and only then names the frame
before; a frame is then shown two answers after its `show` began, and a program
whose own work and whose GPU work each fit a refresh keeps the refresh rate
where their sum does not. *(ADR 1692)*

**std.gfx3d.35** — `view.resize(w, h)` makes the view `w` by `h` points from the
next `show`. That `show` first lets go of everything made for the old size (the
shared surfaces or mapping, on a Mac its IOSurfaces, the swapchain and overlay),
tells the host so (`{"v":1,"t":"viewoff","id":I,"keep":true}`), and then draws
at the new size. With `keep` the host leaves the old picture on screen until the
first of the new size takes its place; without it, as `close` sends the line, the
picture goes at once. A resized view does not change the window's size or move the
keyboard. While the host has not answered the last frame, `show` waits for its
answer. The file of copied frames (std.gfx.8) is removed when the host answers
buffer 1, not at the first `vsync`: a late redraw of the surface before can
report buffer 0 as well. *(ADR 1692, ADR 1895, ADR 1902)*

**std.gfx3d.36** — `view.set_scale(s)`, above 0 and at most 8, draws `s` pixels
for each point: `view.pixel_size()` is the size of the frames, and `w` and `h`
stay points, as do the canvas, its ops and its events. A view with a scale other
than 1 fills its canvas and leaves the window's size alone. Where the GPU
presents to a window of the program's own on Linux and the screen is denser than
the view's scale, what is drawn over the view is still drawn at the screen's
density, over the enlarged frame. Where frames are copied and the host has to
enlarge or shrink one, the Windows host smooths it; at the canvas's own size it
is copied pixel for pixel. *(ADR 1692)*

**std.gfx3d.37** — `view.close(mut renderer)` lets go of the view as
`std.gfx3d.35` does and draws nothing in its place, for a program that goes back
to other content. Return `lines()` afterwards. A later `show` opens the view
again. *(ADR 1692)*

**std.gfx3d.54** — With `view.overlay_first` set, the ops drawn over a frame
are that frame's. Where the GPU presents to a window the host makes
(std.gfx3d.10), the host draws the ops and the program blends them over its
frame, so without it the ops over a frame are those of the frame before: a
label placed with `camera.project` trails what it names when the camera moves.
With it, `show` only asks (`{"v":1,"t":"gpuask","id":I,"stamp":N}`), `node` adds
`N` to the ops as a clear `Shade` of no size, and the host answers with a
`vsync` whose `text` is `o G B` once it has drawn the ops stamped `N`; `tick`
takes that event and returns `none`, `view.overlay_ready()` is then true, and
the program calls `show` again with the same scene, which presents. It costs
one more turn through the program's `update` and `view` for each frame. On the
other routes `overlay_ready()` stays false and `show` presents at once: there
the host draws the ops over the frame itself. On macOS it also turns off the
frame given to the GPU ahead (std.gfx3d.64), which the host would draw under the
ops of the frame after. *(ADR 1721)*

**std.gfx3d.55** — `Instance.through`, 0 to 1 and 0 by default, is how much of
the light on the far side of a surface comes through it, as through a leaf.
Where the sun or a lamp is behind the surface (the pixel's unit normal `n`
points away from it by `c = -(n.l) > 0`, `l` being the direction to the light),
the light adds `through * c` times what it would add head on, as shadowed as
any of its light, and no highlight. A surface the light falls on is unchanged.
The normal is the pixel's own: a cut-out's (std.gfx3d.25) already faces the
viewer on both sides, so a leaf seen against the sun glows and one seen with
the sun is lit as before. The value is held in 256 steps
(`item.let_through()`). *(ADR 1722)*

**std.gfx3d.56** — `Scene.sky`, false by default, draws the scene's
`environment` (std.gfx3d.50) behind everything in place of `background`: each
pixel that no item covers shows the surroundings' sharpest copy along its own
line of sight, so the sky that is seen is the one shiny surfaces mirror. Under a
grade (std.gfx3d.39) its colors are taken as light and graded as a surface's
are; without one they show as they are. Fog (std.gfx3d.38) does not change it.
Without surroundings, or with a camera that sees along parallel lines, the
background color stays. `camera.sky_rays()` gives the lines of sight: through
`x`, `y` of the view, each from -1 (left, bottom) to 1, the first vector plus
`x` times the second plus `y` times the third. A GPU draws the sky as one item
more, a square at depth `SKY_DEPTH`, which `Timings.draws` counts; its mesh
takes one handle of the renderer at the first `add_environment`, on every
backend. A scene without a sky is drawn as before.
*(ADR 1723)*

**std.gfx3d.58** — `Light.lamp_shadows`, 0 by default, is how many of the
light's lamps cast shadows: at most `MAX_LAMP_SHADOWS` (4), at most the lamps
there are, and none without `Light.shadows`; `scene.lamp_shadows()` gives the
number. They are the lamps nearest the camera's eye, the nearest first
(`scene.lamps_in_order()`; without an eye, the first in the list), and the
other lamps light as before. Such a lamp lights a surface by the share of a
square of two texels around its place whose texels hold nothing nearer the
lamp, each of the 9 texels it may touch counted by how much of it the square
covers *(ADR 1915)*, in the lamp's six
squares of the shadow map, one for each side of a cube around it
(`cube_side`): 256 texels a side for one or two lamps and 170 for more, in the
map's last quarter (`lamp_face_side`, `lamp_face_at`). What casts into them is
what casts the sun's shadows (std.gfx3d.14, .25), from `LAMP_NEAR` (0.05) to
the lamp's reach. A surface is looked up two texels along its normal towards
the lamp's side (`lamp_shift`) and nearer the lamp by `lamp_bias`, against
stripes of its own shadow. With lamps' shadows the sun's map has the other
three quarters: `shadow_steps` (std.gfx3d.43) is at most 3, and one step is a
quarter of the map. The CPU and GPU renderers agree as for the sun's shadows.
On a software Vulkan driver a pixel at a lamp's shadow edge may differ by one
level between two frames of one scene when its shaders are changed for ones
without the effects it does not use.
A renderer may keep a lamp's squares from the frame before instead of drawing
them again, which gives the same picture. `scene.held_lamps(mut keep, placed,
drawable, lamps, meshes)` says for each casting lamp whether it may: the map
was drawn with as many meshes and casting lamps, the lamp is in the same
place of `lamps` with the same reach, and no item that casts or did cast was
placed anew by `Scene.place` (`Places.moved_from` has where each was), was
taken out (`Places.lost`), or changed whether it casts, is see-through or has
holes, within the lamp's reach, where it was or where it is. Items added, taken
out or listed in another order change nothing for the others: `Scene.place`
finds each again by its mesh, place, size and turns (`Places.came`), and places
only those it does not find *(ADR 1933)*; `keep.why` names what had a lamp drawn again.
Of a lamp drawn again only for such items, `keep.faces` has the sides to draw,
a bit each: the ones a changed item's ball reaches into (`lamp_sides`); the
other squares are kept.
Where the camera is and what it sees play no part: `keep.settled(lamps,
casting)` puts each lamp that still casts where it was among the casting ones,
whichever is nearest now. `Scene.plan_kept` with `lamps_held` gives a held
lamp no draws. Metal and Vulkan do this; `AIL_3D_LAMP_KEEP=0` draws every
lamp's squares every frame.
A side of a lamp draws only the items whose box may reach into it:
`placed.lamp_faces(n, at)` gives those sides of a lamp at `at` for item `n` as
bits, never fewer than the box touches. With `faces`, the sides to draw of
each lamp, `Scene.plan_kept` makes the draws so: `Run.faces` holds the sides
that draw a run, and alike items that reach into different sides are a run for
each side. With `split` false, as `AIL_3D_SQUARE_CULL=0` (std.gfx3d.96) has it,
every side draws them all. Neither changes a pixel. *(ADR 1725, ADR 1914)*

**std.gfx3d.59** — `PointLight.halo`, 0 by default, makes the air around a lamp
glow, for each of the first `MAX_POINT_LIGHTS` lamps and a camera with an eye.
Air a distance `d` from the lamp glows by
`1 / (d * d + c * c) - 1 / (reach * reach + c * c)`, where `c` is `HALO_CORE`
(0.05) times the lamp's reach: nothing at the reach and beyond. A pixel gains
the lamp's color times its strength times `halo` times
`halo_share(eye, towards, far, at, reach)`, which is that glow summed along
the pixel's line of sight from the eye as far as the solid surface it shows,
or the far end of sight where it shows none, times `c / pi`: about 1 for a
line through the lamp that meets nothing. So a halo is hidden by what stands
in front of the lamp and lies over what is behind it, the background and the
sky (std.gfx3d.56) too. A lamp whose strength times `halo` is under
`HALO_LEAST` (0.002) has none. The halos are worked out as the shafts of
light are (std.gfx3d.62): for one pixel in each `SHAFT_SHRINK` (4) by 4, on
the line through the middle of the four by four, kept with how far that line
goes; each pixel of the picture then takes the four of those around it, each
by how near it lies and by `shaft_fit` of the two distances, so a halo does
not run over the edge of something nearer. In that sum `c` is at least half
the width of those four pixels at the lamp's distance (`halo_share`'s
`spread`), with the share as much less at the lamp's middle: a far halo is as
bright in all and does not flicker as the camera moves. They are added to the
picture of the solid items after ambient occlusion (std.gfx3d.45) and before
the see-through items, which are laid over them, and before bloom
(std.gfx3d.46). `scene.halos()` says whether any shows. *(ADR 1729)*

**std.gfx3d.57** — Shiny things can mirror the scene itself.
`renderer.capture(scene, at, size: 128, near: 0.1)` draws the scene as it is
seen from `at`, six square pictures `size` pixels a side in the order
`add_environment` takes (std.gfx3d.50): each is the view of
`cube_camera(at, side, near)`, 90 degrees wide, turned left to right, with the
scene's own ambient occlusion and bloom left out. Nothing nearer `at` than
`near` is drawn, which leaves out a thing that stands there. It draws six
frames and reads them back, so it is for now and then, not for every frame.
`renderer.capture_side(scene, at, side, size: 128, near: 0.1)` is one of the
six, `side` from 0 to 5, so that a game can draw one a frame and hand the six
to `update_environment` after the last. A GPU keeps what it made for the
frames of one other size, so the game's own frames build nothing again after
a side.
`Scene.reflections`, a handle of `add_environment`, is what shiny surfaces
mirror in place of `environment`, at the copy their gloss asks for, while
`environment` stays what `Scene.sky` shows (std.gfx3d.56);
`scene.mirrored()` is the one of the two that is mirrored.
`renderer.update_environment(handle, faces)` replaces surroundings by six new
pictures and refuses a handle that is not surroundings. What is mirrored is
the scene as seen from `at`, wherever the surface is: right for a thing at
`at` and for what is far away, and shifted for a surface far from `at` that
mirrors something near. *(ADR 1724)*

**std.gfx3d.60** — `Light.bounce`, 0 by default, lets the scene's surroundings
light its surfaces: a surface gains, as ambient light, `bounce` times the
color of the blurriest copy (std.gfx3d.50) of `scene.mirrored()`
(std.gfx3d.57) towards its normal, taken as linear light under a grade
(std.gfx3d.39). So a surface takes the color of what it faces: the sky's from
supplied surroundings, and with pictures from `renderer.capture` the light
that the scene's own lit surfaces give back. Without surroundings, or at 0 or
below, nothing is added. The light is as seen from where the surroundings
were drawn, the same for every surface that faces the same way, and nothing
shades it but ambient occlusion (std.gfx3d.45). *(ADR 1730)*

**std.gfx3d.61** — `Occlusion.contact`, 0 by default, adds the contact shade:
a second ring of std.gfx3d.45 of radius `radius * CONTACT_SHARE` (a quarter)
and strength `contact`, whose shade is added to the first ring's before the
share of light kept is taken. So the line where a thing meets the ground
darkens within a quarter of `radius` while the wider shade stays soft. For
this ring what a place shows counts as solid for `radius` behind it, along the
pixel's line from the eye: each place seen is moved back along that line, by
at most `radius`, to where it is nearest the pixel's own place. So the shade
reaches the foot of a ball, whose underside the picture does not show. A
place's part of the sum is at most `1 / (radius * CONTACT_SHARE)` and is
multiplied once more by its `1 - far / radius²` factor, which keeps one near
place from making grain. It has
the first ring's limits: at most 48 pixels wide, fading out under 6. At 0 or
below the frame is drawn as with `radius` and `strength` alone, at no cost;
above 0 it doubles the samples of the occlusion pass. The strength and radius
are floats 20 and 21 of `scene.occlusion_block`. *(ADR 1731, ADR 1755)*

**std.gfx3d.62** — `Light.shafts`, 0 by default, lets the air show the sun's
light: shafts where the sun comes past what casts shadows, and haze in the
open. It needs `shadows` and a camera with an eye; `scene.shafts()` says
whether it applies. After the solid items and ambient occlusion
(std.gfx3d.45), and before the see-through items, the particles and bloom, the
light is worked out from the frame's depth on a picture `SHAFT_SHRINK` (4)
times smaller each way, rounded up. A texel `i`, `j` stands for the pixel
`4i + 2`, `4j + 2` (the last, past the edge). That pixel's sight line is asked
at `SHAFT_STEPS` (12) places, evenly spaced over its first
`light.shaft_reach()` world units or as far as the surface it meets, whether
the sun reaches the place: one texel of the shadow map (std.gfx3d.14, .43),
with no softening. The first place lies `shaft_start(i, j)` of a step along,
one of sixteen values over any 4 by 4 texels. The texel holds the share of
places reached, times the length asked as a share of the reach, times
`shaft_glare`, which is 0.25 across and away from the sun and rises to 1
straight towards it; `light.shaft_light` is that times the sun's color,
`diffuse` and `shafts`. `shaft_reach()` is `shadow_reach`, or `SHAFT_REACH`
(60) without one.

**std.gfx3d.63** — `renderer.prepare(scene, w, h)` makes at once what the
first `w` by `h` frames of `scene` would make on a GPU: the frame's target,
the passes over the frame that its effects need (std.gfx3d.45, .46, .59, .62,
.70, .76, .77, .79, .80), the shadow map's shaders and those for the set of
effects it uses, so that a game makes them while it loads and no frame waits
for them. The items count by their kinds, not their number or places: a scene
with cut-outs, patches, materials, veils, a posed mesh or particles in play is
prepared with one of each. The software renderer
has nothing to make. A GPU builds its shaders for each set of effects, and
those of one set draw every frame that uses no other effect, the same picture.
So `prepare` also makes one set with all the effects it was told of so far,
over all calls and scenes, for the kinds of item it was told of: a frame of a
set nobody named, with effects and items that each were in some scene, is drawn
with that and waits for nothing. A frame with an effect or a kind of item that
was in none waits once, for its own shaders. Without any `prepare` nothing
is lost but time: a GPU keeps
one set with every effect from the first frame with lamps or shadows, draws
the first frames of a new set with that, and makes those of
the set's own that its items need a shader a frame. `renderer.pipelines_made()` gives how many
pipelines the GPU's driver was asked for so far and the milliseconds they
took added up (0 on the CPU), so a program sees whether a frame waited for
one; `prepare` makes several at once, and on Vulkan waits less than that sum;
`renderer.prepare_all(scenes, w, h)` is `prepare` for each of `scenes`, but
with the shaders of all their sets made at once, so a game that hands over
its sets together waits less; the pipelines and the pictures are the same;
with `any_effect: true` it takes every effect there is for named, so that no
set of effects waits in play, at the price of longer loading;
the passes that enlarge and sharpen the finished frame (std.gfx3d.99) are made
by `prepare` when a scene's look sharpens or after `set_upscale` with more
than 1, by `prepare_all` always on Vulkan, and by both on Metal without
MetalFX;
with `AIL_3D_LATE_WARN=1`, a frame after the first `prepare` that had to make
one names its effects on standard error, once for each set of them;
on Vulkan `AIL_3D_COLD=N` changes the shaders' bytes and nothing else, so that
the driver's store of built shaders misses as on a first run. *(ADR 1733)*

**std.gfx3d.66** — `Instance.patches`, 0 by default and at most 1, also
shades the item's `texture` in patches `PATCH_SPAN` (8) times its size, so
that ground a picture repeats over is not the same everywhere and keeps
detail where the picture itself has shrunk to one color. Each of the red,
green and blue the texture gives a pixel is multiplied by
`1 + patches * (wide / mean - 1)` and kept between 0 and 1
(`patch_tint`), where `wide` is the same texture read at the pixel's place
divided by `PATCH_SPAN`, with the copy and the anisotropy that place asks for
(std.gfx3d.17, .31), and `mean` is the texture's smallest copy, taken as no
less than 1 / 255. The renderers take `patches` in 255 steps
(`Instance.patched`). An item with no `texture`, or with `layers`
(std.gfx3d.34), has none. *(ADR 1738)*

**std.gfx3d.67** — `crown(wide, tall, cards, leaf, seed = 1)` is the mesh of a
tree's crown: `cards` squares `leaf` on a side, each showing on both sides and
carrying a texture's whole picture, with their middles spread through a ball
`wide` across and `tall` high centred on the origin, from 0.45 of the way out
to its surface, each facing a direction of its own. The normal at a corner
points from the origin out through that corner, as on a round ball, so the
crown is lit as one body: bright towards the light and dark away from it,
whichever way a card faces. The same arguments give the same mesh on every
machine. *(ADR 1739)*

**std.gfx3d.68** — An item whose `veil` is a number is drawn soft and
see-through, as smoke, snow, glass or a glow is, by the `Veil` at that place
in `Scene.veils` (a plain `Veil()` where the list has none there; the list
holds at most `MAX_VEILS`, 6). It is see-through whatever its `alpha`
(std.gfx3d.11): drawn after the opaque items in the same order, hidden by
nearer opaque surfaces, hiding nothing and casting no shadow. Both its sides
show, each lit as the side facing the eye. Its share of a pixel is `alpha`,
held to 0 to 1, times its `texture`'s alpha there (std.gfx3d.17, 1 with no
texture), times each of these fades that its veil sets above 0
(`veil_share`):

- `meet`: `gap / meet` held to 0 to 1, where `gap` is how much farther along
  the sight the opaque surface behind the pixel lies, so that the item fades
  out where it comes up to a surface in place of ending in a line;
- `near`: `dist * 2 / near - 1` held to 0 to 1, where `dist` is the distance
  from the eye: gone within half of `near`, whole from `near` on;
- `far`: `(far - dist) * 5 / far` held to 0 to 1: whole up to four fifths of
  `far`, gone at `far`.

The pixel becomes the item's color times the share plus what was there times
`1 - share`, or with the veil's `add` what was there plus the color times the
share. The color is lit, graded and fogged as any item's; one that is added
fades in fog towards no color. `cutoff`, `layers` and `shader` are not used.
The depth a GPU compares with is the one at the pixel's middle, and with a
camera whose matrix cannot be turned back (`Camera.depth_curve` gives zeros)
`meet` does nothing. *(ADR 1740)*

**std.gfx3d.69** — Water is an item with a veil (std.gfx3d.68) whose `deep` or
`waves` is set. With `deep` above 0 the veil's share is first
`1 - exp(-gap / deep) * (1 - glance)`, in place of 1, where `gap` is as for
`meet`, not below 0, and `glance` is `(1 - c)^5` with `c` the cosine between
the surface's normal and the direction to the eye, held to 0 to 1
(`glance`, `veil_share`): what lies behind shows through 37 of 100 at `deep`
behind the surface seen squarely, less the deeper it lies, and not at all
along the surface, where water is a mirror. The item's own `color`, `shine`
and `gloss` are the water's (std.gfx3d.48, .50 and .57 give what it
mirrors). With `waves` other than 0 the normal is turned by ripples before
any light is worked out: it becomes the unit vector of
`n - waves * (sx, 0, sz)` (`rippled`), where `(sx, sz)` is the sum over the
four `RIPPLES` (direction `(dx, dz)`, `crests`, `rate`, `part`) of
`cos((x * dx + z * dz) * crests * 6.2832 / span + time * speed * rate) * part
* (dx, dz)` at the pixel's place `(x, z)` in the world (`ripple`), `time`
being `Scene.time` and `span` at least 0.001. The ripples are meant for a
surface that lies flat. *(ADR 1741)*

**std.gfx3d.120** — Water (std.gfx3d.69) has three more ways, each a field of
its `Veil` and off by default; `Scene.watery` says whether a scene uses one,
and only then do the veils' shaders hold their code (`EXTRA_WATER`).

- `mirror`, in a scene with a `mirror_frame` whose surfaces mirror the sky: the
  water mirrors what is seen around it as std.gfx3d.84 has it, with these
  differences. Its share is 1 whatever its gloss. The mirrored line is
  followed through the depths of the opaque items of this frame, by this
  frame's camera, and only the color is the frame before's, read where the
  place found was in that frame; nothing is found when it was not in it. It
  asks at `WATER_STEPS` (24) places, or on a line shorter than that in the
  picture at `WATER_SPACING` (90) for each picture's height of its length,
  rounded up, `WATER_FEWEST` (4) at least; at the same ones in every pixel
  (`start` is a half) and none after the first that counts. It reads the color smoothed between the four nearest pixels, and its
  share fades from 1 to 0 where the line goes by behind something, from half of
  `thick + 0.03 * far` to all of it, and where the water is looked down at, from
  `WATER_LEVEL` (0.45) to `WATER_DOWN` (0.6) in the cosine between its normal and
  the direction to the eye; beyond that nothing is asked. With
  `waves` the mirrored direction's height is taken without its sign, so that
  the water does not mirror its bed.
  With `MirrorFrame.solids` false, the cheap way, only such water mirrors the
  frame: solid surfaces look as they do with no `mirror_frame` and keep those
  shaders (`EXTRA_FRAME` is not asked for). A floor that should mirror the
  room, or wet ground, needs `solids`, which is the default.
- `foam`, a depth: white foam (`FOAM_WHITE`) covers the share `foam_share` of
  the pixel, `out` being the water's depth straight down (`gap` of
  std.gfx3d.69 times the height of the direction to the eye) over `foam`,
  held to 0 to 1. The share is the larger of an edge and of threads, times
  `1 - smooth_step(0.6, 1, out)` and `FOAM_THICK` (0.75). Both come from two
  smooth patterns of the kind std.gfx3d.82 uses, `FOAM_FINE` (3) and 1.4 times
  that squares a unit, that drift past each other with `Scene.time`. With
  `high` their mean and `apart` the distance between them, the edge is
  `1 - smooth_step(0, 0.2, out + (0.5 - high) / 2)` times
  `1 - 0.7 smooth_step(0, 0.4, apart)`: white in patches, with holes. The
  threads run where the two are alike, `FOAM_THREAD (1 - out)²` wide in
  `apart`, times `0.8 (1 - out) smooth_step(0.3, 0.7, high)`, so they break up
  and thin out towards deep water;
  far away they are drawn wider and as much fainter. Foam takes the place of
  the water's color, of its shine and of what `deep` lets through, before
  `meet`, `near` and `far`.
- `by_wind`: the ripples run with `Scene.wind`. They are the four of
  std.gfx3d.69 seen along the wind, all of them going downwind
  (`wind_ripple`), and `waves` is multiplied by the wind's strength over the
  ground times `Scene.gust` at the place (std.gfx3d.42). Without wind the
  water lies still.

*(ADR 1828)*

```ail rules=std.gfx3d.120
use std.gfx3d

fn main()
    mut scene := gfx3d.scene(gfx3d.camera(gfx3d.v3(0.0, 2.0, 8.0), gfx3d.v3(0.0, 0.0, 0.0), 60.0, 1.0), [], 0x90b0d0)
    scene.light.mirror = 1.0
    scene.mirror_frame = gfx3d.MirrorFrame()
    scene.wind = gfx3d.v3(0.8, 0.0, 0.0)
    scene.veils = [gfx3d.Veil(deep: 1.5, waves: 0.15, mirror: true, foam: 0.3, by_wind: true)]
    print(scene.watery())
```

**std.gfx3d.124** — `Scene.clouds` (`Clouds`), `none` by default, lets clouds
take some of the sun from the land. Over a point `p` the picture `picture`, a
texture of one picture, is read in its largest copy, smoothed and repeating,
at `(q.x, q.z) / size`, where `q` is where the line from `p` towards the sun
meets the height `height`, less the way the clouds have gone:
`Scene.wind * Scene.time * speed` plus `moved`. A sun lower than a sine of 0.1
counts as that high for this line's slope. With `e = (1 - cover) * (1 + soft) -
soft` the cloud there is `smooth_step(e, e + soft, red)` thick, and the sun's
light on the surface is multiplied by `1 - shadow` times that, after the
shadow map and also without one. `cover` (0.5) and `shadow` (0.5) are
taken as at most 1 and `soft` (0.45) as 0.001 to 1. A point at or above `height` keeps its sun.

`cloud_picture(seed: 1, side: 256)` makes such a picture: `side` by `side`,
16 to 2048, five sizes of lumps that go on across its edges, each grey as common
as the next, so that about the share `cover` of the land is shaded.

Nothing is taken when `shadow`, `cover` or `size` is not above 0, when the sun is
below the horizon (`Scene.clouded` is then false), or while the picture is
not there or is a texture of layers or surroundings. Lamps, the ambient light,
particles, shafts of light (std.gfx3d.62) and the drawn sky take no notice of
the clouds; `thick` draws them in the sky as well (std.gfx3d.141). Only shaders of such a scene hold the code (`EXTRA_CLOUDS`), and
the veils'. A wind that changes while `speed` is not 0 moves the clouds at
once by the time gone; a game with one adds up `moved` itself.
*(ADR 1832)*

```ail rules=std.gfx3d.124
use std.gfx3d
use std.gfx3d.render

fn main()
    mut r := render.software()
    mut scene := gfx3d.scene(gfx3d.camera(gfx3d.v3(0.0, 40.0, 90.0), gfx3d.v3(0.0, 0.0, 0.0), 55.0, 1.0), [], 0x90b0d0)
    scene.wind = gfx3d.v3(6.0, 0.0, 0.0)
    scene.clouds = gfx3d.Clouds(picture: r.add_texture(gfx3d.cloud_picture()), cover: 0.4)
    print(scene.clouded())
```

**std.gfx3d.125** — An `Instance` with `relief` above 0 has depth: the alpha of
its `normals` picture (std.gfx3d.23) says how high the surface lies, 255 at the
mesh's own surface and 0 at `relief` below it, in the world's units.
`gfx3d.with_heights(normals, heights)` makes such a picture, with the red of
`heights`, a picture of any size, as the alpha. A normal map whose alpha is 255
everywhere draws flat.

All the item's pictures are read where the line of sight meets the relief, and
as large as where it meets the mesh. The line goes on below the mesh in a
straight way, a surface seen flatter than a cosine `c` of 0.2 counting as 0.2.
It asks for the height at `floor(16.5 - 12 * c)` places evenly spaced down to
`relief` and at the top, in the size of copy for the pixel's larger step, and
the place is on the straight line between the last one above the surface and
the first one under it. With `d` the distance from the eye, the depth is
`relief * (1 - smooth_step(f * 2 / 3, f, d))`, where `f` is `relief_far` (15)
rounded up, 1 to 1000; from `f` on nothing is asked. `relief` counts up to 3.99.
That depth is multiplied by `smooth_step(1, 4, p)`, `p` being how many pixels
deep it is, for a pixel as large as the shorter of the two ways over the surface
to the next ones: stones of a pixel or two would shimmer.

Where the line passes less than half a pixel over a stone, that stone covers a
part of the pixel. At each place `k` from the third that is above the surface,
with the line higher there than one place back and no lower one place before
that (`h2`, `h1`, `h0` from the first of the three on, shares of the depth), the
line clears the stone by `h1 - (h2 - h0) * s / 8` at the place `k - 1 + s / 2`,
`s` being `(h2 - h0) / (h2 - 2 * h1 + h0)`. The stone covers
`0.5 - max(o, -0.5)`, `o` being that clearance in pixels; the one that covers most
counts. The item's color and normals pictures are mixed by that share with
themselves at that stone, and so much less of the relief's own shadow counts.

With `relief_shade` what stands out keeps the sun off what lies lower: from the
place met, four places on the way to the sun are asked, and the sun's light is
multiplied by `1 - min(6 * h, 1)`, `h` being how far, as a share of the depth,
the relief stands above the line at most. Lamps take no notice of it.

The mesh stays as it is: its outline is flat, and so are its depth, its shadow,
fog, occlusion and picking. An item that is a cut-out, see-through or a veil, or
that has `layers`, stays flat (`Instance.sunk` is false). A custom shader
(std.gfx3d.41) gets the moved `u` and `v`. Only shaders of a scene with such an
item hold the code (`EXTRA_RELIEF`).

A normal map in BC5 blocks has no alpha, so it draws flat. Nothing picks BC5 by
itself: a program names it, and one with heights stays plain or goes in BC7,
which keeps all four. *(ADR 1833)*

```ail rules=std.gfx3d.125
use std.gfx3d
use std.gfx3d.render
use std.image

fn main() ! image.ImageError
    mut r := render.software()
    wall := r.add_mesh(gfx3d.box(4.0, 2.0, 0.2))
    stones := gfx3d.with_heights(image.solid(2, 2, 0x8080ffff)?, image.solid(2, 2, 0x606060ff)?)
    item := gfx3d.Instance(mesh: wall, at: gfx3d.v3(0.0, 0.0, 0.0), color: 0x908878, normals: r.add_texture(stones), relief: 0.05, relief_shade: true)
    print("{item.sunk()} {stones.pixels[3]}")
```

**std.gfx3d.131** — A mark is a picture that lies on a solid surface: dirt, a
crack, a poster. `Stamp.cut(mesh, item)` gives the part of `item`'s mesh inside
a box as a mesh of its own. The box's middle is `at`, its picture is `wide` by
`tall`, and it is `deep` along `way`, half of that before and behind `at`, all
in the world's units. The picture's top is as near to +y as it goes, or -z when
`way` is within a cosine of 0.99 of straight up or down, and `turn` turns it
clockwise as seen. `left`, `top`, `right` and `bottom` choose the part of the
texture it shows. A triangle is kept where the cosine between its normal and
the way back is `steep` (0.3) or more, cut at the box's sides, and lifted by
`MARK_LIFT` (0.0005) along its normals. The result is in the mesh's own space:
an item with that mesh and `item`'s place, turn, `scale` and `sway` lies on it.
A mesh that bends, or a box with no size, gives a mesh with no triangles.

Such an item names a veil (std.gfx3d.68) with `laid`. It is drawn after the
opaque items and before what shades them (std.gfx3d.45) and lights the air, in
the order of `Scene.items` in place of farthest first (`Scene.is_laid`), and
casts no shadow. The veil's other fields work as they do. Its depths are those
of the camera matrix `laid_matrix(vp, eye)`: every depth, 0 to 1, less
`LAID_NEARER` (0.00000036) and less `LAID_ROUNDING` (0.00000024) times the
eye's distance from the world's middle over the place's distance along the
sight, so that no surface shows through its own mark.

`Marks` keeps marks made on things that stand still, `most` (64) of them:
`add(stamp, mesh, item)` cuts one and drops the oldest over that number, false
when nothing was in the box; `mesh()` is all of them as one mesh, to be given to
`Renderer.update_mesh` after an `add`; `item(mesh, texture, veil)` draws it.
A mark on an item with `relief` (std.gfx3d.125) lies at the mesh, over the
relief. An item with `shade` off (std.gfx3d.112) gets none: with ambient
occlusion a GPU draws it once more, over its mark. *(ADR 1839)*

```ail rules=std.gfx3d.131
use std.gfx3d

fn main()
    wall := gfx3d.box(4.0, 3.0, 0.2)
    item := gfx3d.Instance(mesh: 0, at: gfx3d.v3(0.0, 1.5, 0.0), color: 0x908878)
    mut marks := gfx3d.Marks(most: 100)
    stamp := gfx3d.Stamp(at: gfx3d.v3(0.5, 1.6, 0.1), way: gfx3d.v3(0.0, 0.0, -1.0), wide: 0.6, tall: 0.9)
    print("{marks.add(stamp, wall, item)} {marks.mesh().triangle_count()}")
```

**std.gfx3d.137** — Water (a veil with `deep`, std.gfx3d.69, that does not
`add`) shows what lies under it as light through water does when its veil has
`bend` above 0 or `under` (`Veil.looked_through`).

- `under`, a color, is what is left at `deep` of white light: each channel's
  `exp(-gap / deep)` of std.gfx3d.69 becomes `exp(-fade * gap / deep)`, `fade`
  being `-ln(c / 255)` with `c` the channel of `under`, not below 1 (`fades`,
  `tinted`). Without it every `fade` is 1.
- `bend`, 0 to 2, 1 as water does: the pixel shows the place that the bent
  light comes from. Light is `1 - WATER_BEND * bend` times as fast in the water,
  and its way turns by that at the pixel's normal, ripples included. The way's
  length is the one that ends as deep as the ground straight behind the pixel
  lies, or `BEND_DEEPEST` (4) times `deep` along the sight when that is less
  (`bent_way`). Places on it are looked up in the picture of the frame's opaque
  items: first its end, and when that lies behind a surface then `BEND_HALVES`
  (5) halvings between there and the water. The light comes from between the last
  two places, by how far each lies from the surface, when the later one lies
  behind it by less than `BEND_THICK` (4) times what is left of the way;
  otherwise from the last place before a surface. `gap` for the color is then
  the length of the way to there, and on to the surface when it was not met.
- What is seen is the picture as the opaque items, their marks, the shade of
  corners and the light in the air left it, mixed from the four nearest pixels,
  or the one pixel when one of the four lies before the water, so that a thing
  before the water does not smear into it. A place out of the picture is taken
  nearer (`bent_place`), so that the picture's edge does not show in the water.
- `meet`, `near`, `far` and `foam` work as they do, with the ground straight
  behind the pixel.

Another see-through item behind the water is not seen in such water, and what
the frame does not show, such as the far side of a post, is not either. The
frame is copied once when an item with such a veil is drawn
(`Scene.looked_through`), and not otherwise. *(ADR 1846)*

```ail rules=std.gfx3d.137
use std.gfx3d

fn main()
    sea := gfx3d.Veil(deep: 1.5, bend: 1.0, under: 0x3f9a96, waves: 0.1, span: 2.0)
    print("{sea.looked_through()} {sea.fades().x > sea.fades().y}")
```

**std.gfx3d.70** — With `Scene.smoothing` set, a renderer keeps the frame it
shows and the depths of its solid items, and the next frame of the same size
is smoothed with it after everything else of the frame, before the overlay.
With `Smoothing.shake` (the default) the items and particles of frame number
`n`, counted from 0 at the renderer's first smoothed frame and again from a
frame with `cut`, are drawn moved by `shake_at(n)` pixels to the right and up
(`Scene.shaken`): eight places in turn, each from -0.5 to under 0.5 of a
pixel, the numbers 1 to 8 written in twos and in threes and turned about the
point. Everything else of the frame (the sky, shadows, what reads the depths)
is worked out with the camera as given. For a pixel with depth `z` at its
middle `(x, y)`, the matrix `to_pixel * before * inverse(view_proj) *
to_clip`, of this frame's camera and the one `before`, both as given, gives
its place `(qx, qy)` and depth `qz` in the frame before (`smooth_block`,
`smooth_from`); `qz` is 1, no surface, when `z` is 1. The pixel changes only
when that place lies in the picture, in front of that camera, and one of the
nine pixels about it showed in the frame before the same surface
(`smooth_same`): none when `qz` is 1, otherwise one whose distance from that
camera differs from the expected one, of `qz`, by no more than a twentieth of
it and 0.02. Then each of red, green and blue becomes `now + (held - now) *
keep` (`smooth_mix`), where `held` is the frame before read at the place,
kept between the least and the most of the nine pixels around the pixel in
this frame. It is read by Catmull and Rom's curve, so that what is sharp stays
so: of the sixteen pixels around the place, two to each side, the twelve that
are no corner count, each by its column's share times its row's
(`smooth_shares`, of how far the place lies from the second's middle to the
third's), over what the twelve weigh (`smooth_whole`). `keep` is
`Smoothing.keep`, at most 0.98. `Smoothing.still_within`, 0 by default, when
above 0 takes it times `1 - moved / (still_within * h)`, at least 0, where
`moved` is how many pixels the place lies from the pixel's middle and `h` the
frame's height (`smooth_keep`). `Smoothing.beyond`, 0 by default, when above 0
takes it times `d / beyond - 1`, held between 0 and 1, where `d` is the
distance of `qz` from the camera before, and times 1 for the sky
(`smooth_far`). So what sweeps past, and what is near, is left as drawn, while
what is far or still is calmed. Every other pixel, the first frame, a frame of another size and a
frame with `cut` set are left as drawn. So a view that stands still comes,
with the shake, to what many samples a pixel would show, an edge or a line
thinner than a pixel included, and without it is not changed. Nothing follows
an item's own movement: where a surface comes into view the pixel is this
frame's, so a moving item leaves no trail, and a surface that moves within
itself (a patterned item sliding along its own plane) loses contrast at its
edges of color while it moves, the more the larger `keep`. Alpha is not
changed. A renderer drawing without smoothing leaves what it kept, and the
count of frames, alone. *(ADRs 1745, 1919)*

**std.gfx3d.71** — With `Occlusion.half` the shade of std.gfx3d.45 and .61 is
worked out for every second pixel each way and spread over the others. For a
`w` by `h` picture the shares are `(w + 1) / 2` by `(h + 1) / 2`: share
`(X, Y)` is that of the pixel `(2X, 2Y)`, with the ring turned as for the
pixel `occlusion_turn_half(X, Y)`: one of four turns a quarter apart, each
once in any 2 by 2 shares, so the four shares a pixel takes have them all and
the shade shows no grain. A pixel `(x, y)` with a surface at depth `d` then
takes the mean of four shares, those at `X0 = max(x - 1, 0) / 2` and
`min(X0 + 1, (w - 1) / 2)` and the same in y, each counted by
`shaft_fit(own, far)`, `1 / (0.02 * own + |own - far|)`, of the pixel's own
distance from the eye and that of the share's pixel (by `Camera.depth_curve`),
and not at all where that pixel shows no surface; a pixel with no surface, or
with no share that counts, is left as it is. The frame is multiplied by the
mean as at full size. The shade is slightly softer than at full size, keeps
to the surface it belongs to at an edge, and costs about a third of the
work. On Apple's chips a game should set it: at 2560 by 1440 on an M2 the
horizons (std.gfx3d.91) took 4.5 ms of GPU time at full size and 1.9 ms at
half, on an RTX 3070 0.7 ms and 0.3 ms. *(ADR 1750)*

**std.gfx3d.91** — With `Occlusion.horizon` the wide shade of std.gfx3d.45 is
found by horizons in place of the ring; `strength`, `radius`, the fade for a
small `radius` on the screen, the contact shade (std.gfx3d.61), the mean of 4
by 4 shares and `half` (std.gfx3d.71) are as they were, and as many depths are
read. Through a pixel with a surface at `p` and normal `n` run
`HORIZON_SLICES` (2) lines, the first at half of the pixel's `occlusion_turn`
and the others evenly up to half a turn from it. Each way along a line
`HORIZON_STEPS` (4) places are read, the place `j` at `horizon_step(j, reach,
start: s)` pixels, `max(reach * ((j + s) / 4)^2, HORIZON_LEAST)` (3), for the ring's reach in
pixels, where `s` is the pixel's `horizon_start`: one of 16 shares from 1/16
to 1, each once in any 4 by 4 pixels and in another order than the turns, so
that the mean of 4 by 4 shares has asked at 64 distances and the shade of a
small thing is a soft pool, not rings at four distances.
In the plane of the line and the line of sight, angles count from the
direction to the eye; `lean` is the angle of `n`'s part in that plane, of
length `weight`. A side's horizon starts at the surface's own plane,
`cos(lean + 90°)` one way and `cos(lean - 90°)` the other, and a place at
distance `far` from `p` raises it to `low + (c - low) * near`, where `c` is
the cosine of its angle and `near` is `clamp((radius - far) / (HORIZON_FALL *
radius), 0, 1)`: a place further than `radius` raises nothing. A line's open
light is `horizon_open(weight, lean, top_fore, top_back)`: with each top's
angle `h` kept within 90° of `lean`, `weight / 4` times the sum over both of
`cos(lean) + 2 h sin(lean) - cos(2 h - lean)`. With nothing raised that is
`horizon_whole(weight, lean)`, `weight * (cos(lean) + lean * sin(lean))`. The
pixel's shade is `max(1 - sum of open / sum of whole, 0) * strength`, so a
flat open surface has none whichever way it faces. Against the ring, a face
with shallow steps beside it, as a neck under a chin, keeps its light, and a
crease keeps its shade. So the ring suits wide scenes seen from afar, and
`horizon` faces and anything close. *(ADR 1802)*

```ail rules=std.gfx3d.91
use std.gfx3d

fn main()
    how := gfx3d.Occlusion(radius: 0.5, horizon: true)
    print(how.horizon)
    # Nothing above a surface that faces the eye, then a wall on one side.
    print(gfx3d.horizon_open(1.0, 0.0, 0.0, 0.0))
    print(gfx3d.horizon_open(1.0, 0.0, 1.0, 0.0))
    print(gfx3d.horizon_whole(1.0, 0.0))
    print([gfx3d.horizon_step(j, 32.0) for j in 0..gfx3d.HORIZON_STEPS])
```

**std.gfx3d.112** — An item with `Instance.shade` false takes no shade of
the corners (std.gfx3d.45, .61, .71, .91) and no contact shadow of the sun
(std.gfx3d.90): its pixels are as in a frame with no `occlusion` and no
`Light.contact`, and every other pixel is as with `shade` true, so the item
still darkens the ground it stands on and throws its contact shadow. For the
contact shadows a GPU's record of the item holds the ambient light and the
glow together, never under -0.5, as -1 less that sum; a shader finds the
light back as `max(v, -1 - v)` and walks for no contact shadow where `v` is
-1 or under. It is for a thing lit from inside, as a
lampshade, and for cards of hair or leaves, which that shade would grey or
speckle. The item is drawn with the solid items, after those that take the
shade (`Scene.draw_order`; of two solid items at exactly one depth the one
that takes the shade then shows), so every depth a later step reads has it
(the see-through items, the frame mirrored in the next, depth of field, a
scaler). `Instance.unshaded()` says whether an item is such a one: solid or a
cut-out, since a see-through item never takes that shade. The CPU's renderer
leaves alone the pixels where such an item is nearer than what was drawn
before it. A GPU draws the item once more after the shade is laid over the
frame and before the light of the air (std.gfx3d.62) and the lamps' halos,
with the pipeline it was drawn with, where it is in sight, writing no new
surface: Metal where its depth is at most the frame's; Vulkan with the depths
asked `UNSHADED_NEARER` (0.00000024, four of the smallest steps of a depth
near 1) nearer, so that the same test passes again. At the edge of the item a
pixel is mixed from its samples as before: the item's part unshaded, the
rest shaded. A scene with no such item is drawn as before, with no more
work. *(ADR 1818)*

**std.gfx3d.72** — `sky_faces(sky, size = 128)` is the six pictures of a sky
worked out from the air, in the order `environment` takes them (std.gfx3d.50),
so the drawn sky (std.gfx3d.56), mirrors, sky light and bounced light take it
like any surroundings; a renderer has no part in it. `Sky` has `sun` (the
direction to the sun), `haze` (1 by default, a clear day), `clouds` (the share
of the sky covered, 0 by default), `lumps` (3), `seed` (1) and `bright` (1).
`sky_light(sky, towards)` is the light of the clear sky towards a unit
direction, in linear light: sunlight scattered once, summed over twelve even
steps of the sight line from 2 m above a ground of radius 6,360 km to the top
of the air at 6,420 km. The air scatters 0.0058, 0.0135 and 0.0331 a
kilometre of red, green and blue at the ground and thins by `e` every 8 km,
by `3 / (16 pi) * (1 + mu * mu)` of the angle to the sun; the haze scatters
`0.021 * haze` and takes 1.1 times that, thins every 1.2 km, and scatters
forwards (Henyey-Greenstein, `g` 0.76). Each step is lit by the sun, 20 units
of white, through the air above it (six steps) and not at all where the
ground is in the way; on the way to the eye the air counts at 0.4 of its
thickness, standing in for light scattered more than once. A direction below
the horizon gives `n` times the horizon's light under it plus `0.25 * (1 -
n)` times the horizon's light straight away from the sun, with `n = exp(12 *
towards.y)`. `sky_sun(sky)` is the sunlight left at the ground: white at
noon, red when low, nothing once the ground hides the sun. `sky_cloud(sky, x,
y)`, 0 to 1, is how thick the clouds are over a place of their flat layer:
four sizes of smooth noise, of which about the share `clouds` is above
nothing; the same `seed` gives the same clouds. A sight line with `towards.y`
above 0.01 meets the layer at `towards.x` and `.z` times `lumps / (towards.y
+ 0.12)`; the cloud there is lit by the sun, less where more cloud lies
towards it, and by the sky overhead, and fades into the air near the horizon.
The sun is a soft disc about 2 degrees across, hidden by cloud. A picture's
values are `1 - exp(-light * bright)` coded with a gamma of 2.2. The pictures
for one `Sky` are the same on every host. *(ADR 1746)*

**std.gfx3d.76** — `Scene.look`, `none` by default, grades the colors of the
finished frame: after bloom (std.gfx3d.46) and smoothing (std.gfx3d.70), and
before a window's overlay, which is not graded. `Look` has `tint` (0xffffff),
`saturation` (1), `contrast` (1) and `vignette` (0), and `sharpen`
(std.gfx3d.99). Each pixel's red, green
and blue, as screen values from 0 to 1, are multiplied by the tint's; with
`grey = 0.2126 r + 0.7152 g + 0.0722 b` of those, each becomes `grey + (c -
grey) * saturation`, then `(c - 0.5) * contrast + 0.5`, then is multiplied by
`1 - vignette * (dx * dx + dy * dy) / 2`, where `dx` and `dy` run from -1 to
1 across the frame from the pixel's middle, and is held between 0 and 1
(`looked`). Alpha is not changed. A look with the default values does
nothing and costs nothing (`Scene.look_block` is `none`); `capture` draws
without the look. *(ADR 1751)*

Two more, both 0 by default. `Look.split` leans shade to blue and light to
warm: after the saturation, red is multiplied by `1 + split * (2 * grey - 1)`
and blue by `1 - split * (2 * grey - 1)`, so a middle grey keeps its color.
`Look.fringe` parts the colors towards the corners as a plain lens does: with
`off = fringe * h * (dx * dx + dy * dy) / 2` pixels for a frame `h` high, blue
is read from the place `(dx, dy) * off` nearer the middle and red from half
as far (`look_place`). `Look.shadows_tint` and `Look.highlights_tint`, both
white by default, are split toning: after `split`, each channel is multiplied
by `low + (high - low) * grey`, `low` and `high` that channel of the two tints
from 0 to 1. *(ADR 1751)*

`Look.keep_hue`, false by default, keeps the three colors in proportion under
`contrast`: in place of `(c - 0.5) * contrast + 0.5` each is multiplied by
`(line + sqrt(line * line + soft)) / 2 / max(grey, 0.0001)`, where `line` is
`(grey - 0.5) * contrast + 0.5`, `soft` is `0.3 * max(contrast - 1, 0) * grey *
max(1 - grey, 0)` and `grey` is as above. So what is dark nears black without
being cut off there.
Pushed each for itself, the colors of what lies in shade shift in hue, skin,
wood and brick towards orange. *(ADR 1928)*

**std.gfx3d.77** — `Grade.adapt`, `none` by default, lets the exposure follow
how bright the frames come out. `Adapt` has `aim` (0.2), `least` (0.25),
`most` (4), `speed` (0.05) and `cut` (false). A renderer keeps an eye, 1 at
first. A frame of a scene that adapts is drawn with `Grade.exposure` times
the eye, or times 1 with `cut`. The frame is then measured, after smoothing
(std.gfx3d.70) and before the look (std.gfx3d.76): `metered` is the mean
over `METER`, 16, by 16 pixels, the pixel of place `(i, j)` being `((i + 0.5)
* w / 16, (j + 0.5) * h / 16)` rounded down, of `0.2126 r + 0.7152 g + 0.0722
b` with each screen value decoded by a gamma of 2.2. The eye becomes
`eye_next`: the eye the frame was drawn with times `(aim / seen)` to the
power `speed`, or `aim / seen` itself with `cut`, where `seen` is the
measure and at least 0.001, held between `least` and `most`. A frame takes
the eye left by the frame before it; a window that does not wait for the GPU
(std.gfx3d.64) may take the one before that. Frames of scenes that do not
adapt, and `capture`, neither use nor move the eye. *(ADR 1747)*

**std.gfx3d.79** — `Scene.focus`, `none` by default, blurs what lies behind
a distance, as a lens set on something near does. `Focus` has `distance`
(4), `range` (8) and `blur` (0.012). A pixel's share is `focus_share`: `(d -
distance) / range` held between 0 and 1, where `d` is how far the solid
surface it shows lies from the camera along its direction, and 1 where it
shows none (the sky). See-through items have no depth of their own: they
blur as the solid surface behind them does. A pixel whose share is 0 is not
changed, to the bit. Any other becomes the weighted mean of itself, counted
1, and of the 16 pixels at `occlusion_ring()` times `share * R` pixels from
its middle, each counted by its own share, where `R` is `blur` times the
frame's height and at most `FOCUS_MOST`, 24; places past the frame's edge
are the edge's. A pixel whose `share * R` is `FOCUS_FILL`, 4, or more then
becomes the mean of itself and its 8 neighbours as those means left them, each
counted by its share, which closes the gaps between the 16 places: without it
they show as a woven pattern. So what is sharp gives nothing to the blur beside it. Alpha
is not changed. The blur comes after bloom (std.gfx3d.46) and before
smoothing (std.gfx3d.70), eye adapting and the look. With `blur` or `range`
at 0 or less, or a camera with no perspective, there is no blur
(`Scene.focus_block` is `none`), and a scene without one is drawn as before
at no cost; `capture` draws without it. The renderers agree as closely as
their frames do before the blur. *(ADR 1758)*

**std.gfx3d.80** — `Scene.motion`, `none` by default, draws what the
camera's own move carries across the frame as a short streak. `Motion` has
`amount` (0.5), `most` (0.03) and `cut` (false). A renderer keeps the camera
matrix of the last frame it drew with `motion`. A pixel's streak is
`motion_step`: `amount` times the way from its middle to where that camera
showed the point it shows now, by its solid surface's depth (the sky's is
the far plane's), no longer than `most` times the frame's height and at most
`MOTION_MOST`, 48, pixels, and nothing for a point behind that camera. A
pixel whose streak is under one pixel long is not changed, to the bit. Any
other becomes the weighted mean of itself, counted 1, and of `MOTION_TAPS`,
8, pixels along the streak through its middle, at `(k + 0.5) / 8 - 0.5` of
it for `k` from 0 to 7, each counted by its own streak's length over this
one's, at most 1; places past the frame's edge are the edge's. So what
hardly moves gives next to nothing to the streaks beside it. Alpha is not
changed. Items that move by themselves are not followed: an item has no
place of the frame before. The streaks come after smoothing (std.gfx3d.70),
whose kept frame has none, and before eye adapting and the look. The first
frame, a frame with `cut`, one with `amount` or `most` at 0 or less and one
whose camera matrix is the last frame's are drawn as without
(`Scene.motion_block` is `none`), at no cost but keeping the matrix; a scene
without `motion` is drawn as before and leaves the matrix kept be, and
`capture` draws without it. The renderers agree as closely as their frames
do before the streaks, to one of the 8 pixels falling a pixel aside.
*(ADR 1759)*

Each pixel then gains the sun's color times `diffuse`, `shafts` and the mean
of the 5 by 5 texels around it. Along each axis the pixel lies `u = (x + 0.5)
/ 4 - 1` texels in; the five start one before `floor(u)` and count `1 - f`, 1,
1, 1 and `f`, where `f` is `u`'s fraction, so every pixel takes four texels'
worth each way and the sixteen starts even out. Each texel counts besides by
`shaft_fit(far, near)`, `1 / (0.02 * far + |far - near|)`, of the pixel's own
distance from the eye and the texel's, so the air's light before the sky does
not run over the edge of something near. Texels past the picture's edge are
the edge's. The light is added to what the pixel shows, after its grade and
fog. Lamps' shadows take no part, and a see-through item is drawn over the
light, not lit by the air before it. `scene.shaft_pass(w, h)` and
`shaft_block(scene, lm)` are what a renderer works from. The renderers agree
as closely as for ambient occlusion. *(ADR 1732)*

**std.gfx3d.65** — `view.set_upscale(f)`, from 1 to 4 and 1 by default, draws
the scene with `f` times fewer pixels each way from the next `show` and
enlarges it to the view's size: `view.drawn_size()` is `pixel_size()` over
`f`, rounded, at least 1 by 1, and `pixel_size()` does not change. Another
factor is an error. The canvas's ops are drawn by the host at the window's
own sharpness whatever the factor. Where `renderer.can_upscale()` (Metal on
macOS 13 or later with an Apple GPU, by MetalFX's spatial scaler) the GPU
enlarges the frame, which keeps edges sharper than stretching; elsewhere the
host stretches the small frame over the canvas. A view the program presents
to a window of its own (std.gfx3d.9) is enlarged by the GPU's own passes
(std.gfx3d.99). A picture read with `render` or `render_to` has the size asked
for and is never enlarged. `AIL_3D_METALFX=0` has Metal enlarge with its own
passes (std.gfx3d.99) in place of MetalFX, for comparison. A new factor makes
again only surfaces of the scene's own size: those of a view that copies its
frames, and shared ones where the renderer cannot enlarge. *(ADR 1737, ADR 1810,
ADR 1905)*

**std.gfx3d.99** — Enlarging and sharpening the finished frame, each one pass
over it, with no data from other frames. `soft.enlarged(px, sw, sh, w, h)`
gives each pixel of the larger picture from 12 pixels around its place in the
small one (`gfx3d.enlarge_places`): the direction and the strength of the edge
there are found from their brightness, the 12 are weighted by a window that is
round on flat ground and long and thin along an edge, and the result is held
between the least and the most of the four nearest; alpha is the nearest
pixel's. `soft.sharpened(px, w, h, sharpen)` gives each pixel as
`(lobe * (up + left + right + down) + own) / (4 * lobe + 1)`, where `lobe`
(`soft.sharpen_lobe`) is the most negative weight that keeps every channel
between 0 and 1, never under `-SHARPEN_LIMIT` (0.1875), times `sharpen`; so
it sharpens less where contrast is already high. Alpha is not changed.
`Look.sharpen`, 0 by default and at most 1, sharpens the finished frame with
that pass on every renderer, after the look's other parts and before a
window's overlay; a look that only sharpens makes no grading pass. About
0.3 suits a frame that is not enlarged: near 1, thin things get light rims.
`scene.sharpen_now(enlarged)` is the look's `sharpen`, or `ENLARGE_SHARPEN`
(0.87) for a frame these passes enlarged when the look has none, else 0. A
frame that is neither enlarged nor sharpened has no pass and is not changed.
On Vulkan `renderer.can_upscale()` is true: `renderer.set_upscale(f)`, which a
view calls with its own factor, has `present` draw the scene `f` times smaller
each way than the window, enlarge it and sharpen it, and draw the window's
overlay last at the window's own size, so its words and shapes stay sharp.
On Metal the passes enlarge where MetalFX is not there, and a frame MetalFX
enlarged is sharpened only when the look asks. `renderer.render_enlarged(scene,
w, h, out_w, out_h)`, with `out_w >= w` and `out_h >= h`, is the scene drawn
`w` by `h`, enlarged to the larger size and sharpened, as a picture: by the
GPU's passes on Vulkan, by the plain forms elsewhere. The GPU's pictures agree
with the plain forms of the same small frame to within a few steps of 255. A
frame that is enlarged shows what was not drawn only as well as its edges tell
it: thin things narrower than a drawn pixel still flicker when they move. *(ADR
1810)*

**std.gfx3d.133** — A frame drawn smaller for a turn. `scene.shrink`, 1 by
default, asks that this frame alone be drawn that many times smaller each way
and enlarged, on top of `set_upscale` (std.gfx3d.99): by `render_shared`,
`present` and `render_enlarged`, not by `render` or `render_to`, which have no
larger picture to enlarge to. `renderer.prepare_shrinks(list)`, and
`view.prepare_shrinks` for a view, name at most three factors, each from 1 to
2; the frame uses 1 or the named factor nearest to `scene.shrink`, so with none
named it does nothing. The renderer keeps one set of frame-sized pictures for
each size, and `prepare` after naming them draws a frame at each, so that a
change in play makes nothing; after a window changes size the sets are made
again, at the first frame of each or at the next `prepare`. A change of size
starts smoothing over frames again. A mirrored frame (std.gfx3d.84) reads the
frame before at whatever size it was drawn. *(ADR 1841)*

**std.gfx3d.78** — `Mesh.solid`, empty by default, is a box that lies wholly
inside the solid part of the mesh, as its low x, y and z and then its high
ones: `mesh.hiding(low, high)` gives the mesh with that box, and
`mesh.hiding_all()` with the whole box around it, for a closed box such as a
wall or a crate. It is the program's word that nothing shows through the box
from any side. A GPU renderer may then leave out of the picture any item in
view that stands wholly behind such boxes, and the picture is the same as
with every item drawn. Only the picture's list is cut: a hidden item casts
its shadow as before. A box counts only for an item that is opaque
(`alpha` 1, no `cutoff`, no `veil`), has no `shader`, does not sway in the scene's wind
and whose mesh has no joints, and never where the view's near side cuts into
it or the eye is inside it. An item is left out only when the box around it
(std.gfx3d.11), with every corner in front of the eye, is behind solid boxes
over the whole rectangle it takes in the view, by more than a millionth of
the depth range. `Hider.hide(scene, mut seen, places, meshes)` is what a
renderer works from: it draws the 96 largest boxes in view into 256 by 144
cells of depth on the CPU, and after a frame in which under a third of the
items were hidden it rests for 60 frames and then tries one item in 8.
`renderer.set_hiding(false)` and `AIL_3D_HIDE=0` turn it off, and
`renderer.hidden()` gives how many items the last frame left out and how
many it looked at, and `renderer.hidden_items()` which: their numbers in
`scene.items`, in the order listed, for `detail`'s `seen: false`
(std.gfx3d.106). The list is empty while the hider rests, so an item not in
it may still be out of sight. The CPU rasteriser draws every item.
*(ADR 1752, ADR 1815)*

The list is of the frame before, so an item in it may be in sight now. A
program may do less for such an item: leave its chains and animation as they
are, or not load or choose a finer level. It must still list the item in
`scene.items`, and what casts its shadow: the renderer hides again with this
frame's view, while an item left out by the program would be missing from the
first frame it is seen in, and its shadow, which may fall in sight, from every
frame. The numbers are those of the `scene.items` that was drawn, so a program
that lists its items anew each frame keeps the number each thing had.

## Examples

```ail rules=std.gfx3d.1,std.gfx3d.2,std.gfx3d.3,std.gfx3d.4,std.gfx3d.6,std.gfx3d.7
use std.gfx3d
use std.gfx3d.render

fn main() ! render.RenderError
    mut r := render.software()
    cube := r.add_mesh(gfx3d.box(2.0, 2.0, 2.0))
    cam := gfx3d.camera(gfx3d.v3(0.0, 0.0, 5.0), gfx3d.v3(0.0, 0.0, 0.0), 60.0, 1.0)
    items := [gfx3d.Instance(mesh: cube, at: gfx3d.v3(0.0, 0.0, 0.0), color: 0xff0000)]
    scene := gfx3d.scene(cam, items, 0x102030)
    img := r.render(scene, 64, 64)?
    print(img.width)
    print(r.pick(scene, 32.0, 32.0, 64, 64) else -1)
```

```ail rules=std.gfx3d.11,std.gfx3d.12
use std.gfx3d

fn main()
    origin := gfx3d.v3(0.0, 0.0, 0.0)
    cam := gfx3d.camera(gfx3d.v3(0.0, 8.0, 6.0), origin, 50.0, 1.6)
    ring := gfx3d.Instance(mesh: 0, at: origin, color: 0xffcc00, alpha: 0.4)
    scene := gfx3d.scene(cam, [ring], 0)
    print(scene.draw_order().len())
    if label := cam.project(gfx3d.v3(1.0, 0.2, 0.0), 640, 400)
        if spot := cam.on_plane(label.x, label.y, 640, 400, 0.2)
            print((spot.x * 100.0).round())
```

```ail rules=std.gfx3d.13
use std.gfx3d

fn main()
    from := gfx3d.v3(-2.0, 0.0, 0.0)
    attack := gfx3d.tube(gfx3d.arc(from, gfx3d.v3(2.0, 0.0, 1.0), 1.5, 24), 0.05)
    print(attack.triangle_count())
```

```ail rules=std.gfx3d.14
use std.gfx3d

fn main()
    origin := gfx3d.v3(0.0, 0.0, 0.0)
    cam := gfx3d.camera(gfx3d.v3(0.0, 8.0, 6.0), origin, 50.0, 1.6)
    mut scene := gfx3d.scene(cam, [gfx3d.Instance(mesh: 0, at: origin, color: 0x808080)], 0)
    scene.light.shadows = true
    print(scene.light_matrix([gfx3d.box(4.0, 1.0, 4.0)]).m.len())
```

```ail rules=std.gfx3d.15,std.gfx3d.16
use std.gfx3d.model

fn main() ! model.ModelError
    m := model.obj("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n")?
    print(m.parts[0].mesh.triangle_count())
    _ := model.glb(bytes.from_list(List[u8]())) else err
        print(err.why)
        return
```

```ail rules=std.gfx3d.17,std.gfx3d.18
use std.gfx3d
use std.gfx3d.render
use std.image

fn main() ! render.RenderError
    mut r := render.software()
    picture := image.solid(8, 8, 0x3070c0ff) else err
        return render.RenderError(why: err.why)
    paint := r.add_texture(picture)
    cube := r.add_mesh(gfx3d.box(2.0, 2.0, 2.0))
    origin := gfx3d.v3(0.0, 0.0, 0.0)
    cam := gfx3d.camera(gfx3d.v3(0.0, 0.0, 5.0), origin, 60.0, 1.0)
    item := gfx3d.Instance(mesh: cube, at: origin, color: 0xffffff, texture: paint)
    img := r.render(gfx3d.scene(cam, [item], 0), 64, 64)?
    print(img.pixel(32, 32).to_hex())
```

```ail rules=std.gfx3d.19,std.gfx3d.20
use std.gfx3d
use std.gfx3d.render

fn main() ! render.RenderError
    mut r := render.software()
    bar := r.add_mesh(gfx3d.box(3.0, 0.4, 0.4))
    origin := gfx3d.v3(0.0, 0.0, 0.0)
    cam := gfx3d.orbit(origin, 5.0, 0.4, 0.3, 60.0, 1.0)
    item := gfx3d.Instance(mesh: bar, at: origin, color: 0x00ff00, roll: 1.2)
    r.update_mesh(bar, gfx3d.box(1.0, 1.0, 1.0))?
    img := r.render(gfx3d.scene(cam, [item], 0), 64, 64)?
    print(img.pixel(32, 32) != 255)
    r.remove_mesh(bar)?
```

```ail rules=std.gfx3d.23,std.gfx3d.24
use std.gfx3d
use std.gfx3d.render
use std.image

fn main() ! render.RenderError
    mut r := render.software()
    bumps := image.solid(4, 4, 0xda80daff) else err
        return render.RenderError(why: err.why)
    dull := image.solid(4, 4, 0x808080ff) else err
        return render.RenderError(why: err.why)
    floor := r.add_mesh(gfx3d.box(6.0, 0.2, 6.0))
    origin := gfx3d.v3(0.0, 0.0, 0.0)
    cam := gfx3d.camera(gfx3d.v3(0.0, 4.0, 4.0), origin, 50.0, 1.0)
    item := gfx3d.Instance(
        mesh: floor,
        at: origin,
        color: 0x808080,
        shine: 0.5,
        normals: r.add_texture(bumps),
        roughness: r.add_texture(dull),
    )
    img := r.render(gfx3d.scene(cam, [item], 0), 64, 64)?
    print(img.pixel(32, 32).to_hex())
```

```ail rules=std.gfx3d.25
use std.gfx3d
use std.gfx3d.render
use std.image

fn main() ! render.RenderError
    mut r := render.software()
    leaf := image.solid(8, 8, 0x30a03000) else err
        return render.RenderError(why: err.why)
    card := r.add_mesh(gfx3d.box(2.0, 2.0, 0.01))
    origin := gfx3d.v3(0.0, 0.0, 0.0)
    cam := gfx3d.camera(gfx3d.v3(0.0, 0.0, 5.0), origin, 60.0, 1.0)
    item := gfx3d.Instance(mesh: card, at: origin, color: 0xffffff, texture: r.add_texture(leaf), cutoff: 0.5)
    img := r.render(gfx3d.scene(cam, [item], 0x102030), 64, 64)?
    print(img.pixel(32, 32).to_hex())
```

```ail rules=std.gfx3d.26
use std.gfx3d
use std.gfx3d.model
use std.gfx3d.render

fn walk(mut r render.Renderer, m model.Model, seconds float) ! render.RenderError
    mut items := List[gfx3d.Instance]()
    clip := m.clip("walk") else -1
    pose := m.pose(clip, seconds)
    for part in m.parts
        items.push(gfx3d.Instance(
            mesh: r.add_mesh(part.mesh),
            at: gfx3d.v3(0.0, 0.0, 0.0),
            color: part.color,
            pose: pose,
        ))
    cam := gfx3d.camera(gfx3d.v3(0.0, 1.0, 4.0), gfx3d.v3(0.0, 1.0, 0.0), 50.0, 1.0)
    print(r.render(gfx3d.scene(cam, items, 0), 64, 64)?.width)

fn main() ! render.RenderError
    mut r := render.software()
    m := model.obj("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n") else return
    walk(mut r, m, 0.0)?
```

```ail rules=std.gfx3d.27
use std.gfx3d

fn main()
    mut light := gfx3d.default_light()
    light.shadows = true
    light.shadow_reach = 40.0
    land := gfx3d.Instance(mesh: 0, at: gfx3d.v3(0.0, 0.0, 0.0), color: 0x408040, casts: false)
    cam := gfx3d.camera(gfx3d.v3(0.0, 2.0, 5.0), land.at, 60.0, 1.0)
    scene := gfx3d.Scene(camera: cam, items: [land], light: light, background: 0)
    order := scene.draw_order()
    print(scene.plan(order, order).map.len())
```

```ail rules=std.gfx3d.28
use std.gfx3d

fn main()
    mut roof := gfx3d.box(2.0, 1.0, 2.0)
    for i in 0..roof.vertex_count()
        shade := if roof.positions[i * 3 + 1] > 0.0 then 1.0 else 0.6
        roof.colors.extend([shade, shade, shade])
    print(roof.colors.len() == roof.positions.len())
```

```ail rules=std.gfx3d.32
use std.gfx3d

fn main()
    mut light := gfx3d.default_light()
    light.sun_color = 0xffe0b0
    light.ambient_color = 0x8090c0
    print(light.sun_color > light.ambient_color)
```

```ail rules=std.gfx3d.33
use std.gfx3d

fn main()
    mut house := gfx3d.Instance(mesh: 0, at: gfx3d.v3(0.0, 0.0, 0.0), color: 0x605040)
    house.emissive = 3
    print(house.mapped())
```

```ail rules=std.gfx3d.34
use std.gfx3d
use std.gfx3d.render
use std.image

fn main()
    mut r := render.software()
    grass := image.solid(8, 8, 0x408030ff) else return
    path := image.solid(8, 8, 0xa08060ff) else return
    mut ground := gfx3d.Instance(mesh: 0, at: gfx3d.v3(0.0, 0.0, 0.0), color: 0xffffff)
    ground.layers = r.add_layers([grass, path])
    splat := image.solid(2, 2, 0xff000000) else return
    ground.weights = r.add_weights(splat)
    ground.tile = 16.0
    print(ground.layers != none)
```

```ail rules=std.gfx3d.41
use std.gfx3d
use std.gfx3d.render

fn lava(s gfx3d.Surface) gfx3d.Color
    glow := (s.u * 12.0 + s.time).sin() * 0.5 + 0.5
    gfx3d.Color(r: 1.0, g: 0.3 * glow, b: 0.0)

fn main() ! render.RenderError
    mut r := render.software()
    hot := r.add_shader(gfx3d.shader(lava))?
    origin := gfx3d.v3(0.0, 0.0, 0.0)
    floor := r.add_mesh(gfx3d.box(4.0, 0.2, 4.0))
    item := gfx3d.Instance(mesh: floor, at: origin, color: 0xffffff, shader: hot)
    print(item.shader != none)
```

```ail rules=std.gfx3d.40
use std.gfx3d

fn main()
    cam := gfx3d.camera(gfx3d.v3(0.0, 2.0, 10.0), gfx3d.v3(0.0, 0.0, 0.0), 60.0, 1.6)
    mut world := gfx3d.scene(cam, [], 0x102030)
    spark := gfx3d.Particle(at: gfx3d.v3(0.0, 1.0, 0.0), size: 0.2, color: 0xff8020)
    world.particles = [gfx3d.Particles(points: [spark], add: true)]
    _, groups := world.sparks()
    print(groups.len())
```

```ail rules=std.gfx3d.39
use std.gfx3d

fn main()
    cam := gfx3d.camera(gfx3d.v3(0.0, 2.0, 10.0), gfx3d.v3(0.0, 0.0, 0.0), 60.0, 1.6)
    mut world := gfx3d.scene(cam, [], 0x102030)
    world.grade = gfx3d.Grade(exposure: 1.2, tone: gfx3d.Tone.Filmic)
    print(world.needs_lamps())
```

```ail rules=std.gfx3d.38
use std.gfx3d

fn main()
    cam := gfx3d.camera(gfx3d.v3(0.0, 2.0, 10.0), gfx3d.v3(0.0, 0.0, 0.0), 60.0, 1.6)
    mut world := gfx3d.scene(cam, [], 0xb0c0d0)
    world.fog = gfx3d.Fog(color: 0xb0c0d0, density: 0.02, start: 30.0)
    print(world.needs_lamps())
```

```ail rules=std.gfx3d.21,std.gfx3d.22
use std.gfx3d
use std.gfx3d.render

fn main() ! render.RenderError
    mut r := render.software()
    floor := r.add_mesh(gfx3d.box(6.0, 0.2, 6.0))
    origin := gfx3d.v3(0.0, 0.0, 0.0)
    cam := gfx3d.camera(gfx3d.v3(0.0, 4.0, 4.0), origin, 50.0, 1.0)
    mut light := gfx3d.default_light()
    light.points = [gfx3d.PointLight(at: gfx3d.v3(0.0, 1.0, 0.0), color: 0xff4020)]
    item := gfx3d.Instance(mesh: floor, at: origin, color: 0x808080, shine: 0.5)
    scene := gfx3d.Scene(camera: cam, items: [item], light: light, background: 0)
    img := r.render(scene, 64, 64)?
    print(img.pixel(32, 32) != 255)
```

```ail rules=std.gfx3d.5
use std.gfx3d

fn main()
    ell := gfx3d.extrude([0.0, 0.0, 2.0, 0.0, 2.0, 1.0, 1.0, 1.0, 1.0, 2.0, 0.0, 2.0], 0.5)
    print(ell.triangle_count())
```

```ail norun rules=std.gfx3d.8,std.gfx3d.9
use std.app
use std.gfx3d
use std.gfx3d.render
use std.gfx3d.viewport

struct Spin
    view viewport.Viewport
    renderer render.Renderer
    cube int
    angle float

impl app.App for Spin
    fn update(mut self, ev app.Event)
        if dt := self.view.tick(ev)
            self.angle += dt
            cam := gfx3d.camera(gfx3d.v3(0.0, 2.0, 5.0), gfx3d.v3(0.0, 0.0, 0.0), 50.0, 1.6)
            item := gfx3d.Instance(mesh: self.cube, at: gfx3d.v3(0.0, 0.0, 0.0), color: 0x3070c0, turn: self.angle)
            self.view.show(mut self.renderer, gfx3d.scene(cam, [item], 0))

    fn view(self) app.Node
        self.view.node([])

    fn lines(mut self) List[str]
        self.view.lines()

fn main() ! app.AppError
    mut r := render.open()
    cube := r.add_mesh(gfx3d.box(1.0, 1.0, 1.0))
    mut a := Spin(view: viewport.new("v", 640, 400), renderer: r, cube: cube, angle: 0.0)
    app.run(mut a)?
```

```ail rules=std.gfx3d.29
use std.gfx3d
use std.gfx3d.render

fn main() ! render.RenderError
    mut r := render.software()
    cube := r.add_mesh(gfx3d.box(1.0, 1.0, 1.0))
    origin := gfx3d.v3(0.0, 0.0, 0.0)
    cam := gfx3d.camera(gfx3d.v3(0.0, 0.0, 5.0), origin, 60.0, 1.0)
    item := gfx3d.Instance(mesh: cube, at: origin, color: 0x3070c0)
    _ := r.render(gfx3d.scene(cam, [item], 0), 64, 64)?
    if t := r.timings()
        print("{t.draws} {t.triangles} {t.cpu_ms >= 0.0}")
```

```ail rules=std.gfx3d.30,std.gfx3d.31
use std.gfx3d.render
use std.image

fn main() ! render.RenderError
    mut r := render.software()
    ground := image.solid(64, 64, 0x3d6b2eff) else err
        return render.RenderError(why: err.why)
    mud := image.solid(64, 64, 0x6e4a24ff) else err
        return render.RenderError(why: err.why)
    path := r.add_texture(ground, anisotropy: 16)
    r.update_texture(path, mud)?
    r.remove_texture(path)?
```

```ail norun rules=std.gfx3d.35,std.gfx3d.36,std.gfx3d.37
use std.gfx3d.render
use std.gfx3d.viewport

fn main()
    mut r := render.open()
    mut view := viewport.new("map", 640, 480)
    view.set_scale(2.0)
    view.resize(800, 600)
    view.close(mut r)
    _ := view.lines()
```

```ail rules=std.gfx3d.42
use std.gfx3d

fn main()
    cam := gfx3d.camera(gfx3d.v3(0.0, 2.0, 6.0), gfx3d.v3(0.0, 1.0, 0.0), 50.0, 1.0)
    origin := gfx3d.v3(0.0, 0.0, 0.0)
    grass := gfx3d.Instance(mesh: 0, at: origin, color: 0x40a040, sway: 1.0)
    mut scene := gfx3d.scene(cam, [grass], 0x000000)
    scene.wind = gfx3d.v3(0.3, 0.0, 0.0)
    tip := scene.swayed(grass, gfx3d.v3(0.0, 1.0, 0.0))
    print(tip.x > 0.0)
```

```ail rules=std.gfx3d.43
use std.gfx3d

fn main()
    mut light := gfx3d.default_light()
    light.shadows = true
    light.shadow_reach = 200.0
    light.shadow_steps = 4
    land := gfx3d.Instance(mesh: 0, at: gfx3d.v3(0.0, 0.0, 0.0), color: 0x408040, casts: false)
    hut := gfx3d.Instance(mesh: 1, at: gfx3d.v3(3.0, 1.0, 0.0), color: 0x906030)
    cam := gfx3d.camera(gfx3d.v3(0.0, 2.0, 5.0), land.at, 60.0, 1.0)
    scene := gfx3d.Scene(camera: cam, items: [land, hut], light: light, background: 0)
    meshes := [gfx3d.box(500.0, 0.2, 500.0), gfx3d.box(2.0, 2.0, 2.0)]
    squares := scene.shadow_squares(scene.light_matrix(meshes), meshes)
    print("{scene.shadow_steps()} {squares.len()} {squares[0].side} {squares[0].scale}")
```

```ail rules=std.gfx3d.44
use std.gfx3d

fn main()
    mut light := gfx3d.default_light()
    light.ambient_color = 0x6090ff
    light.ground_color = 0x805030
    print(light.under().z > 0.0)
```

```ail rules=std.gfx3d.45
use std.gfx3d

fn main()
    ground := gfx3d.Instance(mesh: 0, at: gfx3d.v3(0.0, 0.0, 0.0), color: 0x808080)
    cam := gfx3d.camera(gfx3d.v3(0.0, 2.0, 5.0), ground.at, 60.0, 1.0)
    mut scene := gfx3d.scene(cam, [ground], 0x204060)
    print(scene.occlusion_block(640, 360) == none)
    scene.occlusion = gfx3d.Occlusion(radius: 0.8, strength: 1.5)
    if block := scene.occlusion_block(640, 360)
        print("{block.len()} {block[16]} {block[17]} {block[18]} {block[19]}")
```

```ail rules=std.gfx3d.46
use std.gfx3d

fn main()
    lamp := gfx3d.Instance(mesh: 0, at: gfx3d.v3(0.0, 2.0, 0.0), color: 0xffffff)
    cam := gfx3d.camera(gfx3d.v3(0.0, 2.0, 5.0), lamp.at, 60.0, 1.0)
    mut scene := gfx3d.scene(cam, [lamp], 0x081018)
    print(scene.bloom_block(1280, 720) == none)
    scene.bloom = gfx3d.Bloom(threshold: 0.7, strength: 0.8)
    if block := scene.bloom_block(1280, 720)
        print("{block[0]} {block[1]} {block[4]} {block[5]}")
```

```ail rules=std.gfx3d.47
use std.gfx3d

fn main()
    # A leaf card: on a GPU the holes' edges take one to three of a pixel's
    # four samples.
    leaf := gfx3d.Instance(mesh: 0, at: gfx3d.v3(0.0, 1.0, 0.0), color: 0xffffff, texture: 0, cutoff: 0.5)
    print(leaf.cutoff)
```

```ail rules=std.gfx3d.48,std.gfx3d.49
use std.gfx3d

fn main()
    mut light := gfx3d.default_light()
    light.ambient_color = 0x80b0ff
    light.ground_color = 0x604020
    # Puddles and polished floors show the sky.
    light.mirror = 1.0
    cam := gfx3d.camera(gfx3d.v3(0.0, 2.0, 8.0), gfx3d.v3(0.0, 0.0, 0.0), 50.0, 1.0)
    mut scene := gfx3d.Scene(camera: cam, items: [], light: light, background: 0x102030)
    scene.wetness = 0.8
    left, shine, gloss := gfx3d.soaked(scene.wetness, 1.0, 0.0, 1.0)
    print("{left} {shine} {gloss}")
    share, high := gfx3d.sky_mirror(0.0, 1.0, 0.0, 32.0)
    print("{share} {high}")
```

```ail rules=std.gfx3d.50
use std.gfx3d
use std.gfx3d.render
use std.image

fn main() ! image.ImageError
    mut r := render.software()
    # A blue sky above, brown below, grey to the four sides.
    mut faces := List[image.Image]()
    for color in [0x808080ff, 0x808080ff, 0x4080ffff, 0x604020ff, 0x808080ff, 0x808080ff]
        faces.push(image.solid(16, 16, color)?)
    cam := gfx3d.camera(gfx3d.v3(0.0, 2.0, 8.0), gfx3d.v3(0.0, 0.0, 0.0), 50.0, 1.0)
    mut scene := gfx3d.scene(cam, [], 0x102030)
    scene.light.mirror = 1.0
    scene.environment = r.add_environment(faces)
    side, s, t := gfx3d.cube_side(gfx3d.v3(0.0, 1.0, 0.0))
    print("{side} {s} {t} {gfx3d.mirror_level(32.0, 2)}")
```

```ail rules=std.gfx3d.54
use std.app
use std.gfx3d
use std.gfx3d.render
use std.gfx3d.viewport

struct Game
    view viewport.Viewport
    renderer render.Renderer
    turn float

fn Game.scene(self) gfx3d.Scene
    eye := gfx3d.v3(8.0 * self.turn.sin(), 3.0, 8.0 * self.turn.cos())
    gfx3d.scene(gfx3d.camera(eye, gfx3d.v3(0.0, 0.0, 0.0), 50.0, 1.0), [], 0x102030)

impl app.App for Game
    fn update(mut self, ev app.Event)
        if dt := self.view.tick(ev)
            self.turn += dt
            self.view.show(mut self.renderer, self.scene())
        elif self.view.overlay_ready()
            # The host has drawn this frame's label: now the frame is shown.
            self.view.show(mut self.renderer, self.scene())

    fn view(self) app.Node
        at := self.scene().camera.project(gfx3d.v3(0.0, 1.0, 0.0), 400, 400) else gfx3d.v3(0.0, 0.0, 0.0)
        self.view.node([app.Op.Fill(x: at.x, y: at.y, w: 4.0, h: 4.0, color: 0xffffff)])

    fn title(self) str
        "label"

    fn lines(mut self) List[str]
        self.view.lines()

fn main()
    mut view := viewport.new("v", 400, 400)
    view.overlay_first = true
    game := Game(view: view, renderer: render.software(), turn: 0.0)
    print(game.view.overlay_ready())
```

```ail rules=std.gfx3d.55
use std.gfx3d

fn main()
    # A leaf card: with the sun behind it, 60% of the sun's light shows.
    leaf := gfx3d.Instance(
        mesh: 0,
        at: gfx3d.v3(0.0, 1.0, 0.0),
        color: 0xffffff,
        texture: 0,
        cutoff: 0.5,
        through: 0.6,
    )
    print("{leaf.let_through():.3}")
```

```ail rules=std.gfx3d.56
use std.gfx3d
use std.gfx3d.render
use std.image

fn main() !
    mut r := render.software()
    mut faces := List[image.Image]()
    for color in [0xff0000ff, 0x800000ff, 0x0000ffff, 0x604020ff, 0x00ff00ff, 0xffffffff]
        faces.push(image.solid(16, 16, color)?)
    cam := gfx3d.camera(gfx3d.v3(0.0, 0.0, 6.0), gfx3d.v3(0.0, 0.0, 0.0), 60.0, 1.0)
    mut scene := gfx3d.scene(cam, [], 0x000000)
    scene.environment = r.add_environment(faces)
    scene.sky = true
    # The camera looks along -z, at the sixth picture: white.
    print(r.render(scene, 32, 32)?.pixel(16, 16).to_hex())
```

```ail rules=std.gfx3d.58
use std.gfx3d
use std.gfx3d.render

fn main() ! render.RenderError
    mut r := render.software()
    floor := r.add_mesh(gfx3d.box(12.0, 0.2, 12.0))
    box := r.add_mesh(gfx3d.box(1.0, 1.0, 1.0))
    origin := gfx3d.v3(0.0, 0.0, 0.0)
    items := [
        gfx3d.Instance(mesh: floor, at: gfx3d.v3(0.0, -0.1, 0.0), color: 0xa0a0a0),
        gfx3d.Instance(mesh: box, at: gfx3d.v3(1.5, 0.5, 0.0), color: 0xc06040),
    ]
    mut scene := gfx3d.scene(
        gfx3d.camera(gfx3d.v3(0.0, 6.0, 6.0), origin, 55.0, 1.0),
        items,
        0x101018,
    )
    scene.light.shadows = true
    scene.light.points = [
        gfx3d.PointLight(at: gfx3d.v3(0.0, 1.0, 0.0), color: 0xffd0a0, reach: 8.0),
        gfx3d.PointLight(at: gfx3d.v3(-4.0, 2.0, -4.0), color: 0xa0c0ff, reach: 6.0),
    ]
    # The lamp nearer the camera casts shadows; the other shines through.
    scene.light.lamp_shadows = 1
    img := r.render(scene, 64, 64)?
    print(scene.lamp_shadows())
    print(img.width)
```

```ail rules=std.gfx3d.59
use std.gfx3d
use std.gfx3d.render

fn main() ! render.RenderError
    mut r := render.software()
    post := r.add_mesh(gfx3d.box(0.2, 3.0, 0.2))
    origin := gfx3d.v3(0.0, 0.0, 0.0)
    items := [gfx3d.Instance(mesh: post, at: gfx3d.v3(0.0, 1.5, 0.0), color: 0x303030)]
    mut scene := gfx3d.scene(
        gfx3d.camera(gfx3d.v3(0.0, 2.0, 8.0), origin, 55.0, 1.0),
        items,
        0x05070c,
    )
    # A street lamp in mist: the air around it glows out to 5 meters.
    scene.light.points = [gfx3d.PointLight(
        at: gfx3d.v3(0.0, 3.2, 0.0),
        color: 0xffc070,
        reach: 5.0,
        halo: 0.6,
    )]
    img := r.render(scene, 64, 64)?
    print(scene.halos())
    print(img.width)
```

```ail rules=std.gfx3d.57
use std.gfx3d
use std.gfx3d.render

fn main() ! render.RenderError
    mut r := render.software()
    box := r.add_mesh(gfx3d.box(1.0, 1.0, 1.0))
    origin := gfx3d.v3(0.0, 0.0, 0.0)
    wall := gfx3d.Instance(
        mesh: box,
        at: gfx3d.v3(4.0, 0.0, 0.0),
        color: 0xff0000,
        scale: gfx3d.v3(0.2, 6.0, 6.0),
    )
    mirror := gfx3d.Instance(
        mesh: box,
        at: origin,
        color: 0x202020,
        turn: 0.7853982,
        shine: 1.0,
        gloss: 64.0,
    )
    mut scene := gfx3d.scene(
        gfx3d.camera(gfx3d.v3(0.0, 0.0, 3.0), origin, 60.0, 1.0),
        [wall],
        0x101018,
    )
    # What is seen from the mirror's place, without the mirror, kept as
    # surroundings; a game draws them again when the scene has changed enough.
    around := r.add_environment(r.capture(scene, origin, size: 32)?)
    scene.items.push(mirror)
    scene.reflections = around
    scene.light.mirror = 2.0
    img := r.render(scene, 64, 64)?
    print(img.pixel(38, 32) != img.pixel(25, 32))
    r.update_environment(around, r.capture(scene, origin, size: 32, near: 1.0)?)?
```

```ail rules=std.gfx3d.60
use std.gfx3d
use std.gfx3d.render

fn main() ! render.RenderError
    mut r := render.software()
    box := r.add_mesh(gfx3d.box(1.0, 1.0, 1.0))
    origin := gfx3d.v3(0.0, 0.0, 0.0)
    wall := gfx3d.Instance(
        mesh: box,
        at: gfx3d.v3(4.0, 0.0, 0.0),
        color: 0xff2000,
        scale: gfx3d.v3(0.2, 6.0, 6.0),
    )
    mut scene := gfx3d.scene(
        gfx3d.camera(gfx3d.v3(2.0, 2.0, 4.0), origin, 50.0, 1.0),
        [wall],
        0x101018,
    )
    # The scene as seen from the middle lights what stands there: the red
    # wall reddens the side of the white box that faces it.
    scene.reflections = r.add_environment(r.capture(scene, origin, size: 32)?)
    scene.light.bounce = 0.6
    scene.items.push(gfx3d.Instance(mesh: box, at: origin, color: 0xffffff))
    img := r.render(scene, 64, 64)?
    print(img.width)
```

```ail rules=std.gfx3d.61
use std.gfx3d
use std.gfx3d.render

fn main() ! render.RenderError
    mut r := render.software()
    box := r.add_mesh(gfx3d.box(1.0, 1.0, 1.0))
    floor := gfx3d.Instance(
        mesh: box,
        at: gfx3d.v3(0.0, -0.5, 0.0),
        color: 0xffffff,
        scale: gfx3d.v3(12.0, 1.0, 12.0),
    )
    crate := gfx3d.Instance(mesh: box, at: gfx3d.v3(0.0, 0.5, 0.0), color: 0xffffff)
    mut scene := gfx3d.scene(
        gfx3d.camera(gfx3d.v3(0.0, 2.0, 5.0), gfx3d.v3(0.0, 0.0, 0.0), 50.0, 1.0),
        [floor, crate],
        0x204060,
    )
    scene.occlusion = gfx3d.Occlusion(radius: 1.0)
    soft := r.render(scene, 128, 128)?
    scene.occlusion = gfx3d.Occlusion(radius: 1.0, contact: 1.5)
    seated := r.render(scene, 128, 128)?
    print(soft.pixel(64, 68) != seated.pixel(64, 68))
```

```ail rules=std.gfx3d.62
use std.gfx3d
use std.gfx3d.render

fn main() ! render.RenderError
    mut r := render.software()
    box := r.add_mesh(gfx3d.box(1.0, 1.0, 1.0))
    roof := gfx3d.Instance(
        mesh: box,
        at: gfx3d.v3(6.0, 7.0, 2.0),
        color: 0x404040,
        scale: gfx3d.v3(12.0, 0.5, 22.0),
    )
    mut scene := gfx3d.scene(
        gfx3d.camera(gfx3d.v3(0.0, 2.0, -12.0), gfx3d.v3(0.0, 2.0, 14.0), 60.0, 1.0),
        [roof],
        0x000000,
    )
    scene.light = gfx3d.Light(
        dir: gfx3d.v3(0.0, -1.0, 0.1).unit(),
        ambient: 0.0,
        diffuse: 1.0,
        shadows: true,
        shafts: 2.0,
    )
    img := r.render(scene, 128, 128)?
    # The air under the roof is darker than the air in the sun.
    print(img.pixel(20, 60) != img.pixel(100, 60))
```

```ail rules=std.gfx3d.63
use std.gfx3d
use std.gfx3d.render

fn main() ! render.RenderError
    mut r := render.software()
    box := r.add_mesh(gfx3d.box(1.0, 1.0, 1.0))
    mut scene := gfx3d.scene(
        gfx3d.camera(gfx3d.v3(0.0, 2.0, 5.0), gfx3d.v3(0.0, 0.0, 0.0), 60.0, 1.0),
        [gfx3d.Instance(mesh: box, at: gfx3d.v3(0.0, 0.0, 0.0), color: 0xc06040)],
        0x101018,
    )
    # While loading: the night's settings, which the game turns on later.
    mut night := scene
    night.light.points = [gfx3d.PointLight(at: gfx3d.v3(1.0, 2.0, 1.0), color: 0xffd0a0, reach: 6.0, halo: 0.3)]
    night.bloom = gfx3d.Bloom()
    r.prepare_all([scene, night], 64, 64)?
    img := r.render(scene, 64, 64)?
    print(img.width)
```

```ail rules=std.gfx3d.66
use std.gfx3d
use std.gfx3d.render
use std.image

fn main() ! render.RenderError
    mut r := render.software()
    mut px := List[u8]()
    for _ in 0..16
        for x in 0..16
            px.push(40.to_u8())
            px.push((if x < 8 then 80 else 160).to_u8())
            px.push(40.to_u8())
            px.push(255.to_u8())
    img := image.image(16, 16, bytes.from_list(px)) else err
        return render.RenderError(why: err.why)
    skin := r.add_texture(img)
    # The picture 8 times across the wall: every repeat looks the same.
    mut wall := gfx3d.box(8.0, 8.0, 0.2)
    for k in 0..wall.uvs.len()
        wall.uvs[k] = wall.uvs[k] * 8.0
    mesh := r.add_mesh(wall)
    origin := gfx3d.v3(0.0, 0.0, 0.0)
    mut scene := gfx3d.scene(
        gfx3d.camera(gfx3d.v3(0.0, 0.0, 8.0), origin, 53.13, 1.0),
        [gfx3d.Instance(mesh: mesh, at: origin, color: 0xffffff, texture: skin)],
        0x000000,
    )
    plain := r.render(scene, 128, 128)?
    print(plain.pixel(28, 64) == plain.pixel(108, 64))
    # In patches the left of the wall is darker than the right.
    scene.items[0].patches = 1.0
    patchy := r.render(scene, 128, 128)?
    print(patchy.pixel(28, 64) == patchy.pixel(108, 64))
```

```ail rules=std.gfx3d.67
use std.gfx3d

fn main()
    near := gfx3d.crown(4.0, 3.0, 120, 0.8, seed: 3)
    far := gfx3d.crown(4.0, 3.0, 12, 2.4, seed: 3)
    print("{near.triangle_count()} {far.triangle_count()}")
```

```ail rules=std.gfx3d.68
use std.gfx3d
use std.gfx3d.render

fn main() ! render.RenderError
    mut r := render.software()
    ground := r.add_mesh(gfx3d.box(20.0, 0.2, 20.0))
    puff := r.add_mesh(gfx3d.box(3.0, 3.0, 0.0))
    origin := gfx3d.v3(0.0, 0.0, 0.0)
    mut scene := gfx3d.scene(
        gfx3d.camera(gfx3d.v3(0.0, 2.0, 9.0), origin, 50.0, 1.0),
        [
            gfx3d.Instance(mesh: ground, at: origin, color: 0x506040),
            # Smoke standing in the ground, and a glow in front of it.
            gfx3d.Instance(mesh: puff, at: origin, color: 0xc0c0c0, alpha: 0.6, veil: 0),
            gfx3d.Instance(mesh: puff, at: gfx3d.v3(0.0, 1.0, 2.0), color: 0xff8020, alpha: 0.5, veil: 1),
        ],
        0x101820,
    )
    scene.veils = [gfx3d.Veil(meet: 1.0, near: 2.0), gfx3d.Veil(add: true, far: 60.0)]
    frame := r.render(scene, 64, 64)?
    print(frame.pixel(32, 20) != 0x101820ff)
    print(gfx3d.veil_share(scene.veils[0], 0.25, 9.0))
```
```ail rules=std.gfx3d.69
use std.gfx3d
use std.gfx3d.render

fn main() ! render.RenderError
    mut r := render.software()
    bed := r.add_mesh(gfx3d.box(20.0, 0.2, 20.0))
    surface := r.add_mesh(gfx3d.box(20.0, 0.0, 20.0))
    mut scene := gfx3d.scene(
        gfx3d.camera(gfx3d.v3(0.0, 3.0, 9.0), gfx3d.v3(0.0, 0.0, 0.0), 50.0, 1.0),
        [
            # A bed that slopes down away from the camera, and the water over it.
            gfx3d.Instance(mesh: bed, at: gfx3d.v3(0.0, -0.5, 0.0), color: 0xb0a070, pitch: 0.1),
            gfx3d.Instance(mesh: surface, at: gfx3d.v3(0.0, 0.0, 0.0), color: 0x104050, shine: 0.8, veil: 0),
        ],
        0x90b0d0,
    )
    scene.veils = [gfx3d.Veil(deep: 1.5, waves: 0.2, span: 3.0)]
    scene.time = 2.0
    frame := r.render(scene, 64, 64)?
    print(frame.pixel(32, 60) != frame.pixel(32, 36))
    print(gfx3d.veil_share(scene.veils[0], 1.5, 5.0) > 0.63)
```

```ail rules=std.gfx3d.70
use std.gfx3d
use std.gfx3d.render

fn main() ! render.RenderError
    mut r := render.software()
    post := r.add_mesh(gfx3d.box(0.3, 3.0, 0.3))
    aim := gfx3d.v3(0.0, 1.0, 0.0)
    mut scene := gfx3d.scene(
        gfx3d.camera(gfx3d.v3(0.0, 1.5, 8.0), aim, 50.0, 1.0),
        [gfx3d.Instance(mesh: post, at: gfx3d.v3(0.0, 1.5, 0.0), color: 0xffffff)],
        0x101418,
    )
    scene.smoothing = gfx3d.Smoothing(keep: 0.9)
    first := r.render(scene, 64, 64)?
    # The camera moves: the post's edges keep some of the frame before.
    scene.camera = gfx3d.camera(gfx3d.v3(0.05, 1.5, 8.0), aim, 50.0, 1.0)
    second := r.render(scene, 64, 64)?
    print(first.pixel(32, 32) == second.pixel(32, 32))
    print(gfx3d.smooth_mix(0.2, 0.6, 0.0, 1.0, 0.9))
```

```ail rules=std.gfx3d.71
use std.gfx3d
use std.gfx3d.render

fn main() ! render.RenderError
    mut r := render.software()
    floor := r.add_mesh(gfx3d.box(12.0, 0.2, 12.0))
    block := r.add_mesh(gfx3d.box(1.5, 1.5, 1.5))
    mut scene := gfx3d.scene(
        gfx3d.orbit(gfx3d.v3(0.0, 0.5, 0.0), 7.0, 0.5, 0.45, 50.0, 1.0),
        [
            gfx3d.Instance(mesh: floor, at: gfx3d.v3(0.0, -0.1, 0.0), color: 0xc0c0c0),
            gfx3d.Instance(mesh: block, at: gfx3d.v3(0.0, 0.75, 0.0), color: 0xc0c0c0),
        ],
        0x101418,
    )
    scene.occlusion = gfx3d.Occlusion(radius: 0.8, half: true)
    frame := r.render(scene, 64, 64)?
    print(frame.pixel(0, 0) == 0x101418ff)
    print(scene.occlusion_half())
```

```ail rules=std.gfx3d.72
use std.gfx3d
use std.image

fn main() ! image.ImageError
    sky := gfx3d.Sky(sun: gfx3d.v3(0.3, 0.8, -0.5), clouds: 0.5)
    over := gfx3d.sky_light(sky, gfx3d.v3(0.0, 1.0, 0.0))
    print(over.z > over.x)
    faces := gfx3d.sky_faces(sky, size: 8)?
    print(faces.len())
    print(gfx3d.environment(faces).cube)
```

```ail rules=std.gfx3d.76
use std.gfx3d
use std.gfx3d.render

fn main() ! render.RenderError
    mut r := render.software()
    mut scene := gfx3d.scene(gfx3d.orbit(gfx3d.v3(0.0, 0.0, 0.0), 5.0, 0.5, 0.4, 50.0, 1.0), [], 0x804020)
    scene.look = gfx3d.Look(saturation: 0.0)
    frame := r.render(scene, 8, 8)?
    print(frame.pixel(4, 4) == 0x4b4b4bff)
    scene.look = gfx3d.Look()
    print(scene.look_block(8, 8) == none)
```

```ail rules=std.gfx3d.77
use std.gfx3d

fn main()
    how := gfx3d.Adapt(speed: 0.5)
    print(gfx3d.eye_next(how, 1.0, 0.05))
    print(gfx3d.eye_next(gfx3d.Adapt(cut: true), 1.0, 0.1))
    print(gfx3d.eye_next(how, 1.0, 0.0))
```

```ail rules=std.gfx3d.79
use std.gfx3d

fn main()
    cam := gfx3d.camera(gfx3d.v3(0.0, 0.0, 4.0), gfx3d.v3(0.0, 0.0, 0.0), 50.0, 1.0)
    mut scene := gfx3d.scene(cam, [], 0x000000)
    print(scene.focus_block(64, 64) == none)
    scene.focus = gfx3d.Focus(distance: 6.0, range: 4.0)
    if block := scene.focus_block(64, 64)
        print(gfx3d.focus_share(block, 0.0))
        print(gfx3d.focus_share(block, 1.0))
```

```ail rules=std.gfx3d.80
use std.gfx3d

fn main()
    eye := gfx3d.v3(0.0, 0.0, 4.0)
    ahead := gfx3d.camera(eye, gfx3d.v3(0.0, 0.0, 0.0), 50.0, 1.0)
    turned := gfx3d.camera(eye, gfx3d.v3(0.2, 0.0, 0.0), 50.0, 1.0)
    mut scene := gfx3d.scene(turned, [], 0x000000)
    scene.motion = gfx3d.Motion()
    print(scene.motion_block(turned.view_proj, 128, 128) == none)
    if block := scene.motion_block(ahead.view_proj, 128, 128)
        print(gfx3d.motion_step(block, 64.5, 64.5, 1.0).0 > 3.0)
```

**std.gfx3d.81** — An `Instance` with `metal` or `rough` set, both `none` by
default, is a material: `metal` (0 when unset) and `rough` (0.5 when unset),
each from 0 to 1, stand in for `shine` and `gloss` (std.gfx3d.22). What it
mirrors head on is `0.04 + (color - 0.04) * metal` of the light a channel,
its color being the item's times its texture's, or a shader's
(std.gfx3d.41); under the sun and the lamps its color counts `1 - metal`
times. The sun and every lamp add `material_light`, as shadowed as their
light: with `a` the square of `rough`, which counts as no less than
`MATERIAL_SMOOTHEST` (0.089), and the cosines `nl`, `nv`, `nh` and `lh`
between normal and light, normal and eye, normal and the direction halfway,
and light and that direction, `k = a / (1 - nh^2 + (nh a)^2)`,
`v = 0.5 / (nl sqrt(nv^2 (1 - a^2) + a^2) + nv sqrt(nl^2 (1 - a^2) + a^2))`
and `s = (1 - lh)^5` give the light times `k^2 v nl`, of which the share
`1 - s` is tinted by what the surface mirrors head on and the share `s` is
not. A material also mirrors its surroundings, whatever `Light.mirror` is
(std.gfx3d.48; a `mirror` of 0 counts as 1): the sky's two colors, or the
environment (std.gfx3d.50), as a gloss of `material_gloss(rough)` sees
them, times `material_share` of `material_around(rough, nv)`. A roughness
map (std.gfx3d.24) scales `rough` by its green and `metal` by its blue. In
rain (std.gfx3d.49) a material darkens as other surfaces do and its `rough`
falls towards `MATERIAL_WET` (0.1) where it faces up (`soaked_rough`). An
item with neither field set is drawn as before, to the bit, and a scene
with no material is drawn by shaders without this code (`EXTRA_MATERIAL`).
In an item's `look_code` (std.gfx3d.25) a material is `-1 - rough`, from -2
to -1, or with `keep_normal` `-2.5 - rough`, from -3.5 to -2.5; neither
range meets the other or the two of an item that is no material.
The renderers agree as closely as on other lit surfaces. *(ADR 1777)*

```ail rules=std.gfx3d.81
use std.gfx3d

fn main()
    cam := gfx3d.camera(gfx3d.v3(0.0, 0.0, 4.0), gfx3d.v3(0.0, 0.0, 0.0), 50.0, 1.0)
    steel := gfx3d.Instance(mesh: 0, at: gfx3d.v3(0.0, 0.0, 0.0), color: 0xc0c0c8, metal: 1.0, rough: 0.35)
    scene := gfx3d.scene(cam, [steel], 0x000000)
    print(steel.material())
    print((scene.lit_extras() & gfx3d.EXTRA_MATERIAL) != 0)
    own, plain := gfx3d.material_light(0.35, 1.0, 1.0, 1.0, 1.0)
    print(own > 10.0 and plain == 0.0)
```

**std.gfx3d.82** — `Scene.puddles`, `none` by default, puts standing water
in patches on wet ground: `Puddles(amount, size)`, with `amount` (0.35)
about the share of flat ground under water when `wetness` (std.gfx3d.49) is
1, and `size` (3) the units across one square of the pattern. Without
wetness, or with an `amount` or `size` of 0 or less, there are none. The
pattern is fixed to the world and the same on every renderer:
`puddle_hash(ix, iz)` gives each square a number from 0 to 1 by whole-number
steps that fit 31 bits, repeating after 1024 squares; `puddle_wave(x, z)`
mixes the four corners around a place smoothly; and at the world's `(x, z)`
the pattern is `0.65 * puddle_wave(x / size, z / size) + 0.35 *
puddle_wave(2.03 x / size + 17.3, 2.03 z / size + 5.1)`. With `under` =
`amount` (at most 1) times the wetness, a place is a puddle by
`puddle_share`: a smooth step of the pattern from `puddle_from(under)`,
which is `0.165 + 0.52 r + 0.315 r^16` with `r = 1 - under` and follows how
much of the pattern lies above each level, to `PUDDLE_EDGE` (0.15) above
it, times a smooth step of the height of the surface's
own unit normal, before its normal map, from `PUDDLE_FLAT` (0.95) to
`PUDDLE_LEVEL` (0.99). By that share `p` the normal the surface is lit with
turns straight up, its normal map fading; then rain counts as in
std.gfx3d.49, but for the rise of its least gloss towards `WET_POOL`, which
counts `p` times (`soaked`'s `pool`): water stands only in the puddles and
the ground between them has a film. After it the color keeps `1 - PUDDLE_DARK * p` (0.1), the
shine rises towards `PUDDLE_SHINE` (0.9) and the gloss towards `WET_POOL`,
each only if it was less, and a material's `rough` (std.gfx3d.81) falls
towards `MATERIAL_SMOOTHEST`. Water (std.gfx3d.68) has no puddles. A scene
without puddles is drawn by shaders without this code (`EXTRA_PUDDLES`),
as before to the bit. *(ADR 1778)*

```ail rules=std.gfx3d.82
use std.gfx3d

fn main()
    cam := gfx3d.camera(gfx3d.v3(0.0, 2.0, 6.0), gfx3d.v3(0.0, 0.0, 0.0), 50.0, 1.0)
    road := gfx3d.Instance(mesh: 0, at: gfx3d.v3(0.0, 0.0, 0.0), color: 0x605850)
    mut scene := gfx3d.scene(cam, [road], 0x000000)
    scene.puddles = gfx3d.Puddles(amount: 0.4, size: 2.0)
    print((scene.lit_extras() & gfx3d.EXTRA_PUDDLES) != 0)
    scene.wetness = 1.0
    print((scene.lit_extras() & gfx3d.EXTRA_PUDDLES) != 0)
    print(scene.puddle_block())
    print(gfx3d.puddle_share(0.4, 0.5, 3.0, 4.0, 0.5))
```

**std.gfx3d.83** — `Puddles.rings`, 0 by default, is how steep the rings
are that raindrops make where they land: in puddles (std.gfx3d.82), by how
much of one the place is, and on water whose `Veil.waves` is not 0
(std.gfx3d.69), in full. Without `Scene.puddles`, without wetness, or with
`rings` or `ring_size` (0.4) 0 or less there are none; an `amount` of 0
leaves rings on water only. `ring_slope(x, z, time, 1 / ring_size)` is the
slope they give the water, added up over two layers of squares, the first
`ring_size` across and the second `ring_size / 0.71`, moved by (3.7, 1.3)
squares. A square has one drop at a time. With `(ix, iz)` the square's
whole-number place, `ix` 64 more in the second layer, `beat = time *
RING_RATE + puddle_hash(ix + 37, iz + 91)` (`RING_RATE` 1.25 drops a
second), `t` its part after the point and `jx = ix + 17 * (floor(beat) &
1023)`, the drop lands at `0.3 + 0.4 * puddle_hash(jx + 5, iz + 11)` and
`0.3 + 0.4 * puddle_hash(jx + 23, iz + 47)` of the square. At the distance
`d` from it, in squares, and `off = d - t * RING_REACH` (0.3), the slope
away from the drop is `sin(pi * off / RING_WIDE) * max(1 - |off| /
RING_WIDE, 0) * (1 - t)` (`RING_WIDE` 0.08), so a ring never leaves its
square. The normal, after the puddle has levelled it or the water's ripples
turned it, loses the slope times `rings`, times the puddle's share, times
`ring_fade`: with an eye (std.gfx3d.19) at the distance `dist`, seeing the
surface at the cosine `nv`, 1 less a smooth step from 0.5 to 1 of `dist /
(RING_FAR * ring_size * |nv|)` (`RING_FAR` 90), which fades rings where
they would be under about two pixels wide; 1 without an eye. The rings move
with `Scene.time` alone. A scene without rings is drawn by shaders without
this code (`EXTRA_RINGS`), as before to the bit; the renderers agree as
closely as on rippled water. *(ADR 1780)*

```ail rules=std.gfx3d.83
use std.gfx3d

fn main()
    cam := gfx3d.camera(gfx3d.v3(0.0, 2.0, 6.0), gfx3d.v3(0.0, 0.0, 0.0), 50.0, 1.0)
    road := gfx3d.Instance(mesh: 0, at: gfx3d.v3(0.0, 0.0, 0.0), color: 0x605850)
    mut scene := gfx3d.scene(cam, [road], 0x000000)
    scene.wetness = 1.0
    scene.puddles = gfx3d.Puddles(rings: 0.5)
    scene.time = 2.0
    print((scene.lit_extras() & gfx3d.EXTRA_RINGS) != 0)
    print(scene.ring_block())
    print(gfx3d.ring_fade(3.0, 0.5, 2.5))
```

**std.gfx3d.84** — `Scene.mirror_frame`, `none` by default, makes smooth,
shiny surfaces mirror what the frame before showed, in a scene whose
surfaces mirror the sky (std.gfx3d.48). A surface's share of it is
`mirror_sharp`: for a material (std.gfx3d.81) 1 less a smooth step of its
roughness from `MIRROR_SMOOTH` (0.1) to `MIRROR_ROUGH` (0.35), after rain
and puddles have smoothed it; for any other surface a smooth step of its
gloss, after rain, from `MIRROR_DULL` (48) to `MIRROR_SHARP` (256). A pixel
with a share above 0 whose surface faces the eye follows the mirrored line
of sight for `MirrorFrame.reach` (30) units, in the frame before, with the
camera matrix that frame was drawn with: a line that starts behind that
camera finds nothing, and one that leaves through its plane is followed up
to it. It asks at `MIRROR_STEPS` (12) places, at `((i + start) / 12)²` of
the line, `start` being `shaft_start` of the pixel (std.gfx3d.62), for the
first that lies more than `0.02 + 0.01 * far` behind what the frame showed
there, `far` its distance from that camera; a place outside the frame ends
the search. A place counts only once the line is more than `far *
MIRROR_CLEAR / h` (2 pixels of a frame `h` high) above the surface it left,
measured along the surface's normal, or a surface seen at a low angle would
find itself. `MIRROR_HALVES` (4) halvings between that place and the one
before close in on where the line went behind. Nothing is found when that
place is outside the frame or more than `MirrorFrame.thick` (0.4) `+ 0.03 *
far` behind, which is the far side of something thin or a place the frame
did not show. What is found is the frame's color at that pixel, turned back
into light by `untoned` when the scene is graded (std.gfx3d.39), and it
replaces the mirrored sky or surroundings by the share times a smooth step
from 0 to 0.08 of the pixel's distance from the frame's nearest edge, as a
part of the frame's size, times 1 less a smooth step from 0.8 to 1 of the
place along the line. The frame kept is the one drawn, with bloom
(std.gfx3d.46) and before depth of field, smoothing, motion blur and the
grade's look; a window's overlay is not in it. There is no frame before on
the first frame, after the size changes, after a frame drawn without
`mirror_frame`, and when `MirrorFrame.cut` is true, which a program sets
for the frame after the camera jumps: those frames are as without
`mirror_frame`. A veil mirrors it only as std.gfx3d.120 has it. A scene
without `mirror_frame` is drawn by shaders without this code
(`EXTRA_FRAME`) and keeps no frame, as before to the bit; the renderers
agree as closely as on the mirrored sky, except at the edges of what is
mirrored, where they may pick neighbouring pixels. A game that turns this
on, or rain, puddles or rings (std.gfx3d.49, .82, .83), in the middle of
play calls `renderer.prepare` (std.gfx3d.63) while it loads with a scene
that has them set, or the first frames with them wait for their shaders.
Where water stands on the surface it asks as std.gfx3d.145 has it.
*(ADR 1781)*

```ail rules=std.gfx3d.84
use std.gfx3d

fn main()
    cam := gfx3d.camera(gfx3d.v3(0.0, 2.0, 6.0), gfx3d.v3(0.0, 0.0, 0.0), 50.0, 1.0)
    floor := gfx3d.Instance(mesh: 0, at: gfx3d.v3(0.0, 0.0, 0.0), color: 0x303030, shine: 0.9, gloss: 400.0)
    mut scene := gfx3d.scene(cam, [floor], 0x000000)
    scene.light.mirror = 1.0
    scene.mirror_frame = gfx3d.MirrorFrame(reach: 20.0)
    print((scene.lit_extras() & gfx3d.EXTRA_FRAME) != 0)
    print(scene.mirror_block(none, 640, 360) == none)
    print(gfx3d.mirror_sharp(false, 400.0, 0.0))
    print(gfx3d.untoned(0.5, 1.0, 0.0))
```

**std.gfx3d.85** — `Scene.rain_cover`, `none` by default, keeps rain off
what lies under something: in a scene with wetness (std.gfx3d.49),
`Light.shadows` and a camera with an eye, `Scene.covered()`, one more square
of the shadow map (std.gfx3d.43) is drawn from straight above with what the
sun's squares are drawn with, the items that cast shadows. `rain_square()`
is that square: `RainCover.size` (64) of the world's units across, its
middle at the eye's `x` and `z` moved to a whole texel, reaching `RAIN_ABOVE`
(96) units above and below the eye's height moved to a whole `RAIN_STEP`
(8). It has the map's last quarter, 1024 texels a side, or with lamps that
cast shadows (std.gfx3d.58) the 256 texels in its last corner; the sun then
has at most three squares, each a quarter of the map, as with lamps'
shadows. `rain_open(map, rain_slot(square), x, y, z)` is how open to the
rain a place is: the share of the 2 by 2 texels around it, counted as
shadows count theirs (std.gfx3d.14), in which nothing lies more than
`RAIN_BIAS` (0.2) above it; 1 outside the square, `RAIN_EDGE` (6) texels
from its edge. On a GPU a picture reads the drawing of that square that the
picture before made, with the place the square had then, so that nothing
waits for a drawing of its own picture; what moves under or over a cover
moves its dry place, and the snow on it, one picture later. It reads its
own where no picture before made one, as the first with rain, where the
square is of another size or shape, where its middle went more than
`COVER_STRIDE` (0.125) of `size / 2` since, as after a camera's jump, and
with `RainCover.late` false. The cover ends at the edge of its own square
where that is no more than 3 texels from the older one's. So with nothing
under or over a cover moving, and a camera that stands or walks, the two
pictures are the same, up to 1 level of 255 at a pixel here and there on
Vulkan. The
processor's renderer follows the same rule. The two drawings take 8 MB from
the first picture with a cover on. A surface's wetness and its share of a puddle (std.gfx3d.82)
are multiplied by it, so that covered ground is dry, has no puddle and no
rings (std.gfx3d.83). Veils (std.gfx3d.68) are not covered. A scene without
`rain_cover` is drawn by shaders without this code (`EXTRA_COVER`) with the
map it had, as before to the bit; the renderers agree as closely as on
shadows. *(ADR 1782, ADR 1882)*

```ail rules=std.gfx3d.85
use std.gfx3d

fn main()
    cam := gfx3d.camera(gfx3d.v3(0.0, 2.0, 6.0), gfx3d.v3(0.0, 0.0, 0.0), 50.0, 1.0)
    road := gfx3d.Instance(mesh: 0, at: gfx3d.v3(0.0, 0.0, 0.0), color: 0x605850)
    mut scene := gfx3d.scene(cam, [road], 0x000000)
    scene.light.shadows = true
    scene.wetness = 1.0
    scene.rain_cover = gfx3d.RainCover(size: 48.0)
    print(scene.covered())
    print((scene.lit_extras() & gfx3d.EXTRA_COVER) != 0)
    square := scene.rain_square() else return
    print(square.side)
    print(gfx3d.rain_slot(square)[11])
```

**std.gfx3d.86** — A lamp with `PointLight.towards`, `none` by default, is a
cone of light: `towards` is the way it points, of any length, and its light
at a place (std.gfx3d.33) is multiplied by `cone_share(lamp.cone(), l)`, with
`l` the unit vector from the place to the lamp. That is 1 within `inner`
(20) degrees of `towards`, 0 from `outer` (30) degrees on, and between them
`t * t` with `t = (cos(angle) - cos(outer)) / (cos(inner) - cos(outer))`;
the divisor is at least 0.0001, and both angles are kept from 0 to 179.
`lamp.cone()` is the four floats `ax, ay, az, b` the renderers have for it,
so that the share is `(b - l.dot(a))` kept from 0 to 1, squared: `a` is the
unit vector of `towards` times `1 / (cos(inner) - cos(outer))` and `b` is
`-cos(outer)` times the same; a lamp without `towards`, or with one of no
length, has `(0, 0, 0, 1)`. The share counts for the lamp's diffuse light,
its highlight and its mirrored part (std.gfx3d.81) alike, and for its halo
(std.gfx3d.88). The lamp's shadows (std.gfx3d.58) are as for a lamp that
shines all round. A scene whose lamps have no `towards`,
`Scene.coned()` false, is drawn by shaders without this code
(`EXTRA_CONES`), as before to the bit; the renderers agree on a cone as
closely as on lamps. *(ADR 1783)*

```ail rules=std.gfx3d.86
use std.gfx3d

fn main()
    lamp := gfx3d.PointLight(
        at: gfx3d.v3(0.0, 3.0, 0.0),
        towards: gfx3d.v3(0.0, -1.0, 0.0),
        inner: 20.0,
        outer: 40.0,
    )
    print(gfx3d.cone_share(lamp.cone(), 0.0, 1.0, 0.0))
    print(gfx3d.cone_share(lamp.cone(), 1.0, 0.0, 0.0))
    print(gfx3d.PointLight(at: gfx3d.v3(0.0, 3.0, 0.0)).cone())
```

**std.gfx3d.87** — In a scene with `MANY_FROM` (4) lamps or more,
`Scene.many()`, a surface looks only at the lamps of the cell its place is
in. The cells are `MANY_GRID` (64) by 64 squares over x and z that together
hold every place a lamp reaches; a cell lists, in rising order, the lamps
whose reach, taken 0.1 percent and a hundredth of a cell longer, touches it.
The picture is the one that looking at each lamp gives. `Light.many_lamps`,
false by default, lets more lamps count: `Scene.lamp_limit()` is
`MAX_MANY_LAMPS` (256) with it and 32 without, the first of the lamps in the
renderer's order (std.gfx3d.58). `many_block(lamps, most)` is what the
renderers have of the first `most` lamps, `MANY_FOURS` fours of floats:
`x0, z0, 1 / side, count`; from four `MANY_CELLS_AT` a four a cell, row by
row along x, with where its list starts and how many numbers it has; from
`MANY_LAMPS_AT` three fours a lamp, its place and reach, its color times its
strength and its halo, and its cone (std.gfx3d.86); from `MANY_LISTS_AT` the
lists, a float a number. `many_cell(block, x, z)` is a place's part of the
lists, nothing outside the cells. When the lists would hold more than
`MANY_LISTED` (16,384) numbers the cells are made twice as wide until they
do not. Lamps' shadows (std.gfx3d.58) are cast by the first lamps as before;
halos (std.gfx3d.59) are drawn for the first 32. A scene with fewer than 4
lamps is drawn by shaders without this code (`EXTRA_MANY`).
*(ADR 1785, ADR 1788)*

```ail rules=std.gfx3d.87
use std.gfx3d

fn main()
    mut lamps := List[gfx3d.PointLight]()
    for k in 0..40
        lamps.push(gfx3d.PointLight(at: gfx3d.v3(k.to_float() * 4.0, 2.0, 0.0), reach: 5.0))
    block := gfx3d.many_block(lamps)
    print(block[3])
    first, count := gfx3d.many_cell(block, 40.0, 0.0)
    print(count)
    print(block[gfx3d.MANY_LISTS_AT * 4 + first])
    cam := gfx3d.camera(gfx3d.v3(0.0, 2.0, 6.0), gfx3d.v3(0.0, 0.0, 0.0), 50.0, 1.0)
    mut scene := gfx3d.scene(cam, [], 0x000000)
    scene.light.points = lamps
    print(scene.lamp_limit())
    scene.light.many_lamps = true
    print(scene.lamp_limit())
```

**std.gfx3d.88** — The halo (std.gfx3d.59) of a lamp that casts shadows
(std.gfx3d.58) or is a cone (std.gfx3d.86), `lamp.halo_marched(i, casting)`
for lamp `i` of the renderer's order, is marched: `halo_march` in place of
`halo_share`. The part of the sight line within the lamp's reach is cut
into `HALO_STEPS` (8) pieces that each turn the same angle around the lamp,
`atan(t / hh)` with `t` along the line from where it is nearest the lamp
and `hh` as `halo_share` has it. A piece gives what `halo_share` gives for
it, times `lamp_open` and the cone's share (`cone_share`) at one place in
it, the share `shaft_start` of the small picture's texel (std.gfx3d.62)
through its angle. `lamp_open(map, casting, slot, lamp, p)` is 1 or 0: one
texel of the lamp's square of the shadow map that faces `p`, looked up as a
surface that faces the lamp is (`lamp_bias` with 1). So the air behind a
wall is dark, a cone lamp glows as a cone, and with nothing in the way and
no cone the sum is `halo_share`. The halos of all other lamps are worked
out as before; a scene with no marched halo, `Scene.halo_marches()` false,
is drawn by the shaders it had, as before to the bit. The renderers agree
as closely as on halos. *(ADR 1786)*

**std.gfx3d.89** — `Scene.finishes` is a table of at most `MAX_FINISHES` (8)
`Finish`es: ways a surface is lit close to the eye. An item
names one with `Instance.finish` and may name a second with
`Instance.finish_over`; it stays a material (std.gfx3d.81) or not as it was, and a number the table does not
hold counts as `none`. Where each is, the red of the item's roughness map
(std.gfx3d.24) says (`finish_mask`): `finish` has the share
`(0.4765 - red) / 0.4765` under the middle, 1 at red 0; `finish_over` the
share `(red - 0.5235) / 0.4765` over it, 1 at red 1; and within
`FINISH_PLAIN` (0.0235) of 0.5 the surface is the plain material. Red is read
only for an item that names a finish, and with no roughness map `finish` is
everywhere in full. What decides between a finish's close form and its far
form is the number of pixels a metre covers on the screen at the place drawn:
`Camera.pixels_per_metre(at, height)` is `height * zoom / (2 * distance)` for
a picture `height` pixels tall, `zoom` 1 over the tangent of half the camera's
angle of view (`Camera.zoom`) and the distance that from the eye, no less
than 0.1, so it does not change as the camera turns; and `Scene.detail_at`
is that times `Scene.quality`, 1 by default: larger means more detail, and
a program, or a system that chooses detail for it, lowers it to give every
finish its far form sooner. A finish is drawn in full from
`Finish.near` such pixels (500 by default), in its far form, which costs what
the plain material does, at half of `near` and under, and between them as
the mix `finish_share`, the smooth step from `near / 2` to `near`. An item's
record holds its finishes with its fourth float, a material's metal or
another item's shine, kept under 16 (`finish_code`):
`held + 16 * (finish + 1) + 256 * (finish_over + 1)`, `none` counting as -1,
which is the float itself for an item with none. A `Finish` with no more than
`near` set changes no picture: the skin, cloth and hair it can hold are rules
of their own. *(ADR 1800, ADR 1820)*

What one person costs near the eye, on an M2 at 1920x1080 under the sun and its
shadows: a head of 10,000 triangles with 16,000 of long loose hair, in
milliseconds a frame while frames overlap. Lamps, fog and mirrors add to it, as
they do to every material.

| | 1.5 m away | 0.6 m away |
|---|---|---|
| The head and its hair, no finish | 0.19 | 0.35 |
| Skin (std.gfx3d.92) | + 0.04 | + 0.09 |
| Soft hair edges (std.gfx3d.113) | + 0.09 | + 0.17 |
| The shine of strands (std.gfx3d.119) | + 0.03 | + 0.08 |

Hair that fills the whole picture is another matter: soft edges take about 3 ms
there, and the shine 1.

```ail rules=std.gfx3d.89
use std.gfx3d

fn main()
    eye := gfx3d.camera(gfx3d.v3(0.0, 1.6, 0.0), gfx3d.v3(0.0, 1.6, -1.0), 62.0, 16.0 / 9.0)
    # A face 1 m and 11 m away in a picture 1080 pixels tall.
    close := eye.pixels_per_metre(gfx3d.v3(0.0, 1.6, -1.0), 1080.0)
    far := eye.pixels_per_metre(gfx3d.v3(0.0, 1.6, -11.0), 1080.0)
    skin := gfx3d.Finish()
    print(gfx3d.finish_share(close, skin.near))
    print(gfx3d.finish_share(far, skin.near))
```

**std.gfx3d.92** — Skin. A finish (std.gfx3d.89) with a `scatter`, a color
`0xRRGGBB`, lets the light of the sun and of the lamps begin past the edge
of its shadow, each channel by its own amount: where the light meets the
surface with the cosine `c`, channel `j` is lit by
`skin_wrap(c, w[j])` in place of `max(c, 0)`: `c` where `c >= w[j]`, so
that what faces the light is lit as without; 0 where `c <= -w[j]`; and
`(c + w[j])^2 / (4 * w[j])` between. `w` is the scatter as three numbers
from 0 to 1, times the finish's share of the place and times `finish_share`
there (`Scene.scatter_at`). With red furthest, skin turns red where light
gives way to shadow; `0x7a3320` is a good start (`0x99402a` is strong on a
face wholly in shade, `0x591f0f` faint). The red is a band and not a line:
at the edge a channel gets a quarter of its `w`, halfway along its reach a
quarter of that, and it ends where `c` is `-w`, with red `0x7a` 29 degrees
past the edge. On a head lit from the side that band is much of the shaded
part in sight, so the whole of it looks warmer; what faces further away,
and a shadow cast on the lit side, get none, and the light that comes from
all around is not colored. A smaller red makes the band narrower and
weaker together. A scatter near 0 is the plain picture. Far away `w` is 0 and
the surface is the plain material to the bit. The highlight, the sky's light
and what an item lets `through` are as before. The wrapped light is shadowed as
the light's shadow map says, with the place asked about moved towards the light
by `Finish.thick` metres (0.25 by default) for each unit that `c` is under 0,
and not at all where the surface faces the light: the thing that wears the
finish, about that thick, does not keep its own wrapped light off, whatever is
farther towards the light does, and a shadow cast on the lit side has the same
edge for the wrapped light as for the plain. The three renderers draw the same
picture. Light that passes through thin parts is not part of this rule. *(ADR
1804, ADR 1820)*

```ail rules=std.gfx3d.92
use std.gfx3d

fn main()
    # On the edge of the shadow, and a little past it: red, green, blue.
    for c in [0.0, -0.2]
        print("{gfx3d.skin_wrap(c, 0.35)} {gfx3d.skin_wrap(c, 0.12)} {gfx3d.skin_wrap(c, 0.06)}")
```

**std.gfx3d.102** — Cloth. A finish (std.gfx3d.89) with a `sheen`, a color
`0xRRGGBB`, adds to the material's own light the soft shine that fibres
give where a surface is lit and seen at a slant. For the sun and each lamp
the surface gains the light's color times the sheen times
`sheen_light(nap, nl, nv, nh)`, which is
`(2 + nap) * (1 - nh * nh) ^ (nap / 2) * nl * min(4 * nl, 1) / (8 * (nl + nv - nl * nv))`
for the cosines between the normal and the light (`nl`), the eye (`nv`) and
the direction halfway between them (`nh`), and 0 where `nl` is not above 0.
`nap` is `sheen_nap(Finish.sheen_rough)`, 1 over the square of the
roughness (0.5 by default) and at most 20: a low roughness keeps the shine
to the rim, 1 spreads it over the surface. The sheen counts by the finish's
share of the place and by `finish_share` there (`sheen_in`), so far away
the surface is the plain material to the bit; it is as shadowed as the
light it comes from. The factor `min(4 * nl, 1)` lets it start flat where
the surface turns from the light. What the fibres send to the eye is taken
from the surface's own color, which keeps `1 - s * sheen_loss(nap, nv)` of
the sun's and the lamps' light, `s` the largest channel of the sheen there and `sheen_loss`
the share `sheen_light` comes to over every direction of light:
`(0.187 + 0.235 * q) * (1 - nv) ^ (1.052 * q - 0.092) + 0.106 / max(nap, 1)`
with `q` the square root of `nap`, at most 1. Of the light around the place
(the two-color sky's or the probes', std.gfx3d.44 and std.gfx3d.94) the
surface gains that light times the sheen times `sheen_loss(nap, nv)`: all
that the fibres send to the eye of a light from every side. A mirrored
environment adds no sheen of its own. The three renderers draw the same
picture. *(ADR 1813)*

```ail rules=std.gfx3d.102
use std.gfx3d

fn main()
    nap := gfx3d.sheen_nap(0.5)
    # Head on, and lit and seen at a slant.
    print(gfx3d.sheen_light(nap, 1.0, 1.0, 1.0) < 0.01)
    print(gfx3d.sheen_light(nap, 0.3, 0.3, 0.3) > 0.2)
```

**std.gfx3d.113** — The soft edge of a cut-out, for hair. A solid cut-out
(std.gfx3d.25) whose `finish` (std.gfx3d.89) has a `fringe`, from 0 to 1, is
drawn as before, and then its soft edge: after the solid items, those items
once more, the furthest first by `Instance.at`, each in its place among the
see-through items (std.gfx3d.152). In that second draw a pixel
where the picture's alpha is under the `cutoff` and above 0 is laid over what
is behind by `fringe_share`, which is
`alpha / cutoff * fringe * finish_share(pixels, near)`, wherever nothing drawn
before is nearer; it writes no depth. So the edge is whole where it meets
the solid part and falls away with the picture's alpha, and far away
(`finish_share` 0) the item is the plain cut-out to the bit;
`Scene.fringed` leaves out an item whose place has under a quarter of `near`
in pixels a metre. On a GPU the second draw also fills the samples that
std.gfx3d.47 left of a pixel on the solid part's edge. Soft edges of one
item are not sorted among themselves. The color of the picture's see-through
pixels shows in the edge: `spread_color(img)` gives each wholly see-through
pixel the color of the nearest pixel that is not, and keeps the alphas. A
picture read past its side takes the other side's alpha, so
the last row and column of such a picture should be clear. The three
renderers draw the same picture. *(ADR 1819)*

```ail rules=std.gfx3d.113
use std.gfx3d

fn main()
    hair := gfx3d.Finish(fringe: 1.0, near: 100.0)
    # At half the cutoff, close by: half see-through. Far away: not drawn.
    print(gfx3d.fringe_share(hair, 0.25, 0.5, 400.0))
    print(gfx3d.fringe_share(hair, 0.25, 0.5, 40.0))
    print(gfx3d.fringe_share(hair, 0.75, 0.5, 400.0))
```

**std.gfx3d.119** — The shine of strands, for hair. A finish (std.gfx3d.89)
with a `strand`, from 0 to 1, adds to the material's own light what strands
lying on the surface give back in two bands across them. The strands run down
the item's picture, along `v`, from their roots at its top; on the surface
their direction `t` is that of growing `v` with `u` kept, made square to the
normal and of length 1, and where the picture's place does not change over the
surface there is no such shine. Worked out like this it is one direction for a
whole triangle, and the bands break at the triangles' edges. `Mesh.combed()`
gives the mesh `strands`, a direction at every vertex, the mean of those of its
triangles by their size; they turn with the mesh's joints and the item, and
`t` is then what they come to between the vertices. Hair of bent strips wants
it. `strands` stand where `colors` do for the shaders, so a mesh has one or the
other: with `colors` they are not used and `combed` changes nothing. An item
with no finish draws a mesh with `strands` as one without. For the sun and each lamp
`strand_light(power, turn, nl, nh, th)` gives two shares, for the cosines `nl`
between the normal and the light, `nh` between the normal and the direction
halfway from the light to the eye, and `th` between `t` and that direction:
`STRAND_WHITE_SHARE` (0.2) and `STRAND_OWN_SHARE` (2) times
`min(4 * nl, 1) * (0.25 + 0.75 * nl)` times the band
`(1 - (th + tip * nh)^2 / (1 + tip^2)) ^ (p / 2)`, and 0 where `nl` is not
above 0. The first has the `tip` `STRAND_WHITE` (0.1), which moves it towards
the ends, and `p` is `power`; the second `STRAND_OWN` (-0.18), towards the
roots, and a quarter of `power`. `power` is
`strand_power(Finish.strand_rough)`, `max(2 / r^4 - 1, 1)` with the roughness
`r` (0.4 by default) kept from 0.2 to 1. `turn` is added to both tips:
`strand_turn` of the green of the item's roughness picture, 0.4 times what it
is over 0.5, and 0 with no such picture; a green that differs from strand to
strand breaks up the bands. The surface gains the light's color times
the first share as a highlight, and times the second as light on it, which
the item's own color then tints. The second also counts by
`strand_kept(c) = (1 - c^2)^2`, `c` being the largest channel of the item's
color times its picture's, kept to 1: nearly all on dark hair, a fifth at 0.75,
since fair hair gives most of the light back without it, and so one `strand`
suits both. Both count by the alpha of the item's roughness picture, 1 with no
such picture, which so says where the hair shines and how much from strand to
strand; load a picture whose alpha varies with `renderer.add_weights`, whose
smaller sizes are plain means. Both count by `strand`, by the finish's share
of the place and by `finish_share` there (`strand_in`), so far away the surface
is the plain material to the bit, and both are as shadowed as the light they
come from. The sky and the surroundings add none. The item's own highlight
stays: hair wants a high roughness or no shine. The three renderers draw the
same picture. A `strand` of 0.45 with a `strand_rough` of 0.4 is a good start.
*(ADR 1827)*

```ail rules=std.gfx3d.119
use std.gfx3d

fn main()
    power := gfx3d.strand_power(0.4)
    # Halfway between light and eye is square to the strand, then along it.
    print(gfx3d.strand_light(power, 0.0, 1.0, 1.0, 0.0).1 > 0.5)
    print(gfx3d.strand_light(power, 0.0, 1.0, 0.0, 1.0).1 < 0.01)
    # Its own color is strongest nearer the roots, the white nearer the ends.
    to_ends := gfx3d.strand_light(power, 0.0, 1.0, 0.995, -0.1)
    to_roots := gfx3d.strand_light(power, 0.0, 1.0, 0.984, 0.177)
    print(to_ends.0 > to_roots.0)
    print(to_roots.1 > to_ends.1)
    # Fair hair keeps little of the second.
    print("{gfx3d.strand_kept(0.1) > 0.9} {gfx3d.strand_kept(0.8) < 0.2}")
    hair := gfx3d.Finish(fringe: 1.0, strand: 0.45, strand_rough: 0.4)
    print(hair.strand)
```

```ail rules=std.gfx3d.88
use std.gfx3d

fn main()
    lamp := gfx3d.PointLight(at: gfx3d.v3(0.0, 2.0, 0.0), reach: 8.0, halo: 0.5)
    eye := gfx3d.v3(0.3, 1.5, 9.0)
    way := gfx3d.v3(0.0, 0.0, -1.0)
    exact := gfx3d.halo_share(eye, way, 30.0, lamp.at, lamp.reach)
    print((gfx3d.halo_march(eye, way, 30.0, lamp) - exact).abs() < 0.000000001)
    print(lamp.halo_marched(0, 0))
    print(lamp.halo_marched(0, 1))
    mut down := lamp
    down.towards = gfx3d.v3(0.0, -1.0, 0.0)
    print(gfx3d.halo_march(gfx3d.v3(4.0, 2.0, 9.0), way, 30.0, down))
```

**std.gfx3d.90** — `Light.contact`, 0 by default, gives the sun the small
shadows its map cannot hold, as of a stone, a collar or a blade of grass
(contact shadows). A pixel of a solid item that faces the sun and that the
shadow map leaves lit walks `contact` world units, under `CONTACT_REACH`
(4), from its place towards the sun, through the depths of the frame before
with the camera matrix that frame was drawn with (std.gfx3d.84). The walk
asks one place for each pixel it covers in that frame, `contact_steps` (8)
at most and `CONTACT_MOST` (16) at the very most: `n` places at `(i + start)
/ n * contact_share(n, pixels)` of the walk, `start` being `shaft_start` of
the pixel (std.gfx3d.62) and `contact_share` the lesser of 1 and `n *
CONTACT_STRIDE (2) / pixels`. The places so lie at most 2 pixels apart from
the walk's start, and a walk that covers more pixels than that is cut short:
a shadow is at most `2 * contact_steps` pixels long however near it is. The
first place that lies more
than `0.004 + CONTACT_SKIN (0.004) * far` and less than `contact *
CONTACT_THICK (0.25) + CONTACT_DEEP (0.01) * far` behind what the frame
showed there, `far` its distance from that camera, and where the walk is
more than `far * MIRROR_CLEAR / (2 h)` (1 pixel of a frame `h` high) above
the surface it left, puts the pixel in shadow: the sun's light and its
highlight are multiplied by `1 - much * contact_end(p)`, `contact_end`
being 1 less a smooth step of `p = (i + start) / n` from `CONTACT_END` (0.6)
to 1. `much`, from `contact_places`, is a smooth step
of the pixels the walk covers from `CONTACT_LEAST` (1.5) to `CONTACT_FULL`
(3): a surface so far that the walk covers under 1.5 pixels asks nothing,
and the shadow comes in smoothly as it nears. A place outside the frame ends
the walk. Nothing is shaded where a camera of that frame was behind either
end of the walk, or where that frame did not show the pixel's own place:
where its depth there differs by more than `0.01 + CONTACT_SAME (0.01) *
far`, as behind something that has moved away or at the edge a turning
camera has just brought in. Only the sun is shaded, not ambient light,
lamps or what is mirrored; light that comes through a leaf from behind
(std.gfx3d.55) is not; veils (std.gfx3d.68) are not; nor is an item drawn
with a `cutoff` (std.gfx3d.25), whose thin edges would speckle, though it
still shades what stands beside it. There is no frame before on the first
frame, after the size changes and after a frame drawn without `contact` or
`mirror_frame`: those frames have no contact shadows, so neither has a
single picture drawn once. The frame after the camera jumps has them only
where it still shows what the frame before showed.
`light.contact_walk()` is 0 when it is off, which it also is at
`contact_steps` under 1 and without sun (`diffuse` 0), and else the steps
plus an eighth of the length: the last number of `Scene.mirror_block`,
which with `contact` alone has a `reach` of 0. A scene without it is drawn
by shaders without this code (`EXTRA_CONTACT`) and keeps no depths, as
before to the bit. With it the frame's depths are kept as for ambient
occlusion (std.gfx3d.45), and a cut-out's depth is exact (std.gfx3d.25).
The renderers agree as closely as on the mirrored frame. A far view, whose
walks are too short to ask anything, still pays for the kept depths and the
larger shader: about 0.2 ms on an RTX 3070 and 0.35 ms on an M2 at 1920x1080.
So a program leaves `contact` 0 in far views and where a frame's time is
tight. *(ADR 1801)*

```ail rules=std.gfx3d.90
use std.gfx3d

fn main()
    mut sun := gfx3d.Light(dir: gfx3d.v3(-0.5, -0.7, -0.3), ambient: 0.3, diffuse: 0.9)
    print(sun.contact_walk())
    sun.contact = 0.4
    sun.contact_steps = 12
    print(sun.contact_walk())
    print(gfx3d.contact_places(sun.contact_walk(), 1.0).0)
    print(gfx3d.contact_places(sun.contact_walk(), 7.5).0)
    print(gfx3d.contact_places(sun.contact_walk(), 90.0).0)
    print(gfx3d.contact_end(0.25))
```

**std.gfx3d.136** — `renderer.add_live_environment(size: 128)` keeps
surroundings (std.gfx3d.50) that show the scene as it is now, six pictures
`size` pixels a side, black at first, and returns their handle for
`Scene.reflections` (std.gfx3d.57).
`renderer.refresh_environment(handle, scene, at, near: 0.1, reach: 30.0,
leave_out: [], cut: false, walls: none)`, called once a frame before the frame, draws them
anew and says whether it drew. A call draws one side as `cube_camera(at,
side, near)` sees it, so six calls are a round; the `at`, `near` and `reach`
of a round are those of its first call. The calls of the next round show the
finished one: the call for side `k`, 0 to 5, takes what is shown `1 / (6 -
k)` of the way to it, so that the sixth lands on it. The first call that
draws, one with `cut`, and one whose scene has a grade where the round's had
none or the other way round, draws all six sides and shows them at once.
A side holds the items of `scene` that come within `reach` of `at`, by a ball
around each, without those numbered in `leave_out`: the shiny thing itself.
It sees 20,000 units far, or `reach` if that is more, and `save_memory`
(std.gfx3d.138) changes nothing of what it holds.
It leaves out an item whose ball is less than a pixel of the side wide, unless it
has a `glow` or an `emissive` map: a lamp stays.
It has the scene's light, background, fog, veils, wetness, wind, sky, light
probes, lying snow and clouds' shadows. It
has no particles, rain, falling snow, grass, ambient occlusion, bloom, puddles,
rain cover, shafts of light, contact shadows or soft shadow edges; items have no
finish (std.gfx3d.89) in it, water neither bends nor tints what lies under it,
and what is shiny in it mirrors `environment`, never the live pictures. An
item shows in it as its `SHOWS_MIRROR` bit says (std.gfx3d.109), whatever its
eye bit says. A frame's shadow map keeps the squares it holds
(std.gfx3d.104): the sides have a map of their own. `prepare` with a scene whose
`reflections` is live makes the pipelines of its sides too. Under a grade (std.gfx3d.39) it holds light from
before the exposure and the tone, up to `LIVE_RANGE` (8) times white, so that
both act once, in the frame that mirrors it, and a lamp keeps its color.
What mirrors live surroundings takes the copy (std.gfx3d.50) that its own
`gloss` or roughness asks for, as if it were dry, and an item that only rain
makes shiny, with no `shine` and no material, takes the blurriest: a wet road
shows the glow of the street, and its sharp mirror is `Scene.mirror_frame`.
After the first call nothing is drawn, and what is shown stays, when the scene's eye is farther
than `reach` from `at`, or no item in the camera's view takes surroundings: a
material, a custom shader, or an item with `shine` or a `roughness` map
under a `Light.mirror`, and any item under a `Light.bounce`. Live
surroundings are for mirroring and, under a `Scene.sky`, for a backdrop
(std.gfx3d.161). A handle that is not from `add_live_environment`, or was
removed, is refused, and so is a live one by `update_environment`. On a GPU the pictures are drawn and mixed where they stay,
and until the GPU has them (std.gfx3d.74) a call draws nothing.
What a call costs: when it draws, one frame of `size` by `size` pixels of the
items within `reach` that show on that side or throw a shadow into it, and a look
through all items; when it does not, only a
look for a shiny item in view, or nothing when the eye is past `reach`.
The call hands its side to the GPU and does not wait for it, and the next
frame does not wait either. `Timings.around_ms` says what the GPU took for the
side before. *(ADR 1845)*

**std.gfx3d.140** — `walls` of `refresh_environment` (std.gfx3d.136) names two
opposite corners of a box with its sides along the axes, between the house
fronts of a street and from the road up to the roofs. What mirrors the live
surroundings then takes what is on the box where its mirrored line meets it:
from the surface's place, moved to the nearest place in the box, along the
mirrored direction to the box, and from the place the shown pictures were
drawn from towards that point. While a round is shown a share at a time, that
place moves by the same shares. A surface up to `WALLS_NEAR` (1) outside the
box does so in full, one `WALLS_FAR` (3) or more outside mirrors as without
walls, and between them the two directions blend by a smooth step. House
fronts and the road that stand on the box are where a flat mirror shows them;
what stands inside it, a car or a person, is shown as if painted on the box.
The box belongs to the call: one without `walls` that draws takes it away.
`Walls.towards(place, way)` is that direction, `scene.walls_in(textures)` the
box of what the scene mirrors, and `walls_block(walls)` its 12 numbers for a
GPU. *(ADR 1850)*

**std.gfx3d.73** — `renderer.set_load_limit(ms)` sets the most milliseconds
of a frame that go to handing new meshes to the GPU. With the limit 0, as at
the start, a frame first hands over every mesh added since the last one. With a
limit a frame prepares and copies meshes, in the order they were added and in
pieces, until the limit is used, and the next frame continues; every frame
does at least one piece. A mesh is drawn, picked and casts shadows from the
first frame after it is there whole; until then an item naming it is not
drawn. `renderer.ready(handle)` says whether the next frame draws a mesh and
`renderer.loading()` how many are still on their way. A mesh replaced by
`update_mesh` while on its way arrives as the new one. The limit is a goal
measured on the clock, not a promise: one piece may take longer. On Vulkan the
card's copying is counted by its bytes, as nothing waits for it (ADR 1888). The CPU's
renderer takes no limit and hands every mesh over at once: `ready` is true and
`loading` 0. *(ADR 1736)*

**std.gfx3d.74** — With a load limit, new pictures are handed to the GPU after
the frame's meshes, in what those left of the limit: whole pictures, in the
order they were added, and one in every frame at least. An item that names a
picture not yet there (its texture, a map, layers or weights) is not drawn;
surroundings not yet there are as none. `renderer.texture_ready(handle)` says
whether the next frame draws with a picture, and `renderer.loading()` counts
the pictures on their way with the meshes. A picture is one piece: a large one
takes its frame past the limit. Without a limit, and on the CPU's renderer,
every picture is there at once. *(ADR 1736)*

**std.gfx3d.75** — `gfx3d.prepared(mesh)` is the mesh with the bytes of its
GPU buffer written, which is most of the work of handing a mesh over; it needs
no renderer, so a program may call it on a task of its own. `add_mesh` and
`update_mesh` take the result like any mesh, and the frame that hands it over
copies the bytes instead of writing them; under a load limit they are copied
in larger pieces. The picture is the same as for the mesh not prepared. A
prepared mesh whose lists changed length afterwards is written again by the
renderer; one changed without that is drawn as it was when prepared, so
`prepared` is called last. The renderer drops the bytes once the GPU has them,
and the CPU's renderer at once. `gfx3d.prepared(mesh, reversed: true)` also
writes the triangles last to first behind the indices, as many bytes again
(std.gfx3d.157):
a device that draws cut-outs' depth first (std.gfx3d.25) needs them for a mesh
drawn with a cut-off, and for a mesh without them makes them in the frame that
first draws it so. The picture is the same either way. *(ADR 1736, ADR 1791)*

**std.gfx3d.157** — A mesh of at most 65,535 vertices has 16-bit indices in
its GPU buffer, and a larger one 32-bit ones: also the triangles that
`prepared` writes last to first (std.gfx3d.75) and those a renderer makes. A
mesh that `update_mesh` takes past that size, or back under it, changes with
it. `mesh_shape(mesh).short` says which. The picture is the same either way.
*(ADR 1930)*

```ail rules=std.gfx3d.157
use std.gfx3d

fn main()
    print(gfx3d.mesh_shape(gfx3d.box(1.0, 1.0, 1.0)).short)
```

**std.gfx3d.158** — `Light.far_shadows`, 0 by default, above `shadow_reach`
(itself above 0) gives the shadow map one square more, the last, that reaches
that far each way from the eye, so that what lies beyond `shadow_reach` has its
shadow too. It needs a camera with an eye. The square is a quarter of the map,
like the others: `shadow_steps` is then at most 3, and 2 with lamps' shadows or
rain. Its texels are `2 * far_shadows / 1024` wide, so a shadow far off is
coarse. A GPU renderer draws it every 32nd frame (`gfx3d.FAR_TURNS`), and
sooner when the sun's held direction (std.gfx3d.104) changes, the camera has
gone an eighth of `far_shadows` from its middle, or the map is laid out anew; a
thing that moves or is added far off has its shadow that much late. The CPU's
renderer draws it every frame. `scene.far_cast()` says whether there is one,
`scene.map_reach()` how far the map goes, and `scene.shadow_steps()` counts it.
*(ADR 1932)*

```ail rules=std.gfx3d.158
use std.gfx3d

fn main()
    mut light := gfx3d.default_light()
    light.shadows = true
    light.shadow_reach = 30.0
    light.far_shadows = 500.0
    cam := gfx3d.camera(gfx3d.v3(0.0, 2.0, 5.0), gfx3d.v3(0.0, 0.0, 0.0), 60.0, 1.0)
    mut scene := gfx3d.scene(cam, [], 0)
    scene.light = light
    print("{scene.far_cast()} {scene.shadow_steps()} {scene.map_reach()}")
```

**std.gfx3d.159** — `Light.shadow_soft`, 0 by default, above 0 makes the edge
of the sun's shadow wider the farther what casts it is from the surface: about
`shadow_soft` for each unit between them, so the foot of a pole is sharp and
its end soft. The sun itself is 0.009; 0.02 shows it better. The map is read at
5 by 5 places 8 texels apart for what casts; where nothing casts far enough
off, and where everything looked at casts, the edge is as without it. Else the
edge is the share of 5 by 5 places over its width, moved from pixel to pixel in
a 4 by 4 pattern (`gfx3d.shaft_start`), which `Scene.smoothing` evens out. It
reaches 16 texels (`gfx3d.SOFT_MOST`) each way at most, so near the eye, where
texels are small, the widest edge is a few hundredths of a unit; a thing much
thinner than 8 texels may keep a hard end. It is the sun's alone, on surfaces:
lamps, the air's shafts (std.gfx3d.62) and grass are as before, and see-through
veils keep the hard edge. `light.softened()` says whether it is on, and a frame
without it runs none of its code. *(ADR 1932)*

```ail rules=std.gfx3d.159
use std.gfx3d

fn main()
    mut light := gfx3d.default_light()
    light.shadows = true
    light.shadow_soft = 0.02
    print(light.softened())
```

**std.gfx3d.93** — `Light.near_bounce`, 0 by default, lets what the picture
shows light what is near it. After the solid items and their ambient occlusion
(std.gfx3d.45), and before the air's light, the see-through items and bloom,
every second pixel each way looks along four walks a quarter turn apart, out to
`Light.near_reach` world units (96 pixels at most). At each of four places a walk
it takes the color there, as light, in the measure that the place rises above all
the walk saw before, seen from the pixel's surface: so nothing is lit through
what stands nearer, and a flat surface lights none of itself. The pixel's color
is multiplied by `1 + near_bounce * got / max(ambient, own)`, where `got` is the
mean of the four walks, `ambient` the ambient light times the brightest channel
of `ambient_color`, and `own` the brightest channel of the pixel's light. A
surface that shows only ambient light so gains what that light alone would have
given; a brighter one gains less. The gains of 4 by 4 places at the pixel's
distance are averaged, and a pixel's share is at most 1 of the color as the
picture holds it. A surface with no ambient light at all stays black. An item
with `shade` false takes no such light where `occlusion` is set (std.gfx3d.112).
Only what is on screen gives light. `Level.near_bounce` is false at `low` and
`medium`. *(ADR 1805)*

```ail rules=std.gfx3d.93
use std.gfx3d

fn main()
    mut light := gfx3d.default_light()
    light.near_bounce = 1.0
    light.near_reach = 2.0
    print(light.near_bounce)
```

**std.gfx3d.94** — `std.gfx3d.probes` holds light that has bounced. `grid(origin,
spacing, nx, ny, nz)` is a box of evenly spaced probes and `probes(grids)` the
probes of at most 4 boxes. `inside(lo, hi, spacing)` is the box for the room
whose air lies from `lo` to `hi`, its outer probes a quarter of `spacing` inside
the walls. A cell whose eight probes are traced and see one another takes their
light by nearness alone; elsewhere each probe also counts by whether the surface
faces it and whether something stands between. `world(meshes, scene)` is what their rays meet: the
scene's items that are not see-through, posed or swaying; build it again when
one of them moves. `fill(world, scene, most)` traces up to `most` waiting
probes under the scene's sun, sky, lamps and glows, and `settle(dt)` moves what
is shown towards what was traced: call both, as light bounces from what is
shown. `trace` changes nothing, so it can run in a task, and `put` takes its
result. `changed(lo, hi)` makes the probes within two spacings of that box wait
again and the rest of their boxes even out after them; `changed_all` after the
sun moved; `order(camera)` puts those the camera sees first. A probe is mixed
with the scene's ambient light until traced 8 times (`ready()` is how much is
shown, from 0 to 1) and rests after 32 passes. `save()` is what is shown as
bytes, and `load(bytes)` gives the probes back, or `none`. A renderer takes a
copy with `add_probes`, `update_probes` replaces it, and `Scene.probes` names
it: where a box holds a place (up to half a spacing past its outer probes,
fading out over the next), the probes' light stands in for the ambient light of
lit items, items with a shader included. Only the light of the
place is replaced: what an item gives off itself (`Instance.glow`) is added as
without probes, and a mirrored sky (std.gfx3d.48) holds none of it. A scene
without probes is drawn as
before. A place in a cell that is not clean costs a graphics card more, so a
game lays its grids inside its rooms where it can. *(ADR 1806)*

**std.gfx3d.149** — `probes.in_the_open(grid, sides, share)` is the probes of
one box with nothing between them, for a program that works their light out
itself: `sides` holds 18 numbers for each probe, red, green and blue from +x,
-x, +y, -y, +z and -z, and `share`, over 0 and up to 1, how much of the ambient
light they replace. None waits to be traced and every cell is clean, where the
box fits a graphics card's picture (`grid.fits_card()`: at most 341 probes
along x and 2048 along y and z). `renderer.update_open_probes(handle, grid,
sides, share)` draws as `update_probes(handle, in_the_open(grid, sides,
share))` does, at the cost of one look at each number and without making the
probes, so a frame can call it; the box may differ in size and place from the
one the handle had. It fails with std.gfx3d.149 where `sides` or `share` have
another length or the box does not fit, and with std.gfx3d.94 for a handle
there is none of. *(ADR 1875)*

**std.gfx3d.153** — On Metal, probes whose cells are all clean
(std.gfx3d.94) are drawn with a mesh shader that does not hold the sum for the other
cells, which costs a card time by being there. `probes.walled()` says whether
a cell is not clean, or not yet traced; the renderer asks it of the probes it
is given and picks the shader by itself, and both show the same picture for
clean cells. Only `prepare` of a scene whose cells are all clean makes the
pipelines without the sum, together with those that hold it, so a wall that
goes up or comes down in play makes none, and a scene that has walls when it
is prepared, or is drawn without `prepare`, pays nothing for them and keeps the
sum. *(ADR 1885)*

**std.gfx3d.95** — `Scene.grass` is a list of `Grass` fields, empty by
default; a scene without one is drawn as before, to the bit and at the cost
it had. A field grows on a `Ground`, kept by `renderer.add_ground(ground)`
and named by the handle that returns: `gfx3d.ground(heights, across, size,
cover:)` is a square of `size` units with `across` heights along a side, row
by row from its corner, and `cover`, a picture stretched over it, whose
colour tints the blades and whose alpha scales their height (0 grows none).
`renderer.set_ground(handle, ground)` puts another ground in its place under
the same handle, for land a program reshapes, and
`renderer.release_ground(handle)` lets it go: a field that still names it
has no blades, and the handle is not given again. Both are safe while the
GPU still draws the frame before.
A renderer keeps all grounds in one buffer of at least `GROUND_ROOM` words
(8 MB) and hands the GPU the words (`ground.parts()`) of those that changed,
no others: `GroundPlaces` puts each at a free place, and one let go is free
again `GROUND_REST` (2) frames later, so nothing waits for the GPU. Only
grounds that no longer fit make a new buffer, twice as large as they need.
The pipelines of grass are made by `renderer.prepare` for a scene with a
field, or else in the first frame with one.
`ground.height_at(x, z)` is the height between the four heights around a
place, and the slopes along x and z. The field's `at` is where the ground's
corner stands. The ground is cut into squares of `GRASS_TILE` (8) units, and
a square holds `Grass.blades()` blades, `density` a square unit and at most
`GRASS_MOST` (262144). Blade `i` of square `tx`, `tz` is `scene.grass_blade(field,
ground, tx, tz, i)`: its place is `grass_place(grass_seed(tx, tz), i)`,
65536ths of the square, every fourth blade in the same quarter of it and
every sixteenth in the same quarter of that, moved by `grass_shift`, up to 0.35 of the blades'
spacing each way, so that they stand in no rows, and `grass_hash` gives its height (0.6 to 1.4 of
`height`), turn, lean, shade and flutter. With `tufts` (0 to 1, 0.3
unless the field says otherwise) blades gather: `grass_tuft(x, z)` is the
middle of the tuft a place belongs to, the nearest of one middle anywhere in
each cell of `GRASS_TUFT` (0.32) units, looked for in the four cells around
the place, and a number of its own; a blade stands `tufts` times half the
way to it, is up to `tufts` times 0.6 taller or shorter by that number, and
leans out from the middle by `GRASS_SPLAY` times `tufts` a unit. These are sums on whole numbers
under 2^20, which every renderer works alike, so the same place grows the
same blade whatever the camera, and squares meet without a seam. With `d`
from the camera to the root, the field draws the share `min(1, near / d)` of
its blades (`Grass.share`; `near` is 5 unless the field says otherwise; from
`thin_from` units on, 15 and 0 for never, times `min(1, thin_from / d)` as
well), so `density` (1200) is the number close by. They are the lowest
numbers, each `grass_widen(share)` as wide, the share to the power -0.75, so
the grass covers less far off, where the ground has its colour
(std.gfx3d.115); the last tenth of them (`GRASS_GROW`) rise from
nothing as the camera nears, and over the last fifth of `reach`
(`GRASS_SINK`) blades sink into the ground and take the colour `far`. Past
`reach` nothing is drawn. A blade is a strip of `points` points (9, 5 or 3;
`blade_share`, `Blade.point`) from `root` colour to `tip`, bent as it
leans; its foot is the colour `far`, the ground's, in the ground's light,
and a quarter of the way up it is the blade's own. Grass changes the ground
it stands on (std.gfx3d.115), and a blade's foot loses the share `floor`
(0.5) of its light the same way. With
a `floor` under 0.5 the blade's low colour moves from `root` towards `far`,
half the way at 0, since a root that dark suits only a darkened ground. For a world drawn curved, `Grass.curve` draws a blade
lower by `curve` times the square of its root's level distance from the
camera (`Blade.sunk`), as the game lowers its ground. Only the picture
sinks: the root, and with it the light, the shadow and the haze, stay where
they were, so a shadow's edge on the grass meets the one on the ground. `grass_patch(x, z)` is how
dry and how tall the grass is around a place, numbers that change slowly
over patches of `GRASS_PATCH` (6) units: with `patchy` (0 to 1) the height
follows it, blades turn towards the colour `dry` by its square, and one
blade in 32 is dry anywhere. The wind leans it by `sway` times the gust at its root
(`Scene.gust`, std.gfx3d.42) and flutters it. Its light is worked out once
a point (`scene.grass_shown`): the sun on its face, the share `through` of
it from behind (and, the wider a thinned blade is, more of the mean of
that over every turn a blade may have, which is what the many it stands for
would show), half of it the ground's own light and all of it as the blade
sinks, the sky's and the ground's light, the sun's shadow at its root
where the renderer has one, the grade (std.gfx3d.39) and fog
(std.gfx3d.38). `Grass.glow` adds to the scene's ambient light for the
field as an item's `glow` does. The mean colour of a patch of grass is the
same at any distance: a look along the ground sees only tips, and a look
down sees roots and ground between them, so each blade is evened.
`Grass.thick()` is how many blades a level look meets in a unit of height
close by (blades a square unit times width, height and `GRASS_CROSS`, 0.8;
where the share `s` is drawn, `s * grass_widen(s)` of it), the
look sees the tangent of its slant to the ground over that deep into a
blade's height, and `grass_seen(deep)` is what it then sees: the share of
the fall from tip colour to root colour and the share of the ground. To
every point of a blade is added the mean seen at `GRASS_SEEN` (0.35 of the
height, a look at grass a few steps off) less the mean seen at its own
slant (`Blade.even`), nothing where the look is steeper than that, and
none of it once the blade has sunk into the ground. `scene.grass_tiles(grounds)` is the squares a renderer
draws: those within `reach` that may be in the picture, each with the
blades its nearest place keeps (`count` of them: `first`, `first + step` and
so on; a square within `GRASS_QUARTERS`, 16, units comes in quarters, and a
quarter within half of that in quarters again) and with 9 points within `GRASS_CLOSE` (5)
units, 5 within `GRASS_MID` (15) and 3 beyond, less where `Grass.points` or
`detail` says so. `Timings.blades` and `blade_points` count what was sent
(`grass_sent`). A GPU makes each blade in its vertex shader from the frame's
floats (`scene.grass_block`) and the grounds' words (`ground_words`), one
draw a square or part, all its blades one indexed list of triangles, solid, before the scene's items. At most `GRASS_FIELDS` (20)
fields are drawn. Blades are thinner than a pixel, so the renderers agree
in the mean colour of a block of pixels and not pixel by pixel. *(ADR 1807, ADR 1826)*

```ail rules=std.gfx3d.95
use std.gfx3d

fn main()
    land := gfx3d.ground([0.0, 0.0, 2.0, 2.0], 2, 16.0)
    y, _, slope := land.height_at(8.0, 4.0)
    print("{y} {slope}")
    field := gfx3d.Grass(ground: 0, at: gfx3d.v3(0.0, 0.0, 0.0), density: 100.0)
    print(field.blades())
    camera := gfx3d.camera(gfx3d.v3(8.0, 2.0, -4.0), gfx3d.v3(8.0, 1.0, 8.0), 60.0, 1.0)
    mut scene := gfx3d.scene(camera, [], 0x000000)
    scene.grass = [field]
    tiles := scene.grass_tiles([land])
    blades, points := gfx3d.grass_sent(tiles)
    print("{tiles.len()} {blades} {points}")
    if blade := scene.grass_blade(field, land, 0, 0, 0)
        print(blade.root.x < 8.0 and blade.tall > 0.0)
```

**std.gfx3d.96** — Each of the sun's squares of the shadow map
(std.gfx3d.43) draws what lies over it: a caster whose box, seen along the
light, reaches into that square or a nearer one, however far it is toward the
sun. `Scene.square_rects(lm, squares)` is where each square but the farthest
lies across the light, and `Run.in_square(step)` how many of a draw's records
square `step` draws; a caster left out covers no texel of the square, so the
picture is the same. A lamp's squares and the rain's draw as before.
`AIL_3D_SQUARE_CULL=0` has a GPU draw every caster into every square.
*(ADR 1808)*

```ail rules=std.gfx3d.96
use std.gfx3d

fn main()
    mut light := gfx3d.default_light()
    light.shadows = true
    light.shadow_reach = 36.0
    light.shadow_steps = 3
    meshes := [gfx3d.box(1.0, 2.0, 1.0)]
    boxes := [meshes[0].bounds()]
    items := [gfx3d.Instance(mesh: 0, at: gfx3d.v3(30.0, 1.0, 0.0), color: 0x808080)]
    origin := gfx3d.v3(0.0, 0.0, 0.0)
    cam := gfx3d.camera(gfx3d.v3(0.0, 2.0, 5.0), origin, 60.0, 1.0)
    scene := gfx3d.Scene(camera: cam, items: items, light: light, background: 0)
    mut placed := gfx3d.Places()
    order := scene.draw_order()
    scene.place(mut placed, boxes, [false])
    scene.reach(mut placed, meshes)
    lm := scene.light_matrix(meshes, boxes: boxes, placed: placed, spans: placed.reach)
    squares := scene.shadow_squares(lm, meshes, boxes: boxes, placed: placed, spans: placed.reach)
    rects := scene.square_rects(lm, squares)
    plan := scene.plan_kept(mut placed, order, order, [0], order, rects: rects)
    print("{plan.map[0].in_square(0)} {plan.map[0].in_square(2)}")
```

**std.gfx3d.97** — `gfx3d.pose_chains(cloth, id, mut pose, first, place = none,
mix = 1.0)` turns the joints of a mesh to where the points of garment `id` of
a `chains.Chains` are (std.chains.2). The order of the joints is fixed: one
joint for each link, chain by chain and in a chain from the top, so joint `j`
of chain `c` is `pose[first + c * points + j]`. Each of those matrices must
hold the joint with no movement, the pose the garment's places at rest were
worked out with; it is changed in place. Joint `j` sits at the top of its
link (the chain's root for the first, the point above otherwise) and is
turned by the shortest way from the link's direction at rest to its direction
now, which adds no twist. `place` is the item's `model()` when the chains are
in the world and the mesh is not. `mix` from 0 to 1 is how far the joints go
from rest to the chains: 0 leaves `pose` untouched (std.chains.11). Joints
`pose` does not have are left out. `gfx3d.pack_chains(cloth, id, mut bones,
first, place, mix)` does the same in packed bytes, 64 a joint: sixteen
32-bit floats, column by column. *(ADR 1803)*

**std.gfx3d.98** — `scene.air(speed) chains.Air` is the air for
`Chains.step`: the scene's wind at `speed` metres a second in its level
direction, at the scene's `time` and with the scene's gusts (`Scene.gusting`),
so cloth gusts in time with the leaves the same wind sways (std.gfx3d.42). The length of `Scene.wind` is how far things
bend and not a speed, so the speed is given. Still air without a wind.
*(ADR 1803)*

**std.gfx3d.103** — `Instance.shadow_mesh` names a mesh that the shadow map
draws in place of `mesh`, with the item's place, size and turns, in the sun's
squares, the lamps' and the rain's. It casts solid, without the `cutoff` test;
it bends by the item's `pose` when it has joints and moves in the wind as
`mesh` would. The picture's surface stays `mesh`, so what of it lies inside
the shadow mesh is in its shadow. The map's squares are fitted to `mesh`'s
box: what of the shadow mesh reaches outside it may be left out of a square.
A handle that names no mesh, or one not yet on the card (std.gfx3d.73), casts
nothing. `casts` false, or no mesh of its own, casts nothing with it.
`scene.cast_mesh(n)` and `scene.cast_holed(n)` say what item `n` casts with.
*(ADR 1808)*

```ail rules=std.gfx3d.103
use std.gfx3d

fn main()
    origin := gfx3d.v3(0.0, 0.0, 0.0)
    cam := gfx3d.camera(gfx3d.v3(0.0, 2.0, 5.0), origin, 60.0, 1.0)
    tree := gfx3d.Instance(mesh: 0, at: origin, color: 0x408040, cutoff: 0.5, shadow_mesh: 1)
    scene := gfx3d.scene(cam, [tree], 0)
    print("{scene.cast_mesh(0)} {scene.cast_holed(0)}")
```

**std.gfx3d.104** — `Light.shadow_turns`, 1 by default, above 1 with shadow
steps (std.gfx3d.43) has a GPU draw the nearest square of the shadow map
every frame and each other one every second frame, or third with 3 or more.
A square held from before is read as it was drawn, so shadows stay where they
were in the world as the camera moves. All squares are drawn when the number
of squares, the reach, the casting lamps, the meshes or pictures change; one
when the camera has gone an eighth of its half width from its middle; and one
but the farthest when a caster over it moved, bends, was added or was taken
out *(ADR 1933)*.
The map is drawn along one direction of the sun until the sun has turned so
far that the end of a shadow cast by a thing 10 high would move a texel of the
nearest square (less the lower the sun stands: in the square of the sine of its
height over the ground), then along the new one, every square again; the light on surfaces follows the
sun at once. In the farthest square a moving thing's shadow may be a frame or
two late, so a moving figure's shadow out there steps at half or a third of
the frame rate (with a reach of 40 a walker lags under a third of a texel, a
runner a texel or more), and wind (std.gfx3d.42) does not redraw a square. The CPU's
renderer draws every square every frame. `scene.turn_squares` is what the
GPU renderers ask: it gives the squares to read and in `SquareKeep.draw` those
to draw. *(ADR 1808)*

```ail rules=std.gfx3d.104
use std.gfx3d

fn main()
    mut light := gfx3d.default_light()
    light.shadows = true
    light.shadow_reach = 36.0
    light.shadow_steps = 3
    light.shadow_turns = 2
    cam := gfx3d.camera(gfx3d.v3(0.0, 2.0, 5.0), gfx3d.v3(0.0, 0.0, 0.0), 60.0, 1.0)
    mut scene := gfx3d.scene(cam, [], 0)
    scene.light = light
    print(scene.shadow_turns())
```

**std.gfx3d.106** — `use std.gfx3d.detail`: how much detail a thing gets, by
its size on the screen. `detail.detail()` is the state of one view.
`d.kind(Kind(from, slots = [], weight = 1.0))` names a sort of thing: `from`
has, finest level first, the pixels tall from which each level is worth
drawing, and a thing smaller than the last is at level `from.len()`, not
worth drawing. `d.view(scene, height, dt)` is called once a frame before the
picks. `d.pick(kind, id, at, size, loaded = 0, seen = true)` gives the
`Choice` for a thing `size` metres tall at `at`: its size is `size` times
`scene.detail_at(at, height)` (std.gfx3d.89), with the quality to the power
`weight`. The rules:

- A level changes only when the size is 15% past its limit, after half a
  second at the level before, and at most 10 things change in a frame and 16
  fade at once, the largest first. `Choice.was` is the level it fades from and
  `mix` the share of `level`, 1 after 0.3 seconds: the items of `was` are
  drawn with `fade: mix` and those of `level` with `fade: mix - 1`
  (std.gfx3d.108).
- `loaded` is the finest level the program has ready; a finer one is not
  chosen. `d.wants(most = 8)` lists the things that would be finer, largest
  first, one out of view at half its size.
- `slots[level]`, when over 0, is the most things at that level or finer:
  the largest in view get the places, and a newcomer takes one only when a
  quarter larger than who holds it. A thing out of view (`seen` false, or not
  picked) holds its place against those in view for 0.2 s; after that it keeps
  it only while nobody in view wants it, for a second at most.
- With `seen` false a thing keeps its level for a second and is then at the
  coarsest level that is drawn. Each pick with `seen` true starts the second
  again, so a thing that steps in and out of cover at an edge
  (`renderer.hidden_items()`, std.gfx3d.78) keeps its level. `Choice.shadow`, the level for its shadow,
  goes on by its size and changes only when two levels from the thing's or a
  quarter past a limit.
- A thing not seen in the frame before, or never, is in its first frame in
  view at the level its size asks for, with no fade and outside the count of
  changes: nothing of it was on the screen. Where that level is not loaded or
  has no free place it takes the finest that is, and fades on from there.
- A thing not picked is out of view, and forgotten after two seconds.
- When the eye moves more than 2 m in a frame or the zoom changes by more
  than a quarter, every pick of that frame takes its level at once with no
  fade; for a kind with `slots` so does the next frame, when the places have
  gone to who is in view now.

`d.reach(kind, level, size)` is the distance in metres within which a thing
is worth drawing at `level`, for cells and merged meshes. A kind that is not
there gives level 0 and reach 0. An `id` names a thing within its kind: a
person's face and clothes are two kinds picked with the same `id`, each with
its own limits, places and levels. *(ADR 1815)*

```ail rules=std.gfx3d.106
use std.gfx3d
use std.gfx3d.detail

fn main()
    mut d := detail.detail()
    people := d.kind(detail.Kind(from: [150.0, 20.0, 12.0, 4.0]))
    eye := gfx3d.v3(0.0, 1.6, 0.0)
    scene := gfx3d.scene(gfx3d.camera(eye, gfx3d.v3(0.0, 1.6, -1.0), 90.0, 1.5), [], 0)
    d.view(scene, 1080.0, 1.0 / 60.0)
    near := d.pick(people, 1, gfx3d.v3(0.0, 1.6, -1.0), 0.5)
    far := d.pick(people, 2, gfx3d.v3(0.0, 1.6, -30.0), 0.5)
    print("{near.pixels:.0} {near.level} {far.pixels:.0} {far.level}")   # 270 0 9 3
```

**std.gfx3d.107** — The budget of a `detail.Detail` steers the quality by the
time frames take. `d.pace(ms)` gives the wanted time between frames (16.7
for 60 pictures a second; 0, as at first, turns the budget off).
`d.spent(frame_ms, work_ms = none, loading = false)` is called once a frame
with the time from the frame before to this one on the clock and, when the
program knows it, how long the frame's work took without the wait for the
screen. `loading` says that a mesh, a picture or a pipeline was loaded or
made in the frame.
`d.quality()` is what the program writes to `Scene.quality`: 1 at first,
from 0.5 to 2.

Every half second the reading that nine tenths of the frames are no longer
than is judged. Frames over 1.08 of the wanted time, or work over the wanted
time: the quality is multiplied by 0.9. Work under three quarters of the
wanted time for 3 seconds: by 1.03; under 0.6 of it: by 1.1 after every
judgement. The first second after `pace` is left out, and so are frames with
`loading` and the 3 after them, until loading has gone on for 3 seconds
without a pause.

Lowering that does not help is given back: when the lowest quality makes, or
by the work so far would make, frames less than a tenth shorter than they
were when the quality began to go down, what is slow is not the pictures. The
quality goes back to where it was and is left there for 30 seconds, doubled
each time up to 300, unless frames get a quarter longer. With no
`work_ms`, frames in step with the screen say nothing against room, so the
quality rises the same way; a rise that is followed by frames too long is
taken back, and the quality is not raised past that value for 30 seconds,
doubled each time up to 300. The 3 readings after a change are left out. A
GPU's report of its own time is not used: it covers parts of two frames
where frames overlap (std.gfx3d.29) and grows when the GPU slows its clock.

`d.hold(q)` holds the quality and `d.hold(none)` lets it go; `AIL_DETAIL=N`
in the environment holds it at `N` from the start, for pictures that must
repeat. `d.cost_at(q)` is what a frame's work would take at quality `q`, by
a straight line through the last readings with `work_ms`, or `none` while
they are fewer than 6 or too alike in quality: a program drawing at a slower
pace asks it whether the faster one would fit. *(ADR 1815)*

```ail rules=std.gfx3d.107
use std.gfx3d.detail

fn main()
    mut d := detail.detail()
    d.pace(16.7)
    for _ in 0..60
        d.spent(33.4, work_ms: 20.0)
    print("{d.quality() < 1.0} {d.cost_at(1.0) == none}")   # true true
```

**std.gfx3d.108** — `Instance.fade`, from -1 to 1 and 0 by default, leaves a
fixed pattern of pixels out of the camera's picture: `fade` rounded to
sixteenths says how many of every sixteen, in a pattern four pixels each way
that stands still on the screen. Under 0 the pattern is taken from its other
end, so an item at `f` and one at `f - 1` in the same place fill every pixel
once: one level of a thing going while the next comes, with nothing blended
and nothing sorted. At 1 and at -1 nothing of the item is drawn. Its shadow
is as without a fade, so of two levels one casts (std.gfx3d.109). The three
renderers leave out the same pixels (`gfx3d.fade_hides`). A fading item hides
nothing (std.gfx3d.78); a ground of layers, a sky and a veil have no fade.
*(ADR 1816)*

```ail rules=std.gfx3d.108
use std.gfx3d

fn main()
    at := gfx3d.v3(0.0, 0.0, 0.0)
    going := gfx3d.Instance(mesh: 0, at: at, color: 0xc04020, fade: 0.25)
    coming := gfx3d.Instance(mesh: 1, at: at, color: 0xc04020, fade: 0.25 - 1.0, casts: false)
    mut both := 0
    for y in 0..4
        for x in 0..4
            if gfx3d.fade_hides(going.fade_code(), x, y) == gfx3d.fade_hides(coming.fade_code(), x, y)
                both += 1
    print("{going.fade_code()} {coming.fade_code()} {both}")   # 4 28 0
```

**std.gfx3d.109** — `Instance.shows` says where an item is drawn: the sum of
`gfx3d.SHOWS_EYE` (1), the camera's picture; `SHOWS_SHADOW` (2), the shadow
maps of the sun and of lamps; and `SHOWS_MIRROR` (4), surroundings drawn from
the scene. 7 by default. An item without the eye bit is not in the picture,
hides nothing (std.gfx3d.78) and is not picked (std.gfx3d.6), and its shadow
falls as before; one without the shadow bit casts none, as with `casts`
false, which still means no shadow whatever `shows` says. Outside the item's
own pixels a picture with the item for the shadow alone is the picture with
the whole item. *(ADR 1816)*

**std.gfx3d.128** — `Instance.edge_on`, 0 by default, leaves a cut-out
(std.gfx3d.25) out of the camera's picture where it is seen almost edge-on: a
picture on a card seen that flat smears into streaks. It is a sine, that of
the angle between the surface and the line of sight, rounded to one of 1/32 to
15/32 when over 0; 0.25, about 14 degrees, suits most plants. A pixel seen no steeper than that
is left out whatever its alpha; from there to one and a half times it the
cut-off rises from 1 down to the item's own and the pixel is covered in
proportion (`gfx3d.edge_share`), so a card goes softly, its leaves shrinking,
and one near the eye may go at one end only. A renderer without coverage
leaves out what would be covered less than half. A soft edge (std.gfx3d.113)
goes in the same proportion. The surface is that of the
triangle as drawn, bent and swayed, and not that of its normals. Shadows,
picking and hiding are as without it, and so is an item with no `cutoff`, a
veil, a ground of layers and a sky. It suits cards that face all ways, as in a
crown or a tuft: cards that all face one way are all gone from their edge.
A scene without such an item pays nothing. One with it pays in every pixel of
those cards: a wood with all its trees at 0.25 takes 0.80 ms more of a frame on
an M2 at 1920x1080 (4.01 for 3.21), 0.13 ms on an RTX 3070 at 2560x1440. So
give it to the trees that stand near, where the streaks show.
*(ADR 1836)*

```ail rules=std.gfx3d.128
use std.gfx3d

fn main()
    leaves := gfx3d.Instance(
        mesh: 0,
        at: gfx3d.v3(0.0, 0.0, 0.0),
        color: 0x4a7a32,
        cutoff: 0.5,
        edge_on: 0.25,
    )
    step := leaves.edge_step()
    print("{step} {[gfx3d.edge_share(step, s) for s in [0.1, 0.25, 0.3125, 0.375, 1.0]]}")   # 8 [0.0, 0.0, 0.5, 1.0, 1.0]
```

**std.gfx3d.110** — `Texture.blocks` is 0 for plain pictures, four bytes a
pixel, or `BC7` or `BC5`: then each picture's `pixels` are its blocks of 4 by 4
pixels, 16 bytes each, row by row, its `width` and `height` still in pixels.
`gfx3d.packed(texture, blocks)` makes them from every picture and size, as
BC7 (color with alpha) or BC5 (red and green alone, for normal maps), and
`gfx3d.unpacked` gives the plain pictures back. Blocks made elsewhere are
taken as they are. `add_prepared` and `update_prepared` hand them to a GPU
that reads them (`renderer.reads_blocks()`), where they take a quarter of the
memory; for the CPU's renderer and a GPU that does not, or with `AIL_3D_BC=0`,
they are unpacked. A normal map whose blue is 0, as a BC5 map is read, has its
blue worked out from the normal's length. `packed(texture, BC7, quick: true)`
makes blocks of mode 6 alone, one line through each block's colors and alpha,
for pictures made while a program loads: a little farther from the picture, and
alpha 255 and 0 still kept. BC5 is packed the same either way. Surroundings (std.gfx3d.50) stay
plain. Packing is lossy and slow next to a frame: do it when the game is built
(std.gfx3d.111). A card may draw its first half second with pictures in blocks
slowly, so draw those frames behind a loading screen. *(ADR 1817, ADR 1857)*

```ail rules=std.gfx3d.110
use std.gfx3d
use std.image

fn main() ! image.ImageError
    img := image.solid(8, 8, 0x808080ff)?
    made := gfx3d.packed(gfx3d.texture(img), gfx3d.BC7)
    print(made.levels[0].pixels.len())
```

**std.gfx3d.111** — `gfx3d.texture_bytes(texture)` is a texture, packed or not,
as bytes for a file, and `gfx3d.texture_from(bytes)` reads it back without
making its sizes or blocks again. Bytes that are not such a texture, or that
end early or go on after it, are a `gfx3d.TextureError`. Surroundings are not
written. *(ADR 1817)*

```ail rules=std.gfx3d.111
use std.gfx3d
use std.image

fn main() ! image.ImageError | gfx3d.TextureError
    img := image.solid(8, 8, 0x808080ff)?
    data := gfx3d.texture_bytes(gfx3d.texture(img))
    again := gfx3d.texture_from(data)?
    print(again.levels.len())

```

**std.gfx3d.115** A field of grass with a `floor` over 0 changes the colour
of what is drawn where it grows, in the renderer's own shading and with no
shader on the item: a pixel in the field's square, on its ground or up to
`GRASS_OVER` (0.3) units above it (fading out over that height, below the
ground counted as on it), keeps of its lit colour the share
`gfx3d.grass_under(fields, block, grounds, place)`, before what it gives
off, the tone and the fog. Close to the camera that is `1 - floor`, the
ground between the stalks that shade it; from half the field's `reach` on
it is `scene.grass_far(field)`, the mean colour of the field's far blades
as a share of the ground's colour `far`, red, green and blue; between the
two it changes as `grass_floor_light` does (`grass_ground`). That holds for
ground of the colour `far`; on any other the grass's colour lies over it by
its share and takes only the ground's brightness (`gfx3d.grass_over`,
`GroundColor`), so grass is green on brown ground too. The ground
keeps that colour past `reach`, so a field ends in no line: the mean colour
of a patch seen from 5 to 150 units is within 8 levels of 255. The share is
taken by how much grows there, the cover's alpha between its four nearest
pixels (`Ground.cover_share`), so a path or bare earth of the cover keeps
its colour, and so does a pixel outside every field's square or of a veil.
What stands on the ground rather than being ground keeps its colour too
(`Instance.stands(bends)`): a cut-out (`cutoff` over 0, without `layers`) and
an item drawn by its mesh's bones. Other items take the ground's colour also
while they fade or are see-through.
A blade's foot, the colour blades sink to and their evened mean follow the
same sums. In a wet scene (std.gfx3d.49) that ground, by the same share
(`gfx3d.grass_lawn` gives both), holds no film of water, no puddle and no
rings, and darkens by `WET_LEAF` (0.5) of what bare ground loses (`soaked`
with `lawn:`); the blades darken as much and mirror nothing, so rain draws
no line where they end. Blades under a roof (std.gfx3d.85) darken too.
A pixel finds its field through a grid of 8 by 8 cells over the
fields' squares (`Scene.lawn_grid`, written into `scene.grass_block`), not
by a loop: where two fields' squares share a cell the first in
`Scene.grass` has it. For a curved world (`Grass.curve`) the height is
taken as the blades are drawn. `Scene.lawned()` says whether any field
does this; then the scene is drawn by the lit shaders with the effect
`EXTRA_LAWN`, built ahead like the others (std.gfx3d.63), and a scene
without such a field runs none of its code and draws the picture it drew.
With `floor` 0 a field leaves the ground as it is drawn. *(ADR 1822, 1893)*

```ail rules=std.gfx3d.115
use std.gfx3d

fn main()
    land := gfx3d.ground([0.0, 0.0, 0.0, 0.0], 2, 256.0)
    field := gfx3d.Grass(ground: 0, at: gfx3d.v3(0.0, 0.0, 0.0))
    camera := gfx3d.camera(gfx3d.v3(128.0, 1.7, 10.0), gfx3d.v3(128.0, 0.0, 30.0), 60.0, 1.0)
    mut scene := gfx3d.scene(camera, [], 0x000000)
    scene.grass = [field]
    print(scene.lawned())
    _, starts := gfx3d.ground_words([land])
    block := scene.grass_block([land], starts, camera.view_proj)
    close := gfx3d.grass_under([field], block, [land], gfx3d.v3(128.0, 0.0, 11.0))
    far := gfx3d.grass_under([field], block, [land], gfx3d.v3(128.0, 0.0, 200.0))
    print(close.y < far.y and far.y < 1.0)
```

**std.gfx3d.116** — `Scene.rain`, 0 by default, from 0 to 1, is rain falling
in the air: thin streaks laid over the picture, after the see-through things
and before the particles, hidden by what is nearer and hiding nothing. At 0
nothing is added and the picture is the same, to the bit.
`rain_drops()` streaks are drawn, `rain` of `RAIN_DROPS` (20,000); the last
64 of a count come in by degrees. They are made from their numbers, so the
scene holds none: each drop keeps its place in the world, falls `RAIN_FALL`
(9) a second, and wraps in a box of its own around the camera's eye,
`RAIN_SPAN` (80) wide or a half, a quarter or an eighth of it (for 8, 4, 2
and 1 drops in 15), so that they are spread about evenly by their distance
out to 40 units. A rain at a stopped `Scene.time` rests. Each takes the share
`Scene.rain_lean` (0.25) of the wind's `RAIN_DRIFT` (4 units a second for
each unit of `Scene.wind`) and leans with the gusts (`Scene.gust`). A streak
shows `RAIN_SHUTTER` (0.06) seconds of its path, `Scene.rain_width` (1.2, at
least 1) pixels wide at any distance. It hides `RAIN_ALPHA` (0.42) of what is behind it near
by and a quarter of that at 40 units, and none within `RAIN_NEAR` (1.3) of
the eye. Each streak has a strength of its own, from 0.55 of that up, and
comes and goes over the outer thirds of its length (`rain_along`). Its color is the sky's light and half the sun's, and that of the
first `RAIN_LAMPS` (4) of `lamps_in_order` where it is, so that a brighter
light for a moment is lightning. The scene's fog dims it as it does anything
else; the rain adds no haze of its own. How far they have drifted is std.gfx3d.155. With `Scene.rain_cover`,
`Light.shadows` and a camera with an eye (`covered()`), a drop under
something that casts shadows is not drawn, by the one texel of the rain's
square (std.gfx3d.85) over it, at the drop's own height, so rain falls in
front of a doorway seen from inside. `rain` does not wet the ground:
`Scene.wetness` (std.gfx3d.49) is set on its own. `rain_drop(rain_block(...),
i)` is one streak as every renderer draws it; the renderers differ at the
streaks' edges. *(ADR 1823)*

```ail rules=std.gfx3d.116
use std.gfx3d

fn main()
    cam := gfx3d.camera(gfx3d.v3(0.0, 2.0, 6.0), gfx3d.v3(0.0, 1.0, 0.0), 50.0, 1.0)
    mut scene := gfx3d.scene(cam, [], 0x000000)
    print(scene.rain_drops())
    scene.rain = 0.5
    print(scene.rain_drops())
    block := scene.rain_block(cam.view_proj, 640, 360)
    print(block[31])
    mut seen := 0
    for i in 0..scene.rain_drops()
        if gfx3d.rain_drop(block, i) != none
            seen += 1
    print(seen > 100)
```

**std.gfx3d.117** — What wears no finish does without the finishes' code.
`Scene.batches` never puts an item that has a finish the scene holds
(`Scene.finished`) or a material that varies (`Scene.worn`, std.gfx3d.163)
into one batch with an item that has neither, though they have
the same mesh and pictures, nor one with a soft edge (std.gfx3d.113) with one
that has none; the batches of the shadow map stay whole. On a GPU a draw of
items without a finish takes the frame's shaders without the code of
finishes, strands, fine relief and drops, so it costs what it does in a scene
with no finish; the picture is the same. `renderer.prepare` (std.gfx3d.63)
makes both sets. *(ADR 1824)*

```ail rules=std.gfx3d.117
use std.gfx3d

fn main()
    cam := gfx3d.camera(gfx3d.v3(0.0, 0.0, 9.0), gfx3d.v3(0.0, 0.0, 0.0), 60.0, 1.0)
    plain := gfx3d.Instance(mesh: 0, at: gfx3d.v3(0.0, 0.0, 0.0), color: 0xffffff)
    mut skin := plain
    skin.finish = 0
    mut scene := gfx3d.scene(cam, [plain, skin, plain, skin], 0)
    print(scene.batches([0, 1, 2, 3]).len())
    scene.finishes = [gfx3d.Finish(scatter: 0x7a3320)]
    print([batch.items for batch in scene.batches([0, 1, 2, 3])])
    print(scene.batches([0, 1, 2, 3], map: true).len())
```

**std.gfx3d.118** — `Mesh.flutter`, empty by default, is for each vertex of a
mesh with `sway` (std.gfx3d.114) how far it shakes in the wind, in the
world's units and at most 0.5, held in steps of `FLUTTER_STEP` (0.002): 0 for
bark, about 0.02 for leaves. A vertex of an item that the wind blows
(std.gfx3d.42) moves across the wind and up and down by that much times
`sin(8 * speed * time + 5.3 x + 7.1 y + 6.1 z)`, of its place before the
wind's lean, with the gusts' `speed`, so that the points of one leaf move
differently. It does so in full up to `FLUTTER_FROM` (20) units along the
camera's view and not at all from `FLUTTER_TO` (40), where leaves would only
flicker. The picture moves; the shadows do not. A mesh without `flutter`, and
a scene without wind, are drawn as before. `scene.fluttered(item, p, q,
amount, depth)` is the point the GPU's shaders make. *(ADR 1825)*

```ail rules=std.gfx3d.118
use std.gfx3d

fn main()
    cam := gfx3d.camera(gfx3d.v3(0.0, 2.0, 6.0), gfx3d.v3(0.0, 1.0, 0.0), 50.0, 1.0)
    mut scene := gfx3d.scene(cam, [], 0x000000)
    scene.wind = gfx3d.v3(1.0, 0.0, 0.0)
    scene.time = 1.0
    leaf := gfx3d.Instance(mesh: 0, at: gfx3d.v3(0.0, 0.0, 0.0), color: 0x60b050, sway: 0.1)
    p := gfx3d.v3(0.3, 1.0, 0.0)
    print(scene.fluttered(leaf, p, p, 0.02, 5.0) != p)
    print(scene.fluttered(leaf, p, p, 0.02, 50.0) == p)
    print(scene.fluttered(leaf, p, p, 0.0, 5.0) == p)
```

**std.gfx3d.121** — `Scene.splashes`, 0 by default, from 0 to 1, is the rings
rain leaves where it lands. `splash_count()` of them are drawn, `rain` times
`splashes` of `SPLASHES` (800), and none without rain or in a scene that is
not `covered()` (std.gfx3d.85): the rain's square says how high the highest
thing that casts shadows is at a place, and a splash lies on it, flat. So
ground that does not cast shadows gets none. It needs flat ground, the four
texels beside its own within `SPLASH_FLAT` (0.07) of its height, so that
leaves, blades and the edges of roofs get none. Each lasts `SPLASH_LIFE` (0.18)
seconds at one place in the world within `SPLASH_REACH` (10) of the eye, and
is a ring that grows to `SPLASH_SIZE` (0.09) and fades, in the color of the
rain's light from the sky and sun. They are drawn after the streaks, hidden
by what is nearer and hiding nothing. `rain_splash(rain_block(...), i, map)`
is one splash as every renderer draws it.

Each hit has, by a hash of its number and turn, its own size (0.6 to 1.4 of
`SPLASH_SIZE`), strength and outline: whole, open on one side or broken in two
(`splash_outline`). Within `SPLASH_NEAR` (4) of the eye, in the first
`SPLASH_SPRAY` (0.45) of its life, it also throws `SPLASH_DROPS` (3) drops up,
each 3 pixels wide, as high as `SPLASH_HIGH` (0.09). *(ADR 1829)*

```ail rules=std.gfx3d.121
use std.gfx3d

fn main()
    cam := gfx3d.camera(gfx3d.v3(0.0, 2.0, 6.0), gfx3d.v3(0.0, 1.0, 0.0), 50.0, 1.0)
    mut scene := gfx3d.scene(cam, [], 0x000000)
    scene.light.shadows = true
    scene.rain = 1.0
    scene.splashes = 1.0
    print(scene.splash_count())
    scene.rain_cover = gfx3d.RainCover()
    print(scene.splash_count())
    print(gfx3d.splash_ring(0.75))
```

**std.gfx3d.122** — `std.gfx3d.simplify` makes coarser meshes from a finished
one. `simplify.levels(mesh, from, off: 1.0, height: 0.0)` takes the limits of a
`detail.Kind` (std.gfx3d.106), in pixels tall, finest first, and gives
`from.len() - 1` values `Coarse`, each made from the one before: the first is
for things under `from[0]` pixels, the second for those under `from[1]`. Each is
off by at most `off` pixels at the largest size it is drawn at, and a border, a
seam or the edge between two colors has moved at most half as far.
`height` is the metres `from` measures; 0 takes the mesh's own height, so give
it for a part of a figure. `simplify.simplify(mesh, pixels: P)` makes one for
things at most `P` pixels tall, and `triangles: N` one of at most `N` triangles;
with both it ends at the one that comes first.

`Coarse.mesh` is a mesh like any other. `error` is how far its surface is off and
`line` how far a border moved, in metres, as the method estimates it. `kept` has
the near mesh's vertex for each of its vertices, whose color, joints and weights
it has; so the same pose bends both. Its place, normal and texture place may
differ a little from that vertex's. A solid box (std.gfx3d.78) and prepared
bytes (std.gfx3d.75) are not taken over.

It may keep more triangles than asked where a step would turn a triangle over or
tear a border or a texture's seam. `gfx3d.tube` and other shapes of flat faces
have such a seam around every face: clear `mesh.uvs` first when no texture goes
on it. Triangles drawn from both sides stay so. Of
eight or more loose open strips narrower than the limit, such as cards of hair,
a share stays and is made wider, so that they cover as much; other loose parts
smaller than the limit go, except when only `triangles` is given. Where two
faces lie closer than the first limit and 1/400 of the height, as cloth and its
lining, the smaller goes: an opaque thing's other face shows from behind too.

Nor does a level have what another loose part of the mesh hides from closer than
two pixels (and 1/20 of the height), as the two would come through each other:
a lining that is a part of its own goes whole; an arm goes under its sleeve and
a skirt under an apron, where every place around is hidden by a part that moves
with it, so that some cloth stays under each edge. A part narrower than 1/50 of
the height, as a strand of hair or a strap, hides nothing. With `opaque: false`,
for a mesh whose texture has holes, what lies under stays and only linings go.

`coarse.laid_on(near, other)` is the level for `other`, a mesh with the vertices
of `near` in the same order and other places, normals, colors or joints: the
next person in the same clothes. It has the same triangles. It takes well under
a millisecond for some thousand vertices, so the levels can be made once, in a
build even; `error` stays what it was on `near`.

`off: 2.0` is the advice for people and their clothes: beside `off: 1.0` at
the size drawn it can't be told apart, with about half the triangles. Keep
`off: 1.0` for buildings: a flat strip up to four pixels wide may go at 2, so
the timbers on a wall vanish and come back. Either way let a change of level
fade (std.gfx3d.106); at once it is seen. Known limits with `off: 2.0`: a dark
notch where a collar folds, and a layer of clothes that comes through the one
over it where the body bends sharply, as a skirt through the lap of an apron.

The result is the same on every computer. It is too slow for a frame: call it
in a task as the mesh loads, or in a build. A mesh without triangles comes back
as it is; positions must be finite. *(ADR 1830)*

```ail rules=std.gfx3d.122
use std.gfx3d
use std.gfx3d.simplify

fn main()
    # A bent tube without a texture, for things under 200 and under 40 pixels.
    path := [gfx3d.v3((n.to_float() * 0.2).sin(), n.to_float() * 0.1, 0.0) for n in 0..40]
    mut near := gfx3d.tube(path, 0.05)
    near.uvs.clear()
    far := simplify.levels(near, [200.0, 40.0, 8.0])
    print(far.len())                                                               # 2
    print(far[1].mesh.triangle_count() < near.triangle_count() / 2)                # true
    print(far[1].error <= 3.9 / 40.0)                                              # true
    print(far[1].mesh.indices.all(|i| i < far[1].kept.len()))                      # true
```

**std.gfx3d.123** — In a wet scene (std.gfx3d.49) an item with a `cutoff`
above 0 and no `layers`, a cut-out such as a tuft or a leaf card, holds no
film of water: its shine, gloss and a material's roughness stay as dry, it has
no puddle and no rings (std.gfx3d.82 and .83), and its color darkens by
`WET_LEAF` (0.5) of what other surfaces lose (`soaked` with `leaf: true`).
Its normals say up where its leaves hang every way, so as a film of water it
would mirror the sun or a lamp from all of a lawn at once. *(ADR 1831)*

Any item says how much of the wetness it takes: `Instance.rain_take`, 1 by
default, down to 0, which stays dry, in 31 steps. With `rain_by_alpha` the
alpha of its `texture` says it at each place, times `rain_take`: none at a
half or under, all at 1, so one picture can hold turf and bare earth. An item
with `layers` has `rain_take` only. What is taken scales the wetness, the
puddles and their rings (`Instance.rain_taken`). The card's record holds the
two as the fraction of where the item's joints start (`rain_code`), exact up
to `RAIN_TAKE_JOINTS` (262144) joint matrices in a frame; an item bending
joints past that takes all of it. *(ADR 1831)*

```ail rules=std.gfx3d.123
use std.gfx3d

fn main()
    left, shine, gloss := gfx3d.soaked(1.0, 1.0, 0.1, 8.0, leaf: true)
    print("{left:.2} {shine} {gloss}")

```

**std.gfx3d.132** — Grass differs by place with a second picture of the
ground, `gfx3d.ground(heights, across, size, cover:, growth:)`, stretched
over it like the cover: red is `Grass.tufts` at the place, green the share of
`Grass.density`, blue how dry the grass is, alpha the share of
`Grass.height` (`ground.growth_at`). Each blade reads one pixel, near the
place it stands before a tuft pulls it and up to `GRASS_MIX` (1) unit aside
by its number, half a pixel where that is more, most of them much less, so
single blades of two kinds stand among each other at their border. Dry blades
take the colour `Grass.dry`, differ more in brightness and are narrower by up
to `GRASS_STRAW_THIN` (0.35); `GRASS_BROKEN` (3) of 8 are broken half the way
up where it is all dry, never one with a seed head. Past half dryness the tallest of nine points carry a seed
head, `Grass.seeds` (0 to 1, 1 unless set) of one blade in six where it is
all dry, narrowing to nothing by `GRASS_HEAD_ENDS` (8) units. Where the
ground keeps grass short, blades lie over more, up to twice as far. A ground
without a `growth` is drawn as before, to the bit, and so is one whose
picture says what the field says.

The ground under grass (std.gfx3d.115) follows: `ground.under_at(x, z)` says
how much of it takes the grass's colour, how dry it is, how much more soil
shows than in the whole field, and how much of `floor` darkens it, less for
short grass, which shades less. Straw lies over the ground under dry grass, by
how dry it is, whatever the ground's own colour.
Dry grass keeps its colour to within a quarter of a pixel of the end of the
cover, so no green shows along a path, and the path keeps its own.

`Grass.blend` (0.7) is how much of the grass's mean colour the ground takes
at twice the `reach` and farther; at `reach`, where the blades end, it takes
all of it, and between the two the ground's own colour comes back in step
with the distance. Dry ground takes all of it anywhere. `Grass.bend` (1) is
how far blades lean over: 0 upright, 2 as long soft grass. `Grass.feet`
(0.5) is how many low blades, as a share of the blades there are, stand
between the others within `GRASS_FEET` (3.5) units of the camera, at most
`GRASS_FEET_TALL` (0.45) of the height, so that a look down meets no soil;
none stand where the density is thin. *(ADR 1840)*

```ail rules=std.gfx3d.132
use std.gfx3d
use std.image

fn main()
    # One field, lush in its west and dry in its east.
    growth := image.image(2, 1, bytes.from_list([0, 255, 0, 255, 255, 90, 255, 200])) else return
    land := gfx3d.ground([0.0 for _ in 0..81], 9, 64.0, growth: growth)
    _, dense, dry, _ := land.growth_at(48.0, 32.0, (0.0, 0.0), 0.3)
    print("{dense:.2} {dry}")
```

**std.gfx3d.134** — `use std.gfx3d.wear` hangs a garment of `std.chains` on
the joints of a body. `wear.worn(mut cloth, garment, mesh, roots, rest, first,
limbs = [], past = 0.0)` adds `garment` to `cloth`; `mesh` is the cloth as the body alone
bends it (std.gfx3d.26), `roots` and `rest` are as `Chains.set` takes them, in
the mesh's space with no movement, and `first` is where the garment's joints
begin. For a `linked` garment that is no `ring`, `past` is how far its cloth
goes on beyond the outer chains, in the ways between two chains, along the
circle through the last three; there it moves with the outer chain's joints.
Its `id` names the garment in `cloth`. Every frame:

- `coat.hang(mut cloth, pose, place = none)` before `Chains.step`: each root
  and place at rest goes where the joints of `pose` take it, blended by the
  weights at the nearest point of `mesh`; the last point of a chain goes by
  the blend of the place above it. `place` is the item's `model()`, the same
  size in all directions, when the chains are in the world.
- `coat.bend(cloth, mut pose, mix = 1.0)` after it: joint `first + chain *
  points + link` becomes that blend at the top of its link, then the link's
  shift and its turn: the shortest way for the link, then about the link until
  the way across, from one neighbouring chain to the other, has turned with
  the cloth. A garment of one chain has only the first. The middle and the lower end of each
  link, the `between` places at those heights and the cloth `past` the outer
  chains are first put out of the limbs, never farther than with no movement; the chains in `cloth` do not
  move with that. `pose` is made longer when it is too short. With `mix` 0 the cloth goes with the body alone.

A `wear.Limb(joint, from, to, wide, narrow)` is a capsule that goes with a
joint of the body, given in the mesh's space with no movement. It is a body of
the garment (std.chains.6), and a place at rest it has moved into is taken out
of it, never farther from its middle line than with no movement; so are the
`Garment.between` places between neighbouring chains of a `linked` garment
(std.chains.13). A joint that `pose` does not have moves nothing.
*(ADR 1843)*

```ail rules=std.gfx3d.134
use std.chains
use std.gfx3d
use std.gfx3d.wear

fn main()
    # A strip of cloth that goes with joint 0, and one chain down its middle.
    mut strip := gfx3d.box(0.2, 1.0, 0.01)
    for _ in 0..strip.vertex_count()
        strip.joints.extend([0, 0, 0, 0])
        strip.weights.extend([1.0, 0.0, 0.0, 0.0])
    mut cloth := chains.chains()
    garment := chains.Garment(chains: 1, points: 2, length: 0.5)
    mut flag := wear.worn(mut cloth, garment, strip, [0.0, 0.5, 0.0], [0.0, 0.0, 0.0, 0.0, -0.5, 0.0], 1)
    mut pose := [gfx3d.Instance(mesh: 0, at: gfx3d.v3(2.0, 0.0, 0.0), color: 0).model()]
    flag.hang(mut cloth, pose)
    cloth.step(1.0 / 60.0, chains.Air())
    flag.bend(cloth, mut pose)
    x, _, _ := cloth.point(flag.id, 0, 1)
    print("{pose.len()} joints, the hem at {x}")   # 3 joints, the hem at 2.0

```

**std.gfx3d.126** — A finish (std.gfx3d.89) with a `soak`, from 0, the
default, to 1, drinks the rain of a wet scene (std.gfx3d.49), as cloth does.
Where it is `s`, the wetness `w` that counts is
`soak_share(wetness, n.y, s) = wetness * (up + s * (1 - up))` with `up = n.y`
held to 0 to 1, so that at 1 every side is as wet as the top. The color is
multiplied by `1 - (0.3 + 0.2 * s) * w` (`SOAK_DARK` is 0.5), the least shine
is `0.5 - 0.25 * s` (`SOAK_SHINE`), `w⁴` in the gloss counts by `1 - s`, and a
material's roughness falls no lower than `0.1 + 0.25 * s` (`SOAK_ROUGH` is
0.35). A cut-out (std.gfx3d.123) takes these by `s` and its own rule by
`1 - s`. A sheen (std.gfx3d.102) is multiplied by `1 - s * w`. `soaked` and
`soaked_rough` take `soak:`. `s` is `soak_at(scene.soaks(item), red)`: the
`soak` of the item's `finish` and of its `finish_over`, each one of 256 steps,
by their shares of the place, whose red the roughness picture holds. It does
not fade with the distance. `rain_take`,
its picture and `rain_cover` (std.gfx3d.85) scale the wetness as for any
item; puddles stay as they are, on what faces up. A veil drinks nothing. The
item's record holds it in the red and green of its color while the scene is
wet. With no `soak`, or in a dry scene, every picture is as without. The three
renderers draw the same picture. About 0.8 suits a coat. *(ADR 1834)*

```ail rules=std.gfx3d.126
use std.gfx3d

fn main()
    # A wall in the rain: water runs off it, cloth is soaked.
    print(gfx3d.soak_share(1.0, 0.0, 0.0))
    print(gfx3d.soak_share(1.0, 0.0, 1.0))
    left, _, _ := gfx3d.soaked(1.0, 0.0, 0.0, 1.0, soak: 1.0)
    print(left)
    coat := gfx3d.Finish(sheen: 0x606878, soak: 0.8)
    print(coat.soak)
```

**std.gfx3d.127** — A finish (std.gfx3d.89) with `beads` above 0 has drops of
water standing on it in a wet scene (std.gfx3d.49): `beads` of their squares
lie side by side across the item's picture, once for each whole step of `u` and
of `v`. `beads_in(finishes, item, red, pixels)` gives the count and the share
of the finish at a place: that of the item's `finish` or `finish_over`, by the
red of the roughness picture, times `finish_share`. The water there is `a =
wetness * share * bead_hold(up)`, where `up` is the height of the surface's own
normal and `bead_hold` goes from 0.15 where it faces down to 1; `rain_take`,
its picture and `rain_cover` scale the wetness as for any item. `bead_slope(u *
beads, v * beads, step, a)`, where `step` is how far the first two move to the
next pixel across or down, the larger, gives `(su, sv, under, rough)`. It adds
two layers of squares, the second `BEAD_FINER` (1.7) times smaller, each turned
its own way. Each square holds at most a drop, its place, width and turn to
appear taken from `puddle_hash`. A layer fades as its squares go from 8 pixels
wide to 4. The normal `n` becomes `normalize(n + right * su + down * sv)`,
where `right` and `down` are square to `n` and lie the way `u` and `v` grow. By
`under`, the shine rises to `PUDDLE_SHINE`, and a material's roughness goes to
`rough`, the gloss of any other item to `bead_gloss(rough)`: that is
`bead_rough(p) = min(0.089 + p, 0.7)`, where a pixel is `p` of the drop's half
width, so a drop holds a small glint of each light and does not glitter. This
comes after puddles and before the light; a veil has no drops. Without `beads`,
in a dry scene, or in a finish's far form every picture is as without them. The
three renderers draw the same picture.

The drops follow the item. Where parts of a mesh share a piece of the picture,
mirrored or not, they have the same drops, and at a seam of the picture a drop
is cut off; a picture that goes on past 1 has new drops for each repeat, up to
1024 squares. A stretched picture stretches them: give both ways of the picture
the same scale. The width of the picture on the item in metres over 0.008 is a
good start. *(ADR 1835)*

```ail rules=std.gfx3d.127
use std.gfx3d

fn main()
    # Car paint whose picture is 1.2 metres wide.
    paint := gfx3d.Finish(beads: 150.0)
    print(paint.beads)
    # No water, no drops; and none too small to see.
    print(gfx3d.bead_slope(3.4, 7.7, 0.0, 0.0).2)
    print(gfx3d.bead_slope(3.4, 7.7, 0.25, 1.0).2)
```

**std.gfx3d.130** — `Scene.snow_cover`, 0 by default, from 0 to 1, is how much
snow lies. A veil takes none. A place with normal `n` before its normal map
and `m` after it takes `snow_share(cover, x, y, z, n.y, tilt, away:, leaf:)`,
where `tilt` is `(1 - m . n) * 4` held to 0 to 1 and `away` how far the eye is.
It gives the share `s` and the grain `g`. With `fine` the puddles' noise
(std.gfx3d.82) at `(0.8x + 0.6z + 0.7y, 0.8z - 0.6x + 0.4y) * SNOW_GRAIN` (16), less a half, times
`1.5 - away / 8` held to 0 to 1, and `held` that noise at two sizes at
`SNOW_PATCH` (0.7) patches a unit, plus `fine / 2`: patches are
`clamp(9 * (cover * (1.55 + tilt) - 0.15 - held - (1 - n.y) / 2), 0, 1)`, a
dusting is `min(0.8 cover, 0.22) * clamp(0.8 + 0.9 fine, 0, 1)`, and `s` is the
larger of the two times `(n.y - 0.35) / 0.45` held to 0 to 1; a cut-out keeps
`clamp(SNOW_LEAF + 2.5 fine, 0.15, 1)` of it (`SNOW_LEAF` 0.6), and `g` is
`fine * s / 2`. So walls stay bare, early snow is a thin frayed dusting, it
closes to patches with sharp ragged edges, the joints and edges of a normal
map fill first, and at 1 all flat ground is white. `s` and `g` are multiplied
by what the item takes of the rain (`rain_take`, `rain_by_alpha`,
std.gfx3d.123) and by `rain_cover` (std.gfx3d.85). The surface's color goes
`s` of the way to (`SNOW_RED` 0.80, `SNOW_GREEN` 0.83, `SNOW_BLUE` 0.88),
before the light, so that it is blue in shade by the sky's light; the normal
goes `0.7 s` of the way back to `n`, `g` is added to its x and taken from its
z; metal, shine, sheen, strands and light's wrap are multiplied by `1 - s`, a
material's roughness goes `s` of the way to 1, and water, soak
(std.gfx3d.126) and puddles are multiplied by `1 - s`: snow wins over them.
The frame is wet (std.gfx3d.49) for the shaders' purpose while `snow_cover`
is above 0, with no water where `wetness` is 0. At 0 every picture is as
without. The three renderers draw the same picture. *(ADR 1838)*

Grass (std.gfx3d.95) takes the snow at each root: `c` is `snow_cover`, or 0
where the one texel of the rain's square over the root says a cover is there
(`rain_bare`). Of the blades `grass_left(c)` = `1 - GRASS_SNOW_GONE * c * c`
(0.9) stand out of the snow: about two thirds at 0.6 and one in ten at 1, each
by a number of its own, so that they stand in no rows. A blade's height is
multiplied by `1 - GRASS_SNOW_SINK * c` (0.65), and that of the low blades at
the feet by `1 - c / GRASS_SNOW_FEET` (0.5) too.
Its color goes to the snow's, in the light of the ground, by
`c * smoothstep(GRASS_SNOW_FROM, 1, h)` (0.3), with `h` how far up the blade;
a blade of three points takes `GRASS_SNOW_WIDE` (0.6) of that, and one of
fewer than nine takes half as much of a white ground's color at its foot. From
the camera to `GRASS_SNOW_FAR` (0.3) of `reach` that gives way, smoothly, to
the ground's own `snow_share` there, its grains left out, for the whole blade,
so a meadow is as white as the land past it and no line shows where the blades
end. Where the ground under grass (std.gfx3d.115)
is white by `s`, what grass takes from it and lays on it is multiplied by
`1 - s` (`GroundColor.snowed`). Grass under a cover is dry too: what rain
takes of its light (std.gfx3d.123) is none there. Only a scene with snow, or
with wetness and a cover (`scene.grass_weathered()`), runs the blade shaders
that do this. *(ADR 1848)*

```ail rules=std.gfx3d.130
use std.gfx3d

fn main()
    # Flat ground under a full cover, a wall, and a half cover in a joint.
    lain, _ := gfx3d.snow_share(1.0, 3.0, 0.0, 4.0, 1.0, 0.0)
    wall, _ := gfx3d.snow_share(1.0, 3.0, 0.0, 4.0, 0.0, 0.0)
    print(lain)
    print(wall)
    camera := gfx3d.camera(gfx3d.v3(0.0, 2.0, 4.0), gfx3d.v3(0.0, 0.0, 0.0), 40.0, 1.0)
    mut scene := gfx3d.scene(camera, [], 0x8494a4)
    scene.snow_cover = 0.4
    print(scene.snow_cover)
```

**std.gfx3d.135** — Fine relief. `Instance.fine` names a small normal map that
repeats over the item: pores, a weave, the grit of stone. It lies on top of the
item's `normals`, or on an item without any. The item's `finish` or
`finish_over` (std.gfx3d.89) says how: `Finish.fine_tile` (8) is how many times
the picture repeats for each whole step of the item's own `u` and `v`,
`Finish.fine` (0) how strongly it tips the surface, 1 as the picture says.
`fine_in(finishes, item, red, pixels)` gives both at a place: of the finish
that the red of the roughness picture picks, the strength times that finish's
mask and `finish_share`. So it is there close to the eye and gone where the
finish has its far form. `fine_slope(texel, much)` is `((2 r - 1) much,
(1 - 2 g) much) = (su, sv)`, and (0, 0) for a texel with `r + g` over 1.9,
which is no normal but the white of a picture that is not there. The normal
`n`, after the item's own `normals`, becomes
`normalize(n + right * su + down * sv)`, with `right` and `down` as in
std.gfx3d.127. Puddles and drops come after it, and water that soaks in leaves
it. The picture is read with its smaller sizes, whose bumps are flatter, so it
goes smooth and not noisy as it gets small. An item with `layers` or a `veil`
shows none (`Scene.fined`), and an item has one such picture for both its
finishes. Without a `fine` picture, with `Finish.fine` 0, or in the far form
every picture is as without it. A Vulkan device that binds fewer than six
descriptor sets at once draws without it. The three renderers draw the same
picture. *(ADR 1844)*

```ail rules=std.gfx3d.135
use std.gfx3d

fn main()
    # Cloth whose picture is 0.5 metres wide, of a weave 2 centimetres wide.
    cloth := gfx3d.Finish(fine: 0.7, fine_tile: 25.0)
    coat := gfx3d.Instance(mesh: 0, at: gfx3d.v3(0.0, 0.0, 0.0), color: 0x334466, fine: 0, finish: 0)
    # From 1 metre in a picture 1080 pixels tall, and from 11.
    print(gfx3d.fine_in([cloth], coat, 0.0, 900.0))
    print(gfx3d.fine_in([cloth], coat, 0.0, 80.0))
```

**std.gfx3d.129** — `Scene.snow`, 0 by default, from 0 to 1, is snow falling
around the camera: `snow_flakes()` of `SNOW_FLAKES` (32000) soft flakes, made
and drawn after the streaks of `rain` (std.gfx3d.116), in the same draw, and
lit, hidden by `rain_cover` and faded by fog as those are. With both it is
sleet; `fallen()` counts the two. Flakes fall in boxes 40 units wide at most,
a third of them in smaller ones near the eye. A flake falls `SNOW_FALL` (1.1)
a second, drifts with the wind (std.gfx3d.155) times
`SNOW_DRIFT` (2) and wanders up to
`SNOW_WANDER` (0.3) along each axis at one of two slow paces. It is 0.3 to 1.7
of `SNOW_SIZE` (0.035) across, at least 1.5 pixels and at most a fiftieth of
the picture's height, up to 1.7 times as long along its way, and
`flake_share` fades it from its middle to nothing. None is nearer the eye than
`SNOW_NEAR` (0.5), and within 2.5 they are out of focus: larger and much
fainter.

While snow falls the frame's fog is `haze()`: at least as thick as `SNOW_HAZE`
(0.07) times `snow` squared from `SNOW_HAZE_FROM` (8) units on, so that a heavy
fall hides what is far (nine tenths at 40) and greys nothing near. A thinner
`fog` keeps its color; without one the haze is the snow's color under the
scene's light. A game turns the haze off with `Scene.snow_haze = 0.0`, or takes
part of it with a value up to 1, the default. *(ADR 1837)*

```ail rules=std.gfx3d.129
use std.gfx3d

fn main()
    cam := gfx3d.camera(gfx3d.v3(0.0, 2.0, 6.0), gfx3d.v3(0.0, 1.0, 0.0), 50.0, 1.0)
    mut scene := gfx3d.scene(cam, [], 0x000000)
    scene.snow = 0.5
    print(scene.snow_flakes())
    print(scene.fallen())
    print(gfx3d.flake_share(0.5, 0.5))
```

**std.gfx3d.142** — `renderer.add_dyes(picture, slots, rows)` keeps one cut of
cloth and the colors of each outfit, and `Instance.dye_row` says which outfit an
item with that `texture` wears; items of one mesh in different rows draw with
one call. `picture` has the light in red (128 leaves a dye as it is), the dirt
in green and the cut-out in alpha; `slots`, as large, a slot 0 to
`DYE_SLOTS` - 1, or `DYE_FIXED`, in red; a row up to `DYE_SLOTS` (16) colors, the last being the
dirt's. A pixel is `row[slot] * light`, at most white, mixed by the dirt with
the dirt's color in the same light (`gfx3d.dyed_tint`), and then what the picture's color is for
any item: `Instance.color` multiplies it, and light, wetness, maps, relief and a
finish take it from there.

The cloth looks as one with a dyed picture of its own would at its two nearest
sizes. Where it is drawn at its full size the colors of the four nearest slots
are blended, then lit; from half its width down each row has a picture, dyed
at full size and made smaller; between the two both are mixed. `over`, a picture
as large laid by its alpha over the dyed ones before they are made smaller,
shows only in those: fixed colors for a crowd far away. A pixel whose slot is
`DYE_FIXED` (255) shows the row's picture at every size, no finer than half
the width, so `over` is seen there close by too: for a body that reads one spot of
the cloth over a whole hand. Without `over` such a pixel is white in its light.

There are at most `DYE_ROWS` (256) rows. `gfx3d.dyed` makes the texture beside
the frames for `add_prepared`, and `gfx3d.packed` packs it. An outfit made in play
is `texture.dye_row(colors)`, which changes nothing and takes some milliseconds,
so it runs in a task; `renderer.add_dye_row(coat, row)` then gives its number, and
items may wear it from the next frame on. Only that row goes to the card, without
a wait. The same row handed over twice is two rows. It needs a place kept there by `room` of `dyed` or `add_dyes` (each a third
of the picture's memory), and fails with none left, or for a row made for a texture of
other cloth or packed otherwise, as when `coat` was replaced or removed meanwhile.
`texture.add_dye_row(colors)` and `take_dye_row(row)` add a row to the texture itself,
room or not, which `update_prepared` hands over whole: its rows are then the only ones, so
a game that replaces a coat takes the rows made in play into the texture first. An
item whose `texture` has no dyes or not that row, or that has `layers`, a
`shader` or a `veil`, is drawn as without `dye_row`, and so are all on a card
that binds only four descriptor sets. A dyed item shows no `emissive` map and no
`patches`, has no soft edge, and its picture is read with no anisotropy.
*(ADR 1852)*

```ail rules=std.gfx3d.142
use std.gfx3d
use std.gfx3d.render
use std.image

fn plain(red int) image.Image
    image.Image(width: 2, height: 2, pixels: bytes.from_list([
        (if k % 4 == 0 then red else k % 4 / 3 * 255).to_u8()
        for k in 0..16
    ]))

fn main() !
    mut r := render.software()
    body := r.add_mesh(gfx3d.box(1.0, 1.0, 1.0))
    # Slot 0 everywhere, in red for one outfit and in blue for the other.
    coat := r.add_dyes(plain(128), plain(0), [[0xff0000], [0x0000ff]])?
    guard := gfx3d.Instance(
        mesh: body,
        at: gfx3d.v3(0.0, 0.0, 0.0),
        color: 0xffffff,
        texture: coat,
        dye_row: 1,
    )
    camera := gfx3d.camera(gfx3d.v3(0.0, 0.0, 3.0), gfx3d.v3(0.0, 0.0, 0.0), 40.0, 1.0)
    seen := r.render(gfx3d.scene(camera, [guard], 0), 16, 16)?.pixel(8, 8)
    print("red {seen >> 24}, blue {((seen >> 8) & 255) > 0}") # red 0, blue true
```

**std.gfx3d.141** — `Clouds.thick` above 0 (0 by default) draws the clouds of
std.gfx3d.124 in the sky too, from `height` up by `thick`: heaps with a flat
foot over the places the picture calls cloud, higher where its red is higher,
with edges eaten away by a noise of round lumps (`heap_noise`, 64 texels each
way), as much as `ragged` (0.75, 0 to 1) says. They need a camera with an eye
(`Scene.heaped`), and are drawn with the sun below the horizon too.

A heap hides more of a slanted view than its foot is wide. So with `thick`,
here and for the shadows, `cover` counts as `c + (c^12 - c) * k / (k + 0.2)`
with `k = thick / size`: about 30 degrees up the clouds then hide about as much
of the sky as flat ones with that cover.

They are worked out for a picture `HEAP_SHRINK` (3) times smaller each way,
that knows nothing of the solid items. Along each sight line the layer is asked
at up to `HEAP_STEPS` (72) places, far apart in clear air and close in a cloud,
and from each place in a cloud `HEAP_SUN_STEPS` (4) more towards the sun. The
sun's light passes straight and scattered, brightest towards the sun; the
ambient light comes from above, and takes the sun's color as the sun nears the
horizon; `Light.ground_color` comes from below. By `far` (9000) away they have
faded: at a distance `d` they show by `exp(-(1.6 * d / far)^2)`.

The small picture is smoothed over 3 by 3 of its texels and laid over the frame
after the solid items and the shade of the corners and before the light of the
air, bloom and everything see-through, with the frame's exposure, tone and
dither. A surface that stands in the layer is hidden by as much as the sight
line has gone through it: wholly from a quarter of its way on. What the frame
shows from a depth of `HEAP_SKY` on is sky. Fog does not touch the clouds. The
sides of a live environment (std.gfx3d.136) hold them, so shiny things mirror
them, and so do mirrors that use the frame before (std.gfx3d.84); a `sky` or a
still environment that is mirrored does not. A scene without them pays nothing and
draws as before. A card works a quarter of them out in each frame
(std.gfx3d.151). *(ADR 1851)*

```ail rules=std.gfx3d.141
use std.gfx3d
use std.gfx3d.render

fn main()
    mut r := render.software()
    mut scene := gfx3d.scene(gfx3d.camera(gfx3d.v3(0.0, 2.0, 0.0), gfx3d.v3(0.0, 20.0, -90.0), 55.0, 1.0), [], 0x90b0d0)
    scene.clouds = gfx3d.Clouds(picture: r.add_texture(gfx3d.cloud_picture()), cover: 0.4, height: 500.0, size: 2400.0, thick: 400.0)
    print(scene.heaped())
```

**std.gfx3d.151** — On a graphics card a frame works out a quarter of the small
picture of the clouds with volume (std.gfx3d.141): one texel of each square of
`HEAP_SIDE` (2) each way, the four in turn. The others come from the picture of
the frame before, from the place where the same piece of cloud was then, as the
camera and the wind moved it. Texels that were not in view then are smoothed from
those worked out around them, until their turn comes. Nothing is mixed with older
values: a view that stands still in still air is, from its first frame on, exactly
the picture that is worked out whole.

A frame works all of it out when there is no frame before of that size, when more
than four of nine places spread over the view were not in view, when the eye went
farther past the clouds than 0.02 of how far it is over or under their layer (so in
every frame that moves inside it), when the sun's or the sky's light on them changed
by more than 0.005 of itself (or of 0.2, if that is more), and when the clouds have
another shape, height, size or picture. So a cut needs no word from the game, two
views drawn in turns are both whole, and so are the sides of a live environment.

`Clouds.quarters: false` works the whole picture out in each frame, as the software
renderer always does. *(ADR 1879)*

```ail rules=std.gfx3d.151
use std.gfx3d

fn main()
    mut scene := gfx3d.scene(gfx3d.camera(gfx3d.v3(0.0, 2.0, 0.0), gfx3d.v3(0.0, 20.0, -90.0), 55.0, 1.0), [], 0x90b0d0)
    scene.clouds = gfx3d.Clouds(picture: 0, height: 500.0, size: 2400.0, thick: 400.0)
    if first := scene.heap_turn(1920, 1080, none)
        if next := scene.heap_turn(1920, 1080, first.past)
            print("{first.fill.len()} {next.fill.len()}")
```

**std.gfx3d.145** — Where rain leaves water standing, a surface mirrors the
frame before (std.gfx3d.84) as evenly as water does (std.gfx3d.120). That is
where `gfx3d.water_stands(wetness, up)` holds, for a unit normal of height
`up`: the larger of `film^4 * pool * (1 - soak)` and `puddle` is more than
`WATER_STANDS` (0.01), `film` being how wet the surface is after its height,
and what of it a cut-out (`leaf`), grass (`lawn`) or cloth (`soak`) leaves;
`puddle` the pixel's share of a puddle (std.gfx3d.82); and `pool` that share in
a scene with puddles, 1 in one without. There every pixel asks at the same
places, `((i + 0.5) / n)²` of the line, with `n` from `WATER_FEWEST` (4) to
`WATER_STEPS` (24) as for water, and at none after the first that counts. It
reads the color smoothed between the four nearest pixels, and its share fades
to 0 where the line goes by behind something, from half of `thick + 0.03 * far`
to all of it. The depths and the camera are the frame before's, and its share
is `mirror_sharp`, as for any surface. It needs `MirrorFrame.solids`.
*(ADR 1863)*

```ail rules=std.gfx3d.145
use std.gfx3d

fn main()
    print(gfx3d.water_stands(1.0, 1.0))
    print(gfx3d.water_stands(1.0, 0.1))
    print(gfx3d.water_stands(0.4, 1.0, pool: 0.0))
```

**std.gfx3d.146** — A `Level` says how much of what a scene asks for is drawn.
`gfx3d.low()`, `medium()`, `high()` and `ultra()` give one, `gfx3d.levels()`
all four with the lightest first, and `gfx3d.level_named(name)` the one with
that `name`, or `none`. It is a plain value; any field may be changed.
`scene.at_level(level)` applies it, and turns nothing on:

- `Scene.quality` is multiplied by `quality`, and `Scene.shrink` becomes
  `drawn` where that is larger; a renderer draws only sizes named to
  `prepare_shrinks` (std.gfx3d.133).
- Of the light, `shadows` stays on only where both have it, `shadow_reach` is
  multiplied, `shadow_turns` is at least the level's and `lamp_shadows` at most
  the level's. `far_shadows` is multiplied, 0 taking the far square away
  (std.gfx3d.158), `soft_shadows` false makes `Light.shadow_soft` 0, and
  `contact` false makes `Light.contact` 0.
- `occlusion`, `bloom`, `smoothing`, `probes` and `mirror` false make the
  scene's field `none`. `occlusion_half` sets `Occlusion.half`, and
  `mirror_solids` false clears `MirrorFrame.solids`.
- `cloud_volume` false makes `Clouds.thick` 0.
- Every `Grass` has at most `grass_density` and `grass_reach`; with a
  `grass_reach` of 0 there is no grass.
- Every `Finish.near` is at least `finish_near`; `fine` false makes
  `Finish.fine` 0, and `hair` false `fringe` and `strand`.
- Every item's `relief_far` is multiplied by `relief`, and at 0 its `relief` is
  0. An item that joins later takes `item.at_level(level)`.

`live_reach` is for the program, as the `reach` it gives `refresh_environment`
(std.gfx3d.136), 0 for surroundings drawn once. Weather, puddles, marks, fog,
the number of lamps and `reflections` are as they were. Some of it multiplies,
so a scene takes a level once. *(ADR 1864)*

```ail rules=std.gfx3d.146
use std.gfx3d

fn main()
    mut scene := gfx3d.scene(gfx3d.camera(gfx3d.v3(0.0, 2.0, 8.0), gfx3d.v3(0.0, 0.0, 0.0), 50.0, 1.0), [], 0x203040)
    scene.bloom = gfx3d.Bloom()
    scene.occlusion = gfx3d.Occlusion()
    mut level := gfx3d.medium()
    level.bloom = false
    scene.at_level(level)
    print(scene.bloom == none)
    print(scene.occlusion == none)
```

**std.gfx3d.147** — `renderer.level_for(scenes, w, h, ms)` returns the number of
the first of `scenes` this computer draws `w` by `h` in time. `scenes` is one
view of the game at each of its levels, the best first, and `ms` the time from
one frame to the next, 16.7 for 60 a second.

- Each scene but the last is drawn off screen, its `time` moving on by a
  sixtieth of a second a frame. The first 200 ms and the first frames of each
  are not counted. It is in time when at least nine in ten of 30 frames take
  under `render.LEVEL_ROOM`, 0.7, of `ms`.
- A frame takes the longer of the card's time and the program's, as in a window
  where one frame is drawn while the next is made.
- When none is in time the last is the answer. It is also the answer when there
  is only one, and on the software renderer, with nothing drawn.
- What the game does itself in a frame is not in it, `refresh_environment`
  included.

It is for the loading screen, after `prepare_all` with the same scenes: before
that, frames wait for shaders. `renderer.card()` is the graphics card's name as
its driver gives it, or `software`. A game saves it with the level and measures
again on another card or at another size. *(ADR 1865)*

```ail rules=std.gfx3d.147
use std.gfx3d
use std.gfx3d.render

fn main() ! render.RenderError
    mut r := render.open()
    view := gfx3d.scene(gfx3d.camera(gfx3d.v3(0.0, 2.0, 8.0), gfx3d.v3(0.0, 0.0, 0.0), 50.0, 1.0), [], 0x203040)
    levels := [gfx3d.ultra(), gfx3d.high(), gfx3d.medium(), gfx3d.low()]
    mut scenes := List[gfx3d.Scene]()
    for level in levels
        mut scene := view
        scene.at_level(level)
        scenes.push(scene)
    r.prepare_all(scenes, 320, 180)?
    level := levels[r.level_for(scenes, 320, 180, 16.7)?]
    print("{level.name} on {r.card()}")
```

**std.gfx3d.148** — The budget of std.gfx3d.107 also turns the size drawn when
`d.set_sizes(factors)` names more than one factor of `prepare_shrinks`
(std.gfx3d.133), 1 for the full size among them. It starts at the least factor,
the largest picture. The program writes `d.shrink()` to `Scene.shrink` each
frame; without `set_sizes` it is 1.

At a judgement with frames too long, one thing is turned:

- a quality over 1 goes down first, to 1 at once when frames are over 1.25 of
  the wanted time;
- then the next smaller size;
- at the smallest, or while sizes are left alone, the quality, as in
  std.gfx3d.107.

A smaller size after which frames are still too long and less than a tenth
shorter is given back, and sizes are left alone for 30 seconds, doubled each
time up to 300, unless frames get a quarter longer. This is judged after each
size with `work_ms` over the wanted time, else at the smallest.

Up goes in reverse: the quality to 1, then the next larger size after room for
10 seconds, then the quality over 1. With `work_ms` a larger size waits until
the work, times what the size saved when it was turned to, is under 0.95 of the
wanted time. A larger size that is followed by frames too long is taken back and
not tried again for 30 seconds, doubled each time up to 300.

`d.at_least()` is true when the last judgement found frames too long and
nothing was left to turn down, or nothing that helps. `d.hold` holds the size
too. *(ADR 1867)*

```ail rules=std.gfx3d.148
use std.gfx3d.detail

fn main()
    mut d := detail.detail()
    d.pace(16.7)
    d.set_sizes([1.0, 1.25, 1.5])
    for _ in 0..300
        work := 5.0 + 15.0 / (d.shrink() * d.shrink())
        d.spent(work, work_ms: work)
    print("{d.shrink()} {d.quality()} {d.at_least()}")   # 1.25 1.0 false
```

**std.gfx3d.150** — `gfx3d.level_steps()` gives the levels to try on a computer
the game does not know, the best first: `ultra`, `high`, `high` with a `drawn`
of 1.25, `medium`, `medium` with 1.25 and with 1.5, and `low`. But for `drawn`
each is the level of its `name`. They are for `level_for` (std.gfx3d.147) in
place of the four of `levels()`; 1.25 and 1.5 are named to `prepare_shrinks`
first. A game saves `name` and `drawn`. *(ADR 1878)*

```ail rules=std.gfx3d.150
use std.gfx3d

fn main()
    for step in gfx3d.level_steps()
        print("{step.name} {step.drawn}")
```

**std.gfx3d.152** — Particles (std.gfx3d.40) and the soft edges of cut-outs
(std.gfx3d.113) are drawn in their place among the see-through items
(std.gfx3d.11, std.gfx3d.68), so that a pane, smoke or water hides what is
behind it. A particle, by its own `at`, and a soft edge, by its item's, come
before the first see-through item that is nearer to the eye than they are; at
the same distance they come after the item. Distance is what `draw_order` sorts
by, so a large see-through item counts as standing at its `at`, and one that
particles pass through has some of them wholly behind it and the rest wholly
before it.

- Between two see-through items the farthest soft edges come first. Particles
  of one group stay in their order and groups in the list's. Of a soft edge and
  particles with no see-through item between them, the particles farther than
  the edge come first.
- A frame draws particles in at most `CUTS_MOST`, 16, places, each with at most
  one draw a group. When more see-through items and soft edges than that part
  them, the 16 places nearest the eye are kept and every particle farther than
  those is drawn in the farthest of them.
- Particles nearer than every see-through item and soft edge are drawn last,
  after falling rain and snow (std.gfx3d.116).
- Items laid on others (`Veil.laid`) are drawn before all of these.

A frame with no see-through item and no soft edge draws its particles once,
after everything, and one with neither particles nor soft edges is drawn as
before: the picture is the same to the bit. `scene.cuts(seen, swarm, height)`
gives the places for a renderer, from the particles `scene.swarm_into` lays out.
*(ADR 1883)*

```ail rules=std.gfx3d.152
use std.gfx3d
use std.gfx3d.render

fn main() ! render.RenderError
    mut r := render.software()
    wall := r.add_mesh(gfx3d.box(4.0, 4.0, 0.1))
    origin := gfx3d.v3(0.0, 0.0, 0.0)
    pane := gfx3d.Instance(mesh: wall, at: origin, color: 0x00ff00, alpha: 0.75)
    cam := gfx3d.camera(gfx3d.v3(0.0, 0.0, 9.0), origin, 45.0, 1.0)
    mut scene := gfx3d.scene(cam, [pane], 0x000000)
    scene.light = gfx3d.Light(dir: gfx3d.v3(0.0, 0.0, -1.0), ambient: 1.0, diffuse: 0.0)
    # A red particle behind the pane, then in front of it.
    for z in [-2.0, 2.0]
        dot := gfx3d.Particle(at: gfx3d.v3(0.0, 0.0, z), size: 1.0, color: 0xff0000)
        scene.particles = [gfx3d.Particles(points: [dot])]
        img := r.render(scene, 64, 64)?
        print("{z}: red {(img.pixel(32, 32) >> 24) & 255}")
```

**std.gfx3d.154** — `Instance.order`, 0 by default, is when an item is drawn
among the see-through ones: those with the lowest number first, and those of one
number by distance (std.gfx3d.11). It is for an item whose `at` says too little:
a lake at -1 is under all the glass, smoke and particles that stand on it, near
or far, and a glow at 1 is over them. Particles count as 0: they come after
every item under 0 and before every one over 0. A soft edge (std.gfx3d.113) takes
its item's number; a solid item is otherwise drawn as without one, and so is an
item laid on others (`Veil.laid`). Solid surfaces still hide what is behind them,
whatever its number. With every number 0 the picture is the same as before.
`scene.sort_clear(mut items)` puts numbers of see-through items in this order.
*(ADR 1886)*

```ail rules=std.gfx3d.154
use std.gfx3d

fn main()
    origin := gfx3d.v3(0.0, 0.0, 0.0)
    # The middle of a long lake is nearer than a pane at its far end.
    lake := gfx3d.Instance(mesh: 0, at: origin, color: 0x204060, alpha: 0.8)
    pane := gfx3d.Instance(mesh: 1, at: gfx3d.v3(0.0, 1.0, -20.0), color: 0xffffff, alpha: 0.3)
    cam := gfx3d.camera(gfx3d.v3(0.0, 2.0, 30.0), origin, 50.0, 1.0)
    mut scene := gfx3d.scene(cam, [lake, pane], 0x000000)
    print("by distance: {scene.draw_order()}")
    scene.items[0].order = -1
    print("the lake first: {scene.draw_order()}")
```

**std.gfx3d.155** — Rain (std.gfx3d.116) and snow (std.gfx3d.129) drift as far
as the wind has carried the air since `time` was 0. With `Scene.blown` `none`,
as at first, that is `wind` times `time`, right for a steady wind; a wind that
changes would then move every drop and flake at once. A program with such a wind
adds `wind` times each step of `time` into `Scene.blown`, and they drift by that.
Their lean and the way they fall at the moment still follow `wind`. *(ADR 1907)*

```ail rules=std.gfx3d.155
use std.gfx3d

fn main()
    cam := gfx3d.camera(gfx3d.v3(0.0, 2.0, 6.0), gfx3d.v3(0.0, 1.0, 0.0), 50.0, 1.0)
    mut scene := gfx3d.scene(cam, [], 0x101820)
    scene.snow = 1.0
    mut carried := gfx3d.v3(0.0, 0.0, 0.0)
    for step in 0..60
        wind := gfx3d.v3(1.0 + step.to_float() * 0.01, 0.0, 0.0)  # a rising gust
        scene.wind = wind
        scene.time += 0.1
        carried = carried.plus(wind.times(0.1))
        scene.blown = carried
    print(scene.blown != none)  # true
```

**std.gfx3d.156** — `Particles.soft`, 0 as at first, is a length in the world's
units. With more than 0, at each pixel a particle of the group shows, of its
alpha, the share that its distance to the solid surface behind is of `soft`: none
where it meets the surface, all of it from `soft` before it, so a sheet of smoke,
dust or mist leaves no straight edge where it enters a floor or a wall. Distances
are along the camera's view. Where no solid surface is behind, the far plane
counts as one. Surfaces that are see-through do not fade a particle. A negative
`soft` counts as 0, and with a camera that has no `depth_curve` the particles stay
hard. `Scene.soft_particles()` says whether a scene draws any; a GPU then keeps
the frame's depths to read them, which a scene without does not pay for.
*(ADR 1926)*

```ail rules=std.gfx3d.156
use std.gfx3d

fn main()
    cam := gfx3d.camera(gfx3d.v3(0.0, 2.0, 6.0), gfx3d.v3(0.0, 1.0, 0.0), 50.0, 1.0)
    mut scene := gfx3d.scene(cam, [], 0x101820)
    dust := gfx3d.Particle(at: gfx3d.v3(0.0, 0.1, 0.0), size: 0.8, color: 0xb0a080, alpha: 0.5)
    scene.particles = [gfx3d.Particles(points: [dust], soft: 0.3)]
    print(scene.soft_particles())  # true
```

**std.gfx3d.144** — A `render.Renderer` is a handle to one state: a copy of it, held in another variable, a struct or a
task, is the same renderer, with the same meshes, textures, shaders and device. Its methods take turns: a call from one
task waits while another task's call runs, a frame included. A method that traps leaves the renderer poisoned, so that
later calls trap (conc.share.6). A call costs about 100 ns for the lock, so a question asked once for every item
(`ready`, `texture_ready`, `pick`) does not belong in a loop over many items. A frame copies nothing the renderer holds. *(ADR 1858)*

**std.gfx3d.160** — `Scene.mirror`, a `Mirror`, is a flat mirror or shop window: a
pane `wide` by `tall` around `at`, facing `normal`, that shows what is really
there. A wall's pane is `wide` along the level and `tall` up; one whose normal
is within 25 degrees of straight up or down is `wide` along x and `tall` along z.
`renderer.add_mirror(width: 768, height: 384)` makes its picture, black at
first, and returns the handle that `Mirror.picture` names.
`renderer.refresh_mirror(scene, leave_out: [])`, called once a frame before the
frame, draws the picture with a camera as far behind the pane as the scene's eye
is before it (`mirror.camera(eye)`), which looks straight out, sees just the
pane and starts `MIRROR_CLEAR_PANE` (0.02) before it, and says whether it drew.
It draws nothing without a mirror, for an eye nearer the pane than
`MIRROR_NEAREST` (0.05) or behind it, or while no part of the pane is in the
camera's view; the picture then stays. A handle that is not from `add_mirror`,
or was removed, is refused, and a scene that names one is drawn without a
mirror. The picture holds what a side of a live environment holds
(std.gfx3d.136), with the items within `reach` (30 by default) of `at`, and
like a side it has no finishes, particles, bloom, occlusion or mirror of its
own, and under a grade it holds light up to `LIVE_RANGE` times white, graded by
the frame that mirrors it. A surface shows it where it would mirror its
surroundings (std.gfx3d.50), so by its own share of mirrored light and for the
same items, with surroundings or without, when its place is within `PANE_DEPTH`
(0.15) of the pane's plane and no more than `PANE_EDGE` (a hundredth of the
pane) past its edges, and its normal's cosine with `normal` is above
`PANE_FACING` (0.7): there it takes the picture at that place of the pane
(`mirror.on_pane`), whatever its gloss. `timings().around_ms` has the GPU's
time for the picture. `prepare` with a scene that has a mirror makes the
shaders of both. *(ADR 1934)*

```ail rules=std.gfx3d.160
use std.gfx3d

fn main()
    shop := gfx3d.Mirror(
        picture: 0,
        at: gfx3d.v3(0.0, 1.5, 0.0),
        normal: gfx3d.v3(0.0, 0.0, 1.0),
        wide: 4.0,
        tall: 2.0,
    )
    if found := shop.on_pane(gfx3d.v3(1.0, 1.5, 0.0))
        u, v := found
        print("{u} {v}")  # 0.25 0.5
    print(shop.camera(gfx3d.v3(0.0, 1.5, -2.0)) == none)  # true
```

**std.gfx3d.161** — Far land kept as a picture.
`renderer.refresh_backdrop(handle, scene, at, near: 1.0, leave_out: [], cut:
false)` draws one side of a live environment (std.gfx3d.136) from `scene` as
seen from `at` and shows it at once, the other five as they are: sides 0 to 5
in turn, one a call, and all six at the first call, with `cut`, and when
`scene` has a grade where the pictures had none or the other way round. A side
holds all of `scene`'s items from `near` to `LIVE_FAR` (20000) but those
numbered in `leave_out` and those under a pixel of the side wide, with what a
side of a live environment has, and `scene`'s own sky. The game draws with the
handle as `Scene.environment` and `Scene.sky` (std.gfx3d.56), with the far
things left out of its own items: the picture is behind everything, infinitely
far, and shiny things without `reflections` mirror it. `Scene.sky` shows
pictures that hold `LIVE_RANGE` at their full light. The call says whether it
drew, and refuses a handle that is not from `add_live_environment` or was
removed. It draws whenever called: the game calls it when the eye, the sun or
the weather has changed enough. *(ADR 1935)*

**std.gfx3d.162** — With `Grade.hdr`, false by default, light brighter than
white is kept until the end of the frame, and `tone` is applied last. Without
`hdr`, or without a `grade`, frames are drawn as before.

- The frame is drawn with `Tone.Reinhard` and the grade's `exposure` (times the
  eye with `adapt`), so a channel holds `kept_value(v) = (v / (v + 1))^(1/2.2)`
  of its light `v`. `kept_light(s)` turns that round: `p / (1 - p)` with
  `p = min(s^2.2, KEPT_TOP)`, `KEPT_TOP` being 0.99. The frame keeps its four
  bytes a pixel and its alpha.
- The background and the fog are turned into stored values that `tone` shows
  as the colors given (`scene.backdrop()`, `scene.haze()`).
- Bloom (std.gfx3d.46) takes `kept_light` of the frame: `threshold` is light and
  may be 1 or more, the share is `(m - threshold) / m`, and the glow is added to
  the light, not laid over.
- Depth of field (std.gfx3d.79) and motion blur (std.gfx3d.80) average light.
  The eye (std.gfx3d.77) measures what `tone` shows.
- `tone`, with its dithering (std.gfx3d.101), comes after bloom, depth of field,
  smoothing and motion blur, and before color grading (std.gfx3d.76), enlarging,
  sharpening and a window's overlay. `scene.final_tone()` is the number a
  renderer uses for it and `kept_seen(r, g, b, tone)` the color it shows.

Not changed: what is see-through, fog, halos, shafts of light, clouds and
particles are mixed in stored values, so they look somewhat different from a
frame without `hdr`. The largest step between two stored values is under 2
levels of 255 after `Tone.Filmic` and under 3 after `Tone.Clamp` or `Tone.AgX`;
`dither` hides it. The renderers agree closely but not to the bit.
*(ADR 1936)*

```ail rules=std.gfx3d.162
use std.gfx3d

fn main()
    mut scene := gfx3d.scene(gfx3d.camera(gfx3d.v3(0.0, 0.0, 5.0), gfx3d.v3(0.0, 0.0, 0.0), 60.0, 1.0), [], 0x305080)
    scene.grade = gfx3d.Grade(tone: gfx3d.Tone.Filmic, hdr: true)
    scene.bloom = gfx3d.Bloom(threshold: 2.0)
    print(scene.keeps_light())                                        # true
    print(scene.bloom_block(640, 360) != none)                        # true
    print((gfx3d.kept_light(gfx3d.kept_value(8.0)) - 8.0).abs() < 0.001)  # true
```

**std.gfx3d.163** — `use std.gfx3d.material`: a `Material` is what a surface is
made of, as one value: the handles `texture`, `normals`, `roughness`,
`emissive` and `fine`, the finishes `finish` and `finish_over`, `metal` (0),
`rough` (0.5), `relief`, `relief_shade` and `relief_far`, each as the field of
`Instance` with its name, and how it varies (std.gfx3d.164).

- `renderer.add_material(m)` keeps its numbers and returns it with its
  `number`, from 0. A renderer holds `material.MOST` (1,024); one more is a
  `RenderError`. `renderer.set_material(m)` puts other numbers in the place of
  those of the material with `m.number`, for every item in it from the next
  frame on (the fields that `dress` writes change when an item is dressed
  again), and is a `RenderError` for a number that was not given.
- `m.dress(mut item)` writes all of those fields of the item, and `made_of`:
  `m.number` when `m.varies()`, else `none`. `m.item(mesh, at, color: 0xffffff,
  seed: 0, age: 0.0, turn: 0.0)` is a new item so dressed. An item's `color`,
  `seed` (0 to 1,023) and `age` (0 new to 1, in 15 steps) are its own.
- An item with `made_of` is drawn by its material unless it has `layers`, a
  `dye_row` or a `veil` (`item.settled()`). One whose number the renderer does
  not hold is drawn as if `made_of` were `none`.
- The material decides each pixel's color, roughness, metal, how much of the
  rain the surface drinks and how much of it stays there, by one function,
  `material.settle`, before lying snow, puddles, drops and a game's own shader
  (std.gfx3d.41), which gets the settled color. What the item's finishes drink
  (`Finish.soak`) does not count; `Material.soak` does.
- `gfx3d.gpu_code(f)`, with `f` the name of a function that takes one struct of
  `float`s, or of such structs, and gives another, both of its own module, is
  the list of operations a GPU runs for it; what such a function may do is what
  a shader may (std.gfx3d.41), and anything else is an error at its place.

A scene in which no item has `made_of` is drawn by the shaders, with the
records and at the cost it had before. The renderers agree closely but not to
the bit. *(ADR 1939)*

```ail rules=std.gfx3d.163
use std.gfx3d
use std.gfx3d.material
use std.gfx3d.render

fn main() ! render.RenderError
    mut r := render.software()
    wall := r.add_mesh(gfx3d.box(4.0, 3.0, 0.2))
    brick := r.add_material(material.Material(rough: 0.9, drift: 0.1))?
    a := brick.item(wall, gfx3d.v3(0.0, 0.0, 0.0), seed: 1)
    b := brick.item(wall, gfx3d.v3(4.0, 0.0, 0.0), seed: 2, age: 0.8)
    print("{brick.number} {a.rough == b.rough} {a.settled()}")   # 0 true true
```

**std.gfx3d.164** — How a `Material` varies. Each of these is 0, no change, by
default and 1 at most.

- **Pieces.** `cells`, a `Cells`, says how the picture is laid: `across` by
  `down` whole pieces, row `n` from the top moved by the part after the point of
  `n * slide` pieces, and with `cut` under 1 each piece parted in two, of `cut`
  and `1 - cut` of its width. Joints are `joint_across` and `joint_down` of a
  piece's width and height wide. Each piece is up to `light` of itself lighter
  or darker and up to `uneven` rougher or smoother, and the share `odd` of them
  is tinted `odd_color`; the joints are not. What a piece gets follows from its
  row and column, counted on beyond the picture, and the item's `seed`. With
  `around`, for what closes on itself, the columns begin again after so many
  pictures. Where `size` metres, a piece's shorter side, cover 6 pixels or more
  the pieces differ in full, under 2 not at all, and smoothly between.
- **The item.** It is up to `drift` lighter or darker, by its `seed`.
- **Patches** about `patch_size` metres wide are up to `patch` lighter or
  darker. They lie in the world, so they go on from one item to the next with
  the same seed; with `moves` they lie on the pictures and `patch_size` is in
  pictures.
- **Age.** Times the item's `age`: `grime` lays `grime_color` where the heights,
  the alpha of `normals`, are low, and in patches; `foot` lays `foot_color` from
  the item's `at` up to about `foot_tall` metres; both are rough and no metal.
  `wear` takes the surface off where the heights are high, or anywhere in
  patches without heights, and shows `bare_color`, `bare_metal` and
  `bare_rough`.
- **Rain.** `soak` is what the surface drinks of it, as `Finish.soak`
  (std.gfx3d.126), `darkens` how much darker it is beyond that when wet, and
  `drains` how much less water stays, and stands in puddles, where the heights
  are high.

*(ADR 1940)*

```ail rules=std.gfx3d.164
use std.gfx3d.material

fn main()
    brick := material.Material(
        rough: 0.9,
        cells: material.Cells(across: 8.0, down: 16.0, slide: 0.5, joint_across: 0.04, joint_down: 0.13, size: 0.065),
        light: 0.2,
        odd: 0.1,
        odd_color: 0x705058,
        grime: 0.5,
    )
    print("{brick.varies()} {material.Material(rough: 0.4).varies()}")   # true false
```

**std.gfx3d.165** — `use std.gfx3d.pattern`: `make(what, side: 1024, blocks:
false)` makes the pictures of a material from a description `what`, a `Pattern`:
`Brick(Bricks(...))`, bricks or tiles in a `Bond` (`Running`, `Third`,
`Flemish`, `Stack`); `Board(Boards(...))`, boards with grain and knots along the
picture's u; `Stones(Ground(...))`, stones in a binder, with `asphalt()` and
`concrete()` ready made; `Painted(Paint(...))`, paint that flakes off metal or
wood. Lengths are in metres, colors `0xRRGGBB`, and each has a default.

- The `Made` holds three textures with all their sizes, `color`, `normals` with
  the heights in their alpha (std.gfx3d.125) and `roughness` with the metal in
  its blue, one picture's size in metres, `wide` and `tall`, and `look`, a
  `material.Material` with the numbers that go with them: its `relief` is the
  height between the lowest and the highest place, its `cells` are the pattern's
  own pieces, and the rest suits the kind and may be changed. Soaked, a brick
  wall keeps about 0.63 of its light, asphalt 0.54, a concrete floor 0.40 and a
  painted wall 0.82, tuned by eye and not measured.
- `made.add(mut r)` adds the three textures and the material to a renderer and
  returns the material. `made.laid(mesh)` is the mesh with uvs that lay the
  pictures at their true size by the way each vertex faces, `scale` the item's
  and `turned` with the pictures on their side.
- The pictures repeat without a seam. `side`, a power of two from 16 to
  `TEXTURE_SIZE`, is the longer side; the shorter is the power of two nearest to
  as fine. With `blocks` color and roughness are in BC7 (std.gfx3d.110). The same
  description gives the same bytes.
- `kept(what, folder, side: 1024, blocks: false)` is `make` that keeps its result
  in a file under `folder`, named by the description, and reads it from there
  the next time. A broken file is made again; a folder that can't be written is
  no error.

*(ADR 1941)*

```ail rules=std.gfx3d.165
use std.gfx3d
use std.gfx3d.pattern
use std.gfx3d.render

fn main() ! render.RenderError
    mut r := render.software()
    made := pattern.make(pattern.Pattern.Brick(pattern.Bricks(bond: Flemish, color: 0xa86a48)), side: 64)
    brick := made.add(mut r)?
    wall := r.add_mesh(made.laid(gfx3d.box(4.0, 3.0, 0.2)))
    item := brick.item(wall, gfx3d.v3(0.0, 1.5, 0.0), seed: 3, age: 0.5)
    print("{made.wide:.3} {made.tall:.3} {item.settled()}")   # 1.688 1.200 true
```

**std.gfx3d.166** — `gfx3d.steadied(roughness, normals, rough: 1.0)` is the
roughness picture with smaller sizes that are rougher by how far the normals
under each of their pixels point apart: with `m` the length of the mean of those
directions, `r^4 + 2 - 2 m` is the fourth power of the new roughness, `r` being
the old one times `rough`, the item's. The largest size, red, blue and alpha
stay, and so does what lies under normals that are alike. Both are plain
textures of one size. *(ADR 1942)*

```ail rules=std.gfx3d.166
use std.gfx3d
use std.image

fn plain(r int, g int, b int) gfx3d.Texture
    gfx3d.texture(image.Image(width: 2, height: 2, pixels: bytes.from_list([[r, g, b, 255][n % 4].to_u8() for n in 0..16])))

fn main()
    out := gfx3d.steadied(plain(128, 100, 255), plain(128, 128, 255))
    print("{out.levels.len()} {out.levels[1].pixels[1]}")   # 2 100
```

**std.gfx3d.167** — `Material.clear`, 0 to 1, is how much of a clear layer lies
over the surface, and `clear_rough`, 0.05 by default, how rough the layer is.
It mirrors lamps, the sun and the surroundings in white: 0.04 head on, all at
the edge, times `clear`, by the mesh's normal without the picture's bumps.
What it mirrors is taken from everything under it. Wear takes it off and lying
snow covers it. Screen reflections (std.gfx3d.84) stay those of the surface
under it. `material.glint`, `material.cover` and `material.bent` are the rules
every renderer runs. *(ADR 1943)*

**std.gfx3d.168** — `Material.brush`, -0.95 to 0.95, is how strongly the surface
is brushed in fine lines: along its picture's u above 0, along its v below 0.
With `a` the square of the roughness, the highlight has `a * (1 - |brush|)`
along the lines and `a * (1 + |brush|)` across them, so it is drawn out across
them, and so are the surroundings. A mesh whose picture does not spread has no
lines. Grime, damp and lying snow take the lines away. With `brush` and `clear`
0 a material is lit as std.gfx3d.81 says. *(ADR 1943)*

```ail rules=std.gfx3d.167,std.gfx3d.168
use std.gfx3d.material

fn main()
    lacquer := material.cover(material.Layer(cv: 1.0, clear: 1.0, clear_rough: 0.05))
    print("{lacquer.share:.2}")   # 0.04
    steel := material.Material(metal: 1.0, rough: 0.35, brush: 0.8)
    print("{steel.varies()} {material.Material(metal: 1.0).varies()}")   # true false
```
