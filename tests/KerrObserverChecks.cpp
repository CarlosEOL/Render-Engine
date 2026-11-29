#include "KerrSpacetime.h"
#include "Astronomy.h"
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>
void Require(bool test, const char *message) {
  if (!test)
    throw std::runtime_error(message);
}
int main() {
  try {
    constexpr std::array models{
        std::array{0.0,0.0},std::array{.8,0.0},std::array{.98,0.0},std::array{-.8,0.0},
        std::array{0.0,.5},std::array{.8,.3},std::array{.8,-.3},std::array{.98,.17}};
    for (auto [spin,charge] : models) {
      constexpr double rs = 2;
      const double photon=KerrSpacetime::MinimumPhotonOrbit(rs,spin,charge);
      Require(photon>KerrSpacetime::Horizon(rs,spin,charge) && photon<KerrSpacetime::ProgradeIsco(rs,spin,charge),
              "Photon capture boundary is not between the horizon and disk ISCO");
      if(spin==0)Require(std::abs(photon-(3+std::sqrt(9-8*charge*charge))*.5)<1e-12,
                          "Nonrotating photon orbit differs from the analytic solution");
      if(charge!=0)Require(KerrSpacetime::Horizon(rs,spin,charge)<KerrSpacetime::Horizon(rs,spin),
                           "Charge did not reduce the outer horizon");
      Require(std::abs(KerrSpacetime::ProgradeIsco(rs,spin,charge)-
                       KerrSpacetime::ProgradeIsco(rs,spin,-charge))<1e-12,
              "Charge sign changed neutral disk orbits");
      auto observer =
          KerrSpacetime::MakeStationaryObserver({6, .2, .1}, rs, spin, charge);
      Require(glm::length(KerrSpacetime::ObserverCoordinateVelocity(
                  observer, rs, spin, charge)) < 1e-12,
              "Stationary initialization has coordinate motion");
      const double energy = observer.state.timeMomentum;
      double residual = 0;
      for (int i = 0; i < 60000 &&
                      KerrSpacetime::Radius(observer.state.position, rs, spin) >
                          KerrSpacetime::Horizon(rs, spin, charge) * .85;
           ++i) {
        const double before = observer.coordinateSeconds;
        KerrSpacetime::AdvanceObserver(observer, rs, spin, .5,
                                       Astronomy::lightSpeedAu, charge);
        Require(std::isfinite(glm::length(observer.state.position)) &&
                    observer.coordinateSeconds > before,
                "Horizon crossing is nonfinite or reverses time");
        residual = std::max(residual, std::abs(KerrSpacetime::Hamiltonian(
                                                   observer.state, rs, spin, charge) +
                                               .5));
      }
      Require(KerrSpacetime::Radius(observer.state.position, rs, spin) <
                  KerrSpacetime::Horizon(rs, spin, charge),
              "Observer failed to cross outer horizon");
      Require(residual < 1e-8 && observer.state.timeMomentum == energy,
              "Mass shell or stationary energy drifted");
      const auto beta = KerrSpacetime::ObserverBeta(observer, rs, spin, charge);
      Require(glm::length(beta) < 1, "Physical observer became superluminal");
      for (const auto &direction : {glm::dvec3(1, 0, 0), glm::dvec3(-1, 0, 0),
                                    glm::normalize(glm::dvec3(.2, .3, 1))}) {
        const auto ray = KerrSpacetime::ObserverPastRay(
            observer.state.position, direction, rs, spin, beta, charge);
        Require(std::abs(KerrSpacetime::Hamiltonian(ray, rs, spin, charge)) < 1e-10,
                "Observer ray is not null");
        Require(
            std::abs(KerrSpacetime::ReceivedEnergy(ray, observer, rs, spin, charge) -
                     1) < 1e-10,
            "Observer ray lacks unit received energy");
      }
      auto ray = KerrSpacetime::ObserverPastRay(
          observer.state.position, glm::normalize(observer.state.position), rs,
          spin, beta, charge);
      for (int i = 0; i < 10000 && glm::length(ray.position) < 20; ++i)
        KerrSpacetime::AdvanceRay(ray, rs, spin, .01, charge);
      Require(glm::length(ray.position) >= 20,
              "Exterior light did not reach the interior observer");
      std::cout << "spin=" << spin << " charge=" << charge << " crossed; mass-shell error=" << residual
                << "; proper=" << observer.properSeconds
                << " s; coordinate=" << observer.coordinateSeconds
                << " s; exterior light visible\n";
    }
    std::cout << "Kerr observer checks PASS\n";
    return 0;
  } catch (const std::exception &error) {
    std::cerr << error.what() << "\n";
    return 1;
  }
}
