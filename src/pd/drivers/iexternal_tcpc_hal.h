#pragma once

#include <cstdint>
#include <etl/delegate.h>

#include "../idriver.h"

namespace pd {

// HAL messages to TCPC
enum class HAL_EVENT_TYPE {
    Timer,
    Interrupt
};
using hal_event_handler_t = etl::delegate<void(HAL_EVENT_TYPE, bool)>;

// Interface to abstract hardware use.
class IExternalTcpcHal {
public:
    virtual void setup() = 0;
    virtual void set_event_handler(const hal_event_handler_t& handler) = 0;
    virtual ITimer::TickSource get_tick_source() const = 0;
    virtual void rearm(uint32_t deadline_ticks) = 0;

    virtual bool read_reg(uint8_t i2c_addr, uint8_t reg, uint8_t& data) = 0;
    virtual bool write_reg(uint8_t i2c_addr, uint8_t reg, uint8_t data) = 0;
    virtual bool read_block(uint8_t i2c_addr, uint8_t reg, uint8_t *data, uint32_t size) = 0;
    virtual bool write_block(uint8_t i2c_addr, uint8_t reg, const uint8_t *data, uint32_t size) = 0;
    virtual bool is_interrupt_active() = 0;
};

} // namespace pd
