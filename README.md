# Caledon

**A custom 2D game engine written in C++20, with its own physics, rendering, input, module system, and a Unity-style editor.**

Caledon is a from-scratch engine built to understand what happens *underneath* tools like Unity: how a frame is stepped, how colliders find each other, how a solver resolves contacts, how an editor edits a live scene, and how game code plugs into an engine without the engine knowing about it. It is 2D-first, with its architecture planned around adding 3D later.

Development is documented milestone by milestone in a public dev log on [LinkedIn](https://www.linkedin.com/in/chandler-mays-40385516b/).

---

## Highlights

- **Editor:** a Dear ImGui editor modeled on Unity's layout, with a Project Hub, Hierarchy, Inspector, Project panel, and Scene and Game views, plus full undo/redo and an in-editor Play mode.
- **2D rigid-body physics, written from scratch:** box, circle, capsule, edge and composite colliders; contact manifolds; an iterative contact solver with restitution, friction and material combine modes; sleeping; collide-and-slide; raycasts, shape casts and overlap queries.
- **Unity-style callbacks:** `OnCollision` / `OnTrigger` Enter, Stay and Exit are delivered to every Component on the colliding GameObjects.
- **Reflection:** each component describes its properties once, and that single description drives the Inspector, scene saving and Play mode, for engine and game components alike.
- **Data-driven scenes:** scenes are saved as human-readable JSON, and the game plays only scenes authored in the editor.
- **Modular architecture:** the engine is a static library, the game is a separately built DLL, and the engine loads it at runtime through a small, versioned module interface.
- **GameObject / Component scene model:** local Transforms with parenting, deferred destruction and stable 64-bit object IDs.
- **Action-based input:** input actions and action maps with axis bindings (e.g. WASD + arrow keys mapped to one `MoveHorizontal` axis).

---

## Architecture

```
Caledon.slnx
├── CaledonEngine   (.lib)  Core engine: subsystems, scene model, physics, rendering, input, reflection, serialization, module loading
├── CaledonEditorCore (.lib) Editor logic without UI: scene document, undo/redo commands, selection, settings, Scene view queries
├── CaledonEditor   (.exe)  Editor application built on Dear ImGui (docking): Project Hub + editor panels
├── PacMan          (.exe)  Game player: loads a project and plays its first scene
├── PacManModule    (.dll)  Game logic (components, input actions), loaded by the engine at runtime
└── Tests/
    ├── CaledonTests (.exe) Google Test suites for the engine and CaledonEditorCore, with fixture projects
    └── GoogleTest   (.lib) Google Test, built from the vendored source
```

The editor links CaledonEditor.exe → CaledonEditorCore.lib → CaledonEngine.lib. Nothing in CaledonEditorCore includes ImGui, so the tests link it without a window.

PacMan is the first game Caledon is being built to run; the engine itself is genre-agnostic.

**Design rules the codebase follows**

- The engine is organized into **subsystems** (Window, Input, Rendering, Physics2D, Scene, Module, Logging) owned by an `EngineManager` and reached through an `EngineContext`.
- `EngineContext` is never passed down to `GameObject` or `Component`, so gameplay code stays decoupled from engine plumbing.
- `CaledonEngine` never includes ImGui. The editor reads the engine's reflection data and decides how to draw it.
- SDL is wrapped behind engine APIs (`CaledonEngine/API/SDL`), so SDL types stay out of engine and game headers.
- Objects are referenced by stable IDs rather than raw pointers wherever a reference can outlive a frame (undo/redo, selection, Play mode).
- World space is in units with +y up; the camera is the only place that converts to screen pixels (1 unit = a sprite's pixels-per-unit, 100 by default).
- Physics math lives in pure free-function files (`ShapeQueries2D`, `ShapeDistance2D`, `ShapeManifold2D`, `ShapeCasts2D`, `ShapeMass2D`) separate from the components that use them.

---

## Editor

The editor opens to a **Project Hub** for creating or opening projects, then builds the editor around the chosen project.

| Panel | What it does |
| --- | --- |
| Project Hub | New Project, Open Project, and a recent-projects list (missing projects are flagged) |
| Hierarchy | Create, rename, duplicate, delete, re-parent and reorder GameObjects; toggle active; multi-select |
| Inspector | Edit Transform (Local or World) and component properties; Add / Remove Component; multi-object editing |
| Project | Browse `Assets/`; create, rename, duplicate, move and delete files (deletes go to the Recycle Bin); open scenes |
| Scene | Editor camera (pan, zoom to cursor, frame selection), click and box selection, move gizmo with grid snapping, overlays for grid, selection, colliders and camera bounds |
| Game | The scene through its main `Camera2D`, letterboxed to the project's reference resolution |

- **Undo / redo** (Ctrl+Z / Ctrl+Y) covers property edits, creation, deletion, renaming and re-parenting. A drag is one undo step.
- **Play mode** (Ctrl+P, with Pause and Step) runs a copy of the scene in its own physics world. Edits made while playing are discarded on Stop and never saved, and the editor is tinted while playing.
- **Saving** (Ctrl+S) asks before discarding unsaved changes when opening another scene, closing the project or quitting.

### Projects

A Caledon project is a self-contained folder:

```
PacMan/
├── PacMan.caledon        Project manifest (JSON): scene list, physics settings, reference resolution, game module
├── Assets/               Scenes and other source assets (version-controlled)
├── Binaries/             The game module, per build configuration (generated, ignored by Git)
└── Library/              Per-project editor state (generated, ignored by Git)
```

The game module is optional. A project without one can still use all built-in components, and a module that fails to load is reported in the editor instead of preventing the project from opening.

---

## Physics

The physics system was built in dependency-ordered stages, each committed and verified before the next:

| Stage | What it added |
| --- | --- |
| Scaffolding | `Collider2D`, `RigidBody2D`, materials, body types, settings |
| Geometry | Shape generation, bounds, shape hashing, pure geometric queries |
| Queries | Raycasts, circle casts, overlap and spatial queries |
| Mass | Mass, center of mass and inertia per shape |
| Contacts | Contact manifolds, contact tracking, collision and trigger callbacks |
| Solver | `ContactSolver2D`, physics step integration, sleeping |
| Shapes & slide | Capsule and edge colliders, `RigidBody2D::Slide` (collide-and-slide) |

Each scene owns its own physics world, so the editor's Play copy never collides with the scene being edited.

### Physics scenarios

Five sandbox scenes (no gravity, gravity, bounce, a ramp, and a heavy ball knocking over a pyramid) live in `Tests/Fixtures/Sandbox/` as a test fixture project. The test suite plays each one and checks the result; `Sandbox.caledon` can also be opened in the editor to watch them.

---

## Building

**Requirements**

- Windows
- Visual Studio with the **Desktop development with C++** workload (toolset v145, C++20)

**Steps**

1. Clone the repository.
2. Open `Caledon.slnx` in Visual Studio.
3. Build the solution.
4. Choose a startup project and run:
   - **CaledonEditor** opens the Project Hub. Use **Open Project...** and select `PacMan/PacMan.caledon`.
   - **PacMan** plays the PacMan project directly. Its debugger arguments already pass `--project` with the path to `PacMan.caledon`.

Build the editor and the game module in the same configuration (Debug with Debug, Release with Release). Each configuration's module is copied to `PacMan/Binaries/<Configuration>/`.

All third-party libraries are included in the repository, so no package manager setup is needed.

Logs go to `%LOCALAPPDATA%\Caledon\Logs` (Debug builds).

### Tests

Build **CaledonTests**, then run the suites from **Test Explorer** (Visual Studio's Google Test adapter finds them) or from the command line:

```
Build\Debug\CaledonTests\CaledonTests.exe
Build\Debug\CaledonTests\CaledonTests.exe --gtest_filter=Sandbox*
```

---

## Roadmap

- [x] Milestone 1: Restart plan and project structure
- [x] Milestone 2: Rendering
- [x] Milestone 3: Input and the engine ↔ game module bridge
- [x] Milestone 4: 2D physics
- [x] Milestone 5: Editor (Project Hub, Hierarchy, Inspector, Project panel, Scene and Game views, undo/redo, Play mode, JSON scenes)
- [ ] Milestone 6: Gameplay foundations (automated tests, script lifecycle, textures, object references, prefabs, a first PacMan slice)
- [ ] Building standalone games from the editor
- [ ] 3D support

Caledon 2.0 is a ground-up restart. The original version lives at [chandlermays/CaledonEngine](https://github.com/chandlermays/CaledonEngine).

---

## Third-party libraries

- [SDL3](https://github.com/libsdl-org/SDL), SDL3_image, SDL3_ttf, SDL3_mixer, SDL3_net
- [Dear ImGui](https://github.com/ocornut/imgui) (docking branch)
- [nlohmann/json](https://github.com/nlohmann/json)
- [GoogleTest](https://github.com/google/googletest) (v1.17.0, `googletest/` only)

## License

[MIT](LICENSE) © 2026 Chandler Mays
