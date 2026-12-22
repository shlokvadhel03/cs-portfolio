// Reads a city bus schedule in GTFS format and plans a trip that arrives on time.
#pragma once
#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

struct Place {
    double lat = 0, lon = 0;
};

struct Stop {
    std::string id, name;
    Place place;
};

struct StopTime {
    int stop = 0, sequence = 0;
    int arrive = 0, depart = 0;  // seconds after midnight
    bool canBoard = true, canLeave = true;
};

struct Trip {
    std::string route, headsign, service;
    std::vector<StopTime> times;
};

struct Service {
    bool days[7] = {};  // Monday first
    std::string start, end;
    std::map<std::string, bool> exceptions;  // date -> runs or not
};

struct Ride {
    int trip = 0, boardStop = 0, leaveStop = 0;
    int depart = 0, arrive = 0;
};

struct Plan {
    int leaveHome = 0, reachWork = 0;
    std::vector<Ride> rides;
};

// ---------- small helpers ----------

// Splits one CSV line. Handles quotes, doubled quotes and Windows line ends.
inline std::vector<std::string> splitCsv(const std::string& line) {
    std::vector<std::string> cells(1);
    bool quoted = false;
    for (std::size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (quoted && c == '"' && i + 1 < line.size() && line[i + 1] == '"') {
            cells.back() += '"';
            ++i;
        } else if (c == '"') {
            quoted = !quoted;
        } else if (c == ',' && !quoted) {
            cells.emplace_back();
        } else if (c != '\r') {
            cells.back() += c;
        }
    }
    return cells;
}

// Reads a CSV file row by row and finds cells by column name.
class CsvReader {
public:
    explicit CsvReader(const std::string& path) : file_(path), path_(path) {
        std::string line;
        if (!file_ || !std::getline(file_, line)) throw std::runtime_error("Cannot read " + path);
        if (line.rfind("\xEF\xBB\xBF", 0) == 0) line.erase(0, 3);
        std::vector<std::string> names = splitCsv(line);
        for (std::size_t i = 0; i < names.size(); ++i) columns_[names[i]] = i;
    }
    bool next() {
        std::string line;
        while (std::getline(file_, line)) {
            if (line.empty() || line == "\r") continue;
            cells_ = splitCsv(line);
            return true;
        }
        return false;
    }
    const std::string& at(const std::string& name) const {
        auto column = columns_.find(name);
        if (column == columns_.end() || column->second >= cells_.size())
            throw std::runtime_error(path_ + " has a row with no " + name);
        return cells_[column->second];
    }
    std::string optional(const std::string& name) const {
        auto column = columns_.find(name);
        return column == columns_.end() || column->second >= cells_.size() ? "" : cells_[column->second];
    }

private:
    std::ifstream file_;
    std::string path_;
    std::unordered_map<std::string, std::size_t> columns_;
    std::vector<std::string> cells_;
};

// "07:45" or "25:10:00" to seconds. Schedules use hours past 24 after midnight.
inline int parseTime(const std::string& text) {
    int h = 0, m = 0, s = 0, used = 0;
    int length = static_cast<int>(text.size());
    bool full = std::sscanf(text.c_str(), "%d:%d:%d%n", &h, &m, &s, &used) == 3 && used == length;
    if (!full) {
        s = 0;
        full = std::sscanf(text.c_str(), "%d:%d%n", &h, &m, &used) == 2 && used == length;
    }
    if (!full || h < 0 || h > 47 || m < 0 || m > 59 || s < 0 || s > 59)
        throw std::invalid_argument("'" + text + "' is not a time like 08:30");
    return h * 3600 + m * 60 + s;
}

inline std::string showTime(int seconds) {
    int minutes = seconds / 60 % (24 * 60);
    char text[32];
    std::snprintf(text, sizeof text, "%02d:%02d", minutes / 60, minutes % 60);
    return text;
}

// Day of the week for a YYYYMMDD date, 0 = Monday. Refuses dates that do not exist.
inline int weekday(const std::string& date) {
    bool digits = date.size() == 8 && date.find_first_not_of("0123456789") == std::string::npos;
    int y = 0, m = 0, d = 0;
    if (digits) {
        y = std::stoi(date.substr(0, 4));
        m = std::stoi(date.substr(4, 2));
        d = std::stoi(date.substr(6, 2));
    }
    bool leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
    const int lengths[] = {31, leap ? 29 : 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (!digits || y < 1900 || m < 1 || m > 12 || d < 1 || d > lengths[m - 1])
        throw std::invalid_argument("'" + date + "' is not a date like 20270115");
    // Sakamoto's method, which gives 0 = Sunday.
    const int offsets[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    if (m < 3) --y;
    int sundayFirst = (y + y / 4 - y / 100 + y / 400 + offsets[m - 1] + d) % 7;
    return (sundayFirst + 6) % 7;
}

// Straight-line distance in metres (haversine formula).
inline double distance(Place a, Place b) {
    const double radians = std::acos(-1.0) / 180, earth = 6371000;
    double dLat = (b.lat - a.lat) * radians, dLon = (b.lon - a.lon) * radians;
    double h = std::pow(std::sin(dLat / 2), 2) +
               std::cos(a.lat * radians) * std::cos(b.lat * radians) * std::pow(std::sin(dLon / 2), 2);
    return 2 * earth * std::asin(std::min(1.0, std::sqrt(h)));
}

// Streets are not straight, so walks are counted 30% longer, at 80 m a minute.
inline int walkSeconds(double metres) {
    return static_cast<int>(std::ceil(metres * 1.3 / 80 * 60));
}

// ---------- the schedule ----------

class Schedule {
public:
    std::vector<Stop> stops;
    std::vector<Trip> trips;
    std::map<std::string, Service> services;

    static Schedule load(const std::string& folder) {
        Schedule s;
        std::unordered_map<std::string, int> stopIndex, tripIndex;
        std::unordered_map<std::string, std::string> routeNames;

        for (CsvReader f(folder + "/stops.txt"); f.next();) {
            std::string kind = f.optional("location_type");
            if (!kind.empty() && kind != "0") continue;  // stations and entrances
            stopIndex[f.at("stop_id")] = static_cast<int>(s.stops.size());
            s.stops.push_back({f.at("stop_id"), f.at("stop_name"),
                               {std::stod(f.at("stop_lat")), std::stod(f.at("stop_lon"))}});
        }
        for (CsvReader f(folder + "/routes.txt"); f.next();) {
            std::string name = f.optional("route_short_name");
            routeNames[f.at("route_id")] = name.empty() ? f.at("route_long_name") : name;
        }
        for (CsvReader f(folder + "/trips.txt"); f.next();) {
            tripIndex[f.at("trip_id")] = static_cast<int>(s.trips.size());
            s.trips.push_back({routeNames[f.at("route_id")], f.optional("trip_headsign"), f.at("service_id"), {}});
        }
        for (CsvReader f(folder + "/stop_times.txt"); f.next();) {
            auto trip = tripIndex.find(f.at("trip_id"));
            auto stop = stopIndex.find(f.at("stop_id"));
            // Times may be blank at minor stops. Those stops are left out.
            if (trip == tripIndex.end() || stop == stopIndex.end() || f.at("departure_time").empty() ||
                f.at("arrival_time").empty())
                continue;
            s.trips[trip->second].times.push_back(
                {stop->second, std::stoi(f.at("stop_sequence")), parseTime(f.at("arrival_time")),
                 parseTime(f.at("departure_time")), f.optional("pickup_type") != "1",
                 f.optional("drop_off_type") != "1"});
        }
        for (Trip& trip : s.trips)
            std::sort(trip.times.begin(), trip.times.end(),
                      [](const StopTime& a, const StopTime& b) { return a.sequence < b.sequence; });

        const char* names[] = {"monday", "tuesday", "wednesday", "thursday", "friday", "saturday", "sunday"};
        if (std::ifstream(folder + "/calendar.txt")) {
            for (CsvReader f(folder + "/calendar.txt"); f.next();) {
                Service& service = s.services[f.at("service_id")];
                for (int i = 0; i < 7; ++i) service.days[i] = f.at(names[i]) == "1";
                service.start = f.at("start_date");
                service.end = f.at("end_date");
            }
        }
        if (std::ifstream(folder + "/calendar_dates.txt")) {
            for (CsvReader f(folder + "/calendar_dates.txt"); f.next();)
                s.services[f.at("service_id")].exceptions[f.at("date")] = f.at("exception_type") == "1";
        }
        return s;
    }

    bool runsOn(const std::string& serviceId, const std::string& date) const {
        auto found = services.find(serviceId);
        if (found == services.end()) return false;
        const Service& service = found->second;
        auto exception = service.exceptions.find(date);
        if (exception != service.exceptions.end()) return exception->second;
        return !service.start.empty() && date >= service.start && date <= service.end &&
               service.days[weekday(date)];
    }

    // The first and last date the schedule covers.
    std::pair<std::string, std::string> coverage() const {
        std::string first = "99999999", last = "00000000";
        auto include = [&](const std::string& date) {
            first = std::min(first, date);
            last = std::max(last, date);
        };
        for (const auto& [id, service] : services) {
            if (!service.start.empty()) {
                include(service.start);
                include(service.end);
            }
            for (const auto& [date, runs] : service.exceptions)
                if (runs) include(date);
        }
        return {first, last};
    }

    // Finds the trip that lets you leave home latest and still arrive in time,
    // using one bus or two. Returns nothing if there is no such trip.
    std::optional<Plan> plan(Place home, Place work, const std::string& date, int arriveBy,
                             double maxWalkMetres = 800) const {
        std::map<int, int> fromHome = nearby(home, maxWalkMetres);
        std::map<int, int> toWork = nearby(work, maxWalkMetres);
        std::vector<int> active;
        for (int t = 0; t < static_cast<int>(trips.size()); ++t)
            if (runsOn(trips[t].service, date)) active.push_back(t);

        std::optional<Plan> best;
        auto consider = [&](const Plan& candidate) {
            if (candidate.leaveHome < 0 || candidate.reachWork > arriveBy) return;
            if (!best || candidate.leaveHome > best->leaveHome ||
                (candidate.leaveHome == best->leaveHome && candidate.reachWork < best->reachWork))
                best = candidate;
        };

        // First ride: note when each stop can be reached from home by one bus.
        std::vector<std::vector<Arrival>> arrivals(stops.size());
        for (int t : active) {
            int leaveHome = INT_MIN;
            Ride ride;
            ride.trip = t;
            for (const StopTime& time : trips[t].times) {
                if (leaveHome != INT_MIN && time.canLeave) {
                    ride.leaveStop = time.stop;
                    ride.arrive = time.arrive;
                    arrivals[time.stop].push_back({time.arrive, leaveHome, ride});
                    auto walk = toWork.find(time.stop);
                    if (walk != toWork.end()) consider({leaveHome, time.arrive + walk->second, {ride}});
                }
                auto walk = fromHome.find(time.stop);
                if (walk != fromHome.end() && time.canBoard && time.depart - walk->second > leaveHome) {
                    leaveHome = time.depart - walk->second;
                    ride.boardStop = time.stop;
                    ride.depart = time.depart;
                }
            }
        }

        // Sort by arrival and carry the latest "leave home" forward, so one
        // binary search finds the best first ride for any connecting bus.
        for (auto& list : arrivals) {
            std::sort(list.begin(), list.end(), [](const Arrival& a, const Arrival& b) { return a.at < b.at; });
            for (std::size_t i = 1; i < list.size(); ++i)
                if (list[i - 1].leaveHome > list[i].leaveHome) {
                    int at = list[i].at;
                    list[i] = list[i - 1];
                    list[i].at = at;
                }
        }

        // Second ride: go backwards from work to find where to change buses.
        std::vector<std::vector<std::pair<int, int>>> changes(stops.size());
        std::vector<bool> known(stops.size(), false);
        for (int t : active) {
            const std::vector<StopTime>& times = trips[t].times;
            int reachWork = INT_MAX;
            Ride second;
            second.trip = t;
            for (std::size_t i = times.size(); i-- > 0;) {
                const StopTime& time = times[i];
                if (reachWork <= arriveBy && time.canBoard) {
                    if (!known[time.stop]) {
                        for (int s = 0; s < static_cast<int>(stops.size()); ++s) {
                            double metres = distance(stops[s].place, stops[time.stop].place);
                            if (metres <= kChangeMetres) changes[time.stop].push_back({s, walkSeconds(metres)});
                        }
                        known[time.stop] = true;
                    }
                    for (const auto& [from, walk] : changes[time.stop]) {
                        const std::vector<Arrival>& list = arrivals[from];
                        int latest = time.depart - walk - kChangeSeconds;
                        auto after = std::upper_bound(list.begin(), list.end(), latest,
                                                      [](int value, const Arrival& a) { return value < a.at; });
                        if (after == list.begin()) continue;
                        const Arrival& first = *std::prev(after);
                        if (first.ride.trip == t) continue;
                        second.boardStop = time.stop;
                        second.depart = time.depart;
                        consider({first.leaveHome, reachWork, {first.ride, second}});
                    }
                }
                auto walk = toWork.find(time.stop);
                if (walk != toWork.end() && time.canLeave && time.arrive + walk->second < reachWork) {
                    reachWork = time.arrive + walk->second;
                    second.leaveStop = time.stop;
                    second.arrive = time.arrive;
                }
            }
        }
        return best;
    }

private:
    static constexpr double kChangeMetres = 200;  // longest walk between buses
    static constexpr int kChangeSeconds = 120;    // spare time when changing

    struct Arrival {
        int at = 0, leaveHome = 0;
        Ride ride;
    };

    std::map<int, int> nearby(Place place, double maxMetres) const {
        std::map<int, int> result;  // stop -> walking seconds
        for (int s = 0; s < static_cast<int>(stops.size()); ++s) {
            double metres = distance(place, stops[s].place);
            if (metres <= maxMetres) result[s] = walkSeconds(metres);
        }
        return result;
    }
};
