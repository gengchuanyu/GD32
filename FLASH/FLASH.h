#ifndef __FLASH_H
#define __FLASH_H

#include "HeaderFiles.h"

// 1MB Flash 最后一个扇区（最安全，不会覆盖程序）
#define USER_FLASH_ADDR    0x08060000

//void flash_erase_sector(uint32_t addr);
//void flash_write_u32(uint32_t addr, uint32_t data);
//uint32_t flash_read_u32(uint32_t addr);

int32_t flash_opt_m_erase_sector(uint32_t addr);
int32_t flash_opt_write(uint32_t addr,uint32_t len,uint8_t *buff);
int32_t flash_opt_read(uint32_t addr,uint32_t len,uint8_t *buff);
//int32_t flash_opt_m_erase_sector(uint32_t addr);


#endif
