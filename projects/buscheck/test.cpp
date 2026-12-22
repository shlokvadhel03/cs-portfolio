#include "../check.hpp"
#include "transit.hpp"

// A tiny made-up city. Stops sit on a line about 1.1 km apart, so only one is
// within walking distance of each place.
Schedule sampleCity() {
    Schedule s;
    s.stops = {{"A", "Home St", {50.40, -104.60}}, {"B", "Downtown", {50.41, -104.60}},
               {"C", "Work Ave", {50.42, -104.60}}, {"D", "Far Rd", {50.43, -104.60}}};
    Service weekdays;
    for (int i = 0; i < 5; ++i) weekdays.days[i] = true;
    weekdays.start = "20270101";
    weekdays.end = "20270331";
    weekdays.exceptions["20270215"] = false;  // holiday
    weekdays.exceptions["20270213"] = true;   // extra Saturday
    s.services["W"] = weekdays;
    auto at = [](int stop, int sequence, const char* time) {
        return StopTime{stop, sequence, parseTime(time), parseTime(time)};
    };
    s.trips = {{"1", "Downtown", "W", {at(0, 1, "08:00"), at(1, 2, "08:10")}},
               {"1", "Downtown", "W", {at(0, 1, "08:20"), at(1, 2, "08:30")}},
               {"2", "Work", "W", {at(1, 1, "08:31"), at(2, 2, "08:40")}},
               {"2", "Work", "W", {at(1, 1, "08:35"), at(2, 2, "08:45")}},
               {"9", "Direct", "W", {at(0, 1, "07:30"), at(2, 2, "07:50")}}};
    return s;
}

int main() {
    using Bad = std::invalid_argument;
    std::vector<std::string> cells = splitCsv("1,\"Main, \"\"East\"\"\",,x\r");
    check(cells.size() == 4 && cells[1] == "Main, \"East\"" && cells[2].empty() && cells[3] == "x", "CSV quotes and blanks");

    check(parseTime("07:45") == 27900 && parseTime("25:10:00") == 90600, "times, including after midnight");
    checkThrows<Bad>([] { parseTime("8.30"); }, "a badly written time is refused");
    checkThrows<Bad>([] { parseTime("08:75"); }, "75 minutes is refused");
    check(showTime(90600) == "01:10", "25:10 is shown as 01:10");

    check(weekday("20261222") == 1 && weekday("20240229") == 3 && weekday("20270101") == 4, "days of the week");
    checkThrows<Bad>([] { weekday("20270229"); }, "February 29 in a normal year is refused");
    double km = distance({50, -104}, {51, -104}) / 1000;
    check(km > 111.1 && km < 111.3, "one degree of latitude is about 111.2 km");

    Schedule city = sampleCity();
    check(city.runsOn("W", "20270115") && !city.runsOn("W", "20270116"), "weekday service skips Saturday");
    check(!city.runsOn("W", "20270215") && city.runsOn("W", "20270213"), "holidays and extra days are followed");
    check(!city.runsOn("W", "20270401"), "nothing runs after the schedule ends");

    Place home{50.40, -104.60}, work{50.42, -104.60};
    auto direct = city.plan(home, work, "20270115", parseTime("08:00"));
    check(direct && direct->rides.size() == 1 && direct->leaveHome == parseTime("07:30"), "finds the direct bus");
    auto change = city.plan(home, work, "20270115", parseTime("09:00"));
    check(change && change->rides.size() == 2 && change->leaveHome == parseTime("08:20") &&
              change->reachWork == parseTime("08:45"), "takes the later bus and leaves 2 minutes to change");
    auto tight = city.plan(home, work, "20270115", parseTime("08:41"));
    check(tight && tight->leaveHome == parseTime("08:00"), "does not count on a 1 minute change");
    check(!city.plan(home, work, "20270115", parseTime("07:49")), "says no when nothing arrives in time");
    check(!city.plan(home, work, "20270116", parseTime("09:00")), "says no on a day without service");
    check(!city.plan(home, {50.43, -104.60}, "20270115", parseTime("23:00")), "says no when no bus goes there");
    return report();
}
