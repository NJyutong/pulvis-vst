# Offline licensing · schema 3

The manager is opened from Settings in each editor. UI actions read and verify the local file. No certificate belongs in DAW state, DSP, telemetry or a network service. The shared per-user file is Pulvis/active.pulvislicense under Windows Local AppData or macOS ~/Library/Application Support. No file means Personal Free. An explicit local declaration stores the single line emerging with LF. It never grants commercial rights. Eligibility, the 20,000 maximum on one platform and the 90-day transition are self-managed under §3. No social data are collected. Removal deletes only the cached file.

The three plugins share one random local license ID per OS account, created when an editor first opens, including for free users. Commercial activation requires an exact match of this ID, a computer-name digest and a device digest derived from Windows MachineGuid or macOS platform UUID. The device identifier is read locally for commercial requests and checks. When connected, commercial plugins automatically check signed status changes using a digest of the random certificate serial. The service processes this digest and the connection IP address. It receives no binding code, computer name, project or audio. Offline use retains the last verified status and the original expiry. A computer rename requires certificate reissue for the same grant without repurchase. Free use continues offline.

installation.id beside the cached file holds 32 lowercase hex digits and survives certificate removal. Binding = ID + "." + H(computer name) + "." + H("device/3\n" + device identifier). H(value) is lowercase hex of the first 16 bytes of SHA-512 over UTF-8 "pulvis-vst/installation/2\n" + ID + "\n" + value. Copying places it on the clipboard. Treat it as personal data since names can be guessed. Cloned device identifiers and copied profiles can match. This provides offline matching, not global seat enforcement. Losing the ID requires reissue. Schema 1 and 2 audit certificates require reissue too.

## Wire format

Exactly fourteen UTF-8 lines terminated with LF, no BOM, no CR or extra bytes, at most 4096 bytes. Ed25519 signs the first thirteen lines including their final LF. No JSON normalization or prehash. Hex is lowercase. All identifiers except the serial use 1–64 ASCII letters, digits, dot, underscore or hyphen.

1. Literal pulvislicense/3
2. Key ID
3. 16 random bytes as 32 hex characters (certificate serial, separate from the local license ID)
4. Holder display name, 1–160 UTF-8 bytes, no line breaks or control characters
5. Type project, artist, studio, enterprise or oem
6. Product pulvis-vst
7. Scope as type followed by a colon and one identifier for the contracted project, artist, studio, enterprise grant or integration
8. Issued at, positive UTC Unix seconds
9. Expiration, exclusive UTC Unix seconds or an empty line for a perpetual grant. All types may carry a deadline under a separate fixed-term agreement. Do not shorten existing buyouts.
10. Agreement reference
11. Inclusive minimum version
12. Inclusive maximum version
13. Installation binding (98 ASCII characters)
14. Ed25519 signature as 128 hex characters

Versions are three decimal components from 0 to 65535 without leading zeroes. Timestamps are canonical decimal values up to 253402300799. Signed tokens identify the scope, not the contents of a contract. The manager checks type, scope structure, product, version, times and signature. It cannot determine which composition, studio or commercial activity a DAW session represents. Confirm the displayed scope against the agreement. No audio fingerprinting occurs.

## Offline status updates

Import a .pulvisstatus file using the same Import button on either platform. It contains six LF-terminated UTF-8 lines. The first five are pulvis-status/1, the original key ID, certificate serial, a positive decimal revision (1–12 digits, no leading zero) and either revoke or restore. The sixth is the lowercase hex Ed25519 signature over the first five lines including LF. Use the same key as the certificate. Apply decisions only as permitted by the agreement.

The manager keeps verified updates under Pulvis/status/<serial> across restarts and certificate removal. The highest accepted revision wins. Restore never extends the original expiration. When the VST controller is loaded, one background worker per module checks a commercial grant after startup and roughly every five minutes. Free profiles do not send status requests. The editor refreshes on local changes. An offline client cannot learn about an undelivered decision, and local state can be removed or rolled back by an administrator. Requests use HTTPS GET /v1/<digest> at pulvis-status-625a67a.cnquake-relay-13897-0091c9.workers.dev. The locator is the first 32 bytes of SHA-512 over UTF-8 "pulvis-sync/1\n" followed by the certificate serial, in lowercase hex. The issuer sends only signed decisions to POST /v1/status. The service stores the latest signed record per locator. Clients verify the original key, serial and signature before accepting a higher revision. Timeouts, missing records and invalid responses never replace the cache. The system reports permissions without interrupting audio.

## Trust and tests

The default public verification key is pulvis-01. An empty cache value selects this default. A nonempty override replaces the entire list. Set the CMake cache string PULVIS_PUBLIC_KEYS to a semicolon-separated list of unique id=64lowercasehex public keys. Retain prior public keys across rotation for existing grants. Do not pass private material to CMake. Never accept a key from the certificate. Add a separate parser and signed domain for a new schema. The offline clock and client are user controlled. Local checks can be modified. The official issuer must protect its signing key and maintain records. Disconnected clients cannot detect a new decision until they receive it.

Build pulvis_license_test and run node tests/licensing.mjs with the executable path. Tests generate transient Ed25519 keys in memory and use a temporary profile. See [issuer instructions](../../tools/license-issuer/README.md).
