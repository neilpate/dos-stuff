// Adapted from Snark Barker Diagnostic Program, copyright (c) 2020 Eric Schlaepfer.
// Licensed under Creative Commons Attribution-ShareAlike 4.0 International:
// https://creativecommons.org/licenses/by-sa/4.0/
// Adlib is actually quite complicated (for a non-musical person like me)
// I am going to leave this here as an exercise for the reader!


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

// Ad Lib stuff
#define ADLIB_INDEX_DELAY 6
#define ADLIB_WRITE_DELAY 36

// Ad Lib registers
#define ADLIB_STATUS    0x00
#define ADLIB_TEST      0x01
#define ADLIB_TIMER1    0x02
#define ADLIB_TIMER2    0x03
#define ADLIB_CONTROL   0x04
#define ADLIB_CSW       0x08
#define ADLIB_TVSKSR    0x20
#define ADLIB_KSLVOL    0x40
#define ADLIB_AD        0x60
#define ADLIB_SR        0x80
#define ADLIB_FREQ      0xA0
#define ADLIB_KEYBLOCK  0xB0
#define ADLIB_PERC      0xBD
#define ADLIB_OUT       0xC0
#define ADLIB_WAVE      0xE0

// Macros return upper or lower byte of a word.
#define HIGH(val) ((val) >> 8)
#define LOW(val) ((val) & 0xFF)

// Macros calculate the linear address and page of a far pointer.
#define LINEAR_ADDRESS(val) (((unsigned long)FP_SEG(val) << 4) + (unsigned long)FP_OFF(val))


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



bool sb_init()
{
    parse_blaster();
    reset();
    return detect_with_retries();
}

// Ad Lib routines
void adlib_write(int reg, int val)
{
        int i;
        outp(0x388, reg);
        for (i = 0; i < ADLIB_INDEX_DELAY; i++) inp(0x388);
        outp(0x388 + 1, val);
        for (i = 0; i < ADLIB_WRITE_DELAY; i++) inp(0x388);
}

const char op_regs_table[] = {0x20, 0x40, 0x60, 0x80, 0xE0};
const char op_table[] = {0x0, 0x1, 0x2, 0x3, 0x4, 0x5,
                         0x8, 0x9, 0xA, 0xB, 0xC, 0xD,
                         0x10, 0x11, 0x12, 0x13, 0x14, 0x15};
void adlib_op(int op, const char op_reg[5])
{
    for (int i = 0; i < 5; i++) {
            adlib_write(op_regs_table[i] + op_table[op], op_reg[i]);
    }
}

// Turns the key on for a specific channel
void adlib_keyon(int channel, int freq, int am, int on)
{
        int block;
        int reg;
        // Compute register values given this frequency value
        // Compute block number, yes, this is cheesy.
        if (freq < 194) {
                block = 2;
        } else if (freq <= 388) {
                block = 3;
        } else if (freq <= 777) {
                block = 4;
        } else if (freq <= 1554) {
                block = 5;
        } else if (freq <= 3107) {
                block = 6;
        } else if (freq <= 6215) {
                block = 7;
        } else
                block = 8;
        reg = (long)freq * ((long)1 << (20 - block)) / 49716;
                
        adlib_write(ADLIB_FREQ + channel, LOW(reg));
        adlib_write(ADLIB_OUT + channel, 0x30 | (am & 1));
        adlib_write(ADLIB_KEYBLOCK + channel, (on ? 0x20 : 0) | (HIGH(reg) & 0x3) | (block << 2) );
}



void sb_play_voice_using_opl()
{
    printf("Playing using the OPL\n");
    
    const char sine_op[] = {0x21, 0x00, 0xf0, 0x0f, 0x00};

    adlib_write(ADLIB_TEST, 0x20); // Use WSE
    adlib_write(ADLIB_CSW, 0); // No CSW
    adlib_write(ADLIB_PERC, 0); // Melodic mode
    adlib_op(0, sine_op); // Set up operator 0
    adlib_keyon(0, 5000, 1, 1); // 1000Hz for channel 0, AM mode on

    // Loop until playback is finished
    while (true)
    {
        delay(100);

        if (_kbhit())
            break;
    }

    adlib_write(ADLIB_KEYBLOCK + 0, 0);

    reset();    // Stopping 16-bit mode is done a bit differently
    printf("Playback finished.");

  
    }

int main()
{
    if (sb_init())
        sb_play_voice_using_opl();
    else
        printf("Soundblaster not detected");
}
