# FastPad build instructions

Build FastPad with the solution's default output paths. For a Windows x64 Release build, the executable must be `bin\Release64\bin\FastPad.exe`. Always use that location and never redirect the build to another directory to work around a file lock.

If a running FastPad instance prevents the linker from replacing the executable, ask the user to close FastPad. Wait for the user to confirm it is closed, then retry the build at the default path.

## Git preparation

When the user says `git prepare` or makes an equivalent request, create a Windows batch file named `update-git.bat` in the repository root for the user to run. Have it stage the intended additions, modifications, and deletions, commit them with a descriptive message, and push the commit to `origin/main`. Follow any branch, remote, commit message, or scope the user specifies. The script should stop if a Git command fails. Execute it only if the user asks.
