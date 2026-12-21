# Offline licensing · schema 2

The manager is opened from Settings in each editor. UI actions read and verify the local file. No certificate belongs in DAW state, DSP, telemetry or a network service. The shared per-user file is Pulvis/active.pulvislicense under Windows Local AppData or macOS ~/Library/Application Support. No file means Personal Free. An explicit local declaration stores the single line emerging with LF. It never grants commercial rights. Eligibility, the 20,000 maximum on one platform and the 90-day transition are self-managed under §3. No social data are collected. Removal deletes only the cached file.

All users, including Personal Free users, get a random local license ID when a plugin editor first opens. The three plugins share it per OS account. The binding code combines this ID with a digest derived from the ID and computer name. No hardware serial is read. Nothing is sent automatically. After renaming the computer, request a replacement commercial certificate for the same grant without repurchasing it. Free use continues offline.

installation.id beside the cached file holds 32 lowercase hex digits and survives certificate removal. Binding = ID + "." + lowercase hex of the first 16 bytes of SHA-512 over UTF-8 "pulvis-vst/installation/2\n" + ID + "\n" + computer name. Copying places it on the clipboard. Treat it as personal data since names can be guessed. Identical names and copied profiles can match. Losing the ID requires reissue. Schema 1 audit certificates require reissue too.

## Wire format

Exactly fourteen UTF-8 lines terminated with LF, no BOM, no CR or extra bytes, at most 4096 bytes. Ed25519 signs the first thirteen lines including their final LF. No JSON normalization or prehash. Hex is lowercase. All identifiers except the serial use 1–64 ASCII letters, digits, dot, underscore or hyphen.

1. Literal pulvislicense/2
2. Key ID
3. 16 random bytes as 32 hex characters (license ID)
4. Holder display name, 1–160 UTF-8 bytes, no line breaks or control characters
5. Type project, artist, studio, enterprise or oem
6. Product pulvis-vst
7. Scope as type followed by a colon and one identifier for the contracted project, artist, studio, enterprise grant or integration
8. Issued at, positive UTC Unix seconds
9. Expiration, exclusive UTC Unix seconds or an empty line for a perpetual grant. Only enterprise and oem may have a deadline.
10. Agreement reference
11. Inclusive minimum version
12. Inclusive maximum version
13. Installation binding (65 ASCII characters)
14. Ed25519 signature as 128 hex characters

Versions are three decimal components from 0 to 65535 without leading zeroes. Timestamps are canonical decimal values up to 253402300799. Signed tokens identify the scope, not the contents of a contract. The manager checks type, scope structure, product, version, times and signature. It cannot determine which composition, studio or commercial activity a DAW session represents. Confirm the displayed scope against the agreement. No audio fingerprinting occurs.

## Trust and tests

Default builds have an empty trust list and reject all commercial certificates. Set the CMake cache string PULVIS_PUBLIC_KEYS to a semicolon-separated list of unique id=64lowercasehex public keys. Retain prior public keys across rotation for existing grants. Do not pass private material to CMake. Never accept a key from the certificate. Add a separate parser and signed domain for a new schema. The offline clock and client are user controlled. Local checks can be modified. The official issuer must protect its signing key and maintain records. Offline clients cannot detect revocation without updated trust data.

Build pulvis_license_test and run node tests/licensing.mjs with the executable path. Tests generate transient Ed25519 keys in memory and use a temporary profile. See [issuer instructions](../../tools/license-issuer/README.md).
