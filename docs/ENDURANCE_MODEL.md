# Endurance flight and exterior

## Boarding in astronaut mode

1. In Gargantua, choose **Navigation > Endurance exterior**, then **Player > Astronaut Mode**. You start on a rotating module. Move forward with **W** until the gold hatch is underfoot. Press **F** or **E** to enter.
2. Walk around either side of the pilot seat with **WASD**. At the forward console, hold **F** and click **Flight control** to pilot from where you're standing.
3. **Space** starts or pauses time at the helm. **U** or **B** switches between a burn and coasting. During a burn, hold **W/S** for thrust along or against your view and **A/D** for lateral thrust. Release the keys for prograde thrust. **V** switches between cockpit and chase views.
4. Press **Y** or **Shift+V** to release control. This keeps the current burn or coast setting. Walk back to the rear hatch and press **F** to go outside. From the deck, **V** changes the suit camera and **Shift+V** returns to free flight.

The access deck and flight cabin are walkable. Magnetic boots limit travel to the deck perimeter. The station continues on its orbital trajectory with a finite supply of fuel. The Explorer's ground launch, automatic landing and despawn controls do not apply to Endurance.

![Endurance boarding sequence](models/Endurance.png)

## Construction

The exterior now uses a single static procedural mesh instead of a torus, twelve ellipsoids and four broad spokes. Twelve hard-sided, bevel-edged modules sit around an open ring. Their axial faces have dark recessed radiator panels, slats, perimeter rails, service hatches and small ochre markings. Narrow paired rails, diagonal braces and cylindrical engine housings connect the modules. A slender lattice docking spine, central collar and communications mast add depth through the open centre.

The visual reference is [Ely HADDAD's Endurance model on Sketchfab](https://sketchfab.com/3d-models/the-endurance-interstellar-space-exploration-f5573181da72474cb9b214bef153e3b3). Its publicly viewable preview informed the box-module silhouette, dark panels and connecting pods. This implementation is original geometry; the commercial model and its textures were not downloaded or imported. It is an interpretation, not a replica of that asset.

Coordinates are in metres. The existing 25-metre module-centre radius, spacecraft flight history, light-travel observation, ring rotation, selection radius and the two Ranger positions are preserved. Two intermodule gaps contain docking collars at the existing Ranger locations. The mesh is uploaded once with position and material colour, then submitted in one draw; metre-space face normals retain the existing spacecraft illumination without the old repeated sphere submissions.

The detailed mesh contains 12,868 triangles. At distance, a 784-triangle version keeps the module spacing and open centre. The renderer accounts for zoom when choosing between them. The deck, hatch and collision shapes remain in the rotating station frame at either level of detail.

See the [model gallery](MODELS.md) for the exterior, flight deck and other vehicles.
