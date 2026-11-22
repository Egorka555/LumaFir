# Security policy

Please report a vulnerability using GitHub’s [private vulnerability reporting instructions](https://docs.github.com/en/code-security/security-advisories/working-with-repository-security-advisories/privately-reporting-a-security-vulnerability) on the repository’s Security tab. Include affected versions, impact and a minimal reproduction with sanitized data. If private reporting is unavailable, request a private channel through a GitHub issue and omit reproduction details until there is a private channel.

LumaFir uses a local HTTP API with bearer authentication. Restrict it to the network segment trusted by the controller and Home Assistant. Never publish local configuration, API tokens, Wi-Fi profiles, raw Flash backups or calibration exports. Rotate any credentials exposed in a diagnostic upload.

The current Beta is the supported reporting target. Stable releases will be labelled explicitly.
