#pragma once

// Open-Meteo current conditions. Cloud cover and humidity are fractions,
// wind is m/s from degrees clockwise from north, precipitation is mm/h.
struct EarthObservation {
    float temperatureC=0,humidity=0,cloudCover=0,windSpeed=0,windFrom=0,precipitation=0;
    int code=0; // WMO weather interpretation code
    bool operator==(const EarthObservation&)const=default;
};
