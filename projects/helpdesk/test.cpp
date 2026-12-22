#include "../check.hpp"
#include "store.hpp"
#include <cstdio>

int main() {
    using Bad = std::invalid_argument;
    TicketStore store(":memory:");
    check(store.stats().open == 0, "an empty database has no tickets");

    int printer = store.add("Printer offline", "Sam", "hardware", "normal");
    int login = store.add("Cannot log in", "Asha", "account", "urgent");
    check(store.list(false).size() == 2 && store.list(false)[0].id == login, "urgent tickets come first");

    std::string attack = "x'); DROP TABLE tickets;--";
    int odd = store.add(attack, "Lee", "general", "low");
    check(store.get(odd).title == attack && store.list(false).size() == 3, "SQL typed into a title is stored as text");

    checkThrows<Bad>([&] { store.add("  ", "Sam", "general", "low"); }, "an empty title is refused");
    checkThrows<Bad>([&] { store.add("Title", "Sam", "general", "asap"); }, "an unknown priority is refused");
    checkThrows<Bad>([&] { store.get(999); }, "an unknown ticket is refused");
    checkThrows<Bad>([&] { store.history(999); }, "history of an unknown ticket is refused");

    store.escalate(login, "Account locked on the server");
    store.escalate(login, "Needs a directory admin");
    check(store.get(login).tier == 3, "escalating twice reaches tier 3");
    checkThrows<Bad>([&] { store.escalate(login, "Again"); }, "tier 3 cannot be escalated");

    store.note(printer, "Restarted the spooler");
    store.close(printer, "Replaced the network cable");
    Ticket closed = store.get(printer);
    check(closed.status == "closed" && !closed.closedAt.empty(), "closing sets the status and time");
    check(closed.resolution == "Replaced the network cable", "closing saves the fix");
    check(store.history(printer).size() == 3, "history has opened, note and closed");
    checkThrows<Bad>([&] { store.close(printer, "Twice"); }, "a closed ticket cannot be closed again");
    checkThrows<Bad>([&] { store.note(printer, "Late"); }, "a closed ticket cannot take notes");

    check(store.list(false).size() == 2 && store.list(true).size() == 3, "list hides closed tickets unless asked");
    check(store.list(true).back().id == printer, "closed tickets come last");
    Stats s = store.stats();
    check(s.open == 2 && s.closed == 1 && s.escalated == 1, "stats count each group");

    const char* file = "test-helpdesk.db";
    std::remove(file);
    { TicketStore(file).add("Saved", "Sam", "general", "low"); }
    check(TicketStore(file).get(1).title == "Saved", "tickets are still there after reopening the file");
    std::remove(file);
    checkThrows<std::runtime_error>([] { TicketStore("/no/such/folder/x.db"); }, "a bad path is reported");
    return report();
}
