/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32f1xx_hal.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define LDR1_Pin GPIO_PIN_0
#define LDR1_GPIO_Port GPIOA
#define LDR2_Pin GPIO_PIN_1
#define LDR2_GPIO_Port GPIOA
#define LDR3_Pin GPIO_PIN_2
#define LDR3_GPIO_Port GPIOA
#define LDR4_Pin GPIO_PIN_3
#define LDR4_GPIO_Port GPIOA
#define LDR5_Pin GPIO_PIN_4
#define LDR5_GPIO_Port GPIOA
#define LDR6_Pin GPIO_PIN_5
#define LDR6_GPIO_Port GPIOA
#define STREET_Pin GPIO_PIN_6
#define STREET_GPIO_Port GPIOA
#define PIR1_Pin GPIO_PIN_7
#define PIR1_GPIO_Port GPIOA
#define PIR2_Pin GPIO_PIN_0
#define PIR2_GPIO_Port GPIOB
#define PIR3_Pin GPIO_PIN_1
#define PIR3_GPIO_Port GPIOB
#define PIR4_Pin GPIO_PIN_10
#define PIR4_GPIO_Port GPIOB
#define PIR5_Pin GPIO_PIN_11
#define PIR5_GPIO_Port GPIOB
#define PIR6_Pin GPIO_PIN_12
#define PIR6_GPIO_Port GPIOB
#define OW4_Pin GPIO_PIN_13
#define OW4_GPIO_Port GPIOB
#define OW5_Pin GPIO_PIN_14
#define OW5_GPIO_Port GPIOB
#define OW6_Pin GPIO_PIN_15
#define OW6_GPIO_Port GPIOB
#define RS_DIR_Pin GPIO_PIN_8
#define RS_DIR_GPIO_Port GPIOA
#define SELECT_Pin GPIO_PIN_4
#define SELECT_GPIO_Port GPIOB
#define OW1_Pin GPIO_PIN_5
#define OW1_GPIO_Port GPIOB
#define OW2_Pin GPIO_PIN_8
#define OW2_GPIO_Port GPIOB
#define OW3_Pin GPIO_PIN_9
#define OW3_GPIO_Port GPIOB

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
