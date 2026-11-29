#pragma once

#include "../pd_conf.h"

#include <etl/atomic.h>

#include "../data_objects.h"
#include "fusb302_regs.h"
#include "iexternal_tcpc_hal.h"
#include "../idriver.h"
#include "../utils/leapsync.h"
#include "../timers.h"

namespace pd {

class Port;

namespace fusb302 {

// This class implements generic FUSB302B logic.
class Fusb302Rtos : public IDriver {
    static constexpr uint32_t EV_INTERRUPT = ext_tcpc::events::MSK_PD_INTERRUPT;
    static constexpr uint32_t EV_TIMER = ext_tcpc::events::MSK_TIMER;
    static constexpr uint32_t EV_EXIT = ext_tcpc::events::MSK_EXIT;
    static constexpr uint32_t EV_API_CALL = ext_tcpc::events::MSK_CUSTOM1;
    static constexpr uint32_t EV_WAKEUP = ext_tcpc::events::MSK_CUSTOM2;

public:
    Fusb302Rtos(Port& port, ext_tcpc::IHal& hal)
        : port{port}, hal{hal}, tick_source{hal.get_tick_source()} {
        timers.set_tick_source(tick_source);
    };

    // Prohibit copy/move because callbacks reference this object.
    Fusb302Rtos(const Fusb302Rtos&) = delete;
    Fusb302Rtos& operator=(const Fusb302Rtos&) = delete;
    Fusb302Rtos(Fusb302Rtos&&) = delete;
    Fusb302Rtos& operator=(Fusb302Rtos&&) = delete;

    bool start() override;
    void stop() override;
    void wakeup() override { hal.thread_send_event(EV_WAKEUP); };


    //
    // TCPC
    //
    void req_fetch_cc(TCPC_CC_REQ selector) override;
    bool is_fetch_cc_done() const override { return sync_fetch_cc.is_idle(); };
    auto get_cc(TCPC_CC_GET selector) const -> TCPC_CC_LEVEL::Type override;

    bool check_vbus(TCPC_VBUS_LEVEL level) override;

    void req_set_polarity(TCPC_POLARITY active_cc) override {
        sync_set_polarity.enqueue(active_cc);
        hal.thread_send_event(EV_API_CALL);
    };
    bool is_set_polarity_done() override { return sync_set_polarity.is_idle(); };
    auto get_polarity() const -> TCPC_POLARITY override { return polarity.load(); };

    void req_rx_enable(bool enable) override {
        sync_rx_enable.enqueue(enable);
        hal.thread_send_event(EV_API_CALL);
    };
    bool is_rx_enable_done() override { return sync_rx_enable.is_idle(); };

    auto fetch_rx() -> FETCH_RX_STATUS override;
    bool get_rx() override;
    void reset_rx_id_tracker() override { rx_msg_id_stored = -1; }

    void req_transmit() override;

    void req_set_bist(TCPC_BIST_MODE mode) override {
        sync_set_bist.enqueue(mode);
        hal.thread_send_event(EV_API_CALL);
    };
    bool is_set_bist_done() override { return sync_set_bist.is_idle(); };
    auto get_bist_mode() const -> TCPC_BIST_MODE override { return bist_mode.load(); };

    void req_hr_send() override {
        sync_hr_send.enqueue();
        hal.thread_send_event(EV_API_CALL);
    };
    bool is_hr_send_done() const override { return sync_hr_send.is_idle(); };

    auto get_features() -> TCPC_FEATURES override { return tcpc_features; };

    //
    // Timer
    //
    TickSource get_tick_source() const override { return tick_source; };
    void rearm(uint32_t deadline_ticks) override;

protected:
    void task();
    void handle_interrupt();
    void handle_tcpc_calls();

    bool fusb_setup();
    bool fusb_set_global_interrupts(bool enable);
    bool fusb_set_rxtx_interrupts(bool enable);
    bool fusb_set_activity_interrupt(bool enable);
    bool fusb_set_auto_goodcrc(bool enable);
    bool fusb_set_tx_auto_retries(uint8_t count);
    bool fusb_flush_rx_fifo();
    bool fusb_flush_tx_fifo();
    bool fusb_pd_reset();
    bool fusb_set_polarity(TCPC_POLARITY polarity);
    bool fusb_start_toggling();
    bool fusb_handle_togdone();
    bool fusb_set_rx_enable(bool enable);
    bool fusb_tx_pkt_load(PD_CHUNK& chunk);
    bool fusb_rx_fifo_fetch_pkt();
    bool fusb_hr_send();
    bool fusb_set_bist(TCPC_BIST_MODE mode);

    bool hr_cleanup();
    void reset_rx_state();
    bool process_rx_fifo();

    uint8_t i2c_addr{ChipAddress::FUSB302B};
    Port& port;
    ext_tcpc::IHal& hal;
    TickSource tick_source;
    etl::atomic<bool> started{false};

    // The worker fills this buffer; synchronous port callbacks consume it.
    PD_CHUNK rx_buffer{};
    etl::atomic<bool> rx_buffer_has_pkt{false};
    etl::atomic<bool> rx_fifo_may_have_pkt{false};
    int8_t rx_msg_id_stored{-1};
    // Set by fetch_rx(); cleared by any FIFO read pass.
    etl::atomic<bool> rx_fetch_pending{false};

    class TxController {
    public:
        explicit TxController(Fusb302Rtos& driver) : driver{driver} {}
        void on_tx_requested();
        void on_tx_sent();
        void on_tx_failed();
        void on_rx_pkt_new();
        void on_activity(bool active);
        void on_timer_expired();
        bool reset();
        bool is_awaiting_quiet() const {
            return state == State::TX_WAIT_LINE_QUIET || state == State::TX_FAILURE_PENDING;
        }

    private:
        enum class State {
            TX_IDLE,
            TX_WAIT_LINE_QUIET,
            TX_ACTIVE,
            TX_FAILURE_PENDING,
        };
        bool go(State next);
        static bool nop() { return true; }
        bool on_enter_TX_IDLE();
        bool on_exit_TX_IDLE();
        bool on_enter_TX_WAIT_LINE_QUIET();
        bool on_exit_TX_WAIT_LINE_QUIET();
        bool on_enter_TX_ACTIVE();
        bool on_exit_TX_ACTIVE();
        bool on_enter_TX_FAILURE_PENDING();
        bool on_exit_TX_FAILURE_PENDING();

        bool is_line_still_quiet();
        void publish_tx_result(TCPC_TRANSMIT_STATUS status);

        Fusb302Rtos& driver;
        State state{State::TX_IDLE};
    };
    TxController tx{*this};
    etl::atomic<TCPC_CC_LEVEL::Type> cc1_value{TCPC_CC_LEVEL::NONE};
    etl::atomic<TCPC_CC_LEVEL::Type> cc2_value{TCPC_CC_LEVEL::NONE};
    etl::atomic<TCPC_POLARITY> polarity{TCPC_POLARITY::NONE};
    etl::atomic<TCPC_BIST_MODE> bist_mode{TCPC_BIST_MODE::Off};
    etl::atomic<bool> vbus_ok{false};
    bool rx_enabled{false};
    bool has_deferred_wakeup{false};
    bool has_deferred_timer{false};


    static constexpr TCPC_FEATURES tcpc_features{
        .cc_toggling = true,
        .rx_goodcrc_send = true,
        .tx_goodcrc_wait = true,
        // Software retries are for testing only. USB PD requires the retry
        // preamble to start within 195 us after CRCReceiveTimer expires.
        // Software retries over I2C cannot reliably meet this deadline.
#if defined(FUSB302_NO_HW_RETRIES)
        .tx_retries = false
#else
        .tx_retries = true
#endif
    };

    // Call sync + param store primitives
    LeapSync<TCPC_CC_REQ> sync_fetch_cc;
    LeapSync<TCPC_POLARITY> sync_set_polarity;
    LeapSync<bool> sync_rx_enable;
    LeapSync<TCPC_BIST_MODE> sync_set_bist;
    LeapSync<> sync_hr_send;

    PD_CHUNK enqueued_tx_chunk{};

    enum DriverTimer {
        PD_CORE_TIMERS,
        LINE_QUIET_TIMER,
        HR_SEND_TIMER,
        COUNT,
    };
    static constexpr PD_TIMEOUT::Type LINE_QUIET_TIME{DriverTimer::LINE_QUIET_TIMER, PD_US_TO_TICKS(1400)};
    static constexpr PD_TIMEOUT::Type HR_SEND_TIMEOUT{DriverTimer::HR_SEND_TIMER, PD_US_TO_TICKS(5000)}; // tHardResetComplete: 4-5 ms
    Timers<DriverTimer::COUNT> timers;

};

} // namespace fusb302

} // namespace pd
