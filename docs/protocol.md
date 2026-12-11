# Agar.io Clone: Network Protocol (v1)

## Overview
The server is authoritative. Clients send only their input (mouse direction)
and render what the server tells them.

| Channel | Used for | Why |
|---|---|---|
| TCP | handshake, player join/leave, death, food (full list + deltas) | must arrive, in order |
| UDP | input, cell snapshots | latency matters; newest data supersedes lost data |

Both channels use port 7777 by default (TCP and UDP port spaces are separate).

## Rates
- Simulation: 30 Hz
- Snapshots: 15 Hz (every 2nd tick)
- Client input: up to 30 Hz

## Encoding
- All integers little-endian, floats are IEEE-754 binary32 (written as u32).
- Strings: u8 length + bytes (UTF-8, max 255; nicknames max 16 bytes).
- Lists: u16 count + items.
- Receivers must bounds-check everything and drop malformed packets.

## Framing
TCP frame:
```
[u16 length][u8 type][payload]       length = 1 + payload size (max 65535)
```
UDP datagram (both directions, max 1200 bytes):
```
[u8 type][u32 sessionId][u32 token][payload]
```
The server drops UDP datagrams whose sessionId/token do not match a session.

## Connection flow
```
Client                                   Server
  |--- TCP connect ------------------------>|
  |--- Hello {version, nickname} ---------->|
  |<-- Welcome {playerId, token, ...} ------|   (or Reject {reason}, then close)
  |<-- FoodInit {all food} -----------------|
  |<-- PlayerJoined x N (existing players) -|
  |--- UDP Bind (repeat every 250 ms) ----->|
  |<-- UDP BindAck -------------------------|
  |--- UDP Input ... ---------------------->|   playing
  |<-- UDP Snapshot ... --------------------|
  |<-- TCP FoodUpdate / PlayerJoined / Died |
  |--- TCP Respawn ------------------------>|   after Died
```
Leaving = closing the TCP connection. The server also drops a session with
no valid UDP input for 10 seconds.

## TCP messages
| Type | Id | Dir | Payload |
|---|---|---|---|
| Hello | 1 | C>S | u16 protocolVersion, string nickname |
| Welcome | 2 | S>C | u32 playerId, u32 token, u16 udpPort, u8 tickRate, u8 snapshotRate, f32 worldWidth, f32 worldHeight |
| Reject | 3 | S>C | u8 reason (1 full, 2 bad version, 3 bad nickname) |
| FoodInit | 4 | S>C | list of Food |
| FoodUpdate | 5 | S>C | u16 n + n x u32 eatenIds, list of Food spawned |
| PlayerJoined | 6 | S>C | u32 playerId, string nickname |
| PlayerLeft | 7 | S>C | u32 playerId |
| Died | 8 | S>C | u32 killerId, f32 finalMass |
| Respawn | 9 | C>S | (empty) |

Food = u32 id, f32 x, f32 y (12 bytes).

## UDP messages
| Type | Id | Dir | Payload |
|---|---|---|---|
| Bind | 1 | C>S | (empty) |
| BindAck | 2 | S>C | (empty) |
| Input | 3 | C>S | u32 seq, f32 dirX, f32 dirY |
| Snapshot | 4 | S>C | u32 tick, u32 lastInputSeq, list of CellState |

CellState = u32 playerId, f32 x, f32 y, f32 mass (16 bytes).

## Rules
- Input: the server applies the input with the highest seq and ignores older ones.
  The direction is normalized server-side; clients are never trusted.
- Snapshots are full state: a lost snapshot is replaced by the next one.
  The client renders about 2 snapshots (~130 ms) in the past and interpolates.
- A snapshot may only contain cells relevant to the receiving player.
  Hard limit: 1200 bytes = 73 cells at 16 bytes each.

## Bandwidth (50 players)
Snapshot: 19 + 16 x 50 = 819 bytes x 15 Hz = ~12 KB/s per client,
~0.6 MB/s total outbound. Input: 21 bytes x 30 Hz = ~0.6 KB/s per client.

## Reserved for later
Leaderboard (step 9), account login (step 9), Ping/RTT measurement.

## Client behaviour
- Input is sent at 30 Hz, continuously (also when the mouse is still).
- The client renders 2 snapshot intervals (~133 ms) in the past and
  interpolates between the two snapshots that bracket the render time.
  No extrapolation: if data stalls, the picture freezes.
- UDP Bind is retried every 250 ms for up to 5 s. The first valid Snapshot
  also counts as an acknowledgement.
- No valid snapshot for 5 s = connection lost.
- The radius formula (4 * sqrt(mass)) lives in common/Rules.hpp and is shared.
- The leaderboard (top 10 by mass) is computed locally from the newest
    snapshot and the PlayerJoined names; it needs no extra messages.