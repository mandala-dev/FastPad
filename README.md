# RevPad

RevPad (formerly FastPad) is a lightweight Windows editor for reviewing and editing primarily C/C++ code in a local Git checkout. Its main purpose is to make quick reviews of coding agents’ work possible without opening VS Code. You can see which files changed, jump to a symbol’s definition, and make corrections before committing.

![RevPad editor on Windows](Screenshot.png)

**Review changes.** Git markers in the workspace and tabs show which files changed. The editor highlights changes against HEAD, including unsaved edits. Use F7 and Shift+F7 to move between changes, or click a deletion marker to read the removed lines. Press F8 on a C/C++ file to explore incoming and outgoing include chains. Click a workspace path in the diagram to open it. [Watch the demo of Git change review, C++ definition lookup, and file dependencies](RevPad-review.gif).

**Review C/C++ code.** Other > Code Review checks saved files for duplicate function bodies, magic numbers in conditions, and selected Cppcheck diagnostics. Open either copy from the results. Git workspaces initially show findings that touch the current diff.

**Navigate C and C++.** F12 opens a symbol's definition. Shift+F12 finds references across the workspace, including edits in open files. Use Alt+F12 or hold Ctrl while hovering over a C/C++ identifier to preview its definition in place. For accurate results, give clangd the project's compilation database (`compile_commands.json`) and SDK headers.

**Recover unsaved edits.** RevPad snapshots edited tabs every five seconds, including untitled tabs and files you have opened. On restart, you can continue editing where you left off. If the original file changed on disk or disappeared, your edits open in a separate recovered tab. Saving or explicitly discarding a draft clears its recovery copy. Installed copies normally keep drafts in `%APPDATA%\RevPad\drafts`. Portable copies keep them beside the executable in `drafts`.

**Edit and browse.** Open a workspace file with one click, drop a folder to browse it, or reopen recent folders and files from the ribbon. RevPad starts in dark mode, highlights over 100 languages and file types, and supports large files and multiple encodings.

## Install

On Windows x64, choose **RevPad-1.6-x64-Setup.exe** and select **Install C/C++ navigation** if you want clangd. Standalone editor MSIs and portable ZIPs are available for x64, x86, and ARM64. Portable installations can use clangd on PATH or in `clangd/bin/` beside RevPad.exe. [Download RevPad](https://github.com/mandala-dev/RevPad/releases/latest)

## Build

Open `RevPad.sln` in Visual Studio 2022 and build Release x64. The editor is written to `bin/Release64/bin/RevPad.exe`. To index RevPad itself, run `tools/ClangDatabase.ps1` after building. To build the Windows distribution packages, run `create-release.bat --package-only` from a checkout with submodules and the x64, x86, and ARM64 C++ tools installed.

## Project

RevPad is independently maintained by mandala-dev and developed using OpenAI Codex. It is a fork of BowPad 2.9.6 by Stefan Küng and contributors and retains BowPad's GPLv3 license. [BowPad](https://github.com/stefankueng/BowPad/tree/2.9.6) · [Release history](CHANGELOG.md) · [License](LICENSE)

Code Review uses Cppcheck 2.22.0 by the Cppcheck team for C/C++ analysis. RevPad uses its token and symbol data to find possible duplicate functions and flag magic numbers in conditions. [Cppcheck source](https://github.com/cppcheck-opensource/cppcheck/tree/a436ca35ed1887bee789765122b65ed2d7a7e045)
