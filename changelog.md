# v1.1.0-beta
- Added optional **More Icons** (`hiimjustin000.more_icons`) integration—browse, place, and bake custom icons from **More Icons** and **Icon Gallery** directly in the editor.
- Added custom icon support for Ship/UFO + Cube rider combos, **My Kit** presets, and typing custom icon names into the ID/Name field.
- Updated mod metadata for Geode `6.1.0` and updated developer credit to **FrisKY**.

# v1.0.1-beta
- Fixed editing an existing mod icon via Edit Special so both **Place Mod Icon** and **Bake Vanilla** update or replace the selected icon at its exact position instead of spawning duplicates.
- Added **Bake Quality** (**Low**, **Med**, **UHD**) toggles to customize vanilla bake resolution (`64px`, `112px`, `192px`).
- Added custom **#HEX** color input for primary, secondary, and glow channels alongside the vanilla color palette.
- Added a **My Kit** button to quickly load your equipped icon and colors, plus a **- Cube** button to remove Ship/UFO riders.
- Eliminated 1-pixel vertical seams in baked icons using sub-pixel block overlap, increased rectangle merging up to `64px`, and avoided detail color channel collisions.
- Grid popup now opens directly on your currently selected icon's page, gamemode tabs default to your equipped icons, and added Alpha Trigger opacity support.
- Fixed mod icons disappearing when scrolling the editor camera or right after placement, and improved per-frame syncing and Undo/Redo handling.

# v1.0.0
- Initial release.
- Added an in-editor icon picker supporting all gamemodes, Ship/UFO cube riders, and custom colors.
- Added vanilla object baking so icons can be viewed without the mod installed.