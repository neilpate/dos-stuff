// Simple VGA graphics primitives

#include <conio.h>
#include <dos.h>
#include <memory.h>
#include <stdio.h>

typedef unsigned int uint;
typedef unsigned char BYTE; 

const uint MAX_X = 320;
const uint MAX_Y = 200;

void print_far_pointer(void __far * address)
{
    printf("Address: %04x:%04x\n", FP_SEG(address), FP_OFF(address));    
}

void set_video_mode(BYTE mode)
{
    union REGS r;
    
    BYTE function = 0x00; // set video mode 
    
    r.h.ah = function;
    r.h.al = mode;  // e.g. 1 = 40x25 text
    
    int86(0x10, &r, &r);

}

void draw_horizontal_line(uint x_start, uint y, uint x_end, BYTE palette_index, unsigned char __far * framebuf)
{
    // We need to know the orientation of the line 
    
    if (x_end <= x_start)
    {
        // x_end is < x_start, so we need to swap them for convenience
        uint temp = x_end;
        x_end = x_start;
        x_start = temp;
        
    }
    
    // At this point x_start < x_end

    // framebuf is a far pointer, so we can do simple pointer arithmetic to figure out the start location
    // The compiler deals with all the segment stuff for us
    void __far * start_address =  framebuf +  y * MAX_X + x_start;
    
    // print_far_pointer(start_address);
    
    _fmemset(start_address, palette_index, x_end - x_start + 1);
    
}

void draw_vertical_line(uint x, uint y_start, uint y_end, BYTE palette_index, unsigned char __far * framebuf)
{
    // We need to know the orientation of the line 
    
    if (y_end <= y_start)
    {
        // y_end is < y_start, so we need to swap them for convenience
        uint temp = y_end;
        y_end = y_start;
        y_start = temp;
        
    }
    
    // At this point y_start < y_end
    
    uint pixel_offset = y_start * MAX_X + x;

    int length = y_end - y_start;

    for (int y = y_start; y < y_end; y++)
    {
        // print_far_pointer(start_address);
        uint pixel_address = pixel_offset + y * MAX_X;

        // The compiler knows how to index into a the framebuf far pointer
        framebuf[pixel_address] = palette_index;
    }
    
    
    
}

void draw_angled_line(uint x_start, uint y_start, uint x_end, uint y_end, BYTE palette_index, unsigned char __far * framebuf)
{
    // An implementation of Breseneham's algorithm
    // We have four different quadrants we need to consider

    // TODO, the other three cases

    int dx = x_end - x_start;
        int dy = y_end - y_start;
        int two_times_dy_minus_dx = 2*(dy - dx);
       
        int d = 2*dy - dx;
        int y = y_start;
    
        int y_times_max_x = y * MAX_X;
    
        for (int x = x_start; x < x_end; x++)
        {
            framebuf[y_times_max_x + x] = palette_index;
    
            if (d > 0)
            {
                y++;
                d += two_times_dy_minus_dx;
                y_times_max_x += MAX_X;
            }
            else {
                d += 2*dy;
            }
       }
}

void draw_line(uint x_start, uint y_start, uint x_end, uint y_end, BYTE palette_index, unsigned char __far * framebuf)
{
   
    //  Optimised cases for horizontal and vertical

    if (y_start == y_end)
    {
        // This is likely the hot path for us
        draw_horizontal_line(x_start, y_start, x_end, palette_index, framebuf);
    }
    else 
    {
        if (x_start == x_end)
        {
            draw_vertical_line(x_start, y_start, y_end, palette_index, framebuf);
        }

        // General purpose routine
        draw_angled_line(x_start, y_start, x_end, y_end, palette_index, framebuf);
    }
}


int main() {
    

    unsigned char __far *framebuf = (unsigned char __far *)MK_FP(0xA000, 0); //start of VRAM is mapped to 0xA000:0000 
    
    set_video_mode(0x13);   // 0x13 is VGA mode 320x200 256 colour 
    print_far_pointer(framebuf);
    
    // Angled line, first quadrant
    draw_line(0, 0, 319, 51, 189, framebuf);
    
    // Horizontal line
    draw_line(150, 100, 100, 100, 3, framebuf);
  
    // Vertical line
    draw_line(50, 20, 50, 100, 3, framebuf);
  

    getch();

    // // Back to text mode
    set_video_mode(0x03);   // Back to normal text mode (80x25 colour text)
   
    return 0;
}
