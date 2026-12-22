# ProjectD Organization

Orientation guide: what goes in each folder and what must **not** go there.
Logic and organization only, no code.

The guide describes the **target** structure. Where the code is not there yet,
the gap is listed under "Known gaps" at the end.

## Dependency rules

```text
common  <--  client
common  <--  server
```

- `common` **never** depends on Vulkan, windowing, UI or the GPU.
- `common` may depend on: glm, Assimp, a networking/serialization library.
- `client` and `server` never depend on each other, only on `common`.
- Client and server may run separately, together, or the client may connect
  to a remote server. Nothing in `common` may assume which case applies.
- The engine never includes anything from `src/common_mods`, `src/client_mods`
  or `src/server_mods`. Mods include engine headers, never the other way around.

### Client layers

Inside `client/`, a module may only include modules **below** it:

| Layer (top to bottom)                          | May depend on                                  |
|------------------------------------------------|------------------------------------------------|
| App: `main.cpp`, `Render.*`, `ConfigTable.hpp`, `ui/` | everything below                        |
| `render/`                                      | `raytracing/`, `scene/`, `resources/`, `vulkan_core/` |
| `raytracing/`                                  | `resources/`, `vulkan_core/`                   |
| `scene/`                                       | `resources/`, `vulkan_core/`                   |
| `resources/`                                   | `vulkan_core/`                                 |
| `vulkan_core/`                                 | nothing in `client/`                           |

`scene/` and `raytracing/` do not depend on each other. Anything they both need
goes down into `resources/`, or up into `render/` if it coordinates them.

---

## `common/`

### `common/geometry/`
Pure geometric types.
- AABB, Ray, Triangle, Transform
- MeshData (positions, indices), SubMesh (range, bounds)
- Not allowed: buffers, Vulkan.

### `common/assets/`
Asset loading, identity and versioning (**code only**, never asset files).
**The only Assimp entry point in the project.**
- Importer returns plain CPU data:
  - per-submesh geometry (always)
  - optional visual attributes (normals, UVs, tangents)
  - materials as plain data (texture paths, opaque/mask/blend flags)
  - skeleton and animation clips
- "Geometry only" mode for the server; full mode for the client.
- Submeshes stay **split by material** (they are not merged at import time).
- AssetStore / AssetRegistry:
  - resolves `namespace + version + asset-name` to a local path
  - the path is the ID: two assets can never share the same ID
  - stores a content hash per asset, used only for integrity checks
  - several versions of the same asset can coexist
- Not allowed: GPU upload, GPU textures, model/texture files (those live in
  the root `assets/` folder).

### `common/animation/`
Deterministic animation, CPU only.
- Skeleton, clip sampling, pose computation.
- The server controls the animation step; the client advances using network time.
- Not allowed: GPU skinning (lives in `client`).

### `common/accel/`
Acceleration structures. Everything BVH/AS lives here.
- Root: the container type (`AS`), primitive references and build utilities.
- `builders/`: median split and binned SAH. The builder is templated on BVH width.
  Also supports **joining several BLAS trees into one** (used for logical body parts).
- `blas/`, `tlas/`: build one BLAS from a submesh, and the TLAS from placed BLAS.
  The input here is plain CPU data (bounds, inverse transform, indices).
- `nodes/`: BVH nodes, BLASInstance, TLASInstance.
- `query/`: CPU raycast, overlap and collision.
  Queries accept a **max depth**: traversal stops at that depth and the node
  bounds are used as the approximation (no triangle tests).
  The folder exists; the queries are not written yet.
- `config/`: width (2 to 32) and split (median or SAH), chosen **per side and
  per structure** (client/server, BLAS/TLAS) in CMake. The client widths are
  passed to GLSL with `-D`. They are not defined on `game_common`, so the two
  sides can differ. GPU-packed node layouts live next to the shader backend,
  not here.
- BLAS is **per submesh** (shared between instances, key = asset + submesh index).
  The TLAS references BLAS by ID.
- BLAS refit support (animation).
- Not allowed: Vulkan buffers, Vulkan native AS.

### `common/world/`
Facade used by both server and client.
- Registers assets (creates one BLAS per submesh).
- Adds / moves / removes instances (feeds the TLAS).
- Answers queries (raycast, overlap).
- **Single source of truth** for instances and transforms.
- Marks what changed ("dirty"); client backends consume this to stay in sync.

### `common/net/`
Shared networking. See the dedicated section below.
- `protocol/`: message definitions and serialization.
- `transport/`: transport abstraction (real network and local loopback).
- Not allowed: client-only or server-only session logic.

### `common/mod_loader/`
Mod loading API, usable by both sides, no Vulkan. Anything that needs a mod's
code calls it, at any time.
- Reads `mod.json` and checks name, version, game version and build type against
  the values baked into the binary.
- Resolves dependencies and load order.
- Platform layer over `dlopen` / `LoadLibrary`.
- Public header of the single `extern "C"` entry point and the `HostApi` table
  handed to it.
- Generic registry of named extension points; unloads in reverse order.
- Reads and compares `mods.json` (see the Mods section).
- Not allowed: knowing any specific extension point. Those interfaces live in
  each side's `mod_api`.

---

## Collision grouping and animated meshes (decisions)

**Submesh grouping**
- Submeshes remain separated by material in the asset.
- The server decides which submeshes form a logical part (for example "arrow tip"
  or "torso") and **joins their BLAS trees into one** when it builds its world.
- The grouping is server-side configuration, not data baked into the model file.
  The model stays neutral; different servers or mods may group it differently.

**Animated meshes**
- Animation itself must be precise (pose from `common/animation`, BLAS refit).
- The server does **not** test triangles. It sets a **maximum BLAS depth**, and
  tests stop at the node bounds at that depth. The result is an approximation
  by design, not a perfect geometry test.
- The depth limit is a parameter of the query, so it can differ per use
  (hit detection vs. broad checks).

---

## Assets: naming, versioning and distribution (decisions)

**Layout** (project root, not under `src/`)

```text
assets/<namespace>/<version>/<asset-name>
```

**Namespace**

| Namespace            | Meaning                                         |
|----------------------|-------------------------------------------------|
| `default`            | Official version of the game                    |
| `<name>_mod`         | A mod                                           |
| `server_<name>`      | A server that differs from the official version |

**Version**
- Either the game version alone (`1.2.3`) or the game version plus the model
  version, in the form `<game version>_<model version>` (for example `1.2.3_m12`).
- Several versions coexist side by side. A new version is created only when an
  asset changes.

**Asset name**
- Lowercase ASCII, snake_case, no spaces, no hyphens.
- Unique inside its version folder.
- The name applies to the asset **folder**. Files inside keep their original
  names, because glTF files reference their buffers and textures by relative path.

**Identity**
- An asset is identified by `namespace + version + asset-name`, which is also its
  path. Two assets cannot share the same path, so ID conflicts (for example between
  mods) cannot happen by construction.
- The content hash is not identity; it only checks that the file is intact.

**Version control**
- Asset files are **not** stored in the repository. Only license and attribution
  files (`ASSETS_LICENSE.txt` and each asset's `license.txt`) are tracked.
- This matches the distribution model: the official assets come from the client's
  download sources, not from the repository.

**Validation and transfer**
1. The server sends a manifest of the assets it uses (IDs and hashes).
2. The client checks what it has locally.
3. For anything missing or with a different hash, **the client is responsible for
   getting it**. The server never sends asset files.
   - The client ships with its **own built-in manifest of download sources**.
   - The server may also provide a source (for example a URL) for the assets it uses.
   - Both can be used; the order of precedence is described under Open points.
4. The client verifies the hash after downloading. A mismatch is an explicit error.
5. Assets of a server that differs from official go into that server's
   `server_<name>` namespace, so no separate cache folder is needed.

---

## Networking: who decides what

The **server decides** which model is which. The client does not choose, it only resolves.

1. Client connects.
2. Server sends the **asset manifest**: namespace, version, asset-name, hash.
3. Client resolves each entry to a local file through the `AssetStore`.
4. Missing or mismatched assets are fetched by the client (flow above).
5. Server sends entity state: entity ID, asset ID, transform,
   animation state/time.

Consequences:
- Asset identity is stable and defined by namespace, version and name.
- Local mode (client + server on the same machine) uses the loopback transport:
  same protocol, no special path.
- Animation messages carry simulation time, not the final pose.

---

## Mods (decisions)

Mods are native C++ built together with the game and loaded as shared libraries
(`.so` on Linux, `.dll` on Windows).

**Source layout.** The three folders are siblings of `common`, `client` and
`server` on purpose, so the engine source globs never compile mod code into the game.

```text
src/common_mods/<name>_mod/   code compiled into both outputs
src/client_mods/<name>_mod/   client-only code
src/server_mods/<name>_mod/   server-only code
```

- One `mod.cmake` per mod, in any one of the three folders, declares it with
  `add_game_mod(<name>_mod VERSION <mod version> DEPENDS ...)`. It is processed by
  `cmake/GameMods.cmake`.
- Common mod code follows the `common` rules (no Vulkan). It is compiled once per
  side, so the server build catches any violation.
- A mod's assets use the same name as namespace: `assets/<name>_mod/<version>/...`.

**Output**

```text
<build>/mods/<name>_mod/<version>/
├── mod.json
├── <name>_mod_client.so|.dll
└── <name>_mod_server.so|.dll
```

- At most two binaries per mod, one per side. There is never a `common` binary.
  A side without code (its own or common) gets no file.
- The build writes straight into the game's build folder, so one build produces
  game and mods. The four variants (Linux/Windows, Debug/Release) keep their own
  build folders and use the existing build scripts. `make Mods` rebuilds only mods.

**Version**
- `<game version>_<mod version>`, for example `1.0.0_m1`.
- A mod is valid only for the exact game version and build type (Debug or Release)
  it was built with, because it is built from the game's own headers.
- Name, version, game version and build type are also baked into each binary, and
  the loader refuses a mismatch with `mod.json`.

**`mod.json`** (generated by the build, never written by hand, next to the binaries)
- `name`, `version`, `game_version`, `build_type`.
- `dependencies`: list of `{ name, version }` (the version is optional).
- `client`, `server`: file name **without extension** of each binary that exists.
  The loader adds the platform extension, so one manifest works on both systems.

**`mods.json`** (the list of mods a server runs; not the same file as `mod.json`)
- Name and version of each active mod.
- Sent by the server to the client when it connects. The client compares it with
  its installed mods and refuses to join if one is missing or different.
- Nothing else comes from the server: **no mod code is ever downloaded or executed
  because a server asked for it.**

**Loading**
- The server loads its mods at start-up only.
- The client may load (and unload) mods at runtime, for example when joining a server.
- Loading and unloading happen at a safe point (between frames, GPU idle), and a
  mod's providers are always removed from the extension points before its library
  is unloaded.

**Extension points**
- The game names them. Each has an interface (for example the clear value provider
  used by `CommandManager`) and a collection that the game reads.
- A mod registers its implementations by name through the `HostApi` table passed
  to its entry point. A mod never links against game symbols, so it works the same
  on Linux and Windows.

**Boundary rules** (what may cross between the game and a mod)
- Plain data, Vulkan structs and interfaces with virtual functions.
- No `std::` containers or strings in interface signatures. The game hands the mod
  small helper objects (sinks) and the mod only calls them, so memory is always
  allocated and freed on the same side.
- No exceptions and no `dynamic_cast` / `typeid` across the boundary. The MinGW
  Debug build already needs a workaround for `type_info`.
- A mod owns its providers and destroys them; the game only holds pointers until
  they are unregistered.

**Build scripts**
- The `mods/` folder is its own tree inside the build folder. A script that
  collects DLLs for the game (the Windows one copies every DLL found in
  subfolders next to the executable) must skip `mods/`.

---

## `server/`

- `net/`: client sessions, manifest, state snapshots.
- `mod_api/`: interfaces and extension points a server mod can use.
- `simulation/`: simulation loop, animation step control, decision of which asset
  each entity uses.
- `collision/`: server-side grouping of submeshes into logical parts and
  depth limits for queries. Uses `common/world`.
- Not allowed: rendering, Vulkan, sending asset files.

---

## `client/`

Files at the client root are application glue: `main.cpp`, `Render.*` (frame
orchestration) and `ConfigTable.hpp`. The table holds present mode, the optional
CPU frame cap, resource capacities (textures, materials, instances, lights) and
the ray-tracing backend choice. BVH width and split stay in `common/accel/config`.

### `client/vulkan_core/`
Pure Vulkan infrastructure, generic and reusable.
- `CoreVulkan`, `BufferManager`, `VulkanDebugMarker`
- `swapchain_framebuffer/`: swapchain and framebuffer management.
- `image/`: image creation, views, mipmaps, multisampled color targets.
- `render_pass/`: generic render pass helpers.
- `graphics_pipeline/`: shader module loading and pipeline-state helpers.
- Knows nothing about scene, BVH, materials or specific passes.

### `client/resources/`
GPU resource upload. `ResourceManager` owns every mesh (`Mesh*`; callers do not
delete) until `clear()`, and asks the acceleration backend to build a BLAS
after the upload.
- `mesh/`: vertex/index buffers, GPU mesh. The Vulkan vertex-input description
  is `VertexLayout`; the plain vertex is `common/geometry/Vertex`.
- `material/`: materials and the material descriptor set. Binding 1 is
  `sampler2D`, binding 2 is `samplerCube`, binding 3 is `samplerCubeArray`.
  The top two bits of a texture index select which sampler the shader uses.
- `texture/`: KTX2 load (`TextureAsset`), the GPU image (`TextureImage`),
  samplers, and the stb implementation file. Six square faces become a cubemap;
  several cubemaps in one file become a cube array. Anything else stays a 2D
  or 2D-array view.
- Consumes the plain data from `common/assets`.

### `client/scene/`
Renderable scene state.
- `instance/`: renderable instances, per-instance data and registration.
- `camera/`, `light/`, `particle/`: data, descriptors and registration.
- Fed by the state that arrives from the network.
- Not allowed: draw commands, batching, pipelines.

### `client/raytracing/`
- `IAccelerationBackend`: one interface. `AccelerationBackendFactory` builds it
  from `Config::RayTracingConfig`. `RayTracingSelector` picks hardware when
  lighting asks for ray tracing, `preferHardware` is set, and the device
  exposes a ray query. Otherwise it picks the shader BVH.
- `shader_bvh/`: the CPU BVH is uploaded to storage buffers and traversed in
  the fragment shader. Vulkan 1.2 is enough. `TlasGpuGroup` is one frame in
  flight: the device buffers the shader reads, and the host staging copied
  into them. GPU-packed records (`TLASInstanceGPU`, `BLASGpuInfo`) live here.
- `hardware_rt/`: native AS (`VK_KHR_acceleration_structure` and ray query).
  One BLAS per submesh at load. One TLAS per frame in flight, rebuilt on the GPU.
- The backend adds its bindings to the global descriptor set (set 0), after
  the camera.
- Not allowed: the CPU BVH itself (lives in `common/accel`).

### `client/render/`
Drawing. Everything that records or configures a pass.
- Root: `RenderBatch`, `BatchKey`, `GraphicsPipelineManager`, `GlobalDescriptorManager`.
- `render_pass/`, `frame_buffer/`, `buffers/` (GBuffer, transparent GBuffer,
  deferred lighting targets and their descriptors).
- `pipeline_layouts/`, `pipelines/`: one layout and one pipeline provider per pass,
  including particles.
- `record/`: draw command recording per pass, including particles.
- `command_buffer/`: command buffer management for the frame.
- Passes: geometry/GBuffer, transparency, lighting, composite, particles.
- Asks the acceleration backend for the structure and picks the path at runtime.

### `client/net/`
- Server session, manifest handling, applying snapshots to `scene` (**planned**).
- Asset downloader: fetches missing or mismatched assets into the right
  namespace folder and verifies their hash.
- Built-in source manifest shipped with the client, plus any source the server provides.

### `client/mod_api/`
- Public interfaces a client mod can implement (the providers) and the names of the
  client extension points. This is what a client mod includes.
- Only declarations: no draw code.

### `client/ui/`
- ImGui and screens. No game logic or heavy rendering.

### `client/shaders/`
- GLSL sources, separated from models.
- One folder per pass: `geometry/`, `lighting/`, `composite/`, `particles/`.
- `material_sample.glsl` (shaders root) samples a material texture as 2D, cube
  or cube array. The geometry fragment shaders and
  `lighting/lighting_resources.glsl` include it.
- `lighting/` also has `lighting_main.glsl` and two fragment entry points:
  `deferred_lighting.frag.glsl` (shader BVH) and
  `deferred_lighting_rayquery.frag.glsl` (hardware ray query).
- `raytracing/` is includes only: `bvh.glsl`, `geometry_access.glsl`,
  `shadow_bvh.glsl`, `shadow_rayquery.glsl`.
- A cube-array sample needs the device feature `imageCubeArray`. `CoreVulkan`
  requires it when the device is created.
- Files named `*.vert.glsl`, `*.frag.glsl`, `*.comp.glsl` are compiled
  automatically; any other `.glsl` is an include, reached with `-I` on the
  shaders root.

---

## Project root

- `assets/`: namespaced and versioned assets (layout above). The server also
  reads geometry from here.
- `uml/`: documentation, including this guide.
- `cmake/`: CMake modules (`GameMods.cmake`).
- `src/{common,client,server}_mods/`: mod sources (see Mods).
- `lib/`: third-party code. `build/`: build output.

---

## Known gaps

These are places where the code does not yet match the guide.

**Needs splitting** (the file mixes responsibilities; do not move, split first)

| File | Problem | Parts and destination |
|------|---------|-----------------------|
| `shader_bvh/TLASBuildInput.hpp` | A second build input, with GPU buffer addresses, beside the plain one in `common/accel/tlas` | keep the GPU record in `shader_bvh`; callers of the CPU build use `common/accel/tlas` |
| `RenderInstanceManager` | Instance state mixed with batch registration and the TLAS rebuild | state -> `common/world` (long term) and `scene`; registration and the TLAS call -> `render` |

**Layer violations** (re-run the include checks to confirm the current state)
- `scene/` includes from `render/` (`RenderBatch`, `GraphicsPipelineManager`,
  `BatchKey`) and from `raytracing/` (`AccelerationBackendFactory`). Comes from
  `RenderInstanceManager` owning batch registration and the per-frame TLAS rebuild.
- `resources/ResourceManager` owns the `IAccelerationBackend` and includes
  `raytracing/`. `raytracing/` no longer includes `resources/mesh`. It is not a
  cycle, but `resources/` still must not know `raytracing/`. Whoever coordinates
  (`render/` or `Render.cpp`) should create the backend and call it after a mesh
  is uploaded.

**Pending cleanup**
- `render/layouts/` (`IPipelineLayoutProvider`, `MeshPipelineLayoutProvider`) should
  be merged into `render/pipeline_layouts/`.
- `triangle.vert.glsl` / `triangle.frag.glsl` fit no pass. Check whether any code
  references them; delete if not.
- Asset folder `thresher_-_base` breaks the naming rule (hyphens).
- `AssimpModelLoader` still runs with `PreTransformVertices`, so the node graph,
  bones and animations described under `common/assets` are not produced yet.
- Empty folders that Git will not track: `common/animation`, `common/world` and
  `common/accel/query` exist only on disk. Add a `.gitkeep` or create them when
  the first file arrives.
- The hardcoded model paths in `Render.cpp` must point to the new asset layout
  for any newly added model.
- `common/mod_loader`, both `mod_api` folders, the `HostApi` and the list of
  extension points do not exist yet. `cmake/GameMods.cmake` is written but untested.
- The engine globs (`src/client`, `src/server`, `src/common`) need no change for
  mods, because mod sources are in sibling folders.

---

## Open points

1. **Source precedence and trust** (proposal): the client's built-in sources come
   first for the namespaces they cover (for example `default`). A source provided
   by a server applies only to that server's own `server_<name>` namespace (and
   anything it declares there), so a server can never redirect the download of
   `default` or other namespaces' assets.
2. **Client unloading** (to confirm): the guide assumes the client can unload mods
   at runtime, for example when leaving a server. If the client only loads, the
   unload rules can be dropped.
3. **`HostApi` and extension points**: which extension points exist first (clear
   values, ...) and how a mod orders its providers.
4. **`mods.json` details**: where each side keeps its list of enabled mods, and
   whether the list carries a binary hash.