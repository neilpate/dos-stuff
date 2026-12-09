// Simple mouse handling

#include <DOS.H>
#include <STDBOOL.H>
#include <i86.h>
#include <stdio.h>
#include <BIOS.h>
#include <conio.h>

typedef unsigned char BYTE;
typedef unsigned int uint;


struct mouse_state 
{
    bool changed;
    bool left_button_pressed;
    int x_pos;
    int y_pos;
    
};

volatile struct mouse_state mouse_state;

#pragma aux mouse_event_callback parm [ax] [bx] [cx] [dx]
// This pragma is a special compiler directive to cause the AX, BX, CX and DX registers to be "passed in" to the callback
// We have to do this as inside the callback there is no guarantee that those registers would not have already been overwritten

void __loadds __far mouse_event_callback (uint event, uint buttons, uint x, uint y)
{
    // AX contains a bit mask identifying which event has occurred (it is encoded in the same format as described for CX, above).
    // bit 0 = mouse movement           (01H)
    // bit 1 = left button pressed      (02H)
    // bit 2 = left button released     (04H)
    // bit 3 = right button pressed     (08H)
    // bit 4 = right button released    (10H)
    // bit 5 = center button pressed    (20H)
    // bit 6 = center button released   (40H)

    // BX contains the mouse button status:
    //     bit 0 = left button    (BX & 1) == 1
    //     bit 1 = right button   (BX & 2) == 2
    //     bit 2 = center button  (BX & 4) == 4

    // CX horizontal position (in text mode, divide by 8 for character clm)
    // DX vertical position (in text mode, divide by 8 for character line)

    // SI distance of last horizontal motion (mickeys: <0=left; >0=right)
    // DI distance of last vertical motion (mickeys: <0=upward, >0=down)

    
    if ((event & 0x01) == 1)    // Mouse move
    {
        mouse_state.x_pos = x;
        mouse_state.y_pos = y;
    }
    
    if ((event & 0x02) == 2)    // Left button pressed
        mouse_state.left_button_pressed = true;

    if ((event & 0x04) == 4)    // Left buton released
        mouse_state.left_button_pressed = false;

mouse_state.changed = true;

return;
}

void set_event_handler(void _far *mouse_event_callback)
{
    union REGS r;
    struct SREGS s;
    
    uint function = 0x000C; // Set mouse event handler 
    
    r.x.ax = function;  
    
    uint event_mask = 0x01 | 0x02 | 0x04;  // Movement and left button pressed/released
    // bit 0 = mouse movement           (CX | 01H)
    // bit 1 = left button pressed      (CX | 02H)
    // bit 2 = left button released     (CX | 04H)
    // bit 3 = right button pressed     (CX | 08H)
    // bit 4 = right button released    (CX | 10H)
    // bit 5 = center button pressed    (CX | 20H)
    // bit 6 = center button released   (CX | 40H)
    
    r.x.cx = event_mask;

    r.x.dx = FP_OFF(mouse_event_callback);
    s.es = FP_SEG(mouse_event_callback);
    
    int86x(0x33, &r, &r, &s);    // 0x33 = mouse functions

    // Return nothing

}

bool check_for_mouse_driver()
{
    union REGS r;
    
    uint function = 0x0000; // query installed state 
    
    r.x.ax = function;  
    
    int86(0x33, &r, &r);    // 0x33 = mouse functions

    // If mouse driver is installed should return 0xFFFF in AX
    // and number of buttons in BX

    bool mouse_driver_installed = r.x.ax == 0xFFFF;
    int num_buttons = r.x.bx;

    printf("AX: %x\n", r.x.ax );
    printf("BX: %x\n", r.x.bx );

    return mouse_driver_installed;
}

void show_cursor()
{
    union REGS r;
    
    uint function = 0x0001; // Show mouse pointer 
    
    r.x.ax = function;  
    
    int86(0x33, &r, &r);    // 0x33 = mouse functions

    // Returns nothing
}

int main()
{
    if (!check_for_mouse_driver())
        return -1;

    set_event_handler(mouse_event_callback);
    // show_cursor();

    printf("Press q to quit\n");

    bool should_continue = true;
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
            if (mouse_state.changed)
            {
                
                // Introduce a critical section while we take a copy of the mouse state, so we are
                // guaranteed to have an atomic update
                _disable();
                struct mouse_state snapshot;
                snapshot = mouse_state;     // This copy operation cannot be interrupted as interrupts are disabled
                mouse_state.changed = false;
                _enable();
                
                printf("Mouse down: %d\n", snapshot.left_button_pressed);
                printf("Mouse x: %d\n", snapshot.x_pos);
                printf("Mouse y: %d\n", snapshot.y_pos);

            }
        }
    }

    check_for_mouse_driver();   // This also resets things, cleaning up so our event will not fire anymore

}

