// Simple direct access text mode
// Includes setting attributes on individual characters (like colour and blinking)


#include <dos.h>
#include <conio.h>

typedef unsigned char BYTE;

int main() {

    BYTE data;

    unsigned char __far *textbuf = (unsigned char __far *)MK_FP(0xB800, 0); // start of VRAM is mapped to 0xB800:0000

    // First byte is the character
    // Second byte is the attributes (foreground colour, background colour, blinking etc)
    textbuf[0] = 'N';
    textbuf[1] = 9 | 0x80; //Light blue, blinking (top bit)

    textbuf[2] = 'e';
    textbuf[3] = 0x0A; //Light green

    textbuf[4] = 'i';
    textbuf[5] = 0x0B; //Light cyan

    textbuf[6] = 'l';
    textbuf[7] = 0x0C; //Light red

    getch();

    return 0;
}
