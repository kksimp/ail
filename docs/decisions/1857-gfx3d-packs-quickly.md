# ADR 1857: a quick way to pack pictures in blocks

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.110

## Context

`gfx3d.packed` ([ADR 1817](1817-gfx3d-textures-in-blocks.md)) belongs to the
build. A game that makes its pictures while it loads, so as to keep its files
small, waited 13.8 s for the blocks of 7 cuts of cloth and 19 outfits.

## Decision

`gfx3d.packed(texture, BC7, quick: true)`, asked for by name; without `quick`
the blocks are the ones they were.

- **Mode 6 alone:** one line through a block's four channels with sixteen places
  on it. Its direction comes from four turns of the covariance, its ends are fitted
  once more by least squares, and the nearer of the two tries is kept.
- **A pixel's place by its projection on the line**, not by trying all sixteen.
- **Nothing allocated for a block.** Every number is a local; a row of blocks has
  two short lists. A picture of up to 4,096 pixels stays on one core.
- **Alpha 255 and 0 are kept**, as in the slow way.

`tools/job3d/packs.ail`, 1024 by 1024 with its sizes, on 4 cores of a busy x86-64
cloud box:

| Picture | Slow | Quick | Slow, dB | Quick, dB |
|---|---|---|---|---|
| cloth with a weave | 574 ms | 24 ms | 55.2 | 54.5 |
| a print with hard edges | 1,875 ms | 27 ms | 53.8 | 53.2 |
| light, dirt and holes | 2,035 ms | 32 ms | 49.9 | 48.3 |
| leaves | 578 ms | 25 ms | 50.5 | 50.2 |
| noise | 7,931 ms | 41 ms | 18.0 | 15.2 |

## Rejected

- **A store of packed pictures on disk:** each game would need one, with its own
  rules for when it is out of date, and the first start would still wait.
- **Making the quick way the only one:** a build has the time, and hard edges
  of unlike hues gain from two lines.
- **BC1 for pictures without alpha:** half the memory again, but the renderers read
  only BC7 and BC5, and its two ends have 5 or 6 bits a channel.
- **Doing it on the card:** a second packer in two shader languages, for a
  wait that is already short.
