// Checks the internet connection, DNS, a website and disk space, then says
// what is most likely wrong.
#include "checks.hpp"
#include <iomanip>
#include <iostream>

namespace {

void print(const std::string& name, const Result& result, bool timed = true) {
    std::cout << (result.ok ? "[ OK ] " : "[FAIL] ") << std::left << std::setw(24) << name << result.detail;
    if (timed && result.ok) std::cout << " in " << result.milliseconds << " ms";
    std::cout << "\n";
}

}  // namespace

int main(int argc, char** argv) {
    std::string host = argc > 1 ? argv[1] : "www.uregina.ca";
    if (argc > 2 || host.empty() || host[0] == '-') {
        std::cerr << "Usage: netcheck [WEBSITE]\nExample: netcheck www.uregina.ca\n";
        return 2;
    }
    const int timeoutMs = 3000;
    const double minimumFreePercent = 10;

    // 1.1.1.1 is a public server reached by number, so this works without DNS.
    Result internet = checkPort("1.1.1.1", "443", timeoutMs);
    Result dns;
    lookUp(host, "443", dns);
    Result website;
    if (dns.ok) website = checkPort(host, "443", timeoutMs);
    else website.detail = "skipped, the name did not resolve";
    Result disk = checkDisk("/", minimumFreePercent);

    print("Internet (1.1.1.1)", internet);
    print("DNS lookup", dns);
    print("Website " + host, website);
    print("Disk space", disk, false);

    std::cout << "\n" << diagnose(internet.ok, dns.ok, website.ok) << "\n";
    if (!disk.ok) std::cout << "Disk space needs attention: less than 10% is free, or it could not be read.\n";
    return internet.ok && dns.ok && website.ok && disk.ok ? 0 : 1;
}
