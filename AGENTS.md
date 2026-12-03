# RevPad build instructions

Build RevPad with the solution's default output paths. For a Windows x64 Release build, the executable must be `bin\Release64\bin\RevPad.exe`. Always use that location and never redirect the build to another directory to work around a file lock.

If a running RevPad instance prevents the linker from replacing the executable, ask the user to close RevPad. Wait for the user to confirm it is closed, then retry the build at the default path.

## Git preparation

When the user says `prep git`, `git prepare`, or makes an equivalent request, create a Windows batch file named `update-git.bat` in the repository root. Before preparing the script, review the full repository status, including staged changes, unstaged changes, and all non-ignored untracked files. Unless the user specifies a narrower scope, include every addition, modification, and deletion, including changes made by the user. Stage them from the repository root with `git add -A -- .`, commit them with a message describing the full change set, and push to `origin/main`. Follow any branch, remote, commit message, or scope the user specifies. The script should stop if a Git command fails. Run the prepared batch file immediately as part of the same request unless the user explicitly asks for preparation only. Report the result.

## Release retention

For every new release, increment the minor version by one from the latest RevPad release (v1.1 to v1.2, v1.9 to v1.10). Use that version consistently for the tag, application, installers, update manifest, and release notes.

Record user-facing changes in the Unreleased section of CHANGELOG.md. When preparing a release, rename that section to the exact tag (for example, `## v1.2`), add a fresh Unreleased section above it, and keep earlier entries. Use the tagged section as the GitHub release notes. For releases bundling Cppcheck, credit the Cppcheck team in that section and link the exact upstream source revision and the RevPad build script at the release tag.

For each RevPad release, publish and verify the replacement and its assets on mandala-dev/RevPad before removing older published RevPad releases. Preserve Git tags. When preparing Git with a release, include this workflow in update-git.bat.

## Coordinated Windows, Linux, and macOS releases

1. Merge the changes for all three platforms into main before tagging. Build every package from the same tagged commit. Derive package filenames from the tag and verify that the application and installer versions match it before uploading.
2. Use a version-tag-triggered GitHub Actions workflow. A single coordinator job creates the draft release on mandala-dev/RevPad with the tagged changelog notes. Packaging jobs depend on that job and upload to the same draft. On retry, reuse the existing draft for the tag.
3. Windows CI runs `create-release.bat --package-only` and uploads the installers and portable ZIPs for the supported architectures. Linux CI runs `tools/BuildLinuxBundle.sh`, tests the packaged review engine, and uploads the versioned Linux archive.
4. On the Mac, check out the release tag, build, sign, and test the installer for the architecture being shipped. Keep signing credentials on the Mac. Upload directly to the shared draft with `gh release upload "$tag" "$installer" -R mandala-dev/RevPad`, where the installer filename identifies its version, platform, and architecture.
5. Use one manually triggered publication job. Verify that the release is still a draft, every expected package is present for the agreed platforms and architectures, and installation checks have passed. Publish all downloads together with `gh release edit "$tag" --draft=false --latest -R mandala-dev/RevPad`. Verify the public downloads before applying the release retention rules above.
