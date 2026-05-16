#include "flash.h"
/*
512KB Flash 只有：
扇区 0    0x08000000 ~ 0x08003FFF
扇区 1    0x08004000 ~ 0x08007FFF
扇区 2    0x08008000 ~ 0x0800BFFF
扇区 3    0x0800C000 ~ 0x0800FFFF
扇区 4    0x08010000 ~ 0x0801FFFF
扇区 5    0x08020000 ~ 0x0803FFFF
扇区 6    0x08040000 ~ 0x0805FFFF
扇区 7    0x08060000 ~ 0x0807FFFF   <<< 这是最后一个可用扇区！
*/

int32_t flash_opt_write(uint32_t addr,uint32_t len,uint8_t *buff)
{
    uint32_t i=0;
    uint32_t new_addr;
    uint8_t data=0;
    
    fmc_unlock();
    for(i=0;i<len;i++)
    {
        data=*(buff+i);
        new_addr = addr+i*sizeof(uint8_t);
        if(FMC_READY != fmc_byte_program(new_addr,data))
        {
            return -1;
        }
        fmc_flag_clear(FMC_FLAG_END);
        fmc_flag_clear(FMC_FLAG_WPERR);
        fmc_flag_clear(FMC_FLAG_PGSERR);
        fmc_flag_clear(FMC_FLAG_PGMERR);
    }
    fmc_lock();	
    return 0;
}


int32_t flash_opt_read(uint32_t addr,uint32_t len,uint8_t *buff)  //读数据
{                           
    uint32_t i=0;
    uint32_t new_addr;
    for(i=0;i<len;i++)
    {
        new_addr = addr+i*sizeof(uint8_t);
        buff[i] = *(__IO uint8_t *)new_addr;
    }
    return 0;
}


//FLASH擦除操作：
//uint32_t addr 是扇区块号，不是地址！！
int32_t flash_opt_m_erase_sector(uint32_t addr)
{   
    fmc_unlock();
    fmc_flag_clear(FMC_FLAG_END);
    fmc_flag_clear(FMC_FLAG_WPERR);
    fmc_flag_clear(FMC_FLAG_PGSERR);
    fmc_flag_clear(FMC_FLAG_PGMERR);
    if(FMC_READY != fmc_sector_erase(addr))
    {
        return -1;
    }
    fmc_flag_clear(FMC_FLAG_END);
    fmc_flag_clear(FMC_FLAG_WPERR);
    fmc_flag_clear(FMC_FLAG_PGSERR);
    fmc_flag_clear(FMC_FLAG_PGMERR);
    
    fmc_lock();	
    return 0;
}
