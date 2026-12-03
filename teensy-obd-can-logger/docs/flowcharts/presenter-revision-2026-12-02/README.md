# SkiDrive flowcharts: presentation wording revision

This revision follows the user's edited 41-page PDF in the old OBD project:
`teensy-obd-sd-logger/docs/SkiDrive — Complete Firmware Code Flowcharts.pdf`.
The source PDF and original Canva document are preserved.

The same pages, node positions, colours, branch directions and connector routes
are retained. Labels use simpler descriptions of the logger's actions instead
of C++ variable names. The request-capacity question reflects the installed
dev16 limit of 256 entries. This is a documentation change, not a firmware flash.

## Files

- `SkiDrive_Flowcharts_Editable.pptx`: native editable import source for Canva.
- `../../../output/pdf/SkiDrive_Flowcharts_Clear_Wording.pdf`: revised PDF proof.
- `wording-changes.json`: original and revised labels with unchanged bounds.
- `source-text-bounds.json`: source text and box coordinates, without credentials
  or temporary Canva preview URLs.
- `verification.json`, `pptx-verification.json`, `canva-verification.json`:
  separate PDF, native-file and Canva checks with their limits.

Use the Canva edit URL in `canva-verification.json` for the finished version.
Intermediate import checks are filed separately in Canva and are not releases.

For an explanation of every labelled block and decision, use the
[41-slide presenter guide](../presenter-guide-2026-12-03/README.md), available
as Word and PDF with examples, branch meanings and implementation limits.

## Appearance and editability

The PDF changes text only. Its graphic paths, including curved connector bends
and arrowheads, are unchanged. The user's extra explanatory notes are retained.

For the editable import, node backgrounds use native shapes at the original
coordinates. Arrow strokes use filled vector outlines because Canva can hide
strokes on imported open paths. Curved outlines sample the original cubic at
eight intervals per segment, retaining the route and rounded appearance.
Long arrows consist of short editable pieces to avoid Canva flattening them.
They are not automatically attached connectors that reroute when a box moves.

Arial remains the font. The PDF retains source sizes; native import sizes round
to the nearest half point, with at most 0.25 pt difference. Transparent text
boxes have extra width to prevent Canva from adding unwanted line breaks.
Some technical headings and exact service/command names remain for reference.

## Rebuilding

From the project root, use the bundled Python with PyMuPDF and Pillow and the
bundled Node/Artifact Tool runtime. PyMuPDF 2.2 was used in the isolated temporary
`build/flowchart-edit-dec02/python-deps` directory, which is not committed.

1. Run `tools/flowcharts/edit_presenter_flowcharts.py` in the active project.
   It reads the original PDF and source bounds and rejects mismatched labels.
2. Run `verify_presenter_flowcharts.py` to check all labels and original graphics
   and render the PDF pages for visual review.
3. Run `export_presenter_vectors.py`, then `build_presenter_vectors.mjs` with the
   bundled node_modules path. This generates the native draft and previews.
4. Run `finalize_presenter_vectors.mjs` with the presentations skill and bundled
   Python paths. Use a new final filename/receipt for a later revision because
   the finalizer deliberately does not overwrite checked outputs.
5. Import the checked PPTX into Canva. Inspect actual previews and native objects;
   successful import alone does not establish visible arrows or editability.

Historical dev9/dev15 atlases remain unchanged. This wording revision is not a
new standards-compliance assessment or a claim that every older diagram has
been fully audited against future firmware changes.
