// The individual connection and disk checks. Works on macOS and Linux.
#pragma once
#include <arpa/inet.h>
#include <cerrno>
#include <chrono>
#include <fcntl.h>
#include <filesystem>
#include <memory>
#include <netdb.h>
#include <poll.h>
#include <string>
#include <sys/socket.h>
#include <system_error>
#include <unistd.h>

struct Result {
    bool ok = false;
    long milliseconds = 0;
    std::string detail;
};

using AddressList = std::unique_ptr<addrinfo, decltype(&freeaddrinfo)>;

inline long millisecondsSince(std::chrono::steady_clock::time_point start) {
    using namespace std::chrono;
    return static_cast<long>(duration_cast<milliseconds>(steady_clock::now() - start).count());
}

inline std::string addressText(const addrinfo* info) {
    char text[NI_MAXHOST] = "";
    getnameinfo(info->ai_addr, info->ai_addrlen, text, sizeof text, nullptr, 0, NI_NUMERICHOST);
    return text;
}

// Turns a host name into addresses. The list is empty if that fails.
inline AddressList lookUp(const std::string& host, const std::string& port, Result& result) {
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* found = nullptr;
    auto start = std::chrono::steady_clock::now();
    int code = getaddrinfo(host.c_str(), port.c_str(), &hints, &found);
    result.milliseconds = millisecondsSince(start);
    result.ok = code == 0;
    result.detail = result.ok ? addressText(found) : gai_strerror(code);
    return AddressList(result.ok ? found : nullptr, freeaddrinfo);
}

// Tries to open a connection to one address and gives up after the time limit.
inline bool connectTo(const addrinfo* address, int timeoutMs, std::string& problem) {
    int fd = socket(address->ai_family, address->ai_socktype, address->ai_protocol);
    if (fd < 0) {
        problem = std::generic_category().message(errno);
        return false;
    }
    // Non-blocking mode lets poll() enforce the time limit.
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
    int error = 0;
    if (connect(fd, address->ai_addr, address->ai_addrlen) != 0) {
        error = errno;
        if (error == EINPROGRESS) {
            pollfd waiting{fd, POLLOUT, 0};
            int ready = poll(&waiting, 1, timeoutMs);
            if (ready == 0) {
                error = ETIMEDOUT;
            } else if (ready < 0) {
                error = errno;
            } else {
                socklen_t size = sizeof error;
                getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &size);
            }
        }
    }
    close(fd);
    if (error != 0) problem = std::generic_category().message(error);
    return error == 0;
}

// Checks that something accepts connections at host:port.
inline Result checkPort(const std::string& host, const std::string& port, int timeoutMs) {
    Result result;
    AddressList addresses = lookUp(host, port, result);
    if (!addresses) return result;
    auto start = std::chrono::steady_clock::now();
    result.ok = false;
    std::string problem = "no address to try";
    for (const addrinfo* a = addresses.get(); a && !result.ok; a = a->ai_next)
        result.ok = connectTo(a, timeoutMs, problem);
    result.milliseconds = millisecondsSince(start);
    result.detail = result.ok ? "connected" : problem;
    return result;
}

inline Result checkDisk(const std::string& path, double minimumFreePercent) {
    Result result;
    std::error_code error;
    std::filesystem::space_info space = std::filesystem::space(path, error);
    if (error || space.capacity == 0) {
        result.detail = error ? error.message() : "size is unknown";
        return result;
    }
    double percent = 100.0 * static_cast<double>(space.available) / static_cast<double>(space.capacity);
    result.ok = percent >= minimumFreePercent;
    result.detail = std::to_string(space.available / 1000000000) + " GB free (" +
                    std::to_string(static_cast<int>(percent)) + "%)";
    return result;
}

// Reads the pattern of passes and failures the way a technician would.
inline std::string diagnose(bool internet, bool dns, bool website) {
    if (dns && website) return "The connection is working.";
    if (dns && internet) return "Internet and DNS work, but the website does not answer. The site or a firewall is the likely cause.";
    if (dns) return "Names resolve, but no connection gets out. Check for a firewall, VPN or Wi-Fi sign-in page.";
    if (internet) return "The internet works, but names do not resolve. Check the DNS settings.";
    return "No connection. Check Wi-Fi or the cable, then restart the router.";
}
