// Can I get to this job by bus, and when do I have to leave?
#include "transit.hpp"
#include <iostream>

namespace {

const char* kHelp =
    "Usage: buscheck FOLDER --from LAT,LON --to LAT,LON --date YYYYMMDD --arrive HH:MM [--walk METRES]\n\n"
    "FOLDER holds the unzipped city bus schedule (GTFS files).\n"
    "To get LAT,LON, right-click a place in Google Maps and copy the numbers.\n";

double toNumber(const std::string& text) {
    std::size_t used = 0;
    double value = 0;
    try {
        value = std::stod(text, &used);
    } catch (const std::logic_error&) {
        used = std::string::npos;
    }
    if (used != text.size() || !std::isfinite(value)) throw std::invalid_argument("'" + text + "' is not a number");
    return value;
}

Place toPlace(const std::string& text) {
    std::size_t comma = text.find(',');
    if (comma == std::string::npos) throw std::invalid_argument("'" + text + "' is not LAT,LON");
    Place place{toNumber(text.substr(0, comma)), toNumber(text.substr(comma + 1))};
    if (std::abs(place.lat) > 90 || std::abs(place.lon) > 180)
        throw std::invalid_argument("'" + text + "' is not a place on Earth");
    return place;
}

void print(const Schedule& schedule, const Plan& plan, int arriveBy) {
    std::cout << "Yes. Leave home by " << showTime(plan.leaveHome) << " and arrive at "
              << showTime(plan.reachWork) << ", " << (arriveBy - plan.reachWork) / 60 << " min early.\n\n";
    for (const Ride& ride : plan.rides) {
        const Trip& trip = schedule.trips[ride.trip];
        std::cout << "  " << showTime(ride.depart) << "  Bus " << trip.route << " (" << trip.headsign << ")\n"
                  << "         from " << schedule.stops[ride.boardStop].name << "\n"
                  << "  " << showTime(ride.arrive) << "  Get off at " << schedule.stops[ride.leaveStop].name << "\n";
    }
    std::cout << "\nDoor to door: " << (plan.reachWork - plan.leaveHome + 59) / 60
              << " min. Walking times are estimates.\n";
}

int run(int argc, char** argv) {
    if (argc < 2 || std::string(argv[1]).rfind("--", 0) == 0) {
        std::cout << kHelp;
        return 2;
    }
    std::map<std::string, std::string> options;
    const std::set<std::string> allowed = {"--from", "--to", "--date", "--arrive", "--walk"};
    for (int i = 2; i < argc; i += 2) {
        if (!allowed.count(argv[i])) throw std::invalid_argument("Unknown option " + std::string(argv[i]));
        if (i + 1 == argc) throw std::invalid_argument(std::string(argv[i]) + " needs a value");
        options[argv[i]] = argv[i + 1];
    }
    for (const char* name : {"--from", "--to", "--date", "--arrive"})
        if (!options.count(name)) throw std::invalid_argument(std::string("Missing ") + name);

    Place home = toPlace(options["--from"]), work = toPlace(options["--to"]);
    std::string date = options["--date"];
    weekday(date);  // refuses a date that does not exist
    int arriveBy = parseTime(options["--arrive"]);
    double walk = options.count("--walk") ? toNumber(options["--walk"]) : 800;
    if (walk <= 0) throw std::invalid_argument("--walk must be more than 0");

    Schedule schedule = Schedule::load(argv[1]);
    auto [first, last] = schedule.coverage();
    if (date < first || date > last) {
        std::cout << "This schedule covers " << first << " to " << last << ", not " << date
                  << ". Download the current one from the city.\n";
        return 1;
    }
    std::optional<Plan> plan = schedule.plan(home, work, date, arriveBy, walk);
    if (!plan) {
        std::cout << "No. No trip with one or two buses arrives by " << showTime(arriveBy) << ".\n";
        return 1;
    }
    print(schedule, *plan, arriveBy);
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    try {
        return run(argc, argv);
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << "\n";
        return 2;
    }
}
