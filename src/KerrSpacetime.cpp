#include "KerrSpacetime.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace {
struct Metric {
  double r, h;
  glm::dvec3 l, gradR, gradH;
};
Metric Evaluate(const glm::dvec3 &x, double rs, double spin, double charge) {
  const double a = .5 * rs * spin, a2 = a * a,
               r = KerrSpacetime::Radius(x, rs, spin);
  const double r2 = r * r, b = r2 + a2, d = r2 * r2 + a2 * x.z * x.z;
  const auto gradR =
      (r * x + glm::dvec3(0, 0, a2 * x.z / r)) / (2 * r2 - glm::dot(x, x) + a2);
  const double q = .5 * rs * charge, q2 = q * q;
  const double h = .5 * (rs * r - q2) * r2 / d;
  return {r,
          h,
          {(r * x.x + a * x.y) / b, (r * x.y - a * x.x) / b, x.z / r},
          gradR,
          ((1.5 * rs * r2 - q2 * r) / d) * gradR -
              (h / d) * (4 * r * r2 * gradR + glm::dvec3(0, 0, 2 * a2 * x.z))};
}
std::pair<glm::dvec3, glm::dvec3> Derivative(const KerrSpacetime::Ray &ray,
                                             double rs, double spin, double charge) {
  const auto m = Evaluate(ray.position, rs, spin, charge);
  const auto &x = ray.position;
  const auto &p = ray.momentum;
  const double a = .5 * rs * spin, b = m.r * m.r + a * a,
               u = x.x * p.x + x.y * p.y, v = x.y * p.x - x.x * p.y;
  const double coefficient =
      (u * b - 2 * m.r * (m.r * u + a * v)) / (b * b) - x.z * p.z / (m.r * m.r);
  const auto gradLp =
      coefficient * m.gradR + glm::dvec3((m.r * p.x - a * p.y) / b,
                                         (m.r * p.y + a * p.x) / b, p.z / m.r);
  const double s = glm::dot(m.l, p) - ray.timeMomentum;
  return {p - 2 * m.h * s * m.l, m.gradH * (s * s) + gradLp * (2 * m.h * s)};
}
// Find the exterior root on a subextremal equatorial branch.
template<class Function> double ExteriorRoot(double low, double high, Function residual) {
  for (int i = 0; i < 48; ++i) {
    const double mid = (low + high) * .5;
    if (residual(mid) < 0) low = mid;
    else high = mid;
  }
  return (low + high) * .5;
}

double PhotonOrbit(double horizon, double spin, double chargeSquared) {
  return ExteriorRoot(horizon, 5.0, [&](double r) {
    return r * (r - 3) + 2 * chargeSquared + 2 * spin * std::sqrt(r - chargeSquared);
  });
}
} // namespace

double KerrSpacetime::Radius(const glm::dvec3 &x, double rs, double spin) {
  const double a = .5 * rs * spin, q = glm::dot(x, x) - a * a;
  return std::sqrt(
      std::max(1e-24, .5 * (q + std::sqrt(q * q + 4 * a * a * x.z * x.z))));
}
double KerrSpacetime::Horizon(double rs, double spin, double charge) {
  const double gap = 1 - spin * spin - charge * charge;
  if (!std::isfinite(rs) || rs <= 0 || !(gap > 0))
    throw std::invalid_argument("Kerr-Newman requires positive mass and spin^2 + charge^2 < 1");
  return .5 * rs * (1 + std::sqrt(gap));
}
double KerrSpacetime::MinimumPhotonOrbit(double rs, double spin, double charge) {
  const double horizon = Horizon(rs, spin, charge);
  if (charge != 0) return .5 * rs * PhotonOrbit(horizon / (.5 * rs), std::abs(spin), charge * charge);
  return rs * (1 + std::cos((2.0 / 3) * std::acos(-std::abs(spin))));
}
double KerrSpacetime::ProgradeIsco(double rs, double spin, double charge) {
  const double horizon = Horizon(rs, spin, charge);
  if (charge != 0) {
    const double q2 = charge * charge;
    const double photon = PhotonOrbit(horizon / (.5 * rs), spin, q2);
    // Marginal stability on the neutral equatorial circular branch.
    // Differentiate the specific energy N/(r*sqrt(D)) in units of M.
    return .5 * rs * ExteriorRoot(photon, 10.0, [&](double r) {
      const double root = std::sqrt(r - q2);
      const double n = r * (r - 2) + q2 + spin * root;
      const double d = r * (r - 3) + 2 * q2 + 2 * spin * root;
      const double dn = 2 * r - 2 + .5 * spin / root;
      const double dd = 2 * r - 3 + spin / root;
      return 2 * r * d * dn - n * (2 * d + r * dd);
    });
  }
  const double z1 = 1 + std::cbrt(1 - spin * spin) *
                            (std::cbrt(1 + spin) + std::cbrt(1 - spin));
  const double z2 = std::sqrt(3 * spin * spin + z1 * z1);
  return .5 * rs *
         (3 + z2 -
          (spin >= 0 ? 1 : -1) * std::sqrt((3 - z1) * (3 + z1 + 2 * z2)));
}
KerrSpacetime::Ray KerrSpacetime::PastRay(const glm::dvec3 &x,
                                          const glm::dvec3 &direction,
                                          double rs, double spin, double charge) {
  const auto m = Evaluate(x, rs, spin, charge);
  const auto n = glm::normalize(direction);
  const double q = glm::dot(n, m.l), scale = std::sqrt(1 + 2 * m.h);
  // Orthonormal Eulerian observer of the regular Kerr-Schild time slices.
  // Past-directed rays retain their signed covariant time momentum.
  return {x, n + m.l * (q * (scale - 1)), (1 + 2 * m.h * q) / scale};
}
double KerrSpacetime::Hamiltonian(const Ray &ray, double rs, double spin, double charge) {
  const auto m = Evaluate(ray.position, rs, spin, charge);
  const double s = glm::dot(m.l, ray.momentum) - ray.timeMomentum;
  return .5 * (glm::dot(ray.momentum, ray.momentum) -
               ray.timeMomentum * ray.timeMomentum) -
         m.h * s * s;
}
KerrSpacetime::Ray KerrSpacetime::ObserverPastRay(const glm::dvec3 &x,
                                                  const glm::dvec3 &direction,
                                                  double rs, double spin,
                                                  const glm::dvec3 &beta, double charge) {
  const double squared = glm::dot(beta, beta);
  if (!std::isfinite(squared) || squared >= 1)
    throw std::invalid_argument("Observer velocity must be subluminal");
  if (squared < 1e-24)
    return PastRay(x, direction, rs, spin, charge);
  const auto n = glm::normalize(direction);
  const double gamma = 1 / std::sqrt(1 - squared), along = glm::dot(beta, n);
  const double energy = gamma * (1 - along);
  const auto localMomentum = n + beta * ((gamma - 1) * along / squared - gamma);
  auto ray = PastRay(x, localMomentum / energy, rs, spin, charge);
  ray.momentum *= energy;
  ray.timeMomentum *= energy;
  return ray;
}
KerrSpacetime::Observer KerrSpacetime::MakeObserver(const glm::dvec3 &x,
                                                    double rs, double spin,
                                                    const glm::dvec3 &beta, double charge) {
  Horizon(rs, spin, charge);
  const double squared = glm::dot(beta, beta);
  if (!std::isfinite(squared) || squared >= 1)
    throw std::invalid_argument("Observer velocity must be subluminal");
  const auto m = Evaluate(x, rs, spin, charge);
  const double scale = std::sqrt(1 + 2 * m.h),
               gamma = 1 / std::sqrt(1 - squared), q = glm::dot(m.l, beta);
  return {{x, gamma * (beta + m.l * (q * (scale - 1))),
           gamma * (-1 + 2 * m.h * q) / scale},
          0,
          0};
}
KerrSpacetime::Observer
KerrSpacetime::MakeStationaryObserver(const glm::dvec3 &x, double rs,
                                      double spin, double charge) {
  const auto m = Evaluate(x, rs, spin, charge);
  // Coordinate-stationary observers are impossible inside the ergosphere.
  // There, start in the timelike slice-normal frame instead.
  return MakeObserver(x, rs, spin,
                      2 * m.h < .999 ? m.l * (2 * m.h) : glm::dvec3(0), charge);
}
double KerrSpacetime::ObserverTimeComponent(const Observer &observer, double rs,
                                            double spin, double charge) {
  const auto &ray = observer.state;
  const auto m = Evaluate(ray.position, rs, spin, charge);
  return -ray.timeMomentum +
         2 * m.h * (glm::dot(m.l, ray.momentum) - ray.timeMomentum);
}
glm::dvec3 KerrSpacetime::ObserverBeta(const Observer &observer, double rs,
                                       double spin, double charge) {
  const auto &ray = observer.state;
  const auto m = Evaluate(ray.position, rs, spin, charge);
  const double scale = std::sqrt(1 + 2 * m.h), q = glm::dot(m.l, ray.momentum);
  const double gamma = -scale * ray.timeMomentum + 2 * m.h * q / scale;
  return (ray.momentum - m.l * (q * (1 - 1 / scale))) / gamma;
}
double KerrSpacetime::CoordinateClockRate(const glm::dvec3 &x, const glm::dvec3 &v,
                                         double rs, double spin, double charge) {
  const auto metric = Evaluate(x, rs, spin, charge);
  const double along = 1 + glm::dot(metric.l, v);
  return std::sqrt(std::max(0.0, 1 - glm::dot(v, v) - 2 * metric.h * along * along));
}
glm::dvec3 KerrSpacetime::ObserverCoordinateVelocity(const Observer &observer,
                                                     double rs, double spin, double charge) {
  return Derivative(observer.state, rs, spin, charge).first /
         ObserverTimeComponent(observer, rs, spin, charge);
}
double KerrSpacetime::ReceivedEnergy(const Ray &photon,
                                     const Observer &observer, double rs,
                                     double spin, double charge) {
  return photon.timeMomentum * ObserverTimeComponent(observer, rs, spin, charge) +
         glm::dot(photon.momentum, Derivative(observer.state, rs, spin, charge).first);
}
void KerrSpacetime::AdvanceObserver(Observer &observer, double rs, double spin,
                                    double seconds, double c, double charge) {
  if (seconds < 0 || c <= 0 || !std::isfinite(seconds))
    throw std::invalid_argument("Invalid observer integration step");
  const double step = seconds * c;
  const auto start = observer.state;
  const auto k1 = Derivative(start, rs, spin, charge);
  const Ray second{start.position + k1.first * (step * .5),
                   start.momentum + k1.second * (step * .5),
                   start.timeMomentum};
  const auto k2 = Derivative(second, rs, spin, charge);
  const Ray third{start.position + k2.first * (step * .5),
                  start.momentum + k2.second * (step * .5), start.timeMomentum};
  const auto k3 = Derivative(third, rs, spin, charge);
  const Ray fourth{start.position + k3.first * step,
                   start.momentum + k3.second * step, start.timeMomentum};
  const auto k4 = Derivative(fourth, rs, spin, charge);
  auto time = [&](const Ray &state) {
    return ObserverTimeComponent({state}, rs, spin, charge);
  };
  observer.coordinateSeconds +=
      seconds *
      (time(start) + 2 * time(second) + 2 * time(third) + time(fourth)) / 6;
  observer.properSeconds += seconds;
  observer.state.position +=
      step * (k1.first + 2.0 * k2.first + 2.0 * k3.first + k4.first) / 6.0;
  observer.state.momentum +=
      step * (k1.second + 2.0 * k2.second + 2.0 * k3.second + k4.second) / 6.0;
}
void KerrSpacetime::AdvanceRay(Ray &ray, double rs, double spin, double step, double charge) {
  const auto offset = [&](const Ray &state, const auto &k, double dt) {
    return Ray{state.position + k.first * dt, state.momentum + k.second * dt,
               state.timeMomentum};
  };
  const auto k1 = Derivative(ray, rs, spin, charge),
             k2 = Derivative(offset(ray, k1, step * .5), rs, spin, charge);
  const auto k3 = Derivative(offset(ray, k2, step * .5), rs, spin, charge),
             k4 = Derivative(offset(ray, k3, step), rs, spin, charge);
  ray.position +=
      step * (k1.first + 2.0 * k2.first + 2.0 * k3.first + k4.first) / 6.0;
  ray.momentum +=
      step * (k1.second + 2.0 * k2.second + 2.0 * k3.second + k4.second) / 6.0;
}
const char *KerrSpacetime::ShaderFunctions() {
  return R"(
float kerrRadius(vec3 x,float a){
    float q=dot(x,x)-a*a;
    return sqrt(max(1e-12,.5*(q+sqrt(q*q+4.0*a*a*x.z*x.z))));
}
void kerrMetric(vec3 x,float rs,float spin,float charge,out float r,out float h,out vec3 l){
    float a=.5*rs*spin;r=kerrRadius(x,a);
    float r2=r*r,b=r2+a*a,d=r2*r2+a*a*x.z*x.z;
    float q=.5*rs*charge;
    h=.5*(rs*r-q*q)*r2/d;l=vec3((r*x.x+a*x.y)/b,(r*x.y-a*x.x)/b,x.z/r);
}
void kerrPastRay(vec3 x,vec3 n,float rs,float spin,float charge,out vec3 p,out float pt){
    float r,h;vec3 l;kerrMetric(x,rs,spin,charge,r,h,l);
    float q=dot(n,l),scale=sqrt(1.0+2.0*h);
    p=n+l*(q*(scale-1.0));pt=(1.0+2.0*h*q)/scale;
}
void kerrObserverPastRay(vec3 x,vec3 n,float rs,float spin,float charge,vec3 beta,out vec3 p,out float pt){
    float squared=dot(beta,beta);
    if(squared<1e-12){kerrPastRay(x,n,rs,spin,charge,p,pt);return;}
    float gamma=1.0/sqrt(max(1e-7,1.0-squared)),along=dot(beta,n);
    float energy=gamma*(1.0-along);
    vec3 localMomentum=n+beta*((gamma-1.0)*along/squared-gamma);
    kerrPastRay(x,localMomentum/energy,rs,spin,charge,p,pt);p*=energy;pt*=energy;
}
void kerrDerivative(vec3 x,vec3 p,float pt,float rs,float spin,float charge,out vec3 dx,out vec3 dp){
    float r,h;vec3 l;kerrMetric(x,rs,spin,charge,r,h,l);
    float a=.5*rs*spin,r2=r*r,b=r2+a*a,d=r2*r2+a*a*x.z*x.z;
    vec3 gradR=(r*x+vec3(0,0,a*a*x.z/r))/max(2.0*r2-dot(x,x)+a*a,1e-8);
    float q=.5*rs*charge;
    vec3 gradH=((1.5*rs*r2-q*q*r)/d)*gradR-(h/d)*(4.0*r*r2*gradR+vec3(0,0,2.0*a*a*x.z));
    float u=x.x*p.x+x.y*p.y,v=x.y*p.x-x.x*p.y;
    float coefficient=(u*b-2.0*r*(r*u+a*v))/(b*b)-x.z*p.z/r2;
    vec3 gradLp=coefficient*gradR+vec3((r*p.x-a*p.y)/b,(r*p.y+a*p.x)/b,p.z/r);
    float s=dot(l,p)-pt;dx=p-2.0*h*s*l;dp=gradH*s*s+2.0*h*s*gradLp;
}
float kerrDiskShift(float r,float rs,float spin,float charge,float pt,float angularMomentum,vec3 beta,vec3 direction){
    float m=.5*rs,a=m*spin,q=m*charge,r2=r*r;
    float speed=sqrt(max(0.0,m*r-q*q));
    float omega=speed/(r2+a*speed);
    float ut=(1.0+a*speed/r2)/sqrt(max(1e-7,1.0-3.0*m/r+2.0*(q*q+a*speed)/r2));
    float receiver=(1.0+dot(beta,direction))/sqrt(max(.0001,1.0-dot(beta,beta)));
    return clamp(receiver/max(.0001,ut*(pt+omega*angularMomentum)),.02,12.0);
}
)";
}
