# Bus commute checker

Find out if a job is reachable by bus before you apply. Give it two places and a start time, and it finds the latest time you can leave home.

## Use it

1. Download Regina's bus schedule: <https://opengis.regina.ca/reginagtfs/google_transit.zip>
2. Unzip it into a folder called `data` here.
3. Run:

```bash
make
./buscheck data --from 50.4040,-104.6610 --to 50.4501,-104.6100 --date 20270115 --arrive 09:00
```

Pick a date the schedule covers. The program tells you if it does not.

## How it works

- It reads GTFS files, a format many cities publish, so it is not limited to Regina.
- It finds stops within 800 metres of each place, using the haversine distance formula.
- It looks for trips with one bus or two, and leaves at least 2 minutes to change.
- First rides are sorted by arrival time, so a binary search finds the best connection for each second bus.

I compared its answers with a separate brute-force search on 18 random trips in Regina's 2026 schedule. The leave-home time matched on every one.

## Limits

- Walking time is an estimate from straight-line distance, not real sidewalks.
- It uses the printed schedule, not live bus locations.
- It does not plan trips that start before midnight and end after it.

Schedule data comes from the City of Regina and is not included here. See the [city's terms](https://open.regina.ca/pages/terms-of-use).
