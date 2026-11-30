# Final touchups before the demo game

Goal: get one reliable **edit → save → reopen → play** loop, plus a basic FPS
controller. Then the showcase gym is just content.

## 1. Scene save/reopen — blocks everything

- [ ] Make `EEObject::SetFromProperties()` apply reflected properties.
- [ ] Implement `MakeObjectPtrCodec().Apply`: store the GUID first, resolve later.
- [ ] Add a fixup pass after all scene objects exist.
- [ ] Use a scene-local GUID table for `GameObject` pointers; keep `AssetRegistry`
      for assets only.
- [ ] Add a stable serialized type key for components. No `typeid(T).name()`.
- [ ] Rebuild components through `ComponentTypeTrait::factory`, then apply properties.
- [ ] Write `SceneSerializer`: version, objects, GUIDs, type keys, transforms,
      parent GUIDs, component arrays. Use `JsonSerializer` inside it.
- [ ] Load in two passes: create objects → apply properties → wire parents → `Initialize()`.
- [ ] Wire **File > Save / Open** in the editor.

Smoke test before moving on: a scene with a parent + child, non-default transform,
two component types, one `GameObject` pointer, and one asset pointer must survive
save → close → reopen → Play.

## 2. Assets and GUIDs

- [ ] `.meta` sidecars are the source of truth for asset identity.
- [ ] Generate readable `AssetManifest.json`.
- [ ] Generate `AssetManifest.bin` for runtime lookup.
- [ ] Detect duplicate and invalid GUIDs with clear errors.
- [ ] Verify asset fields are restored after disk load.
- [ ] Keep thumbnails beside `.eeproj`; no image bytes in JSON.

## 3. FPS controller foundation

- [x] Add a small pointer-lock/cursor-mode wrapper to the input module.
- [ ] Add click-to-play overlay and Esc-to-unlock.
- [x] Write the controller in a throwaway scene: WASD, mouse look, Space jump,
      Shift sprint.
- [x] Do not depend on right-click, so Shift is fine on Web.

### 3.1 Slope testing (next)

- [ ] Add a rotated plane station (~15–25°) with a static collider to the
      throwaway scene.
- [ ] Add a downward raycast/sweep to `Elevate.Physics`; gameplay code should
      not touch Jolt directly.
- [ ] Return ground height and ground normal from that query.
- [ ] Replace the hard `m_eyeHeight` floor clamp with ground snapping and a
      max walkable angle.
- [ ] Test walking up, walking down, jumping onto, and crouching on the ramp.
- [ ] Only move to a Jolt character controller if the query-based version is
      not enough.

## 4. Web check

- [ ] Build `Editor_Release` Web and confirm the loading indicator shows.
- [ ] Confirm `web.preload.txt` only includes assets actually used.
- [ ] Confirm ImGui layout persists through `localStorage`.

## 5. Only now build the showcase gym

- [ ] One hub room, no scene streaming.
- [ ] Six short stations: controls, physics, lighting, materials/assets,
      reflection inspector, audio.
- [ ] One mechanic per station. Keep each shallow.
- [ ] Web preview must work without Wwise; record the audio station natively.
- [ ] Record a 2–3 minute walkthrough and write README bullets.

## Explicitly deferred

Hot reload, prefabs/variants, scene streaming, editor undo/redo, Wwise on Web.
Add them only if a station clearly needs them.
