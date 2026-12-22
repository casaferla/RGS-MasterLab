# RGS MasterLab — Extended high-resolution branding images archived 2026-11-01

Status: archival art assets / NOT an app-icon replacement / NOT qualified as GUI change.
Authority: Product Owner supplied three images in ChatGPT on 2026-11-01 and asked to archive them.

## Persistent originals
Three **byte-for-byte identical** uploaded JPEG files are preserved separately in the user's persistent ChatGPT Library at:
`/RGS MasterLab/Branding/Versioni estese 2026-11-01/`
The same Library folder contains `RGS_MasterLab_Branding_Esteso_2026-11-01.zip` with original images, SHA-256 manifest and README. ZIP SHA256 `e7e1e49f7c73545182c6cd53cd6b593c6d8b5fca91c7ab79ac231caa479fad56` (442,556 bytes).

| Original upload | Archive name | Format | Pixels | Byte SHA-256 |
|---|---|---|---|---|
| 128576.png | `RGS_MasterLab_Icona_Estesa_1536x1536.jpg` | JPEG | 1536×1536 | `de4b4a51bdc67c630b1f999773420437783fdfbf637727d3a62b21155b932d72` |
| 128578.png | `RGS_MasterLab_Badge_Orizzontale_Prestige_1536x512.jpg` | JPEG | 1536×512 | `683d636206f5d747e8b72449f09b0c65f47c5edc1d7255390e761d341105b090` |
| 128579.png | `RGS_MasterLab_Badge_Orizzontale_IconaTesto_1536x864.jpg` | JPEG | 1536×864 | `85414d6f6d250fda5eb995ad49452d82bc7037445e38c1f41b2df715397190f8` |

Attachments were labeled `.png` by their uploading names but contain JPEG/JFIF bytes. Archive files were named `.jpg` accurately **without transcoding/recompression, resizing or any pixel change**.

## Design identity and usage
- `Icona_Estesa`: self-contained square illustration with cyan wave, gold meter, and integrated white RGS MasterLab wordmark. For high-resolution posters, launch visuals and documentation; **not** a Windows 16–48px icon.
- `Badge_Orizzontale_Prestige`: wide dark metallic luminous composition, emblem left and Reference Guided Sound tagline right. For large banners/header/cover use.
- `Badge_Orizzontale_IconaTesto`: cleaner landscape banner with the rounded square emblem on the left and white wordmark + Reference Guided Sound on the right.
- All three are archived **variants** and not independently accepted replacements for the existing official optimized 10-size Windows ICO `app/resources/RGS_MasterLab_optimized.ico`.
- Do not auto-integrate in QML/Windows EXE, do not regenerate art from description, and do not launch CI for an archival document. Future UI application requires Product Owner approval and real display QA.

## Other archive
RGS ContentBox operational handoff: https://docs.google.com/document/d/1D3jbgKd4DMVxdFG8ZMYwsnPPNguzb13tFOPLqPhICkM/edit — indexed this same manifest and names.
Original binary images remain stored in personal Library rather than in the public GitHub repository or public CI artifacts.

## 2026-12-08 — PO compact header typography correction

The live header is not a baked variant of the archived JPEG artwork: Main composes the 40px badge and a QML wordmark separately. PO requests aligned right edges for RGS MasterLab / Reference Guided Sound and a softer luminous gold separator consistent with existing underlight. Canonical scalable compact wordmark source is now `ui/qml/StudioBrandLockup.qml`, referenced by Main and registered in the UI resource module. The archived November originals remain immutable and are NOT claimed to contain the revised wordmark; any revised high-resolution banner derivative must be exported separately from approved artwork rather than replacing original JPEGs. Existing 40/64/96px badge and Windows ICO untouched (no typography outside the badge in these runtime raster assets). Static gold gradient independent of workspace accent.

## 2026-12-08 — PO-approved raster implementation supersedes provisional vector wordmark

Recovered and inspected the exact archived `RGS_MasterLab_Badge_Orizzontale_IconaTesto_1536x864.jpg` (SHA256 85414d6f6d250fda5eb995ad49452d82bc7037445e38c1f41b2df715397190f8). Its original two text lines already share the right edge and the gold separator already glows. Derive compact wordmark from crop x=568..1484, y=302..526 (exclusive), remove dark background using local row background/ink matte, preserve original letter shapes and separator silhouette, modest edge fade, resize to 492×120 transparent indexed PNG (15 alpha levels for three ink colors). No new typography. Resource `ui/resources/RGS_MasterLab_Wordmark_3x.png`, SHA256 34b57a0fc596f7aee5df0f90241b0af4e02671270e7017320605424fb6c0390a, Git blob 0ec000acd4425541a079a491f688ec5740e5ed12, verified exact after binary transfer. Render at 164×40 logical pixels, 3× source, smooth/mipmap, no text reflow, independent existing badge unchanged. Original archive remains immutable. Single 3× resource supports DPI scaling without font substitution; optical QA still required. Replaces unpromoted vector implementation; previous text-advance assertion replaced by native image Ready/source/painted geometry witness. No Windows ICO or other high-resolution variants overwritten.
