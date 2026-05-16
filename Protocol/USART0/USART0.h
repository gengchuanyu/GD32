/************************************************************
 * 版权：2025CIMC Copyright。 
 * 文件：usart0.h
 * 作者: Lingyu Meng
 * 平台: 2025CIMC IHD-V04
 * 版本: Lingyu Meng     2025/3/10     V0.01    original
************************************************************/


#ifndef __USART0_H
#define __USART0_H

/************************* 头文件 *************************/

#include "HeaderFiles.h"


/************************* 宏定义 *************************/

//bool data_flag = false;
#define USART_REC_LEN   200                     /* 定义最大接收字节数 200 */
#define RXBUFFERSIZE    1                       /* 缓存大小 */

/************************ 变量定义 ************************/
/* 接收缓冲, 最大USART_REC_LEN个字节. */
extern uint8_t g_usart_rx_buf[USART_REC_LEN];



/*  接收状态
 *  bit15，      接收完成标志
 *  bit14，      接收到0x0d
 *  bit13~0，    接收到的有效字节数目
*/
extern uint16_t g_usart_rx_sta;


/************************ 函数定义 ************************/

void USART0_Config(void);  							// 串口功能配置
void USART0_SendData(uint16_t *buf,uint16_t len);   // 发送数据
void process_data(uint8_t data);					// 数据处理
		 				    
#endif


/****************************End*****************************/

