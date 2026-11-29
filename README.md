# FastPad

FastPad is a lightweight Windows text editor with a ribbon UI, forked from [BowPad 2.9.6](https://github.com/stefankueng/BowPad/tree/2.9.6) by Stefan Küng and contributors. FastPad is developed using OpenAI Codex.

## Changes from BowPad 2.9.6

- Dark is the default theme.
- Editor text is unsmoothed by default. Use **Other > View > Font smoothing** to toggle smoothing.
- Files in the workspace pane open with a single left-click.
- Drop a folder on the workspace pane to browse it, or on the editor to open its files. FastPad asks before opening more than 20 files. Subfolders are left for browsing.
- With Git on your PATH, workspace files and tabs show status letters. A dot marks folders with changes. Hover over a file or tab to see whether its changes are staged or unstaged.
- C and C++ syntax highlighting in dark mode uses a palette based on VS Code's Dark+ theme.
- BowPad's detected line-ending format, based on the first newline in the file, determines what Enter inserts. FastPad ignores EditorConfig's `end_of_line` setting, so opening a file leaves its line endings intact and avoids marking it modified through automatic conversion.

## Features inherited from BowPad

- Syntax highlighting for over 100 file types and languages
- Support for UTF-8, UTF-16, UTF-32, and other encodings
- Ribbon controls, scrollbar navigation hints, and tabs colored by file path
- Support for files larger than 2 GB
- Extensibility through [JScript and VBScript plugins](https://tools.stefankueng.com/BowPad_plugins.html)

## License

FastPad retains BowPad's GNU General Public License, version 3. See [LICENSE](LICENSE) for the full text.
