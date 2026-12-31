# 009 — Audit fixes

Fixed in 0.3.8. Found by a code audit, not by reports from use.

| Problem | Fix |
|---|---|
| md4c 0.6.0 ends a span it never started for some reference links. A file with `[a][*b] c*` and `[*b]: /url` crashed Far. | md4c updated (below); the renderer also ignores such a call. |
| md4c 0.6.0 takes quadratic time on deeply nested lists followed by blank lines (GHSA-582f-rcwc-x4mp). | md4c updated. |
| A Colorer folder written with a variable (`%NAME%\hrc`) or in quotes, or a folder that was offline, counted as gone and was replaced with MarkFar's folder. | The path is read the way Colorer reads it. A missing folder is replaced only if its path ends in `\MarkFar\hrc`. |
| `markfar:<file>` resolved a relative path against the folder of the Far process, not of the panel. | Far's own path conversion. |
| Previews of local files stayed in `%TEMP%\MarkFar` after a re-render (`F2`, resize, changed text). | Every preview file is deleted when its editor closes. |
| `&#13;`, NUL and other control characters shifted colours and jumps or cut the text after `F2`. | A carriage return shows as a space, others as `U+FFFD`. |
| Without word wrap, one long cell in a table of many rows took gigabytes. | The padding of unwrapped tables is bounded; beyond that, cells wrap at 40 columns or more. |
| The release workflow did not verify the compiler download and left out md4c's license. | Checksum, pinned actions, separate jobs for build, test and release; the zip contains `LICENSE-md4c.txt` and has a `.sha256` file. |

## md4c version

`third_party/md4c` is upstream commit `f9e5eb2` (2026-10-19), unchanged. It
is not a release: 0.6.0 is the latest one and has the two defects above.
Move to the next release when it is out. The update also changes which bare
URLs become links: ports (`http://localhost:3000`) and more punctuation
inside a URL are accepted.

## Consequence for an offline Colorer folder

While the user's own folder is missing, MarkFar cannot copy `markfar.hrc`
into it and shows its "Cannot copy markfar.hrc" message when Far starts.
