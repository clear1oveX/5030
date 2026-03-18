/*
 * M0A21E1AC 控制 MBI5030 点亮所有 LED
 * 串口控制：'1' = 全部亮, '0' = 全部灭, 't' = 闪烁测试(仅OUT1)
 *
 * 硬件连接：
 *   SDI  -> PC1
 *   DCLK -> PD6
 *   LE   -> PC7
 *   GCLK -> PD3
 *   UART0 -> PB4(RX) PB6(TX)
 *
 * 修改记录：
 *   2025-03-17 修改 MBI5030_SetOUT1 为控制所有通道，按1点亮16路，按0熄灭全部。
 */

#include "NuMicro.h"
#include <stdio.h>
#include <string.h>

//===========================================================================
// MBI5030 引脚定义 (根据实际硬件连接修改)
//===========================================================================
#define MBI5030_SDI_PORT    PC          // 串行数据输入
#define MBI5030_SDI_PIN     BIT1        // PC1
#define MBI5030_DCLK_PORT   PD          // 数据时钟
#define MBI5030_DCLK_PIN    BIT6        // PD6
#define MBI5030_LE_PORT     PC          // 锁存使能
#define MBI5030_LE_PIN      BIT7        // PC7
#define MBI5030_GCLK_PORT   PD          // 灰阶时钟
#define MBI5030_GCLK_PIN    BIT3        // PD3

// 快捷宏
#define SDI_HIGH()          (MBI5030_SDI_PORT->DOUT |= MBI5030_SDI_PIN)
#define SDI_LOW()           (MBI5030_SDI_PORT->DOUT &= ~MBI5030_SDI_PIN)
#define DCLK_HIGH()         (MBI5030_DCLK_PORT->DOUT |= MBI5030_DCLK_PIN)
#define DCLK_LOW()          (MBI5030_DCLK_PORT->DOUT &= ~MBI5030_DCLK_PIN)
#define LE_HIGH()           (MBI5030_LE_PORT->DOUT |= MBI5030_LE_PIN)
#define LE_LOW()            (MBI5030_LE_PORT->DOUT &= ~MBI5030_LE_PIN)
#define GCLK_HIGH()         (MBI5030_GCLK_PORT->DOUT |= MBI5030_GCLK_PIN)
#define GCLK_LOW()          (MBI5030_GCLK_PORT->DOUT &= ~MBI5030_GCLK_PIN)

//===========================================================================
// 延时函数 (约1us @ 48MHz)
//===========================================================================
void Delay_us(uint32_t us)
{
    while(us--) {
        __NOP(); __NOP(); __NOP(); __NOP();
        __NOP(); __NOP(); __NOP(); __NOP();
        __NOP(); __NOP(); __NOP(); __NOP();
        __NOP(); __NOP(); __NOP(); __NOP();
        __NOP(); __NOP(); __NOP(); __NOP();
        __NOP(); __NOP(); __NOP(); __NOP();
        __NOP(); __NOP(); __NOP(); __NOP();
        __NOP(); __NOP(); __NOP(); __NOP();
        __NOP(); __NOP(); __NOP(); __NOP();
        __NOP(); __NOP(); __NOP(); __NOP();
        __NOP(); __NOP(); __NOP(); __NOP();
        __NOP(); __NOP(); __NOP(); __NOP();
    }
}

//===========================================================================
// MBI5030 底层通信函数
//===========================================================================

// 发送一位数据
void MBI5030_SendBit(uint8_t bit)
{
    if(bit)
        SDI_HIGH();
    else
        SDI_LOW();
    
    Delay_us(1);
    DCLK_HIGH();        // DCLK 上升沿锁存数据
    Delay_us(1);
    DCLK_LOW();
    Delay_us(1);
}

// 发送16位数据 (MSB first)
void MBI5030_SendWord(uint16_t data)
{
    int8_t i;
    for(i = 15; i >= 0; i--) {
        MBI5030_SendBit((data >> i) & 0x01);
    }
}

// 数据栓锁 (Data Latch) - LE高电平期间0-1个DCLK上升沿
void MBI5030_DataLatch(void)
{
    LE_HIGH();
    Delay_us(1);
    // 0-1个DCLK，这里不发DCLK
    LE_LOW();
    Delay_us(1);
}

// 整体栓锁 (Global Latch) - LE高电平期间2-3个DCLK上升沿
void MBI5030_GlobalLatch(void)
{
    uint8_t i;
    LE_HIGH();
    Delay_us(1);
    // 发送2个DCLK上升沿
    for(i = 0; i < 2; i++) {
        DCLK_HIGH();
        Delay_us(1);
        DCLK_LOW();
        Delay_us(1);
    }
    LE_LOW();
    Delay_us(1);
}

// 写入状态缓存器 (Write Configuration) - 10-11个DCLK
void MBI5030_WriteConfig(uint16_t config)
{
    uint8_t i;
    
    // 先发送配置数据
    MBI5030_SendWord(config);
    
    // 10-11个DCLK的LE脉冲
    LE_HIGH();
    Delay_us(1);
    for(i = 0; i < 10; i++) {
        DCLK_HIGH();
        Delay_us(1);
        DCLK_LOW();
        Delay_us(1);
    }
    LE_LOW();
    Delay_us(1);
}

// 发送一个GCLK时钟 (用于PWM计数)
void MBI5030_SendGCLK(void)
{
    GCLK_HIGH();
    Delay_us(1);
    GCLK_LOW();
    Delay_us(1);
}

// 发送多个GCLK
void MBI5030_SendGCLKs(uint32_t count)
{
    while(count--) {
        MBI5030_SendGCLK();
    }
}

//===========================================================================
// MBI5030 初始化
//===========================================================================
void MBI5030_Init(void)
{
    uint8_t i;   // 声明移至函数开头

    // GPIO初始化为输出
    GPIO_SetMode(MBI5030_SDI_PORT, MBI5030_SDI_PIN, GPIO_MODE_OUTPUT);
    GPIO_SetMode(MBI5030_DCLK_PORT, MBI5030_DCLK_PIN, GPIO_MODE_OUTPUT);
    GPIO_SetMode(MBI5030_LE_PORT, MBI5030_LE_PIN, GPIO_MODE_OUTPUT);
    GPIO_SetMode(MBI5030_GCLK_PORT, MBI5030_GCLK_PIN, GPIO_MODE_OUTPUT);
    
    // 初始状态
    SDI_LOW();
    DCLK_LOW();
    LE_LOW();
    GCLK_LOW();
    
    Delay_us(100);
    
    printf("MBI5030 GPIO Init OK\r\n");
    
    // 配置状态缓存器 - 16位PWM模式，自动同步
    // Bit[15:F]=0, Bit[14:E]=0, Bit[13:D]=0(16bit), Bit[12:C]=0(S-PWM mode0)
    // Bit[11:B]=0, Bit[10:A]=0(自动同步), Bit[9:2]=电流增益(默认0xAB), Bit[1:0]=00
    // 默认配置: 0x00AB (16位PWM, 自动同步, 默认增益)
    MBI5030_WriteConfig(0x00AB);
    printf("MBI5030 Config Written\r\n");
    
    // 初始全部关闭 (OUT0-OUT15 = 0)
    for(i = 0; i < 16; i++) {
        MBI5030_SendWord(0x0000);   // 16位灰阶数据 = 0 (全灭)
        MBI5030_DataLatch();
    }
    MBI5030_GlobalLatch();
    
    printf("MBI5030 Init Complete\r\n");
}

//===========================================================================
// 通道控制函数
//===========================================================================

// 设置指定通道的亮度 (0-65535, 16位PWM)
// channel: 0-15, brightness: 0-65535
void MBI5030_SetChannelPWM(uint8_t channel, uint16_t brightness)
{
    uint8_t i;
    
    // 根据MBI5030数据手册，需要按逆序发送 (OUT15到OUT0)
    // 或者根据F位设置决定顺序，这里假设F=0，需要15次数据栓锁+1次整体栓锁
    
    // 简单方法：直接发送16个通道的数据
    for(i = 0; i < 16; i++) {
        if(i == channel) {
            MBI5030_SendWord(brightness);   // 目标通道设置亮度
        } else {
            MBI5030_SendWord(0x0000);       // 其他通道关闭
        }
        MBI5030_DataLatch();                // 每个通道数据栓锁
    }
    MBI5030_GlobalLatch();                  // 最后整体栓锁更新输出
    
    // 发送足够的GCLK来完成一个PWM周期 (16位需要65536个GCLK，但S-PWM模式下可以优化)
    // 实际应用中GCLK应该持续提供，这里简化处理
}

// 控制所有16个通道亮/灭 (0xFFFF全亮，0x0000全灭)
void MBI5030_SetAll(uint8_t on)
{
    uint8_t i;
    uint16_t out_val = on ? 0xFFFF : 0x0000;
    
    // 发送16个通道的数据 (OUT15到OUT0)
    for(i = 0; i < 16; i++) {
        MBI5030_SendWord(out_val);   // 所有通道设为相同值
        MBI5030_DataLatch();
    }
    MBI5030_GlobalLatch();
    
    printf("All channels %s\r\n", on ? "ON" : "OFF");
}

// 持续提供GCLK的PWM刷新 (需要在主循环或定时器中调用)
void MBI5030_RefreshPWM(void)
{
    // 发送一个GCLK，驱动PWM计数器
    MBI5030_SendGCLK();
}

//===========================================================================
// 串口初始化 (UART0) - 使用 PB4(RX) PB6(TX)
//===========================================================================
void UART0_Init(void)
{
    /* 复位 UART0 模块 */
    SYS_ResetModule(UART0_RST);
    /* 配置 UART0: 波特率 115200, 8数据位, 无校验, 1停止位 */
    UART_Open(UART0, 115200);
}

//===========================================================================
// 系统时钟初始化
//===========================================================================
void SYS_Init(void)
{
    /* 解锁受保护的寄存器 */
    SYS_UnlockReg();

    /* 使能内部 48MHz RC 振荡器 (HIRC) */
    CLK_EnableXtalRC(CLK_PWRCTL_HIRCEN_Msk);
    /* 等待 HIRC 时钟稳定 */
    CLK_WaitClockReady(CLK_STATUS_HIRCSTB_Msk);

    /* 选择 HCLK 时钟源为 HIRC，配置 HCLK 分频器为 1 */
    CLK_SetHCLK(CLK_CLKSEL0_HCLKSEL_HIRC, CLK_CLKDIV0_HCLK(1));

    /* 使能 UART0 时钟 */
    CLK_EnableModuleClock(UART0_MODULE);
    /* 选择 UART0 时钟源 */
    CLK_SetModuleClock(UART0_MODULE, CLK_CLKSEL1_UART0SEL_HIRC, CLK_CLKDIV0_UART0(1));

    /* 更新 System Core Clock 变量 */
    SystemCoreClockUpdate();

    /* 配置 UART0 的多功能引脚 (PB.4 为 TXD, PB.6 为 RXD) */
    SYS->GPB_MFP1 = (SYS->GPB_MFP1 & ~(SYS_GPB_MFP1_PB4MFP_Msk | SYS_GPB_MFP1_PB6MFP_Msk)) |
                    (SYS_GPB_MFP1_PB4MFP_UART0_TXD | SYS_GPB_MFP1_PB6MFP_UART0_RXD);

    /* 锁定受保护的寄存器 */
    SYS_LockReg();
}

//===========================================================================
// 主函数
//===========================================================================
int main(void)
{
    uint8_t ch;
    uint8_t led_state = 0;
    uint32_t toggle_cnt = 0;
    uint8_t i;   // 用于闪烁循环
    
    // 系统初始化
    SYS_Init();
    
    // 串口初始化
    UART0_Init();
    
    printf("\r\n========================================\r\n");
    printf("   M0A21E1AC + MBI5030 LED Control\r\n");
    printf("========================================\r\n");
    printf("Commands:\r\n");
    printf("  '1' - Turn ON  ALL 16 channels\r\n");
    printf("  '0' - Turn OFF ALL 16 channels\r\n");
    printf("  't' - Toggle mode (blink) on OUT1 only\r\n");
    printf("  'h' - High brightness (PWM max) on OUT1\r\n");
    printf("  'l' - Low brightness (PWM half) on OUT1\r\n");
    printf("========================================\r\n");
    
    // MBI5030初始化
    MBI5030_Init();
    
    // 初始状态：全部关闭
    MBI5030_SetAll(0);
    
    while(1) {
        // 检查串口接收
        if(UART_IS_RX_READY(UART0)) {
            ch = UART_READ(UART0);
            UART_WRITE(UART0, ch);  // 回显
            
            switch(ch) {
                case '1':
                    led_state = 1;
                    MBI5030_SetAll(1);
                    printf(" -> ALL LED ON\r\n");
                    break;
                    
                case '0':
                    led_state = 0;
                    MBI5030_SetAll(0);
                    printf(" -> ALL LED OFF\r\n");
                    break;
                    
                case 't':
                case 'T':
                    printf(" -> Toggle mode (auto blink on OUT1)\r\n");
                    // 闪烁测试模式（仅OUT1闪烁）
                    for(i = 0; i < 10; i++) {
                        MBI5030_SetChannelPWM(1, 0xFFFF);  // 只亮OUT1
                        CLK_SysTickDelay(500000);
                        MBI5030_SetChannelPWM(1, 0x0000);  // 只灭OUT1
                        CLK_SysTickDelay(500000);
                    }
                    printf(" -> Blink test done\r\n");
                    break;
                    
                case 'h':
                case 'H':
                    printf(" -> Full brightness PWM on OUT1\r\n");
                    MBI5030_SetChannelPWM(1, 0xFFFF);  // OUT1最大亮度
                    break;
                    
                case 'l':
                case 'L':
                    printf(" -> Half brightness PWM on OUT1\r\n");
                    MBI5030_SetChannelPWM(1, 0x7FFF);  // OUT1半亮度
                    break;
                    
                default:
                    printf(" -> Unknown cmd\r\n");
                    break;
            }
        }
        
        // 持续发送GCLK以维持PWM输出 (简化处理，实际应用建议用定时器)
        MBI5030_RefreshPWM();
        
        // 简单的软件闪烁功能 (如果不需要可以删除)
        toggle_cnt++;
        if(toggle_cnt > 0xFFFF) {
            toggle_cnt = 0;
        }
    }
}