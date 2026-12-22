// Help desk ticket tracker. Run it with no arguments to see the commands.
#include "store.hpp"
#include <iomanip>
#include <iostream>
#include <map>

namespace {

const char* kHelp =
    "Help desk ticket tracker\n\n"
    "  helpdesk add TITLE --by NAME [--category WORD] [--priority low|normal|high|urgent]\n"
    "  helpdesk list [--all]\n"
    "  helpdesk show ID\n"
    "  helpdesk note ID TEXT\n"
    "  helpdesk escalate ID REASON\n"
    "  helpdesk close ID RESOLUTION\n"
    "  helpdesk stats\n\n"
    "Tickets are saved in helpdesk.db. Add --db FILE to use another file.\n";

struct Arguments {
    std::vector<std::string> words;
    std::map<std::string, std::string> options;
};

Arguments parse(int argc, char** argv) {
    Arguments result;
    for (int i = 1; i < argc; ++i) {
        std::string word = argv[i];
        if (word == "--all") {
            result.options[word] = "yes";
        } else if (word == "--db" || word == "--by" || word == "--category" || word == "--priority") {
            if (i + 1 == argc) throw std::invalid_argument(word + " needs a value");
            result.options[word] = argv[++i];
        } else if (word.rfind("--", 0) == 0) {
            throw std::invalid_argument("Unknown option " + word);
        } else {
            result.words.push_back(word);
        }
    }
    return result;
}

std::string option(const Arguments& args, const std::string& name, const std::string& fallback) {
    auto found = args.options.find(name);
    return found == args.options.end() ? fallback : found->second;
}

int toId(const std::string& text) {
    try {
        std::size_t used = 0;
        int id = std::stoi(text, &used);
        if (used == text.size() && id > 0) return id;
    } catch (const std::logic_error&) {
    }
    throw std::invalid_argument("'" + text + "' is not a ticket number");
}

void printList(const std::vector<Ticket>& tickets) {
    if (tickets.empty()) {
        std::cout << "No tickets.\n";
        return;
    }
    std::cout << std::left << std::setw(5) << "ID" << std::setw(10) << "PRIORITY" << std::setw(6)
              << "TIER" << std::setw(8) << "STATUS" << std::setw(12) << "FROM" << "TITLE\n";
    for (const Ticket& t : tickets)
        std::cout << std::setw(5) << t.id << std::setw(10) << t.priority << std::setw(6) << t.tier
                  << std::setw(8) << t.status << std::setw(12) << t.requester << t.title << "\n";
}

void printTicket(TicketStore& store, int id) {
    Ticket t = store.get(id);
    std::cout << "Ticket " << t.id << ": " << t.title << "\n"
              << "From " << t.requester << ", " << t.category << ", " << t.priority
              << " priority, tier " << t.tier << ", " << t.status << "\n\n";
    for (const Event& e : store.history(id))
        std::cout << e.at << " UTC  " << e.action << ": " << e.note << "\n";
}

int run(const Arguments& args) {
    if (args.words.empty()) {
        std::cout << kHelp;
        return 0;
    }
    const std::string& command = args.words[0];
    const std::map<std::string, std::size_t> wordCount = {
        {"add", 2}, {"list", 1}, {"show", 2}, {"note", 3}, {"escalate", 3}, {"close", 3}, {"stats", 1}};
    auto expected = wordCount.find(command);
    if (expected == wordCount.end() || args.words.size() != expected->second) {
        std::cerr << "That command is not complete. Put text with spaces in quotes.\n\n" << kHelp;
        return 1;
    }

    TicketStore store(option(args, "--db", "helpdesk.db"));
    if (command == "add") {
        int id = store.add(args.words[1], option(args, "--by", ""),
                           option(args, "--category", "general"), option(args, "--priority", "normal"));
        std::cout << "Opened ticket " << id << ".\n";
    } else if (command == "list") {
        printList(store.list(args.options.count("--all") > 0));
    } else if (command == "stats") {
        Stats s = store.stats();
        std::cout << "Open: " << s.open << "\nClosed: " << s.closed << "\nEscalated: " << s.escalated
                  << "\nAverage hours to close: " << std::fixed << std::setprecision(1)
                  << s.averageHoursToClose << "\n";
    } else {
        int id = toId(args.words[1]);
        if (command == "show") {
            printTicket(store, id);
        } else if (command == "note") {
            store.note(id, args.words[2]);
            std::cout << "Note added to ticket " << id << ".\n";
        } else if (command == "escalate") {
            store.escalate(id, args.words[2]);
            std::cout << "Ticket " << id << " is now at tier " << store.get(id).tier << ".\n";
        } else {
            store.close(id, args.words[2]);
            std::cout << "Closed ticket " << id << ".\n";
        }
    }
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    try {
        return run(parse(argc, argv));
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << "\n";
        return 1;
    }
}
