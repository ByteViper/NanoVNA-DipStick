/*
 * Copyright (c) 2019-2020, Dmitry (DiSlord) dislordlive@gmail.com
 * All rights reserved.
 *
 * This is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3, or (at your option)
 * any later version.
 *
 * The software is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with GNU Radio; see the file COPYING.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street,
 * Boston, MA 02110-1301, USA.
 */

#define VNA_I2C                         I2C1
#define I2C_CR2_SADD_7BIT_SHIFT         1
#define I2C_CR2_NBYTES_SHIFT            16
#define I2C_TIMEOUT_TICKS               MS2ST(5)
#define I2C_ISR_ERR_MASK                (I2C_ISR_NACKF | I2C_ISR_BERR | I2C_ISR_ARLO)
#define I2C_ICR_ALL_ERR                 (I2C_ICR_NACKCF | I2C_ICR_BERRCF | I2C_ICR_ARLOCF | I2C_ICR_STOPCF)

static void i2c_disable_pe(void) {
  VNA_I2C->CR1 &= ~I2C_CR1_PE;
  // RM0091 26.4.6: keep PE low for at least 3 APB clock cycles for software reset
  (void)VNA_I2C->CR1;
  __NOP(); __NOP(); __NOP(); __NOP();
}

// If a slave was interrupted mid-byte and holds SDA low, clock SCL up to 9 times
// and issue a STOP before returning the pins to I2C1 AF1.
static void i2c_recover_bus(void) {
  const uint32_t scl_mask = 1U << GPIOB_I2C1_SCL;
  const uint32_t sda_mask = 1U << GPIOB_I2C1_SDA;
  const uint32_t pin_mask = scl_mask | sda_mask;
  const uint32_t mode_mask = (3U << (GPIOB_I2C1_SCL * 2)) | (3U << (GPIOB_I2C1_SDA * 2));
  uint32_t saved_moder  = GPIOB->MODER & mode_mask;
  uint32_t saved_otyper = GPIOB->OTYPER & pin_mask;

  GPIOB->BSRR = pin_mask;
  GPIOB->OTYPER |= pin_mask;
  GPIOB->MODER = (GPIOB->MODER & ~mode_mask) | (1U << (GPIOB_I2C1_SCL * 2));
  for (int i = 0; i < 9 && !(GPIOB->IDR & sda_mask); i++) {
    palClearPad(GPIOB, GPIOB_I2C1_SCL);
    delayMicroseconds(5);
    palSetPad(GPIOB, GPIOB_I2C1_SCL);
    delayMicroseconds(5);
  }
  // Generate STOP: SDA low while SCL low, then raise SCL, then release SDA
  palClearPad(GPIOB, GPIOB_I2C1_SCL);
  delayMicroseconds(5);
  palClearPad(GPIOB, GPIOB_I2C1_SDA);
  GPIOB->MODER |= (1U << (GPIOB_I2C1_SDA * 2));
  delayMicroseconds(5);
  palSetPad(GPIOB, GPIOB_I2C1_SCL);
  delayMicroseconds(5);
  palSetPad(GPIOB, GPIOB_I2C1_SDA);
  delayMicroseconds(5);

  GPIOB->OTYPER = (GPIOB->OTYPER & ~pin_mask) | saved_otyper;
  GPIOB->MODER  = (GPIOB->MODER  & ~mode_mask) | saved_moder;
}

static void i2c_reset(void) {
  i2c_disable_pe();
  if (!(GPIOB->IDR & (1U << GPIOB_I2C1_SDA)))
    i2c_recover_bus();
  VNA_I2C->CR1 |= I2C_CR1_PE;
}

static bool i2c_wait_busy(void) {
  if (!(VNA_I2C->ISR & I2C_ISR_BUSY)) return true;
  systime_t start = chVTGetSystemTimeX();
  while (VNA_I2C->ISR & I2C_ISR_BUSY) {
    if (chVTTimeElapsedSinceX(start) >= I2C_TIMEOUT_TICKS)
      return false;
  }
  return true;
}

static bool i2c_wait_flag(uint32_t flag) {
  systime_t start = chVTGetSystemTimeX();
  uint32_t isr;
  while (((isr = VNA_I2C->ISR) & (flag | I2C_ISR_ERR_MASK)) == 0) {
    if (chVTTimeElapsedSinceX(start) >= I2C_TIMEOUT_TICKS)
      return false;
  }
  return (isr & I2C_ISR_ERR_MASK) == 0;
}

void i2c_set_timings(uint32_t timings) {
  i2c_wait_busy();
  i2c_disable_pe();
  VNA_I2C->TIMINGR = timings;
  VNA_I2C->CR1 |= I2C_CR1_PE;
}

void i2c_start(void) {
  rccEnableI2C1(FALSE);
  i2c_set_timings(STM32_I2C_INIT_T);
}

// I2C TX only (compact version, bounded waits + one retry after reset)
bool i2c_transfer(uint8_t addr, const uint8_t *w, size_t wn)
{
  if (wn == 0) return false;
  for (int attempt = 0; attempt < 2; attempt++) {
    if (!i2c_wait_busy()) {
      DT_LOG("i2c busy %02x isr %x", addr, VNA_I2C->ISR);
      i2c_reset();
      if (!i2c_wait_busy()) return false;
    }
    VNA_I2C->CR1 |= I2C_CR1_PE;
    VNA_I2C->ICR = I2C_ICR_ALL_ERR;
    VNA_I2C->CR2 = (addr << I2C_CR2_SADD_7BIT_SHIFT) | (wn << I2C_CR2_NBYTES_SHIFT) | I2C_CR2_AUTOEND | I2C_CR2_START;
    const uint8_t *p = w;
    size_t n = wn;
    bool ok = true;
    do {
      if (!i2c_wait_flag(I2C_ISR_TXE)) {
        DT_LOG("i2c tx %02x isr %x", addr, VNA_I2C->ISR);
        i2c_reset();
        ok = false;
        break;
      }
      VNA_I2C->TXDR = *p++;
    } while (--n);
    if (ok) return true;
  }
  return false;
}

// I2C TX and RX variant
bool i2c_receive(uint8_t addr, const uint8_t *w, size_t wn, uint8_t *r, size_t rn)
{
  if (wn == 0 && rn == 0) return false;
  if (!i2c_wait_busy()) {
    DT_LOG("i2c busy %02x isr %x", addr, VNA_I2C->ISR);
    i2c_reset();
    if (!i2c_wait_busy()) return false;
  }
  VNA_I2C->CR1 |= I2C_CR1_PE;
  VNA_I2C->ICR = I2C_ICR_ALL_ERR;
  if (wn) {
    uint32_t cr2 = (addr << I2C_CR2_SADD_7BIT_SHIFT) | (wn << I2C_CR2_NBYTES_SHIFT) | I2C_CR2_START;
    if (rn == 0) cr2 |= I2C_CR2_AUTOEND;
    VNA_I2C->CR2 = cr2;
    do {
      if (!i2c_wait_flag(I2C_ISR_TXE)) {
        DT_LOG("i2c tx %02x isr %x", addr, VNA_I2C->ISR);
        i2c_reset();
        return false;
      }
      VNA_I2C->TXDR = *w++;
    } while (--wn);
    if (rn && !i2c_wait_flag(I2C_ISR_TC)) {
      DT_LOG("i2c tc %02x isr %x", addr, VNA_I2C->ISR);
      i2c_reset();
      return false;
    }
  }

  if (rn) {
    VNA_I2C->CR2 = (addr << I2C_CR2_SADD_7BIT_SHIFT) | (rn << I2C_CR2_NBYTES_SHIFT)
                 | I2C_CR2_RD_WRN | I2C_CR2_START | I2C_CR2_AUTOEND;
    do {
      if (!i2c_wait_flag(I2C_ISR_RXNE)) {
        DT_LOG("i2c rx %02x isr %x", addr, VNA_I2C->ISR);
        i2c_reset();
        return false;
      }
      *r++ = VNA_I2C->RXDR;
    } while (--rn);
  }
  return true;
}

