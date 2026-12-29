// Fairly advanced Soundblaster routine to play back a 16-bit stereo wave file from memory using DMA playback
// Now we also move to 16-bit, high-rate stero playback
// Note the file is 6 s long, and this is actually too big to store in normal RAM in real mode, 
// so for this example we will just truncate and not play the whole thing
// The next example will attempt to stream directly off disk so there should be no file size limitation 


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

#define PIC0_MASK_REG 0x21

// Sound Blaster DSP I/O port offsets
#define DSP_RESET 0x6
#define DSP_READ 0xA
#define DSP_WRITE 0xC
#define DSP_WRITE_STATUS 0xC
#define DSP_READ_STATUS 0xE
#define DSP_8_BIT_INTERRUPT_STATUS 0xE
#define DSP_16_BIT_INTERRUPT_STATUS 0xF

// Sound Blaster DSP commands.
#define DSP_PLAY_DIRECT 0x10
#define DSP_DMA_DAC 0x14
#define DSP_DIRECT_ADC 0x20
#define DSP_DIRECT_ADC 0x20
#define DSP_SET_TIME_CONSTANT 0x40
#define DSP_SET_OUTPUT_SAMPLE_RATE 0x41
#define DSP_SET_16BIT_DMA_MODE 0xB6
#define DSP_HALT_DMA 0xD0
#define DSP_ENABLE_SPEAKER 0xD1
#define DSP_DISABLE_SPEAKER 0xD3
#define DSP_EXIT_8BIT_AUTO_DMA 0xDA

// Macros return upper or lower byte of a word.
#define HIGH(val) ((val) >> 8)
#define LOW(val) ((val) & 0xFF)

// Macros calculate the linear address and page of a far pointer.
#define LINEAR_ADDRESS(val) (((unsigned long)FP_SEG(val) << 4) + (unsigned long)FP_OFF(val))


// DMA controller registers and register bits.
// Note these are for the 16-bit DMA channels, so different from the previous example
#define DMA_MASK 0xD4
#define DMA_MASK_SET 0x04
#define DMA_MASK_CLEAR 0x00
#define DMA_MODE 0xD6
#define DMA_MODE_READ 0x08
#define DMA_MODE_WRITE 0x04
#define DMA_MODE_SINGLE 0x40
#define DMA_MODE_AUTO 0x10
#define DMA_MODE_ 0x10

#define DMA_CLEAR 0xD8

volatile bool ping_pong = true;
volatile uint dma_chunks_written = 2; // The DMA buffer gets prepopulated with the first two chunks before we even start
volatile BYTE far * dma_fill_pos;
volatile BYTE huge * next_read_position;

BYTE huge * wave_data;  // Note here we are using a huge, as we need to go longer than a U16 can hold
BYTE far * dma_buffer;
#define DMA_BLOCK_LENGTH (4410U*2U*2U)    // In this example this is 100 ms worth of audio data (44.1 kHz sample rate in the wave file)
                                    // x2x2 because its 2 bytes per sample and stereo
#define DMA_BUFFER_LENGTH (DMA_BLOCK_LENGTH * 2)    // The DMA buffer contains two blocks


// The base address has to be global so the ISR can acknowledge the interrupt
// So then we might as well make the others global too and have a simpler API
unsigned int base_address;   // Needed by the ISR to acknowledge the interrupt
BYTE irq;
BYTE dma;   // Note this is now the 16-bit DMA channel!

static int parse_blaster()
{
    char *blaster = getenv("BLASTER");
    printf("BLASTER: %s\n", blaster);

    char *address_start = strpbrk(blaster, "A");
    base_address = strtol(address_start + 1, NULL, 16);
    printf("Base address: 0x%x\n", base_address);

    char *interrupt_start = strpbrk(blaster, "I");
    irq = strtol(interrupt_start + 1, NULL, 16);
    printf("Interrupt: %d\n", irq);

    char *dma_start = strpbrk(blaster, "H");        // Note this is now the 16-bit DMA (H)
    dma = strtol(dma_start + 1, NULL, 16);
    printf("DMA: %d\n", dma);


    if (0x220 <= base_address )
        return 0;
    else
        return 1;

}

static void wait_for_ready_for_command()
{
    uint write_buffer_status_address = base_address + DSP_WRITE;
    
    bool ready = false;
    while (!ready)
    {
        uint status = inp(write_buffer_status_address);
        ready = !(status & 0x80);   // Wait for status bit to be cleared
    }
}

void wait_for_ready_for_read()
{
    uint read_buffer_status_address = base_address + DSP_READ_STATUS;
    
    bool ready = false;
    while (!ready)
    {
        uint status = inp(read_buffer_status_address);
        ready = (status & 0x80);   // Wait for status bit to be set
    } 
}

static void dsp_write(BYTE data)
{
    wait_for_ready_for_command();
    outp(base_address + DSP_WRITE, data);    // 0x0C is write register
}

static BYTE dsp_read()
{
    wait_for_ready_for_read();
    return inp(base_address + DSP_READ);
}

void play_direct_mode(BYTE sample)
{
    dsp_write(DSP_PLAY_DIRECT);  // Command 0x10 is 8-bit direct mode single byte digitized sound output
    dsp_write(sample);
}

void reset()
{
    outp(base_address + DSP_RESET, 1);  // Write 1 to DSP reset port (2x6h)
    delay(1);   // DSP might take several hundred us to initialise
    outp(base_address + DSP_RESET, 0);  // Clear the DSP reset

}

bool detect_hardware()
{
    BYTE status = inp(base_address + DSP_READ_STATUS); // 2xEh is read buffer status
    
    if (status & 0x80) // Check top bit
    {
        BYTE data = inp(base_address + DSP_READ); // 2xAh is read data port
        // printf("Data: %0x\n", data);
        
        if (data == 0xAA)
        {
            return true;
        }
    }

    return false;

}

bool detect_with_retries()
{
    int retries = 0;
    bool detected = false;
    while (!detected)
    {
        delay(1);
        detected = detect_hardware();
        
        if (retries++ > 100)
            return false;
    }

    return true;
}

bool check_file(char * filename)
{
    // Idea is to open the wave file and loop through the data portion a byte at a time and compare to the copy we already have in memory
    
    unsigned int bytes_read; 
    int handle;
    
    _dos_open(filename, O_RDONLY, &handle);
    lseek(handle, 44, SEEK_SET);    // Skip to audio length (offset 40 bytes )
    
    // Determined experimentally. We can halloc a max of about 500000,
    unsigned long audio_length_bytes = 400000;
    
    BYTE * sample_byte;

    unsigned long num_errors = 0;
    for (unsigned long i=0; i < audio_length_bytes; i++)
    {
        _dos_read(handle, sample_byte ,  1, &bytes_read);  // Everything 
        BYTE memory_byte = wave_data[i];

        if (*sample_byte != memory_byte)
        {
            printf("Bytes read: %u\n", bytes_read);
            printf("i: %lu File %02x memory %02x\n",i,  *sample_byte, memory_byte);
            num_errors++;
            break;
        }
    }

    printf("Check finished. Errors found: %lu\n", num_errors);



    _dos_close(handle);

    return num_errors == 0;
    
        
}

// Allocate a block of memory that doesn't cross a DMA page boundary.
void far *far_malloc_single_dma_page(unsigned long nbytes)
{
        void far *start = NULL;
        void far *temp = NULL;
        void far *start_big_enough = NULL;

        unsigned long linear_address;
        unsigned int offset;

        // Allocate a single byte to find out where the next available memory is being allocated.
        start = _fmalloc(1);
        if (start == NULL) {
                return NULL;
        }

        linear_address = LINEAR_ADDRESS(start);
        
        offset = linear_address & 0xFFFF;

        // printf("Requested length %ld\n", nbytes);
        // printf("Linear address 0x%lx\n", LINEAR_ADDRESS(start));
        // printf("Offset 0x%x\n", offset);
       
        // If we wouldn't have enough room for the buffer in the current
        // page, allocate a temporary buffer to fill up that space, so
        // that our real buffer will start at the beginning of the next
        // page. 
        
        signed long space_remaining_in_page = 0xFFFF - ((signed long)offset);

        if (nbytes > space_remaining_in_page)
        {
                // printf("Not enough space! Asked for %lu, only have %li left in this page\n", nbytes, space_remaining_in_page);
                uint fill_size = 0xFFFF - offset + 1;
                // printf("Temp buffer: %d bytes\n", fill_size);
                temp = _fmalloc(fill_size);  // Allocate the temp buffer, big enough to take it over the page boundary
                if (temp == NULL)
                {
                    printf("far_malloc_page: Could not allocate temp buffer\n");    
                    return NULL;
                }
        }
        else {
                // printf("Enough space! Asked for %lu, have %li left in this page\n", nbytes, space_remaining_in_page);

        }

        // Allocate the real buffer. Note this does not actually guarantee there is enough space
        // But it gives us a fighting chance, and is good enough for this throwaway code

        start_big_enough = _fmalloc(nbytes);
        printf("new buffer Linear Address: 0x%lx\n", LINEAR_ADDRESS(start_big_enough));

        // Don't need the temporary buffers anymore. 
        _ffree(start);

        if (temp != NULL) {
            _ffree(temp);
        }

        return start_big_enough;
}

BYTE huge* read_wav_data(char * filename)
{
    // Note in this routine we use a far pointer to the data
    // The normal c library cannot handle this, so we use the WATCOM routines (_dos_open, _dos_read etc)
    // We use _fmalloc which will search the heap for a segment with a large enough contiguous block
    
    
    
    unsigned int bytes_read; 
    int handle;
    
    _dos_open(filename, O_RDONLY, &handle);
    lseek(handle, 44, SEEK_SET);    // Skip to audio length (offset 40 bytes )
    
    // Determined experimentally. We can halloc a max of about 500000,
    unsigned long audio_length_bytes = 500000;
    
    BYTE huge *buffer = halloc(audio_length_bytes, 1);    // Note this could fail, should probaby be more careful with the error handling here
    
    if (buffer == NULL)
    printf("halloc failed!");

    printf("Wave data address halloc at: 0x%lx\n", LINEAR_ADDRESS((BYTE far*) buffer));

    bool finished = false;
    
    unsigned long read_length = 0x10000 - FP_OFF((BYTE far*) buffer);
    uint count = 0;
    
    unsigned long location = 0;
    BYTE far * next_read_position = (BYTE far*) (buffer + location);
    bytes_read = 0;
    
    while (location < 450000)
    {
        
        if (read_length == 0x10000)
        {
            // _dos_read takes a U16 for the length, so we have to do this in two reads
            // printf("Full segment read\n");
            
            next_read_position = (BYTE far*) (buffer + location);
            // printf("1. Reading from: %lu\n", LINEAR_ADDRESS(next_read_position));
            _dos_read(handle, next_read_position ,  0xFFFF, &bytes_read);  // Everything 
            // printf("1. Bytes read %u\n", bytes_read);
            location += bytes_read;

            next_read_position = (BYTE far*) (buffer + location);
            // printf("1. Reading from: %lu\n", LINEAR_ADDRESS(next_read_position));
            _dos_read(handle, next_read_position ,  1, &bytes_read);  // Everything 
            // printf("1. Bytes read %u\n", bytes_read);
            location++;
            
        }
        else 
        {
            // Less than 0x10000, so we can do this in a single read

            printf("2. Reading from: %lu\n", LINEAR_ADDRESS(next_read_position));
            _dos_read(handle, next_read_position ,  read_length, &bytes_read);  // Everything 
            printf("2. Bytes read %u\n", bytes_read);

            location += bytes_read;
        }

        read_length = 0x10000;   //After the first read we should be aligned with the segment boundary, so can do full segment read

        count++;

        finished = count == 7;  // Determined experimentally. We can halloc a max of about 500000, so this is 7 reads of 65536

        
    }
    
    buffer[400000] = 0x56;
    // buffer[35000] = 0x57;
    // printf("256000: %hhx\n", buffer[256000]);
    _dos_close(handle);
    
    return buffer;
        
}
    
bool read_wav_header(char* filename, unsigned long* audio_length_bytes, unsigned long* sample_rate_hz)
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
    fread(audio_length_bytes, 4, 1, f);

    fclose(f);

    printf("Audio length [bytes]: %lu\n", *audio_length_bytes);
    printf("Sample rate [Hz]: %lu\n", *sample_rate_hz);

    return true;
}


bool sb_init()
{
    parse_blaster();
    reset();
    return detect_with_retries();

}

void populate_dma_buffer(unsigned int bytes)
{
    _fmemcpy(dma_buffer, wave_data, bytes);
}

void setup_dma(BYTE far * data, uint buffer_length_words)
{
    // Note this setup is for the 16-bit DMA channels, so is a little bit different to the previous example
    // Pages are now 128 KB
    
    // Mask channel while we are in the process of changing the settings
    // dma -4 maps the overall channel to the channel on this DMA controller
    // i.e. channels 0..3 for the second DMAC 
    outp(DMA_MASK, DMA_MASK_SET | (dma-4));  
                                                            
    // Reset the flip-flop.
    // This means the next transfer will start with the low byte
    outp(DMA_CLEAR, 0);      // Write anything to the DMA_CLEAR port to clear the byte-pointer flip-flop
    
    BYTE mode = DMA_MODE_SINGLE | DMA_MODE_AUTO | DMA_MODE_READ | (dma-4); // Use the channel specified 
    outp(DMA_MODE, mode );   
    
    // The DMA controller needs two pieces of information
    // The page in which the buffer resides (each page is 128 KB and is non-overlapping)
    // Page 0x00:  0x000000–0x01FFFF
    // Page 0x01:  0x020000–0x03FFFF
    // Page 0x02:  0x040000–0x05FFFF
    
    // And secondly the offset within the page.
    // Note this is not (necessarily) the same as the offset in the far pointer,
    // as the segments overlap!
    
    // Start by calculating the linear address of the far pointer
    unsigned long data_linear_addr = LINEAR_ADDRESS(data);

    // Then convert this into an offset
    unsigned int dma_word_offset = (data_linear_addr >> 1) & 0xFFFF;

    // Now send the offset to the correct channel of the DMA controller
    // The offset is the two lower bytes of the physical address
    // outp(DMA_ADDRESS(dma), LOW(data_linear_addr));    // First send channel x offset lower byte
    // outp(DMA_ADDRESS(dma), HIGH(data_linear_addr));   // Then second channel x offset upper byte
    outp(0xC4, LOW(dma_word_offset));    // First send channel x offset lower byte
    outp(0xC4, HIGH(dma_word_offset));   // Then second channel x offset upper byte
    
    
    // The register mapping for channel to page address register is a bit weird, there is no pattern
    // For now just handling the cases of DMA = 1 and 3 
    BYTE dma_page_address_register = 0x8B;  // Default for Channel 5
    
    // Then send the page to channel's page register
    BYTE page = LOW( (data_linear_addr >> 16) & 0xFE);  // The page is bits 16--23 of the physical address, but it is words so the lower bit is always clear
    outp(dma_page_address_register, page);
    
    // Now send the length. Note the DMA convention is that we send the length -1
    // Because the value in the register is the number of transfers remaining
    // AFTER the first one
    // outp(DMA_LENGTH(dma), LOW(count - 1));    // Send the lower byte of the count
    // outp(DMA_LENGTH(dma), HIGH(count - 1));    // Send the upper byte of the count
    outp(0xC6, LOW(buffer_length_words - 1));    // Send the lower byte of the count
    outp(0xC6, HIGH(buffer_length_words - 1));    // Send the upper byte of the count
    
    outp(DMA_MASK, dma-4); // Enable the specified
    
}

// This is used with the 16-bit DMA transfer
void sb_set_sample_rate(uint sample_rate_hz)
{
    dsp_write(DSP_SET_OUTPUT_SAMPLE_RATE);    // Note this is different to 8 bit! 
    
    dsp_write(HIGH(sample_rate_hz));  // High byte sent first
    dsp_write(LOW(sample_rate_hz));  // Then the low byte is sent
}

// This is used with the 8-bit DMA transfer
void sb_set_time_constant(uint sample_rate_hz)
{
    dsp_write(DSP_SET_TIME_CONSTANT);    // Command 0x40 is Set digitized sound transfer Time Constant
    
    // Time Constant is the sampling rate representation used by the DSP. It is calculated as:
    // Time Constant = 65536 - (256 000 000/(channels * sampling rate))
    uint time_constant = 65536 - (unsigned long) (256000000/(1 * sample_rate_hz));  // Mono, so channels = 1
    
    BYTE upper_byte = HIGH(time_constant);
    
    dsp_write(upper_byte);  // Only the high byte is sent
}

void sb_start_16bit_dma_auto_initialised_playback(uint block_size)
{
    dsp_write(DSP_ENABLE_SPEAKER);    // Turn on the speaker
    
    dsp_write(DSP_SET_16BIT_DMA_MODE); 
    
    BYTE mode = 0x30;   // 16-bit stereo signed PCM
    dsp_write(mode);    //0x48 = DSP block transfer size
    
    // Now send the chunk size. Note the DMA convention is that we send the count -1
    // Because the value in the register is the number of transfers remaining
    // AFTER the first one
    
    // According to the 


    dsp_write(LOW(block_size-1)); // Length-1 low byte
    dsp_write(HIGH(block_size-1)); // Length-1 high byte
    
}

void sb_start_8bit_dma_auto_initialised_playback(uint block_size)
{
    dsp_write(0xD1);    // Turn on the speaker
    
    dsp_write(0x48);    //0x48 = DSP block transfer size
    
    // Now send the block size. Note the DMA convention is that we send the count -1
    // Because the value in the register is the number of transfers remaining
    // AFTER the first one
    
    dsp_write(LOW(block_size-1)); // Length-1 low byte
    dsp_write(HIGH(block_size-1)); // Length-1 high byte
    
    dsp_write(0x1C);    //0x14 = 8-bit PCM output
    
}




void __interrupt __far sb_read (void)
{
    // The basic idea is that we have a buffer twice the size of the DMA blocks
    // When a block has finished this interrup will fire off
    // Then we can update the half of the buffer that was just played out (while the DMA is current playing out the next block)
    // ping pong starts true
    // Initially the buffer had both halves populated
    
    inp(base_address + DSP_16_BIT_INTERRUPT_STATUS);  // Perform a read of the 16-bit interrupt status port to acknowledge the interrupt
    
    BYTE far * fill_start;
    if (ping_pong)
    {
        // lower half has just finished, so now refill that portion (i.e. start from the beginning)
        fill_start = dma_buffer;
    }
    else
    {
        // top half just finished, so fill that instead (i.e. start to fill from the middle onwards)
        fill_start = dma_buffer + DMA_BLOCK_LENGTH;
    }
    
    dma_fill_pos = fill_start;
    
    next_read_position = (wave_data + (unsigned long)dma_chunks_written*DMA_BLOCK_LENGTH);

    unsigned long offset = FP_OFF((BYTE far *)next_read_position);
    unsigned long new_end_offset = offset + DMA_BLOCK_LENGTH;

    // Check if we are about to try copy across a segment
    if (new_end_offset > 0xFFFF){
        // Have to split the copy in two as we cross the segment boundary
        
        uint upper_segment_bytes = new_end_offset - 0xFFFF -1 ;
        uint lower_segment_bytes = 0xFFFF - offset +1;
        
        // First copy the portion that is in the current segment
        _fmemcpy(fill_start,  (BYTE far *)next_read_position,  lower_segment_bytes);    // Casting to BYTE far * is safe here as we are sure no boundary is crossed

        next_read_position += lower_segment_bytes;
        // Then copy the bit that has gone into the next segment
        _fmemcpy(fill_start+lower_segment_bytes,  (BYTE far *)next_read_position, upper_segment_bytes );    // Casting to BYTE far * is safe here as we are sure no boundary is crossed

    }
    else 
    {
        // Boundary is not crossed, copy the whole thing
        _fmemcpy(fill_start,  (BYTE far *)next_read_position, DMA_BLOCK_LENGTH);    // Casting to BYTE far * is safe here as we are sure no boundary is crossed
    
    }

    dma_chunks_written++;
    
    ping_pong = !ping_pong;
    
    // Send the End Of Interrupt command to signal we are done with the ISR
    // Port 0x20 is the Master Programmable Interrupt Controller, the value 0x20 is the non-specific End Of Interrupt (EOI) 
    outp(0x20, 0x20); 
}

void setup_isr()
{
    // Nothing to actually do in this example as we will only have 1 chunk of data
    // Normally this would be used to update the DMA controller to point to the next chunk
    
    // The IRQ entries in the vector table start at 0x08
    // 0x08 = IRQ 0 (timer)
    // 0x09 = IRQ 1 (keyboard)
    // etc
    // 0x0F = IRQ 7 (typical for the SB)
    
    BYTE IntVectorNum, IRQMaskNew;
    
    unsigned short IRQMaskSave0 = inp(PIC0_MASK_REG); 
    
    // Set new IRQ mask for IRQs 0 to 7.
    IRQMaskNew = ~(((BYTE) 0x0001) << irq);
    
    outp(PIC0_MASK_REG, IRQMaskSave0 & IRQMaskNew);
    
    _dos_setvect(irq + 8, sb_read);      // Set our new ISR   
}

void sb_play_wav_using_dma(char *filename)
{
    unsigned long audio_length_bytes, sample_rate_hz;
    
    read_wav_header(filename, &audio_length_bytes, &sample_rate_hz);
    
    wave_data = read_wav_data(filename);
    if (check_file(filename) == false)
    {
        return;
    }
        
    dma_buffer = far_malloc_single_dma_page(DMA_BUFFER_LENGTH);  // Enough to hold two blocks
    printf("DMA buffer start address (absolute): %Fp\n", (void huge *) dma_buffer);

    setup_isr();

    setup_dma(dma_buffer, DMA_BUFFER_LENGTH/2);    // The whole buffer, but specified as words

    populate_dma_buffer(DMA_BUFFER_LENGTH);  // The whole buffer
    
    sb_set_sample_rate(sample_rate_hz);

    sb_start_16bit_dma_auto_initialised_playback(DMA_BUFFER_LENGTH/4); // We want an interrupt every chunk 
    
    // sb_set_time_constant(sample_rate_hz);
    // sb_start_8bit_dma_auto_initialised_playback(DMA_CHUNK_LENGTH);

  
    // The DMA continues forever, so we need some way of tracking when playback is done
    // We already count the chunks in the ISR, so we can just use this knowledge and stop when the total number of chunks has been reached
    uint total_blocks_to_play =   audio_length_bytes /  DMA_BLOCK_LENGTH;  
    
    // Loop until playback is finished
    while (dma_chunks_written <= 30)
    {
        delay(100);
        printf("Ping-pong: %b Number of chunks: %d DMA fill pos: 0x%lx\n", ping_pong, dma_chunks_written, LINEAR_ADDRESS(dma_fill_pos) );
        printf("Wave read pos: %lu\n", LINEAR_ADDRESS(next_read_position) );
        
        if (_kbhit())
        break;
    }

    reset();    // Stopping 16-bit mode is done a bit differently
    printf("Playback finished.");

    // Cleanup buffers
    hfree(wave_data);
    _ffree(dma_buffer);
    }

int main() 
{
    
    
    uint base_address;
    BYTE irq, dma;
    
    // char* filename = "kingsv.wav";
    char* filename = "bachharp.wav";
    
    if (sb_init())
        sb_play_wav_using_dma(filename);
    else 
        printf("Soundblaster not detected");
}
