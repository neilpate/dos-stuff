# DOS experiments

I'm learning DOS programming, mostly from PC Intern. Each folder is a separate experiment.

## Building

Install Open Watcom 1.9 at `C:\WC19`. In VS Code, open the C file you want
to build and press Ctrl+Shift+B. This writes `MAIN.EXE` and `MAIN.OBJ` beside
the source; it doesn't run the program.

Note: Open Watcom 2.0 seems to have some bug that stops a debugger from loading the source,
so stick with 1.9 until that gets fixed.

Two tasks are available:

- **Build DOS with Watcom**: debugging enabled, optimization off (default).
- **Build DOS with Watcom (Release)**: optimized for speed, no debug info.

Choose one with **Tasks: Run Task**, or change the default with
**Tasks: Configure Default Build Task**. They overwrite the same files,
so rebuild when switching.


## AI use

I write the experiment code by hand. I use AI for explanations and help
when I'm stuck, rather than having it write the programs for me. AI also helps configuring tools and
figuring out strange compiler flags and stuff I don't really ever need to know.

