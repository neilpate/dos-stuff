// VGA fill speed test
// This code has been written to C89 standard so it should compile with Turbo C

#include <conio.h>
#include <dos.h>
#include <bios.h>
#include <time.h>
#include <stdio.h>
#include <memory.h>

typedef unsigned int uint;

void set_video_mode(unsigned char mode)
{
    union REGS r;

    unsigned char function = 0x00; // set video mode

    r.h.ah = function;
    r.h.al = mode;  // e.g. 1 = 40x25 text

    int86(0x10, &r, &r);
}

int main() {

    const unsigned int MAX_X = 320;
    const unsigned int MAX_Y = 200;
    const unsigned int REPS = 100;

    clock_t start_time;
    clock_t end_time;
    clock_t total_time;
    double seconds;
    int repetitions;
    unsigned long total_pixels;
    unsigned long pixels_per_s;

    unsigned char far *vga;
    vga = (unsigned char far *)MK_FP(0xA000, 0); //start of VRAM is mapped to 0xA000:0000

    // // Now some graphical stuff
    set_video_mode(0x13);   // 0x13 is VGA mode 320x200 256 colour

    start_time = clock();

    // Fast way to clear the whole screen
    // _fmemset(vga, 1, MAX_X * MAX_Y);

    for (repetitions = 0 ; repetitions < REPS; repetitions++)
    {
	unsigned int y;
	for (y = 0; y < MAX_Y; y++ )
	{
	    unsigned int x;
	    for (x = 0; x < MAX_X; x++)
		vga[y * MAX_X + x] = x;
	}
    }

    end_time = clock();

    // // Back to text mode
    set_video_mode(0x03);   // Back to normal text mode (80x25 colour text)

    total_time = end_time - start_time;

    seconds = (double) total_time / CLOCKS_PER_SEC;  // clock() can give different results depending on the compiler

    total_pixels = (unsigned long )REPS * MAX_X * MAX_Y;
    pixels_per_s = (double) total_pixels / seconds;

    printf("Clocks per second: %d\n", CLOCKS_PER_SEC);
    printf("Seconds: %.3f [s]\n", seconds);
    printf("Total pixels: %lu [pixels]\n", total_pixels);
    printf("Fill rate: %lu [pixels/s]\n", pixels_per_s);

    printf("VGA memory start address (absolute): %08lx\n", (unsigned long)FP_SEG(vga)* 16UL + FP_OFF(vga));
    printf("VGA memory start address (far pointer): %04x:%04x\n", FP_SEG(vga), FP_OFF(vga));

    getch();    // Pause here just for testing inside Turbo C so we can see the final results

    return 0;
}

