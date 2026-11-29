# BowPad build instructions

Build BowPad with the solution's default output paths. For a Windows x64 Release build, the executable must be `bin\Release64\bin\BowPad.exe`. Always use that location and never redirect the build to another directory to work around a file lock.

If a running BowPad instance prevents the linker from replacing the executable, ask the user to close BowPad. Wait for the user to confirm it is closed, then retry the build at the default path.
