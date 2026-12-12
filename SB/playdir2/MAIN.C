// Simple Soundblaster routine to write a direct sample
// Uses the PIT to get accurate timing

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

static BYTE SINETABLE[1000];

static double direct_writes_per_second = 26392.1879;

static void generate_sine_table()
{
    for (int i = 0; i < 1000; i++)
    {
        SINETABLE[i] = (sin( (double) TWOPI* i/ 1000))*128 + 128; 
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

BYTE far* read_wav_data(char * filename)
{
    // Note in this routine we use a far pointer to the data
    // The normal c library cannot handle this, so we use the WATCOM routines (_dos_open, _dos_read etc)
    // We use _fmalloc which will search the heap for a segment with a large enough contiguous block
    
    unsigned int bytes_read; 
    int handle;
    
    _dos_open(filename, O_RDONLY, &handle);
    lseek(handle, 40, SEEK_SET);    // Skip to audio length (offset 40 bytes )
    
    unsigned long audio_length_bytes;
    _dos_read(handle, &audio_length_bytes,  4, &bytes_read);

    // Now we know how much data there is we can allocate memory
    BYTE far *buffer = _fmalloc(audio_length_bytes);    // Note this could fail, should probaby be more careful with the error handling here
    // And then read the rest of the data, it starts immediately after the length
    _dos_read(handle, buffer,  audio_length_bytes, &bytes_read);

    _dos_close(handle);
    
    return buffer;
        
}
    
bool read_wav_header(char* filename, unsigned long* audio_length_samples, unsigned long* sample_rate_hz)
{
/*
    * Basic PCM WAV header (44 bytes):
    *
    * Offset  Size  Description
    * ------  ----  ---------------------------------------------
    *   0       4   "RIFF"
    *   4       4   File size minus 8
    *   8       4   "WAVE"
    *  12       4   "fmt " (includes trailing space)
    *  16       4   Format chunk size (16 for basic PCM)
    *  20       2   Audio format (1 = integer PCM)
    *  22       2   Channels (1 = mono, 2 = stereo)
    *  24       4   Sample rate in Hz
    *  28       4   Byte rate (sample rate * block alignment)
    *  32       2   Block alignment (channels * bits per sample / 8)
    *  34       2   Bits per sample
    *  36       4   "data"
    *  40       4   Audio data size in bytes
    *  44       ... Audio samples
    *
    * All offsets and sizes are in bytes; numbers are little-endian.
    * 8-bit PCM samples are unsigned; 16-bit PCM samples are signed.
    * Extra chunks can change offsets: 44 bytes is not guaranteed.
    */

    FILE* f = fopen(filename, "rb");

    // Sample rate
    fseek(f, 24, SEEK_SET );    // seek to start of sample rate (24 bytes into the file)
    fread(sample_rate_hz, 4, 1, f);
    
    // Audio size bytes
    fseek(f, 40, SEEK_SET );    // seek to start of audio data size (40 bytes into the file)
    fread(audio_length_samples, 4, 1, f);

    fclose(f);

    return true;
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

void wait_for_count_increment()
{
    volatile unsigned long far *timer_count = (unsigned long far *)MK_FP(0x040, 0x6C); //BIOS timer tick counter
    unsigned long initial_value = *timer_count;
    
    // Loop until the value changes. 
    // This will likely be a shorter wait the first iteration, but we will just wait once before starting

    while (true)
        if (*timer_count != initial_value)
            break;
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

void sb_play_mono_direct(uint base_address, BYTE far* wave, uint samples)
{
    wait_for_count_increment(); // The first wait is likely to be shorter, so just wait before starting
    
    for (unsigned long i = 0; i < samples; i++)
    {
        BYTE sample = wave[i];
        play_direct_mode(base_address, sample);
        wait_for_count_increment();
    }
}


bool sb_init(uint *base_address)
{
    parse_blaster(base_address);
    reset(*base_address);
    return detect_with_retries(*base_address);
}

bool sb_play_wave(uint base_address, char* filename)
{
    unsigned long audio_length_samples, sample_rate_hz;

    read_wav_header(filename, &audio_length_samples, &sample_rate_hz);

    printf("Sample rate %lu [Hz]\n", sample_rate_hz);
    printf("File length %lu [samples]\n", audio_length_samples);
    
    BYTE far* wave = read_wav_data(filename);
    setup_pit(sample_rate_hz);    // The rate of the "kingsv.wav" is 4000 Samples/s, but this is read out of the .wav
    sb_play_mono_direct(base_address, wave, audio_length_samples);

    free(wave);

}

bool sb_play_sine(uint base_address, float frequency, float duration_s)
{
    // generate_sine_table();
}

int main() 
{
    uint base_address;
    if (sb_init(&base_address))
        sb_play_wave(base_address, "kingsv.wav");
    else 
        printf("Soundblaster not detected");
}
