#pragma once

#include <cstdint>
#include <etl/delegate.h>

#include "../../idriver.h"

namespace pd::ext_tcpc {

namespace events {

static constexpr uint32_t MSK_PD_INTERRUPT = (1u << 0);
static constexpr uint32_t MSK_TIMER = (1u << 1);
static constexpr uint32_t MSK_EXIT = (1u << 2);

static constexpr uint32_t MSK_CUSTOM1 = (1u << 3);
static constexpr uint32_t MSK_CUSTOM2 = (1u << 4);
static constexpr uint32_t MSK_CUSTOM3 = (1u << 5);
static constexpr uint32_t MSK_CUSTOM4 = (1u << 6);

} // namespace events

class IHal {
public:
    virtual bool thread_start(const etl::delegate<void()>& thread_entry) = 0;
    virtual void thread_stop() = 0;
    virtual void thread_send_event(uint32_t event_mask) = 0;
    virtual uint32_t thread_wait_event(bool only_existing = false) = 0;
    virtual void sleep_ms(uint32_t duration_ms) = 0;

    virtual void setup() = 0;
    virtual ITimer::TickSource get_tick_source() const = 0;
    virtual void rearm(uint32_t deadline_ticks) = 0;

    virtual bool read_reg(uint8_t i2c_addr, uint8_t reg, uint8_t& data) = 0;
    virtual bool write_reg(uint8_t i2c_addr, uint8_t reg, uint8_t data) = 0;
    virtual bool read_block(uint8_t i2c_addr, uint8_t reg, uint8_t *data, uint32_t size) = 0;
    virtual bool write_block(uint8_t i2c_addr, uint8_t reg, const uint8_t *data, uint32_t size) = 0;
    virtual bool is_interrupt_active() = 0;
};

} // namespace pd::ext_tcpc
