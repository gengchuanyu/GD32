/************************************************************
 * 版权：2025CIMC Copyright。 
 * 文件：led.c
 * 作者: Lingyu Meng
 * 平台: 2025CIMC IHD-V04
 * 版本: Lingyu Meng     2025/2/16     V0.01    original
************************************************************/

/************************* 头文件 *************************/

#include "ADC.h"

/************************ 全局变量定义 ************************/


// ADC1 + PC0 初始化 (PC0 = ADC_CHANNEL_10)
void ADC_PC0_Init(void)
{
    // 1. 开时钟
    rcu_periph_clock_enable(RCU_GPIOC);   // GPIOC 时钟
    rcu_periph_clock_enable(RCU_ADC1);    // ADC1 时钟

    // 2. 配置 PC0 为 模拟输入模式（新版标准库写法）
    gpio_mode_set(GPIOC, GPIO_MODE_ANALOG, GPIO_PUPD_NONE, GPIO_PIN_0);

    // 3. ADC 复位
    adc_deinit();

    // 4. ADC 时钟配置（APB2 分频，最大不超过 36MHz）
    adc_clock_config(ADC_ADCCK_PCLK2_DIV8);  // 240M/2/8=15MHz，安全稳定

//    adc_special_function_config(RCU_ADC1,ADC_SCAN_MODE,ENABLE);
//    // 5. ADC 工作模式配置
//    adc_mode_config(ADC_MODE_FREE);

    // 6. 分辨率、对齐、转换模式
    adc_resolution_config(ADC1, ADC_RESOLUTION_12B);
    adc_data_alignment_config(ADC1, ADC_DATAALIGN_RIGHT);
    adc_special_function_config(ADC1, ADC_CONTINUOUS_MODE, DISABLE);
    adc_special_function_config(ADC1, ADC_SCAN_MODE, DISABLE);

    // 7. 通道配置：PC0 = ADC_CHANNEL_10
    adc_routine_channel_config(ADC1, 0, ADC_CHANNEL_10, ADC_SAMPLETIME_144);

    // 8. 使能 ADC
    adc_enable(ADC1);
    
    // 开机稳定时间
    delay_1ms(10);
}

// 读取 PC0 模拟值 (0~4095)
uint16_t ADC_Read_PC0(void)
{
    // 软件触发转换
    adc_software_trigger_enable(ADC1, ADC_ROUTINE_CHANNEL);
    
    // 等待转换结束
    while(adc_flag_get(ADC1, ADC_FLAG_EOC) == RESET);
    
    // 清除标志
    adc_flag_clear(ADC1, ADC_FLAG_EOC);
    
    // 读取结果
    return adc_routine_data_read(ADC1);
}



/****************************End*****************************/

