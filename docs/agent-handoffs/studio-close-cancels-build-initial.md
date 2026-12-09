# Close Studio during a build

Closing Studio while a build runs no longer waits for the build to finish. `Workspace::~Workspace` cancels the running build, through the same path as the Build panel's Cancel, before it joins the build thread.

Implementation paths: apps/editor/core/Workspace.cpp, tests/editor/shell_command_tests.cpp.

Source commit: 0b25c21dd4.

Verification on Windows 11, MSVC, Ninja, Release:

- `editor_shell_command` with the fix: passed in 0.91 s. The new case destroys a Workspace while a process tree that sleeps for 300 s runs, and requires the destructor to return within 10 seconds with both processes gone.
- The same test with the destructor change reverted: `FAILED: destroying the Workspace does not wait for the run` after 301 s.
- `editor_scene_adapter`, `editor_agent_link` and `editor_build_tool` passed.

macOS and Linux were not run. They use the same destructor and the existing POSIX `shellCancel` (SIGTERM to the process group), which the existing cancel case in the same test covers.

Limits, unchanged from the Build panel's Cancel:

- A run started from a console window on Windows cannot be cancelled. Closing then still waits for it.
- On macOS and Linux close sends one SIGTERM. A build that ignores SIGTERM still keeps Studio open until it ends.
- Processes that left the job or process group and keep the output pipe open are not stopped.

Next step: macOS and Linux test runs.
