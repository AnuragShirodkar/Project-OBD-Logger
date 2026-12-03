# All 41 slides: presenter guide

This companion explains every labelled shape in the revised presenter flowcharts.
It does not change firmware or diagrams.

- [Read the PDF](SkiDrive_All_41_Slides_Presenter_Guide.pdf) — 62 pages.
- [Edit the Word document](SkiDrive_All_41_Slides_Presenter_Guide.docx).
- [Open the editable flowcharts in Canva](https://www.canva.com/d/hTy8ov1_K-bphF5).
- [Open the companion diagram PDF](../../../output/pdf/SkiDrive_Flowcharts_Clear_Wording.pdf).

Coverage is **41 slides and 484 labelled shapes**. Each entry quotes the shape,
explains its action/condition and purpose, and gives branch meanings where
applicable. Each slide has a presentation line and important notes. Appendices
explain timing, memory, transport and package limits, plus common terms.

The guide checks the current `1.2.1-dev16` source at `49b2be6`. It explicitly
distinguishes implemented behavior from earlier proposals and the Windows app
contract. In particular, invalid JSON currently blocks startup; the old proposed
automatic supported-PID fallback is not asserted as active. The eight interrupt
passes are distinguished from eight ISO-TP consecutive frames and eight ECUs.
No complete standards-compliance or loss-free-at-every-load claim is made.

The edited slide 4 has ten labelled shapes; the older dev15 source atlas had
eleven nodes there. Coverage follows the revised presenter edition, which has
484 labelled shapes, rather than inventing a missing 485th block.

## Sources and regeneration

- `tools/flowcharts/presenter_guide_content.py` contains the reviewed explanations.
- `tools/flowcharts/build_presenter_guide.py` builds the native Word document and
  [block-coverage.json](block-coverage.json).
- `tools/flowcharts/verify_presenter_guide.py` checks all 484 entries in Word/PDF,
  page text bounds, coverage and fonts, and renders all pages for visual review.
- [verification.json](verification.json) records the completed checks.

Run the builder with the bundled Python from the project root. Render the DOCX
to PDF before verification. This delivery used native Microsoft Word PDF export
in the background because LibreOffice is not available on this Windows machine.
Every rendered page was inspected at the native 72-dpi render size, in unscaled
two-page review images. Review images and caches remain under ignored `build/`.

Later source changes require rechecking the explanation and regenerating both
documents; the guide is not an automatically proven specification of future code.
