# Help desk tracker

Keeps support tickets in a SQLite database: who reported a problem, how urgent it is, what was tried, and how it was fixed.

```bash
make
./helpdesk add "Cannot log in" --by Asha --category account --priority urgent
./helpdesk list
./helpdesk note 1 "Reset the password, still locked"
./helpdesk escalate 1 "Account is locked on the server"
./helpdesk close 1 "Unlocked by the server team"
./helpdesk show 1
./helpdesk stats
```

## How it works

- `store.hpp` has the database code. `main.cpp` reads the command and prints the answer.
- There are two tables: `tickets`, and `events` for the history of each ticket.
- User text is passed to SQL with `?` placeholders, so typing SQL into a title cannot change the database.
- A ticket and its history are saved in one transaction. If one fails, neither is saved.

## Limits

One person uses it at a time, on one computer. There are no user accounts.
