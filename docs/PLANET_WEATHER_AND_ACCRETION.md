# Planet weather, auroras and accretion appearance

Cloud coverage now follows broad circulation instead of a uniform spherical noise threshold. The map combines equatorial convection, drier subtropics, broken midlatitude fronts, scattered banks and smaller cloud erosion. Three circulation bands advect independently in the rotating planet frame. The orbital shell and surface volume sample the same map, including storms, so descent does not swap weather patterns.

Up to three seeded cyclones occupy warm ocean basins, away from the equator and poles. Their envelopes grow and decay over several simulated days, with clear eyes, irregular eyewalls, spiral rainbands and hemisphere-dependent rotation. Land and unsuitable temperatures suppress these tropical systems. These are bounded visual weather systems, not a meteorological forecast or a fluid simulation. Their basis is [NOAA's tropical-cyclone guidance](https://www.noaa.gov/jetstream/tropical/tropical-cyclone-introduction).

## Weather and aurora controls

Open **Settings → Performance → Weather** or **Aurora**. In solo play, press **/** to start a command. In multiplayer, open session chat with **Enter**. The following commands change only your own settings. They are case insensitive. The two modes are saved independently and both default to Randomized.

| Command | Effect |
| --- | --- |
| `/weather Randomized` | Follow the seeded weather simulation. |
| `/weather Live` | Apply current conditions near the simulated Earth's surface. |
| `/weather aurora Off` | Disable auroral light. |
| `/weather aurora Half` | Use the Full oval with half the emitted light and half the ray samples. |
| `/weather aurora Full` | Keep the oval active. Magnetic latitude, daylight, clouds and terrain still affect visibility. |
| `/weather aurora Randomized` | Alternate quiet and active periods in simulation time. Stellar eruptions can trigger an event. |
| `/weather aurora Live` | Drive Earth's auroral intensity and equatorward expansion from current geomagnetic activity. Other planets keep their own simulated cycles. |

**Allow internet for weather and auroras this session** is shared by both menus and starts unchecked on each launch. Only a selected Live mode can start its requests. Clearing the checkbox cancels pending results and discards cached readings. Without fresh data, surface weather falls back to Randomized and Earth's Live auroras stay dark. **View → Weather** pauses the surface weather independently of auroras. Host-set forecasts retain priority within their 20 km area.

Live weather uses [Open-Meteo current conditions](https://open-meteo.com/en/docs) ([CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)). The free endpoint is for [non-commercial use](https://open-meteo.com/en/terms). The engine requests the camera's **in-game** latitude and longitude rounded to 0.1° within 13.5 km of Earth's reference surface. It does not query device location. After two seconds in a grid cell, the engine requests modeled conditions, with at least 30 seconds between requests and a 15-minute refresh at a stationary site. Readings older than 30 minutes expire. Humidity, wind, temperature, precipitation, cloud cover and weather codes drive local effects. Precipitation totals are converted to hourly rates and mapped to particle density. Ocean waves and the distant planetary climate remain simulated.

[AuroraSpotter](https://auroraspotter.com/about) uses NOAA's Space Weather Prediction Center. The engine reads the [one-minute planetary Kp estimate](https://services.swpc.noaa.gov/json/planetary_k_index_1m.json) directly from NOAA, without location data. It checks each minute and expires reports after ten minutes. Both feeds use real-world UTC. The engine still uses the simulated planet's rotation, time of day and clouds. Kp controls the model, so the display cannot predict a sighting at any particular place.

## Wind and water

The same wind field controls ocean displacement, material normals and screen-space reflection distortion. Four wave bands use metre coordinates and gravity-wave dispersion; increased wind raises wave energy, while a steepness bound prevents unbounded crests. Wind is strongest near a cyclone's eyewall and lower in its eye. Derivative filtering suppresses unresolved ripples at distance. Integer wave vectors make the 4096-metre coordinate period continuous, and double-precision time is reduced separately for each wave phase. Paused weather stays deterministic.

Surface reflections continue to sample the finished atmosphere, clouds and celestial scene, replacing the analytic bright stripe where a valid reflection exists. The wind response is an illustrative spectral approximation: fetch, wave age, breaking-wave spray and a full ocean simulation remain outside this model. Real wave development also depends on [wind duration and fetch](https://www.noaa.gov/jetstream/ocean/waves).

## Auroras

An atmosphere, a conducting interior and an active field are required for the engine's magnetic ovals. The `metalCore` flag represents the interior condition in this simplified model. Jupiter's dynamo operates in [liquid metallic hydrogen](https://science.nasa.gov/mission/juno/). Mercury lacks a dense atmosphere and Venus lacks an intrinsic dipole, so neither gets these curtains. Generated worlds use the existing size, age and rotation rules. Dry planets can have auroras even when clouds and rain are disabled.

Earth uses the [WMM2025 centred geomagnetic pole](https://www.ncei.noaa.gov/products/wandering-geomagnetic-poles) at 80.79° N geocentric latitude, 72.76° W. The giant planets have their own dipole tilts. Each sample follows a dipole field line back to the reference radius using the invariant `r / sin²(colatitude)`. That keeps rays aligned through the height of a curtain. The renderer integrates both visible sections of a grazing ray, clips against terrain and foreground objects, and accounts for giant-planet flattening. Ocean reflections use the same sky.

The oval extends farther toward the equator near magnetic midnight and under stronger activity. A seeded activity cycle drives folded arcs, moving rays and changes in penetration depth. In a star system, **Stellar activity → Trigger eruption on visible stars** also launches an illustrative plasma front at 800 km/s. At 1 AU the effect arrives after about 52 simulated hours. The response rises over half an hour and recovers over a day. The eight most recent events are local to the loaded system. Real [coronal mass ejections](https://www.swpc.noaa.gov/phenomena/coronal-mass-ejections) have different speeds and directions. This approximation assumes an expanding shell and does not predict real space weather.

Rocky worlds use [Earth-like emission colours](https://science.nasa.gov/sun/auroras/) with a narrow nitrogen fringe, green oxygen emission around 110–130 km and a diffuse red canopy above 200 km. Small planets compress the layer to fit the atmospheric envelope. Jupiter's blue-violet palette maps [ultraviolet emission](https://science.nasa.gov/asset/hubble/nasa-hubble-space-telescope-photographs-jupiter-aurora/) into visible colours. [Saturn's hydrogen auroras](https://science.nasa.gov/resource/saturns-colorful-aurora-unannotated/) have a red and purple palette. Brightness, spectral weights and fine structure are illustrative.

### How the curtains move and glow

The leading sheet and returning folds share one broad arc. The shader computes the slope of the folds in magnetic longitude and the angle between the sightline and the sheet. Looking along a fold increases the path through its luminous core. The resulting highlights move with the curtain and the observer. The renderer filters the core over the ray step and pixel width so it fades smoothly at a distance.

Two travelling [Alfvén wave](https://science.nasa.gov/blogs/science-news/2026/01/29/nasa-missions-help-identify-what-powers-auroral-space-battery/) modes displace the arc and modulate electron flux. A representative proton plasma of 4 particles per cubic centimetre and a 100 nT field give a speed of about 1,090 km/s from `B / sqrt(mu0 * mass density)`. The shader estimates travel time down the local dipole from a prescribed acceleration region at 6,000 km. The azimuthal wavelengths, amplitudes and plasma conditions are illustrative. Live Kp adjusts the activity of this model.

The renderer builds a small lookup table once. It integrates Maxwellian electron spectra with characteristic energies of 0.5–4.5 keV plus a softer component at 0.23 keV. It uses the [Lazarev energy deposition model described by Lawlor and Genetti](https://www.cs.uaf.edu/~olawlor/papers/2010/aurora/lawlor_aurora_2010.pdf) with pressure and density from a sampled [US Standard Atmosphere](https://www.pdas.com/bigtables.html). Higher energies penetrate to greater depth. The extension below 1 keV, atmospheric scaling for other worlds and display colours are approximations. Hydrogen-rich giants use their own prompt emission colours and a scaled deposition profile.

On rocky planets, collisions compete with light emission. With radiative lifetime `tau` and collision rate `q`, the radiative yield is `1 / (1 + q * tau)` and the effective lifetime is `tau * yield`. The model estimates collision rates from neutral density. It uses [oxygen lifetimes](https://doi.org/10.1002/2016JA022607) of 0.7 seconds for green and 110 seconds for red. Nitrogen responds almost immediately. Dense gas suppresses the slow red line most strongly. The shader solves the periodic response of each line to the two waves directly in simulation time. That preserves pause, rewind and reflections. It does not retain an afterimage when the user switches auroras off or changes activity sources.

For a focused comparison, run each staged launcher with `--aurora-check <output-directory>`. Use different folders for OpenGL and DX12. The check compares Off, Half and Full, checks consecutive frames at 60 Hz, measures motion over 24 simulated seconds and checks the same view after rewinding. It also renders clear and rainy conditions from fixed example readings. Compare `earth-aurora-curtains` with `earth-aurora-rays` to inspect the wide view and individual strands. The check does not enable internet access.

## Foreground cloud attenuation

Cloud extinction is integrated through the entire bounded interval. The old one-percent early termination left a different residual at each final step; Gargantua remained bright enough to reveal that residual as horizontal bands. Cloud intervals now use 24–128 samples, targeting 650-metre spacing, with interpolated coarse weather and finer density erosion. A GPU regression checks that thick cloud can extinguish the bright disk well beyond the former opacity floor. Dense overcast can hide the disk; this is separate from the HDR display response.

## Gargantua and exposure

Auto Exposure meters the visible body of the disk at native texels, uses one camera exposure and allows the brightest disk regions to clip. HDR applies the optional black-hole detail response to explicitly tagged disk emission before constructing glow mips, using an independent disk exposure while retaining the faint sky. The disk treatment previously applied in Auto Exposure now belongs to HDR. The tag follows foreground cloud attenuation and avoids changing ordinary stars, planets or an estimated circle around the object.

Accretion turbulence is filtered against the angular pixel footprint and integration interval. Gargantua's thin cloud layer uses four subsegment samples with analytic vertical weights instead of one midpoint. The camera retains its configured travel resolution, then refines a paused black-hole view to native resolution after 0.25 seconds and reuses the finished frame. An explicitly selected DLSS mode keeps its own reconstruction policy.

Miller's daylight, sunset and ocean-reflection views, plus Mann's icy surface/orbital views, are captured in both HDR and Pure Exposure. The authored distances and atmosphere remain illustrative; these views are not exact reconstructions of SpaceEngine or the film.

## Panurge

The former fifth generic companion is now named Panurge and classified as a neutron star, using a 12 km model radius, 1.4 solar masses and the supplied reference's 8569 K appearance temperature. It retains the existing outer companion orbit (250 AU, eccentricity 0.13). Miller's whole orbit lies inside Panurge's 217.5 AU periapsis. Positions, names and radii agree between navigation and rendering. These are explicit fictional-system choices; the central Kerr solver remains the strong-field lensing model, rather than a new multi-body relativistic solver for Panurge.

## Checks

CPU checks cover deterministic phases, wind-dependent wave energy, calm water, coordinate wrapping, cyclone location/eye wind, aurora eligibility and compact-companion orbital ordering. GPU checks compare the shared wave field against CPU heights, exercise storm appearance and pause stability, count night-side auroral emission, compare exposure modes and verify paused native-resolution refinement and frame reuse. 
The ordinary Release applications passed 334 OpenGL scene captures and 343 DX12 scene captures, with 14 interface captures each and zero assertion failures. DX12 reported zero scene validation errors. All 348 OpenGL and 357 DX12 PNGs were compared against every RGB pixel of their raw captures. The wave-field comparison differed by at most 0.0000058 metres; more than 270,000 ocean pixels demonstrated cloud reflection. The finite Miller atmosphere/aurora checks found zero changed pixels outside their analytic bounds. The added cloud regression extinguished more than 167,000 bright disk pixels beyond the former one-percent floor; face and oblique Endurance views are included in each full run.

Both applications were promoted to the current launcher paths and passed 11 further launch/interface captures each, also validated against their PNGs. Superseded application outputs, duplicate captures and validated raw images were removed; both renderer variants, incremental object caches and useful text logs were retained.
