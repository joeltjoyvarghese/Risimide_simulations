#include "halo.h"
 

#define GPIO0_DIR 0x40000000
#define GPIO0_IN  0x40000004
#define GPIO0_OUT 0x40000008
#define GPIO1_DIR 0x40000400
#define GPIO1_IN  0x40000404
#define GPIO1_OUT 0x40000408

void fw_main(void)
{
    WRITE_REGISTER(GPIO0_DIR, 0xE7);
    WRITE_REGISTER(GPIO1_DIR, 0x1C);

    delay_us(10);
    
    while(1)
{
    WRITE_REGISTER(GPIO0_OUT, 0x67);
    WRITE_REGISTER(GPIO0_OUT, 0x63);
    
    delay_us(10);

    if (READ_REGISTER(GPIO0_IN)== 0x73)
    {
        break;
    }
    
}
    while(1)
{
    WRITE_REGISTER(GPIO1_OUT, 0x1C);
    WRITE_REGISTER(GPIO1_OUT, 0xC);
    delay_us(5);
}

}