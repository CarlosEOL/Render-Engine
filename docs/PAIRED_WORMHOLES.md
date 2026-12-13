# Saturn and Gargantua wormholes

The Saturn mouth and Gargantua mouth are a fictional, traversable pair. Both use the existing rotating Damour–Solodukhin optical geometry, a 1,000 km throat radius and the same geometric spin/deformation parameters. Neither mouth is a luminous surface or an absorbing black-hole horizon.

The Solar mouth retains its authored Saturn satellite orbit. The Gargantua mouth follows an illustrative inclined orbit with a 300 AU semimajor axis and 0.02 eccentricity. This placement is an engine scene choice, not a claim about the movie's orbital data. The Gargantua mouth is selectable and searchable as **Gargantua Wormhole**.

The view through each mouth uses a cached floating-point destination environment. Saturn shows the Gargantua sky and accretion disc; Gargantua shows the Solar System from the Saturn mouth. Captures omit the portal itself to prevent recursive rendering. The 512-pixel cube faces refresh once per simulated hour, avoiding a second full scene render every frame. Background capture does not regenerate or evict the active camera's streamed star cells.

The authored exterior rotation is shared between optical rendering and camera transport; the reverse mouth uses its transpose. Local foreground occlusion is compared against the engine's logarithmic depth encoding. The remote view remains nonemissive, so the mouth does not acquire a star's camera flare.

## Flying the route

In an FTL-capable ship, select **Saturn** or **Saturn Kerr Wormhole** with **F3**. Set the course with **G**, then press **G** again to engage. You can also use **Ctrl+G** to engage immediately. The drive stops 20 km short of the moving entrance. The marker gives the remaining distance to the surface of the throat. Use **Ctrl+M** to toggle it and **V** to switch between the cockpit and chase camera. Fly through the entrance under normal power.

Inside, you can turn and look back at Saturn or look ahead into the Gargantua system. The ship coasts through automatically. Thrust resumes at the exit. To return, turn around and fly back through the same opening. Any ship that reaches an entrance can cross, including a drifting ship without a pilot.

## Watching another ship

Watch from the entrance to see the ship shrink into the opening. After it emerges, its image follows its actual flight on the far side. The view is directional. Looking back from the exit shows the sky beyond the entrance without a duplicate ship or crew. Nearby observers at the destination see the physical ship once it emerges.

The entrance view uses a compressed optical distance to keep a small hull visible against a 1,000 km throat. The image has no collision volume or separate tracking marker.

## Transit model

The engine tests the entire movement segment against the moving mouth, so a fast approach cannot skip the entrance. A grazing miss stays outside. Free cameras and detached suits cross directly. A spacecraft follows a finite path in four spatial coordinates. For a mouth radius R and lateral offset b, the path bends through a half circle of radius √(R² − b²) in the plane of travel and the extra coordinate. The lateral offset stays fixed. The fourth coordinate rises from zero, peaks halfway through, then falls to zero at the other mouth.

The simulated geometry accelerates the ship through the first half of the arc and decelerates it through the second. A typical head-on crossing takes about six seconds of flight time. The destination frame rotates the ship, its view and its velocity together. The effect uses the two sky captures and an approximate light path through the bend. This is a fictional extension to the exterior optical model. It does not solve the gravitational field of the ship.

The object finder exposes **Saturn Kerr Wormhole** under Saturn and **Gargantua Wormhole** under Gargantua. Select a mouth and use **Go to selection** to approach it, then fly forward. These scene connections are fictional and separate from black-hole horizon entry.
