#ifndef __DELAY_H
#define __DELAY_H 			   
#include "mh242x.h" 	  
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define PRINTF_LOG 	printf
#define PRINTF_CHECK_LOG 	//printf

void Delay_Init(void);
void Delay_Ms(uint16_t nms);
void Delay_Us(uint32_t nus);

#endif
