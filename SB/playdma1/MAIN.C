// Simple Soundblaster routine to play a sin wave using direct sample write
// Uses the PIT to get accurate timing
// Two methods are implemented, one doing the sin calculation for every sample and the other using a premade sine table

#include <DOS.H>
#include <dos.h>
#include <conio.h>
#include <i86.h>
#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <STDBOOL.H>
#include <string.h>
#include <fcntl.h>
#include <MALLOC.H>

typedef unsigned char BYTE;
typedef unsigned int uint;

static int parse_blaster(uint *base_address, BYTE* irq, BYTE* dma)
{
    char *blaster = getenv("BLASTER");
    printf("BLASTER: %s\n", blaster);

    char *address_start = strpbrk(blaster, "A");
    *base_address = strtol(address_start + 1, NULL, 16);
    printf("Base address: 0x%x\n", *base_address);

    char *interrupt_start = strpbrk(blaster, "I");
    *irq = strtol(interrupt_start + 1, NULL, 16);
    printf("Interrupt: %d\n", *irq);

    char *dma_start = strpbrk(blaster, "D");
    *dma = strtol(dma_start + 1, NULL, 16);
    printf("DMA: %d\n", *dma);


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


bool sb_init(uint *base_address, BYTE* irq, BYTE* dma)
{
    parse_blaster(base_address, irq, dma);
    reset(*base_address);
    return detect_with_retries(*base_address);
}

void __interrupt __far sb_read (void)
{
    printf("Got interrupt");
    
    // Send the End Of Interrupt command to signal we are done with the ISR
    // Port 0x20 is the Master Programmable Interrupt Controller, the value 0x20 is the non-specific End Of Interrupt (EOI) 
    outp(0x20, 0x20); 
}

void setup_isr(BYTE irq)
{
    // Nothing to actually do in this example as we will only have 1 chunk of data
    // Normally this would be used to update the DMA controller to point to the next chunk
    
    // The IRQ entries in the vector table start at 0x08
    // 0x08 = IRQ 0 (timer)
    // 0x09 = IRQ 1 (keyboard)
    // etc
    // 0x0F = IRQ 7 (typical for the SB)
    _dos_setvect(irq + 8, sb_read);      // Set our new ISR   
}

void setup_dma(BYTE dma_channel, BYTE far * data, uint count)
{
    
    
    outp(0x0A, 0x05);   // Mask channel 1 while we are in the process of changing the settings
    
    outp(0x0C, 0);      //Clear the byte-pointer flip-flop (not really sure what this does yet!)
    
    // The DMA controller needs two pieces of information
    // The page in which the buffer resides (each page is 64 Kb and is non-overlapping)
    // Page 0x00:  0x000000–0x00FFFF
    // Page 0x01:  0x010000–0x01FFFF
    // Page 0x02:  0x020000–0x02FFFF
    
    // And secondly the offset within the page.
    // Note this is not (necessarily) the same as the offset in the far pointer,
    // as the segments overlap!
    
    // Start by calculating the physical address of the far pointer
    unsigned long data_physical_addr = ((unsigned long)FP_SEG(data) << 4) + FP_OFF(data);
    printf("Physical address: 0x%lX\n", data_physical_addr );

    uint dma_offset = data_physical_addr & 0xFFFF;  // The lower two bytes are the offset
    BYTE page = (data_physical_addr >> 16) & 0xFF;  // The page is bits 16--23 of the physical address

    // Now send these to the correct channel of the DMA controller
    // Start with the offset, 0x02 is the base address register of channel 1
    BYTE dma_start_address_register = 0x02 * dma_channel;
    outp(dma_start_address_register, dma_offset &0xFF);           // Channel x Lower byte first
    outp(dma_start_address_register, (dma_offset >> 8) &0xFF);   // Channel x Upper byte first

    // The register mapping for channel to page address register is a bit weird, there is no pattern
    // For now just handling the cases of DMA = 1 and 3 
    BYTE dma_page_address_register = 0x83;  // Default for Channel 1
    if (dma_channel == 3)
    {
        dma_page_address_register = 0x82;
    }

    // Then send the page to channel's page register
    outp(dma_page_address_register, (data_physical_addr >> 16) & 0xFF );

    outp(0x0C, 0);      //Clear the byte-pointer flip-flop again (not really sure what this does yet!)

    // Now send the count -1
    BYTE dma_count_address_register = 0x02 * dma_channel + 1;
    outp(dma_count_address_register, (count - 1) & 0xFF );    // Send the lower byte of the count
    outp(dma_count_address_register, ((count - 1) >> 8) & 0xFF );    // Send the upper byte of the count

    // Now setup the mode
    // Memory --> Device (write), single transfer
    // 0x45 = 1000101
    //       76543210
    // lowest 2 bits are the channel (0b01 --> channel 1)  
    // next two bits are transfer type: 0b01 --> periph is reading from memory  
    // Bit 4 is auto
    // Bit 5 is DOWN which automatically reverses the memory order
    // Bit 7, 6 is MODE set to 0b01 for single DMA transfer
    
    BYTE mode = 0x44 | dma_channel; // Use the channel specified 
    outp(0x0B, 0x44 );   

    outp(0x0A, dma_channel); // Enable the specified

}

void sb_set_sample_rate(uint base_address, uint sample_rate_hz)
{
    outp(base_address + 0x0C, 0x40);    //
    
    // Time Constant = 65536 - (256 000 000/(channels * sampling rate))
    uint time_constant = 65536 - (unsigned long) (256000000/(1 * sample_rate_hz));  // Mono, so channels = 1
    outp(base_address + 0x0C, (time_constant >> 8)&0xFF);  // Only the high byte is sent
}

void sb_start_dma_playback(uint base_address, uint length)
{
    outp(base_address + 0x0C, 0x14);    //0x14 = 8-bit PCM output
    outp(base_address + 0x0C, length&0xFF); // Length low byte
    outp(base_address + 0x0C, (length >>8) &0xFF); // Length high byte
}


void sb_play_wav_using_dma(uint base_address, BYTE irq, BYTE dma, char *filename)
{
    uint sampling_frequency = 8000;
    printf("Playing using DMA\n");

    unsigned long audio_length_samples, sample_rate_hz;

    read_wav_header(filename, &audio_length_samples, &sample_rate_hz);

    BYTE* far wave_data = read_wav_data(filename);

    setup_isr(irq);
    setup_dma(dma, wave_data, audio_length_samples);
    sb_set_sample_rate(base_address, sample_rate_hz);
    sb_start_dma_playback(base_address, audio_length_samples);

    delay(2000);

    _ffree(wave_data);  // wave_data is a far pointer, so cannot just free it with free()
}




int main() 
{
    uint base_address;
    BYTE irq, dma;

    char* filename = "kingsv.wav";

    if (sb_init(&base_address, &irq, &dma))
        sb_play_wav_using_dma(base_address, irq, dma, filename);
    else 
        printf("Soundblaster not detected");
}
