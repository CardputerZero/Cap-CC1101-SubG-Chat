#pragma once

#include <string>
#include <vector>

namespace cc1101_chat::hal {

// Switches the M5IO-HUB dual-role pins (PA9/PA10 = gpiochip2 lines 17/18,
// the HAT UART pins used for CC1101 RF_SW0/GDO0 on CardputerQ) between their
// native UART1 function and plain GPIO through /dev/m5io-hubdev.
//
// The generic m5io-hub GPIO driver only issues pinMode/digitalWrite; it does
// not change the MCU pin mux by itself, so the app must switch the UART pins
// explicitly before requesting them as GPIOs. The node is root-only and only
// one opener is allowed, so it is opened and closed around each operation.
class CardputerQMux {
public:
    CardputerQMux() = default;

    CardputerQMux(const CardputerQMux&)            = delete;
    CardputerQMux& operator=(const CardputerQMux&) = delete;

    bool switch_to_gpio(const std::vector<unsigned int>& pins, std::string& error) noexcept;

    // Restore every pin this object switched back to its native function.
    bool restore_native(std::string& error) noexcept;

    bool gpio_owned() const noexcept
    {
        return !_gpio_pins.empty();
    }

private:
    std::vector<unsigned int> _gpio_pins;
};

}  // namespace cc1101_chat::hal
