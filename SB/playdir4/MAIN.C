// Simple Soundblaster routine to play a sin wave using direct sample write
// Uses the PIT to get accurate timing, but this time hooking the timer interrupt so we dont directly wait for anything
// This is about as good as we are going to get, and indeed does play glitchlessly for sensible values of sampling rate and desired frequency

#include <DOS.H>
#include <dos.h>
#include <conio.h>
#include <i86.h>
#include <io.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <STDBOOL.H>
#include <string.h>
#include <fcntl.h>
#include <MALLOC.H>

typedef unsigned char BYTE;
typedef unsigned int uint;

const double TWOPI = 6.28318530718;

static bool dsp_send_command = true;  // Will be used to alternately send DSP command and then data
static uint stride = 0;

void (__interrupt __far *prev_timer0_int)( void );

static BYTE SINETABLE[256];

void generate_sine_table()
{
    for (int i = 0; i < 256; i++)
    {
        SINETABLE[i] = (sin( (double) TWOPI* i/ 256))*127 + 127; 
    }
}

void setup_pit(long output_frequency_hz)
{
    // Counter 0 is the system timer
    // We hijack it here and reprogram the rate so it overflows
    // more often. This will be the timing source of the playback
    // Note this will affect the system clock!
    
    _disable(); // Don't want any interrupts happening while we are re-configuring the PIC
    
    // Set Ch 0 to Mode 5, hardware triggered strobe, read LSB then MSB 
    outp(0x43, 0x36);   //0x43 is the mode/command register for the 8254 Programmable Interrupt Timer
    
    // The timer ticks down at 1193180 ticks per second
    // Every time it reaches zero the BIOS will automaticall incremenr the 32 bit counter in 00040:006C 
    // So by choosing the reload value we can control the speed at which the time is incremented
    // For example, to achieve a "tick" every 1/4000th of a second set the reload value to 4000
    // We dont store the reload directly, rather we use the formula below
    
    // Set reload to 1193180 / 4000 = 298 = 0x012A
    uint reload_value = 1193180 / output_frequency_hz;
    
    BYTE lower = reload_value & 0xFF;
    BYTE upper = (reload_value >> 8);
    
    // Then set the reload value of Counter 0 (0x40)
    outp(0x40, lower) ;   // LSB first
    outp(0x40, upper);   // then MSB
    
    // Doing this means the count in 0040:006C will be incremented at 
    
    _enable();  // Done with the setup, safe to re-enable
    
}

static int parse_blaster(uint *base_address)
{
    char *blaster = getenv("BLASTER");
    // printf("BLASTER: %s\n", blaster);
    char *address_start = strpbrk(blaster, "A");
    
    *base_address = strtol(address_start + 1, NULL, 16);
    printf("Base address: 0x%x\n", *base_address);
    
    if (0x220 <= *base_address )
        return 0;
    else
        return 1;

}

static void wait_for_ready_for_command(uint base_address)
{
    uint write_buffer_status_address = base_address + 0x0C;
    
    bool ready = false;
    while (!ready)
    {
        uint status = inp(write_buffer_status_address);
        ready = !(status & 0x80);   // Wait for status bit to be cleared
    }
    
    // printf("Ready for command\n");
}

void wait_for_ready_for_read(uint base_address)
{
    uint read_buffer_status_address = base_address + 0x0E;
    
    bool ready = false;
    while (!ready)
    {
        uint status = inp(read_buffer_status_address);
        ready = (status & 0x80);   // Wait for status bit to be set
    } 
}

static void dsp_write(uint base_address, BYTE data)
{
    wait_for_ready_for_command(base_address);
    outp(base_address + 0x0C, data);    // 0x0C is write register
}

static BYTE dsp_read(uint base_address)
{
    wait_for_ready_for_read(base_address);
    return inp(base_address + 0x0A);
}

void reset(uint base_address)
{
    outp(base_address + 0x06, 1);  // Write 1 to DSP reset port (2x6h)
    delay(1);   // DSP might take several hundred us to initialise
    outp(base_address + 0x06, 0);  // Clear the DSP reset
    
}

bool detect_hardware(uint base_address)
{
    BYTE status = inp(base_address + 0x0E); // 2xEh is read buffer status
    
    if (status & 0x80) // Check top bit
    {
        BYTE data = inp(base_address + 0x0A); // 2xAh is read data port
        // printf("Data: %0x\n", data);
        
        if (data == 0xAA)
        {
            return true;
        }
    }
    
    return false;
    
}

bool detect_with_retries(uint base_address)
{
    int retries = 0;
    bool detected = false;
    while (!detected)
    {
        delay(1);
        detected = detect_hardware(base_address);
        
        if (retries++ > 100)
        return false;
    }

    return true;
}

// API


bool sb_init(uint *base_address)
{
    parse_blaster(base_address);
    reset(*base_address);
    return detect_with_retries(*base_address);
}

void sb_play_sine(uint base_address, uint sample_frequency_hz, uint desired_frequency_hz)
{
    generate_sine_table();

    uint frequency = desired_frequency_hz;
    
    float multiplier = 1.1;
    stride = (uint) ((float) 65535 * desired_frequency_hz/ sample_frequency_hz);

    setup_pit(sample_frequency_hz * 2);    // Configure the timer to produce interrupts at double the rate we want to play the sample
                                                        // We will interleave sending the DSP command and the DSP data  

    
    printf("Press +/- to change the frequency.\n");
    printf("Press q key to stop generation.\n");

    while (!kbhit())
    {
        BYTE key = getch();
        if (key == '+')
        {
            frequency *= multiplier;
            stride = (uint) ((float) 65535 * frequency/ sample_frequency_hz);
            printf("Increasing to %d Hz\n", frequency);
            
        }
        if (key == '-')
        {
            frequency /= multiplier;
            stride = (uint) ((float) 65535 * frequency/ sample_frequency_hz);
            printf("Decreasing to %d Hz\n", frequency);
        }

        // Loop until we stop by pressing 'q' key
        if (key == 'q')
        {
            break;
        }
        
    }
}

void __interrupt __far timer (void)
{
    static BYTE next_sample = 0;
    static uint sine_table_index = 0;
    
    // The timer interrupt is set to fire off twice as often as we actually want to play a sample
    // We can then use this to alternately send the command and data
    if (dsp_send_command == true)
    {
        dsp_write(0x220, 0x10);  // Command 0x10 is 8-bit direct mode single byte digitized sound output
        
        // // Use the rest of this time to calculate the next sample to play
        sine_table_index += stride;
       
        next_sample = SINETABLE[sine_table_index >> 8]; // The index is stored as a U16 so we use just the top byte
        
    }
    else
    {
        // The on every alternate tick just directly play the sample we already calculated in the previous cycle
        dsp_write(0x220, next_sample);
    }
    
    // Flip the boolean so next time we send data (or command)    
    dsp_send_command = !dsp_send_command;
    
    // Send the End Of Interrupt command to signal we are done with the ISR
    // Port 0x20 is the Master Programmable Interrupt Controller, the value 0x20 is the non-specific End Of Interrupt (EOI) command
    // We have to send this manually, usually it would be handled by the regular timer0 ISR
    // If we wrote this code properly we would have chained the existing timer ISR onto this one, but for this demo I don't care about the system clock
    // It does mean we cannot rely on anything that calls stuff like wait()!
    outp(0x20, 0x20);   
} 

int main() 
{
    uint base_address;
    
    prev_timer0_int = _dos_getvect(0x08);       // Existing timer 0 interrupt handler
    
    if (sb_init(&base_address))           // Note we have to init the SB before changing the timer interrupt as that depends on a wait()
                                                        // If we fix the ISR to chain to the existing timer properly we can change this back 
    {
        _dos_setvect(0x08, timer);      // Set our new ISR
        sb_play_sine(base_address, 10000, 200);
    }
    else 
    printf("Soundblaster not detected");

_dos_setvect(0x08, prev_timer0_int);    // Restore the old ISR
}
