# Rebuilding the HP/MP features

The lower-screen status panel uses bold 6×8 digits, not the 12×12 message font. [build-vision-status.cjs](./build-vision-status.cjs) samples labelled captures with FFmpeg and uses the same `signature` function as the reader. It does not use the existing OCR results to assign labels. Only the 2×2 block counts are published.

Create a private `samples.json` next to your captures. This example covers all ten digits and both labels; replace the filenames, times in seconds and transcribed values with your own:

```json
[
  {"file":"hp.png", "hp":46, "mp":15},
  {"file":"battle.mp4", "time":5,  "dy":-2, "hp":301, "mp":161},
  {"file":"battle.mp4", "time":27, "dy":-2, "hp":298, "mp":157}
]
```

Use a native 256×192 lower screen or a stacked 256×384 screenshot. For OBS video, `time` selects a frame with the lower screen at (960, 0), size 960×720. For an OBS still, set `"obs":true`. Optional `dx`/`dy` shift the sampling grid in capture pixels (default 0). Keep the original media outside the repository.

Run from the repository root with Node.js and FFmpeg installed:

```sh
node tools/build-vision-status.cjs /path/to/samples.json          # print available features
node tools/build-vision-status.cjs /path/to/samples.json --write  # update public/vision_new.js
```

For repeated samples the most frequent signature wins. Resolve ties by adding clear samples. `--write` requires all 12 entries and rejects empty or ambiguous signatures before modifying either dictionary.
