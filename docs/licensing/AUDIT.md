# PSAL 1.0 migration audit and change record

Review branch only. This is a technical assessment, pending legal review and owner approval.

## Rights and provenance

The nine commits through 096039a retained GPL-3.0-only. The owner confirmed Tong and the project account represent the same author and asserted control of the original work. No independent title documents were reviewed. Keep historical GPL rights, including redistribution, intact. See [prior text](../../licenses/Historical-GPL-3.0.txt). New restrictions apply only to covered material.

The build, headers, source, vendored code and assets showed no JUCE, other standalone DSP framework, bundled fonts or sample libraries. Previews are recorded as locally generated. System fonts and native graphics APIs remain external. Preserve the MIT attribution for the adapted Pulvis Pro core, CsModular UI and Windows badge. See [component inventory](../../THIRD_PARTY_NOTICES.md) and [sources](../../SOURCES.md) for Steinberg MIT, Apple Apache-2.0, Monocypher BSD-2-Clause, installer and internal notices.

## Runtime delivery

Earlier prebuilt Csound packages lacked verified embedded codec provenance and corresponding source. Exclude them from this candidate. Rebuild pinned 7.0.0 without the external codec stack, retain the deprecated opcode and mpadec notices, supply LGPL text, notices, matching source and rebuild instructions with replaceable libraries. Preserve modification and debugging rights. See [build procedure](../../tools/csound/README.md).

- 63f7466 restored Windows checkout integrity and fixed macOS build settings. [Windows](https://github.com/NJyutong/pulvis-vst/actions/runs/50802695119) and [macOS](https://github.com/NJyutong/pulvis-vst/actions/runs/50802695042) passed runtime delivery and host checks.
- b98b1c1 introduced English PSAL, Chinese and Russian translations, De-Claude limits, brand policy, FAQ, commercial templates, offline issuer, Ed25519 verification and settings UI. [Windows](https://github.com/NJyutong/pulvis-vst/actions/runs/50805420274) and [macOS](https://github.com/NJyutong/pulvis-vst/actions/runs/50805420337) passed initial licensing and plugin checks.
- Schema 2 adds automatic per-user IDs for free and paid users, computer-name binding, reissue checks and package scans. See [format and limitations](LICENSE_FORMAT.md). Use the Actions results for the exact revision under review.

## Open items

Keep legacy packages separate and investigate any prior delivery gaps. Check final artwork and trademarks, consumer terms, contract language, privacy, territorial enforceability and actual distribution materials with counsel. Preserve replacement rights through final signing. Audit builds use no production trust keys. Provision public verification keys before commercial deployment. macOS test signing does not establish notarization. Marker scans cannot prove absence of all secrets. No release authorization, pricing, future version rights or jurisdiction is inferred.
