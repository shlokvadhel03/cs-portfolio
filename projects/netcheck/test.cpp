#include "../check.hpp"
#include "checks.hpp"

int main() {
    // A listening socket on this computer stands in for a website, so the
    // tests give the same answer without an internet connection.
    int server = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t size = sizeof address;
    bool ready = bind(server, reinterpret_cast<sockaddr*>(&address), sizeof address) == 0 &&
                 listen(server, 1) == 0 &&
                 getsockname(server, reinterpret_cast<sockaddr*>(&address), &size) == 0;
    check(ready, "test server started");
    std::string port = std::to_string(ntohs(address.sin_port));

    check(checkPort("127.0.0.1", port, 1000).ok, "an open port passes");
    close(server);
    Result closed = checkPort("127.0.0.1", port, 1000);
    check(!closed.ok && !closed.detail.empty(), "a closed port fails and says why");

    Result dns;
    check(lookUp("127.0.0.1", "80", dns) && dns.detail == "127.0.0.1", "an address resolves to itself");
    Result bad;
    check(!lookUp("no-such-host.invalid", "80", bad) && !bad.ok && !bad.detail.empty(), "an unknown name fails");

    check(checkDisk("/", 0).ok, "disk space can be read");
    check(!checkDisk("/", 101).ok, "too little free space fails");
    check(!checkDisk("/no/such/folder", 0).ok, "a missing folder fails");

    check(diagnose(true, true, true) == "The connection is working.", "all good");
    check(diagnose(false, true, true) == "The connection is working.", "a blocked 1.1.1.1 alone is not an outage");
    check(diagnose(true, false, false).find("DNS settings") != std::string::npos, "DNS problem");
    check(diagnose(true, true, false).find("website does not answer") != std::string::npos, "website problem");
    check(diagnose(false, true, false).find("firewall, VPN") != std::string::npos, "blocked connection");
    check(diagnose(false, false, false).find("No connection") != std::string::npos, "no connection");
    return report();
}
