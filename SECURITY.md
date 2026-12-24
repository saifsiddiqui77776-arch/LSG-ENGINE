# Security Policy

## Supported versions

No release has been published yet. Security fixes will be handled on the active development branch until a release policy exists.

## Reporting a vulnerability

Please report suspected vulnerabilities privately to the repository owner through an appropriate private GitHub contact/channel. Do not publish exploit details or secrets in a public issue. Never send passwords, access tokens, signing keys, or keystores to an agent or commit them to the repository.

## Engineering expectations

- Treat imported assets, project files, serialized data, and Blueprint graphs/bytecode as untrusted.
- Validate bounds, sizes, versions, references, and parsing failures; avoid unsafe assumptions about file contents.
- Keep signing material in protected GitHub configuration. Do not log credentials or expose them in artifacts.
- Use pinned, permissively licensed dependencies and monitor upstream security notices.
- Report security-sensitive failures with minimal reproduction details and avoid sharing user data.
