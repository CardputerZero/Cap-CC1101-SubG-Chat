#include "board/board_profile.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>

namespace {

#define CHECK(condition)                                                                         \
    do {                                                                                         \
        if (!(condition)) {                                                                      \
            std::fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #condition); \
            return 1;                                                                            \
        }                                                                                        \
    } while (false)

}  // namespace

int main()
{
    using namespace cc1101_chat::board;

    char q_compatible[] = "arduino,imola\0qcom,qrb2210\0qcom,qcm2290";
    const std::string_view q_text(q_compatible, sizeof(q_compatible) - 1);
    CHECK(first_compatible_entry(q_text) == "arduino,imola");
    CHECK(board_from_compatible(first_compatible_entry(q_text)) == Board::CARDPUTER_Q);

    CHECK(first_compatible_entry("raspberrypi,0-compute-module\n") == "raspberrypi,0-compute-module");
    CHECK(board_from_compatible(first_compatible_entry("raspberrypi,0-compute-module")) == Board::CARDPUTER_ZERO);
    CHECK(board_from_compatible(first_compatible_entry("unknown,board")) == Board::UNKNOWN);

    char noisy[] = "\0\n\r  arduino,imola  \0qcom,qrb2210";
    CHECK(first_compatible_entry(std::string_view(noisy, sizeof(noisy) - 1)) == "arduino,imola");

    CHECK(first_compatible_entry("") == "");
    CHECK(first_compatible_entry("\0\n\r") == "");
    CHECK(board_from_compatible("") == Board::UNKNOWN);

    const Profile q = profile_for(Board::CARDPUTER_Q);
    CHECK(q.board == Board::CARDPUTER_Q);
    CHECK(std::strcmp(q.name, "CardputerQ") == 0);
    CHECK(std::strcmp(q.spi_device, "/dev/spidev2.0") == 0);
    CHECK(std::strcmp(q.gpio_chip, "/dev/gpiochip2") == 0);
    CHECK(q.gdo0_gpio == 18);
    CHECK(q.rf_sw0_gpio == 17);
    CHECK(q.power_en_gpio == 0);
    CHECK(q.nfc_cs_gpio == 2);

    const Profile zero = profile_for(Board::CARDPUTER_ZERO);
    CHECK(zero.board == Board::CARDPUTER_ZERO);
    CHECK(std::strcmp(zero.spi_device, "/dev/spidev0.1") == 0);
    CHECK(std::strcmp(zero.gpio_chip, "/dev/gpiochip0") == 0);
    CHECK(zero.gdo0_gpio == 15);
    CHECK(zero.rf_sw0_gpio == 14);
    CHECK(zero.power_en_gpio == 26);
    CHECK(zero.nfc_cs_gpio == -1);

#if defined(__unix__) || defined(__APPLE__)
    unsetenv(kBoardEnv);
    setenv(kCompatibleEnv, "arduino,imola", 1);
    CHECK(detect_board() == Board::CARDPUTER_Q);
    setenv(kCompatibleEnv, "raspberrypi,0-compute-module", 1);
    CHECK(detect_board() == Board::CARDPUTER_ZERO);
    setenv(kBoardEnv, "cardputerq", 1);
    CHECK(detect_board() == Board::CARDPUTER_Q);
    unsetenv(kCompatibleEnv);
    unsetenv(kBoardEnv);
#endif
    return 0;
}
