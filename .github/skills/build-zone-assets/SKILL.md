---
name: build-zone-assets
description: "Build all PD-Wings assets for a zone. Use when asked to build assets, convert textures, or export TMX/MODMAP files for ZONE1 or another zone folder."
argument-hint: "ZONE1"
user-invocable: true
disable-model-invocation: false
---

# Build Zone Assets

Use this skill when the user asks to build assets for a zone, convert a zone's PNG textures, or export its Tiled maps and 3D placements.

## Procedure

1. Parse the zone name from the request, for example `ZONE1`.
2. Run the bundled script from the repository root:

   ```bash
   python3 .github/skills/build-zone-assets/scripts/build_zone_assets.py ZONE1
   ```

3. The script:
   - Reads editable PNG sources from `projFiles/cd/LVL/<ZONE>/TEX/` and writes keyed TGA files to `cd/LVL/<ZONE>/TEX/`.
   - Finds matching TMX maps under `projFiles/maps/`.
   - Exports each map's tile MAP files to `cd/LVL/<ZONE>/MAP/`.
   - Exports 3D model placements to `cd/LVL/<ZONE>/MOD/<MAP_PREFIX>.MODMAP`.
   - Exports gameplay object placements to `cd/LVL/<ZONE>/MOD/<MAP_PREFIX>.OBJMAP`.
   - Uses `tools/<tmx_stem>_image_names.json` when that mapping file exists.
4. Report each generated texture, MAP, MODMAP, and OBJMAP file.

For a preview without changing files, add `--dry-run`. Use `--overwrite` explicitly only when transparent or existing TGA output must be regenerated; the zone runner enables it by default.
