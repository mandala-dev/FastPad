# RevPad changelog

## Unreleased

## v1.6

- Ctrl+Shift+F opens Find All in Folder with the search field focused. An empty search folder defaults to the workspace root. F9 toggles the workspace pane.

- Recover unsaved edits in untitled and named tabs. RevPad snapshots changes every five seconds and, by default, on exit. If the original file changed on disk or disappeared, the draft opens separately so you can compare or save it.

The downloads include Cppcheck 2.22.0 by the Cppcheck team. [Cppcheck source used in v1.6](https://github.com/cppcheck-opensource/cppcheck/tree/a436ca35ed1887bee789765122b65ed2d7a7e045) ? [RevPad v1.6 build script](https://github.com/mandala-dev/RevPad/blob/v1.6/tools/BuildReview.ps1)

## v1.5

FastPad is now **RevPad**. The new name reflects its focus on reviewing C/C++ changes in a local Git checkout. It also distinguishes the project from another Windows editor named FastPad. The repository and project website have moved to RevPad, and their previous addresses redirect. This is the first release with the new name on the executable and installers. Existing installed profiles are recognized after upgrading.

- Choose **Other > Code Review** to scan saved C/C++ workspace files with bundled Cppcheck 2.22.0. It reports possible duplicate function bodies across files, numeric literals in conditions, and selected diagnostics such as null-pointer dereferences.
- Duplicate detection ignores formatting, comments, and consistent renaming of parameters and local variables. Preview both locations and open either one in the editor.
- In a Git workspace, the initial view shows findings that overlap changes against HEAD, including new files. Select **Show all findings** to see the rest of the workspace.
- The review window uses native C++ and Win32 controls, with distinct text colors for enabled and disabled actions in the dark theme.

The downloads include Cppcheck 2.22.0 by the Cppcheck team. [Cppcheck source used in v1.5](https://github.com/cppcheck-opensource/cppcheck/tree/a436ca35ed1887bee789765122b65ed2d7a7e045) ? [RevPad v1.5 build script](https://github.com/mandala-dev/RevPad/blob/v1.5/tools/BuildReview.ps1)

## v1.4

- Reduce dependency diagram flicker during hover, panning, and zooming.

- Press F8 or choose Other > File Dependencies for a native diagram of incoming and outgoing C/C++ include chains. Click a workspace path to open it. The diagram shows resolved workspace files by default and remembers the Show unresolved includes checkbox.

- Turn spell checking off by default. The ribbon toggle remembers your preference.

## v1.3

- Center Clear All in the Open Recent header row. Give Open Recent and Open separate large ribbon buttons, and use the same folder-and-clock icon for Open Recent on the ribbon and File menu.

- Make Open Recent group headings and dividers follow the list text color and keep selection on files and folders.

- Pin or unpin a recent file or folder in its row, or click × to remove it from Open Recent.

- Press Alt+F12 again to dismiss the open definition preview.
- Keep an Alt+F12 definition preview open when a delayed mouse-hover timer fires after scrolling or moving the pointer.

- Show a temporary dialog with a horizontally moving indicator during slow clangd lookups.
- Default the editor font to Courier New and use the VS Code Dark 2026 palette for dark C/C++ syntax highlighting.

- Preview a C/C++ definition in a call tip with Alt+F12 or Ctrl+hover. F12 opens the definition and Shift+F12 lists references.
- Find Files and Find in Files remember excluded folder names. Separate names with semicolons (for example, `.git;.svn;build;node_modules`). They match whole directory names, ignoring case.
- Update the document’s modified state before notifying Save and Save All of an edit or undo.
- Workspace context menus forward only menu messages to Explorer handlers. Folder rename and removal notifications now check that the tree still owns an item before removing it.
- Track CMake bracket highlighting for future Lexilla updates with a [sample file](tools/fixtures/cmake-brackets.cmake). [Lexilla issue 400](https://github.com/ScintillaOrg/lexilla/issues/400)

- Single-click a folder in the workspace tree to expand or collapse it. Click `..` to go up one folder.

## v1.2

### C/C++ navigation

- Press F12 to open the definition of the symbol under the caret, or Shift+F12 to find references. FastPad starts clangd on demand and sends it the active buffer and other modified C/C++ tabs before lookup. Multiple matches appear in a file-and-line picker.
- Go to Symbol falls back to the existing name search when semantic lookup is unavailable. A project's compilation database and installed headers improve accuracy. Loose files use fallback compiler flags, and workspace results grow as background indexing progresses.
- Added a compilation database generator for FastPad's own Release x64 editor project. Run `tools/ClangDatabase.ps1` after building to capture Visual Studio's include paths and definitions.

### Editing and navigation shortcuts

- Ctrl+/ toggles comments on the current line or selected lines using the active language's comment syntax. Each toggle is one undo step. Removed the default Ctrl+K, C and Ctrl+K, U chords.
- Alt+O opens the corresponding file, replacing Alt+I. F4 and the Ctrl+K, O chord also work. Find File remains available as a command and gives up its Alt+O binding.

### Windows setup and releases

- On Windows x64, choose **FastPad-1.2-x64-Setup.exe**. Select **Install C/C++ navigation** for an optional download of about 23 MB. Setup places clangd and its builtin headers beside FastPad. Leaving the option unchecked allows an offline editor-only installation.
- Portable users can use clangd on PATH or extract the optional 29.7 MB Windows x64 clangd 23.1.0 ZIP beside FastPad.exe so the executable is at `clangd/bin/clangd.exe`. FastPad checks this local copy first. Packaging verifies the upstream ZIP's SHA-256 checksum and retains the LLVM license.
- GitHub release notes now come from the matching version in this changelog. Earlier notes remain in the repository after release assets are retired. The README now opens with a screenshot and a short guide to review, navigation, and installation.

## v1.1

- Added an editor overlay comparing the buffer with HEAD. Green marks additions, blue marks modified lines and changed words, and a red arrow outlined in yellow opens a deletion preview. F7 and Shift+F7 move between changes. The overlay includes staged, unstaged, and unsaved edits and defaults on for buffers up to 8 MiB and 150,000 lines. Untracked files show a New badge on their tabs.
- Grouped Open Recent into folders first and files second, with a divider and up to 20 entries per group. The File menu and ribbon show the same list. Recent folders reopen in the workspace, dropped folders are recorded once, and startup prunes missing paths.
- Added Scheme highlighting for .scm files using the Lisp lexer with Scheme keywords. Lua highlighting for .lua files was already available.
- Brightened dark syntax colors with orchid keywords, mint strings, and amber numbers. Improved dark ribbon field readability and refreshed the application and document icons.
- Removed Open Random File, Document Summary, browser launch commands, Search Wikipedia, Search Web, Paste HTML, and Title Case, along with associated shortcuts, resources, and translation strings. Explorer, console, and custom launch commands remain.
- Renamed BowPad project and resource files for FastPad, retained upstream attribution, and removed obsolete Coverity tooling. Paused the hosted build, CodeQL, and draft-release workflows in favor of local release preparation. Publishing verifies the replacement and its assets before retiring older GitHub releases and preserves Git tags.

## v1.0

- Forked BowPad 2.9.6 as FastPad, an independently maintained Windows editor. Introduced FastPad application, document, and administrator icons and a separate Windows taskbar identity.
- Made dark mode the first-launch default and added a Dark+-inspired C/C++ palette. Theme selection persists across sessions. Font smoothing defaults off and can be changed immediately from the ribbon.
- Added Git status markers to the workspace tree and tabs when Git is on PATH. Folder dots identify changed descendants, and tooltips distinguish staged and unstaged changes.
- Added single-click opening in the workspace. Dropping a folder on the workspace browses it. Dropping it on the editor opens its immediate files, with confirmation above 20 files.
- Preserved existing line endings on open even when EditorConfig specifies a different convention. The first newline determines what Enter inserts.
- Shipped Windows x64, x86, and ARM64 MSIs and portable ZIPs, a latest-release update manifest, and draft-release tooling. MSIs install for all users with Start menu and classic Explorer context-menu entries. Packages are unsigned.
