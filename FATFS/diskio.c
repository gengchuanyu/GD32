/*-----------------------------------------------------------------------*/
/* Low level disk I/O module SKELETON for FatFs     (C)ChaN, 2025        */
/*-----------------------------------------------------------------------*/
/* If a working storage control module is available, it should be        */
/* attached to the FatFs via a glue function rather than modifying it.   */
/* This is an example of glue functions to attach various exsisting      */
/* storage control modules to the FatFs module with a defined API.       */
/*-----------------------------------------------------------------------*/

#include "ff.h"			/* Basic definitions of FatFs */
#include "diskio.h"		/* Declarations FatFs MAI */
#include "sdcard.h"
#include "RTC.h"

/* Example: Declarations of the platform and disk functions in the project */
#include "gd32f4xx.h"
#include "sdcard.h"
//#include "platform.h"
//#include "storage.h"

/* Example: Mapping of physical drive number for each drive */
#define TF_CARD			    0     // 预留SD卡使用
#define SPI_FLASH		1     // 外部SPI Flash

#define BLOCKSIZE   512
#define BUSMODE_4BIT
#define DMA_MODE

sd_card_info_struct sd_cardinfo;

/*-----------------------------------------------------------------------*/
/* Get Drive Status                                                      */
/*-----------------------------------------------------------------------*/

DSTATUS disk_status (
	BYTE pdrv		/* Physical drive nmuber to identify the drive */
)
{
	DSTATUS status = STA_NOINIT;
	
	switch (pdrv) {
		case TF_CARD:	/* SD CARD */
    
        status &= ~STA_NOINIT;//直接返回设备状态正常即可，无需其它的判断
    
			break;
    
//		case SPI_FLASH:      
//      /* SPI Flash状态检测：读取SPI Flash 设备ID */
//      if(sFLASH_ID == SPI_FLASH_ReadID())
//      {
//        /* 设备ID读取结果正确 */
//        status &= ~STA_NOINIT;
//      }
//      else
//      {
//        /* 设备ID读取结果错误 */
//        status = STA_NOINIT;;
//      }
//			break;

		default:
			status = STA_NOINIT;
	}
	return status;
}



/*-----------------------------------------------------------------------*/
/* Inidialize a Drive                                                    */
/*-----------------------------------------------------------------------*/

DSTATUS disk_initialize (
	BYTE pdrv				/* Physical drive nmuber to identify the drive */
)
{
    sd_error_enum status;
    uint32_t cardstate = 0;
    
    	
	
	switch (pdrv) {
		case TF_CARD:	/* SD CARD */
        
        if(0 == pdrv){
            status = sd_init();
            if(SD_OK == status){
                status = sd_card_information_get(&sd_cardinfo);
            }else{
                return STA_NOINIT;
            }
            if(SD_OK == status){
                status = sd_card_select_deselect(sd_cardinfo.card_rca);
            }else{
                return STA_NOINIT;
            }
            status = sd_cardstatus_get(&cardstate);
            if(cardstate & 0x02000000){
                while (1){
                }
            }
            if(SD_OK == status){
    #ifdef BUSMODE_4BIT
                status = sd_bus_mode_config(SDIO_BUSMODE_4BIT);
    #else
                status = sd_bus_mode_config( SDIO_BUSMODE_1BIT );
    #endif /* BUSMODE_4BIT */
            }else{
                return STA_NOINIT;
            }
            if(SD_OK == status){
    #ifdef DMA_MODE
                status = sd_transfer_mode_config( SD_DMA_MODE );
    #else
                status = sd_transfer_mode_config( SD_POLLING_MODE );
    #endif /* DMA_MODE */
            }else{
                return STA_NOINIT;
            }
            if(SD_OK == status){
                return 0;
            }else{
                return STA_NOINIT;
            }
        }else{
            return STA_NOINIT;
        }
        
        break;
        
        case SPI_FLASH:      
//      /* SPI Flash状态检测：读取SPI Flash 设备ID */
//      if(sFLASH_ID == SPI_FLASH_ReadID())
//      {
//        /* 设备ID读取结果正确 */
//        status &= ~STA_NOINIT;
//      }
//      else
//      {
//        /* 设备ID读取结果错误 */
//        status = STA_NOINIT;
//      }
       break;

		default:
			return STA_NOINIT;
	}
        
        
        
}


/*-----------------------------------------------------------------------*/
/* Read Sector(s)                                                        */
/*-----------------------------------------------------------------------*/

DRESULT disk_read (
	BYTE pdrv,		/* Physical drive nmuber to identify the drive */
	BYTE *buff,		/* DTF_CARD buffer to store read dTF_CARD */
	LBA_t sector,	/* Start sector in LBA */
	UINT count		/* Number of sectors to read */
)
{
    sd_error_enum status = SD_ERROR;
    switch (pdrv) {
        case TF_CARD:	/* SD CARD */
    
        if(NULL == buff){
            return RES_PARERR;
        }
        if(!count){
            return RES_PARERR;
        }

        if(0 == pdrv){
            if(1 == count){
                status = sd_block_read((uint32_t *)(&buff[0]), (uint32_t)(sector<<9), BLOCKSIZE);
            }else{
                status = sd_multiblocks_read((uint32_t *)(&buff[0]), (uint32_t)(sector<<9), BLOCKSIZE, (uint32_t)count);
            }
        }
        if(SD_OK == status){
            return RES_OK;
        }
        return RES_ERROR;
        
        break;
        
        case SPI_FLASH:      
//          /* 扇区偏移6MB，外部Flash文件系统空间放在SPI Flash后面10MB空间 */
//          sector+=1536;      
//          SPI_FLASH_BufferRead(buff, sector <<12, count<<12);
//          status = RES_OK;
       break;

		default:
			return STA_NOINIT;
	}

}




/*-----------------------------------------------------------------------*/
/* Write Sector(s)                                                       */
/*-----------------------------------------------------------------------*/

#if FF_FS_READONLY == 0

DRESULT disk_write (
	BYTE pdrv,			/* Physical drive nmuber to identify the drive */
	const BYTE *buff,	/* DTF_CARD to be written */
	LBA_t sector,		/* Start sector in LBA */
	UINT count			/* Number of sectors to write */
)
{

    sd_error_enum status = SD_ERROR;
    
    switch (pdrv) {
        case TF_CARD:	/* SD CARD */
            
            if(NULL == buff){
                return RES_PARERR;
            }
            if(!count){
                return RES_PARERR;
            }

            if(0 == pdrv){
                if(1 == count){
                    status = sd_block_write((uint32_t *)buff, sector<<9, BLOCKSIZE);
                }else{
                    status = sd_multiblocks_write((uint32_t *)buff, sector<<9, BLOCKSIZE, (uint32_t)count);
                }
            }
            if(SD_OK == status){
                return RES_OK;
            }
            return RES_ERROR;
            
        break;
        
        case SPI_FLASH:
//          /* 扇区偏移6MB，外部Flash文件系统空间放在SPI Flash后面10MB空间 */
//                sector+=1536;
//          write_addr = sector<<12;    
//          SPI_FLASH_SectorErase(write_addr);
//          SPI_FLASH_BufferWrite((u8 *)buff,write_addr,count<<12);
//          status = RES_OK;
        break;

        default:
            return STA_NOINIT;
    }
}


#endif


/*-----------------------------------------------------------------------*/
/* Miscellaneous Functions                                               */
/*-----------------------------------------------------------------------*/

DRESULT disk_ioctl (
	BYTE pdrv,		/* Physical drive nmuber (0..) */
	BYTE cmd,		/* Control code */
	void *buff		/* Buffer to send/receive control dTF_CARD */
)
{

    DRESULT res;

    if (pdrv != 0) return RES_PARERR;

    res = RES_ERROR;

    switch (pdrv) 
    {
        case TF_CARD:	/* SD CARD */
    
            switch (cmd) 
            {
                case CTRL_SYNC:
                    // SD卡同步（你不用改）
                    res = RES_OK;
                    break;
                
                /* 扇区数量 */
                case GET_SECTOR_COUNT:    

                    // 必须返回 SD卡总扇区数
                    *(uint32_t*)buff = sd_cardinfo.card_capacity/sd_cardinfo.card_blocksize;  
                    res = RES_OK;
                    break;

                /* 扇区大小  */
                case GET_SECTOR_SIZE:
                    // 通常返回 512
                    *(uint32_t*)buff = sd_cardinfo.card_blocksize;
                    res = RES_OK;
                    break;
                
                /* 同时擦除扇区个数(单位为扇区) */
                case GET_BLOCK_SIZE:
                    // 必须返回 1
                    *(uint32_t*)buff = 1;
                    res = RES_OK;
                    break;

                default:
                    res = RES_PARERR;
                    break;
            }
       
        break;
         
        case SPI_FLASH:
////			switch (cmd) {
////        /* 扇区数量：2560*4096/1024/1024=10(MB) */
////        case GET_SECTOR_COUNT:
////          *(DWORD * )buff = 2560;		
////        break;
////        /* 扇区大小  */
////        case GET_SECTOR_SIZE :
////          *(WORD * )buff = 4096;
////        break;
////        /* 同时擦除扇区个数 */
////        case GET_BLOCK_SIZE :
////          *(DWORD * )buff = 1;
        break;
        
        default:
            return STA_NOINIT;
    }
}


extern Time_t dec_time;

DWORD get_fattime(void) 
{
    
    WORD year = dec_time.year - 1980;
    WORD month = dec_time.mon;
    WORD day = dec_time.day;
    WORD hour = dec_time.hour;
    WORD min = dec_time.min;
    WORD sec = dec_time.sec;

    // 按FatFS格式拼合成32位值
    return ((DWORD)year << 25) | ((DWORD)month << 21) | ((DWORD)day << 16) |
           ((DWORD)hour << 11) | ((DWORD)min << 5) | (sec / 2);
}
