# Rendered block spec

A view of the user's own engine as a solid piece of metal, in the style of 1990s CAD and early raytracers. Think Pro/ENGINEER shaded view or a POV-Ray test image. It should look rendered on a 1996 workstation, and look good at it. Nothing like this was prototyped, so there is no screenshot. Use your judgement and look at your own output.

Both the live view and the Render button are drawn on the CPU by the C++ core, as software of that time did. There is no WebGL. The live view is a z-buffered triangle rasteriser writing 720 × 540 indexed pixels with a 256-colour palette and ordered dithering, scaled up without smoothing. The dithering is part of the look.

## Style

**Do**
- Gouraud shading in the live view: light per vertex, interpolate. Visible facets on round parts are right (24 to 32 sides).
- One white key light from the upper left, a weak blue fill from the right, flat ambient.
- Phong highlights, tight and white, a little too shiny.
- A background gradient from `#1c2a4a` at the top to `#8fa3bd` at the bottom.
- Flat, saturated material colours.
- Black feature edges as an option, on by default, 1px.
- The same XYZ triad as the other views.

**Don't**
- No physically based materials, environment photos, normal maps, ambient occlusion, bloom, depth of field, film grain or soft shadows.
- No glTF models from elsewhere. All geometry comes from the engine's parameters.

| Material | Diffuse | Specular power | Used on |
|---|---|---|---|
| Cast iron | `#6d7276` | 12 | block (inline and V), crank |
| Cast aluminium | `#a9b0b5` | 25 | head, pan, flat-engine block, intake |
| Machined steel | `#c3c9ce` | 70 | rods, pulleys, flywheel, deck faces |
| Piston aluminium | `#d0d3d2` | 45 | pistons |
| Header steel | `#8c7a66` | 50 | headers |
| Paint | user's choice, default `#a01818` | 60 | cam covers, optional block |
| Rubber | `#1a1a1a` | 5 | belt, hoses |

Finishes: **As cast**, **Polished** (a chrome look from a simple banded sky and ground map, the 90s trick), **Painted**.

## The Render button

The live view is Gouraud shaded. A **Render** button then draws one still with a small Whitted raytracer: hard shadows, one or two mirror bounces, a checkerboard floor in two greys. It fills in **line by line from the top**, as those programs did, at 640 × 480 or the viewport's shape, scaled up without smoothing. Run it on its own thread so sound and controls keep going. Any change or drag cancels it. The finished picture can be saved as PNG.

## Geometry

Everything follows the model, in millimetres:

| Part | Rule |
|---|---|
| Bore spacing | bore + wall, with wall about 0.09 × bore and at least 7 mm |
| Deck height | stroke/2 + rod length + piston compression height |
| Bank angle | from the model: inline, 60, 72, 90 or 180 degrees |
| Bank offset | one rod width between opposite cylinders that share a pin |
| Block | crankcase, bulged cylinder walls, ribs, freeze plugs, main cap bolts, deck face |
| Head | ports on each side, spark plug wells, bolts, cam cover with ribs and filler cap |
| Oil pan | sump at the rear, drain plug |
| Headers | one pipe per cylinder, **centreline length equal to the header setting**, bent smoothly into a collector |
| Intake | plenum, one runner per cylinder at the model's runner length, throttle body |
| Turbo | only when boost is above 0: two housings, on the collector, sized with airflow |
| Front | crank pulley, alternator, belt |
| Rear | flywheel with ring gear teeth |
| Inside | pistons with rings and pins, rods, crank with counterweights and correct pin angles, valves, cams |

The crank, pin angles, piston positions and valve lifts come from the solver's own kinematics. Don't write a second set.

## Controls

- Row above the viewport: Shaded, See inside, Explode, Edges, Finish, Render.
- **See inside** cuts the block, head and covers on the plane through the bores and fills the cut faces with flat red hatching, as section views were drawn. The moving parts stay whole.
- **Explode** slides groups apart along sensible axes, with a slider.
- Drag to orbit, wheel or + and − to zoom, arrow keys to orbit, a Reset button. Vertical orbit stops before it flips.
- Picking a part in the model tree outlines it in the view. Clicking a part selects it in the tree.
- The engine turns at 1/20 speed like the section view, and stands still with reduced motion set.
- Build changes show at once, with no Solve needed, because this view is geometry.

## Checks

- Look at screenshots of every preset from the front three-quarter, side, top, exploded and cut views.
- Look for flipped normals, gaps at pipe ends, pipes through the block, floating bolts, flat-engine parts that assume a vertical bank, and a V12 that runs off the view.
- Fit the whole engine in the frame when a preset loads, from a single to a V12.
- Triangle count at most about 100,000 for a V12.
