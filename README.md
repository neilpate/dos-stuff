# DOS experiments

I'm learning DOS programming. Each folder is a separate experiment.
This repo is just for real-mode DOS; I'll have a separate one for protected mode.

## Examples

Here's what I've been playing with so far:

| Example | What it does |
| --- | --- |
| [BIOS-DOS/basic-io](./BIOS-DOS/basic-io) | Keyboard input, cursor positioning and setting VGA pixels using BIOS routines. |
| [Console/colours](./Console/colours) | Playing with text mode colours and blinking characters. |
| [ISR/timer](./ISR/timer) | A simple timer interrupt handler. |
| [Mouse/callback](./Mouse/callback) | Handling mouse events with a callback. |
| [Ports/test4](./Ports/test4) | Reading and writing I/O ports using VGA. |
| [VGA/test2](./VGA/test2) | Testing how fast we can fill VGA memory. |
| [VGA/test3](./VGA/test3) | Drawing some simple VGA lines. |
| [SB/basic](./SB/basic) | Detecting the Sound Blaster and asking the DSP for its version. |
| [SB/playopl1](./SB/playopl1) | Playing a sustained tone using the Sound Blaster's AdLib-compatible OPL synthesizer. |
| [SB/playdir1](./SB/playdir1) | A first go at playing sound with direct sample writes. Timing is tricky! |
| [SB/playdir2](./SB/playdir2) | Playing a WAV file with direct writes, using the PIT for timing. |
| [SB/playdir3](./SB/playdir3) | Playing a sine wave with direct writes and PIT timing. |
| [SB/playdir4](./SB/playdir4) | Playing a sine wave using the timer interrupt instead of waiting for each sample. |
| [SB/playdma1](./SB/playdma1) | Playing a WAV file with DMA using one buffer for the whole file. |
| [SB/playdma2](./SB/playdma2) | Playing a WAV file with a smaller ping-pong DMA buffer. |
| [SB/playdma3](./SB/playdma3) | Playing 16-bit stereo WAV data with DMA and a ping-pong buffer. |
| [SB/playdma4](./SB/playdma4) | Streaming 16-bit stereo WAV data from disk using DMA, with the ISR only signalling the main-loop buffer refill. |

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

