// Saves help desk tickets in a SQLite database.
#pragma once
#include <sqlite3.h>
#include <stdexcept>
#include <string>
#include <vector>

struct Ticket {
    int id = 0;
    std::string title, requester, category, priority, status, createdAt, closedAt, resolution;
    int tier = 1;
};

struct Event {
    std::string at, action, note;
};

struct Stats {
    int open = 0, closed = 0, escalated = 0;
    double averageHoursToClose = 0;
};

// One prepared SQL statement. Values are bound with ?, never joined into the
// SQL text, so a title like  x'); DROP TABLE tickets;--  is stored as plain text.
class Statement {
public:
    Statement(sqlite3* db, const std::string& sql) : db_(db) {
        if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt_, nullptr) != SQLITE_OK)
            throw std::runtime_error(sqlite3_errmsg(db));
    }
    ~Statement() { sqlite3_finalize(stmt_); }
    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;

    Statement& bind(const std::string& value) {
        check(sqlite3_bind_text(stmt_, ++next_, value.c_str(), -1, SQLITE_TRANSIENT));
        return *this;
    }
    Statement& bind(int value) {
        check(sqlite3_bind_int(stmt_, ++next_, value));
        return *this;
    }
    // Moves to the next row. Returns false when there are no more rows.
    bool step() {
        int code = sqlite3_step(stmt_);
        if (code == SQLITE_ROW) return true;
        if (code == SQLITE_DONE) return false;
        throw std::runtime_error(sqlite3_errmsg(db_));
    }
    std::string text(int column) const {
        const unsigned char* value = sqlite3_column_text(stmt_, column);
        return value ? reinterpret_cast<const char*>(value) : "";
    }
    int number(int column) const { return sqlite3_column_int(stmt_, column); }
    double decimal(int column) const { return sqlite3_column_double(stmt_, column); }

private:
    void check(int code) {
        if (code != SQLITE_OK) throw std::runtime_error(sqlite3_errmsg(db_));
    }
    sqlite3* db_;
    sqlite3_stmt* stmt_ = nullptr;
    int next_ = 0;
};

class TicketStore {
public:
    explicit TicketStore(const std::string& path) {
        if (sqlite3_open(path.c_str(), &db_) != SQLITE_OK) {
            std::string message = sqlite3_errmsg(db_);
            sqlite3_close(db_);
            throw std::runtime_error("Cannot open " + path + ": " + message);
        }
        try {
            run("PRAGMA foreign_keys = ON");
            run("CREATE TABLE IF NOT EXISTS tickets ("
                " id INTEGER PRIMARY KEY,"
                " title TEXT NOT NULL,"
                " requester TEXT NOT NULL,"
                " category TEXT NOT NULL,"
                " priority TEXT NOT NULL CHECK (priority IN ('low','normal','high','urgent')),"
                " tier INTEGER NOT NULL DEFAULT 1 CHECK (tier BETWEEN 1 AND 3),"
                " status TEXT NOT NULL DEFAULT 'open' CHECK (status IN ('open','closed')),"
                " created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,"
                " closed_at TEXT,"
                " resolution TEXT)");
            run("CREATE TABLE IF NOT EXISTS events ("
                " id INTEGER PRIMARY KEY,"
                " ticket_id INTEGER NOT NULL REFERENCES tickets(id),"
                " at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,"
                " action TEXT NOT NULL,"
                " note TEXT NOT NULL)");
        } catch (...) {
            sqlite3_close(db_);
            throw;
        }
    }
    ~TicketStore() { sqlite3_close(db_); }
    TicketStore(const TicketStore&) = delete;
    TicketStore& operator=(const TicketStore&) = delete;

    int add(const std::string& title, const std::string& requester,
            const std::string& category, const std::string& priority) {
        requireText(title, "title");
        requireText(requester, "requester");
        requireText(category, "category");
        if (priority != "low" && priority != "normal" && priority != "high" && priority != "urgent")
            throw std::invalid_argument("Priority must be low, normal, high or urgent");
        Transaction change(*this);
        Statement(db_, "INSERT INTO tickets (title, requester, category, priority) VALUES (?,?,?,?)")
            .bind(title).bind(requester).bind(category).bind(priority).step();
        int id = static_cast<int>(sqlite3_last_insert_rowid(db_));
        log(id, "opened", title);
        change.commit();
        return id;
    }

    Ticket get(int id) {
        Statement query(db_, std::string(kSelect) + " WHERE id = ?");
        query.bind(id);
        if (!query.step()) throw std::invalid_argument("There is no ticket " + std::to_string(id));
        return read(query);
    }

    // Most urgent first, then oldest first.
    std::vector<Ticket> list(bool includeClosed) {
        std::string sql = kSelect;
        if (!includeClosed) sql += " WHERE status = 'open'";
        sql += " ORDER BY status DESC, CASE priority WHEN 'urgent' THEN 0 WHEN 'high' THEN 1"
               " WHEN 'normal' THEN 2 ELSE 3 END, id";
        Statement query(db_, sql);
        std::vector<Ticket> tickets;
        while (query.step()) tickets.push_back(read(query));
        return tickets;
    }

    std::vector<Event> history(int id) {
        get(id);
        Statement query(db_, "SELECT at, action, note FROM events WHERE ticket_id = ? ORDER BY id");
        query.bind(id);
        std::vector<Event> events;
        while (query.step()) events.push_back({query.text(0), query.text(1), query.text(2)});
        return events;
    }

    void note(int id, const std::string& text) {
        requireText(text, "note");
        requireOpen(id);
        log(id, "note", text);
    }

    void escalate(int id, const std::string& reason) {
        requireText(reason, "reason");
        Ticket ticket = requireOpen(id);
        if (ticket.tier == 3) throw std::invalid_argument("Ticket is already at tier 3");
        Transaction change(*this);
        Statement(db_, "UPDATE tickets SET tier = tier + 1 WHERE id = ?").bind(id).step();
        log(id, "escalated to tier " + std::to_string(ticket.tier + 1), reason);
        change.commit();
    }

    void close(int id, const std::string& resolution) {
        requireText(resolution, "resolution");
        requireOpen(id);
        Transaction change(*this);
        Statement(db_, "UPDATE tickets SET status = 'closed', closed_at = CURRENT_TIMESTAMP,"
                       " resolution = ? WHERE id = ?").bind(resolution).bind(id).step();
        log(id, "closed", resolution);
        change.commit();
    }

    Stats stats() {
        Statement query(db_,
            "SELECT COALESCE(SUM(status = 'open'), 0), COALESCE(SUM(status = 'closed'), 0),"
            " COALESCE(SUM(tier > 1), 0),"
            " COALESCE(AVG((julianday(closed_at) - julianday(created_at)) * 24), 0) FROM tickets");
        query.step();
        return {query.number(0), query.number(1), query.number(2), query.decimal(3)};
    }

private:
    static constexpr const char* kSelect =
        "SELECT id, title, requester, category, priority, tier, status, created_at,"
        " closed_at, resolution FROM tickets";

    // Undoes every change since it was created, unless commit() was called.
    // This keeps a ticket and its history in step if something fails halfway.
    class Transaction {
    public:
        explicit Transaction(TicketStore& store) : store_(store) { store_.run("BEGIN"); }
        ~Transaction() { if (!done_) sqlite3_exec(store_.db_, "ROLLBACK", nullptr, nullptr, nullptr); }
        Transaction(const Transaction&) = delete;
        Transaction& operator=(const Transaction&) = delete;
        void commit() { store_.run("COMMIT"); done_ = true; }
    private:
        TicketStore& store_;
        bool done_ = false;
    };

    void run(const std::string& sql) { Statement(db_, sql).step(); }

    void log(int id, const std::string& action, const std::string& note) {
        Statement(db_, "INSERT INTO events (ticket_id, action, note) VALUES (?,?,?)")
            .bind(id).bind(action).bind(note).step();
    }
    Ticket requireOpen(int id) {
        Ticket ticket = get(id);
        if (ticket.status != "open") throw std::invalid_argument("Ticket is already closed");
        return ticket;
    }
    static void requireText(const std::string& value, const std::string& name) {
        if (value.find_first_not_of(" \t\r\n") == std::string::npos)
            throw std::invalid_argument("The " + name + " cannot be empty");
    }
    static Ticket read(const Statement& row) {
        Ticket t;
        t.id = row.number(0);
        t.title = row.text(1);
        t.requester = row.text(2);
        t.category = row.text(3);
        t.priority = row.text(4);
        t.tier = row.number(5);
        t.status = row.text(6);
        t.createdAt = row.text(7);
        t.closedAt = row.text(8);
        t.resolution = row.text(9);
        return t;
    }

    sqlite3* db_ = nullptr;
};
