# Changelog

What each version changes for users. The release workflow publishes the
section of the released version as the GitHub release notes. Versions before
0.3.8: see [Releases](https://github.com/vdasus/MarkFar/releases).

## 0.3.8

This release fixes a crash and several smaller problems found in a code audit. Updating is recommended.

### Fixed

- **Crash of Far on some Markdown files.** Certain reference links, for example `[a][*b] c*` with `[*b]: /url`, crashed Far when the preview opened.
- **Slow opening of deeply nested lists** followed by many blank lines.
- **Colorer settings are kept.** If your "Custom schemas folder (hrc)" was written with a variable (`%NAME%\hrc`) or in quotes, or was offline when Far started, MarkFar replaced it with its own folder. It no longer does.
- **`markfar:<file>` with a relative path** now opens the file from the current panel folder.
- **Temporary preview files** of local documents are always deleted from `%TEMP%\MarkFar` when the preview closes.
- **Control characters** in a document (`&#13;`, NUL) no longer shift colours and heading jumps or cut off the text after `F2`.
- **Large tables without word wrap** no longer take gigabytes of memory. Very long cells in such tables wrap.

### Changed

- Addresses with a port, such as `http://localhost:3000`, are shown as links.
- If your own Colorer folder is unavailable, Far shows "Cannot copy markfar.hrc into the Colorer schemes folder" at start.
- The Markdown parser md4c is updated to upstream commit `f9e5eb2`; its license is now included in the zip.
- Every release is tested on Windows before publishing and comes with a SHA-256 checksum file.
