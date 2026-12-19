---
name: convert-model-to-jom
description: "Convert Wavefront OBJ 3D models to Jo Engine .JOM files, optionally replacing models referenced by level MODMAPs."
argument-hint: "OBJ file, optional destination and scale"
user-invocable: true
disable-model-invocation: false
---

# Convert Models to Jo Engine JOM

Use this skill when asked to convert a 3D model for PD-Wings or replace a
gameplay `.JOM` asset. Jo Engine's
[jo_model.py](../../../../../Compiler/COMMON/jo_model.py) converts Wavefront OBJ
files (with optional MTL and texture files) to `.JOM`; it does not convert
arbitrary 3D formats directly.

## Resolve inputs and destination

### Converter script path

When invoking the skill from a location other than the repository root, the relative path to the Jo Engine model converter (`jo_model.py`) may be incorrect. To avoid this issue:

* **Option 1 – Use an absolute path**: Prepend the full path to the command.

  ```sh
  python3 /home/reegan/Dev/Saturn/joengine-2026.6/Compiler/COMMON/jo_model.py ...
  ```

* **Option 2 – Resolve from repository root**: Prepend a `git rev-parse --show-toplevel` call to obtain the repository root and build the path.

  ```sh
  converter=$(git rev-parse --show-toplevel)/Compiler/COMMON/jo_model.py
  python3 "$converter" ...
  ```

* **Option 3 – Pass an optional flag**: Extend the skill to accept a `--converter-path` argument that overrides the default relative path. If omitted, the skill will assume the standard relative location.

  ```sh
  python3 ../../Compiler/COMMON/jo_model.py "SOURCE.obj" ...
  ```

These approaches guarantee that the converter is found regardless of the current working directory.

---

## Resolve inputs and destination

1. Identify the source `.obj`. Keep the OBJ, its referenced `.mtl`, and all
   `map_Kd` textures together; resolve relative paths from those files. Do not
   modify the source assets.
2. If the source is not OBJ, check whether Blender is available and can import
   it. Export an intermediate OBJ only if that can be done without losing
   required materials or textures; otherwise explain that the source must be
   exported as OBJ.
3. If the user gave a destination, use it. For a runtime replacement without
   an explicit destination, find exact model-name references in `cd/**/*.MODMAP`
   and update the corresponding `cd/LVL/<ZONE>/MOD/` copies. Keep the final
   filename matching the MODMAP entry (uppercase, ISO 8.3-compatible). If
   references or existing copies conflict, ask which destination to update.
4. Preserve an existing destination unless replacement was explicitly
   requested. A request to replace the model authorizes replacing only the
   identified target copy or copies.

## Choose scale and convert

Use a scale supplied by the user. If none was supplied:

- When re-importing the same model, reuse its last user-approved converter
  scale if known. Never derive a new scale from the old JOM radius or
  automatically resize a model to match its previous output; changed source
  geometry should retain its intended change in in-game size. For `house.obj`,
  the established converter scale is 35.
- For a new model with no scale reference, use the converter default (1) and
  report the resulting radius. If the intended size is unclear and choosing a
  scale is necessary to achieve the user's stated result, ask rather than
  infer a scale from an existing JOM.

For level placement, keep the model origin at the intended MODMAP anchor. The
front-bottom edge should lie on Blender's X axis (`Y = 0`, `Z = 0`); the
runtime compensates for its camera offset and places that reference plane at
`LEVEL_MAP_DEPTH + 1`, just behind the graphics map. The renderer applies a
0.5 scale to model-local Z after placing the origin to moderate off-center
perspective convergence; this does not change the anchor or X/Y size. Preserve
the source model's proportions during conversion and use `jo_model.py --scale`
for overall model dimensions rather than compensating for this runtime depth
adjustment in the asset.

For a game asset, embed textures by default so the JOM is self-contained.
Convert to a temporary file beside the final destination; this avoids leaving
texture BINs beside the model and keeps installation on the same filesystem.

```sh
python3 ../../Compiler/COMMON/jo_model.py "SOURCE.obj" \
  -o "DESTINATION/.MODEL.tmp.JOM" --scale SCALE --embed-textures
```

Omit `--scale SCALE` when using the default. Run from the repository root;
replace the paths with quoted paths relative to that root. For a standalone
conversion, place the output beside the source unless the user specified
another destination.

The optional painter‑order sorting step is not critical for most models.
If you run the `--check-sort` command, the converter will attempt to sort
faces for optimal rendering, but the process can be skipped without
affecting the final asset.  When the sort step is omitted, the model may
retain a slightly different face ordering, which rarely causes visual
issues.


## Validate and install

Before installing a candidate, inspect its structure, check twisted quads, and
run the optional all-angle painter-sort check when NumPy is available:

```sh
python3 ../../Compiler/COMMON/jo_model.py --info "DESTINATION/.MODEL.tmp.JOM"
python3 ../../Compiler/COMMON/jo_model.py --check-twist "DESTINATION/.MODEL.tmp.JOM"
python3 ../../Compiler/COMMON/jo_model.py --check-sort "DESTINATION/.MODEL.tmp.JOM"
```

- Do not install if conversion fails, `--info` cannot read the candidate, or
  `--check-twist` finds twisted quads. Remove only the temporary candidate and
  leave the source and existing destination untouched.
- `--check-sort` is advisory: report its results, including any remaining
  painter-order artifacts. Do not describe a failed check as passing.
- The runtime uses perspective projection and applies a moderate global depth
  correction. Do not further flatten or reshape an individual model
  automatically; report the effect and ask before making model-specific depth
  changes.
- Once validation is complete, move the candidate to the final destination.
  If the same logical model is referenced by multiple requested level copies,
  install the identical validated JOM to each and verify they match.
- Do not rebuild the disc image unless asked. Report the source, destination(s),
  scale, model radius, embedded-texture status, and any validation warnings.
