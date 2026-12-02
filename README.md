# DOS experiments

Each experiment lives in its own directory. To build a single-file C program:

1. Open this repository in VS Code and open the experiment's `.c` file.
2. Press F5.
3. Check the terminal for compiler output. `MAIN.EXE` and `MAIN.OBJ`
   are written next to the source file. F5 builds only; it does not run the program.

F5 is configured in your VS Code user keyboard shortcuts for C files under
`C:\dev\DOS\dos-stuff`. If you move the repository or use another machine,
update or recreate that shortcut, or use Ctrl+Shift+B instead.

The build requires Open Watcom 1.9 installed at `C:\WC19`, including
`BINNT\WCL.EXE`. It targets 16-bit DOS with the small memory model and
486 instructions. Two build tasks are available:

- **Build DOS with Watcom** (default): full Watcom-format debug information
  (`-d2 -hw`), with optimization disabled (`-od`).
- **Build DOS with Watcom (Release)**: maximum optimization (`-ox`), favoring
  execution speed over size (`-ot`), without debug information.

Use **Tasks: Run Task** from the Command Palette to choose either build.
Use **Tasks: Configure Default Build Task** to change which one
Ctrl+Shift+B runs. Both builds overwrite `MAIN.EXE` and `MAIN.OBJ` next to
the active source file, so rebuild when switching modes.

The `-za99` option enables
Watcom 1.9's C99 mode; this is not complete C99 compliance.
The task uses the active file, so keep
that file selected when starting the build. Ctrl+Shift+B also runs the build.
For experiments with multiple source files or different build options, add an
appropriate separate build task.

The installed clangd extension uses the parent `C:\dev\DOS\.clangd`
configuration, which points to `C:\WC19\H`, rather than the Microsoft
C/C++ configuration. After changing header paths, run
**clangd: Restart language server** from the Command Palette.
This parent configuration also applies to other projects under `C:\dev\DOS`.

The Microsoft C/C++ IntelliSense configuration also uses the WC19 DOS headers and C99 mode.
Its configuration defines DOS target macros and hides Watcom-specific
pointer qualifiers and calling conventions from the editor parser only;
these definitions do not affect compilation. IntelliSense approximates
the target with a 32-bit parser, so 16-bit type sizes and extensions such
as the `MK_FP` macro may still produce inaccurate editor diagnostics.

## Note on AI use
In an attempt to maximimise learning, all the code in this repo is hand written, with as little AI assistance as possible.

I am trying to get as much information as I can out of the book PC Intern, but when I have questions (which is often) I have used AI as a source of knowlege.



