# Offline owner tool

Use Node.js 22+ on a private workstation. Keep the key, request records and registry outside source, cloud sync, package and build directories. Provision an Ed25519 PEM key pair offline using a trusted key management tool such as OpenSSL. Protect the private key with encryption, restrictive permissions and a secure backup. Never send it to the developer, GitHub or the customer. Only the public key goes into a plugin build.

From the repository root, replace the example paths and identifiers. Keep a separate registry per key ID. For encrypted PKCS#8 keys supply the passphrase by protected stdin from a local secret manager, never as a command argument or CI variable. The process reads until EOF. No key is created by the CLI. A trusted local process may pipe an unencrypted PEM directly via stdin with a dash in place of the key path. Never paste key data into a shell command.

```text
node tools/license-issuer/issuer.mjs public ../vault/public.pem pulvis-01
node tools/license-issuer/issuer.mjs issue ../vault/private.pem pulvis-01 ../vault/request.json ../vault/pulvis-01
node tools/license-issuer/issuer.mjs verify ../vault/public.pem pulvis-01 ../vault/pulvis-01/ID.pulvislicense
node tools/license-issuer/issuer.mjs query ../vault/public.pem pulvis-01 ../vault/pulvis-01 CONTRACT-EXAMPLE
node tools/license-issuer/issuer.mjs export ../vault/public.pem pulvis-01 ../vault/pulvis-01
```

The public command prints the CMake public entry. Only issue after a signed contract and payment. Example request for a single hypothetical project, with version bounds supplied by the agreement:

```json
{"binding":"0123456789abcdef0123456789abcdef.0123456789abcdef0123456789abcdef.0123456789abcdef0123456789abcdef","key":"pulvis-01","holder":"Artist alias","type":"project","scope":"project:EXAMPLE","agreement":"CONTRACT-EXAMPLE","min":"1.0.0","max":"1.0.0","expires":""}
```

See [the schema](../../docs/licensing/LICENSE_FORMAT.md) for all types. Each signed file is an immutable registry entry keyed by a random ID. Give the customer a copy of that single file. Replace the example binding with the complete code copied from License Manager. Query matches the exact holder, certificate ID, installation ID, binding or agreement. For a rename, verify entitlement and issue again against the new binding. Export writes verified records to stdout as JSON, without signature or private key. Redirect only to a protected location. Verify authenticates the record, including expired archival records. The client separately evaluates applicability and expiration. No terms are inferred from payment data.
