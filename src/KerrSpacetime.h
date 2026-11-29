#pragma once
#include <glm/glm.hpp>

namespace KerrSpacetime {
struct Ray {
  glm::dvec3 position, momentum;
  double timeMomentum;
};
double Radius(const glm::dvec3 &position, double horizonReference, double spin);
// Spin and charge are dimensionless (a/M and Q/M in geometric units).
double Horizon(double horizonReference, double spin, double charge = 0);
// Innermost spherical photon orbit (prograde equatorial limit).
double MinimumPhotonOrbit(double horizonReference, double spin, double charge = 0);
double ProgradeIsco(double horizonReference, double spin, double charge = 0);
Ray PastRay(const glm::dvec3 &position, const glm::dvec3 &direction,
            double horizonReference, double spin, double charge = 0);
// beta is the observer's physical velocity in the orthonormal frame normal
// to the regular Kerr-Schild slices. The launched ray has unit received energy.
Ray ObserverPastRay(const glm::dvec3 &position, const glm::dvec3 &direction,
                    double horizonReference, double spin,
                    const glm::dvec3 &beta, double charge = 0);
struct Observer {
  Ray state;
  double properSeconds = 0, coordinateSeconds = 0;
};
Observer MakeObserver(const glm::dvec3 &position, double horizonReference,
                      double spin, const glm::dvec3 &localBeta = glm::dvec3(0), double charge = 0);
Observer MakeStationaryObserver(const glm::dvec3 &position,
                                double horizonReference, double spin, double charge = 0);
glm::dvec3 ObserverBeta(const Observer &observer, double horizonReference,
                        double spin, double charge = 0);
glm::dvec3 ObserverCoordinateVelocity(const Observer &observer,
                                      double horizonReference, double spin, double charge = 0);
double ObserverTimeComponent(const Observer &observer, double horizonReference,
                             double spin, double charge = 0);
double CoordinateClockRate(const glm::dvec3 &position, const glm::dvec3 &velocity,
                           double horizonReference, double spin, double charge);
double ReceivedEnergy(const Ray &photon, const Observer &observer,
                      double horizonReference, double spin, double charge = 0);
void AdvanceObserver(Observer &observer, double horizonReference, double spin,
                     double properSeconds, double lightSpeedAu, double charge = 0);
double Hamiltonian(const Ray &ray, double horizonReference, double spin, double charge = 0);
void AdvanceRay(Ray &ray, double horizonReference, double spin,
                double affineStep, double charge = 0);
const char *ShaderFunctions();
} // namespace KerrSpacetime
