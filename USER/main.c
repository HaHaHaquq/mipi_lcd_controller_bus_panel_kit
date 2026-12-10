#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "delay.h"
#include "mh242x.h"
#include "syscalc.h"
#include "lcd_if.h"
#include "board_lcd.h"
#include "vscode_demo.h"

/* Set to 0 to return to the original four-color cycle. */
#define LCD_DEMO_VSCODE 1

USART_TypeDef* USART_TEST = USART1;
//extern const unsigned char gImage_cust[259200];

void UART_Configuration(uint32_t bound);
void RCC_ClkConfiguration(void);
void NVIC_Configuration(void);
int main(void)
{	
	RCC_ClocksTypeDef clocks;
	
	RCC_ClkConfiguration();
	
	Delay_Init();
	
	NVIC_Configuration();
	UART_Configuration(115200);
	
	RCC_GetClocksFreq(&clocks);

	PRINTF_LOG("\n");
	PRINTF_LOG("SYSCLK: %luHz, HCLK: %luHz, PCLK1: %luHz, PCLK2: %luHz\n",
	(unsigned long)clocks.SYSCLK_Frequency, (unsigned long)clocks.HCLK_Frequency,
	(unsigned long)clocks.PCLK1_Frequency, (unsigned long)clocks.PCLK2_Frequency);
	
	lcd_panel_t *lcd = board_lcd_open();
	lcd_err_t lcd_result = lcd_init(lcd);
	if (lcd_result != LCD_OK)
	{
		PRINTF_LOG("LCD init failed, result=%d\n", (int)lcd_result);
		while (1) Delay_Ms(1000);
	}

#if LCD_DEMO_VSCODE
	if (lcd_result == LCD_OK) lcd_result = vscode_demo_start(lcd);
	PRINTF_LOG("VS Code animation init=%d\n", (int)lcd_result);
	while (lcd_result == LCD_OK)
	{
		Delay_Ms(20);
		lcd_result = vscode_demo_tick(20);
	}
	PRINTF_LOG("LCD animation stopped, result=%d\n", (int)lcd_result);
	while (1) Delay_Ms(1000);
#else

	while (1)
	{
		PRINTF_LOG("FILL WHITE 0xFFFF\n");
		lcd_fill_rect(lcd, 0, 0, lcd->info->width, lcd->info->height, 0xFFFF);
		Delay_Ms(2000);

		PRINTF_LOG("FILL RED   0xF800\n");
		lcd_fill_rect(lcd, 0, 0, lcd->info->width, lcd->info->height, 0xF800);
		Delay_Ms(2000);

		PRINTF_LOG("FILL GREEN 0x07E0\n");
		lcd_fill_rect(lcd, 0, 0, lcd->info->width, lcd->info->height, 0x07E0);
		Delay_Ms(2000);

		PRINTF_LOG("FILL BLUE  0x001F\n");
		lcd_fill_rect(lcd, 0, 0, lcd->info->width, lcd->info->height, 0x001F);
		Delay_Ms(2000);
	}
#endif
}

void RCC_ClkConfiguration(void)
{
	RCC_DeInit();

	RCC_HSEConfig(RCC_HSE_ON);
	while(RCC_GetFlagStatus(RCC_FLAG_HSERDY) == RESET);
	
	RCC_PLLCmd(DISABLE);
	while(RCC_GetFlagStatus(RCC_FLAG_PLLRDY) == SET);
	
	FLASH->ACR = FLASH_ACR_PRFTEN | FLASH_ACR_ICEN | FLASH_ACR_DCEN | FLASH_ACR_LATENCY_7WS;

	RCC_PLLConfig(RCC_PLLSource_HSE,25,(216*2),2,10);

	RCC_PLLCmd(ENABLE);
	while(RCC_GetFlagStatus(RCC_FLAG_PLLRDY) == RESET);

	RCC_SYSCLKConfig(RCC_SYSCLKSource_PLLCLK);

	RCC_HCLKConfig(RCC_SYSCLK_Div1);
	RCC_PCLK1Config(RCC_HCLK_Div2);
	RCC_PCLK2Config(RCC_HCLK_Div1);
	
	RCC_LSICmd(ENABLE);
	while(RCC_GetFlagStatus(RCC_FLAG_LSIRDY) == RESET);
	RCC_HSICmd(ENABLE);
	while(RCC_GetFlagStatus(RCC_FLAG_HSIRDY) == RESET);
}

void UART_Configuration(uint32_t bound)
{
	GPIO_InitTypeDef GPIO_InitStructure;
	USART_InitTypeDef USART_InitStructure;

	RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1,ENABLE);
	RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA,ENABLE);

	GPIO_PinAFConfig(GPIOA,GPIO_PinSource9,GPIO_AF_USART1);
	GPIO_PinAFConfig(GPIOA,GPIO_PinSource10,GPIO_AF_USART1);
	
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_10|GPIO_Pin_9; 
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
	GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
	GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_UP;	
	GPIO_Init(GPIOA, &GPIO_InitStructure);
	
	USART_InitStructure.USART_BaudRate = bound;
	USART_InitStructure.USART_WordLength = USART_WordLength_8b;
	USART_InitStructure.USART_StopBits = USART_StopBits_1;
	USART_InitStructure.USART_Parity = USART_Parity_No;
	USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
	USART_InitStructure.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;

	USART_ITConfig(USART_TEST, USART_IT_RXNE, ENABLE);
	
	USART_SWAPPinCmd(USART_TEST,ENABLE);
	
	USART_Init(USART_TEST, &USART_InitStructure);
	USART_Cmd(USART_TEST, ENABLE);
}

void NVIC_Configuration(void)
{
	NVIC_InitTypeDef NVIC_InitStructure;
	
	NVIC_InitStructure.NVIC_IRQChannel = UART4_IRQn;
	NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 0;
	NVIC_InitStructure.NVIC_IRQChannelSubPriority = 0;
	NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
	NVIC_Init(&NVIC_InitStructure);	
}

void UART4_IRQHandler(void)
{
	uint16_t cmd;
	if(USART_GetITStatus(USART_TEST, USART_IT_RXNE) != RESET)
	{
		cmd = USART_ReceiveData(USART_TEST);
		PRINTF_LOG("accept char :%c\n",cmd);
	}
}

int SER_PutChar (int ch)
{
	while(!USART_GetFlagStatus(USART_TEST,USART_FLAG_TC));
	USART_SendData(USART_TEST, (uint8_t) ch);

	return ch;
}

int fputc(int c, FILE *f)
{
	/* Place your implementation of fputc here */
	/* e.g. write a character to the USART */
	if (c == '\n')
	{
		SER_PutChar('\r');
	}
	return (SER_PutChar(c));
}

/**
  * @}
  */ 

