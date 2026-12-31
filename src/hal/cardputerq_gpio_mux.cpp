#include "hal/cardputerq_gpio_mux.hpp"

#if defined(CC1101_CHAT_ENABLE_LINUX_RADIO) && CC1101_CHAT_ENABLE_LINUX_RADIO && defined(__linux__)

#include <cerrno>
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace cc1101_chat::hal {
namespace {

// Minimal copy of the M5IO-HUB user-space UAPI
// (m5stack-linux-dtoverlays/modules/CardputerQ/m5io-hub-uapi.h).
// Keep the struct layout and ioctl numbers in sync with that header.
constexpr char kHubdevPath[]              = "/dev/m5io-hubdev";
constexpr char kHubdevIocMagic            = 'M';
constexpr uint32_t kHubdevAbiVersion      = 1;
constexpr uint32_t kHubdevCapGpioFunMode  = 1U << 1;
constexpr uint32_t kGpioFunNative         = 0;
constexpr uint32_t kGpioFunGpio           = 1;

struct HubdevInfo {
    uint32_t abi_version;
    uint32_t capabilities;
    uint32_t reserved[2];
};

struct GpioFunModeRequest {
    uint32_t pin;
    uint32_t mode;
    uint32_t mode_info;
    uint32_t reserved;
};

constexpr unsigned long kIoctlHubdevInfo = _IOWR(kHubdevIocMagic, 0x00, HubdevInfo);
constexpr unsigned long kIoctlGpioFunMode = _IOWR(kHubdevIocMagic, 0x02, GpioFunModeRequest);

class Fd {
public:
    explicit Fd(int fd) : _fd(fd) {}
    ~Fd()
    {
        if (_fd >= 0) ::close(_fd);
    }
    Fd(const Fd&)            = delete;
    Fd& operator=(const Fd&) = delete;
    int get() const
    {
        return _fd;
    }

private:
    int _fd;
};

std::string ioctlError(const char* action, unsigned int pin, int code)
{
    return std::string(action) + " pin " + std::to_string(pin) + ": " + std::strerror(code);
}

bool setFunMode(int fd, unsigned int pin, uint32_t mode, std::string& error) noexcept
{
    GpioFunModeRequest request{};
    request.pin  = pin;
    request.mode = mode;
    errno        = 0;
    if (::ioctl(fd, kIoctlGpioFunMode, &request) < 0) {
        error = ioctlError(mode == kGpioFunGpio ? "switch to GPIO" : "restore native mode", pin, errno);
        return false;
    }
    if (request.mode_info != mode) {
        error = "unexpected funMode readback for pin " + std::to_string(pin) + ": wanted " + std::to_string(mode) +
                ", got " + std::to_string(request.mode_info);
        return false;
    }
    return true;
}

}  // namespace

bool CardputerQMux::switch_to_gpio(const std::vector<unsigned int>& pins, std::string& error) noexcept
{
    error.clear();
    if (_gpio_pins == pins) return true;
    if (!_gpio_pins.empty()) {
        if (!restore_native(error)) return false;
        error.clear();
    }
    if (pins.empty()) return true;

    errno     = 0;
    const int fd = ::open(kHubdevPath, O_RDWR | O_CLOEXEC);
    if (fd < 0) {
        error = std::string("open ") + kHubdevPath + ": " + std::strerror(errno) +
                " (CardputerQ UART1 GPIO mux needs root and the m5io-hubdev UAPI)";
        return false;
    }
    Fd guard(fd);

    HubdevInfo info{};
    errno = 0;
    if (::ioctl(fd, kIoctlHubdevInfo, &info) < 0) {
        error = std::string("query ") + kHubdevPath + ": " + std::strerror(errno);
        return false;
    }
    if (info.abi_version != kHubdevAbiVersion) {
        error = "unsupported m5io-hubdev ABI " + std::to_string(info.abi_version);
        return false;
    }
    if ((info.capabilities & kHubdevCapGpioFunMode) == 0) {
        error = "m5io-hubdev firmware does not advertise GPIO funMode";
        return false;
    }

    std::vector<unsigned int> switched;
    switched.reserve(pins.size());
    for (const unsigned int pin : pins) {
        if (!setFunMode(fd, pin, kGpioFunGpio, error)) {
            // Roll back the pins we already switched while the node is still open.
            std::vector<unsigned int> pending;
            for (const unsigned int done : switched) {
                std::string rollback_error;
                if (!setFunMode(fd, done, kGpioFunNative, rollback_error)) {
                    pending.push_back(done);
                    error += "; rollback " + rollback_error;
                }
            }
            _gpio_pins = std::move(pending);
            return false;
        }
        switched.push_back(pin);
    }

    _gpio_pins = std::move(switched);
    return true;
}

bool CardputerQMux::restore_native(std::string& error) noexcept
{
    error.clear();
    if (_gpio_pins.empty()) return true;

    errno = 0;
    const int fd = ::open(kHubdevPath, O_RDWR | O_CLOEXEC);
    if (fd < 0) {
        error = std::string("open ") + kHubdevPath + ": " + std::strerror(errno);
        return false;
    }
    Fd guard(fd);

    std::vector<unsigned int> pending;
    for (const unsigned int pin : _gpio_pins) {
        std::string pin_error;
        if (!setFunMode(fd, pin, kGpioFunNative, pin_error)) {
            pending.push_back(pin);
            if (error.empty()) error = pin_error;
        }
    }
    _gpio_pins = std::move(pending);
    return _gpio_pins.empty();
}

}  // namespace cc1101_chat::hal

#endif
