# Agar.io Clone: Database Architecture

MySQL 8.0, InnoDB, utf8mb4. Database name: `agario`.
Schema script: `server/sql/schema.sql`.

## 1. Purpose

The game itself runs entirely in memory. The database only stores what must
survive a server restart:

1. **Accounts**: so a player's name is theirs and their stats can be tracked.
2. **Scores**: one row for every life a logged-in player finishes.

Guests (players who just type a nickname) are never stored.

## 2. Entity relationship

```mermaid
erDiagram
    accounts ||--o{ scores : "has many"
    accounts {
        INT_UNSIGNED id PK
        VARCHAR16 username UK
        VARCHAR255 password_hash
        TIMESTAMP created_at
        TIMESTAMP last_login_at
    }
    scores {
        BIGINT_UNSIGNED id PK
        INT_UNSIGNED account_id FK
        INT_UNSIGNED peak_mass
        SMALLINT_UNSIGNED kills
        INT_UNSIGNED survival_seconds
        TIMESTAMP ended_at
    }
```

One account has zero or more scores. Deleting an account deletes its scores
(`ON DELETE CASCADE`).

## 3. Tables

### accounts
| Column | Type | Notes |
|---|---|---|
| id | INT UNSIGNED, auto-increment | Primary key. Also what `scores` points to. |
| username | VARCHAR(16), UNIQUE | Same 16-byte limit as the network protocol. The default collation is case- and accent-insensitive, so `Alice`, `alice` and `ALICE` count as the same name. |
| password_hash | VARCHAR(255) | A salted, slow hash in a self-describing string (e.g. Argon2id). **Never the password itself.** The wide column leaves room for any algorithm. |
| created_at | TIMESTAMP | Set automatically on insert. |
| last_login_at | TIMESTAMP, NULL | Updated on each successful login. NULL = never logged in. |

### scores
| Column | Type | Notes |
|---|---|---|
| id | BIGINT UNSIGNED, auto-increment | Primary key. |
| account_id | INT UNSIGNED | Foreign key to `accounts.id`. |
| peak_mass | INT UNSIGNED | Highest mass reached during that life (server value rounded down). |
| kills | SMALLINT UNSIGNED | Players eaten during that life. |
| survival_seconds | INT UNSIGNED | How long the life lasted. |
| ended_at | TIMESTAMP | Set automatically when the row is inserted, which is when the life ends. |

A "life" ends when the player is eaten, or when they disconnect while alive.

## 4. Indexes

| Index | Purpose |
|---|---|
| `accounts.PRIMARY (id)` | Lookup by id. |
| `accounts.uq_accounts_username` | Login lookup by name, and enforces unique names. |
| `scores.PRIMARY (id)` | Row identity. |
| `scores.idx_scores_account_peak (account_id, peak_mass DESC)` | A player's own best scores. It also serves as the index MySQL requires on the foreign key column. |
| `scores.idx_scores_peak (peak_mass DESC)` | Global top list without sorting the whole table. |

## 5. Key queries

```sql
-- Login: fetch the hash for a username (the server verifies it in C++)
SELECT id, password_hash FROM accounts WHERE username = ?;

-- Register
INSERT INTO accounts (username, password_hash) VALUES (?, ?);

-- After a successful login
UPDATE accounts SET last_login_at = CURRENT_TIMESTAMP WHERE id = ?;

-- Save a finished life
INSERT INTO scores (account_id, peak_mass, kills, survival_seconds)
VALUES (?, ?, ?, ?);

-- All-time leaderboard: best life per account
SELECT a.username,
       MAX(s.peak_mass) AS best_mass,
       SUM(s.kills)     AS total_kills,
       COUNT(*)         AS lives
FROM scores s
JOIN accounts a ON a.id = s.account_id
GROUP BY a.id, a.username
ORDER BY best_mass DESC
LIMIT 10;
```

The `?` marks are **prepared-statement parameters**. User input is never pasted
into SQL text.

## 6. Database users and privileges

| User | Used by | Privileges |
|---|---|---|
| `root` | You, for setup and maintenance only | Everything |
| `agario`@`localhost` | The game server | `SELECT, INSERT, UPDATE` on `agario.*` |

The server user cannot `DELETE`, `DROP` or `ALTER`. If the server were ever
compromised, the damage is limited.

## 7. How the server will use it (planned for 9b/9c)

The game server is single-threaded, and a database call can take milliseconds
to seconds. A blocking call inside the tick loop would freeze every player.

```
 game thread (Asio io_context)                 DB worker thread
 -----------------------------                 ----------------
 handle Login message
   -> push job into queue ------------------->  pop job
      (no waiting)                              run prepared statement
 keep ticking at 30 Hz                          on its own MySQL connection
                                                  |
 completion handler runs here  <-- asio::post --- result
   -> reply to the client
```

- One worker thread owns the one MySQL connection, and no other thread touches it.
- Jobs and results are plain data (strings, numbers), so no game objects are shared.
- If the database is down, the game keeps running. Login and score saving fail
  gracefully, and guests can still play.

## 8. Security notes

- **Passwords are hashed server-side with a slow, salted algorithm.**
- **Prepared statements only.** No SQL is ever built by string concatenation.
- **The game protocol is not encrypted.** A password typed into the client
  crosses the network as plain TCP. That is acceptable on a LAN or localhost
  for a learning project, but **do not reuse a real password**, and do not
  expose this server to the internet without adding TLS.
- Keep the database password out of git. The server will read it from an
  environment variable or an untracked config file.

## 9. Setup

1. Make sure MySQL 8.0 is running and you can log in as `root`.
2. Run `server/sql/schema.sql` as root. It creates the database and both tables.
3. As root, create the server's database user and grant it privileges.
4. Verify with `SHOW TABLES;` and `SHOW GRANTS FOR 'agario'@'localhost';`.

Detailed commands are in the mentor notes for step 9a and repeated in the
cheat sheet below.

## 10. Backup and restore

```
mysqldump -u root -p agario > agario-backup.sql
mysql -u root -p agario < agario-backup.sql
```
(`<` does not work in PowerShell. Use `cmd.exe`, or `SOURCE` inside the client.)

## 11. Planned changes

- Player tracking in the game World: record spawn time, to produce `survival_seconds`.
- Protocol v2: `Register` / `Login` messages (guests keep using `Hello`).
- Possibly a `schema_version` table once the schema starts changing.