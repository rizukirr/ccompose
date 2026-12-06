---
status: approved
---

# Sharp text above the load size

Closes issue #33.

## Problem

`CC_LoadFont(path, size)` builds one glyph atlas at `size`. Text drawn larger is upscaled from that atlas and blurs, so apps load every font at the largest size they will ever draw.

## Approach

Rebuild a loaded font's atlas on demand. `CC_LoadFont` keeps a copy of the font's path. At the end of each frame, before drawing, ccompose scans the frame's text render commands for the largest `fontSize` drawn with each font. When that size is above the font's current atlas size, it reloads the font from its path at that size (capped at `CC_FONT_MAX_ATLAS_SIZE`, 128 px), with the same mipmaps and trilinear filter, and requests one more frame so layout measures with the new atlas. Atlases only grow.

The scan is a plain function outside the backend so a headless test checks it.

## Goals

1. Text drawn with a loaded font above its load size is drawn from an atlas built at the drawn size, up to 128 px. Criterion: the scan reports the largest drawn size per font id, clamped to 128, and ignores sizes at or below the current atlas size. A headless test checks it.
2. The backend reloads the font at the reported size and requests a frame. Criterion: full raylib build compiles, and the demo runs.
3. `CC_LoadFont`'s doc comment says text stays sharp above `base_size` up to 128 px, and that font 0, raylib's bitmap default, is not rebuilt.

## Non-goals

- SDF fonts.
- Rebuilding font 0.
- Shrinking an atlas back down.

## Constraints

- No new dependency. No change to existing public signatures.
- Run limits: at most 3 verify rounds, at most 0 on paid runs.
