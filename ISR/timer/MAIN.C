// Simple interrupt routines
#include <DOS.H>
#include <STDBOOL.H>
#include <stdio.h>
#include <BIOS.h>
#include <conio.h>

typedef unsigned char BYTE;
typedef unsigned int uint;

// By default the timer runs at 1193182 Hz and has a reload value of 0xFFFF
// So will overflow 18.2 times per second
const float INTERRUPTS_PER_SECOND = 18.2065;

volatile int clock_ticks = 0;

void (__interrupt __far *prev_int_08)( void );

void __interrupt __far timer (void)
{
    ++clock_ticks;
    _chain_intr(prev_int_08);   // Call the existing interrupt handler
}

int main()
{
    prev_int_08 = _dos_getvect( 0x08 ); // Store the existing interrupt handler so we can call it later

    _dos_setvect(0x08, timer);  // Overwrite the ISR with our new one
    
    bool should_continue = true;

    printf("Press q to quit\n");
    
    while (should_continue)
    {
        if (kbhit())
        {
            char key = getch();
            if (key == 'q')
                should_continue = false;
        }
        else 
        {
            float elapsed_time =  clock_ticks / INTERRUPTS_PER_SECOND;   
            printf("Elapsed time: %.3f [s]\n", elapsed_time);
        }
    }
    
    _dos_setvect(0x08, prev_int_08);    // Restore the original ISR

}

