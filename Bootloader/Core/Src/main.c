/**
  ******************************************************************************
	WeAct 微行创新 
	>> 标准库实例例程
  ******************************************************************************
  */

/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "tim.h"
#include "Gpio.h"
#include "Debug.h"
#include "elog.h"
#include "Boot_Manager.h"
#include "USART.h"
#include "Flash.h"
#include "Ymodem.h"
#include "common.h"
// 全局定义 STM32F411xE 或者 STM32F401xx
// 当前定义 STM32F411xE

// STM32F411 外部晶振25Mhz，考虑到USB使用，内部频率设置为96Mhz
// 需要100mhz,自行修改system_stm32f4xx.c

/** @addtogroup Template_Project
  * @{
  */

/* Private typedef -----------------------------------------------------------*/
/* Private define ------------------------------------------------------------*/
/* Private macro -------------------------------------------------------------*/
/* Private variables ---------------------------------------------------------*/
static __IO uint32_t uwTimingDelay;
RCC_ClocksTypeDef RCC_Clocks;

/* Private function prototypes -----------------------------------------------*/

/* Private functions ---------------------------------------------------------*/
 /*
  *power by WeAct Studio
  *The board with `WeAct` Logo && `version number` is our board, quality guarantee. 
  *For more information please visit: https://github.com/WeActTC/MiniF4-STM32F4x1
  *更多信息请访问：https://gitee.com/WeActTC/MiniF4-STM32F4x1
  */
/**
  * @brief  Main program
  * @param  None
  * @retval None
  */
int32_t fil_size = 0;
uint8_t au8_test[1024]; 
int main(void)
{
	/* Enable Clock Security System(CSS): this will generate an NMI exception
     when HSE clock fails *****************************************************/
  RCC_ClockSecuritySystemCmd(ENABLE);
	
 /*!< At this stage the microcontroller clock setting is already configured, 
       this is done through SystemInit() function which is called from startup
       files before to branch to application main.
       To reconfigure the default setting of SystemInit() function, 
       refer to system_stm32f4xx.c file */

  /* SysTick end of count event each 1ms */
  SystemCoreClockUpdate();
  RCC_GetClocksFreq(&RCC_Clocks);
  SysTick_Config(RCC_Clocks.HCLK_Frequency / 1000);
  /* Add your application code here */
  /* Insert 50 ms delay */
  //Delay(50);
	Key_IO_Init();
	Led_IO_Init();
  //TIM_Config();
	USART1_Init();
	app_elog_init();
  log_a("This is Bootloader (AES-256 + Ymodem OTA)!");

  /* LED 快闪 2 下提示进入 Bootloader */
  for (uint8_t i = 0; i < 2; i++)
  {
    LED_ON;
    Delay(60);
    LED_OFF;
    Delay(60);
  }

  /* 2 秒启动窗口：按住 PA0 按键，或串口发送 'U'/'u'，或 Run 区无合法 APP -> 进入 OTA 升级 */
  uint8_t enter_ota = 0;
  if (Key_Scan())
  {
    log_i("OTA trigger: PA0 key pressed");
    enter_ota = 1;
  }
  else
  {
    uint8_t rx_ch = 0;
    for (uint16_t ms = 0; ms < 2000; ms++)
    {
      if (SerialKeyPressed(&rx_ch) && (rx_ch == 'u' || rx_ch == 'U'))
      {
        log_i("OTA trigger: UART 'U' command received");
        enter_ota = 1;
        break;
      }
      if (GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_0) == Bit_RESET)
      {
        if (Key_Scan())
        {
          log_i("OTA trigger: PA0 key pressed during boot window");
          enter_ota = 1;
          break;
        }
      }
      Delay(1);
    }
  }

  if (!enter_ota && IsValidApp())
  {
    JumpToApp();
  }

  /* 进入加密 OTA 接收与解密搬运循环（USART1 专供 Ymodem，调试日志走 RTT，物理隔离） */
  while (1)
  {
    LED_ON;
    log_i("Waiting Ymodem encrypted firmware (.mxxx) -> Back(0x%08lX)...",
          (unsigned long)BackApplicationAddress);
    fil_size = Ymodem_Receive(au8_test);
    if (fil_size > 0)
    {
      log_i("Ymodem received %ld bytes into Back area, start AES-256 decrypt...",
            (long)fil_size);
      if (0 == BackToApp(fil_size))
      {
        LED_OFF;
        JumpToApp();
      }
      else
      {
        log_e("BackToApp failed! Retry OTA...");
      }
    }
    else
    {
      log_w("Ymodem receive aborted/timeout (ret=%ld)", (long)fil_size);
    }
    LED_OFF;
    Delay(200);
  }
}

/**
  * @brief  Inserts a delay time.
  * @param  nTime: specifies the delay time length, in milliseconds.
  * @retval None
  */
void Delay(__IO uint32_t nTime)
{ 
  uwTimingDelay = nTime;

  while(uwTimingDelay != 0);
}

/**
  * @brief  Decrements the TimingDelay variable.
  * @param  None
  * @retval None
  */
void TimingDelay_Decrement(void)
{
  if (uwTimingDelay != 0x00)
  { 
    uwTimingDelay--;
  }
}

#ifdef  USE_FULL_ASSERT

/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t* file, uint32_t line)
{ 
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */

  /* Infinite loop */
  while (1)
  {
  }
}
#endif

/**
  * @}
  */


/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
