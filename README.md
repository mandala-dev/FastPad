# FastPad

FastPad is a lightweight Windows text editor with a ribbon UI, forked from [BowPad 2.9.6](https://github.com/stefankueng/BowPad/tree/2.9.6) by Stefan Küng and contributors. FastPad is developed using OpenAI Codex.

FastPad is **independently maintained** by mandala-dev, which is responsible for FastPad releases and support. FastPad has no official affiliation with the BowPad project. Its Git history credits the BowPad developers whose work it builds on.

## Rationale

FastPad is built primarily for **reviewing and quickly changing files created or changed by coding agents** such as Codex, Claude Code, or Cursor. When an agent edits several files at once, the workspace shows which files changed. A single click opens each file so you can read the surrounding code and make corrections.

For projects hosted on **GitHub**, that review starts in your local checkout. FastPad reads Git status and marks files in the workspace and on open tabs, so you can see what still needs review before you commit, push, or open a pull request on GitHub.

## Changes from BowPad 2.9.6

### Appearance

- FastPad starts in the Dark theme on first launch and remembers your selection. Choose **Other > Theme > System** to follow the Windows theme.
- Editor text is unsmoothed by default. The **Other > View > Font smoothing** checkbox takes effect immediately and keeps its setting across restarts.
- Dark syntax highlighting uses orchid keywords, mint strings, and amber numbers.
- FastPad has its own application, document, and administrator icons. Windows groups FastPad windows separately from BowPad on the taskbar.

### Workspace and Git

- **File > Open Recent** lists recent folders first, followed by a divider and recent files. Each group keeps up to 20 entries. **Open Recent**, above **Open** on the ribbon, shows the same grouped list. A recent folder reopens in the workspace. Dropping a folder onto the editor records the folder once. FastPad removes missing entries at startup.
- Open a file with a single left-click in the workspace pane.
- Drop a folder on the workspace pane to browse it without opening any files. Drop it on the editor to open the files directly inside it. If more than 20 files would open, FastPad asks for confirmation and points you to the workspace pane.
- With Git on your PATH, workspace files and open tabs show status markers such as `M` for modified, `A` for added, `?` for untracked (`New` on tabs), and `!` for conflicts. A dot marks folders that contain changes. Hover over a file or tab for details, including whether changes are staged or unstaged.
- **Other > Git > Show Git Changes** compares the open buffer against `HEAD`, including staged, unstaged, and unsaved edits. Green marks added lines, blue marks modified lines and highlights changed words, and red marks a deletion. Click the red arrow with the yellow outline to preview the deleted lines. **F7** and **Shift+F7** jump between changes. Untracked files get a tab badge. The overlay is on by default for text buffers up to 8 MiB and 150,000 lines.

### Line endings

- FastPad uses the first newline in an existing file to decide what Enter inserts. Opening the file preserves its line endings, even when EditorConfig specifies a different `end_of_line`, so that mismatch alone won't mark the file as modified.

### Removed commands

FastPad has removed Open Random File, Document Summary, the browser launch commands, Search Wikipedia, Search Web, Paste HTML, and Title Case. The Run menu offers Explorer, a console, and custom commands.

## Features inherited from BowPad

- Syntax highlighting for over 100 file types and languages
- Support for UTF-8, UTF-16, UTF-32, and other encodings
- Built-in regular expression reference, available from the **(?)** link in Find/Replace
- Ribbon controls, scrollbar navigation hints, and tabs colored by file path
- Support for files larger than 2 GB
- Extensibility through [JScript and VBScript plugins](https://tools.stefankueng.com/BowPad_plugins.html)

## Building a Windows release

For an editor-only build, open `FastPad.sln` in Visual Studio and build the FastPad project. The x64 Release executable is `bin/Release64/bin/FastPad.exe`.

Run `create-release.bat --package-only` from a checkout with the submodules present. It builds the Release configuration for x64, x86, and ARM64 with Visual Studio 2022 (C++ tools for all three architectures and the Windows SDK). The first run downloads a checksum-verified copy of WiX 3.14.1. The MSI installers, portable ZIPs, and update manifest are written to `bin/releases/1.1/`.

To prepare the GitHub release, commit and push the release sources, sign in with `gh auth login`, and run `create-release.bat`. It builds the packages and attaches them to a **draft** named FastPad 1.1, targeting the checked-out commit and tag `v1.1`. To publish and retire older releases, run `powershell -ExecutionPolicy Bypass -File tools/Release.ps1 -Publish` from the repository root. This verifies the new release and its assets before deleting older release entries, preserving their tags. The Build, CodeQL, and draft release workflows are temporarily disabled on GitHub. While they are paused, use the batch file locally to prepare a release. The editor reads its update manifest from the latest published release.

The portable ZIP contains `FastPad.exe` and the license. The MSI installs FastPad for all users with a Start menu shortcut and classic Explorer context-menu entries. These packages are unsigned.

## License

FastPad retains BowPad's GNU General Public License, version 3. See [LICENSE](LICENSE) for the full text.
