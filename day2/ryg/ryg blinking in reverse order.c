
#include "halo.h"

#define GPIO_DIR    0x100C0000
#define RED_LED     0x10080004
#define YELLOW_LED  0x10080008
#define GREEN_LED   0x10080010

/* Function to turn OFF all LEDs */
void all_off(void)
{
    WRITE_REGISTER(RED_LED, 0);
    WRITE_REGISTER(YELLOW_LED, 0);
    WRITE_REGISTER(GREEN_LED, 0);
}

int fw_main(void)
{
    /* Configure GPIO pins as outputs */
    WRITE_REGISTER(GPIO_DIR, 0x07);

    /* Initial state: All LEDs OFF */
    all_off();
    delay_us(2000);

    while (1)
    {
        
         /* GREEN LED ON */
        all_off();
        WRITE_REGISTER(GREEN_LED, 1);
        delay_us(500);


         /* YELLOW LED ON */
        all_off();
        WRITE_REGISTER(YELLOW_LED, 1);
        delay_us(500);


        /* RED LED ON */
        all_off();
        WRITE_REGISTER(RED_LED, 1);
        delay_us(500);

       
       
        /* ALL LEDs OFF */
        all_off();
        delay_us(2000);
    }

    return 0;
}
