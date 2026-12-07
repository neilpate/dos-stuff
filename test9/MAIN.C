// More complicated soundblaster example
// Playing digital music
#include <dos.h>
#include <conio.h>
#include <i86.h>
#include <stdio.h>
#include <stdlib.h>
#include <STDBOOL.H>
#include <string.h>

typedef unsigned char BYTE;
typedef unsigned int uint;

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

static void wait_for_ready_for_read(uint base_address)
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

void sb_get_version(uint base_address, BYTE* major, BYTE* minor)
{
    
    dsp_write(base_address,0xE1); // 0xE1 is read DSP version command

    wait_for_ready_for_read(base_address);
    *major = inp(base_address + 0x0A);
    wait_for_ready_for_read(base_address);
    *minor = inp(base_address + 0x0A);
}

void sb_get_copyright(uint base_address, char message[])
{
    
    dsp_write(base_address,0xE3); // 0xE3 is read DSP copyright string command, only available on >= SB16

    // We know the Creative Labs string will be 44 characters and have been sure to size message accordingly
    // This is not robust code though!

    for (int i = 0; i < 44; i++){
        wait_for_ready_for_read(base_address);
        message[i] = inp(base_address + 0x0A);;
    }
    message[44] = '\0'; // Append the null byte to terminate the string 
}

void sb_enable_diagnostic_sine_generator(uint base_address)
{
    // This does not seem to be implemented in DOSBOX-x
    
    dsp_write(base_address, 0xF0);
}

int main() {

    uint base_address;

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
        printf("DSP version: %d.%d\n", major, minor);

        char message[45];
        sb_get_copyright(base_address, message);
        printf("Copyright: %s\n", message);

        sb_enable_diagnostic_sine_generator(base_address);
        getch();

    }
    else
        printf("Soundblaster not detected");
}