# Live temperature

The live engine has heat masses. The code is `core/src/heat.cpp`, stepped once per engine cycle from `Engine::heat_cycle`. Solve doesn't use it: Solve is a warm engine whose cooling always copes, so its numbers are those from before. It does follow the temperature of the outside air.

## The path of the heat

```
gas in the cylinders ─► head ─────────────────────────► coolant ─► thermostat ─► radiator ─► air
                     ├► exhaust valve ─► seat, guide ─► head
                     ├► piston ─► rings, skirt (64%) ─► coolant
                     │         └► underside (36%) ───► oil ─► block, oil cooler ─► coolant (rotary: ─► air)
                     └► liner ───────────────────────► coolant
friction ─► half to the coolant, half to the oil
exhaust gas ─► pipe walls ─► moving air and radiation;  part of the headers' share ─► back of the exhaust valve
```
A rotary has a hot housing half, a rotor that gives all its heat to the oil inside it, and a cool housing half.

**Nothing on the left is assumed.** The heat into each wall is what the gas solver took out of the gas there (Woschni's law, as before), the pipe heat comes from the pipe solver, and friction from the engine's own friction torque. The model adds them up over a cycle and moves the masses.

## What it does to the engine

| Effect | How |
|---|---|
| Cold oil raises friction | The two parts of the friction law that oil resists are multiplied by (viscosity / viscosity at 100 °C)^0.3 |
| Hot walls heat the charge | The gas solver sees the live temperatures of head, piston, liner and intake runners |
| Hot charge brings knock closer | Nothing extra: the knock integral uses the gas temperature |
| Hot exhaust pipes | Wall temperature in the pipe solver: wave speed and sound follow |
| Boiling | At 129 °C the coolant boils off past the cap. Walls without coolant heat up |
| Overheating does damage | Above the limits below, rings or seals leak more for good, until `REPAIR`. Above 577 °C a piston or the head melts through and the fire is out |

## Values

| Value | Used | Source |
|---|---|---|
| Thermostat opens, fully open | 78 °C, 90 °C | Honda K20A 19301-PNA-003, as [sold](https://www.hybrid-racing.com/products/honda-k20a-k24a1-thermostat-19301-pna-003) |
| Fan switches | about 95 °C | Fan switch for the same engine, as [sold](https://www.evasivemotorsports.com/store/product/k-tuned-fan-switch-acura-rsx/) |
| Friction with viscosity, exponent | 0.3 | Published range [0.3 to 0.7](https://www.researchgate.net/publication/290560606_) (Shayler and others). The choice in it is an estimate: it makes a 20 °C engine 2.3 times as stiff in those parts, and cold engines have about twice the friction |
| 10W-30 viscosity | 9.9 mm²/s at 100 °C, 58 at 40 | **Estimate**, Vogel's law through values inside the grade of SAE J300 at 100 °C |
| Oil above 100 °C | no less friction | **Estimate**, the low point of Stribeck's curve |
| Piston heat to the rings and skirt | 64% | [Quoted from a thesis](https://bobistheoilguy.com/forums/threads/crankcase-oil-heating-thought-exercise.251135/), 64 to 68% |
| Friction heat to the oil | half | **Estimate** after Heywood ch. 13, where pistons and rings are about half of friction |
| Heat capacities | aluminium 900, iron 460, steel 500, half glycol 3500, oil 2100 J/(kg K) | Handbook values |
| Metal thicknesses, resistances | as Solve has them; head 10 mm, crown 12, liner 6, housing 10, rotor face 8 | **Estimate** |
| Coolant, block, oil | 3 kg, 20 kg aluminium, 2 kg per litre; a rotary counts double, 1.5 and 1.5 times | **Estimate** from common cars |
| Pump flow | 2 kg/s at redline for 2 litres | **Estimate** |
| Radiator | 0.23 m² and 2600 W/K at 8 m/s for 2 litres at 7900 rpm; others by air flow at redline | **Estimate**. The formula for crossed streams is Incropera's (ch. 11) |
| Air through it | 2 m/s always, 8 with the fan | **Estimate**, a test stand |
| Rotary oil cooler | 900 W/K at 8 m/s, opens from 60 to 70 °C | **Estimate** |
| Exhaust valve | 25 g and 1.5 W/K to the seat for 30 mm | **Estimate**. Gives 590 to 800 °C at full load |
| Exhaust pipe | 2 mm steel, 30 W/(m² K) outside, emissivity 0.8 | **Estimate**, outside as in Solve |
| Coolant boils | 129 °C | Half glycol under a 1.1 bar cap, handbook |
| Damage begins | head 310 °C, liner 250, piston 400; rotary housing 330 | **Estimate** |
| How fast | 0.02 mm² past the rings per second for each 10 K over; a rotary's seals leak 0.04 times more | **Estimate** |
| Melts | 577 °C | Aluminium and silicon, the eutectic of piston and head alloys |

One set for all engines. Nothing was fitted to an engine's power, and the calibrated constants are untouched.

## What was checked (stage 16)

- Heat in minus heat out equals heat stored to rounding, over cold starts, full load and boiling. The heat from the chambers and from friction is added up a second time outside the model: within 0.85 and 0.54%.
- Four cold starts settle inside the thermostat's range, at 78, 82 and 90 °C settings.
- Six minutes of full load: at 0.4 of the fitted radiator both engines boil and lose power for good. At 1.5 both stay at 96 °C and lose none.
- 0 °C oil: 2.5 times the friction of the warm K20A2 at 3000 rpm, 14% less torque.
- Air at 45 instead of 15 °C: 7% less torque from the K20A2, 4 points less knock margin. The 13B-REW, always at its knock limit, gives up 1.8 degrees of spark.
- Warm, at 20 speeds of the four reference engines, the live engine is within 0.7% of the one from before, whose walls were held. Solve is the same to 9 digits.
- The warm-up speed-up scales only the time of the heat masses. Held at 4000 rpm and at idle, sound and speed are the same at 1 and 20 times.

## Limits

- All cylinders share one set of temperatures. Rear cylinders don't run hotter here.
- There is no car: no heat soak under a bonnet, and the wind doesn't grow with speed.
- With the fan on `AUTO`, 95 °C rules at part load without wind, not the thermostat.
- With the speed-up on, overheating also comes faster.
