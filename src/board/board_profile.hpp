#pragma once

// Board detection and resource profile for the Cap CC1101 Sub-G chat app.
//
// CardputerZero exposes the Cap directly on SPI0 + native GPIOs. CardputerQ
// reaches it through the M5IO-HUB top-HAT connector:
//   SPI       /dev/spidev2.0 (nss0 = PB12)
//   RF_SW0    gpiochip2 line 17 (PA9, UART1 TX; needs m5hub_funMode = GPIO)
//   GDO0      gpiochip2 line 18 (PA10, UART1 RX; needs m5hub_funMode = GPIO)
//   POWER_EN  gpiochip2 line 0  (PB7, HAT GPIO1)
//   NFC_CS    gpiochip2 line 2  (PB5, HAT GPIO3; keep high to deselect ST25R3916)
//   HAT_EN    /sys/class/leds/ext_5v_out/brightness
//
// Like the launcher, the board is identified from the first entry of the
// kernel devicetree `compatible` property.

#include <cstdlib>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
#if defined(__unix__) || defined(__APPLE__)
#include <unistd.h>
#endif

namespace cc1101_chat::board {

inline constexpr const char* kCompatiblePath          = "/sys/firmware/devicetree/base/compatible";
inline constexpr const char* kCompatibleEnv           = "CC1101_CHAT_BOARD_COMPATIBLE";
inline constexpr const char* kBoardEnv                = "CC1101_CHAT_BOARD";
inline constexpr const char* kCardputerZeroCompatible = "raspberrypi,0-compute-module";
inline constexpr const char* kCardputerQCompatible    = "arduino,imola";

enum class Board {
    UNKNOWN,
    CARDPUTER_ZERO,
    CARDPUTER_Q,
};

struct Profile {
    Board board                       = Board::CARDPUTER_ZERO;
    const char* name                  = "CardputerZero";
    const char* spi_device            = "/dev/spidev0.1";
    const char* gpio_chip             = "/dev/gpiochip0";
    int gdo0_gpio                     = 15;
    int rf_sw0_gpio                   = 14;
    int power_en_gpio                 = 26;
    int nfc_cs_gpio                   = -1;
    const char* mux_pins_description  = nullptr;
};

// Return the first non-empty entry of the devicetree compatible property.
// The kernel stores it as a NUL-separated list; launchers also tolerate
// newline/CR separators. Control characters become spaces and the entry is
// trimmed, matching APPLaunch's board_info_model.cpp.
inline std::string first_compatible_entry(std::string_view content)
{
    std::size_t start = 0;
    while (start <= content.size()) {
        std::size_t end = start;
        while (end < content.size() && content[end] != '\0' && content[end] != '\n' && content[end] != '\r') {
            ++end;
        }

        std::string entry;
        entry.reserve(end - start);
        for (std::size_t index = start; index < end; ++index) {
            const unsigned char character = static_cast<unsigned char>(content[index]);
            entry.push_back(character < 0x20 || character == 0x7F ? ' ' : static_cast<char>(character));
        }
        const auto first = entry.find_first_not_of(' ');
        if (first != std::string::npos) {
            const auto last = entry.find_last_not_of(' ');
            return entry.substr(first, last - first + 1);
        }

        if (end == content.size()) break;
        start = end + 1;
    }
    return {};
}

inline Board board_from_compatible(std::string_view first_compatible)
{
    if (first_compatible == kCardputerQCompatible) return Board::CARDPUTER_Q;
    if (first_compatible == kCardputerZeroCompatible) return Board::CARDPUTER_ZERO;
    return Board::UNKNOWN;
}

inline Profile profile_for(Board board)
{
    if (board == Board::CARDPUTER_Q) {
        return Profile{Board::CARDPUTER_Q,
                       "CardputerQ",
                       "/dev/spidev2.0",
                       "/dev/gpiochip2",
                       18,
                       17,
                       0,
                       2,
                       "UART1 lines 17/18 via /dev/m5io-hubdev funMode"};
    }
    return Profile{Board::CARDPUTER_ZERO,
                   "CardputerZero",
                   "/dev/spidev0.1",
                   "/dev/gpiochip0",
                   15,
                   14,
                   26,
                   -1,
                   nullptr};
}

inline std::string read_compatible_property()
{
    std::ifstream input(kCompatiblePath, std::ios::binary);
    if (!input) return {};
    std::ostringstream output;
    output << input.rdbuf();
    return output.str();
}

inline Board forced_board_from_env()
{
    const char* value = std::getenv(kBoardEnv);
    if (!value || value[0] == '\0') return Board::UNKNOWN;
    const std::string_view text(value);
    if (text == "cardputerq" || text == "CardputerQ" || text == "q" || text == "Q") return Board::CARDPUTER_Q;
    if (text == "cardputerzero" || text == "CardputerZero" || text == "zero" || text == "Zero") {
        return Board::CARDPUTER_ZERO;
    }
    return Board::UNKNOWN;
}

inline Board detect_board()
{
    if (const auto forced = forced_board_from_env(); forced != Board::UNKNOWN) return forced;

    std::string raw;
    if (const char* override_value = std::getenv(kCompatibleEnv); override_value && override_value[0] != '\0') {
        raw = override_value;
    } else {
        raw = read_compatible_property();
    }

    const auto board = board_from_compatible(first_compatible_entry(raw));
    if (board != Board::UNKNOWN) return board;

#if defined(__unix__) || defined(__APPLE__)
    // Missing/unknown compatible: fall back to the device nodes that exist.
    const bool zero_spi = ::access("/dev/spidev0.1", F_OK) == 0;
    const bool q_spi    = ::access("/dev/spidev2.0", F_OK) == 0;
    if (q_spi && !zero_spi) return Board::CARDPUTER_Q;
#endif
    return Board::CARDPUTER_ZERO;
}

inline Profile detect_profile()
{
    return profile_for(detect_board());
}

}  // namespace cc1101_chat::board
