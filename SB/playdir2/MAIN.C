// Simple Soundblaster routine to write a direct sample
// Very hard to get the timing right though
// The next example will do it better

#include <dos.h>
#include <conio.h>
#include <i86.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <STDBOOL.H>
#include <string.h>
#include <time.h>

typedef unsigned char BYTE;
typedef unsigned int uint;

const double TWOPI = 6.28318530718;

static BYTE SINETABLE[1000];

static double direct_writes_per_second = 26392.1879;

void generate_sine_table()
{
    for (int i = 0; i < 1000; i++)
    {
        SINETABLE[i] = (sin( (double) TWOPI* i/ 1000))*128 + 128; 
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


void sb_reset(uint base_address)
{
    outp(base_address + 0x06, 1);  // Write 1 to DSP reset port (2x6h)
    delay(1);   // DSP might take several hundred us to initialise
    outp(base_address + 0x06, 0);  // Clear the DSP reset

}

bool sb_detect(uint base_address)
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

void sb_write_direct_mode(uint base_address, BYTE sample)
{
    dsp_write(base_address, 0x10);  // Command 0x10 is 8-bit direct mode single byte digitized sound output
    dsp_write(base_address, sample);
}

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

void busy_loop(unsigned long iterations, int sine_table_indx)
{
    for (unsigned long i = 0; i < iterations; i++)
    {
        sb_write_direct_mode(0x220, SINETABLE[sine_table_indx]);
        // _asm {
        //     nop
        // }
    }
}

void wait_s(double seconds, double nops_per_s, int sine_table_index)
{
    double iterations = seconds * nops_per_s;
    // printf("Waiting %f nops\n", iterations);

    // clock_t start_clock = clock();
    busy_loop(iterations, sine_table_index);
    // clock_t end_clock = clock();

    // printf("Waited: %d [ms]\n", (end_clock - start_clock));

}

void sb_play_mono_sine_direct(uint base_address, double duration_s)
{
    double sine_freq = 350;
    double playback_freq = 10000; 
    double sine_table_size = 1000;

    double ratio = playback_freq / sine_table_size; // 10
    double skip = sine_freq / ratio;

    unsigned long iterations = duration_s * playback_freq;
    printf("Its: %lu\n", iterations);
    
    clock_t start_clock = clock();
    int next_sample_index = 0;
    for (unsigned long i = 0; i < iterations; i++)
    {
        next_sample_index = (long) (i * skip) % 1000;

        BYTE sample = SINETABLE[next_sample_index];
        sb_write_direct_mode(base_address, sample);
        wait_s(7E-6, direct_writes_per_second, next_sample_index);

    }
    
    clock_t end_clock = clock();

    printf("Duration: %d\n", end_clock - start_clock);
}


double calibrate_cpu()
{
    printf("Calibrating CPU...\n");
    
    unsigned long iterations = 100000;
    
    clock_t start_clock = clock();
    busy_loop(iterations, 0);
    clock_t end_clock = clock();

    clock_t delta_clock_ms = end_clock - start_clock;  // Delta clock is in units ms


    // printf("Delta clock: %d [ms]\n", delta_clock_ms);
    double ms_per_nop = ((double)delta_clock_ms) / iterations;
    double seconds_per_nop = ms_per_nop / 1000;
    double direct_samples_per_second = 1 / seconds_per_nop;

    // printf("s per nop: %.6g\n", seconds_per_nop);
    printf("Direct samples per second: %.6f\n", direct_samples_per_second);

    return direct_samples_per_second;
}


int main() {
    generate_sine_table();

    uint base_address;

    // direct_writes_per_second = calibrate_cpu();
    // printf("Direct samples per second: %f\n", direct_writes_per_second);


    // wait_s(13.26, nops_per_s);


    // for (int i = 0; i <= 255; i++)
    // {
    //     BYTE sample = SINETABLE[i];
    //     printf("%d:%d\n", i, sample); 
    //     // getch();
    // }



    parse_blaster(&base_address);

    
    sb_reset(base_address);
    
    int retries = 0;
    bool detected = false;
    while (!detected)
    {
        delay(1);
        detected = sb_detect(base_address);
        
        if (retries++ > 100)
            break;
    }
    
    if (detected)
    {
        printf("Soundblaster initialised\n");
        BYTE major, minor;

        sb_get_version(base_address, &major, &minor);
        // printf("DSP version: %d.%d\n", major, minor);

        char message[45];
        sb_get_copyright(base_address, message);
        // printf("Copyright: %s\n", message);

        sb_play_mono_sine_direct(base_address, 1.0);

      

    }
    else
        printf("Soundblaster not detected");
}
