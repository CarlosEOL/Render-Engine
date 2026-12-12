# San Francisco

Source data from the City and County of San Francisco, downloaded on December 12, 2026 through DataSF. Regional terrain by Mapzen, with USGS 3DEP, GMTED2010 and SRTM data and NOAA ETOPO1 bathymetry.

| CSV name | Public dataset |
| --- | --- |
| buildings.csv | [Building Footprints](https://data.sf.gov/d/ynuv-fyni) |
| streets.csv | [Streets – Active and Retired](https://data.sf.gov/d/3psu-pn9h) |
| contours.csv | [Elevation Contours](https://data.sf.gov/d/rnbg-2qxw) |
| shoreline.csv | [SF Shoreline and Islands](https://data.sf.gov/d/rgcx-5tix) |

Export the four datasets as CSV to a source directory using the names above. Include the [Mapzen Terrain Tiles regional elevation grid](https://s3.amazonaws.com/elevation-tiles-prod/skadi/N37/N37W123.hgt.gz) as N37W123.hgt.gz for the surrounding bay and Marin Headlands. See [terrain source attribution](https://github.com/tilezen/joerd/blob/master/docs/attribution.md). From the repository root, run the following commands with Node.js 24.

```sh
node assets/sf/relief.mjs build/sf/source assets/sf
node assets/sf/prepare_city.mjs build/sf/source assets/sf
```

The archive stores metre-scale local east, elevation and south coordinates relative to 37.7749° N, 122.4194° W on the engine's spherical Earth. Buildings follow the exterior rings of the survey, which originated in 2010. Heights use LiDAR measurements where available. The terrain raster interpolates five-foot contours and uses local ground samples to align vertical datums. Streets use active centerlines with generated widths.

Water pixels store seabed elevation in quarter metres. The importer samples regional bathymetry, tapers depths toward the surveyed shoreline and estimates a sloping shelf up to five metres deep where regional samples are flat or too shallow. These depths are approximate and intended for simulation. Buildings and streets over water use the waterline as their minimum base elevation.

The December import reads 177,023 building records. It keeps 177,078 exterior rings, replaces 35 rings with custom landmark geometry and drops 27 tiny slivers. Height fallback is three metres for 312 parts. The 29 landmark models add 518 parts. Sources for their dimensions are in landmarks.mjs. Roof shapes, facade colors, windows, setbacks and interior courtyards are simplified. The city is a historical reconstruction with selected modern additions.

The bridge models use [Golden Gate Bridge District dimensions](https://www.goldengate.org/bridge/history-research/statistics-data/design-construction-stats/), [US Coast Guard bridge data](https://www.navcen.uscg.gov/sites/default/files/pdf/bridges/publicNotices/D11_PN11-165-25_SFOBB_Modification.pdf) and [Metropolitan Transportation Commission span data](https://mtc.ca.gov/news/historic-lift-first-self-anchored-suspension-span-section-new-bay-bridge-east-span). The approaches and grades are approximate. The Yerba Buena tunnel is omitted.
