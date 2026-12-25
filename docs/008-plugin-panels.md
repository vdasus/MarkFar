# 008 — Viewing Markdown on plugin panels

Fixed in 0.3.7. Tested on Far 3.0.6767 x64 with LuaMacro, NetBox
26.7.3.617 and a read-only SFTP server on the loopback interface.

## Reproduction

Put a file named `Test doc.MD` on the server with this content

```markdown
# Network heading

**Preview** sample
```

In 0.3.6, `F3` on the NetBox panel showed the raw Markdown. The macro
excluded plugin panels. `F11 → MarkFar` tried to open a path built from
the remote directory and file name with the Windows file API.

## File lifetime

MarkFar asks Far to view the item with `Ctrl+Shift+F3`. Far requests the
file from the panel plugin for viewing (`OPM_VIEW`). The macro calls
MarkFar back only if a viewer opened. A key bar click already opens a
viewer, so MarkFar checks its ID and file name and reuses that download.

On virtual panels the viewer owns the downloaded file. MarkFar reads
`VCTL_GETFILENAME`, renders the text and writes the preview before closing
the viewer. Each snapshot has its own temporary file and no editable
source path. Editing starts with `F4` on the panel so the plugin handles
the transfer for editing (`OPM_EDIT`).

## Regression checks

| Action | Expected result |
|---|---|
| Use `F3`, click `3View`, then try `F11 → MarkFar`, closing each preview with `Esc` | Each action downloads the file once. The preview shows an underlined heading and no Markdown markers. One `Esc` returns to the panel. |
| Press `F2`, then `F6` in the snapshot | The preview stays open without a second download or a new source editor. |
| Return to the panel via `F12` and open the same item again | The two snapshots have separate `.mfview` files. Closing both removes both files, including after `F2`. |
| Use `Alt+F3`, `Ctrl+Q` or `F3` on a text file | Far shows its normal viewer or quick view. |
| Disable the MarkFar `F3` setting | Keyboard and key bar open Far's viewer. `F11 → MarkFar` still renders the file. |
| Open the remote file with `F4`, then press `F6` twice | MarkFar previews the editor buffer and returns to the same editor. |
| Open a local Markdown file with `F3`, then press `F6` twice | MarkFar switches to the source editor and back. |
