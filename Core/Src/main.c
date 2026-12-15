/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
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
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "stm32g4xx_hal_def.h"
#include "stm32g4xx_hal_uart.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdbool.h>
#include <stddef.h>

#define CBUF_SIZE 64
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

typedef enum{
  SOF_0,
  SOF_1,
  LENGTH,
  PAYLOAD
} Uart_ParseStatus_Typedef;

typedef struct {
  volatile uint8_t buffer[CBUF_SIZE]; // default size 
  volatile size_t head;
  volatile size_t tail;
} Circular_Buffer_TypeDef;

uint8_t uart_rx_buffer[1];

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
UART_HandleTypeDef hlpuart1;

/* USER CODE BEGIN PV */
Circular_Buffer_TypeDef cbuf;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_LPUART1_UART_Init(void);
/* USER CODE BEGIN PFP */

void service_blinking_led(uint32_t period);
static int hex_to_u16(const uint8_t *buffer, size_t buffer_size, uint16_t *u16_num);

void cbuf_init();
int cbuf_add(uint8_t item);
int cbuf_pop(uint8_t *item);
size_t cbuf_size();

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_LPUART1_UART_Init();
  /* USER CODE BEGIN 2 */

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */

  // Start searching for SOF + Length
  cbuf_init();
  HAL_UART_Receive_IT(&hlpuart1, uart_rx_buffer, 1);

  static uint8_t payload_msg_buffer[0xFFF];
  static uint16_t payload_length = 0;
  static uint16_t payload_idx = 0;

  static Uart_ParseStatus_Typedef status = SOF_0;
  static uint8_t byte_recv;

  static uint8_t length_buf[5]; // Up to 3 hex digits, but give some buffer
  static size_t length_buf_idx = 0;

  static int ret_code;
  static bool reset_state_machine = false;


  while (1)
  {
    /* USER CODE END WHILE */
    
    if(cbuf_size() > 0){
      ret_code = cbuf_pop(&byte_recv);
      if(ret_code != 0){
        status = SOF_0; // restart from scratch
      }
      else{
        switch (status) {
          case SOF_0:
            if(byte_recv == 0x24){
              status = SOF_1;
            } else{
              reset_state_machine = true;
            }
            break;
          case SOF_1:
            if(byte_recv == 0x25){
              status = LENGTH;
              length_buf_idx = 0;
            } else {
              reset_state_machine = true;
            }
            break;
          case LENGTH:
            if(byte_recv == 0x2C){
              if(hex_to_u16(length_buf, length_buf_idx, &payload_length) == 0){
                status = PAYLOAD;
                payload_idx = 0;

                if(payload_length == 0){ // nothing to send over
                  reset_state_machine = true;
                }
              }
              else{
                reset_state_machine = true;
              }
            } else if (length_buf_idx >= 3){ // More than 3 digits in buffer
              reset_state_machine = true;
            } else{
              length_buf[length_buf_idx++] = byte_recv;
            }
            break;
          case PAYLOAD:
            if(payload_idx < payload_length){
              payload_msg_buffer[payload_idx++] = byte_recv;
            }
            
            // Check if all bytes have been recv
            if(payload_idx == payload_length){
              HAL_UART_Transmit(&hlpuart1, payload_msg_buffer, payload_length, 0xFFF);
              reset_state_machine = true;
            }

            break;

          default:
            break;        
        }
      }



      if(reset_state_machine){
        status = SOF_0;
        reset_state_machine = false;
      }

    }
    
    /* USER CODE BEGIN 3 */
    service_blinking_led(30);
    for(volatile int i = 0; i < 5000; i++); 
    

  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1_BOOST);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = RCC_PLLM_DIV6;
  RCC_OscInitStruct.PLL.PLLN = 85;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV2;
  RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief LPUART1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_LPUART1_UART_Init(void)
{

  /* USER CODE BEGIN LPUART1_Init 0 */

  /* USER CODE END LPUART1_Init 0 */

  /* USER CODE BEGIN LPUART1_Init 1 */

  /* USER CODE END LPUART1_Init 1 */
  hlpuart1.Instance = LPUART1;
  hlpuart1.Init.BaudRate = 115200;
  hlpuart1.Init.WordLength = UART_WORDLENGTH_8B;
  hlpuart1.Init.StopBits = UART_STOPBITS_1;
  hlpuart1.Init.Parity = UART_PARITY_NONE;
  hlpuart1.Init.Mode = UART_MODE_TX_RX;
  hlpuart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  hlpuart1.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  hlpuart1.Init.ClockPrescaler = UART_PRESCALER_DIV1;
  hlpuart1.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&hlpuart1) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetTxFifoThreshold(&hlpuart1, UART_TXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetRxFifoThreshold(&hlpuart1, UART_RXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_DisableFifoMode(&hlpuart1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN LPUART1_Init 2 */

  /* USER CODE END LPUART1_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOF_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin : PB1_Pin */
  GPIO_InitStruct.Pin = PB1_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(PB1_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : LD2_Pin */
  GPIO_InitStruct.Pin = LD2_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(LD2_GPIO_Port, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

void service_blinking_led(uint32_t period){
  static uint32_t time_last_blink = 0;

  if(HAL_GetTick() - time_last_blink > period){
    HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_5);
    time_last_blink = HAL_GetTick();
  }
  
}

/**
 * @brief 
 * 
 * @param buffer 
 * @param buffer_size 
 * @param u16_num 
 * @return int 0 if ok, -1 if failed
 */
static int hex_to_u16(const uint8_t *buffer, size_t buffer_size, uint16_t *u16_num) {
    uint16_t value = 0;
    for (size_t i = 0; i < buffer_size; i++) {
        uint8_t c = buffer[i];
        if      (c >= '0' && c <= '9') c -= '0';
        else if (c >= 'A' && c <= 'F') c -= 'A' - 10;
        else if (c >= 'a' && c <= 'f') c -= 'a' - 10;
        else return -1;                 // not a hex digit
        value = (value << 4) | c;
    }
    *u16_num = value;
    return 0;
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  cbuf_add(uart_rx_buffer[0]);
	HAL_UART_Receive_IT(&hlpuart1, uart_rx_buffer, 1);
}


void cbuf_init(){
  for(size_t i = 0; i < CBUF_SIZE; i++){
    cbuf.buffer[i] = 0;
  }

  cbuf.head = 0;
  cbuf.tail = 0;
}

int cbuf_add(uint8_t item){
  if( (cbuf.head + 1)%CBUF_SIZE == cbuf.tail){
    return -1;
  }

  cbuf.buffer[cbuf.head]  = item;

  cbuf.head = (cbuf.head+1)%CBUF_SIZE;

  return 0;
} 

int cbuf_pop(uint8_t *item){
  if(cbuf.head == cbuf.tail){
    return -1;
  }

  *item = cbuf.buffer[cbuf.tail];

  cbuf.tail = (cbuf.tail+1)%CBUF_SIZE;

  return 0;
}

size_t cbuf_size(){
  return(cbuf.head + CBUF_SIZE - cbuf.tail) % CBUF_SIZE;
}

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
