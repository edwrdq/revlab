# revlab rotary add-on

1. Unzip into the repo root, next to `revlab-pack/`, and commit it.
2. Run the V8 and V12 sound fix first, since rotaries use the same sound path.
3. Paste `GOAL_ROTARY.txt`. It stops when the rotaries can be heard.
4. For part 2, paste `GOAL_2_WITH_ROTARY.txt` instead of the earlier part 2 goal.

`reference/` holds exact 13B geometry (e 15, R 105, b 80 mm, 10:1), computed outside the project on 24 December 2026. In `rotary_13b_geometry.csv`, the origin is the housing centre, x is the long axis, and the chamber is the one at compression top centre at 0 degrees, on the +y side. Lead and trail follow the direction of rotation, which is anticlockwise. In `rotary_13b_flank.csv`, radius is from the rotor centre and the angle runs from one apex to the next.
