# Game rules (v1)

| Rule | Value |
|---|---|
| Arena | 4000 x 4000, cells are kept fully inside |
| Food | target 800, 1 mass each, refilled up to 20 per tick |
| Start mass | 10 |
| Radius | 4 * sqrt(mass) |
| Speed | max(40, 400 / mass^0.25) units/s |
| Eat food | food centre inside the cell's radius, +1 mass |
| Eat player | eater mass >= 1.25 * victim mass AND centres closer than eater's radius; eater gains the victim's full mass |
| Death | victim becomes dead until it sends Respawn |
| Spawn | best of 5 random points (farthest from the nearest alive player) |
| Stats (per life) | peakMass, kills |

Simplifications: pairs are resolved in player-id order, and masses update as
eating happens within a tick. No mass decay, splitting or viruses in v1.