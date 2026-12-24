# 1692. `std.gfx3d`: real 3D rendering

- **Status:** Accepted
- **Date:** 2026-12-22
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 17 — Standard library; GUI; GPU
- **Spec rules:** `std.gfx3d.1`-`std.gfx3d.10` ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Requested by:** the designer: "we need real 3d. no shortcuts with ail". The first user is Unseen, a strategy game with a 3D map.
- **Related:** [ADR 0957](0957-shared-surface-transport.md), [ADR 0958](0958-gpu-compute-first.md) (step 2), [ADR 1501](1501-gpu-msl-to-spirv.md)

## Context

AIL had GPU compute and 2D drawing, but no meshes, camera, depth buffer, lighting or graphics pipeline. ADR 0958 put drawing after compute.

## Decision

**A scene is plain values.** `std.gfx3d` has meshes, instances, a camera (one view-projection matrix), a light and a scene. Meshes are added to a renderer once; a frame is only instances, so color, height and glow change every frame without an upload. The same scene drives every backend, off-screen tests and picking.

**Hardware pipelines, written in AIL.** The renderer is AIL over the platform's graphics API: Metal on macOS, Vulkan on Linux and Windows. The app host draws no 3D. A CPU rasteriser with the same rules runs where there is no supported GPU and is the reference for the GPU backends.

**Frames go from the GPU to the window with no copy, on every system.** **So far macOS and Linux on X11 do.** Windows, and Linux under Wayland, render on the GPU and then copy each frame through the CPU into the shared mapping of ADR 0957. The Windows host has the same child window as X11, off unless `AIL_3D_PRESENT=direct`, until `tools/job3d/job.ps1` passes on a Windows GPU: it may turn out that a driver will not present to another process's window, and then the program has to make the child itself. The host is a separate process. On macOS the two share an IOSurface, which the host sets as a layer's contents under the canvas's ops. On X11 the host instead makes a child window inside the canvas, which takes no input, and the program presents its own Vulkan swapchain to it; since that window covers the canvas, the host draws the canvas's ops into shared memory and the program blends them over each frame, so only the overlay crosses the CPU, and only when it changes. A dma-buf imported by the host was rejected: GTK 3 draws with cairo and would copy it back to the CPU. Wayland gives one process no way to draw into another's window. An IOSurface reaches the host as a Mach port, sent once over a name the host takes at the program's request. The program waits for the GPU, then names the surface by its number. Three surfaces are used in turn. The shared-memory route of ADR 0957 stays for hosts and renderers without this, and `AIL_3D_PRESENT=copy` selects it for comparison.

**The 3D view is a `std.app` canvas.** Panels and controls are ordinary nodes, the canvas's ops are drawn over the picture, and its mouse, wheel and key events arrive as usual.

**Shaders.** The two built-in shaders exist twice: MSL for Metal and SPIR-V built word by word in AIL for Vulkan, small enough to keep in step, with the pixel test comparing both against the CPU. Shaders written by the user come later and will be written once, in MSL, translated by `std.gpu.msl` (ADR 1501) once it has vertex and fragment stages.

## Pull requests, in order

1. Scene, meshes (with extruded outlines), camera, one light, picking, CPU rasteriser, Metal pipeline with depth and 4x MSAA, the window view with its overlay, the macOS host.
2. Vulkan backend for Linux and Windows (software Vulkan for tests).
3. The direct window in the Linux (X11) and Windows hosts.
4. Transparency (rings): `Instance.alpha`, drawn after the opaque items, farthest first, front faces only. Placing labels and the pointer: `Camera.project` and `Camera.on_plane`, with the labels themselves in the 2D overlay. Lines and arcs: `gfx3d.tube` and `gfx3d.arc` build ordinary meshes, so every renderer draws them unchanged. Particles are small instances.
   Both GPU backends draw all opaque instances of one mesh and textures with one instanced call, their matrices and colors in a second vertex buffer (#3003); `Scene.plan` says which, so the backends agree.
   Skinned models (std.gfx3d.26, #3005) bend in the vertex shader from a buffer of joint matrices, and in AIL in the CPU rasteriser; a renderer keeps separate pipelines for them so other meshes cost nothing more. Bending on the CPU and uploading each frame was rejected: it costs per vertex per character in the program's frame.
5. A soft shadow map: one 2048 map fitted to the scene each frame, 3 by 3 samples, the same formula in the CPU, SPIR-V and MSL versions. In Vulkan the map is copied into a storage buffer, so the shaders need no sampler. Model files: OBJ and binary glTF read in AIL into one mesh per material (std.gfx3d.15, .16). Textures (std.gfx3d.17, .18) are sampled trilinearly from mipmaps the library makes itself, so every renderer reads the same levels; texture alpha is used by cut-outs only (std.gfx3d.25, #3005): an alpha test in every renderer and in the shadow map. Point lights (up to 32, no shadows) and a Blinn highlight per instance (std.gfx3d.21, .22) need the pixel's place in the world, so those scenes use a third shader variant; scenes without either keep the cheaper ones. Normal and roughness maps (std.gfx3d.23, .24, #3011) read the same `uvs`; the frame each triangle's uvs make comes from screen derivatives in the shaders and from the corners in the CPU rasteriser, the same result, so meshes carry no tangents. Scenes with maps use the lamp shader variant. Then metalness and a sky for ambient light.
6. 3D inside `std.gfx` games; user shaders.

## Amendment, 2026-12-23: a frame under way is the default in a macOS window (kksimp/ail#3056, #3057)

Measured on an M2 (8 GB) at 1920 by 1080, a world of 20,576 items with every lighting effect on, in a window: waiting
for each frame 33 frames a second (middle 33.33 ms; the program's 9.5 ms and the GPU's 9.0 ms miss one refresh
together), with a frame under way 60 (middle 16.68 ms, 99th in 100 24.90). The small demo with 10 ms of program work a
frame: 32 to 56. The cost is one refresh, 16.7 ms at 60 Hz, between a `show` and its picture for a program light enough
to have fitted anyway; `Viewport.set_ahead(false)` or `AIL_3D_FRAMES=wait` gives that back.

- **Off by default, on by a call**: rejected, a program near the limit halves its frame rate without knowing why, which
  costs more than one refresh of delay.
- **Choosing by the last frames' times**: rejected for now, the delay would change while the program runs.

## Rejected alternatives

- **Render in the host** (Swift, C#, C). Three renderers outside AIL, and every scene change crosses a JSON pipe.
- **Return each frame as an image and draw it.** Copies every frame twice. Kept for tests and picture export only (`Renderer.render`).
- **A rasteriser in compute shaders.** Gives up the hardware rasteriser, depth tests and MSAA.
- **Load the host into the program as a library.** The better end state (ADR 0957 names it), but it replaces the whole app host.

## Consequences

Finding an IOSurface by its number alone (`IOSurfaceIsGlobal`, deprecated) did not work between the two processes on the Mac this was tested on, which is why the port is passed. Frame pacing on the shared route follows a `CVDisplayLink`. On the test Mac both routes reach the display's 60 frames a second at 1100 by 700; drawing alone takes about 3 ms a frame into a shared surface and 40 ms with read-back.
