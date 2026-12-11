# VGLite SDK — Verification Record

> Official verification record for the **VGLite SDK**, a VeriSilicon VGLite graphics driver
> delivery targeting the **Vector** GPU.

---

## 1. Overview

The **VGLite SDK** provides a complete 2.5D vector and raster graphics solution for embedded
devices built on the **Vector** GPU. It delivers the **VGLite API** for
rendering interactive user interfaces — menus, fonts, curves, images, gradients, masks, and
blended layers — together with the supporting kernel HAL, a conformance test suite, an SVG
rendering sample, and cross-platform porting utilities.


---

## 2. Compatibility — Supported Chip IDs


**Each release version targets a fixed set of Chip IDs.** A given release is built and
validated **only** against the CIDs it explicitly lists; it is **not** intended to be
tested or deployed across all CIDs. Using a release on a CID it was not built and validated
for may result in **functional and/or performance gaps**, because the per-CID feature
configuration (`vg_lite_options.h`) differs between silicon revisions.

---

## 3. Release History

| Release Version | Release Date | Supported Chip ID(s) |
|---|---|---|
| **4.1.19** | 2026/12/11 | `0x448`, `0x410_ECO1` |

---

## 4. Support

For questions, defect reports, or to request support for an additional Chip ID, contact
the VeriSilicon VGLite driver team.
