/************************************************************
 * 版权：2025CIMC Copyright。 
 * 文件：Function.c
 * 作者: Lingyu Meng
 * 平台: 2025CIMC IHD-V04
 * 版本: Lingyu Meng     2025/2/16     V0.01    original
************************************************************/


/************************* 头文件 *************************/

#include "Function.h"

/************************* 宏定义 *************************/
#define max 200

/************************ 变量定义 ************************/
check_init init;                //初始化状态结构体

rtc_parameter_struct get_rtc;   //RTC时间获取结构体

/* FATfs相关 */
FATFS fs;                       //挂载磁盘结构体

FIL fdst_fil;                   //conf功能用
char tf_card_buffer[max];       //conf功能用

//文件结构体
FIL sampleData_fil;
FIL overLimit_fil;
FIL log_fil;
FIL hideData_fil;

//条目数
int8_t sampleData_cnt = -1;
int8_t overLimit_cnt = -1;
int8_t log_cnt = -1;
int8_t hideData_cnt = -1;

//路径buff
char sampleData_name_buffer[100];
char overLimit_name_buffer[100];
char hideData_name_buffer[100];
char log_name_buffer[100];

//文件夹结构体
DIR sample_dir;
DIR overLimit_dir;
DIR log_dir;
DIR hideData_dir;

//FATfs函数状态返回
DSTATUS stat;
FRESULT status;
uint32_t bw;
/* FATfs相关 */

/* 定时器中断相关 */
volatile bool tim0_en,tim1_en;
volatile uint16_t tim0,tim1;
/* 定时器中断相关 */


uint32_t i;
uint8_t start_work;
Time_t dec_time;


uint16_t ratio_adc_voltage_int,ratio_adc_voltage_float;

/************************ 函数定义 ************************/


/************** Unix 时间戳 **************/


// 判断是否为闰年
static uint8_t isLeapYear(uint16_t year)
{
    if((year % 4 == 0 && year % 100 != 0) || (year % 400 == 0))
        return 1;
    else
        return 0;
}

// 获取月份天数
static uint8_t getMonthDays(uint16_t year, uint8_t mon)
{
    const uint8_t monthDays[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
    if(mon == 2 && isLeapYear(year))
        return 29;
    return monthDays[mon - 1];
}

// 日期时间 转 Unix 时间戳（秒）
// 输入：2025-01-01 12:30:45
// 输出：unix 时间戳（UTC+8 东八区）
uint32_t DateTimeToUnix(Time_t time)
{
    uint32_t unix = 0;
    uint16_t y;

    // 累加 1970 ~ 去年 的总天数
    for(y = 1970; y < time.year; y++)
    {
        if(isLeapYear(y))
            unix += 366 * 86400UL;
        else
            unix += 365 * 86400UL;
    }

    // 累加 1月 ~ 上月 的天数
    for(uint8_t m = 1; m < time.mon; m++)
    {
        unix += getMonthDays(time.year, m) * 86400UL;
    }

    // 累加 日、时、分、秒
    unix += (time.day - 1) * 86400UL;
    unix += time.hour * 3600UL;
    unix += time.min * 60UL;
    unix += time.sec;

    // 东八区 减去 8小时 得到 UTC 标准 Unix 时间戳
    unix -= 8 * 3600UL;

    return unix;
}

/************** Unix 时间戳 **************/


/**
 * @brief       获取磁盘剩余容量
 * @param       pdrv : 磁盘编号("0:"~"9:")
 * @param       total: 总容量 (KB)
 * @param       free : 剩余容量 (KB)
 * @retval      0, 正常; 其他, 错误代码
 */
uint8_t exfuns_get_free(uint8_t *pdrv, uint32_t *total, uint32_t *free)
{
    FATFS *fs1;
    uint8_t res;
    uint32_t fre_clust = 0, fre_sect = 0, tot_sect = 0;
    
    /* 得到磁盘信息及空闲簇数量 */
    res = (uint32_t)f_getfree((const TCHAR *)pdrv, (DWORD *)&fre_clust, &fs1);
    
    if (res == 0)
    {//              数据区总簇数     *  每簇扇区数
        tot_sect = (fs1->n_fatent - 2) * fs1->csize;    /* 得到总扇区数 */
        
        fre_sect = fre_clust * fs1->csize;              /* 得到空闲扇区数 */
//#if _MAX_SS!=512  /* 扇区大小不是512字节,则转换为512字节 */
//        tot_sect *= fs1->ssize / 512;
//        fre_sect *= fs1->ssize / 512;
//#endif

/* 这是原式，一个扇区为512字节，以8G卡为例，tot_sect * 512 结果是 7,815,135,232 字节，超过了uint32_t的上限，不能这么写 */
//        *total = tot_sect * 512 / 1024;      

        // >> 1 等同于 / 2，一个是移位写法，一个是数学写法
        *total = tot_sect >> 1;      /* 单位为KB */
        *free = fre_sect >> 1;      /* 单位为KB */
    }

    return res;
}

// BCD转十进制 (输入 0x00~0x99，输出 0~99)
uint8_t bcd_to_dec(uint8_t bcd)
{
    return ((bcd >> 4) * 10) + (bcd & 0x0F);
}


// 功能：十进制数(0~99) 转 BCD码
// 输入：0~99
// 输出：BCD码 (如 25 → 0x25)
uint8_t dec_to_bcd(uint8_t dec)
{
    // 高4位 = 十位数，低4位 = 个位数
    return ((dec / 10) << 4) | (dec % 10);
}


// 功能：ascll 转 十进制数码

uint8_t ascll_to_dec(uint8_t dec)
{
   return dec - '0';
}


//查找sd卡中 ini 里所需的值
float find_sd_value(char *a)
{
    const int len = strlen(a);
    float value;
    f_read(&fdst_fil, tf_card_buffer, max, &bw);  /* 开始读取 */

    char *p_start = tf_card_buffer;
    char *p_equal = strstr(p_start, a);
    
    p_equal += len;
    
    value = atof(p_equal);
    return  value;
}


float ascll_to_float(char *a)
{
  
    float value;
    
    value = atof(a);
    return value;
}

void clear_usart_buff(void)
{
    g_usart_rx_sta = 0;
    memset(g_usart_rx_buf,0,USART_REC_LEN);
}

void write_data_to_flash(float ratio,float limit)
{
    uint8_t write_buf[8];
    
    spi_flash_sector_erase(0x1000);
    //把 float 强制转成 4字节 数组
    *(float*)write_buf = ratio;  
    *(float*)&write_buf[4] = limit;
    
    spi_flash_buffer_write(write_buf,0x1000,8);
}

void read_data_from_flash(float* ratio,float* limit)
{
    uint8_t read_buf[8];
    spi_flash_buffer_read(read_buf,0x1000,8);
    
    *ratio = *(float*)read_buf;
    *limit = *(float*)&read_buf[4];
}

//队伍号进flash
void write_team_to_flash(float num)
{
    uint8_t write_buf[4];
    
    spi_flash_sector_erase(0x0000);
    //把 float 强制转成 4字节 数组
    *(uint32_t*)write_buf = num;  
    spi_flash_buffer_write(write_buf,0x0000,4);
}

uint32_t read_team_from_flash()
{
    uint8_t read_buf[4];
    spi_flash_buffer_read(read_buf,0x0000,4);
    return *(uint32_t*)read_buf;
}

void write_sample_time_to_flash(uint8_t time)
{
    spi_flash_sector_erase(0x2000);
    spi_flash_buffer_write(&time,0x2000,1);
}

uint8_t read_sample_time_from_flash(void)
{
    uint8_t read_buf;
    spi_flash_buffer_read(&read_buf,0x2000,1);
    return read_buf;
}

/**
 * @brief  将电压 float 转为 4字节 定点数(整数2字节+小数2字节，高位在前)
 * @param  voltage: 输入电压 如 12.5f
 * @param  out_buff: 输出4字节数组
 */
void FloatTo4ByteFixedPoint(float voltage, uint8_t out_buff[4])
{
    // 1. 拆分整数部分 和 小数部分
    uint16_t int_part = (uint16_t)voltage;          // 整数：12
    float    frac_val = voltage - int_part;        // 小数：0.5

    // 2. 小数部分 × 65536
    uint16_t frac_part = (uint16_t)(frac_val * 65536.0f);

    // 3. 整数部分：2字节 大端（高位在前）
    out_buff[0] = (int_part >> 8) & 0xFF;   // 高8位
    out_buff[1] = int_part & 0xFF;          // 低8位

    // 4. 小数部分：2字节 大端（高位在前）
    out_buff[2] = (frac_part >> 8) & 0xFF;  // 高8位
    out_buff[3] = frac_part & 0xFF;         // 低8位
}

void FloatTo_int_float(float voltage, uint16_t *zheng, uint16_t *xiao)
{
    
    uint16_t in = voltage * 100;
    // 1. 拆分整数部分 和 小数部分
    *zheng = in / 100;          // 整数：12
    *xiao = in - *zheng * 100;        // 小数：0.5
}

//只保留2位小数
float keep2Decimal(float value)
{
    uint32_t a;
    float b;
    a = value * 100; 
    b = a / 100.0f;
    return b;
    
}


// ASCII字符串小写转大写（原地修改）
void ASCII_To_Upper(char *str)
{
    // 遍历到字符串结束
    while(*str != '\0')
    {
        // 如果是小写字母 a-z
        if(*str >= 'a' && *str <= 'z')
        {
            *str = *str - 32;  // 转大写：小写 - 32 = 大写
        }
        str++;
    }
}
/************************************************************ 
 * Function :       System_Init
 * Comment  :       用于初始化MCU
 * Parameter:       null
 * Return   :       null
 * Author   :       Lingyu Meng
 * Date     :       2025-02-30 V0.1 original
************************************************************/

void System_Init(void)
{

    uint16_t k = 5;
    
    systick_config();     // 时钟配置
    
    LED_Init();
    
    KEY_Init();
    
    USART0_Config();     // 串口初始化
    
    TIM2_1ms_Init();

    nvic_irq_enable(USART0_IRQn, 0, 0);//使能USART0中断
    
    usart_interrupt_enable(USART0, USART_INT_RBNE);//接收中断打开

    ADC_PC0_Init();
    
    OLED_Init();
    
    /* configure SPI0 GPIO and parameter */
    spi_flash_init();
    init.flash_id = spi_flash_read_id();
    
    if(SFLASH_ID == init.flash_id)
    {
//        printf("\r\nFLASH Initialize Success!\r\n");
    }
    else init.flash = 1;                        //FLASH错误
    
    
    do
    {
        stat = disk_initialize(0); 			//初始化SD卡（设备号0）,物理驱动器编号,每个物理驱动器（如硬盘、U 盘等）通常都被分配一个唯一的编号。
    }while((stat != 0) && (--k));			//如果初始化失败，重试最多k次。
    

    status = f_mount(&fs,"0:",1);                    //挂载SD卡的文件系统（设备号0）。

    
    if(RES_OK == stat && status == FR_OK)						 //返回挂载结果（FR_OK 表示成功）。
    {
        exfuns_get_free((uint8_t *)"0:", &init.tfcard_total, &init.tfcard_free);    //获取总大小，空闲空间，单位KB
        
    }
    else init.tfcard = 1;                    //SD卡错误
    
    RTC_Init();       // RTC初始化
    
    /* 获取当前时间，并转成10进制 */
    rtc_current_time_get(&get_rtc);
    dec_time.year = bcd_to_dec(get_rtc.year) + 2000;
    dec_time.mon  = bcd_to_dec(get_rtc.month);
    dec_time.day  = bcd_to_dec(get_rtc.date);
    dec_time.hour = bcd_to_dec(get_rtc.hour);
    dec_time.min  = bcd_to_dec(get_rtc.minute);
    dec_time.sec  = bcd_to_dec(get_rtc.second);

        //如果tf卡没有sample、等这四个文件夹，则自动创建（非题目要求）
    if(RES_OK == stat && status == FR_OK)
    {
        while (f_opendir(&sample_dir, "0:/sample"))   
        {
            f_mkdir("0:/sample");                 /* 创建该目录 */
        }
        while (f_opendir(&overLimit_dir, "0:/overLimit"))
        {
            f_mkdir("0:/overLimit");                 /* 创建该目录 */
        }
        while (f_opendir(&log_dir, "0:/log"))
        {
            f_mkdir("0:/log");                 /* 创建该目录 */
        }
        while (f_opendir(&hideData_dir, "0:/hideData"))
        {
            f_mkdir("0:/hideData");
        }

    }
}
/************************************************************ 
 * Function :       UsrFunction
 * Comment  :       用户程序功能: LED1闪烁
 * Parameter:       null
 * Return   :       null
 * Author   :       Lingyu Meng
 * Date     :       2025-02-30 V0.1 original

************************************************************/
float read_sd_Ratio_Ch0,read_sd_Limit_Ch0;          //从config.ini读出的值
float Ratio_Ch0,Limit_Ch0;                          //当前值 
float read_usart_Ratio_Ch0,read_usart_Limit_Ch0;    //从串口设置过来的值 
uint8_t team_num;                                   //队伍号
uint32_t sysclock;                                  //CPU主频（调试用）
uint16_t adc;                                       //ADC外设原始值 0~4095
float adc_voltage,ratio_adc_voltage;                //电压值 0-3.3V，乘Ratio之后的值 
uint8_t sample_time;                            //刷新时间，读配置后会变成5、10、15秒
char sprintf_buffer[100];                       //sprinrf 缓存数组
char hide_buffer[100];                          //使用hide功能后的加密报文数据
char ascll_time[20];                            //当前时间的ascll格式码，用于tf卡文件名合成


uint32_t Unix_value;                            //当前时间的Unix格式数据
uint8_t hide_voltage[4];                        //整数、小数加密后数据
bool hide_en;                                   //是否开启hide功能

uint8_t power_on_cnt;                           //上电次数，log?.txt命名用

void UsrFunction(void)
{
   
//    write_team_to_flash(66668888);                    //队伍号在此写入
   
    OLED_ShowString(0,0,(uint8_t*)"system idle",16);
    printf("\r\n====system init====\r\n");
    printf("Device_ID:2025-CIMC-%d\r\n",read_team_from_flash());
    printf("====system ready====\r\n");
    
     //从flash读出数据
    read_data_from_flash(&Ratio_Ch0,&Limit_Ch0);           
    sample_time = read_sample_time_from_flash();

    //获取上电次数（MCU内部flash）
    flash_opt_read(USER_FLASH_ADDR,1,&power_on_cnt);
    power_on_cnt++;
    flash_opt_m_erase_sector(CTL_SECTOR_NUMBER_7);
    flash_opt_write(USER_FLASH_ADDR,1,&power_on_cnt);
    
    //创建日志文件
    sprintf(log_name_buffer,"0:/log/log%d.txt",power_on_cnt);
    f_open(&log_fil,log_name_buffer,FA_CREATE_ALWAYS | FA_WRITE);
    f_close(&log_fil);
    


    //在日志文件写入system init
    f_open(&log_fil,log_name_buffer,FA_OPEN_ALWAYS | FA_OPEN_APPEND | FA_WRITE);
    sprintf(sprintf_buffer,"20%0.2x-%0.2x-%0.2x %0.2x:%0.2x:%0.2x system init\r\n",get_rtc.year, get_rtc.month, get_rtc.date,get_rtc.hour, get_rtc.minute, get_rtc.second);             
    f_write(&log_fil,sprintf_buffer,strlen(sprintf_buffer),&bw);
    f_close(&log_fil);
    
    while(1)
    {
        OLED_Refresh();             //没有这句，oled屏幕不刷新
//        sysclock = SystemCoreClock;      
        
        //获取当前时间
        rtc_current_time_get(&get_rtc);
        
        //获得的时间是BCD码格式的，转10进制
        dec_time.year = bcd_to_dec(get_rtc.year) + 2000;
        dec_time.mon  = bcd_to_dec(get_rtc.month);
        dec_time.day  = bcd_to_dec(get_rtc.date);
        dec_time.hour = bcd_to_dec(get_rtc.hour);
        dec_time.min  = bcd_to_dec(get_rtc.minute);
        dec_time.sec  = bcd_to_dec(get_rtc.second);
        
        //转成ascll格式
        sprintf(ascll_time,"%04d%02d%02d%02d%02d%02d",dec_time.year,dec_time.mon,dec_time.day,dec_time.hour,dec_time.min,dec_time.sec);
        //转成unix格式
        Unix_value = DateTimeToUnix(dec_time);
        
        //按键检测
        if(KEY_Stat(KEY_PORT,KEY1_PIN)) //启动？停止？
        {
            start_work = !start_work;
            if(start_work == 1)
            { 
                //log写入
                f_open(&log_fil,log_name_buffer,FA_OPEN_ALWAYS | FA_OPEN_APPEND | FA_WRITE);
                sprintf(sprintf_buffer,"20%0.2x-%0.2x-%0.2x %0.2x:%0.2x:%0.2x sample start - cycle %ds(key press)\r\n",\
                get_rtc.year, get_rtc.month, get_rtc.date,get_rtc.hour, get_rtc.minute, get_rtc.second,sample_time);             
                f_write(&log_fil,sprintf_buffer,strlen(sprintf_buffer),&bw);
                f_close(&log_fil);
            }
            else
            {
                //log写入
                f_open(&log_fil,log_name_buffer,FA_OPEN_ALWAYS | FA_OPEN_APPEND | FA_WRITE);
                sprintf(sprintf_buffer,"20%0.2x-%0.2x-%0.2x %0.2x:%0.2x:%0.2x sample stop(key press)\r\n",\
                get_rtc.year, get_rtc.month, get_rtc.date,get_rtc.hour, get_rtc.minute, get_rtc.second);             
                f_write(&log_fil,sprintf_buffer,strlen(sprintf_buffer),&bw);
                f_close(&log_fil);
            }
            
        }
        
        
        else 
            if(KEY_Stat(KEY_PORT,KEY2_PIN))    //采集时间5秒
        {
            write_sample_time_to_flash(5);              //写入flash
            printf("\r\nsample cycle adjust: 5s\r\n");  //串口提示

            //log写入
            f_open(&log_fil,log_name_buffer,FA_OPEN_ALWAYS | FA_OPEN_APPEND | FA_WRITE);
            sprintf(sprintf_buffer,"20%0.2x-%0.2x-%0.2x %0.2x:%0.2x:%0.2x cycle switch to 5s (key press)\r\n",\
            get_rtc.year, get_rtc.month, get_rtc.date,get_rtc.hour, get_rtc.minute, get_rtc.second);             
            f_write(&log_fil,sprintf_buffer,strlen(sprintf_buffer),&bw);
            f_close(&log_fil);
            
        }
        
       
        else if(KEY_Stat(KEY_PORT,KEY3_PIN))    //采集时间10秒
        {
            write_sample_time_to_flash(10);
            printf("\r\nsample cycle adjust: 10s\r\n");
            
            f_open(&log_fil,log_name_buffer,FA_OPEN_ALWAYS | FA_OPEN_APPEND | FA_WRITE);
            sprintf(sprintf_buffer,"20%0.2x-%0.2x-%0.2x %0.2x:%0.2x:%0.2x cycle switch to 10s (key press)\r\n",\
            get_rtc.year, get_rtc.month, get_rtc.date,get_rtc.hour, get_rtc.minute, get_rtc.second);             
            f_write(&log_fil,sprintf_buffer,strlen(sprintf_buffer),&bw);
            f_close(&log_fil);
        }
     
        else if(KEY_Stat(KEY_PORT,KEY4_PIN))     //采集时间15秒
        {
            write_sample_time_to_flash(15);
            printf("\r\nsample cycle adjust: 15s\r\n");
            
            f_open(&log_fil,log_name_buffer,FA_OPEN_ALWAYS | FA_OPEN_APPEND | FA_WRITE);
            sprintf(sprintf_buffer,"20%0.2x-%0.2x-%0.2x %0.2x:%0.2x:%0.2x cycle switch to 15s (key press)\r\n",\
            get_rtc.year, get_rtc.month, get_rtc.date,get_rtc.hour, get_rtc.minute, get_rtc.second);             
            f_write(&log_fil,sprintf_buffer,strlen(sprintf_buffer),&bw);
            f_close(&log_fil);
        }
        
        static bool only_one;    //仅一次标志
        if(start_work == 1)      //启动采集
        {
            
            if(only_one == 0)    //串口只打印一次，无此标志，则会一直打印
            {
                printf("\r\nPeriodic Sampling\r\n");
                printf("sample cycle: %ds\r\n",sample_time);
                OLED_Clear();
                only_one = 1;
            }
            
            //启动定时器中断的计数
            tim0_en = 1;            //1HZ闪烁
            tim1_en = 1;            //采集时间
            
            if(tim1 >= sample_time * 1000)tim1 = 0;     //采集时间到，清零
            if(tim1 == 0)                               //执行一次采集
            {
                adc = ADC_Read_PC0();                   //原始值 0-4095
                adc_voltage = adc * 0.000805f;          //原始电压值 0-3.3V
                ratio_adc_voltage = adc_voltage * Ratio_Ch0;    //乘上设定的倍率
                
                //防止printf的四舍五入，与解密后的数据相比不一致
                if(ratio_adc_voltage > 0.005f)ratio_adc_voltage -= 0.005f;
                
//                ratio_adc_voltage = 123.52;
//                ratio_adc_voltage = keep2Decimal(ratio_adc_voltage);  //保留2位小数
//                FloatTo_int_float(ratio_adc_voltage,&ratio_adc_voltage_int,&ratio_adc_voltage_float);
//                sprintf(hide_buffer,"%x%04x%04x",Unix_value,ratio_adc_voltage_int,(uint16_t)(ratio_adc_voltage_float * 65536) / 100);
                
                //生成hide模式数据
                FloatTo4ByteFixedPoint(ratio_adc_voltage,hide_voltage);
                sprintf(hide_buffer,"%x%02x%02x%02x%02x",Unix_value,hide_voltage[0],hide_voltage[1],hide_voltage[2],hide_voltage[3]);
                ASCII_To_Upper(hide_buffer);        //小写换大写
                
                
                //TF卡功能处理
                if(hide_en ==0) //未开启hide功能
                {
                    
                    if(sampleData_cnt == -1)    // == -1 代表需要先创建txt
                    {
                        //合成路径
                        strcpy((char *)sampleData_name_buffer, "0:/sample/sampleData");                 /* 复制路径(目录) */
                        strcat((char *)sampleData_name_buffer, ascll_time);
                        strcat((char *)sampleData_name_buffer, ".txt");                        /* 将文件名接在后面 */
                        
                        //      sampleData结构体    路径               无条件新建文件   有写入权限
                        f_open(&sampleData_fil,sampleData_name_buffer,FA_CREATE_ALWAYS | FA_WRITE);
                        sampleData_cnt++;
                        
                        //写完之后，关闭文件，由于FATfs的缓存机制，如果不及时关闭，它不会在tf卡里写入这个文件
                        f_close(&sampleData_fil);      
                    }
                    if(sampleData_cnt >= 0)
                    {
                        //由于之前已经创建了，就不能再带入 FA_CREATE_ALWAYS 了，否则会覆盖之前的txt
                        // FA_OPEN_APPEND 用处是定位到文件最后，方便在txt的最后位置写入数据，而不是从开头写，这样不会覆盖之前的数据
                        
                        //                                           只打开，不新建   去到文档的最后位置  有写入权限
                        f_open(&sampleData_fil,sampleData_name_buffer,FA_OPEN_ALWAYS | FA_OPEN_APPEND | FA_WRITE);
                        sprintf(sprintf_buffer,"20%0.2x-%0.2x-%0.2x %0.2x:%0.2x:%0.2x %.2fV\r\n",get_rtc.year, get_rtc.month, get_rtc.date,get_rtc.hour, get_rtc.minute, get_rtc.second,ratio_adc_voltage);             
                        //写入  sampleData结构体 数据buff      有多少字节            实际写入的多少
                        f_write(&sampleData_fil,sprintf_buffer,strlen(sprintf_buffer),&bw);
                        f_close(&sampleData_fil);
                        sampleData_cnt++;
                        
                        //大于10个条目，需要新建一个txt
                        if(sampleData_cnt >= 10)
                            sampleData_cnt = -1;
                    }
                }
                else        //开启hide功能
                {
                    //hide数据至TF卡
                    if(hideData_cnt == -1)
                    {
                        strcpy((char *)hideData_name_buffer, "0:/hideData/hideDataData");                 /* 复制路径(目录) */
                        strcat((char *)hideData_name_buffer, ascll_time);
                        strcat((char *)hideData_name_buffer, ".txt");                        /* 将文件名接在后面 */
                        f_open(&hideData_fil,hideData_name_buffer,FA_CREATE_ALWAYS | FA_WRITE);
                        hideData_cnt++;
                        f_close(&hideData_fil);
                    }
                    if(hideData_cnt >= 0)
                    {
     
                        f_open(&hideData_fil,hideData_name_buffer,FA_OPEN_ALWAYS | FA_OPEN_APPEND | FA_WRITE);
                        sprintf(sprintf_buffer,"20%0.2x-%0.2x-%0.2x %0.2x:%0.2x:%0.2x %.2fV\r\nhide: %s\r\n",get_rtc.year, get_rtc.month, get_rtc.date,get_rtc.hour, get_rtc.minute, get_rtc.second,ratio_adc_voltage,hide_buffer);

                        f_write(&hideData_fil,sprintf_buffer,strlen(sprintf_buffer),&bw);
                        f_close(&hideData_fil);
                        hideData_cnt++;
                        if(hideData_cnt >= 10)
                            hideData_cnt = -1;
                    }
                
                
                }
                if(ratio_adc_voltage > Limit_Ch0)
                {
                    //超限数据至TF卡
                    if(overLimit_cnt == -1)
                    {
                        strcpy((char *)overLimit_name_buffer, "0:/overLimit/overLimit");                 /* 复制路径(目录) */
                        strcat((char *)overLimit_name_buffer, ascll_time);
                        strcat((char *)overLimit_name_buffer, ".txt");                        /* 将文件名接在后面 */
                        f_open(&overLimit_fil,overLimit_name_buffer,FA_CREATE_ALWAYS | FA_WRITE);
                        overLimit_cnt++;
                        f_close(&overLimit_fil);
                    }
                    if(overLimit_cnt >= 0)
                    {
     
                        f_open(&overLimit_fil,overLimit_name_buffer,FA_OPEN_ALWAYS | FA_OPEN_APPEND | FA_WRITE);
                        sprintf(sprintf_buffer,"20%0.2x-%0.2x-%0.2x %0.2x:%0.2x:%0.2x %.2fV limit %.2f\r\n",get_rtc.year, get_rtc.month, get_rtc.date,get_rtc.hour, get_rtc.minute, get_rtc.second,ratio_adc_voltage,Limit_Ch0);             
                        f_write(&overLimit_fil,sprintf_buffer,strlen(sprintf_buffer),&bw);
                        f_close(&overLimit_fil);
                        overLimit_cnt++;
                        if(overLimit_cnt >= 10)
                            overLimit_cnt = -1;
                    }
                }
                
                
                //处理串口功能
                if(hide_en == 0)
                //未开启隐藏模式
                {
                    //串口显示的时间
                    printf("\r\n20%0.2x-%0.2x-%0.2x ",get_rtc.year, get_rtc.month, get_rtc.date);
                    printf("%0.2x:%0.2x:%0.2x ",get_rtc.hour, get_rtc.minute, get_rtc.second);
                    
                    //正常数据至串口
                    if(ratio_adc_voltage <= Limit_Ch0)
                    {
                        printf("ch0 = %.2fV\r\n",ratio_adc_voltage);
                        LED2_OFF();
                    }
                    else
                    //超限数据处理
                    {
                        //超限数据至串口
                        printf("ch0 = %.2fV OverLimit (%.2f)!\r\n",ratio_adc_voltage,Limit_Ch0);

                        LED2_ON();
                    }
                }
                else //开启隐藏模式
                {
                    //隐藏数据至串口
                    if(ratio_adc_voltage <= Limit_Ch0)
                    {
                        printf("\r\n%s\r\n",hide_buffer);
                        LED2_OFF();
   
                    }
                    else     //超限数据处理
                    {
                        printf("\r\n%s*\r\n",hide_buffer);
                        LED2_ON();
                    }
                }
                    
                //处理oled显示功能
                sprintf(sprintf_buffer,"%0.2x:%0.2x:%0.2x",get_rtc.hour, get_rtc.minute, get_rtc.second);
                OLED_ShowString(0,0,(uint8_t*)sprintf_buffer,16);
                sprintf(sprintf_buffer,"ch0 = %.2fV  ",ratio_adc_voltage);
                OLED_ShowString(0,16,(uint8_t*)sprintf_buffer,16);
            }
            
            
        }    
        else    //停止采集
        {
            if(only_one != 0)
            {    
                printf("\r\nPeriodic Sampling STOP\r\n");
                OLED_Clear();
                OLED_ShowString(0,0,(uint8_t*)"system idle",16);
            }
            tim0_en = 0;
            tim1_en = 0;
            LED2_OFF();
            only_one = 0;
            
           
            
        }
        
        
        /*****************串口命名部分************************/
        if((g_usart_rx_sta & 0x8000) != 0)               //串口有命令
        {

            if(strcmp("test",(char*)g_usart_rx_buf) == 0)
            {
                //log日志 system hardware test
                f_open(&log_fil,log_name_buffer,FA_OPEN_ALWAYS | FA_OPEN_APPEND | FA_WRITE);
                sprintf(sprintf_buffer,"20%0.2x-%0.2x-%0.2x %0.2x:%0.2x:%0.2x system hardware test\r\n",get_rtc.year, get_rtc.month, get_rtc.date,get_rtc.hour, get_rtc.minute, get_rtc.second);             
                f_write(&log_fil,sprintf_buffer,strlen(sprintf_buffer),&bw);
                f_close(&log_fil);
                
                
                
                //串口显示
                printf("\r\n======system selftest======\r\n");
                if(init.flash == 0)
                    printf("flash..........ok\r\n");
                else
                    printf("flash..........error\r\n");
                if(init.tfcard == 0)
                {
                    printf("TF card..........ok\r\n");
                    
                    //log日志 test ok
                    f_open(&log_fil,log_name_buffer,FA_OPEN_ALWAYS | FA_OPEN_APPEND | FA_WRITE);
                    sprintf(sprintf_buffer,"20%0.2x-%0.2x-%0.2x %0.2x:%0.2x:%0.2x test ok\r\n",get_rtc.year, get_rtc.month, get_rtc.date,get_rtc.hour, get_rtc.minute, get_rtc.second);             
                    f_write(&log_fil,sprintf_buffer,strlen(sprintf_buffer),&bw);
                    f_close(&log_fil);
                }
                else
                {
                    printf("TF card..........error\r\n");
                    
                    //log日志 test error: tf card not found
                    f_open(&log_fil,log_name_buffer,FA_OPEN_ALWAYS | FA_OPEN_APPEND | FA_WRITE);
                    sprintf(sprintf_buffer,"20%0.2x-%0.2x-%0.2x %0.2x:%0.2x:%0.2x test error: tf card not found\r\n",get_rtc.year, get_rtc.month, get_rtc.date,get_rtc.hour, get_rtc.minute, get_rtc.second);             
                    f_write(&log_fil,sprintf_buffer,strlen(sprintf_buffer),&bw);
                    f_close(&log_fil);

                }
                if(init.flash == 0)
                    printf("flash ID: 0x%x \r\n",init.flash_id);
                if(init.tfcard == 0)
                    printf("TF card memory: %d KB\r\n",init.tfcard_total);
                
              
                printf("RTC: 20%0.2x-%0.2x-%0.2x",get_rtc.year, get_rtc.month, get_rtc.date);
                printf(" %0.2x:%0.2x:%0.2x \r\n",get_rtc.hour, get_rtc.minute, get_rtc.second);
                
                printf("======system selftest======\r\n");
            }
            
            if(strcmp("RTC Config",(char*)g_usart_rx_buf) == 0)
            {
                //log日志 rtc config
                f_open(&log_fil,log_name_buffer,FA_OPEN_ALWAYS | FA_OPEN_APPEND | FA_WRITE);
                sprintf(sprintf_buffer,"20%0.2x-%0.2x-%0.2x %0.2x:%0.2x:%0.2x rtc config\r\n",get_rtc.year, get_rtc.month, get_rtc.date,get_rtc.hour, get_rtc.minute, get_rtc.second);             
                f_write(&log_fil,sprintf_buffer,strlen(sprintf_buffer),&bw);
                f_close(&log_fil);
                
                
                
                printf("\r\nInput Datetime\r\nfor example:\r\n");
                printf("2025-01-01 15:00:10\r\n");
                clear_usart_buff();
                
                while(1)
                {
                    while((g_usart_rx_sta & 0x8000) == 0);
                    
                    
                    for(i = 0;i<20;i++ )
                    {
                        g_usart_rx_buf[i] = ascll_to_dec(g_usart_rx_buf[i]);    //字符串转10进制
                    }
                    
                    //              10进制转bcd，并合成
                    get_rtc.year    = dec_to_bcd(g_usart_rx_buf[2] *10 + g_usart_rx_buf[3]);
                    get_rtc.month   = dec_to_bcd(g_usart_rx_buf[5] *10 + g_usart_rx_buf[6]);
                    get_rtc.date    = dec_to_bcd(g_usart_rx_buf[8] *10 + g_usart_rx_buf[9]);
                    get_rtc.hour    = dec_to_bcd(g_usart_rx_buf[11] *10 + g_usart_rx_buf[12]);
                    get_rtc.minute  = dec_to_bcd(g_usart_rx_buf[14] *10 + g_usart_rx_buf[15]);
                    get_rtc.second  = dec_to_bcd(g_usart_rx_buf[17] *10 + g_usart_rx_buf[18]);
                    break;
                }
                rtc_init(&get_rtc);     //设置时间，必须保证输入的数据格式是BCD码
                printf("RTC Config success\r\n");
                printf("TIME: 20%0.2x-%0.2x-%0.2x",get_rtc.year, get_rtc.month, get_rtc.date);
                printf(" %0.2x:%0.2x:%0.2x \r\n",get_rtc.hour, get_rtc.minute, get_rtc.second); 

                //log日志 rtc config success to
                f_open(&log_fil,log_name_buffer,FA_OPEN_ALWAYS | FA_OPEN_APPEND | FA_WRITE);
                sprintf(sprintf_buffer,"20%0.2x-%0.2x-%0.2x %0.2x:%0.2x:%0.2x rtc config success to 20%0.2x-%0.2x-%0.2x %0.2x:%0.2x:%0.2x\r\n",\
                get_rtc.year, get_rtc.month, get_rtc.date,get_rtc.hour, get_rtc.minute, get_rtc.second ,\
                get_rtc.year, get_rtc.month, get_rtc.date,get_rtc.hour, get_rtc.minute, get_rtc.second );  
                
                f_write(&log_fil,sprintf_buffer,strlen(sprintf_buffer),&bw);
                f_close(&log_fil);                
            }
            
            if(strcmp("RTC now",(char*)g_usart_rx_buf) == 0)
            {
                
                printf("\r\nCurrent Time:20%0.2x-%0.2x-%0.2x",get_rtc.year, get_rtc.month, get_rtc.date);
                printf(" %0.2x:%0.2x:%0.2x \r\n",get_rtc.hour, get_rtc.minute, get_rtc.second);                
            }
            
           
            if(strcmp("conf",(char*)g_usart_rx_buf) == 0)       //读sd卡 config.ini 中的配置
            {
                //只读权限
                status = f_open(&fdst_fil, "0:/config.ini", FA_READ);
                if(status != FR_OK)
                    printf("\r\nFR_OK file not found.\r\n");
                else
                {
                    //获取ini中设定的值 
                    read_sd_Ratio_Ch0 = find_sd_value("[Ratio]\r\nCh0 = ");
                    read_sd_Limit_Ch0 = find_sd_value("[Limit]\r\nCh0 = ");
                    
                    /* 需要写入flash */
                    write_data_to_flash(read_sd_Ratio_Ch0,read_sd_Limit_Ch0);
                    Ratio_Ch0 = read_sd_Ratio_Ch0;
                    Limit_Ch0 = read_sd_Limit_Ch0;
                    printf("\r\nRatio = %g\r\n",read_sd_Ratio_Ch0);
                    printf("Limit = %g\r\n",read_sd_Limit_Ch0);
                    printf("config read success\r\n");
                }
                f_close(&fdst_fil);
            }
            
            if(strcmp("ratio",(char*)g_usart_rx_buf) == 0)       //改变 ratio 的值 
            {
                printf("\r\nRatio = %g\r\n",Ratio_Ch0); 
                printf("Input value(0~100):\r\n");
                clear_usart_buff();
                
                //log日志 ratio config
                f_open(&log_fil,log_name_buffer,FA_OPEN_ALWAYS | FA_OPEN_APPEND | FA_WRITE);
                sprintf(sprintf_buffer,"20%0.2x-%0.2x-%0.2x %0.2x:%0.2x:%0.2x ratio config\r\n",get_rtc.year, get_rtc.month, get_rtc.date,get_rtc.hour, get_rtc.minute, get_rtc.second);             
                f_write(&log_fil,sprintf_buffer,strlen(sprintf_buffer),&bw);
                f_close(&log_fil);

                
                while(1)
                {
                    
                    while((g_usart_rx_sta & 0x8000) == 0);
                    read_usart_Ratio_Ch0 = ascll_to_float((char*)g_usart_rx_buf);
                    
                    if(read_usart_Ratio_Ch0 >= 0.0f && read_usart_Ratio_Ch0 <= 100.0f )
                    //数据在范围内
                    {
                        Ratio_Ch0 = read_usart_Ratio_Ch0;
                        printf("ratio modified success\r\n");
                        printf("Ratio = %g\r\n",Ratio_Ch0);
                        
                        //log日志 ratio config success to
                        f_open(&log_fil,log_name_buffer,FA_OPEN_ALWAYS | FA_OPEN_APPEND | FA_WRITE);
                        sprintf(sprintf_buffer,"20%0.2x-%0.2x-%0.2x %0.2x:%0.2x:%0.2x ratio config success to %g\r\n",get_rtc.year, get_rtc.month, get_rtc.date,get_rtc.hour, get_rtc.minute, get_rtc.second,Ratio_Ch0);             
                        f_write(&log_fil,sprintf_buffer,strlen(sprintf_buffer),&bw);
                        f_close(&log_fil);

                        break;
                    }
                    else
                        //数据不在在范围内
                    {
                        printf("ratio invalid\r\n");
                        printf("Ratio = %g\r\n",Ratio_Ch0);
                        clear_usart_buff();
                    }
                    
                }
                
            }
            
            if(strcmp("limit",(char*)g_usart_rx_buf) == 0)       //改变 limit 的值 
            {
                printf("\r\nLimit = %g\r\n",Limit_Ch0); 
                printf("Input value(0~500):\r\n");
                clear_usart_buff();
                
                f_open(&log_fil,log_name_buffer,FA_OPEN_ALWAYS | FA_OPEN_APPEND | FA_WRITE);
                sprintf(sprintf_buffer,"20%0.2x-%0.2x-%0.2x %0.2x:%0.2x:%0.2x limit config\r\n",get_rtc.year, get_rtc.month, get_rtc.date,get_rtc.hour, get_rtc.minute, get_rtc.second);             
                f_write(&log_fil,sprintf_buffer,strlen(sprintf_buffer),&bw);
                f_close(&log_fil);
                
                while(1)
                {
                    
                    while((g_usart_rx_sta & 0x8000) == 0);
                    read_usart_Limit_Ch0 = ascll_to_float((char*)g_usart_rx_buf);
                    
                    if(read_usart_Limit_Ch0 >= 0.0f && read_usart_Limit_Ch0 <= 500.0f )
                    {
                        Limit_Ch0 = read_usart_Limit_Ch0;
                        printf("limit modified success\r\n");
                        printf("Limit = %g\r\n",Limit_Ch0);
                        
                        f_open(&log_fil,log_name_buffer,FA_OPEN_ALWAYS | FA_OPEN_APPEND | FA_WRITE);
                        sprintf(sprintf_buffer,"20%0.2x-%0.2x-%0.2x %0.2x:%0.2x:%0.2x limit config success to %g\r\n",get_rtc.year, get_rtc.month, get_rtc.date,get_rtc.hour, get_rtc.minute, get_rtc.second,Limit_Ch0);             
                        f_write(&log_fil,sprintf_buffer,strlen(sprintf_buffer),&bw);
                        f_close(&log_fil);
                        
                        break;
                    }
                    else
                    {
                        printf("limit invalid\r\n");
                        printf("Limit = %g\r\n",Limit_Ch0);
                        clear_usart_buff();
                    }
                    
                }
                
            }
            
            if(strcmp("config save",(char*)g_usart_rx_buf) == 0)
            {
                printf("\r\nRatio = %g\r\n",Ratio_Ch0);
                printf("Limit = %g\r\n",Limit_Ch0);
                //写入flash
                write_data_to_flash(Ratio_Ch0,Limit_Ch0);
                printf("save parameters to flash\r\n");
            }
            
            if(strcmp("config read",(char*)g_usart_rx_buf) == 0)
            {
                //从flash读取
                read_data_from_flash(&Ratio_Ch0,&Limit_Ch0);
                printf("\r\nread parameters from flash\r\n");
                printf("Ratio = %g\r\n",Ratio_Ch0);
                printf("Limit = %g\r\n",Limit_Ch0);
                
            }
            
            if(strcmp("start",(char*)g_usart_rx_buf) == 0)
            {
                start_work = 1;
                //log日志 sample start
                f_open(&log_fil,log_name_buffer,FA_OPEN_ALWAYS | FA_OPEN_APPEND | FA_WRITE);
                sprintf(sprintf_buffer,"20%0.2x-%0.2x-%0.2x %0.2x:%0.2x:%0.2x sample start - cycle %ds(command)\r\n",\
                get_rtc.year, get_rtc.month, get_rtc.date,get_rtc.hour, get_rtc.minute, get_rtc.second,sample_time);             
                f_write(&log_fil,sprintf_buffer,strlen(sprintf_buffer),&bw);
                f_close(&log_fil);
            }
            else if(strcmp("stop",(char*)g_usart_rx_buf) == 0)
            {
                start_work = 0;
                //log日志 sample stop
                f_open(&log_fil,log_name_buffer,FA_OPEN_ALWAYS | FA_OPEN_APPEND | FA_WRITE);
                sprintf(sprintf_buffer,"20%0.2x-%0.2x-%0.2x %0.2x:%0.2x:%0.2x sample stop(command)\r\n",\
                get_rtc.year, get_rtc.month, get_rtc.date,get_rtc.hour, get_rtc.minute, get_rtc.second);             
                f_write(&log_fil,sprintf_buffer,strlen(sprintf_buffer),&bw);
                f_close(&log_fil);
                
                
            }
            if(strcmp("hide",(char*)g_usart_rx_buf) == 0)
            {
                hide_en = 1;
                //log日志 hide
                f_open(&log_fil,log_name_buffer,FA_OPEN_ALWAYS | FA_OPEN_APPEND | FA_WRITE);
                sprintf(sprintf_buffer,"20%0.2x-%0.2x-%0.2x %0.2x:%0.2x:%0.2x hide data\r\n",\
                get_rtc.year, get_rtc.month, get_rtc.date,get_rtc.hour, get_rtc.minute, get_rtc.second);             
                f_write(&log_fil,sprintf_buffer,strlen(sprintf_buffer),&bw);
                f_close(&log_fil);
            }
            else if(strcmp("unhide",(char*)g_usart_rx_buf) == 0)
            {
                
                hide_en = 0;
                //log日志 unhide
                f_open(&log_fil,log_name_buffer,FA_OPEN_ALWAYS | FA_OPEN_APPEND | FA_WRITE);
                sprintf(sprintf_buffer,"20%0.2x-%0.2x-%0.2x %0.2x:%0.2x:%0.2x unhide data\r\n",\
                get_rtc.year, get_rtc.month, get_rtc.date,get_rtc.hour, get_rtc.minute, get_rtc.second);             
                f_write(&log_fil,sprintf_buffer,strlen(sprintf_buffer),&bw);
                f_close(&log_fil);
            }
            
            clear_usart_buff();     //清除串口的内容

        }
        
        
    }
}

void TIMER2_IRQHandler(void)
{
    if(timer_interrupt_flag_get(TIMER2, TIMER_INT_UP) == SET)
    {
        if(tim0_en)     //开始采集后，LED1 1HZ闪烁
        {  
            if(!tim0)LED1_TOGGLE();
            tim0++;
            if(tim0>=500)tim0 = 0;
        }
        else 
        {
            tim0 = 0;
            LED1_OFF();
        }
        
        if(tim1_en)     //开始采集后，采集计时
        {
            if(tim1<60000)tim1++;
        }
        else
        {
            tim1 = 0;
        }
        
        timer_interrupt_flag_clear(TIMER2, TIMER_INT_UP); // 清除中断标志
    }
}
/****************************End*****************************/

