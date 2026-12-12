// Simple Soundblaster routine to play a sin wave using direct sample write
// Uses the PIT to get accurate timing
// Two methods are implemented, one doing the sin calculation for every sample and the other using a premade sine table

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

BYTE * generate_sine_table(uint number_of_samples)
{
    BYTE* samples = malloc(number_of_samples);
    
    for (int i = 0; i < number_of_samples; i++)
        samples[i] = (sin( TWOPI* (double) i/ number_of_samples))*127 + 127; 
   
    return samples;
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

void check_pit()
{
    unsigned long far *timer_count = (unsigned long far *)MK_FP(0x040, 0x6C); //BIOS timer tick counter
    
    for (int i = 0; i < 10000; i++)
    {
        printf("Timer: %lu\n", *timer_count);
    }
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

void play_direct_mode(uint base_address, BYTE sample)
{
    dsp_write(base_address, 0x10);  // Command 0x10 is 8-bit direct mode single byte digitized sound output
    dsp_write(base_address, sample);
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

unsigned long wait_for_count_increment()
{
    volatile unsigned long far *timer_count = (unsigned long far *)MK_FP(0x040, 0x6C); //BIOS timer tick counter
    unsigned long initial_value = *timer_count;
    unsigned long current_value;

    // Loop until the value changes. 
    // This will likely be a shorter wait the first iteration, but we will just wait once before starting

    while (true)
    {
        current_value = *timer_count;   // Read the counter from memory
        if (current_value != initial_value)
            return current_value;
    }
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

void sb_get_version(uint base_address, BYTE* major, BYTE* minor)
{
    dsp_write(base_address,0xE1); // 0xE1 is read DSP version command

    *major = dsp_read(base_address);
    *minor = dsp_read(base_address);
}

void sb_get_copyright(uint base_address, char message[])
{
    
    dsp_write(base_address,0xE3); // 0xE3 is read DSP copyright string command, only available on >= SB16
    
    // We know the Creative Labs string will be 44 characters and have been sure to size message accordingly
    // This is not robust code though!
    
    for (int i = 0; i < 44; i++){
        message[i] = dsp_read(base_address);
    }
    message[44] = '\0'; // Append the null byte to terminate the string 
}

void sb_play_mono_direct_sine(uint base_address, uint sample_frequency_hz, uint desired_frequency_hz, uint duration_s)
{
    unsigned long total_samples = sample_frequency_hz * duration_s; 
    
    float ratio = (float) desired_frequency_hz * TWOPI / sample_frequency_hz;
    
    double phase = 0;   // Accumulating the phase means slightly less maths each iteration

    setup_pit(sample_frequency_hz);    
    wait_for_count_increment(); // The first wait is likely to be shorter, so just wait before starting
    for (unsigned long i = 0; i < total_samples; i++)
    {
        
        BYTE sample = sin(phase ) * 127 + 127;   // This works, but is a bit glitchy
        play_direct_mode(base_address, sample);
        phase += ratio;

        wait_for_count_increment();
    }
}

void sb_play_mono_direct_sine_using_table(uint base_address, uint sample_frequency_hz, uint desired_frequency_hz, uint duration_s)
{
    uint sine_table_length = 1000;

    BYTE* sine_table = generate_sine_table(sine_table_length);    

    unsigned long total_samples = sample_frequency_hz * duration_s; 

    // stride is the offset between samples for the desired sampling frequency
    // For example: if we have a desired frequency 1/10th of the sampling frequency we take every 10th sample
    // or, if we want 1 Hz we take every sample 
    uint stride = (uint) ((float) sine_table_length * desired_frequency_hz/ sample_frequency_hz);
    
    uint sine_table_index = 0;
    
    setup_pit(sample_frequency_hz);    
    unsigned long last_timer = wait_for_count_increment(); // The first wait is likely to be shorter, so just wait before starting
    for (unsigned long i = 0; i < total_samples; i++)
    {
        BYTE sample = sine_table[sine_table_index];
        
        play_direct_mode(base_address, sample);
        sine_table_index += stride;
        sine_table_index = sine_table_index % sine_table_length;  // Index can only ever go up to the size of the table,
                                            // So we have to wrap it when it reaches there
        unsigned long current_timer = wait_for_count_increment();

        if ((last_timer + 1) != current_timer)
        {
            printf("Timer mismatch! Last: %lu Current: %lu", last_timer, current_timer);
        }

        last_timer = current_timer;
    }
    free(sine_table);
}


bool sb_init(uint *base_address)
{
    parse_blaster(base_address);
    reset(*base_address);
    return detect_with_retries(*base_address);
}

void sb_play_sine(uint base_address, uint frequency, uint duration_s)
{
    uint sampling_frequency = 8000;

    printf("Playing using direct sine calculation\n");
    sb_play_mono_direct_sine(base_address, sampling_frequency, frequency,  duration_s);
    
    printf("Playing using pre-calculated sine wave\n");
    sb_play_mono_direct_sine_using_table(base_address, sampling_frequency, frequency,  duration_s);
}

int main() 
{
    uint base_address;
    if (sb_init(&base_address))
        sb_play_sine(base_address, 500, 5);
    else 
        printf("Soundblaster not detected");
}
