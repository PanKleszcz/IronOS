/*
 * I2C_Wrapper.cpp
 *
 * I2C2 master. Interrupts handle the addressing, DMA moves the data.
 */
#include "I2C_Wrapper.hpp"
#include "BSP.h"
#include "IRQ.h"
#include "Pins.h"
#include "Setup.h"
#include "n32l40x.h"
#include <string.h>

#define I2C_RX_DMA     DMA_CH2
#define I2C_TX_DMA     DMA_CH3
#define I2C_MAX_DATA   16
#define I2C_MIN_RX     3 // 1 and 2 byte reads are unreliable (see N32L40x errata 7.2)
#define I2C_TIMEOUT_MS 10

#define I2C_ERROR_FLAGS (I2C_STS1_BUSERR | I2C_STS1_ARLOST | I2C_STS1_ACKFAIL | I2C_STS1_OVERRUN)
#define I2C_IRQ_ENABLE  (I2C_CTRL2_EVTINTEN | I2C_CTRL2_ERRINTEN)
#define I2C_DMA_ENABLE  (I2C_CTRL2_DMAEN | I2C_CTRL2_DMALAST)

SemaphoreHandle_t FRToSI2C::I2CSemaphore = nullptr;
StaticSemaphore_t FRToSI2C::xSemaphoreBuffer;

enum class Step : uint8_t { Idle, WriteStart, WriteAddress, WriteRegister, WriteData, WriteEnd, ReadStart, ReadAddress, ReadData };
enum class Operation : uint8_t { Read, Write, Probe };

static SemaphoreHandle_t doneSemaphore = nullptr;
static StaticSemaphore_t doneSemaphoreBuffer;

static volatile Step      step = Step::Idle;
static volatile bool      transferOk;
static volatile Operation operation;
static volatile uint8_t   deviceAddress;
static volatile uint8_t   dmaLength;
// Static, so a late DMA write can not corrupt a stack. Byte 0 is the register address.
static uint8_t txBuffer[I2C_MAX_DATA + 1];
static uint8_t rxBuffer[I2C_MAX_DATA];

static void startDma(DMA_ChannelType *channel, uint32_t direction, uint32_t request, uint8_t *buffer) {
  DMA_DeInit(channel);
  channel->CHSEL = request;
  channel->PADDR = (uint32_t)&I2C2->DAT;
  channel->MADDR = (uint32_t)buffer;
  channel->TXNUM = dmaLength;
  channel->CHCFG = direction | DMA_MEM_INC_ENABLE | DMA_PRIORITY_VERY_HIGH | DMA_INT_TXC | DMA_INT_ERR;
  DMA_EnableChannel(channel, ENABLE);
}

static void stopHardware() {
  I2C2->CTRL2 &= (uint16_t)~(I2C_IRQ_ENABLE | I2C_DMA_ENABLE);
  DMA_DeInit(I2C_RX_DMA);
  DMA_DeInit(I2C_TX_DMA);
  step = Step::Idle;
}

static void finishFromISR(bool ok) {
  stopHardware();
  I2C2->CTRL1 |= I2C_CTRL1_STOPGEN;
  transferOk = ok;

  BaseType_t xHigherPriorityTaskWoken = pdFALSE;
  xSemaphoreGiveFromISR(doneSemaphore, &xHigherPriorityTaskWoken);
  portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
}

// ADDRF is cleared by reading STS1 and then STS2
static void clearAddressFlag() {
  (void)I2C2->STS1;
  (void)I2C2->STS2;
}

void I2C2_EV_IRQHandler(void) {
  const uint16_t status = I2C2->STS1;

  switch (step) {
  case Step::WriteStart:
    if (status & I2C_STS1_STARTBF) {
      step      = Step::WriteAddress;
      I2C2->DAT = deviceAddress;
    }
    break;

  case Step::WriteAddress:
    if (status & I2C_STS1_ADDRF) {
      if (operation == Operation::Probe) {
        clearAddressFlag();
        finishFromISR(true);
      } else if (operation == Operation::Write) {
        step = Step::WriteData;
        startDma(I2C_TX_DMA, DMA_DIR_PERIPH_DST, DMA_REMAP_I2C2_TX, txBuffer);
        I2C2->CTRL2 |= I2C_CTRL2_DMAEN;
        clearAddressFlag();
      } else {
        step = Step::WriteRegister;
        clearAddressFlag();
        I2C2->DAT = txBuffer[0];
      }
    }
    break;

  case Step::WriteRegister:
    if (status & I2C_STS1_BSF) {
      step = Step::ReadStart;
      I2C2->CTRL1 |= I2C_CTRL1_STARTGEN;
    }
    break;

  case Step::ReadStart:
    if (status & I2C_STS1_STARTBF) {
      step      = Step::ReadAddress;
      I2C2->DAT = deviceAddress | 1;
    }
    break;

  case Step::ReadAddress:
    if (status & I2C_STS1_ADDRF) {
      step = Step::ReadData;
      startDma(I2C_RX_DMA, DMA_DIR_PERIPH_SRC, DMA_REMAP_I2C2_RX, rxBuffer);
      I2C2->CTRL2 |= I2C_DMA_ENABLE;
      clearAddressFlag();
    }
    break;

  case Step::WriteEnd:
    if (status & I2C_STS1_BSF) {
      finishFromISR(true);
    }
    break;

  case Step::WriteData:
  case Step::ReadData:
    break; // DMA is active

  case Step::Idle:
  default:
    I2C2->CTRL2 &= (uint16_t)~I2C_IRQ_ENABLE;
    break;
  }
}

void I2C2_ER_IRQHandler(void) {
  // Error flags are cleared by writing 0
  I2C2->STS1 = (uint16_t)~I2C_ERROR_FLAGS;
  if (step == Step::Idle) {
    I2C2->CTRL2 &= (uint16_t)~I2C_IRQ_ENABLE;
    return;
  }
  finishFromISR(false);
}

// I2C RX
void DMA_Channel2_IRQHandler(void) {
  const uint32_t status = DMA->INTSTS;
  DMA->INTCLR           = DMA_INT_GLB2 | DMA_INT_TXC2 | DMA_INT_HTX2 | DMA_INT_ERR2;
  if (step == Step::ReadData) {
    finishFromISR((status & DMA_INT_ERR2) == 0);
  }
}

// I2C TX
void DMA_Channel3_IRQHandler(void) {
  const uint32_t status = DMA->INTSTS;
  DMA->INTCLR           = DMA_INT_GLB3 | DMA_INT_TXC3 | DMA_INT_HTX3 | DMA_INT_ERR3;
  if (step != Step::WriteData) {
    return;
  }
  if (status & DMA_INT_ERR3) {
    finishFromISR(false);
  } else {
    // The last byte is still on the bus, wait for BSF
    I2C2->CTRL2 &= (uint16_t)~I2C_CTRL2_DMAEN;
    step = Step::WriteEnd;
  }
}

static bool waitBusIdle() {
  const TickType_t start = xTaskGetTickCount();
  while (I2C2->STS2 & I2C_STS2_BUSY) {
    if ((xTaskGetTickCount() - start) > I2C_TIMEOUT_MS) {
      return false;
    }
  }
  return true;
}

static bool runTransferWithDmaPaused(Operation op, uint8_t address, uint8_t length) {
  if (doneSemaphore == nullptr) {
    doneSemaphore = xSemaphoreCreateBinaryStatic(&doneSemaphoreBuffer);
  }
  if (!waitBusIdle()) {
    return false;
  }

  xSemaphoreTake(doneSemaphore, 0); // Drop a late completion of the previous transfer
  operation     = op;
  deviceAddress = address & 0xFE;
  dmaLength     = length;
  transferOk    = false;
  I2C2->STS1    = (uint16_t)~I2C_ERROR_FLAGS;
  step          = Step::WriteStart;
  I2C2->CTRL2 |= I2C_IRQ_ENABLE;
  I2C2->CTRL1 |= I2C_CTRL1_ACKEN | I2C_CTRL1_STARTGEN;

  if (xSemaphoreTake(doneSemaphore, I2C_TIMEOUT_MS) != pdTRUE) {
    taskENTER_CRITICAL();
    stopHardware();
    taskEXIT_CRITICAL();
    return false;
  }
  // Let the STOP condition finish
  return waitBusIdle() && transferOk;
}

// Caller must hold the lock and fill txBuffer
static bool runTransfer(Operation op, uint8_t address, uint8_t length) {
  dmaLock();
  adcPauseRegular();
  bool res = runTransferWithDmaPaused(op, address, length);
  adcResumeRegular();
  dmaUnlock();
  return res;
}

void FRToSI2C::CpltCallback() {} // Not used, see finishFromISR

bool FRToSI2C::Mem_Read(uint16_t DevAddress, uint16_t MemAddress, uint8_t *pData, uint16_t Size) {
  if (Size == 0 || Size > I2C_MAX_DATA || !lock()) {
    return false;
  }
  txBuffer[0] = MemAddress;
  bool res    = runTransfer(Operation::Read, DevAddress, Size < I2C_MIN_RX ? I2C_MIN_RX : Size);
  if (res) {
    memcpy(pData, rxBuffer, Size);
  } else {
    I2C_Unstick();
  }
  unlock();
  return res;
}

bool FRToSI2C::Mem_Write(uint16_t DevAddress, uint16_t MemAddress, uint8_t *pData, uint16_t Size) {
  if (Size > I2C_MAX_DATA || !lock()) {
    return false;
  }
  txBuffer[0] = MemAddress;
  memcpy(&txBuffer[1], pData, Size);
  bool res = runTransfer(Operation::Write, DevAddress, Size + 1);
  if (!res) {
    I2C_Unstick();
  }
  unlock();
  return res;
}

bool FRToSI2C::probe(uint16_t DevAddress) {
  if (!lock()) {
    return false;
  }
  bool res = runTransfer(Operation::Probe, DevAddress, 0);
  if (!res) {
    I2C_Unstick();
  }
  unlock();
  return res;
}

bool FRToSI2C::wakePart(uint16_t DevAddress) { return probe(DevAddress); }

bool FRToSI2C::Transmit(uint16_t DevAddress, uint8_t *pData, uint16_t Size) { return Size > 0 && Mem_Write(DevAddress, pData[0], pData + 1, Size - 1); }

bool FRToSI2C::I2C_RegisterWrite(uint8_t address, uint8_t reg, uint8_t data) { return Mem_Write(address, reg, &data, 1); }

uint8_t FRToSI2C::I2C_RegisterRead(uint8_t address, uint8_t reg) {
  uint8_t temp = 0;
  Mem_Read(address, reg, &temp, 1);
  return temp;
}

bool FRToSI2C::writeRegistersBulk(const uint8_t address, const I2C_REG *registers, const uint8_t registersLength) {
  for (int index = 0; index < registersLength; index++) {
    if (!I2C_RegisterWrite(address, registers[index].reg, registers[index].val)) {
      return false;
    }
    if (registers[index].pause_ms) {
      delay_ms(registers[index].pause_ms);
    }
  }
  return true;
}

void FRToSI2C::I2C_Unstick() { unstick_I2C(); }

bool FRToSI2C::lock() {
  if (I2CSemaphore == nullptr) {
    return false;
  }
  return xSemaphoreTake(I2CSemaphore, TICKS_SECOND) == pdTRUE;
}

void FRToSI2C::unlock() { xSemaphoreGive(I2CSemaphore); }

// At least 5us at 64MHz
static void halfClockDelay() {
  for (volatile uint32_t i = 0; i < 80; i++) {
  }
}

// Clock out a stuck slave, send STOP and reset the peripheral
void unstick_I2C() {
  GPIO_InitType GPIO_InitStructure;
  GPIO_InitStruct(&GPIO_InitStructure);
  GPIO_SetBits(IMU_Port, IMU_SCL_Pin | IMU_SDA_Pin);
  GPIO_InitStructure.Pin       = IMU_SCL_Pin | IMU_SDA_Pin;
  GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_OD;
  GPIO_InitStructure.GPIO_Pull = GPIO_No_Pull;
  GPIO_InitPeripheral(IMU_Port, &GPIO_InitStructure);

  for (uint8_t i = 0; i < 9; i++) {
    GPIO_ResetBits(IMU_Port, IMU_SCL_Pin);
    halfClockDelay();
    GPIO_SetBits(IMU_Port, IMU_SCL_Pin);
    halfClockDelay();
  }

  GPIO_ResetBits(IMU_Port, IMU_SCL_Pin);
  halfClockDelay();
  GPIO_ResetBits(IMU_Port, IMU_SDA_Pin);
  halfClockDelay();
  GPIO_SetBits(IMU_Port, IMU_SCL_Pin);
  halfClockDelay();
  GPIO_SetBits(IMU_Port, IMU_SDA_Pin);
  halfClockDelay();

  i2cInit();
}
