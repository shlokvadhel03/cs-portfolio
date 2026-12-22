# Shlok Vadhel, computer science portfolio

Four small C++ programs, each built around an everyday problem.

**[See the portfolio page](https://shlokvadhel03.github.io/cs-portfolio/)**

| Project | What it does | Main skills |
|---|---|---|
| [Help desk tracker](projects/helpdesk) | Logs, escalates and closes support tickets | C++, SQL, SQLite |
| [Network checker](projects/netcheck) | Finds out why a computer is offline | C++, sockets, DNS |
| [Bus commute checker](projects/buscheck) | Says if a Regina job is reachable by bus, and when to leave | C++, data structures, open data |
| [AI clip finder](projects/clipfinder) | Checks AI suggestions before they reach a video edit | C++, AI prompts, video timecode |

## Build and test

You need a C++17 compiler, `make` and SQLite. On a Mac, `xcode-select --install` gives you all three. On Ubuntu, run `sudo apt install build-essential libsqlite3-dev`.

```bash
make all
make test
```

These programs run on macOS and Linux. They were built with AI assistance.

**Contact:** shlokvadhel@gmail.com
