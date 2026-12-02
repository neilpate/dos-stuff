// Simple input and output port access, testing using VGA

#include <stdio.h>
#include <dos.h>
#include <bios.h>
#include <conio.h>

typedef unsigned char BYTE;

int main() {

    BYTE data;

    data = inp(0x3CC);  // 0x3CC = VGA Misc. Output port
    printf("VGA misc output: 0x%0x\n", data);

    outp(0x3CE, 0x05);  // Index 0x05 (of port 0x3CE) is the VGA Mode
    data = inp(0x3CF);  // Mode
    printf("VGA mode: 0x%0x\n", data);

    return 0;
}
