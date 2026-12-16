# Endurance flight and exterior

## Boarding in astronaut mode

1. In Gargantua, choose **Navigation > Endurance exterior**, then **Player > Astronaut Mode**. You start on a rotating module. Move forward with **W** until the gold hatch is underfoot. Press **F** or **E** to enter.
2. Walk around either side of the pilot seat with **WASD**. At the forward console, hold **F** and click **Flight control** to pilot from where you're standing.
3. **Space** starts or pauses time at the helm. **U** or **B** switches between a burn and coasting. During a burn, hold **W/S** for thrust along or against your view and **A/D** for lateral thrust. Release the keys for prograde thrust. **V** switches between cockpit and chase views.
4. Press **Y** or **Shift+V** to release control. This keeps the current burn or coast setting. Walk back to the rear hatch and press **F** to go outside. From the deck, **V** changes the suit camera and **Player > Leave astronaut or flight controls** returns to free flight.

The access deck and flight cabin are walkable. Magnetic boots limit travel to the deck perimeter. The station continues on its orbital trajectory with a finite supply of fuel. The Explorer's ground launch, automatic landing and despawn controls do not apply to Endurance.

![Endurance boarding sequence](models/Endurance.png)

## Construction

The exterior now uses a single static procedural mesh instead of a torus, twelve ellipsoids and four broad spokes. Twelve hard-sided, bevel-edged modules sit around an open ring. Their axial faces have dark recessed radiator panels, slats, perimeter rails, service hatches and small ochre markings. Narrow paired rails, diagonal braces and cylindrical engine housings connect the modules. A slender lattice docking spine, central collar and communications mast add depth through the open centre.

The visual reference is [Ely HADDAD's Endurance model on Sketchfab](https://sketchfab.com/3d-models/the-endurance-interstellar-space-exploration-f5573181da72474cb9b214bef153e3b3). Its publicly viewable preview informed the box-module silhouette, dark panels and connecting pods. This implementation is original geometry; the commercial model and its textures were not downloaded or imported. It is an interpretation, not a replica of that asset.

The module centres sit 50 metres from the rotation axis. The two Ranger berths sit opposite each other at the same radius. Crew hatches and docking collars retain their original dimensions. The renderer uses a simpler exterior mesh at a distance and takes camera zoom into account when choosing the level of detail.

## Walkable ring on a spawned Endurance

Allow 128 metres of clear, level ground for deployment. Use the lift between the aft hatch and the flight deck to reach the ring. The floor has a radius of 54 metres, making a lap about 339 metres. The passage is 5.32 metres wide and 4.25 metres high before furnishings. Observation bays alternate with gardens, galleys, bunks and medical bays.

The centrifuge takes eight seconds to reach Earth gravity at the floor. Use **Alt+C** from the ring or a docked Ranger to start or stop it. The crew module and docking collar stay stationary while the ring spins.

See the [model gallery](MODELS.md) for the exterior, flight deck and other vehicles.
