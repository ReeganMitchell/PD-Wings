---
name: convert-level-music
description: "Convert a music file to Jo Engine's streamed Saturn music format and place it in the selected level's folder."
argument-hint: "music file and level ID or prefix"
user-invocable: true
disable-model-invocation: false
---

# Convert and Place Level Music

Use this skill when adding or replacing music for a PD-Wings level.

## Required inputs

1. Identify the source music file. Accept audio formats supported by FFmpeg.
2. Identify the target level by its ID or prefix. Resolve the zone directory and
   prefix from `src/level.c`; ask which level if the request does not make the
   target clear.
3. If the destination file already exists, ask before replacing it. Never
   overwrite existing music without the user's approval.

## Conversion and placement

The game streams `<LEVEL_PREFIX>.WAV` from `cd/LVL/<ZONE_DIR>/` using
`jo_audio_play_music()`. Convert audio to stereo 32 kHz IMA-ADPCM WAV, which
Jo Engine recommends for streamed music:

```sh
ffmpeg -nostdin -hide_banner -v error -i "SOURCE" \
  -map 0:a:0 -vn -ac 2 -ar 32000 -c:a adpcm_ima_wav \
  "cd/LVL/<ZONE_DIR>/.<LEVEL_PREFIX>.tmp.wav"
```

Replace `SOURCE`, `<ZONE_DIR>`, and `<LEVEL_PREFIX>` with the resolved paths
and prefix. Keep the temporary file in the destination directory so the final
move stays on the same filesystem.

Before moving the temporary file into place:

1. Verify the output with `ffprobe`:

   ```sh
   ffprobe -v error -select_streams a:0 \
     -show_entries stream=codec_name,sample_rate,channels \
     -of default=noprint_wrappers=1 \
     "cd/LVL/<ZONE_DIR>/.<LEVEL_PREFIX>.tmp.wav"
   ```

   Require `codec_name=adpcm_ima_wav`, `sample_rate=32000`, and `channels=2`.
   If validation fails, report the error and do not install the file.
2. Compare source and output durations with `ffprobe` and confirm they are
   effectively the same. Report the resulting file size and compression.
3. If the destination does not exist, move the validated temporary file to
   `cd/LVL/<ZONE_DIR>/<LEVEL_PREFIX>.WAV`. If replacing an approved existing
   file, replace only that exact destination.
4. On conversion or validation failure, remove only the temporary file created
   for this operation. Do not remove or alter the source.

## Current level folders

Resolve these from `src/level.c` if the level table changes:

| Level prefix | Zone directory | Music destination |
| --- | --- | --- |
| `TEST` | `TEST` | `cd/LVL/TEST/TEST.WAV` |
| `Z1A1`, `Z1A2` | `ZONE1` | `cd/LVL/ZONE1/<LEVEL_PREFIX>.WAV` |
| `Z2A1`, `Z2A2` | `ZONE2` | `cd/LVL/ZONE2/<LEVEL_PREFIX>.WAV` |
| `Z3A1`, `Z3A2` | `ZONE3` | `cd/LVL/ZONE3/<LEVEL_PREFIX>.WAV` |
| `Z4A1`, `Z4A2` | `ZONE4` | `cd/LVL/ZONE4/<LEVEL_PREFIX>.WAV` |
| `FIN` | `FINAL` | `cd/LVL/FINAL/FIN.WAV` |

After placement, report the destination, codec settings, duration, and final
size. Do not rebuild unless the user asks; the game reads the music as a CD
file at runtime.
