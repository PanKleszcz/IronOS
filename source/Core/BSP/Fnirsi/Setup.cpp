/*
 * Setup.cpp
 *
 *  Created on: 29Aug.,2017
 *      Author: Ben V. Brown
 */
#include "Setup.h"
#include "BSP.h"
#include "Pins.h"
#include "SPI_Wrapper.hpp"
#include "cmsis_os.h"
#include "configuration.h"
#include "n32l40x.h"
#include "n32l40x_dma.h"
#include "n32l40x_tim.h"
#include <stdint.h>

static void clockInit(void) {

  RCC_DeInit();

  RCC->CTRL |= RCC_CTRL_HSIEN;
  while ((RCC->CTRL & RCC_CTRL_HSIRDF) != RCC_CTRL_HSIRDF)
    ;

  // HSI 16MHz / 2 * 8 -> 64MHz
  RCC_ConfigPll(RCC_PLL_HSI_PRE_DIV2, RCC_PLL_MUL_8, RCC_PLLDIVCLK_DISABLE);
  RCC->CTRL |= RCC_CTRL_PLLEN;
  while ((RCC->CTRL & RCC_CTRL_PLLRDF) != RCC_CTRL_PLLRDF)
    ;

  RCC->CFG |= RCC_CFG_AHBPRES_DIV1;  // AHB 64MHz
  RCC->CFG |= RCC_CFG_APB1PRES_DIV4; // APB1 16MHz
  RCC->CFG |= RCC_CFG_APB2PRES_DIV2; // APB2 32MHz

  FLASH->AC &= (uint32_t)((uint32_t)~FLASH_AC_LATENCY);
  FLASH->AC |= (uint32_t)(FLASH_AC_LATENCY_1); // 1 wait state for 32MHz to 64MHz

  RCC->CFG &= (uint32_t)((uint32_t)~(RCC_CFG_SCLKSW));
  RCC->CFG |= (uint32_t)RCC_CFG_SCLKSW_PLL;
  while ((RCC->CFG & RCC_CFG_SCLKSTS) != RCC_CFG_SCLKSTS_PLL) {
  }

  SystemCoreClockUpdate();
}

static void nvicInit(void) { NVIC_SetPriorityGrouping(NVIC_PriorityGroup_4); }

static void iwdgInit(void) {
  IWDG_WriteConfig(IWDG_WRITE_ENABLE);
  IWDG_SetPrescalerDiv(IWDG_PRESCALER_DIV256);
  IWDG_CntReload(100);
  IWDG_WriteConfig(IWDG_WRITE_DISABLE);

#ifndef SWD_ENABLE
  IWDG_Enable();
#endif
}

static void systickInit(void) {
  SysTick_CLKSourceConfig(SysTick_CLKSource_HCLK_Div8);
  SysTick_Config(8000 - 1); // 8MHz / 8000 -> 1kHz
  NVIC_SetPriority(SysTick_IRQn, 15);
  NVIC_EnableIRQ(SysTick_IRQn);
}

static void spiInit(void) {

  SPI_I2S_DeInit(SPI1);

  GPIO_InitType GPIO_InitStructure;
  GPIO_InitStruct(&GPIO_InitStructure);

  RCC_EnableAPB2PeriphClk(RCC_APB2_PERIPH_AFIO, ENABLE);
  RCC_EnableAPB2PeriphClk(RCC_APB2_PERIPH_GPIOA, ENABLE);
  RCC_EnableAPB2PeriphClk(RCC_APB2_PERIPH_SPI1, ENABLE);

  GPIO_InitStructure.Pin            = LCD_SCK_Pin | LCD_MOSI_Pin;
  GPIO_InitStructure.GPIO_Current   = GPIO_DC_12mA;
  GPIO_InitStructure.GPIO_Slew_Rate = GPIO_Slew_Rate_High;
  GPIO_InitStructure.GPIO_Pull      = GPIO_Pull_Up;
  GPIO_InitStructure.GPIO_Mode      = GPIO_Mode_Out_PP;
  GPIO_InitPeripheral(LCD_Port, &GPIO_InitStructure); // Workaround for N32L40x errata 6.1.3

  GPIO_InitStructure.GPIO_Mode      = GPIO_Mode_AF_PP;
  GPIO_InitStructure.GPIO_Alternate = GPIO_AF0_SPI1;
  GPIO_InitPeripheral(LCD_Port, &GPIO_InitStructure);

  GPIO_InitStructure.Pin            = LCD_RESET_Pin | LCD_CMD_Pin | LCD_CS_Pin;
  GPIO_InitStructure.GPIO_Mode      = GPIO_Mode_Out_PP;
  GPIO_InitStructure.GPIO_Pull      = GPIO_No_Pull;
  GPIO_InitStructure.GPIO_Alternate = GPIO_NO_AF;
  GPIO_InitPeripheral(LCD_Port, &GPIO_InitStructure);

  GPIO_SetBits(LCD_Port, LCD_CS_Pin);
  GPIO_SetBits(LCD_Port, LCD_CMD_Pin);

  SPI_InitType SPI_InitStructure;
  SPI_InitStruct(&SPI_InitStructure);

  SPI_InitStructure.DataDirection = SPI_DIR_SINGLELINE_TX;
  SPI_InitStructure.SpiMode       = SPI_MODE_MASTER;
  SPI_InitStructure.DataLen       = SPI_DATA_SIZE_8BITS;
  SPI_InitStructure.CLKPOL        = SPI_CLKPOL_HIGH;
  SPI_InitStructure.CLKPHA        = SPI_CLKPHA_SECOND_EDGE;
  SPI_InitStructure.NSS           = SPI_NSS_SOFT;

  SPI_InitStructure.BaudRatePres = SPI_BR_PRESCALER_2; // 32MHz / 2 -> 16MHz

  SPI_InitStructure.FirstBit = SPI_FB_MSB;
  SPI_Init(SPI1, &SPI_InitStructure);

  // Pixel data is sent with DMA channel 4, see SPI_Wrapper.cpp
  RCC_EnableAHBPeriphClk(RCC_AHB_PERIPH_DMA, ENABLE);
  SPI_I2S_EnableDma(SPI1, SPI_I2S_DMA_TX, ENABLE);

  SPI_Enable(SPI1, ENABLE);
}

// Also used to recover the bus after an error
void i2cInit(void) {
  RCC_EnableAPB2PeriphClk(RCC_APB2_PERIPH_AFIO, ENABLE);
  RCC_EnableAPB2PeriphClk(RCC_APB2_PERIPH_GPIOA, ENABLE);
  RCC_EnableAPB1PeriphClk(RCC_APB1_PERIPH_I2C2, ENABLE);

  I2C_DeInit(I2C2);

  GPIO_InitType GPIO_InitStructure;
  GPIO_InitStruct(&GPIO_InitStructure);
  GPIO_InitStructure.Pin            = IMU_SCL_Pin | IMU_SDA_Pin;
  GPIO_InitStructure.GPIO_Mode      = GPIO_Mode_AF_OD;
  GPIO_InitStructure.GPIO_Pull      = GPIO_No_Pull; // The board has external pull-ups
  GPIO_InitStructure.GPIO_Alternate = GPIO_AF6_I2C2;
  GPIO_InitPeripheral(IMU_Port, &GPIO_InitStructure);

  I2C_InitType I2C_InitStructure;
  I2C_InitStruct(&I2C_InitStructure);
  I2C_InitStructure.ClkSpeed    = 380000; // 400000 is rounded up to 410kHz by I2C_Init
  I2C_InitStructure.BusMode     = I2C_BUSMODE_I2C;
  I2C_InitStructure.FmDutyCycle = I2C_FMDUTYCYCLE_2;
  I2C_InitStructure.OwnAddr1    = 0;
  I2C_InitStructure.AckEnable   = I2C_ACKEN;
  I2C_InitStructure.AddrMode    = I2C_ADDR_MODE_7BIT;
  I2C_Init(I2C2, &I2C_InitStructure);

  // Highest priority that can call FreeRTOS functions
  const IRQn_Type irqs[] = {I2C2_EV_IRQn, I2C2_ER_IRQn, DMA_Channel2_IRQn, DMA_Channel3_IRQn};
  for (IRQn_Type irq : irqs) {
    NVIC_SetPriority(irq, configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY);
    NVIC_EnableIRQ(irq);
  }
}

static void gpioInit(void) {

  GPIO_DeInit(GPIOA);
  GPIO_DeInit(GPIOB);
  GPIO_DeInit(GPIOD);

  GPIO_InitType GPIO_InitStructure;
  GPIO_InitStruct(&GPIO_InitStructure);

  RCC_EnableAPB2PeriphClk(RCC_APB2_PERIPH_AFIO, ENABLE);
  RCC_EnableAPB2PeriphClk(RCC_APB2_PERIPH_GPIOA, ENABLE);
  RCC_EnableAPB2PeriphClk(RCC_APB2_PERIPH_GPIOB, ENABLE);
  RCC_EnableAPB2PeriphClk(RCC_APB2_PERIPH_GPIOD, ENABLE);

  // Button inputs
  GPIO_InitStructure.Pin       = BUTTON_OK_Pin | BUTTON_UP_Pin | BUTTON_DOWN_Pin;
  GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Input;
  GPIO_InitStructure.GPIO_Pull = GPIO_Pull_Up;
  GPIO_InitPeripheral(BUTTON_Port, &GPIO_InitStructure);

  // ADC inputs
  GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Analog;
  GPIO_InitStructure.GPIO_Pull = GPIO_No_Pull;
  GPIO_InitStructure.Pin       = ADC_TEMP_Pin;
  GPIO_InitPeripheral(ADC_TEMP_Port, &GPIO_InitStructure);
  GPIO_InitStructure.Pin = ADC_3V3_Pin;
  GPIO_InitPeripheral(ADC_3V3_Port, &GPIO_InitStructure);
  GPIO_InitStructure.Pin = ADC_VBUS_Pin;
  GPIO_InitPeripheral(ADC_VBUS_Port, &GPIO_InitStructure);
  GPIO_InitStructure.Pin = ADC_CURR_Pin;
  GPIO_InitPeripheral(ADC_CURR_Port, &GPIO_InitStructure);

  GPIO_InitStructure.GPIO_Mode    = GPIO_Mode_Out_PP;
  GPIO_InitStructure.GPIO_Current = GPIO_DC_2mA;
  GPIO_InitStructure.GPIO_Pull    = GPIO_No_Pull;
  GPIO_InitStructure.Pin          = LCD_BL_Pin;
  GPIO_InitPeripheral(LCD_BL_Port, &GPIO_InitStructure);

  // Buzzer on TIM2 channel 1. On PA15, AF2 is TIM2_ETR.
  GPIO_InitStructure.GPIO_Mode      = GPIO_Mode_AF_PP;
  GPIO_InitStructure.GPIO_Alternate = GPIO_AF5_TIM2;
  GPIO_InitStructure.Pin            = BUZZ_Pin;
  GPIO_InitPeripheral(BUZZ_Port, &GPIO_InitStructure);

  GPIO_InitStructure.GPIO_Alternate = GPIO_AF2_TIM1;
  GPIO_InitStructure.GPIO_Slew_Rate = GPIO_Slew_Rate_High;
  GPIO_InitStructure.Pin            = PWR_OUT_Pin;
  GPIO_InitPeripheral(PWR_OUT_Port, &GPIO_InitStructure);

  GPIO_InitStructure.GPIO_Mode    = GPIO_Mode_Out_PP;
  GPIO_InitStructure.GPIO_Current = GPIO_DC_12mA;
  GPIO_InitStructure.GPIO_Pull    = GPIO_No_Pull;

  GPIO_InitStructure.Pin = USB_CTL_Pin;
  GPIO_InitPeripheral(USB_CTL_Port, &GPIO_InitStructure);
  GPIO_InitStructure.Pin = CH224_CFG2_Pin | CH224_CFG3_Pin;
  GPIO_InitPeripheral(CH224_CFG_Port, &GPIO_InitStructure);

  GPIO_InitStructure.Pin = LED1_Pin | LED2_Pin;

#ifdef SWD_ENABLE
  GPIO_InitStructure.GPIO_Mode      = GPIO_Mode_AF_PP;
  GPIO_InitStructure.GPIO_Alternate = GPIO_AF0_SW_JTAG;
  GPIO_InitPeripheral(LED_Port, &GPIO_InitStructure);
#else
  GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
  GPIO_InitPeripheral(LED_Port, &GPIO_InitStructure);
  GPIO_SetBits(LED_Port, LED1_Pin | LED2_Pin); // Button LEDs on
#endif

  GPIO_ResetBits(USB_CTL_Port, USB_CTL_Pin);                       // Route USB to CH224
  GPIO_ResetBits(CH224_CFG_Port, CH224_CFG2_Pin | CH224_CFG3_Pin); // Request 9V until the settings are loaded

  GPIO_SetBits(LCD_BL_Port, LCD_BL_Pin); // Backlight off
}

static void adcInit(void) {
  RCC_EnableAHBPeriphClk(RCC_AHB_PERIPH_ADC, ENABLE);
  ADC_ConfigClk(ADC_CTRL3_CKMOD_PLL, RCC_ADCPLLCLK_DIV4);       // 16MHz
  RCC_ConfigAdc1mClk(RCC_ADC1MCLK_SRC_HSI, RCC_ADC1MCLK_DIV16); // ADC_1MCLK must run at 1MHz

  ADC_InitType ADC_InitStructure;
  ADC_InitStruct(&ADC_InitStructure);

  ADC_InitStructure.ContinueConvEn = ENABLE;
  ADC_InitStructure.ExtTrigSelect  = ADC_EXT_TRIGCONV_NONE;
  ADC_InitStructure.DatAlign       = ADC_DAT_ALIGN_R;
  ADC_InitStructure.MultiChEn      = ENABLE;
  ADC_InitStructure.ChsNumber      = ADC_CHANNELS;

  ADC_Init(ADC, &ADC_InitStructure);
  ADC_EnableTempSensorVrefint(ENABLE);

  // Regular channels, 15us sampling. The temperature sensor needs at least 8.3us.
  // PA2 (3V3 divided down) is not converted: 3V3 is also VREF+.
  ADC_ConfigRegularChannel(ADC, ADC_CURR_Channel, ADC_CURR_INDEX + 1, ADC_SAMP_TIME_239CYCLES5);
  ADC_ConfigRegularChannel(ADC, ADC_CH_TEMP_SENSOR, ADC_HANDLE_TEMP_INDEX + 1, ADC_SAMP_TIME_239CYCLES5);
  ADC_ConfigRegularChannel(ADC, ADC_VBUS_Channel, ADC_VBUS_INDEX + 1, ADC_SAMP_TIME_239CYCLES5);

  // Injected channels, 15us sampling. All four take 63us, less than one 193us TIM4 tick.
  ADC_ConfigInjectedSequencerLength(ADC, 4);
  ADC_ConfigInjectedChannel(ADC, ADC_TEMP_Channel, 1, ADC_SAMP_TIME_239CYCLES5);
  ADC_ConfigInjectedChannel(ADC, ADC_TEMP_Channel, 2, ADC_SAMP_TIME_239CYCLES5);
  ADC_ConfigInjectedChannel(ADC, ADC_TEMP_Channel, 3, ADC_SAMP_TIME_239CYCLES5);
  ADC_ConfigInjectedChannel(ADC, ADC_TEMP_Channel, 4, ADC_SAMP_TIME_239CYCLES5);

  // Triggered by TIM4 channel 1
  ADC_ConfigExternalTrigInjectedConv(ADC, ADC_EXT_TRIG_INJ_CONV_T4_TRGO);
  ADC_EnableExternalTrigInjectedConv(ADC, ENABLE);

  ADC_EnableDMA(ADC, ENABLE);

  ADC_ConfigInt(ADC, ADC_INT_JENDC, ENABLE);
  NVIC_SetPriority(ADC_IRQn, 15);
  NVIC_EnableIRQ(ADC_IRQn);

  ADC_Enable(ADC, ENABLE);
  while (ADC_GetFlagStatusNew(ADC, ADC_FLAG_RDY) == RESET)
    ;
  ADC_StartCalibration(ADC);
  while (ADC_GetCalibrationStatus(ADC) == SET)
    ;

  ADC_EnableSoftwareStartConv(ADC, ENABLE);
}

static void dmaInit(void) {
  RCC_EnableAHBPeriphClk(RCC_AHB_PERIPH_DMA, ENABLE);

  DMA_InitType DMA_InitStructure;

  DMA_InitStructure.Mem2Mem        = DMA_M2M_DISABLE;
  DMA_InitStructure.Direction      = DMA_DIR_PERIPH_SRC;
  DMA_InitStructure.PeriphAddr     = (uint32_t)&ADC->DAT;
  DMA_InitStructure.MemAddr        = (uint32_t)&ADCReadings;
  DMA_InitStructure.BufSize        = ADC_SAMPLES;
  DMA_InitStructure.PeriphInc      = DMA_PERIPH_INC_DISABLE;
  DMA_InitStructure.DMA_MemoryInc  = DMA_MEM_INC_ENABLE;
  DMA_InitStructure.PeriphDataSize = DMA_PERIPH_DATA_SIZE_HALFWORD;
  DMA_InitStructure.MemDataSize    = DMA_MemoryDataSize_HalfWord;
  DMA_InitStructure.CircularMode   = DMA_MODE_CIRCULAR;
  DMA_InitStructure.Priority       = DMA_PRIORITY_LOW;

  DMA_Init(DMA_CH1, &DMA_InitStructure);
  DMA_RequestRemap(DMA_REMAP_ADC1, DMA, DMA_CH1, ENABLE);
  DMA_EnableChannel(DMA_CH1, ENABLE);
}

// I2C fails when another peripheral uses DMA (see N32L40x errata 7.3).
// Injected conversions do not use DMA and keep running.
void adcPauseRegular(void) {
  ADC->CTRL2 &= ~(ADC_CTRL2_CTU | ADC_CTRL2_SWSTRRCH);
  vTaskDelay(2); // The current sequence needs up to 0.1ms to finish
}

void adcResumeRegular(void) {
  // Restart DMA at the first slot, so each channel stays at its index in ADCReadings.
  // The ADC sequence is stopped, so the next one starts with the first channel.
  DMA_EnableChannel(DMA_CH1, DISABLE);
  (void)ADC->DAT;
  DMA_CH1->TXNUM = ADC_SAMPLES;
  DMA_EnableChannel(DMA_CH1, ENABLE);
  ADC->CTRL2 |= ADC_CTRL2_CTU;
  ADC_EnableSoftwareStartConv(ADC, ENABLE);
}

// I2C and the LCD SPI DMA must not run at the same time (see N32L40x errata 7.3)
static StaticSemaphore_t dmaMutexBuffer;
static SemaphoreHandle_t dmaMutex = nullptr;

void dmaLock(void) {
  if (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING) {
    xSemaphoreTake(dmaMutex, portMAX_DELAY);
  }
}

void dmaUnlock(void) {
  if (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING) {
    xSemaphoreGive(dmaMutex);
  }
}

static void tim1Init(void) {
  // Heater output and LCD backlight PWM
  RCC_EnableAPB2PeriphClk(RCC_APB2_PERIPH_TIM1, ENABLE); // APB2 32MHz, timer clock 64MHz
  RCC_ConfigTim18Clk(RCC_TIM18CLK_SRC_TIM18CLK);
  TIM_ConfigInternalClk(TIM1);

  TIM_TimeBaseInitType timBaseInitStruct;
  TIM_InitTimBaseStruct(&timBaseInitStruct);

  timBaseInitStruct.CntMode   = TIM_CNT_MODE_UP;
  timBaseInitStruct.RepetCnt  = 0;
  timBaseInitStruct.Prescaler = 12;  // 64MHz / 13 -> 4.92MHz
  timBaseInitStruct.Period    = 127; // 4.92MHz / 128 -> 38.5kHz

  TIM_InitTimeBase(TIM1, &timBaseInitStruct);

  OCInitType ocInitStruct;
  TIM_InitOcStruct(&ocInitStruct);

  ocInitStruct.OcMode      = TIM_OCMODE_PWM1;
  ocInitStruct.Pulse       = 0;
  ocInitStruct.OcPolarity  = TIM_OC_POLARITY_HIGH;
  ocInitStruct.OutputState = TIM_OUTPUT_STATE_ENABLE;

  TIM_InitOc1(TIM1, &ocInitStruct); // Heater output

  // LCD backlight on CH3N, active low. Off until the brightness is set.
  ocInitStruct.OutputState  = TIM_OUTPUT_STATE_DISABLE;
  ocInitStruct.OutputNState = TIM_OUTPUT_NSTATE_ENABLE;
  ocInitStruct.OcNPolarity  = TIM_OCN_POLARITY_LOW;
  TIM_InitOc3(TIM1, &ocInitStruct);

  TIM_Enable(TIM1, ENABLE);
  TIM_EnableCtrlPwmOutputs(TIM1, ENABLE);

  // The timer drives the backlight pin from now on
  GPIO_InitType GPIO_InitStructure;
  GPIO_InitStruct(&GPIO_InitStructure);
  GPIO_InitStructure.Pin            = LCD_BL_Pin;
  GPIO_InitStructure.GPIO_Mode      = GPIO_Mode_AF_PP;
  GPIO_InitStructure.GPIO_Current   = GPIO_DC_2mA;
  GPIO_InitStructure.GPIO_Pull      = GPIO_No_Pull;
  GPIO_InitStructure.GPIO_Alternate = GPIO_AF2_TIM1;
  GPIO_InitPeripheral(LCD_BL_Port, &GPIO_InitStructure);
}

static void tim4Init(void) {
  // Tip PWM cycle and ADC trigger
  RCC_EnableAPB1PeriphClk(RCC_APB1_PERIPH_TIM4, ENABLE); // APB1 16MHz, timer clock 32MHz
  TIM_ConfigInternalClk(TIM4);

  TIM_TimeBaseInitType timBaseInitStruct;
  TIM_InitTimBaseStruct(&timBaseInitStruct);

  timBaseInitStruct.CntMode   = TIM_CNT_MODE_UP;
  timBaseInitStruct.RepetCnt  = 0;
  timBaseInitStruct.Prescaler = 6177; // 32MHz / 6178 -> 5.18kHz
  timBaseInitStruct.Period    = 258;  // 5.18kHz / 259 -> 20Hz

  TIM_InitTimeBase(TIM4, &timBaseInitStruct);
  TIM_ConfigArPreload(TIM4, ENABLE);

  OCInitType ocInitStruct;
  TIM_InitOcStruct(&ocInitStruct);

  ocInitStruct.OcMode      = TIM_OCMODE_PWM1;
  ocInitStruct.OcPolarity  = TIM_OC_POLARITY_LOW;
  ocInitStruct.OutputState = TIM_OUTPUT_STATE_ENABLE;

  // Channel 1 triggers the injected ADC conversions
  ocInitStruct.Pulse = powerPWM + 2;
  TIM_InitOc1(TIM4, &ocInitStruct);
  TIM_ConfigOc1Fast(TIM4, TIM_OC_FAST_ENABLE);

  // Channel 2 turns the TIM1 output off
  ocInitStruct.Pulse = powerPWM;
  TIM_InitOc2(TIM4, &ocInitStruct);
  TIM_ConfigOc2Fast(TIM4, TIM_OC_FAST_ENABLE);

  TIM_SelectOutputTrig(TIM4, TIM_TRGO_SRC_OC1);
  TIM_ConfigInt(TIM4, TIM_INT_CC2, ENABLE);
  TIM_ConfigInt(TIM4, TIM_INT_UPDATE, ENABLE);

  NVIC_SetPriority(TIM4_IRQn, 15);
  NVIC_EnableIRQ(TIM4_IRQn);

  TIM_Enable(TIM4, ENABLE);
}

static void tim2Init(void) {
  // Buzzer PWM on channel 1, enabled in setBuzzer
  RCC_EnableAPB1PeriphClk(RCC_APB1_PERIPH_TIM2, ENABLE); // Timer clock 32MHz
  TIM_ConfigInternalClk(TIM2);

  TIM_TimeBaseInitType timBaseInitStruct;
  TIM_InitTimBaseStruct(&timBaseInitStruct);

  timBaseInitStruct.CntMode   = TIM_CNT_MODE_UP;
  timBaseInitStruct.Prescaler = 31;                        // 32MHz / 32 -> 1MHz
  timBaseInitStruct.Period    = 1000000 / BUZZER_FREQ - 1; // One buzzer cycle

  TIM_InitTimeBase(TIM2, &timBaseInitStruct);
  TIM_ConfigArPreload(TIM2, ENABLE);

  OCInitType ocInitStruct;
  TIM_InitOcStruct(&ocInitStruct);

  ocInitStruct.OcMode      = TIM_OCMODE_PWM1;
  ocInitStruct.Pulse       = 0;
  ocInitStruct.OcPolarity  = TIM_OC_POLARITY_HIGH;
  ocInitStruct.OutputState = TIM_OUTPUT_STATE_ENABLE;

  TIM_InitOc1(TIM2, &ocInitStruct);
  TIM_ConfigOc1Preload(TIM2, TIM_OC_PRE_LOAD_ENABLE); // The pulse changes at the cycle end

  TIM_ClrIntPendingBit(TIM2, TIM_INT_UPDATE);
  TIM_ConfigInt(TIM2, TIM_INT_UPDATE, ENABLE);

  NVIC_SetPriority(TIM2_IRQn, 15);
  NVIC_EnableIRQ(TIM2_IRQn);
}

static void tim7Init(void) {
  // Button backlight PWM, enabled in setButtonBacklight
  RCC_EnableAPB1PeriphClk(RCC_APB1_PERIPH_TIM7, ENABLE); // Timer clock 32MHz

  TIM_TimeBaseInitType timBaseInitStruct;
  TIM_InitTimBaseStruct(&timBaseInitStruct);

  timBaseInitStruct.Prescaler = 31;                    // 32MHz / 32 -> 1MHz
  timBaseInitStruct.Period    = LED_PWM_PERIOD_US - 1; // Set per phase in the interrupt

  TIM_InitTimeBase(TIM7, &timBaseInitStruct);
  TIM_ClrIntPendingBit(TIM7, TIM_INT_UPDATE);
  TIM_ConfigInt(TIM7, TIM_INT_UPDATE, ENABLE);

  NVIC_SetPriority(TIM7_IRQn, 15);
  NVIC_EnableIRQ(TIM7_IRQn);
}

void hwInit(void) {
  iwdgInit();
  nvicInit();
  clockInit();
  systickInit();

  gpioInit();
  spiInit();

  dmaMutex = xSemaphoreCreateMutexStatic(&dmaMutexBuffer);
  dmaInit();
  i2cInit();
  adcInit();

  tim1Init();
  tim2Init();
  tim4Init();
  tim7Init();
}
