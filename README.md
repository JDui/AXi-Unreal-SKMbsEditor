# AXi SKM BS Editor

UE5.5 / UE5.8 editor plugin for batch editing Skeletal Mesh morph target names and synchronizing morph curves to the Skeleton.

## Features

- Opens as an independent Nomad tab from `Window > AXi Morph Target Editor`.
- Selects a `USkeletalMesh` asset in the tool window.
- `同步BS曲线到骨骼` synchronizes every Morph Target on the selected mesh to its associated Skeleton, regardless of rename rules or selection filters.
- Synchronization adds missing curves and enables their Morph Target flags while preserving existing curves, material flags, linked bones, and LOD settings. Repeating it makes no changes when everything is already synchronized.
- Synchronization supports undo/redo and reports added curves and updated flags. Save the Skeleton asset afterward; meshes without a Skeleton or Morph Targets receive an explanatory message.
- Supports preview-first rename rules:
  - delete the first N characters
  - delete specific text
  - replace text
  - add prefix
  - add suffix
  - insert text before specific text
  - insert text after specific text
  - complex edit mode
- Complex edit mode runs in this order:
  - filter by contains text, does-not-contain text, or selected items from the Skeletal Mesh Editor
  - delete specified text, first N characters, and/or last N characters
  - add prefix, suffix, and/or insert text before or after an anchor
  - replace text
- Empty complex edit fields are skipped.
- The primary button changes from `预览` to `应用` after a valid preview.
- Name collisions are shown as merge actions.
- Merge actions require a second confirmation before applying.
- Merge behavior sums morph deltas for matching LOD and `SourceIdx`, keeps one final morph target, and removes the merged sources.
- The Skeletal Mesh Editor Morph Target Previewer context menu provides `AXi-开始编辑` for the current multi-selection.
- Context-menu launch selects the mesh, switches to complex edit mode, and configures the selected-items filter automatically.

## Build

The plugin was verified with UE 5.5 and UE 5.8. To verify against UE 5.8, replace `UE_5.5` in the example engine path with `UE_5.8`:

```powershell
& 'C:\Program Files\Epic Games\UE_5.5\Engine\Build\BatchFiles\RunUAT.bat' BuildPlugin -Plugin='C:\path\to\AXiSKMbsEditor.uplugin' -Package='C:\path\to\Build\AXiSKMbsEditor' -TargetPlatforms=Win64 -Rocket
```
